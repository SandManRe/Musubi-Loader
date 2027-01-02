// SPDX-License-Identifier: MIT
#pragma once
#include "Hybrid.h"

namespace example_map {
enum class Result { Shared, LegacyHost, Invalid, Unavailable, Rejected };

// One static object per plugin. Call attach once during initialization.
// A rejected subscription must never be followed by a private hook.
struct Client {
    const HybridMapUpdate* api{};
    void* token{};
    Result attach(const HybridHost* host, HybridMapCallback before,
                  HybridMapCallback after, void* context, int32_t order=0) noexcept {
        if(token || (!before && !after) || !host ||
           host->size<offsetof(HybridHost,services)+sizeof(host->services) ||
           host->abi!=HYBRID_ABI || !host->token)return Result::Invalid;
        auto s=host->services;
        if(!s || s->size<8 || s->version!=1)return Result::Invalid;
        if(s->size<=offsetof(HybridServices,mapUpdate))return Result::LegacyHost;
        auto m=HybridGetMapUpdate(s);
        if(!m)return Result::Invalid;
        if(!m->available())return Result::Unavailable;
        if(!m->subscribe(host->token,order,before,after,context))return Result::Rejected;
        api=m;
        token=host->token;
        return Result::Shared;
    }
    // Call outside callbacks. If false, keep this object and context, retry later.
    bool detach() noexcept {
        if(!token)return true;
        if(!api->unsubscribe(token))return false;
        token=nullptr;
        api=nullptr;
        return true;
    }
};
}
