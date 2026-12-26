// SPDX-License-Identifier: MPL-2.0
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

// Observe a travel dialog callback. This channel can never choose an answer.
namespace decision {
using Original=void(*)(int);
Original original{};
struct Context {uint64_t seq,actor;uint32_t item;};
thread_local Context context{};
struct Scope {
    Context prior;
    explicit Scope(const HybridUseTrace& e):prior(context){context={e.sequence,e.actor,e.item};}
    ~Scope(){context=prior;}
};
std::atomic<HybridDecisionObserver> listeners[8]{};
std::atomic<unsigned> count{};
std::mutex setup;
uintptr_t image{},backend{};
uintptr_t module(void* pc){
    MEMORY_BASIC_INFORMATION info{};
    return pc && VirtualQuery(pc,&info,sizeof info) && info.Type==MEM_IMAGE?uintptr_t(info.AllocationBase):0;
}
HybridDecisionEvent sample(int choice,void* pc){
    HybridDecisionEvent e{};
    e.size=sizeof e;e.choice=choice;e.thread=GetCurrentThreadId();e.tick=GetTickCount64();
    e.sequence=context.seq;e.requestItem=context.item;
    auto from=module(pc);
    e.source=!from?0:(from==backend?1u:from==image?2u:0u);
    if(e.source)e.callerRva=uint32_t(uintptr_t(pc)-from);
    uintptr_t actor{},component{},motion{},owner{};
    if(!image || !inventory::read(image+0x1e661d0,&actor,8) || !actor)return e;
    e.actor=actor;
    if(context.seq && actor!=context.actor)return e;
    if(!inventory::read(actor+0x260,&component,8) || !component ||
       !inventory::read(component+8,&motion,8) || !motion ||
       !inventory::read(motion+0x50,&owner,8) || owner!=actor)return e;
    uint32_t data[2]{};
    if(inventory::read(motion+0x470,data,sizeof data)){
        e.valid=1;e.pending=data[0]&255u;e.item=data[1];
    }
    return e;
}
void observe(int choice){
    static thread_local bool notifying{};
    const auto saved=GetLastError();
    auto n=count.load();
    if(n && !notifying){
        notifying=true;
        auto e=sample(choice,_ReturnAddress());
        for(unsigned i=0;i<n;i++)try{listeners[i].load()(&e);}catch(...){}
        notifying=false;
    }
    SetLastError(saved);
    original(choice);
}
bool install(void* target){
    std::lock_guard guard(inventory::setupMutex);
    if(MH_CreateHook(target,(void*)observe,(void**)&original)!=MH_OK)return false;
    if(MH_EnableHook(target)==MH_OK)return true;
    if(MH_RemoveHook(target)==MH_OK)original=nullptr;
    return false;
}
uint32_t subscribe(void* token,HybridDecisionObserver fn)try{
    if(!fn || active.load()!=7 || !legacy.request)return 0;
    std::lock_guard serial(setup);
    auto n=count.load();
    if(n>=8)return 0;
    for(unsigned i=0;i<n;i++)if(listeners[i].load()==fn)return 0;
    const auto& site=hookQuery::sites[10];
    {
        std::lock_guard lock(gate);
        auto entry=live(token);
        if(!entry || entry->state!=Ready || (!n && hooks.contains(site.point)))return 0;
    }
    if(!n){
        auto base=settings::verifiedGame();
        unsigned char check[14]{};
        if(!base || !inventory::read(base+site.rva,check,site.length) || memcmp(check,site.expected,site.length))return 0;
        {
            std::lock_guard lock(gate);
            if(!hooks.emplace(site.point,&owner).second)return 0;
        }
        image=base;backend=module((void*)legacy.request);
        if(!install((void*)(base+site.rva))){
            std::lock_guard lock(gate);hooks.erase(site.point);return 0;
        }
    }
    listeners[n].store(fn);count.store(n+1);
    return 1;
}catch(...){return 0;}
}
