// SPDX-License-Identifier: MPL-2.0
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once
#include "Hybrid.h"
#include <windows.h>

// V1 is append-only. No C++ objects are passed across DLL boundaries.
struct HybridPlatform {
    uint32_t size,version;
    bool (*add)(const char*);
    void (*update)(const char*,HybridState);
    void (*advance)(uint32_t);
    bool (*hasEarly)();
    uint32_t (*signal)(HybridMilestone); // optional tail, size >= 48
};
using QueryPlatform = const HybridPlatform* (*)();
using LoadModuleFn = HMODULE (*)(const wchar_t*);
using StandaloneBatch = void (*)();
using ScheduleExtension = bool (*)(ULONGLONG,StandaloneBatch);
using PrepareExtension = bool (*)(const wchar_t* exe,const wchar_t* ini,
    const HybridPlatform*,LoadModuleFn,HybridLog);
