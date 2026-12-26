// SPDX-License-Identifier: MPL-2.0
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

// Included inside Api.cpp. gate serializes owner transitions, timer dispatch and cancellation.
// A queued Windows callback carries only a never-reused ID, never a pointer to freed task data.
namespace tasks {
using State=HybridTaskState;
using Result=HybridTaskResult;
using Id=HybridTaskHandle;
struct Job {
    Entry* owner;
    PTP_TIMER timer;
    HybridTaskFn fn;
    void* data;
    uint32_t delay;
    bool periodic;
    State state=State::Scheduled;
};
using Jobs=std::map<Id,Job>;
Jobs jobs;
Id nextId{};

void arm(const Job& job) {
    LARGE_INTEGER relative{};
    relative.QuadPart=job.delay ? -10000LL*job.delay : -1LL;
    FILETIME due{relative.LowPart,static_cast<DWORD>(relative.HighPart)};
    SetThreadpoolTimer(job.timer,&due,0,0);
}
void finish(Jobs::iterator it,State state) {
    auto& owner=*it->second.owner;
    owner.taskHistory[owner.nextOutcome]={it->first,state};
    owner.nextOutcome=(owner.nextOutcome+1)%owner.taskHistory.size();
    auto timer=it->second.timer;
    SetThreadpoolTimer(timer,nullptr,0,0);
    CloseThreadpoolTimer(timer); // Windows defers release while callbacks are outstanding.
    jobs.erase(it);
    --owner.activeTasks;
    dirtySnapshot();
}
State requestCancel(Jobs::iterator it) {
    if (it->second.state==State::Scheduled) {
        finish(it,State::Cancelled);
        return State::Cancelled;
    }
    it->second.state=State::Cancelling;
    return State::Cancelling;
}
State history(void* token,Id id) {
    if (id && token) {
        for (auto& [_,e]:entries) if (&e==token) {
            for (auto& item:e.taskHistory) if (item.handle==id) return item.state;
            break;
        }
    }
    return State::Unknown;
}
State getState(void* token,Id id) {
    std::lock_guard lock(gate);
    auto it=jobs.find(id);
    if (it==jobs.end()) return history(token,id);
    return it->second.owner==token ? it->second.state : State::Unknown;
}
State cancel(void* token,Id id) {
    std::lock_guard lock(gate);
    auto it=jobs.find(id);
    if (it==jobs.end()) return history(token,id);
    return it->second.owner==token ? requestCancel(it) : State::Unknown;
}
uint32_t isCancelled(const HybridTaskContext* ctx) {
    if (!ctx || ctx->version!=1 || ctx->size<sizeof(*ctx)) return 1;
    return getState(ctx->token,ctx->handle)!=State::Running;
}
void CALLBACK dispatch(PTP_CALLBACK_INSTANCE,void* opaque,PTP_TIMER timer) {
    const auto id=reinterpret_cast<Id>(opaque);
    std::unique_lock lock(gate);
    auto it=jobs.find(id);
    if (it==jobs.end() || it->second.timer!=timer || it->second.state!=State::Scheduled) return;
    auto& job=it->second;
    job.state=State::Running;
    const HybridTaskContext ctx{sizeof(HybridTaskContext),1,job.owner,id,job.data};
    const auto fn=job.fn;
    const auto ownerId=job.owner->id;
    // A running record remains in the map even during self-cancel or complete(token,0).
    lock.unlock();
    Result result=Result::Fail;
    bool threw=false;
    try { result=fn(&ctx); } catch (...) { threw=true; }
    lock.lock();
    const bool failed=result!=Result::Stop && result!=Result::Continue;
    if (job.state==State::Cancelling) finish(it,State::Cancelled);
    else if (failed) finish(it,State::Failed);
    else if (job.periodic && result==Result::Continue) {
        job.state=State::Scheduled;
        arm(job); // One-shot rearm after return, never concurrent for the same handle.
    } else finish(it,State::Completed);
    lock.unlock();
    if (failed) logger(threw?"task-exception":"task-failed",ownerId);
}
Id submit(void* token,uint32_t delay,bool periodic,HybridTaskFn fn,void* data) {
    if (!fn || (periodic && !delay)) return 0;
    std::lock_guard lock(gate);
    auto owner=live(token);
    if (!owner || nextId==UINT64_MAX) return 0;
    const auto id=++nextId;
    auto timer=CreateThreadpoolTimer(dispatch,reinterpret_cast<void*>(id),nullptr);
    if (!timer) return 0;
    try {
        auto it=jobs.emplace(id,Job{owner,timer,fn,data,delay,periodic}).first;
        ++owner->activeTasks;
        dirtySnapshot();
        if (owner->state!=Starting) arm(it->second);
    } catch (...) {
        CloseThreadpoolTimer(timer);
        return 0;
    }
    return id;
}
Id runAsync(void* t,HybridTaskFn fn,void* data) { return submit(t,0,false,fn,data); }
Id runDelayed(void* t,uint32_t ms,HybridTaskFn fn,void* data) { return submit(t,ms,false,fn,data); }
Id runPeriodic(void* t,uint32_t ms,HybridTaskFn fn,void* data) { return submit(t,ms,true,fn,data); }
}
void updateTasks(Entry& owner) {
    for (auto it=tasks::jobs.begin();it!=tasks::jobs.end();) {
        auto current=it++;
        if (current->second.owner!=&owner) continue;
        if (owner.state==Accepted) tasks::arm(current->second);
        else tasks::requestCancel(current);
    }
}
const HybridTasks taskService{sizeof(HybridTasks),1,tasks::runAsync,tasks::runDelayed,tasks::runPeriodic,
    tasks::cancel,tasks::isCancelled,tasks::getState};
