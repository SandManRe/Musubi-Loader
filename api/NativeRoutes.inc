// SPDX-License-Identifier: MPL-2.0
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

// Physical owner and dispatch entry. No dependency on a gameplay plugin's token.
namespace dbHost::fallback {
    bool blocked(uint32_t);
    const wchar_t* label(uint32_t,uint32_t);
}
namespace nativeRoutes {
using U=uintptr_t;
using Backend=HybridNativeBackend;
using Handler=HybridNativeHandler;
Entry owner{};
std::atomic<unsigned> active{};
std::set<Entry*> holders;
Backend legacy{},native{};
HybridNativeBackendV2 policy{};
std::mutex startLock;
bool starting{},broken{},sealedReservations{},committed{};
constexpr const char* points[]{"ItemUseRequest","ItemUseRate","TextLookup"};
constexpr unsigned indices[]{5,3,0};
uint32_t channels(){return active.load();}
struct Call {void* motion;const HybridItemUse* use;Handler handler{};bool done{};};
thread_local Call* frame{};
thread_local bool inRate{},inText{};
uint32_t select(const HybridItemUse* u,Handler handler){
    if(!handler || !frame || frame->use!=u || frame->handler || frame->done)return 0;
    frame->handler=handler;return 1;
}
uint32_t forward(void* ctx){
    auto& c=*static_cast<Call*>(ctx);
    if(c.done || frame!=&c)return 0;
    c.done=true;
    if(c.handler)return c.handler(U(c.motion),c.use);
    auto& u=*c.use;
    return (legacy.request?legacy.request:native.request)(c.motion,u.itemId,int32_t(u.slot),u.quantity,uint8_t(u.flags));
}
template<class T>T field(void* obj,size_t off){
    T v{};std::memcpy(&v,static_cast<char*>(obj)+off,sizeof v);return v;
}
uint8_t routeRequest(void* motion,uint32_t id,int32_t slot,uint32_t n,uint8_t flags){
    if(active && motion && (dbHost::fallback::blocked(id) || nativeRules::denied(id)))return 0;
    if(active && policy.protects && policy.protects(id))
        return legacy.request(motion,id,slot,n,flags);
    if(frame || !motion || !active)return native.request(motion,id,slot,n,flags);
    HybridItemUse u{sizeof u,id,uint32_t(slot),n,flags,0,field<U>(motion,0x50)};
    Call call{motion,&u};
    struct Reset {~Reset(){frame=nullptr;}} reset;
    frame=&call;
    return uint8_t(gameplay::request(&owner,&u,forward,&call));
}
#include "Decision.inc"
#include "TraceApi.inc"
float rate(void* m){
    if(inRate || !m || !active)return native.rate(m);
    struct Guard {Guard(){inRate=true;}~Guard(){inRate=false;}} guard;
    HybridItemUse u{sizeof u,field<uint32_t>(m,0x448),field<uint32_t>(m,0x44c),
        field<uint32_t>(m,0x450),field<uint8_t>(m,0x454),0,field<U>(m,0x50)};
    if(u.actor && u.itemId)inventory::read(field<U>(m,0x58),&u.actionId,sizeof u.actionId);
    if(policy.protects && policy.protects(u.itemId)){
        auto scale=policy.factor(&u);
        if(scale==UINT32_MAX){auto v=native.rate(m);return measured(u,HybridSpeedPath::Original,v,v);}
        if(!scale || scale>4){auto v=legacy.rate(m);return measured(u,HybridSpeedPath::Legacy,v,v);}
        float raw=native.rate(m);
        float out=raw>0 && std::isfinite(raw*scale)?raw*scale:raw;
        policy.sample(&u,raw,out);
        return measured(u,HybridSpeedPath::Provider,raw,out);
    }

    float raw=(legacy.rate?legacy.rate:native.rate)(m);
    float out=u.actor && u.itemId?gameplay::rate(&owner,&u,raw):raw;
    return measured(u,legacy.rate?HybridSpeedPath::Legacy:HybridSpeedPath::Original,raw,out);
}
const wchar_t* fallbackText(void* m,uint32_t key){
    if(auto text=dbHost::fallback::label(key,field<uint32_t>(m,0xe98)))return text;
    if(auto result=nativeRules::text(key))return result;
    return (legacy.text?legacy.text:native.text)(m,key);
}
const wchar_t* text(void* m,uint32_t key){
    if(inText || !m || !active)return native.text(m,key);
    struct Guard {Guard(){inText=true;}~Guard(){inText=false;}} guard;
    return textRoute::dispatch(&owner,m,field<uint32_t>(m,0xe98),key,fallbackText);
}
uint32_t reserve(void* token){
    std::lock_guard lock(gate);
    auto e=live(token);
    return e && !sealedReservations && !starting && !active && !broken && holders.insert(e).second;
}
uint32_t release(void* token,const Backend* backend){
    std::lock_guard lock(gate);
    auto e=live(token);
    if(!e || !holders.contains(e))return 0;
    if(backend){
        if(backend->size<sizeof(Backend) || (backend->version!=1 && backend->version!=2) ||
           (!backend->request && !backend->text && !backend->rate) ||
           (backend->request && legacy.request) || (backend->rate && legacy.rate) ||
           (backend->text && legacy.text))return 0;
        if(backend->version==2){
            if(backend->size<sizeof(HybridNativeBackendV2) || !backend->request || !backend->rate)return 0;
            auto v=reinterpret_cast<const HybridNativeBackendV2*>(backend);
            if(!v->protects || !v->factor || !v->sample)return 0;
            policy=*v;
        }
        if(backend->request)legacy.request=backend->request;
        if(backend->rate)legacy.rate=backend->rate;
        if(backend->text)legacy.text=backend->text;
        // prepare already observed an idle pump and the last holder. No new
        // reservation can be admitted. A later unrelated pump cannot defer commit.
        committed=sealedReservations && holders.size()==1;
    }
    if(sealedReservations && holders.size()==1)committed=true;
    holders.erase(e);return 1;
}
bool claim(){
    std::lock_guard lock(gate);
    std::unique_lock itemLock(gameplay::mutex);
    std::unique_lock textLock(textRoute::routes);
    if(gameplay::providers[0] || gameplay::providers[1] || textRoute::provider)return false;
    for(auto p:points)if(hooks.contains(p))return false;
    owner.id="HybridAPI";owner.state=Ready;
    for(auto p:points)hooks.emplace(p,&owner);
    gameplay::providers[0]=gameplay::providers[1]=textRoute::provider=&owner;
    return true;
}
void unclaim(){
    std::lock_guard lock(gate);
    std::unique_lock itemLock(gameplay::mutex);
    std::unique_lock textLock(textRoute::routes);
    for(auto p:points)hooks.erase(p);
    gameplay::providers[0]=gameplay::providers[1]=textRoute::provider=nullptr;
}
// Only remove trampolines which have never been published to game threads.
// Disabled, previously visible entries retain their storage until process exit.
bool install(void* const targets[3]){
    std::lock_guard guard(inventory::setupMutex);
    auto status=MH_Initialize();
    if(status!=MH_OK && status!=MH_ERROR_ALREADY_INITIALIZED)return false;
    void* funcs[]{(void*)request,(void*)rate,(void*)text};
    void** prev[]{(void**)&native.request,(void**)&native.rate,(void**)&native.text};
    unsigned made=0,visible=0;
    auto discard=[&]{
        while(made>visible){
            --made;
            if(MH_RemoveHook(targets[made])==MH_OK)*prev[made]=nullptr;
            else if(logger)logger("native-remove-failed",points[made]);
        }
    };
    for(;made<3;++made)if(MH_CreateHook(targets[made],funcs[made],prev[made])!=MH_OK){
        discard();return false;
    }
    if(!claim()){discard();return false;}
    for(;visible<3;++visible){
        if(MH_EnableHook(targets[visible])!=MH_OK){
            discard();
            bool clean=true;
            for(unsigned j=visible;j;--j)if(MH_DisableHook(targets[j-1])!=MH_OK){
                clean=false;if(logger)logger("native-disable-failed",points[j-1]);
            }
            if(clean)unclaim();
            if(visible && logger)logger("native-retained","disabled or uncertain; process lifetime");
            return false;
        }
    }
    active=7;std::lock_guard lock(gate);dirtySnapshot();return true;
}
// The final preparer seals reservations. Other holders can always release.
// A second finalizer is refused rather than waiting on each other.
Entry* finalizer{};
uint32_t prepare(void* token){
    std::lock_guard lock(gate);
    auto e=live(token);
    if(!e || !holders.contains(e) || broken || active || starting)return UINT32_MAX;
    std::erase_if(holders,[](Entry* h){return h->state==Failed || h->state==Blocked;});
    if(!holders.contains(e))return UINT32_MAX;
    if(finalizer && !holders.contains(finalizer))finalizer=nullptr;
    if(finalizer && finalizer!=e)return UINT32_MAX;
    finalizer=e;
    if(holders.size()!=1 || pumping)return 0;
    sealedReservations=true;
    return 1;
}
uint32_t activate()try{
    std::lock_guard guard(startLock);
    {
        std::lock_guard lock(gate);
        if(active)return active;
        if(broken)return UINT32_MAX;
        std::erase_if(holders,[](Entry* e){return e->state==Failed || e->state==Blocked;});
        if(!holders.empty() || (pumping && !committed))return 0;
        starting=true;
    }
    bool valid=true;
    auto base=settings::verifiedGame();
    void* targets[3]{};
    for(unsigned i=0;i<3 && base;i++){
        auto& q=hookQuery::sites[indices[i]];
        unsigned char buf[16]{};
        auto p=base+q.rva;
        if(!inventory::read(p,buf,q.length) || std::memcmp(buf,q.expected,q.length)){
            if(logger)logger("native-entry-conflict",points[i]);
            valid=false;
        }
        targets[i]=(void*)p;
    }
    auto ok=base && valid && install(targets);
    {std::lock_guard lock(gate);starting=false;broken=!ok;if(!ok){legacy={};policy={};}}
    if(ok)motion::bind(nullptr,nullptr);
    if(logger)logger("native-routes",ok?"MusubiAPI request=1 rate=1 text=1":"not installed");
    return ok?7:UINT32_MAX;
}catch(...){
    std::lock_guard lock(gate);
    starting=false;broken=true;
    if(logger)logger("native-exception","no reinstallation");
    return UINT32_MAX;
}
uint32_t currentUse(HybridUseContext* out){
    if(!out || out->size<sizeof(*out) || !decision::context.seq)return 0;
    const auto& c=decision::context;
    *out={sizeof(*out),c.item,c.seq,c.actor};return 1;
}
const HybridNativeRoutes service{sizeof(HybridNativeRoutes),1,channels,select,reserve,release,activate,motion::add,motion::ready,motion::bind,prepare,2,observeUse,decision::subscribe,currentUse,nativeRules::add,windowTick::observe};
}
