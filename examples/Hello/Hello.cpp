// SPDX-License-Identifier: MIT
// Copyright (c) 2026 SandManRe

#include "Hybrid.h"

static uint32_t start(const HybridHost* host) {
    if (!host || host->size < 40 || host->abi != HYBRID_ABI || !host->complete)
        return 0;
    if (host->log) host->log("Hello", "Hello from Musubi");
    host->complete(host->token, 1);
    return 1;
}

extern "C" __declspec(dllexport) const HybridPlugin* MusubiQueryV1() {
    static const HybridPlugin plugin{sizeof(HybridPlugin), HYBRID_ABI, "Hello", nullptr, start};
    return &plugin;
}
