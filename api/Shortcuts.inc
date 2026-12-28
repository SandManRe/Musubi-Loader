// SPDX-License-Identifier: MPL-2.0
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

namespace gamepad {bool install();}
namespace shortcuts {
using Mode=HybridShortcutMode;
using Kind=HybridShortcutKind;
using Result=HybridShortcutResult;
constexpr uint32_t validMask=0x3f3ff;
bool single(unsigned m){return m && !(m&(m-1)) && !(m&~validMask);}
struct Button {
    uint64_t stamp{},down{},sent{};
    bool armed{},tracking{},fired{},pending{};
    // Require a fresh release before rearming. An extra button cancels a tap
    // even if it is released before the original key.
    bool sample(const HybridShortcut& spec,unsigned mask,unsigned trigger,unsigned raw,uint64_t scope,uint64_t now){
        if(!scope||!mask){*this={};return false;}
        if(stamp!=scope){*this={};stamp=scope;}
        if(pending && (now-sent>500 || (raw&~mask)))pending=false;
        if(raw&~mask){tracking=armed=fired=false;return false;}
        if(tracking && raw!=mask){
            // A modifier may be released before the trigger.
            if(raw && spec.kind==Kind::Tap)return spec.consume && (raw&trigger) && now-down<spec.thresholdMs;
            if(fired && (raw&trigger))return spec.consume!=0;
            if(spec.kind==Kind::Tap && now-down<spec.thresholdMs){pending=true;sent=now;}
            tracking=fired=false;
        }
        if(!raw){armed=true;return false;}
        if(!tracking && armed && raw==mask){
            tracking=true;armed=pending=false;down=now;
        }
        if(!tracking)return false;
        if(spec.kind==Kind::Tap)return spec.consume && now-down<spec.thresholdMs;
        if(!fired && (spec.kind==Kind::Press || now-down>=spec.thresholdMs)){
            fired=pending=true;sent=now;
        }
        return spec.consume && (raw&trigger);
    }
};
struct Slot {
    Entry* owner{};
    HybridShortcut spec{};
    HybridShortcutInfo info{};
    unsigned physical{},trigger{};
    bool ready{};
    Button button[4]{};
    std::wstring key;
    void reset(){for(auto& b:button)b={};}
};
constexpr unsigned capacity=32;
Slot list[capacity];
unsigned length{};
std::mutex lock;
uint64_t revision{},nextMap{};
uint32_t (*mapping)(HybridPadAction)=settings::button;
std::wstring storage(){
    return paths::root.empty()?std::wstring{}:paths::root+L"\\MusubiHotkeys.ini";
}
void resolve(){
    unsigned bits[5]{},queried{};
    for(unsigned i=0;i<length;i++){
        auto& s=list[i];auto& d=s.info;
        auto trigger=s.spec.trigger;
        if(s.ready && d.mode==Mode::Default && !trigger){
            auto a=unsigned(s.spec.logical);
            if(!(queried&(1u<<a))){bits[a]=mapping(s.spec.logical);queried|=1u<<a;}
            trigger=bits[a];
        }
        unsigned mask=0;
        if(s.ready && d.mode==Mode::Physical){
            mask=s.physical;
            trigger=(mask&0x30)?mask&0x30:(mask&0xf000)?mask&0xf000:(mask&15)?mask&15:mask;
            trigger&=0u-trigger;
        }else if(s.ready && d.mode==Mode::Default && single(trigger) && !(s.spec.modifiers&trigger))
            mask=trigger|s.spec.modifiers;
        if(d.mask!=mask||s.trigger!=trigger){s.reset();++revision;}
        d.mask=mask;s.trigger=trigger;
    }
    for(unsigned i=0;i<length;i++){
        auto& s=list[i];unsigned other=0;
        if(s.info.mask)for(unsigned j=0;j<length;++j)
            if(i!=j && list[j].info.mask==s.info.mask){other=j+1;break;}
        if(other!=s.info.conflict){s.reset();++revision;}
        s.info.conflict=other;
    }
}
void changed(const Entry& e){
    std::lock_guard guard(lock);
    for(unsigned i=0;i<length;++i)if(list[i].owner==&e){
        list[i].ready=e.state==Ready;list[i].reset();++revision;nextMap=0;
    }
}
bool valid(const HybridShortcut& s){
    if(!s.id || !*s.id || !s.scope || s.consume>1 || (s.modifiers&~validMask))return false;
    for(unsigned i=0;s.id[i];++i){
        const char c=s.id[i];
        if(i>=47 || !((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'||c=='-'))return false;
    }
    if(s.trigger ? (!single(s.trigger)||unsigned(s.logical)||(s.trigger&s.modifiers)) :
       (unsigned(s.logical)<1||unsigned(s.logical)>4))return false;
    return s.kind==Kind::Press ? !s.thresholdMs :
        ((s.kind==Kind::Tap||s.kind==Kind::Hold)&&s.thresholdMs>=50&&s.thresholdMs<=10000);
}
uint32_t add(void* token,const HybridShortcut* def)try{
    if(!def || def->size<sizeof(*def)||!valid(*def))return 0;
    {std::lock_guard guard(gate);if(!live(token))return 0;}
    if(!gamepad::install())return 0;
    std::lock_guard lifecycle(gate);
    auto owner=live(token);
    if(!owner || !owner->id || strlen(owner->id)>=128)return 0;
    std::lock_guard guard(lock);
    for(unsigned i=0;i<length;++i)if(list[i].owner==owner&&!_stricmp(list[i].info.id,def->id))return 0;
    if(length>=capacity)return 0;
    auto& s=list[length];auto& d=s.info;
    d.size=sizeof d;d.handle=length+1;
    strcpy_s(d.owner,owner->id);strcpy_s(d.id,def->id);
    d.kind=def->kind;d.logical=def->logical;d.thresholdMs=def->thresholdMs;d.consume=def->consume;
    s.spec=*def;s.spec.id=d.id;s.owner=owner;s.ready=owner->state==Ready;
    std::string name=std::string(d.owner)+"."+d.id;
    s.key.assign(name.begin(),name.end());
    auto path=storage();
    if(!path.empty()){
        unsigned m=GetPrivateProfileIntW(L"Gamepad",s.key.c_str(),0,path.c_str());
        if(m==0xffffffff)d.mode=Mode::Disabled;
        else if(m && !(m&~validMask)){d.mode=Mode::Physical;s.physical=m;}
    }
    ++revision;nextMap=0;
    return ++length;
}catch(...){return 0;}
unsigned count(){
    std::lock_guard guard(lock);
    unsigned n=0;
    for(unsigned i=0;i<length;++i)n+=list[i].ready;
    return n;
}
unsigned get(unsigned index,HybridShortcutInfo* info){
    if(!info||info->size<sizeof(*info))return 0;
    std::lock_guard guard(lock);
    auto now=GetTickCount64();
    if(now>=nextMap){resolve();nextMap=now+100;}
    for(unsigned i=0;i<length;++i)if(list[i].ready && !index--){*info=list[i].info;return 1;}
    return 0;
}
Result set(void* token,unsigned handle,Mode mode,unsigned mask)try{
    {std::lock_guard lifecycle(gate);if(!live(token))return Result::Invalid;}
    std::lock_guard guard(lock);
    if(!handle||handle>length||mode>Mode::Disabled||!list[handle-1].ready ||
       (mode==Mode::Physical ? (!mask||(mask&~validMask)) : mask!=0))return Result::Invalid;
    auto& s=list[handle-1];auto old=s.info.mode;auto prev=s.physical;
    if(old==mode && prev==mask && !s.info.conflict)return Result::Ok;
    auto path=storage();
    if(path.empty())return Result::Storage;
    s.info.mode=mode;s.physical=mask;resolve();
    Result result=Result::Ok;
    if(s.info.conflict)result=Result::Conflict;
    else{
        wchar_t buf[24]{};
        swprintf_s(buf,L"%u",mode==Mode::Disabled?0xffffffffu:mask);
        if(!WritePrivateProfileStringW(L"Gamepad",s.key.c_str(),mode==Mode::Default?nullptr:buf,path.c_str()))
            result=Result::Storage;
    }
    if(result!=Result::Ok){s.info.mode=old;s.physical=prev;resolve();}
    s.reset();++revision;
    return result;
}catch(...){return Result::Storage;}
uint32_t take(void* token,unsigned handle,unsigned index,uint64_t scope){
    if(index>3)return 0;
    std::lock_guard guard(lock);
    if(!handle || handle>length)return 0;
    auto& s=list[handle-1];auto& b=s.button[index];
    if(s.owner!=token||!s.ready||!b.pending)return 0;
    b.pending=false;
    return scope && scope==b.stamp && GetTickCount64()-b.sent<=500;
}
void process(unsigned index,HybridPadState& state,bool cancel){
    if(index>3)return;
    const auto now=GetTickCount64();
    const unsigned raw=state.buttons|(state.lt>30?0x10000:0)|(state.rt>30?0x20000:0);
    std::unique_lock guard(lock);
    if(!length)return;
    if(now>=nextMap){resolve();nextMap=now+100;}
    auto version=revision;
    const unsigned n=length;
    bool run[capacity]{};
    uint64_t scopes[capacity]{};
    for(unsigned i=0;i<n;++i)run[i]=!cancel&&list[i].ready&&list[i].info.mask&&!list[i].info.conflict;
    guard.unlock();
    for(unsigned i=0;i<n;++i)if(run[i]){
        const auto& spec=list[i].spec;
        try{scopes[i]=spec.scope(spec.context,index);}catch(...){}
    }
    guard.lock();
    if(version!=revision)return;
    unsigned hide=0;
    for(unsigned i=0;i<n;++i){
        auto& s=list[i];
        if(s.button[index].sample(s.spec,s.info.mask,s.trigger,raw,scopes[i],now))hide|=s.trigger;
    }
    if(hide&0x10000)state.lt=0;
    if(hide&0x20000)state.rt=0;
    state.buttons&=uint16_t(~hide);
    struct Packet {unsigned last{},hidden{},offset{};};
    static Packet packets[4];
    auto& p=packets[index];
    if(hide!=p.hidden && state.packet==p.last)++p.offset;
    p.last=state.packet;p.hidden=hide;state.packet+=p.offset;
}
const HybridShortcuts service{sizeof(HybridShortcuts),1,add,count,get,set,take};
}
