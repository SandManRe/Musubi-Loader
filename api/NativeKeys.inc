// SPDX-License-Identifier: MPL-2.0
// Part of archives. Sealed batches and name storage live for the host lifetime.
namespace nativeKeys {
using K=HybridNativeKeyState;
static_assert(offsetof(HybridArchives,nativeKey)==48 && offsetof(HybridArchives,acquireEffect)==56 && sizeof(HybridArchives)==96);
constexpr U low=0xff40,capacity=64;
struct Plan {
    std::array<U,capacity> keys{};
    std::array<int,capacity> rows{};
};
template<class Free> K allocate(size_t count,Free available,Plan& out){
    if(count>capacity)return K::Exhausted;
    Plan next{};
    U i=0;
    for(U n=0;n<capacity && i<count;++n){
        int status=available(low+n);
        if(status<0)return K::Unsupported;
        if(!status)continue;
        next.keys[i]=low+n;
        next.rows[n]=int(++i); // one-based, zero passes through
    }
    if(i!=count)return K::Exhausted;
    out=next;
    return K::Ready;
}
std::vector<const Record*> ordered;
U archiveRows{};
K checkMounts(U count){
    const U expected=archiveRows?21:20;
    return count<expected?K::Pending:count==expected?K::Ready:K::Conflict;
}
std::mutex serial;
Plan plan;
K state=K::Pending;
std::atomic<Q> published{};
using Lookup=int(*)(Q,U,int);
Lookup original{};
int firstIndex{};
int byId(Q table,U key,int fallback){
    if(key-low<capacity && table && published.load(std::memory_order_acquire)==table){
        int row=plan.rows[key-low];
        if(row)return firstIndex+row-1;
    }
    return original(table,key,fallback);
}
#ifndef ARCHIVE_FIXTURE
Q image{};
struct Name{const char* text;Q key;};
static_assert(sizeof(Name)==16);
template<class T>T peek(Q p){
    T v{};
    return ReadProcessMemory(GetCurrentProcess(),(void*)p,&v,sizeof v,nullptr)?v:T{};
}
Name* reserveNames(){
    Q table=image+0x1d42770;
    for(Q p=(table+0x4000000)&~Q(65535);p<table+0x70000000;){
        MEMORY_BASIC_INFORMATION m{};
        if(!VirtualQuery((void*)p,&m,sizeof m))break;
        if(m.State==MEM_FREE){
            auto slot=static_cast<Name*>(VirtualAlloc((void*)p,4096,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE));
            if(slot){
                firstIndex=int((Q(slot)-table)/16);
                if(table+16*Q(firstIndex)==Q(slot))return slot;
                VirtualFree(slot,0,MEM_RELEASE);
                return nullptr;
            }
        }
        p=(Q(m.BaseAddress)+m.RegionSize+65535)&~Q(65535);
    }
    return nullptr;
}
int vacant(Q tree,U key){
    auto end=peek<Q>(tree);
    if(!end)return -1;
    Q node=peek<Q>(end+8);
    for(int depth=0;node&&depth<64;++depth){
        if(node==end)return 1;
        U v{};
        if(!ReadProcessMemory(GetCurrentProcess(),(void*)(node+32),&v,sizeof v,nullptr))return -1;
        if(key==v)return 0;
        node=peek<Q>(node+(key>v?16:0));
    }
    return -1;
}
K prepare(Q table){
    if(!table)return K::Pending;
    if(peek<U>(table)!=23545)return K::Unsupported;
    auto mgr=peek<Q>(image+0x1e96978);
    if(!mgr)return K::Pending;
    auto mounts=checkMounts(peek<U>(mgr+0x60));
    if(mounts!=K::Ready)return mounts;
    Q header{};
    if(archiveRows){
        header=peek<Q>(peek<Q>(mgr+0x68+20*8)+0x7e8);
        if(!header)return K::Pending;
        if(peek<U>(header)!=0x4f4d464c||peek<U>(header+8)!=archiveRows)return K::Conflict;
    }
    for(auto r:ordered){
        if(isLoose(r->mode)){
            if(r->loose.empty()||r->row!=UINT32_MAX)return K::Conflict;
            continue;
        }
        if(r->row>=archiveRows)return K::Conflict;
        auto off=peek<U>(header+48+12*r->row);
        char name[242]{};
        if(!off||!ReadProcessMemory(GetCurrentProcess(),(void*)(header+off),name,r->full.size()+1,nullptr)
           ||memcmp(name,r->full.c_str(),r->full.size()+1))return K::Conflict;
    }
    if(!peek<Q>(image+0x32d31d0)||!peek<Q>(image+0x32d31e0))return K::Pending;
    auto status=allocate(ordered.size(),[table](U key){
        if(original(table,key,-1)!=-1)return 0;
        int model=vacant(image+0x32d31d0,key);
        return model==1?vacant(image+0x32d31e0,key):model;
    },plan);
    if(status!=K::Ready)return status;
    auto names=reserveNames();
    if(!names)return K::Unsupported;
    for(size_t i=0;i<ordered.size();++i)names[i]={ordered[i]->nativeName(),plan.keys[i]};
    DWORD old{};
    if(!VirtualProtect(names,4096,PAGE_READONLY,&old)){
        VirtualFree(names,0,MEM_RELEASE);return K::Unsupported;
    }
    return K::Ready;
}
Q currentTable(){return peek<Q>(image+0x32d31c0);}
#else
Q currentTable(){return 1;}
K prepare(Q){return allocate(ordered.size(),[](U key){return key!=low;},plan);}
#endif
void install(){
    for(auto& [id,b]:batches)for(auto& r:b.rows)
        if(isNative(r.mode))ordered.push_back(&r);
    if(ordered.empty())return;
    std::sort(ordered.begin(),ordered.end(),[](auto a,auto b){return a->full<b->full;});
    if(ordered.size()>capacity){state=K::Exhausted;return;}
#ifndef ARCHIVE_FIXTURE
    image=Q(GetModuleHandleW(nullptr));
    void* site=(void*)(image+0x7bd330);
    constexpr char sig[]="\x48\x89\x5c\x24\x08\x48\x89\x74\x24\x10\x48\x89";
    char bytes[12]{};
    if(!ReadProcessMemory(GetCurrentProcess(),site,bytes,sizeof bytes,nullptr)||memcmp(bytes,sig,sizeof bytes)){
        state=K::Conflict;logger("archive-native","lookup-unavailable");return;
    }
    auto init=MH_Initialize();
    if((init!=MH_OK&&init!=MH_ERROR_ALREADY_INITIALIZED)||
       MH_CreateHook(site,(void*)byId,(void**)&original)!=MH_OK||MH_EnableHook(site)!=MH_OK){
        state=K::Unsupported;logger("archive-native","install-failed");return;
    }
#else
    original=[](Q,U,int fallback){return fallback;};
    firstIndex=30000;
#endif
}
K query(void* token,const char* name,U* out) try {
    if(!out)return K::Invalid;
    *out=0;
    const Record* target=nullptr;
    {
        std::lock_guard lock(gate);
        auto e=live(token);
        if(!e)return K::Invalid;
        auto it=batches.find(e->id);
        if(it==batches.end()||it->second.request.owner!=e)return K::Invalid;
        auto local=normalize(name);
        for(auto& r:it->second.rows)if(isNative(r.mode)&&r.name==local)target=&r;
        if(!target)return K::Invalid;
        switch(phase.load()){
        case State::Reserved:case State::Armed:case State::Dispatching:return K::Pending;
        case State::Transferred:break;
        case State::Conflict:return K::Conflict;
        default:return K::Unsupported;
        }
    }
    std::lock_guard guard(serial);
    Q table=currentTable();
    if(state==K::Pending){
        state=prepare(table);
        if(state==K::Ready){
            published.store(table,std::memory_order_release);
            for(size_t i=0;i<ordered.size();++i)if(isLoose(ordered[i]->mode)){
                char msg[96]{};
                sprintf_s(msg,"kind=%s key=%04X bytes=%u",ordered[i]->mode==Mode::LooseModel?"model":"texture",plan.keys[i],ordered[i]->bytes);
                logger("loose-ready",msg);
            }
            logger("archive-native","keys-ready");
        }else if(state!=K::Pending)logger("archive-native",state==K::Exhausted?"exhausted":state==K::Conflict?"conflict":"unsupported");
    }
    if(state!=K::Ready)return state;
    if(!table||published.load()!=table)return K::Conflict;
    for(size_t i=0;i<ordered.size();++i)if(ordered[i]==target){*out=plan.keys[i];return K::Ready;}
    return K::Invalid;
}catch(...){return K::Invalid;}
}
