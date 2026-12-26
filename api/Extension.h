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
