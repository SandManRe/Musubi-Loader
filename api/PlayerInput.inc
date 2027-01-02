// SPDX-License-Identifier: MPL-2.0
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

namespace playerInput {
using State=HybridInputState;
using Update=HybridInputUpdate;
constexpr uintptr_t rva=0x871d70;
constexpr unsigned char signature[]={0x40,0x55,0x53,0x57,0x48,0x8d,0x6c,0x24,0xb9,0x48,0x81,0xec,
    0xb0,0,0,0,0x48,0x8b,5,0x71,0x2c,0x53,1,0x48};
Entry* reserved{};
ULONGLONG deadline{};
Update wrapper{},original{};
uintptr_t base{};
bool installing{};
State phase=State::Pending;
std::atomic_bool reported{};
struct Frame {uintptr_t input;bool called;};
thread_local Frame* current{};
void next(uintptr_t input){
    auto f=current;
    if(!f||f->called||input!=f->input)return;
    f->called=true;
    original(input);
}
uintptr_t ptr(uintptr_t at){
    uintptr_t p{};
    return at>=65536 && settings::read(at,p)?p:0;
}
void publishLocal(uintptr_t input) try {
    auto player=ptr(base+0x1e661d0);
    if(!player||!input||ptr(ptr(ptr(player+0x260)+8)+0x10)!=input)return;
    hybrid14::PlayerInput data{GetTickCount64(),0,0};
    if(!settings::read(input+0x50,data.trigger)||!settings::read(input+0x58,data.held))return;
    std::vector<Listener> targets;
    {
        std::lock_guard lock(gate);
        auto it=listeners.find(hybrid14::inputTopic);
        if(it!=listeners.end())for(auto l:it->second)if(l.owner->state==Ready)targets.push_back(l);
    }
    if(!reported.exchange(true))logger("PlayerInput.v1","first-local-input owner=MusubiAPI");
    for(auto l:targets)try{l.fn(l.context,l.modernInput?"MusubiAPI":"HybridAPI",hybrid14::inputTopic,&data,sizeof(data));}
        catch(...){logger("listener-exception",l.owner->id);}
}catch(...){}
void update(uintptr_t input){
    if(current){original(input);return;}
    auto before=GetLastError();
    Update fn{};
    {
        std::lock_guard lock(gate);
        if(reserved&&reserved->state==Ready)fn=wrapper;
    }
    Frame frame{input,false};
    current=&frame;
    SetLastError(before);
    if(fn)try{fn(input);}catch(...){logger("input-wrapper","exception");}
    if(!frame.called){SetLastError(before);next(input);}
    auto after=GetLastError();
    publishLocal(input);
    current=nullptr;
    SetLastError(after);
}
uint32_t reserve(void* token){
    std::lock_guard lock(gate);
    auto e=live(token);
    if(!e||e->state!=Starting||reserved||installing||phase!=State::Pending)return 0;
    reserved=e;
    // Bound preflight only. Never hold the physical entry on failed startup.
    deadline=GetTickCount64()+35000;
    return 1;
}
uint32_t bind(void* token,Update fn,Update* out){
    std::lock_guard lock(gate);
    if(!fn||!out||!reserved||live(token)!=reserved||wrapper||installing||phase!=State::Pending)return 0;
    *out=&next;
    wrapper=fn;
    return 1;
}
#ifdef INPUT_FIXTURE
uintptr_t fixtureBase{};
#endif
State attach(){
#ifdef INPUT_FIXTURE
    auto image=fixtureBase;
#else
    static auto image=settings::verifiedGame();
#endif
    if(!image)return State::Unsupported;
    auto p=(void*)(image+rva);
    std::lock_guard guard(inventory::setupMutex);
    unsigned char bytes[sizeof signature]{};
    MEMORY_BASIC_INFORMATION mi{};
    if(!VirtualQuery(p,&mi,sizeof mi)||mi.State!=MEM_COMMIT||!(mi.Protect&0xf0)||
       (mi.Protect&PAGE_GUARD)||!settings::read(image+rva,bytes))return State::Pending;
    if(memcmp(bytes,signature,sizeof bytes)){
        if(bytes[0]==0xe9||bytes[0]==0xeb||(bytes[0]==0xff&&bytes[1]==0x25))return State::Conflict;
        return State::Pending;
    }
    auto code=MH_Initialize();
    if(code!=MH_OK&&code!=MH_ERROR_ALREADY_INITIALIZED)return State::Failed;
    base=image;
    if(MH_CreateHook(p,(void*)update,(void**)&original)!=MH_OK)return State::Failed;
    if(!settings::read(image+rva,bytes)||memcmp(bytes,signature,sizeof bytes)||MH_EnableHook(p)!=MH_OK){
        MH_RemoveHook(p);return State::Failed;
    }
    return State::Active;
}
State activate(void* token){
    {
        std::lock_guard lock(gate);
        if(!live(token))return State::Failed;
        if(phase!=State::Pending)return phase;
        if(pumping||installing)return State::Pending;
        if(reserved && (!live(reserved)||(!wrapper&&GetTickCount64()>=deadline))){
            reserved=nullptr;wrapper=nullptr;
        }
        if(reserved&&!wrapper)return State::Pending;
        installing=true;
    }
    auto s=attach();
    {
        std::lock_guard lock(gate);
        phase=s;installing=false;
        if(s!=State::Pending)dirtySnapshot();
    }
    if(s!=State::Pending)logger("PlayerInput.v1",s==State::Active?"owner=MusubiAPI rva=871D70":
        s==State::Conflict?"signature-conflict":s==State::Unsupported?"unsupported-game":"install-failed");
    return s;
}
const HybridPlayerInput service{sizeof(HybridPlayerInput),1,activate,reserve,bind};
}
