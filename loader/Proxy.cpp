// SPDX-License-Identifier: MPL-2.0
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include <windows.h>
#include <cwchar>
DWORD WINAPI StartLoader(void*);
static HMODULE systemInput() {
    wchar_t path[MAX_PATH];
    constexpr wchar_t suffix[]=L"\\dinput8.dll";
    auto n=GetSystemDirectoryW(path,MAX_PATH);
    if(!n||n>MAX_PATH-sizeof(suffix)/sizeof(wchar_t))return nullptr;
    memcpy(path+n,suffix,sizeof suffix);
    return LoadLibraryExW(path,nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
}
static FARPROC resolve(const char* name) {
    static HMODULE input=systemInput();
    return input?GetProcAddress(input,name):nullptr;
}
#define FORWARD(name,args,call) \
extern "C" HRESULT WINAPI Proxy##name args { \
    auto fn = reinterpret_cast<decltype(&Proxy##name)>(resolve(#name)); \
    return fn ? fn call : E_FAIL; \
}
FORWARD(DirectInput8Create,(HINSTANCE h,DWORD v,REFIID i,void** p,void* u),(h,v,i,p,u))
FORWARD(DllGetClassObject,(REFCLSID c,REFIID i,void** p),(c,i,p))
FORWARD(DllCanUnloadNow,(),())
FORWARD(DllRegisterServer,(),())
FORWARD(DllUnregisterServer,(),())
BOOL WINAPI DllMain(HINSTANCE h,DWORD reason,LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        // Process attach runs once. Keep the path off every thread notification stack.
        static wchar_t exe[32768];
        auto n = GetModuleFileNameW(nullptr,exe,32768);
        auto leaf=n && n<32768 ? wcsrchr(exe,L'\\') : nullptr;
        if (leaf && !_wcsicmp(leaf+1,L"nioh2.exe")) {
            HMODULE pinned{};
            if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,
                    reinterpret_cast<LPCWSTR>(h),&pinned)) {
                HANDLE t = CreateThread(nullptr,0,StartLoader,nullptr,0,nullptr);
                if (t) CloseHandle(t);
            }
        }
    }
    return TRUE;
}
