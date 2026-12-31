// SPDX-License-Identifier: MIT
#pragma once
#include "../../sdk/Hybrid.h"
#include <cstdio>
namespace arrival {
inline const HybridArchives* api(const HybridServices* s){
    if(!s || s->size<160)return nullptr;
    auto a=s->archives;
    return a && a->version==1 && a->size>=96 && a->state &&
           a->registerEffect && a->resolveEffect ? a : nullptr;
}
// Game thread after transfer. Load ids.pack through your own scene logic on Ready.
inline HybridNativeKeyState prepare(const HybridServices* s, void* token, HybridEffectIds& ids){
    ids={sizeof(HybridEffectIds),0,0,0};
    auto a=api(s);
    if(!a || !token)return HybridNativeKeyState::Unsupported;
    switch(a->state(token)){
    case HybridArchiveState::Reserved:
    case HybridArchiveState::Armed:
    case HybridArchiveState::Dispatching:return HybridNativeKeyState::Pending;
    case HybridArchiveState::Transferred:
        return a->registerEffect(token,"FX/Arrival","ExampleMod/FX/Event",&ids);
    default:return HybridNativeKeyState::Invalid;
    }
}
// Only call for your own verified actor and trigger. Resolve anew for each request.
inline uint32_t select(const HybridServices* s,void* token,uint32_t pack,uint32_t original){
    auto a=api(s);
    auto id=a && token && pack ? a->resolveEffect(token,pack) : 0;
    return id ? id : original;
}
struct Sample {
    uint32_t cast,guardian,actor,motion,ms,source,kind,effect,slots,emitters,size,verified;
    uint64_t fnv;
    uint32_t submitted,created;
};
// Single writer. Record stable numeric identifiers only. Flush off the game thread
// after the producer stops. A full buffer never overwrites earlier observations.
struct Capture {
    Sample rows[512]{};
    unsigned used{},lost{};
    void add(const Sample& row){
        if(used<512)rows[used++]=row;
        else ++lost;
    }
    bool write(std::FILE* f) const {
        if(!f || std::fputs("cast,guardian,actor,motion,ms,source,kind,effect,slots,emitters,size,verified,fnv,submitted,created\n",f)<0)return false;
        for(unsigned i=0;i<used;++i){
            auto& r=rows[i];
            if(std::fprintf(f,"%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%llu,%u,%u\n",
              r.cast,r.guardian,r.actor,r.motion,r.ms,r.source,r.kind,r.effect,r.slots,
              r.emitters,r.size,r.verified,static_cast<unsigned long long>(r.fnv),r.submitted,r.created)<0)return false;
        }
        return std::fflush(f)==0 && !lost;
    }
};
}
