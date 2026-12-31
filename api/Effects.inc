// SPDX-License-Identifier: MPL-2.0
// Included inside archives. Never hold gate across I/O or native parsing.
#include "EffectIds.h"
namespace effects {
using Kind=HybridEffectKind;
using K=HybridNativeKeyState;
static_assert(sizeof(HybridEffectView)==24 && sizeof(HybridEffectIds)==16);
struct Asset {
    Kind kind{};
    Bytes bytes;
    std::atomic<Q> object{};
    std::atomic_flag parsing{};
};
using Key=std::pair<void*,std::string>;
std::mutex handles;
std::map<Key,std::weak_ptr<Asset>> cacheByName;
std::map<Q,std::pair<void*,std::shared_ptr<Asset>>> leases;
std::map<Key,std::shared_ptr<Asset>> pinned;
Q nextId=1;

bool own(void* token,const std::string& key,HybridArchiveMode mode,std::string* full=nullptr){
    std::lock_guard lock(gate);
    auto e=live(token);
    auto state=phase.load();
    if(!e||(state!=State::Armed&&state!=State::Dispatching&&state!=State::Transferred))return false;
    auto it=batches.find(e->id);
    if(it==batches.end()||it->second.request.owner!=e)return false;
    for(auto& r:it->second.rows)if(r.name==key&&r.mode==mode){
        if(full)*full=r.full;
        return true;
    }
    return false;
}
Bytes load(void* token,const char* name,U limit){
    auto n=copyResource(token,name,nullptr,0);
    if(!n||n>limit)return {};
    Bytes bytes(n);
    if(copyResource(token,name,bytes.data(),n)!=n)return {};
    return bytes;
}
U word(const Bytes& b,size_t offset){
    U v=0;
    if(offset<=b.size()&&b.size()-offset>=4)memcpy(&v,b.data()+offset,4);
    return v;
}
bool valid(const Bytes& b,Kind kind){
    if(b.size()<32||word(b,8)!=b.size())return false;
    if(kind==Kind::G1E)return !memcmp(b.data(),"XF1G5200",8)&&word(b,20)<b.size();
    if(kind==Kind::G1T){
        auto offset=word(b,12),n=word(b,16);
        return !memcmp(b.data(),"GT1G0600",8)&&offset>=28&&offset<b.size()&&n&&n<=(b.size()-offset)/4;
    }
    return false;
}
U acquire(void* token,const char* name,Kind kind,HybridEffectView* out) try {
    if(!out||out->size<sizeof(*out))return 0;
    *out={sizeof(*out)};
    Key key{token,normalize(name)};
    if(!own(token,key.second,HybridArchiveMode::Add))return 0;
    std::unique_lock lock(handles);
    auto& slot=cacheByName[key];
    auto data=slot.lock();
    if(!data){
        lock.unlock();
        auto fresh=std::make_shared<Asset>();
        fresh->kind=kind;
        fresh->bytes=load(token,name,64<<20);
        if(!valid(fresh->bytes,kind))return 0;
        lock.lock();
        data=slot.lock();
        if(!data){data=fresh;slot=data;}
    }
    if(data->kind!=kind||!nextId)return 0;
    Q id=nextId++;
    leases.emplace(id,std::make_pair(token,data));
    *out={sizeof(*out),U(data->bytes.size()),data->bytes.data(),id};
    return 1;
}catch(...){return 0;}
U release(void* token,Q id) try {
    std::lock_guard lock(handles);
    auto it=leases.find(id);
    if(it==leases.end()||it->second.first!=token)return 0;
    leases.erase(it);
    return 1;
}catch(...){return 0;}
Q parse(void* token,Q id) try {
    if(phase.load()!=State::Transferred)return 0;
    std::shared_ptr<Asset> data;
    {
        std::lock_guard lock(handles);
        auto it=leases.find(id);
        if(it==leases.end()||it->second.first!=token)return 0;
        data=it->second.second;
        if(data->kind!=Kind::G1E)return 0;
        if(auto obj=data->object.load())return obj;
        // Pin before handing out a stream. Native consumers may borrow it.
        for(auto& [key,slot]:cacheByName)if(slot.lock()==data){pinned.emplace(key,data);break;}
    }
    if(data->parsing.test_and_set())return 0;
    struct Clear{Asset& a;~Clear(){a.parsing.clear();}} clear{*data};
    if(auto obj=data->object.load())return obj;
#ifdef ARCHIVE_FIXTURE
    Q obj=Q(data->bytes.data());
#else
    Q base=Q(GetModuleHandleW(nullptr));
    constexpr unsigned char sig[]={0x48,0x89,0x74,0x24,0x20,0x41,0x56,0x48,0x83,0xec,0x50,0x48,0x8b,0xf2,0x4c,0x8b,0xf1,0x48,0x85,0xd2};
    auto site=base+0xd6770;
    if(!base||memcmp((void*)site,sig,sizeof sig))return 0;
    struct Stream{Q vtable,bytes,len,pos;} stream{base+0x1b17a60,Q(data->bytes.data()),data->bytes.size(),0};
    Q obj=reinterpret_cast<Q(*)(Q,Q)>(site)(Q(&stream),0);
    if(!obj||nativeKeys::peek<Q>(obj)!=base+0x1b15690)return 0;
#endif
    data->object.store(obj);
    return obj;
}catch(...){return 0;}
#include "EffectEvents.inc"
}
