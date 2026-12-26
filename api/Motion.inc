// SPDX-License-Identifier: MPL-2.0
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

namespace motion {
using Fn=HybridMotionOriginal;
struct Watch {Entry* owner;HybridMotionObserver fn;void* context;bool needsOriginal;};
std::vector<Watch> watchers;
std::atomic<std::shared_ptr<const std::vector<Watch>>> observers;
Entry owner{};
Fn original{},fallback{};
bool sealed{},attempted{};
std::mutex setup;
void changed(Entry& e){
    if(e.state!=Ready && e.state!=Failed && e.state!=Blocked)return;
    if(std::none_of(watchers.begin(),watchers.end(),[&](auto& w){return w.owner==&e;}))return;
    std::erase_if(watchers,[](auto& w){return w.owner->state==Failed || w.owner->state==Blocked;});
    auto next=std::make_shared<std::vector<Watch>>();
    for(auto& w:watchers)if(w.owner->state==Ready)next->push_back(w);
    observers.store(next);
}
uint32_t add(void* token,HybridMotionObserver fn,void* ctx,uint32_t needs){
    std::lock_guard lock(gate);
    auto e=live(token);
    if(!e || !fn || needs>1 || (needs && (sealed || e->state!=Starting)))return 0;
    for(auto& w:watchers)if(w.owner==e && w.fn==fn && w.context==ctx)return 0;
    watchers.push_back({e,fn,ctx,needs!=0});changed(*e);return 1;
}
bool prepared(){
    if(pumping&&!sealed)return false;
    for(auto& w:watchers)if(w.needsOriginal && w.owner->state!=Ready)return false;
    return true;
}
uint32_t ready(void* token){
    std::lock_guard lock(gate);
    if(!live(token) || !prepared())return 0;
    sealed=true;return 1;
}
uintptr_t dispatch(void* m,uint32_t id,uintptr_t arg){
    thread_local bool inside{};
    auto next=fallback?fallback:original;
    if(inside || !m)return original(m,id,arg);
    struct Reset{bool& flag;~Reset(){flag=false;}} reset{inside};
    inside=true;
    auto list=observers.load();
    if(list && !list->empty()){
        HybridMotionRequest event{sizeof event,id,uintptr_t(m),0};
        inventory::read(uintptr_t(m)+0x50,&event.actor,sizeof event.actor);
        for(auto& w:*list)try{w.fn(w.context,&event);}catch(...){}
    }
    return next(m,nativeRules::motion(m,id),arg);
}
bool install(void* target,Fn legacy){
    std::lock_guard guard(inventory::setupMutex);
    auto result=MH_Initialize();
    if(result!=MH_OK && result!=MH_ERROR_ALREADY_INITIALIZED)return false;
    if(MH_CreateHook(target,(void*)dispatch,(void**)&original)!=MH_OK)return false;
    fallback=legacy;
    if(MH_EnableHook(target)!=MH_OK){MH_RemoveHook(target);return false;}
    return true;
}
uint32_t bind(void* token,Fn legacy){
    std::lock_guard guard(setup);
    {
        std::lock_guard lock(gate);
        if(attempted || !prepared() || hooks.contains("MotionSelector"))return 0;
        if(token){if(!live(token) || !legacy || !sealed)return 0;}
        else if(watchers.empty()&&!nativeRules::needsMotion())return 0;
        sealed=attempted=true;
        owner.id="HybridAPI";owner.state=Ready;
        hooks.emplace("MotionSelector",&owner);
    }
    auto base=settings::verifiedGame();
    const auto& site=hookQuery::sites[8];
    unsigned char buf[14]{};
    auto at=base+site.rva;
    bool ok=base && inventory::read(at,buf,sizeof buf) && !memcmp(buf,site.expected,sizeof buf)
        && install((void*)at,legacy);
    {
        std::lock_guard lock(gate);
        if(!ok)hooks.erase("MotionSelector");
        dirtySnapshot();
    }
    if(logger)logger("motion-selector",ok?"MusubiAPI active":"original unavailable");
    return ok;
}
}
