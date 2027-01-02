// SPDX-License-Identifier: MPL-2.0
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

namespace mapUpdate {
constexpr auto site=hookQuery::sites[13];
static_assert(site.rva==0xd9cf60 && site.length==16);
using Original=void(__fastcall*)(uintptr_t,uintptr_t);
Original original{};
Entry owner{};
std::mutex setup,subscriptions;
bool installed{};
struct Watch {
    Entry* entry;
    int32_t order;
    HybridMapCallback before;
    HybridMapCallback after;
    void* context;
    bool ready{},retiring{};
    uint64_t active{};
};
// Stable slots. A disarmed slot cannot be reused until its last after callback returns.
constexpr size_t limit=32;
std::array<Watch,limit> slots{};
// The registry calls this under gate. Never acquire gate on the game thread here.
void changed(Entry& e){
    std::lock_guard lock(subscriptions);
    for(auto& w:slots)if(w.entry==&e){
        w.ready=e.state==Ready;
        if(e.state==Failed || e.state==Blocked){
            if(w.active)w.retiring=true;
            else w={};
        }
    }
}
struct Frame {
    struct Call { Watch* watch; bool completed{}; };
    std::array<Call,limit> calls{};
    size_t count{};
    static bool earlier(const Watch& a,const Watch& b){
        return a.order!=b.order?a.order<b.order:strcmp(a.entry->id,b.entry->id)<0;
    }
    Frame(){
        std::lock_guard lock(subscriptions);
        for(auto& w:slots)if(w.entry && !w.retiring && w.ready){
            ++w.active;
            size_t i=count++;
            while(i && earlier(w,*calls[i-1].watch)){calls[i]=calls[i-1];--i;}
            calls[i]={&w};
        }
    }
    ~Frame(){
        std::lock_guard lock(subscriptions);
        for(size_t i=0;i<count;++i)--calls[i].watch->active;
    }
};
void __fastcall dispatch(uintptr_t self,uintptr_t gameContext){
    Frame frame;
    for(size_t i=0;i<frame.count;++i){
        auto& c=frame.calls[i];
        auto& w=*c.watch;
        try{
            if(w.before)w.before(w.context,self,gameContext);
            c.completed=true;
        }catch(...){}
    }
    original(self,gameContext);
    for(size_t i=frame.count;i>0;--i){
        auto& c=frame.calls[i-1];
        auto& w=*c.watch;
        if(c.completed && w.after)try{w.after(w.context,self,gameContext);}catch(...){}
    }
}
bool verified(const hookQuery::Observation& h,bool attached){
    if(!attached)return h.state==HybridHookState::Original;
    return h.ownedByHost && h.claimedByHost &&
        h.moduleRva==uintptr_t(&dispatch)-uintptr_t(&__ImageBase);
}
bool matches(bool attached){
    return verified(hookQuery::sample(site),attached);
}
uint32_t available()try{
    std::lock_guard serial(setup);
    {
        std::lock_guard lock(gate);
        auto it=hooks.find(site.point);
        if(it!=hooks.end() && it->second!=&owner)return 0;
    }
    return matches(installed);
}catch(...){return 0;}
bool attach(){
    std::lock_guard guard(inventory::setupMutex);
    auto base=settings::verifiedGame();
    unsigned char bytes[site.length]{};
    if(!base || !inventory::read(base+site.rva,bytes,sizeof bytes) || memcmp(bytes,site.expected,sizeof bytes))return false;
    auto status=MH_Initialize();
    if(status!=MH_OK && status!=MH_ERROR_ALREADY_INITIALIZED)return false;
    auto target=reinterpret_cast<void*>(base+site.rva);
    if(MH_CreateHook(target,(void*)dispatch,(void**)&original)!=MH_OK)return false;
    if(MH_EnableHook(target)==MH_OK)return true;
    MH_RemoveHook(target);
    return false;
}
uint32_t add(void* token,int32_t order,HybridMapCallback before,HybridMapCallback after,void* context,
             bool (*check)(bool),bool (*install)())try{
    if(!before && !after)return 0;
    std::lock_guard serial(setup);
    std::unique_lock lock(gate);
    auto e=live(token);
    if(!e)return 0;
    if(!installed){
        if(hooks.contains(site.point)){
            if(logger)logger("MapUpdate","claim conflict RVA=D9CF60");
            return 0;
        }
        owner.id="HybridAPI";owner.state=Ready;
        hooks.emplace(site.point,&owner);
        lock.unlock();
        try{installed=check(false) && install();}catch(...){installed=false;}
        lock.lock();
        if(!installed)hooks.erase(site.point);
        dirtySnapshot();
        if(!installed){
            if(logger)logger("MapUpdate","entry check or install failed RVA=D9CF60");
            return 0;
        }
        if(logger)logger("MapUpdate","shared hook installed RVA=D9CF60");
    }
    lock.unlock();
    if(!check(true)){
        if(logger)logger("MapUpdate","unexpected owner or detour RVA=D9CF60");
        return 0;
    }
    lock.lock();
    if(live(token)!=e)return 0;
    std::lock_guard guard(subscriptions);
    Watch* freeSlot=nullptr;
    for(auto& w:slots){
        if(w.entry==e)return 0;
        if(!w.entry && !freeSlot)freeSlot=&w;
    }
    if(!freeSlot)return 0;
    *freeSlot={e,order,before,after,context,e->state==Ready};
    return 1;
}catch(...){return 0;}
uint32_t subscribe(void* token,int32_t order,HybridMapCallback before,HybridMapCallback after,void* context){
    return add(token,order,before,after,context,matches,attach);
}
uint32_t unsubscribe(void* token){
    if(!token)return 0;
    std::lock_guard guard(subscriptions);
    for(auto& w:slots)if(w.entry==token){
        w.retiring=true;
        if(w.active)return 0;
        w={};
        return 1;
    }
    return 0;
}
const HybridMapUpdate service{sizeof(HybridMapUpdate),1,available,subscribe,unsubscribe};
}
