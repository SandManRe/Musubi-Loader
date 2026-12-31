// SPDX-License-Identifier: MPL-2.0
// Single-row EFFRESPK profile. Rows stay stable even while a pack is unloaded.
struct Event {
    void* token{};
    std::string name,config;
    effectIds::Row row{};
    effectIds::Index source{},target{};
    U size{},slots{},event{};
    std::atomic<Q> loaded{};
};
std::array<std::atomic<Event*>,nativeKeys::capacity> events{};
std::array<Event,nativeKeys::capacity> storage{};
std::mutex registration;
bool profile(const Bytes& b,Event& e){
    if(b.size()<320||memcmp(b.data(),"EFFRESPK",8)||word(b,16)!=b.size()||
       word(b,32)!=48||word(b,36)!=64||word(b,48)!=128||memcmp(b.data()+128,"G1E_PACK",8)||
       word(b,148)!=1||word(b,160)!=48||word(b,164)!=64||word(b,168)!=80||
       word(b,176)!=128||word(b,208)!=3)return false;
    Q tex=word(b,56),len=word(b,192);
    if(len<32||tex<256+len||tex+32>b.size()||word(b,64)!=128+len||word(b,144)!=128+len||
       tex+word(b,72)!=b.size()||memcmp(b.data()+256,"XF1G5200",8)||word(b,264)!=len||
       memcmp(b.data()+tex,"GT1G0600",8)||word(b,tex+8)!=word(b,72))return false;
    memcpy(e.source.data(),b.data()+216,24);
    e.size=U(b.size());e.slots=word(b,tex+16);
    if(!e.slots||e.slots>4096)return false;
    for(U i=0;i<6;i+=2)if(e.source[i]!=~0u)return e.source[i]&&e.source==effectIds::makeIndex(e.source[i]);
    return false;
}
#ifndef ARCHIVE_FIXTURE
using nativeKeys::peek;
using Meta=Q(*)(Q,U);
using Parser=Q(*)(Q,Q);
Meta meta{};
Parser parser{};
Q database(){
    Q table=peek<Q>(nativeKeys::image+0x1e19c68);
    Q db=peek<Q>(peek<Q>(table+8)+0x428);
    return db&&peek<U>(db+4)==4745?db:0;
}
Q findVisual(U id){return reinterpret_cast<Meta>(nativeKeys::image+0x944700)(0,id);}
Q lookup(Q db,U id){
    Q hit=meta(db,id);
    if(hit||id<780000||id>=784096)return hit;
    auto e=events[(id-780000)/64].load();
    return e&&e->event==id&&db==database()?Q(e->row.data()):0;
}
Q loadPack(Q obj,Q context){
    for(auto& link:events){
        Event* e=link.load();
        if(!e||!obj||memcmp((void*)(obj+40),e->name.c_str(),e->name.size()+1))continue;
        Q blob=peek<Q>(obj+0x430);
        MEMORY_BASIC_INFORMATION m{};
        if(blob&&VirtualQuery((void*)blob,&m,sizeof m)&&m.Type==MEM_PRIVATE&&m.Protect==PAGE_READWRITE&&
           Q(m.BaseAddress)+m.RegionSize>=blob+240&&peek<Q>(blob)==0x4b50534552464645ull&&
           peek<U>(blob+16)==e->size&&peek<U>(blob+48)==128&&peek<U>(blob+148)==1&&
           peek<U>(blob+208)==3&&peek<effectIds::Index>(blob+216)==e->source){
            memcpy((void*)(blob+216),e->target.data(),24);
            Q result=parser(obj,context);
            e->loaded.store(obj);
            return result;
        }
        break;
    }
    return parser(obj,context);
}
bool installEvents(){
    static bool installed=false;
    if(installed)return true;
    auto a=(void*)(nativeKeys::image+0x944550),b=(void*)(nativeKeys::image+0x946020);
    constexpr unsigned char x[]={0x48,0x89,0x5c,0x24,8,0x48,0x89,0x74,0x24,16,0x48,0x89};
    constexpr unsigned char y[]={0x40,0x55,0x53,0x56,0x57,0x41,0x54,0x41,0x56,0x41,0x57,0x48};
    if(memcmp(a,x,sizeof x)||memcmp(b,y,sizeof y))return false;
    if(MH_CreateHook(a,(void*)lookup,(void**)&meta)!=MH_OK)return false;
    if(MH_CreateHook(b,(void*)loadPack,(void**)&parser)!=MH_OK){MH_RemoveHook(a);return false;}
    if(MH_EnableHook(a)!=MH_OK||MH_EnableHook(b)!=MH_OK){
        MH_DisableHook(a);MH_RemoveHook(b);MH_RemoveHook(a);return false;
    }
    return installed=true;
}
#endif
K bind(void* token,const char* name,const char* config,HybridEffectIds* out) try {
    if(!out||out->size<sizeof(*out))return K::Invalid;
    *out={sizeof(*out)};
    U key{};
    auto status=nativeKeys::query(token,name,&key);
    if(status!=K::Ready)return status;
    auto idx=key-nativeKeys::low;
    if(idx>=events.size())return K::Invalid;
    std::string full,local=normalize(config);
    if(!own(token,normalize(name),HybridArchiveMode::NativeAdd,&full)||
       !own(token,local,HybridArchiveMode::Add))return K::Invalid;
    std::lock_guard lock(registration);
    auto& e=storage[idx];
    if(events[idx].load()){
        if(e.token!=token||local!=e.config)return K::Conflict;
    }else{
        auto bytes=load(token,config,36);
        if(bytes.size()!=36||memcmp(bytes.data(),effectIds::expected.data(),36)||
           !profile(load(token,name,64<<20),e))return K::Unsupported;
#ifndef ARCHIVE_FIXTURE
        auto db=database();
        if(!db||!peek<Q>(nativeKeys::image+0x1e97368)||!peek<Q>(nativeKeys::image+0x1e97138))return K::Pending;
        if(!installEvents())return K::Unsupported;
        auto ids=effectIds::choose(key,[&](U n){return !meta(db,n)&&!findVisual(n);});
#else
        auto ids=effectIds::choose(key,[](U){return true;});
#endif
        if(!ids.event)return K::Exhausted;
        e.token=token;e.name=full.substr(1);e.config=local;e.event=ids.event;
        e.row=effectIds::expected;e.row[7]=ids.visual;e.target=effectIds::makeIndex(ids.visual);
        events[idx].store(&e);
    }
    *out={sizeof(*out),key,e.event,e.row[7]};
    return K::Ready;
}catch(...){return K::Invalid;}
U resolve(void* token,U key){
    auto idx=key-nativeKeys::low;
    if(idx>=events.size()||phase.load()!=State::Transferred)return 0;
    auto e=events[idx].load();
    if(!e||e->token!=token||!e->loaded.load())return 0;
#ifndef ARCHIVE_FIXTURE
    auto db=database();
    if(!db||meta(db,e->event)||meta(db,e->row[7]))return 0;
    Q pack=findVisual(e->row[7]);
    if(!pack||pack!=e->loaded.load()||peek<Q>(pack)!=nativeKeys::image+0x15eac90||
       peek<Q>(pack+0x4a8)||peek<U>(peek<Q>(pack+0x470)+32)!=e->slots)return 0;
#endif
    return e->event;
}
