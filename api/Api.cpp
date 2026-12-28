// SPDX-License-Identifier: MPL-2.0
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "Extension.h"
#include "HybridEventsV1.hpp"
#include <windows.h>
#include <intrin.h>
#include <MinHook.h>
#include "Bridge.h"
#include "GameSettings.h"
#include "GuardianRoster.h"
#include "Dependencies.h"
#include <cmath>
#include <atomic>
#include <memory>
#include <shared_mutex>
#include <algorithm>
#include <array>
#include <deque>
#include <set>
#include <cstring>
#include <tuple>
#include <map>
#include <mutex>
#include <string>
#include <vector>
#include <shlobj.h>
#include <cstdio>
#pragma comment(lib,"shell32.lib")
#pragma comment(lib,"ole32.lib")
#pragma comment(lib,"uuid.lib")

namespace {
struct TaskOutcome { HybridTaskHandle handle{}; HybridTaskState state{}; };
struct Entry {
    std::wstring directory,manifest,entryFile;
    uint64_t startMs=UINT64_MAX,acceptedMs=UINT64_MAX,readyMs=UINT64_MAX,errorMs=UINT64_MAX;
    uint32_t activeTasks{},errorCode{};
    char status[512]{},lastError[512]{};
    std::array<TaskOutcome,256> taskHistory{};
    size_t nextOutcome{};
    HybridHost host{};
    bool external=false;
    dependencies::Metadata meta;
    uint32_t (*start)(const HybridHost*);
    std::vector<std::string> deps;
    HybridState state = Waiting;
    PTP_TIMER timer{};
    bool expired{};
    HybridState pending = Starting;
    const char* id{};
};
std::map<std::string, Entry> entries;
std::mutex gate;
HybridLog logger;
bool running, pumping;
uint32_t earlyThrough=0;
const char* labels[] = {"missing","waiting","starting","accepted","ready","failed","blocked"};

constexpr char apiVersion[]="1.19.0";
uint64_t bootTick{};
void dirtySnapshot();
void updateTasks(Entry& e);
void queueState(const Entry& e);
namespace windowTick {void changed(Entry&);} namespace nativeRules {void changed(Entry&); } namespace motion {void changed(Entry&); }
namespace inventory {void changed(Entry&); }
namespace textRoute {void changed(Entry&); } namespace gameplay {void changed(Entry&); }
void change(Entry& e, HybridState s) {
    if (e.timer && s!=Waiting) {
        SetThreadpoolTimer(e.timer,nullptr,0,0);
        CloseThreadpoolTimer(e.timer);
        e.timer=nullptr;
    }
    e.state = s;
    textRoute::changed(e); gameplay::changed(e); inventory::changed(e); motion::changed(e); nativeRules::changed(e);windowTick::changed(e);
    const auto now=GetTickCount64()-bootTick;
    if (s==Starting) e.startMs=now;
    if (s==Accepted) e.acceptedMs=now;
    if (s==Ready) e.readyMs=now;
    dirtySnapshot();
    if (s==Accepted || s==Failed || s==Blocked) updateTasks(e);
    logger(labels[s], e.id);
    if (s==Ready || s==Failed || s==Blocked) queueState(e);
}
HybridState lookup(const char* id) {
    auto i = entries.find(id ? id : "");
    return i == entries.end() ? Missing : i->second.state;
}
HybridState state(const char* id) {
    std::lock_guard lock(gate);
    return lookup(id);
}
void flushStates(std::unique_lock<std::mutex>& lock);
void pump(std::unique_lock<std::mutex>& lock);
#include "After.inc"
void pump(std::unique_lock<std::mutex>& lock) {
    if (pumping || !running) return;
    pumping = true;
    bool progress;
    do {
        progress = false;
        for (auto& [id,e] : entries) {
            if (e.external || e.state != Waiting || e.meta.earlyOrder>earlyThrough) continue;
            bool ready = true;
            for (auto& dep : e.deps) {
                auto s = lookup(dep.c_str());
                if (s == Missing || s == Failed || s == Blocked) {
                    logger("dependency-unavailable",dep.c_str());
                    change(e,Blocked);
                    progress = true;
                    break;
                }
                auto rule=e.meta.ranges.find(dep);
                if (rule!=e.meta.ranges.end()) {
                    const auto& have=entries.at(dep).meta;
                    if (!dependencies::matches(rule->second,have.version.empty()?nullptr:&have.numeric)) {
                        auto msg=id+" needs "+dep+" "+rule->second+" found "+
                            (have.version.empty()?"unknown":have.version);
                        logger("dependency-version-rejected",msg.c_str());
                        change(e,Blocked);
                        progress=true;
                        break;
                    }
                }
                if (s != Ready) ready = false;
            }
            if (!ready || e.state != Waiting || !afterReady(e)) continue;
            progress = true;
            change(e,Starting);
            lock.unlock();
            uint32_t ok = 0;
            try { ok = e.start(&e.host); } catch (...) {}
            lock.lock();
            change(e,ok ? Accepted : Failed);
            if (ok && e.pending != Starting) change(e,e.pending);
        }
    } while (progress);
    pumping = false;
    flushStates(lock);
}
#include "Services.inc"
void complete(void* token, uint32_t ok) {
    std::unique_lock lock(gate);
    auto& e = *static_cast<Entry*>(token);
    auto result = ok ? Ready : Failed;
    if (e.state == Starting && e.pending == Starting) e.pending = result;
    else if (e.state == Accepted) {
        change(e,result);
        pump(lock);
        lock.unlock();
        if(nativeRoutes::active)motion::bind(nullptr,nullptr);
    }
}
bool cycle(Entry& e, std::map<Entry*,int>& marks) {
    int& m = marks[&e];
    if (m) return m == 1;
    m = 1;
    for (auto& d : e.deps) {
        auto it = entries.find(d);
        if (it != entries.end() && cycle(it->second,marks)) {
            change(e,Blocked);
            m = 2;
            return true;
        }
    }
    m = 2;
    return false;
}
}
extern "C" __declspec(dllexport) uint32_t MusubiBootV1(uint32_t abi, HybridLog log) {
    std::lock_guard lock(gate);
    if (abi != HYBRID_ABI || !log || logger) return 0;
    logger = log;
    bootTick=GetTickCount64();
    paths::init();
    diagnostics::init();
    log("api-version",(std::string(apiVersion)+" ABI 1").c_str());
    return 1;
}
static uint32_t registerPackage(HybridQuery query,const wchar_t* file) {
    auto p = query ? query() : nullptr;
    if (!p || p->size < sizeof(*p) || p->abi != HYBRID_ABI ||
        !p->id || !*p->id || !p->start) return 0;
    std::lock_guard lock(gate);
    if (!logger || running || entries.contains(p->id)) return 0;
    dependencies::Metadata meta;
    if (file && !dependencies::read(file,p->id,meta)) {
        logger("invalid-metadata",p->id);
        return 0;
    }
    auto [it,added] = entries.try_emplace(p->id);
    auto& e = it->second;
    e.id = it->first.c_str();
    e.start = p->start;
    if (file) paths::record(e,file);
    e.meta=std::move(meta);
    if (!e.meta.version.empty()) logger("registered-version",(it->first+" "+e.meta.version).c_str());
    e.host = {sizeof(HybridHost), HYBRID_ABI, &e, complete, state, logger, &services, e.meta.earlyOrder};
    if (p->dependencies)
        for (auto d = p->dependencies; *d; ++d) e.deps.emplace_back(*d);
    for (const auto& [id,range]:e.meta.ranges)
        if (std::find(e.deps.begin(),e.deps.end(),id)==e.deps.end()) e.deps.push_back(id);
    change(e,Waiting);
    return 1;
}
extern "C" __declspec(dllexport) uint32_t MusubiRegisterV1(HybridQuery query) {
    return registerPackage(query,nullptr);
}
extern "C" __declspec(dllexport) uint32_t MusubiRegisterModV1(HybridQuery query,const wchar_t* file) {
    return file && registerPackage(query,file);
}
extern "C" __declspec(dllexport) void MusubiRunV1() {
    std::unique_lock lock(gate);
    if (!logger || running) return;
    running = true;
    dirtySnapshot();
    std::map<Entry*,int> marks;
    for (auto& [id,e] : entries) cycle(e,marks);
    prepareAfter();
    pump(lock);
    lock.unlock();
    auto image=settings::verifiedGame();
    groundContact::image.store(image);
    archives::arm(image);
    if(image)nativeRoutes::activate();
}


