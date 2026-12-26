// SPDX-License-Identifier: MIT
// Copyright (c) 2026 SandManRe

#pragma once
#include <stdint.h>
// Exactly one callback per entry. Binding is exclusive per (kind,key).
// Callbacks and any returned text live in process-resident modules.
struct HybridNativeRule {
 uint32_t size,key;
 uint32_t (*denyRequest)(uint32_t item);
 const wchar_t* (*fallbackText)(uint32_t key); // nullptr: pass, empty: suppress
 uint32_t (*selectMotion)(uint64_t actor,uint32_t requested); // 0: keep
};
static_assert(sizeof(HybridNativeRule)==32);
