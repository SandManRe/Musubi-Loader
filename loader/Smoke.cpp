// SPDX-License-Identifier: MPL-2.0
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#define DIRECTINPUT_VERSION 0x0800
#include <windows.h>
#include <dinput.h>
#include <cstdio>
DWORD WINAPI StartLoader(void*);
int main(int argc,char**){
    auto m=LoadLibraryW(L".\\dinput8.dll");
    if(!m)return 1;
    const char* names[]={"DirectInput8Create","DllCanUnloadNow","DllGetClassObject","DllRegisterServer","DllUnregisterServer"};
    for(unsigned i=0;i<5;++i){
        auto fn=GetProcAddress(m,names[i]);
        if(!fn||fn!=GetProcAddress(m,MAKEINTRESOURCEA(i+1)))return 2;
    }
    auto create=reinterpret_cast<decltype(&DirectInput8Create)>(GetProcAddress(m,names[0]));
    IDirectInput8W* input{};
    auto result=create(GetModuleHandleW(nullptr),DIRECTINPUT_VERSION,IID_IDirectInput8W,(void**)&input,nullptr);
    if(FAILED(result)||!input){printf("DirectInput error %lx\n",result);return 3;}
    input->Release();
    if(GetFileAttributesW(L"MusubiLoader.log")!=INVALID_FILE_ATTRIBUTES)return 4;
    if(StartLoader(nullptr)!=(argc==2?2u:0u))return 5;
    if(GetModuleHandleW(L"Invalid.dll")||GetModuleHandleW(L"Ordered.dll")||
        GetModuleHandleW(L"Standalone.dll")||GetModuleHandleW(L"Extension.dll"))return 6;
    if(argc==2&&GetModuleHandleW(L"AutoPickup.dll"))return 7;
    if(argc==1){
        auto limit=GetTickCount64()+5000;
        while(GetFileAttributesW(L"MusubiStatus.json")==INVALID_FILE_ATTRIBUTES){
            if(GetTickCount64()>=limit)return 8;
            Sleep(10);
        }
    }
    return 0;
}