bool registerExternal(const char* id) {
    std::lock_guard lock(gate);
    if (!logger || running || entries.contains(id)) return false;
    auto it=entries.try_emplace(id).first;
    auto& e=it->second;
    e.external=true;
    e.id=it->first.c_str();
    change(e,Waiting);
    return true;
}
void externalState(const char* id,HybridState value) {
    std::unique_lock lock(gate);
    auto it=entries.find(id);
    if (it==entries.end() || !it->second.external) return;
    auto& e=it->second;
    if (e.state==Ready || e.state==Failed || e.state==value) return;
    change(e,value);
    if (value==Ready || value==Failed) pump(lock);
}



bool hasEarly() {
    std::lock_guard lock(gate);
    for (auto& [id,e]:entries) if (e.meta.earlyOrder) return true;
    return false;
}
void advanceEarly(uint32_t through) {
    std::unique_lock lock(gate);
    std::vector<uint32_t> orders;
    for (auto& [id,e]:entries)
        if (e.meta.earlyOrder>earlyThrough && e.meta.earlyOrder<=through) orders.push_back(e.meta.earlyOrder);
    std::sort(orders.begin(),orders.end());
    for (auto order:orders) {
        earlyThrough=order;
        pump(lock);
    }
    earlyThrough=through;
}
static void MusubiCancelEarlyV1() {
    std::unique_lock lock(gate);
    for (auto& [id,e]:entries)
        if (e.meta.earlyOrder && e.state==Waiting) change(e,Blocked);
    pump(lock);
}
static const HybridPlatform* MusubiPlatformV1() {
    static const HybridPlatform table{sizeof(HybridPlatform),1,registerExternal,externalState,advanceEarly,hasEarly,signalMilestone};
    return &table;
}










#ifdef INVENTORY_REPLAY
extern "C" __declspec(dllexport) bool InventoryReplay(void* w,void* c,uintptr_t ownerField){
    return !inventory::enabled && inventory::install(w,c,ownerField);
}
#endif

#ifdef INVENTORY_REPLAY
extern "C" __declspec(dllexport) bool RouteReplay(void* a,void* b,void* c){
 void* v[]{a,b,c};return !nativeRoutes::active && nativeRoutes::install(v);
}
#endif





#ifdef INVENTORY_REPLAY
extern "C" __declspec(dllexport) bool MotionReplay(void* t,HybridMotionOriginal fn){
 return motion::install(t,fn);
}
#endif


#ifdef INPUT_FIXTURE
extern "C" __declspec(dllexport) void SetInputImage(uintptr_t base){playerInput::fixtureBase=base;}
#endif
