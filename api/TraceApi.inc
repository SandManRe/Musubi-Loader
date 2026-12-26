// SPDX-License-Identifier: MPL-2.0
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

// Registration after Ready. No host mutex, scheduling or I/O in dispatch.
std::atomic<HybridTraceObserver> watchers[8]{};
std::atomic<unsigned> observerCount{};
std::atomic<uint64_t> requestSequence{};
uint32_t observeUse(void* token,HybridTraceObserver fn){
    std::lock_guard lock(gate);
    auto e=live(token);
    if(!e || e->state!=Ready || !fn)return 0;
    auto n=observerCount.load();
    for(unsigned i=0;i<n;++i)if(watchers[i].load()==fn)return 0;
    if(n>=8)return 0;
    watchers[n].store(fn);observerCount.store(n+1);return 1;
}
void emitTrace(const HybridUseTrace& event)noexcept{
    static thread_local bool busy{};
    if(busy)return;
    busy=true;
    auto n=observerCount.load();
    for(unsigned i=0;i<n;++i)try{watchers[i].load()(&event);}catch(...){}
    busy=false;
}
#include "RequestSnapshot.inc"
uint8_t request(void* m,uint32_t id,int32_t slot,uint32_t quantity,uint8_t flags){
    if(!active || !m || !id)return routeRequest(m,id,slot,quantity,flags);
    if(!observerCount.load() && !decision::count.load()){
        // currentUse is a gameplay contract even without legacy providers or trace listeners.
        uintptr_t ownerId{};inventory::read(uintptr_t(m)+0x50,&ownerId,sizeof ownerId);
        HybridUseTrace e{sizeof e,id,0,0,ownerId,++requestSequence,HybridUsePhase::Begin};
        decision::Scope scope(e);
        return routeRequest(m,id,slot,quantity,flags);
    }
    uintptr_t actor{};
    inventory::read(uintptr_t(m)+0x50,&actor,sizeof actor);
    HybridRequestTrace packet{{sizeof packet,id,0,0,actor,++requestSequence,HybridUsePhase::Begin},snapshotRequest(m,actor)};
    auto& event=packet.head;
    emitTrace(event);
    auto answer=[&]{
        decision::Scope scope(event);
        return routeRequest(m,id,slot,quantity,flags);
    }();
    packet.state=snapshotRequest(m,actor);
    event.phase=HybridUsePhase::End;event.result=answer;
    emitTrace(event);
    return answer;
}
float measured(const HybridItemUse& u,HybridSpeedPath path,float before,float after){
    if(u.itemId && observerCount.load())
        emitTrace({sizeof(HybridUseTrace),u.itemId,u.actionId,0,u.actor,0,HybridUsePhase::Rate,path,before,after});
    return after;
}
