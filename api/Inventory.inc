// SPDX-License-Identifier: MPL-2.0
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

// Included from Services.inc. Only this DLL owns the two native inventory sites.
namespace inventory {
using Result=HybridInventoryResult;
using Phase=HybridInventoryPhase;
using Decision=HybridInventoryDecision;
using Slot=HybridInventorySlot;
using Event=HybridInventoryEvent;
using U=uintptr_t;
constexpr unsigned slots=400,stride=0x88;
constexpr U beginOffset=0x105d70;
using Write=void(*)(U,uint16_t);
using Clear=void(*)(U);
Write nextWrite{};
Clear nextClear{};
std::atomic<U> ownerField{};
std::atomic<bool> enabled{};
std::mutex setupMutex;
thread_local bool inside{};
thread_local bool notifyingTotal{};
void refreshTotals();
struct Rule {
    HybridTotalObserver total{};
    U bag{};
    uint32_t last{};
    Entry* owner{};
    uint64_t handle{};
    uint32_t id{};
    Phase phase{};
    HybridInventoryFilter filter{};
    HybridInventoryObserver observer{};
    void* ctx{};
    bool active{};
    std::atomic<unsigned> calls{};
};
using Handle=std::shared_ptr<Rule>;
std::shared_mutex mutex;
std::vector<Handle> rules;
uint64_t serial{};
void changed(Entry& e){
    std::unique_lock lock(mutex);
    if(e.state==Failed || e.state==Blocked){
        for(auto& r:rules)if(r->owner==&e)r->active=false;
        std::erase_if(rules,[&](auto& r){return r->owner==&e;});
    }else if(e.state==Ready)for(auto& r:rules)if(r->owner==&e)r->active=true;
    refreshTotals();
}
bool validId(uint32_t id){return id && id<0xffff;}
uint64_t add(void* token,uint32_t id,Phase phase,HybridInventoryFilter f,HybridInventoryObserver notify,void* ctx)try{
    if(inside || !validId(id) || (!f && !notify))return 0;
    std::lock_guard guard(gate);
    auto owner=live(token);
    if(!owner)return 0;
    std::unique_lock lock(mutex);
    if(rules.size()>=1024)return 0;
    unsigned matched{};
    for(auto& r:rules)if(!r->total && r->id==id && r->phase==phase){
        if(phase!=Phase::Changed || r->owner==owner || ++matched>=16)return 0;
    }
    auto r=std::make_shared<Rule>();
    r->owner=owner;r->handle=(uint64_t(3)<<62)|++serial;r->id=id;r->phase=phase;
    r->filter=f;r->observer=notify;r->ctx=ctx;r->active=owner->state==Ready;
    rules.push_back(r);return r->handle;
}catch(...){return 0;}
template<Phase P>uint64_t filter(void* t,uint32_t id,HybridInventoryFilter f,void* ctx){
    return add(t,id,P,f,nullptr,ctx);
}
uint64_t observe(void* t,uint32_t id,HybridInventoryObserver f,void* ctx){
    return add(t,id,Phase::Changed,nullptr,f,ctx);
}
uint32_t remove(void* t,uint64_t key){
    if(inside || notifyingTotal || !key)return 0;
    Handle old;
    {
        std::unique_lock lock(mutex);
        for(auto i=rules.begin();i!=rules.end();++i)if((*i)->owner==t && (*i)->handle==key){
            old=*i;old->active=false;rules.erase(i);refreshTotals();break;
        }
    }
    if(!old)return 0;
    for(auto n=old->calls.load();n;n=old->calls.load())old->calls.wait(n);
    return 1;
}
bool read(U p,void* dst,size_t n){
    SIZE_T got{};
    return p>=65536 && ReadProcessMemory(GetCurrentProcess(),(void*)p,dst,n,&got) && got==n;
}
U owner(){
    U p{};
    return read(ownerField.load(),&p,sizeof p) && p>=65536 && p<UINTPTR_MAX-beginOffset-slots*stride?p:0;
}
Slot decode(const unsigned char* p,uint32_t i){
    uint16_t id{},n{};
    std::memcpy(&id,p,2);std::memcpy(&n,p+4,2);
    return {i,id,n};
}
using Snapshot=std::array<Slot,slots>;
bool capture(U p,Snapshot& s){
    std::array<unsigned char,slots*stride> bytes;
    if(!read(p+beginOffset,bytes.data(),bytes.size()))return false;
    for(unsigned i=0;i<slots;i++)s[i]=decode(bytes.data()+i*stride,i);
    return true;
}
Result snapshot(Snapshot& data){
    if(!ownerField.load())return Result::NotReady;
    auto p=owner();if(!p)return Result::NotReady;
    Snapshot check;
    if(!capture(p,data) || !capture(p,check) || p!=owner() || std::memcmp(data.data(),check.data(),sizeof data))
        return Result::Updating;
    return Result::Ok;
}
Result list(uint32_t id,Slot* out,uint32_t capacity,uint32_t* count){
    if(!count || (!out && capacity) || (id && !validId(id)))return Result::Invalid;
    *count=0;
    Snapshot data;
    auto rc=snapshot(data);if(rc!=Result::Ok)return rc;
    unsigned n{};
    for(auto s:data)if(validId(s.itemId) && (!id || s.itemId==id) && s.quantity)data[n++]=s;
    *count=n;
    if(!out)return Result::Ok;
    if(n>capacity)return Result::TooSmall;
    std::copy_n(data.begin(),n,out);return Result::Ok;
}
Result quantity(uint32_t id,uint32_t* total){
    if(!total || !validId(id))return Result::Invalid;
    *total=0;
    Snapshot data;
    auto rc=snapshot(data);
    if(rc==Result::Ok)for(auto s:data)if(s.itemId==id)*total+=s.quantity;
    return rc;
}
struct Batch {
    std::array<Handle,20> held{};
    unsigned n{};
    explicit Batch(uint32_t id){
        std::shared_lock lock(mutex);
        for(auto& r:rules)if(!r->total && r->id==id && r->active && n<held.size()){
            ++r->calls;held[n++]=r;
        }
    }
    ~Batch(){for(unsigned i=0;i<n;++i)if(--held[i]->calls==0)held[i]->calls.notify_all();}
    bool invoke(Event& event,Phase p){
        event.phase=p;
        for(unsigned i=0;i<n;++i){
            auto& r=held[i];
            if(r->phase!=p)continue;
            try{
                if(r->observer)r->observer(r->ctx,&event);
                else if(r->filter(r->ctx,&event)==Decision::Protect)return true;
            }catch(...){/* a failed rule leaves native behavior intact */}
        }
        return false;
    }
};
template<bool Clearing>void dispatch(U address,uint16_t proposed){
    auto original=[&]{if constexpr(Clearing)nextClear(address);else nextWrite(address,proposed);};
    if(inside || !enabled || !address)return original();
    // Extra records require explicit opt-in. Clearing always requires a local bag slot.
    auto p=owner();
    auto offset=address-p-beginOffset;
    bool local=p && address>=p+beginOffset && offset<slots*stride && !(offset%stride);
    if(!local && Clearing)return original();
    auto index=local?uint32_t(offset/stride):UINT32_MAX;
    unsigned char bytes[6]{};
    if(!read(address,bytes,sizeof bytes))return original();
    Slot before=decode(bytes,index);
    if(!local && before.quantity<=proposed)return original();
    if(!validId(before.itemId) || (!Clearing && before.quantity==proposed))return original();
    Batch batch(before.itemId);
    if(!batch.n || owner()!=p)return original();
    struct Guard {Guard(){inside=true;}~Guard(){inside=false;}} guard;
    Event e{sizeof e,{},before,{index,Clearing?0u:before.itemId,proposed}};
    bool protect=!local?batch.invoke(e,Phase::DetachedDecrease):Clearing?batch.invoke(e,Phase::Clear):
        batch.invoke(e,Phase::Quantity) || (before.quantity>proposed && batch.invoke(e,Phase::Decrease));
    if(owner()!=p || !read(address,bytes,sizeof bytes))return original();
    auto now=decode(bytes,index);
    if(now.itemId!=before.itemId || now.quantity!=before.quantity)return original();
    if(protect)return;
    original();
    if(!local)return;
    if(owner()!=p || !read(address,bytes,sizeof bytes))return;
    e.after=decode(bytes,index);
    if(e.after.itemId!=before.itemId || e.after.quantity!=before.quantity)batch.invoke(e,Phase::Changed);
}
void write(U address,uint16_t n){dispatch<false>(address,n);}
void clear(U address){dispatch<true>(address,0);}
bool install(void* w,void* c,U field){
    auto status=MH_Initialize();
    if(status!=MH_OK && status!=MH_ERROR_ALREADY_INITIALIZED)return false;
    if(MH_CreateHook(w,(void*)write,(void**)&nextWrite)!=MH_OK ||
       MH_CreateHook(c,(void*)clear,(void**)&nextClear)!=MH_OK ||
       MH_EnableHook(w)!=MH_OK)return false;
    if(MH_EnableHook(c)!=MH_OK){
        MH_DisableHook(w);return false;
    }
    ownerField=field;enabled=true;return true;
}
Result prepareReadOnly(void* token){
 if(inside)return Result::Conflict;
 {std::lock_guard lock(gate);if(!live(token))return Result::Invalid;}
 std::lock_guard guard(setupMutex);
 if(ownerField.load())return Result::Ok;
 static const auto base=settings::verifiedGame();
 if(!base)return Result::Unsupported;
 ownerField=base+0x1e66418;
 return Result::Ok;
}
Result enable(void* token){
    if(inside)return Result::Conflict;
    {std::lock_guard lock(gate);if(!live(token))return Result::Invalid;}
    std::lock_guard guard(setupMutex);
    if(enabled)return Result::Ok;
    static const auto base=settings::verifiedGame();
    if(!base)return Result::Unsupported;
    struct Site {U rva;unsigned char expected[16];};
    constexpr Site points[]={
#include "InventorySites.inc"
    };
    for(auto& site:points){
        unsigned char b[16]{};
        if(!read(base+site.rva,b,sizeof b) || std::memcmp(b,site.expected,sizeof b))return Result::Conflict;
    }
    return install((void*)(base+points[0].rva),(void*)(base+points[1].rva),base+0x1e66418)?Result::Ok:Result::Conflict;
}
#include "InventoryTotals.inc"
const HybridInventory service{sizeof(HybridInventory),1,enable,quantity,list,
    filter<Phase::Quantity>,filter<Phase::Decrease>,filter<Phase::Clear>,filter<Phase::DetachedDecrease>,observe,remove,prepareReadOnly,watchTotal};
}
