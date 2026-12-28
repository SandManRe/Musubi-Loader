// SPDX-License-Identifier: MPL-2.0
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

namespace gamepad {
using Phase=HybridPadPhase;
using Sample=HybridPadState;
using Reader=DWORD(WINAPI*)(DWORD,void*);
struct Slot {
    Entry* owner{};
    Phase phase{};
    HybridPadFilter fn{};
    void* context{};
    std::atomic_bool active{};
};
std::array<Slot,32> slots{};
std::atomic<unsigned> used{};
Reader original{};
uintptr_t image{},limit{};
std::mutex installation;
thread_local bool inside{};
// Called under the lifecycle lock. Published callbacks never change address.
void changed(const Entry& e){
    for(unsigned i=0;i<used.load();++i)
        if(slots[i].owner==&e)slots[i].active.store(e.state==Ready);
}
DWORD dispatch(DWORD index,Sample& state,DWORD result){
    const unsigned end=used.load();
    uint32_t capture=0;
    for(auto phase:{Phase::Capture,Phase::Gesture,Phase::Output}){
        if(phase==Phase::Gesture)shortcuts::process(index,state,capture || result!=ERROR_SUCCESS);
        if(phase==Phase::Output && capture==2){state={};return ERROR_SUCCESS;}
        for(unsigned i=0;i<end;++i){
            auto& slot=slots[i];
            if(slot.phase!=phase || !slot.active.load())continue;
            const bool cancel=capture || result!=ERROR_SUCCESS;
            Sample candidate=state;
            try{
                const auto value=slot.fn(slot.context,index,&candidate,result,cancel);
                if(phase==Phase::Capture){
                    if(value<=2 && value>capture)capture=value;
                }else if(phase==Phase::Output || !cancel){
                    state=candidate;result=value;
                }
            }catch(...){slot.active.store(false);}
        }
    }
    return result;
}
DWORD WINAPI poll(DWORD index,void* data){
    const auto caller=reinterpret_cast<uintptr_t>(_ReturnAddress());
    auto result=original(index,data);
    if(inside || !data || index>3 || caller<image || caller>=limit)return result;
    DWORD error=GetLastError();
    inside=true;
    Sample state{};
    if(result==ERROR_SUCCESS)std::memcpy(&state,data,sizeof state);
    result=dispatch(index,state,result);
    if(result==ERROR_SUCCESS)std::memcpy(data,&state,sizeof state);
    inside=false;
    SetLastError(error);
    return result;
}
bool install(){
    std::lock_guard lock(installation);
    static bool installed{};
    if(installed)return true;
    auto exe=GetModuleHandleW(nullptr);
    auto dos=reinterpret_cast<const IMAGE_DOS_HEADER*>(exe);
    if(!dos || dos->e_magic!=IMAGE_DOS_SIGNATURE)return false;
    image=reinterpret_cast<uintptr_t>(exe);
    auto nt=reinterpret_cast<const IMAGE_NT_HEADERS64*>(image+dos->e_lfanew);
    if(nt->Signature!=IMAGE_NT_SIGNATURE)return false;
    image+=nt->OptionalHeader.BaseOfCode;
    limit=image+nt->OptionalHeader.SizeOfCode;
    auto dll=LoadLibraryExW(L"xinput1_4.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
    auto target=dll?reinterpret_cast<void*>(GetProcAddress(dll,"XInputGetState")):nullptr;
    if(!target)return false;
    auto status=MH_Initialize();
    if(status!=MH_OK && status!=MH_ERROR_ALREADY_INITIALIZED)return false;
    if(MH_CreateHook(target,reinterpret_cast<void*>(&poll),reinterpret_cast<void**>(&original))!=MH_OK)return false;
    if(MH_EnableHook(target)!=MH_OK){MH_RemoveHook(target);return false;}
    installed=true;
    return true;
}
uint32_t bindFilter(void* token,Phase phase,HybridPadFilter fn,void* context){
    if(!fn || phase<Phase::Capture || phase>Phase::Output)return 0;
    {std::lock_guard lock(gate);if(!live(token))return 0;}
    if(!install())return 0;
    std::lock_guard lock(gate);
    auto owner=live(token);
    if(!owner)return 0;
    unsigned n=used.load();
    for(unsigned i=0;i<n;++i){
        auto& s=slots[i];
        if(s.owner==owner && s.phase==phase)return s.fn==fn && s.context==context;
    }
    if(n>=slots.size())return 0;
    auto& s=slots[n];
    s.owner=owner;s.phase=phase;s.fn=fn;s.context=context;s.active.store(owner->state==Ready);
    used.store(n+1);
    return 1;
}
const HybridGamepad service{sizeof(HybridGamepad),1,bindFilter};
}
