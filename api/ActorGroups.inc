// SPDX-License-Identifier: MPL-2.0
// Actor-group service for the verified x64 game. Registrations are process-local.
namespace actorGroups {
using Q=uintptr_t;
using U=uint32_t;
using Lookup=U(*)(Q,U,unsigned char);
using Acquire=Q(*)(Q,U,Q,U);
constexpr U first=0x6000,limit=64,absent=0xffff;
struct Row {
    Entry* plugin{};
    U actor{},mode{},id{};
    std::array<U,22> fields{};
    bool enabled{};
};
std::array<Row,limit> rows{};
U used{};
std::shared_mutex registryMutex;
std::mutex serial;
Entry owner{};
Lookup originalLookup{};
Acquire originalAcquire{};
Q image{};
bool installed{};
void changed(Entry& e){
    std::unique_lock lock(registryMutex);
    for(U i=0;i<used;++i)if(rows[i].plugin==&e)rows[i].enabled=e.state==Ready;
}
U find(Q table,U actor,unsigned char mode){
    U id=originalLookup(table,actor,mode);
    if(id!=absent)return id;
    std::shared_lock lock(registryMutex);
    for(U i=0;i<used;++i){
        auto& r=rows[i];
        if(r.enabled&&r.actor==actor&&r.mode==mode)return r.id;
    }
    return absent;
}
template<class T>T& field(Q p,size_t n){return *reinterpret_cast<T*>(p+n);}
template<size_t... I>
Q construct(Q memory,const Row& r,U variant,std::index_sequence<I...>){
    using Ctor=Q(*)(Q,U,U,U,decltype((void)I,U{})...);
    return reinterpret_cast<Ctor>(image+0x13dc030)(memory,r.id,variant,0,r.fields[I]...);
}
Q create(const Row& r,Q context,U variant){
    // Same allocator, descriptor and load request as the native soul factory.
    Q allocator=reinterpret_cast<Q(*)()>(image+0x14094c0)();
    if(!allocator)return 0;
    struct alignas(16) Layout {Q alignment,reserved;} layout{0x30,0};
    using Alloc=Q(*)(Q,Q,const Layout*);
    Q mem=field<Alloc>(field<Q>(allocator,0),0x28)(allocator,0x300,&layout);
    if(!mem)return 0;
    Q obj=construct(mem,r,variant,std::make_index_sequence<22>{});
    if(obj)reinterpret_cast<void(*)(Q,Q)>(image+0x141ac20)(obj,context);
    return obj;
}
struct Pair {U key,pad;Q object;};
static_assert(sizeof(Pair)==16);
void insert(Q tree,U key,Q obj){
    Pair pair{key,0,obj};
    Q node=reinterpret_cast<Q(*)(Q,Pair*)>(image+0x781820)(tree,&pair);
    Q result[2]{};
    reinterpret_cast<void(*)(Q,Q*,Q,Q,Q)>(image+0x7840a0)(tree,result,0,node+0x20,node);
}
using Factory=Q(*)(const Row&,Q,U);
using Insert=void(*)(Q,U,Q);
Factory factory=create;
Insert publishNode=insert;
// Only called inline on the same native caller as the original acquisition.
// Release continues to use the native tree, composite key and reference count.
Q acquire(Q tree,U id,Q context,U variant){
    if(id<first||id>=first+limit)return originalAcquire(tree,id,context,variant);
    Row r;
    {
        std::shared_lock lock(registryMutex);
        if(id-first>=used||!rows[id-first].enabled)return 0;
        r=rows[id-first];
    }
    const U key=id|(variant<<16);
    Q head=field<Q>(tree,0),node=field<Q>(head,8),obj=0;
    while(!field<unsigned char>(node,0x19)){
        auto k=field<U>(node,0x20);
        if(k==key){obj=field<Q>(node,0x28);break;}
        node=field<Q>(node,k<key?16:0);
    }
    if(!obj){
        obj=factory(r,context,variant);
        if(!obj)return 0;
        publishNode(tree,key,obj);
    }
    ++field<U>(obj,0x1f4);
    return obj;
}
bool attach(){
#ifdef ARCHIVE_FIXTURE
    return true;
#else
    std::lock_guard lock(inventory::setupMutex);
    image=settings::verifiedGame();
    if(!image)return false;
    for(unsigned j:{14u,15u}){
        auto& site=hookQuery::sites[j];
        if(std::memcmp((void*)(image+site.rva),site.expected,site.length))return false;
    }
    // No modifications to the constructor or factory array.
    auto status=MH_Initialize();
    if(status!=MH_OK&&status!=MH_ERROR_ALREADY_INITIALIZED)return false;
    auto a=(void*)(image+0x13d1220),b=(void*)(image+0x13d06c0);
    if(MH_CreateHook(a,(void*)acquire,(void**)&originalAcquire)!=MH_OK)return false;
    if(MH_CreateHook(b,(void*)find,(void**)&originalLookup)!=MH_OK){MH_RemoveHook(a);return false;}
    if(MH_EnableHook(a)==MH_OK&&MH_EnableHook(b)==MH_OK)return true;
    MH_DisableHook(a);MH_RemoveHook(b);MH_RemoveHook(a);
    return false;
#endif
}
bool prepare(std::unique_lock<std::mutex>& lock){
    if(installed)return true;
    if(hooks.contains("ActorGroupLookup")||hooks.contains("ActorGroupAcquire"))return false;
    owner.id="HybridAPI";owner.state=Ready;
    hooks.emplace("ActorGroupLookup",&owner);
    hooks.emplace("ActorGroupAcquire",&owner);
    lock.unlock();
    try{installed=attach();}catch(...){installed=false;}
    lock.lock();
    if(!installed){hooks.erase("ActorGroupLookup");hooks.erase("ActorGroupAcquire");}
    dirtySnapshot();
    return installed;
}
bool bind(void* token,const HybridActorGroup& d,Row& r){
    if(d.size<sizeof d||!d.actor||d.actor>0xfffff||d.mode>255||d.model>=absent||
       d.texture>absent||d.camera>absent||!d.action||!d.motion||!d.timing)return false;
    r.actor=d.actor;r.mode=d.mode;
    auto& f=r.fields;
    f[0]=d.model;f[1]=d.texture;f[4]=d.camera;
    U aux=0;
    for(U i=3;i<f.size();++i)if(i!=4&&i!=6&&i!=8){
        f[i]=d.auxiliary[aux++];
        if(f[i]>absent)return false;
    }
    auto key=[&](const char* name,U& out){
        return archives::service.nativeKey(token,name,&out)==HybridNativeKeyState::Ready;
    };
    return key(d.action,f[8])&&key(d.motion,f[2])&&key(d.timing,f[6])&&
        f[2]!=f[6]&&f[6]!=f[8]&&f[2]!=f[8];
}
U add(void* token,const HybridActorGroup* batch,U count)try{
    if(!batch||!count||count>limit)return 0;
    std::lock_guard guard(serial);
    std::array<Row,limit> staged{};
    for(U i=0;i<count;++i){
        if(!bind(token,batch[i],staged[i])||staged[i].actor!=staged[0].actor)return 0;
        for(U j=0;j<i;++j)if(staged[i].mode==staged[j].mode)return 0;
    }
    std::unique_lock lock(gate);
    if(!live(token)||!prepare(lock))return 0;
    auto e=live(token);if(!e)return 0;
#ifndef ARCHIVE_FIXTURE
    for(U i=0;i<1464;i++)if(field<U>(image+0x1d29860+12*i,4)==staged[0].actor)return 0;
#endif
    std::unique_lock write(registryMutex);
    if(count>limit-used)return 0;
    for(U i=0;i<used;++i)if(rows[i].actor==staged[0].actor)return 0;
    for(U i=0;i<count;++i){
        auto& r=staged[i];r.plugin=e;r.enabled=e->state==Ready;r.id=first+used;rows[used++]=r;
    }
    return 1;
}catch(...){return 0;}
U lookup(void* token,U actor,U mode,U* output)try{
    if(!output)return 0;
    std::lock_guard lock(gate);auto e=live(token);if(!e)return 0;
    std::shared_lock read(registryMutex);
    for(U i=0;i<used;i++){
        auto& r=rows[i];
        if(r.plugin==e&&r.actor==actor&&r.mode==mode){*output=r.id;return 1;}
    }
    return 0;
}catch(...){return 0;}
const HybridActorGroups service{sizeof(HybridActorGroups),1,add,lookup};
}
