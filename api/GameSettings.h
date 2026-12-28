// SPDX-License-Identifier: MPL-2.0
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once
#include "Hybrid.h"
#include <windows.h>
#include "GameCheck.h"
#include <xinput.h>
#pragma comment(lib,"bcrypt.lib")

namespace settings {
inline uint32_t face(HybridPadAction action,uint32_t swapped) {
    if (swapped>1) return 0;
    return (action==HybridPadAction::Confirm) != (swapped==1) ? XINPUT_GAMEPAD_A : XINPUT_GAMEPAD_B;
}
inline uint32_t center(HybridPadAction action,uint32_t mode,uint32_t binding) {
    if (mode<6) return action==HybridPadAction::Menu ? XINPUT_GAMEPAD_START : XINPUT_GAMEPAD_BACK;
    if (mode!=6) return 0;
    return binding==3 ? XINPUT_GAMEPAD_START : binding==0 ? XINPUT_GAMEPAD_BACK : 0;
}
inline uintptr_t verifiedGame() noexcept {
    try {
        wchar_t file[32768]{};
        auto n=GetModuleFileNameW(nullptr,file,32768);
        if (n && n<32768 && !_wcsicmp(game::fs::path(file).filename().c_str(),L"nioh2.exe") &&
            game::digest(file)==game::gameHash) return reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    } catch (...) {}
    return 0;
}
template<class T> bool read(uintptr_t address,T& out) {
    SIZE_T got{};
    return ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(address),&out,sizeof(out),&got) && got==sizeof(out);
}
inline uint32_t option(uintptr_t offset) {
    static const auto base=verifiedGame();
    uintptr_t p{},again{};
    uint32_t value{};
    if (base && read(base+0x1E66408,p) && p>=65536 && p<=UINTPTR_MAX-offset &&
        read(p+offset,value) && read(base+0x1E66408,again) && again==p) return value;
    return UINT32_MAX;
}
inline uint32_t button(HybridPadAction action) {
    using A=HybridPadAction;
    if (action==A::Confirm || action==A::Cancel) return face(action,option(0xB8CC));
    if (action!=A::Menu && action!=A::View) return 0;
    auto mode=option(0xDC);
    if (mode>6) mode=option(0xB8C0);
    return center(action,mode,mode==6 ? option(action==A::Menu?0x154:0x150) : 0);
}
inline int32_t level(uint32_t v) { return v<=10 ? static_cast<int32_t>(v) : -1; }
inline int32_t style(uint32_t v) { return v<=1 ? static_cast<int32_t>(v) : -1; }
inline int32_t voiceLevel() { return level(option(0xA8)); }
inline int32_t bgmLevel() { return level(option(0xA0)); }
inline int32_t seLevel() { return level(option(0xA4)); }
inline int32_t controllerStyle() { return style(option(0xFC)); }
}
inline const HybridGameSettings gameSettings{sizeof(HybridGameSettings),1,settings::button,
    settings::voiceLevel,settings::bgmLevel,settings::seLevel,settings::controllerStyle};
