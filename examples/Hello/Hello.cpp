// SPDX-License-Identifier: MIT
// Copyright (c) 2026 SandManRe
#include "Hybrid.h"

namespace {
constexpr char id[] = "Hello";

// 只检查需要用到的前缀，旧宿主没有注册表时仍能打招呼。
bool listed(const HybridHost* host) noexcept {
    if (host->size < offsetof(HybridHost, services) + sizeof(host->services))
        return false;
    const auto* s = host->services;
    if (!s || s->size < offsetof(HybridServices, registry) + sizeof(s->registry)
        || s->version != 1)
        return false;
    const auto* r = s->registry;
    if (!r || r->size < offsetof(HybridRegistry, find) + sizeof(r->find)
        || r->version != 1 || !r->find)
        return false;
    HybridModInfo info{};
    info.size = sizeof(info);
    return r->find(id, &info) != 0;
}

uint32_t start(const HybridHost* host) noexcept {
    if (!host || host->size < offsetof(HybridHost, log) + sizeof(host->log)
        || host->abi != HYBRID_ABI || !host->complete)
        return 0;

    if (host->log) {
        host->log(id, "Hello from Musubi");
        if (listed(host))
            host->log(id, "Registry found Hello");
    }
    host->complete(host->token, 1);
    return 1;
}
}

extern "C" __declspec(dllexport) const HybridPlugin* MusubiQueryV1() noexcept {
    static const HybridPlugin plugin{sizeof(HybridPlugin), HYBRID_ABI, id, nullptr, start};
    return &plugin;
}
