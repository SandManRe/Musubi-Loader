// SPDX-License-Identifier: MPL-2.0
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

// Included in the API private namespace. No provider callback under gate.
namespace archives {
using State=HybridArchiveState;
using Open=decltype(&CreateFileW);
struct Request {Entry* owner; HybridArchiveAttach attach; void* context;};
std::vector<Request> requests;
bool sealed{};
Request provider{};
Open* slot{};
Open original{};
std::atomic<Open> next{};
std::atomic<State> phase{State::None};
std::atomic<DWORD> dispatcher{};
HANDLE dispatched{};
static_assert(offsetof(HybridServices,archives)==152);
#include "Package.inc"
uint32_t reserve(void* token,HybridArchiveAttach fn,void* ctx){
    std::lock_guard lock(gate);
    auto e=live(token);
    if((e && batches.count(e->id)) || !fn || sealed || !e || e->state!=Starting || e->meta.earlyOrder)return 0;
    for(auto& r:requests)if(r.owner==e)return 0;
    requests.push_back({e,fn,ctx});
    phase=State::Reserved;
    return 1;
}
State state(void* token){
    std::lock_guard lock(gate);
    for(auto& r:requests)if(r.owner==token)return phase.load();
    for(auto& [id,b]:batches)if(b.request.owner==token)return phase.load();
    return State::None;
}
#include "Effects.inc"
const HybridArchives service{sizeof(HybridArchives),1,reserve,state,submit,locate,copyResource,nativeKeys::query,effects::acquire,effects::release,effects::parse,effects::bind,effects::resolve};
bool relevant(const wchar_t* path){
    if(!path)return false;
    auto leaf=path;
    for(auto p=path;*p;++p)if(*p==L'/' || *p==92)leaf=p+1;
    return !_wcsicmp(leaf,L"lfm_order_00.bin") || !_wcsicmp(leaf,L"archive_00.lnk") ||
           !_wcsicmp(leaf,L"load_inf_00.bin");
}
Open current(){return std::atomic_ref<Open>(*slot).load();}
bool replace(Open expected,Open desired){
    DWORD old{},unused{};
    if(!VirtualProtect(slot,sizeof(Open),PAGE_READWRITE,&old))return false;
    bool ok=std::atomic_ref<Open>(*slot).compare_exchange_strong(expected,desired);
    if(!VirtualProtect(slot,sizeof(Open),old,&unused))logger("archive-error","restore-protection");
    return ok;
}
#ifdef ARCHIVE_FIXTURE
alignas(8) Open fakeSlot{};
Open fakeOriginal{};
#endif
void CALLBACK notify(PTP_CALLBACK_INSTANCE,void*){
    signalMilestone(HybridMilestone::FirstArchiveDispatched);
}
HANDLE WINAPI first(LPCWSTR path,DWORD access,DWORD share,LPSECURITY_ATTRIBUTES sa,
                    DWORD creation,DWORD flags,HANDLE file){
    DWORD error=GetLastError();
    auto call=original;
    if(relevant(path)){
        State expected=State::Armed;
        if(phase.compare_exchange_strong(expected,State::Dispatching)){
            dispatcher=GetCurrentThreadId();
            logger("archive-first","request");
            if(!batches.empty()){
                bool ok=current()==first && dispatchPackages(path);
                if(!replace(first,original)){next=nullptr;phase=State::Conflict;}
                else phase=ok?State::Transferred:State::Failed;
                logger("archive-dispatched",phase==State::Transferred?"packages-ready":"packages-failed");
                SetEvent(dispatched);
                if(!TrySubmitThreadpoolCallback(notify,nullptr,nullptr))logger("archive-error","notify-failed");
            }else{
            bool invoke=false;
            {
                std::lock_guard lock(gate);
                invoke=provider.owner->state==Accepted;
            }
            if(!replace(first,original)){
                next=nullptr;
                logger("archive-error","slot-changed");
                phase=State::Conflict;
            }else if(!invoke){
                phase=State::Failed;
                logger("archive-error","provider-inactive");
            }else{
                uint32_t ok=0;
                try{ok=provider.attach(provider.context,path);}catch(...){ok=0;}
                auto target=current();
                bool changed=target && target!=first && target!=original;
                bool accepted=ok && changed;
                if(accepted)next=target;
                else if(changed)next=nullptr; // ambiguous ownership: never call an unaccepted route
                phase=accepted?State::Transferred:State::Failed;
                logger("archive-dispatched",accepted?"route-changed":"handoff-failed");
                if(!TrySubmitThreadpoolCallback(notify,nullptr,nullptr))logger("archive-error","notify-failed");
            }
            SetEvent(dispatched);
            }
        }else if(expected==State::Dispatching){
            // A cached call can still reach this shim after the import was restored.
            if(dispatcher==GetCurrentThreadId()){SetLastError(ERROR_BUSY);return INVALID_HANDLE_VALUE;}
            #ifdef ARCHIVE_FIXTURE
            logger("archive-test","waiting");
#endif
            if(WaitForSingleObject(dispatched,5000)!=WAIT_OBJECT_0){
                SetLastError(ERROR_TIMEOUT);return INVALID_HANDLE_VALUE;
            }
        }
        call=next.load();
        if(!call){SetLastError(ERROR_INVALID_STATE);return INVALID_HANDLE_VALUE;}
    }
    SetLastError(error);
    return call(path,access,share,sa,creation,flags,file);
}
void arm(uintptr_t image){
    bool conflict=false,valid=true;
    {
        std::lock_guard lock(gate);
        if(sealed)return;
        sealed=true;
        // No cache rows or native keys have been assigned at this boundary.
        std::erase_if(batches,[](const auto& pair){
            auto e=pair.second.request.owner;
            if(e->state!=Failed&&e->state!=Blocked)return false;
            if(logger)logger("archive-skipped-inactive",e->id);
            return true;
        });
        for(auto& r:requests)if(r.owner->state==Accepted){
            if(provider.owner)conflict=true;
            provider=r;
        }
        conflict=conflict||(provider.owner&&!batches.empty());
        valid=completePlan();
    }
    if(!image){phase=(batches.empty()&&!provider.owner)?State::None:State::Unsupported;return;}
    if(!cache::prepare(!conflict&&valid&&!batches.empty())){
        phase=State::Failed;return;
    }
    if(conflict){phase=State::Conflict;logger("archive-error","multiple-providers");return;}
    if(!valid){phase=State::Failed;logger("archive-error","inactive-provider");return;}
    if(batches.empty()&&!provider.owner){phase=State::None;return;}
#ifdef ARCHIVE_FIXTURE
    (void)image;
    slot=&fakeSlot;
    original=fakeOriginal;
#else
    if(!image){phase=State::Unsupported;return;}
    slot=reinterpret_cast<Open*>(image+0x1533878);
    original=CreateFileW;
#endif
    dispatched=CreateEventW(nullptr,TRUE,FALSE,nullptr);
    if(!dispatched){phase=State::Failed;return;}
    next=original;
    phase=State::Armed;
    if(!original || current()!=original || !replace(original,first)){
        phase=State::Conflict;
        logger("archive-error","unexpected-import-or-protection");
        return;
    }
    logger("archive-armed","CreateFileW");
}
}
#ifdef ARCHIVE_FIXTURE
extern "C" __declspec(dllexport) archives::Open* TestArchiveSlot(archives::Open original){
    archives::fakeOriginal=original;
    archives::fakeSlot=original;
    return &archives::fakeSlot;
}
#endif
