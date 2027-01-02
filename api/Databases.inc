// SPDX-License-Identifier: MPL-2.0
// One publisher at the native initialization boundary. Mod callbacks never see live buffers.
namespace dbHost {
using U=uint32_t;using Q=uintptr_t;using B=unsigned char;
using Request=HybridRowRequest;
struct Cell{U key,row;bool operator==(const Cell&)const=default;};
struct Index{U count,empty;Cell *first,*end;};
struct Resource{B pad[0x428];B* data;B gap[16];size_t size;};
static_assert(sizeof(Index)==24&&offsetof(Resource,size)==0x440);
struct Spec{U offset,rva,count,width,capacity,empty,a,b;};
constexpr Spec specs[]={
 {16,0x1e96a68,1332,812,2665,~0u,660,0},
 {200,0x1e96eb8,1080,220,2161,65535,28,36},
 {440,0x1e96f18,78,20,157,~0u,0,0},
 {32,0x1e96b98,2493,416,4987,~0u,20,32}
};
void check(bool b,const char* reason="snapshot changed"){if(!b)throw reason;}
U get(const B* p){U v;memcpy(&v,p,4);return v;}
void put(B* p,U v){memcpy(p,&v,4);}
U slot(const Index& t,U key){
    U n=U(t.end-t.first),v=(key*9)&0x7fffffff;
    U j=(((v^(v>>11))*0x8001+(key>>16))&0x7fffffff)%n;
    for(U i=0;i<n;i++,j=(j+1)%n)
        if(t.first[j].key==key||t.first[j].key==t.empty)return j;
    throw "index full";
}
struct Client {
    Entry* entry;
    HybridDatabaseBatch batch;
    std::vector<Request> rows;
    bool active{};
};
struct Delta {Cell* ptr;Cell old,next;};
struct Edit{
    Resource* res{}; Index* idx{}; B* original{};size_t size{};
    std::vector<B> next;std::vector<Delta> changes;U baseline{};
    void prepare(U id,Resource* r,Index* t,const std::vector<Request>& requests){
        if(requests.empty())return;
        auto s=specs[id];
        check(r&&t,"resource or index unavailable");
        check(r->data&&t->first,"null payload");
        check(Q(t->end)-Q(t->first)==s.capacity*8&&t->empty==s.empty,"index layout");
        U n=t->count,extra=U(requests.size());
        check(n==s.count&&n+extra<s.capacity,"row count");
        U tail=8+n*s.width;
        check(r->size>=tail&&r->size<0x800000&&get(r->data)==0&&get(r->data+4)==n,"payload header");
        std::vector<bool> seen(n);
        U used=0;
        for(U i=0;i<s.capacity;i++){
            auto [k,row]=t->first[i];
            if(k==t->empty)continue;
            check(row<n&&!seen[row]&&slot(*t,k)==i,"index mapping");
            if(id!=2)check(get(r->data+8+s.width*row)==k,"row key");
            seen[row]=true;++used;
        }
        check(used==n,"index count");
        res=r;idx=t;original=r->data;size=r->size;baseline=n;
        auto shift=extra*s.width;
        next.resize(size+shift);
        memcpy(next.data(),original,tail);
        memcpy(next.data()+tail+shift,original+tail,size-tail);
        put(next.data()+4,n+extra);
        std::vector<Cell> cells(t->first,t->end);
        Index staged{n,t->empty,cells.data(),cells.data()+cells.size()};
        auto findRow=[&](U k){
            auto v=t->first[slot(*t,k)];check(v.key==k&&v.row<n&&v.key!=t->empty,"source missing");return v.row;
        };
        for(U i=0;i<n+extra;i++){
            U pos=8+i*s.width,source=pos;
            auto row=next.data()+pos;
            if(i>=n){
                auto& d=requests[i-n];
                source=8+findRow(d.source)*s.width;
                auto j=slot(staged,d.key);
                check(cells[j].key==t->empty,"duplicate key");
                cells[j]={d.key,i};
                changes.push_back({t->first+j,t->first[j],cells[j]});
                memcpy(row,original+source,s.width);
                std::array<B,812> aux{};
                if(d.auxiliary!=~0u)memcpy(aux.data(),original+8+findRow(d.auxiliary)*s.width,s.width);
                if(d.prepare){
                    U ok{};
                    try{ok=d.prepare(d.context,d.table,d.key,row,d.auxiliary==~0u?nullptr:aux.data(),s.width);}
                    catch(...){throw "client row callback exception";}
                    check(ok!=0,"client rejected template");
                }
                if(id!=2)put(row,d.key);
            }
            for(U off:{s.a,s.b})if(off){
                size_t target=source+size_t(get(original+source+off));
                check(target>=tail&&target<size&&memchr(original+target,0,size-target),"relative string");
                put(row+off,U(target+shift-pos));
            }
        }
        for(auto& d:changes)check(cells[slot(staged,d.next.key)]==d.next,"new slot");
    }
    bool matches(bool active)const{
        if(!res)return true;
        if(res->data!=(active?next.data():original)||res->size!=(active?next.size():size)||
            idx->count!=baseline+(active?changes.size():0))return false;
        for(auto& d:changes)if(*d.ptr!=(active?d.next:d.old))return false;
        return true;
    }
    void write(bool active){
        if(!res)return;
        if(!active)for(auto it=changes.rbegin();it!=changes.rend();++it){
            std::atomic_ref<U>(it->ptr->key).store(it->old.key);
            it->ptr->row=it->old.row;
        }
        res->data=active?next.data():original;
        res->size=active?next.size():size;
        if(active)for(auto& d:changes){
            d.ptr->row=d.next.row;
            std::atomic_ref<U>(d.ptr->key).store(d.next.key);
        }
        idx->count=baseline+(active?U(changes.size()):0);
    }
};
using Generation=std::array<Edit,4>;
Entry owner{};
std::recursive_mutex lifetime;
std::vector<Client> clients;
std::vector<std::unique_ptr<Generation>> history;
Generation* current{};
bool installed{},disabled{},sealed{},busy{};
Q image{};
void (*original)(Q){};
void report(const char* msg){if(logger)logger("Database",msg);}
#include "MissingCores.inc"
#include "ActorDependencies.inc"
void notify(Client& c,bool active){
    c.active=active;
    if(c.batch.changed)try{c.batch.changed(c.batch.context,active);}catch(...){report("notification failed");}
}
void retire(){
    if(!current)return;
    auto g=current;current=nullptr;
    fallback::active.store(nullptr);
    for(auto& c:clients)if(c.active)notify(c,false);
    for(auto i=g->rbegin();i!=g->rend();++i){
        if(i->matches(true))i->write(false);
        else{
            if(i->res->data==i->next.data()){i->res->data=i->original;i->res->size=i->size;}
            disabled=true;report("ownership lost; disabled");
        }
    }
    report("retired");
}
Q beforeDestroy(void*,Q resource,U){
    std::lock_guard lock(lifetime);
    if(current&&resource)for(auto& e:*current)if(Q(e.res)==resource){retire();break;}
    return 0;
}
bool publish(Resource* const* rr,Index* const* tt)try{
    std::lock_guard lock(lifetime);
    sealed=true;
    if(current||disabled||busy||history.size()>=32)return false;
    struct Scope {Scope(){busy=true;}~Scope(){busy=false;}} scope;
    std::array<std::vector<Request>,4> reqs;
    std::vector<Client*> accepted;
    constexpr const char* labels[]={"Actor","Skill","Species","Item","Prerequisite"};
    // Keep edits private per owner. Only replay validated byte copies during
    // the final merge. No client callback runs twice, even on a shared table.
    std::deque<std::array<B,812>> cache;
    for(auto& c:clients){
        {std::lock_guard state(gate);if(!live(c.entry))continue;}
        std::array<std::vector<Request>,4> local;
        U stage=4;
        auto reject=[&](const char* reason){
            char msg[256]{};
            sprintf_s(msg,"skipped owner=%.96s table=%s reason=%.80s",c.entry->id,labels[stage],reason);
            report(msg);
        };
        try{
            for(auto& d:c.rows)local[U(d.table)].push_back(d);
            for(stage=0;stage<4;stage++){
                if(local[stage].empty())continue;
                Edit test;test.prepare(stage,rr[stage],tt[stage],local[stage]);
                if(stage==0)check(actorDeps::ready(),"actor dependency tables unavailable");
                auto s=specs[stage];size_t pos=8+s.count*s.width;
                for(auto& d:local[stage]){
                    auto& bytes=cache.emplace_back();
                    memcpy(bytes.data(),test.next.data()+pos,s.width);pos+=s.width;
                    d.context=bytes.data();
                    d.prepare=[](void* src,HybridTable,U,void* dest,const void*,U width)->U{
                        memcpy(dest,src,width);return 1;
                    };
                }
            }
            if(c.batch.prepare){
                U ok{};
                try{ok=c.batch.prepare(c.batch.context);}catch(...){throw "prerequisite exception";}
                if(!ok){reject("not ready");continue;}
            }
        }catch(const char* reason){reject(reason);continue;}
        catch(...){reject("exception");continue;}
        for(U i=0;i<4;i++)reqs[i].insert(reqs[i].end(),local[i].begin(),local[i].end());
        accepted.push_back(&c);
    }
    auto missing=fallback::stage(reqs,rr,tt);
    if(accepted.empty() && !missing)return false;
    auto g=std::make_unique<Generation>();
    constexpr const char* names[]={"Actor validation failed","Skill validation failed","Species validation failed","Item validation failed"};
    for(U i=0;i<4;i++)try{(*g)[i].prepare(i,rr[i],tt[i],reqs[i]);}
        catch(...){report(names[i]);throw;}
    for(auto& e:*g)check(e.matches(false));
    history.push_back(std::move(g));
    current=history.back().get();
    for(auto& e:*current)e.write(true);
    fallback::active.store(missing);
    if(missing)for(auto id:*missing){
        char msg[96];sprintf_s(msg,"missing-core placeholder active id=%u",id);report(msg);
    }
    for(auto c:accepted)notify(*c,true);
    char summary[160]{};
    sprintf_s(summary,"published clients=%u actor=+%u skill=+%u species=+%u item=+%u",U(accepted.size()),U(reqs[0].size()),U(reqs[1].size()),U(reqs[2].size()),U(reqs[3].size()));
    report(summary);return true;
}catch(...){report("staging rejected; original tables retained");return false;}
bool writable(void* ptr,size_t n){
    MEMORY_BASIC_INFORMATION m{};
    return ptr&&VirtualQuery(ptr,&m,sizeof m)&&m.State==MEM_COMMIT&&
        (m.Protect==PAGE_READWRITE||m.Protect==PAGE_WRITECOPY)&&Q(m.BaseAddress)+m.RegionSize-Q(ptr)>=n;
}
// The initializer queues loads. The startup state machine polls 936CF0
// before first use. The second caller is a separate consumer, never a writer.
using ReadyFn=unsigned char(*)(Q);
ReadyFn originalReady{};
constexpr U startupReturn=0xa5da37;
std::atomic<Q> pending{};
struct Inputs{
    Resource* rr[4]{};
    Index* tt[4]{};
    void readTables(Q root,const char* where){
        constexpr const char* labels[]={"Actor","Skill","Species","Item"};
        for(U i=0;i<4;i++){
            auto s=specs[i];Resource* r{};Index* t{};
            U status=~0u,count=0,rows=0;size_t size=0;
            const char* reason="ok";
            if(!inventory::read(root+s.offset,&r,8)||!writable(r,sizeof *r))reason="resource";
            else{
                memcpy(&status,r->pad+24,4);size=r->size;
                if(!inventory::read(image+s.rva,&t,8)||!writable(t,sizeof *t))reason="index";
                else{
                    count=t->count;
                    if(!writable(t->first,s.capacity*8))reason="slots";
                    else if(!status)reason="loading";
                    else if(size<8||size>0x800000||!writable(r->data,size))reason="payload";
                    else{rows=get(r->data+4);rr[i]=r;tt[i]=t;}
                }
            }
            char msg[192]{};
            sprintf_s(msg,"%s %s state=%u bytes=%zu rows=%u index=%u check=%s",where,labels[i],status,size,rows,count,reason);
            report(msg);
        }
    }
};
void init(Q ctx){
    {std::lock_guard lock(lifetime);pending=0;sealed=true;retire();}
    original(ctx);
    std::lock_guard lock(lifetime);
    Q root{};
    if(!ctx||!inventory::read(image+0x1e19c68,&root,8)||root!=ctx){report("unexpected initialization context");return;}
    Inputs trace;trace.readTables(ctx,"queued");
    pending=ctx;
}
void onReady(Q ctx,Q caller,unsigned char ok) noexcept {
    if(!ok||!ctx||caller!=image+startupReturn||pending.load()!=ctx)return;
    try{
        std::lock_guard lock(lifetime);
        if(pending.load()!=ctx)return;
        Q root{};
        if(!inventory::read(image+0x1e19c68,&root,8)||root!=ctx)return;
        pending=0;
        Inputs inputs;inputs.readTables(ctx,"ready");
        if(!publish(inputs.rr,inputs.tt))report("no database publication");
    }catch(...){report("database ready exception");}
}
unsigned char readyHook(Q ctx){
    auto caller=Q(_ReturnAddress());
    auto result=originalReady(ctx);
    onReady(ctx,caller,result);
    return result;
}
constexpr auto readySite=hookQuery::sites[17];
static_assert(readySite.rva==0x936cf0);
constexpr auto dbSite=hookQuery::sites[16];
static_assert(dbSite.rva==0x9373b0);
enum class Probe {Unreadable, Mismatch, Ready};
Probe probe(const hookQuery::Site& site){
    B bytes[16]{};
    if(!inventory::read(image+site.rva,bytes,site.length))return Probe::Unreadable;
    return memcmp(bytes,site.expected,site.length)?Probe::Mismatch:Probe::Ready;
}
bool install(){
#ifdef ARCHIVE_FIXTURE
    return true;
#else
    constexpr auto site=dbSite;
    if(!resourceDestroy::add(nullptr,-1000,beforeDestroy,nullptr,nullptr,resourceDestroy::matches,resourceDestroy::attach,&owner))return false;
    std::lock_guard guard(inventory::setupMutex);
    auto target=(void*)(image+site.rva);
    auto readyTarget=(void*)(image+readySite.rva);
    if(probe(site)==Probe::Ready&&probe(readySite)==Probe::Ready&&
       MH_CreateHook(readyTarget,(void*)readyHook,(void**)&originalReady)==MH_OK){
        if(MH_EnableHook(readyTarget)==MH_OK&&MH_CreateHook(target,(void*)init,(void**)&original)==MH_OK){
        if(MH_EnableHook(target)==MH_OK)return true;
            MH_RemoveHook(target);
        }
        MH_RemoveHook(readyTarget);
    }
    resourceDestroy::service.unsubscribe(&owner);
    return false;
#endif
}
U submit(void* token,const HybridDatabaseBatch* b)try{
    if(!b||b->size<sizeof(*b)||!b->rows||!b->count||b->count>64)return 0;
    std::lock_guard lock(lifetime);
    if(sealed||disabled)return 0;
    std::unique_lock state(gate);
    auto e=live(token);if(!e||e->state!=Starting)return 0;
    std::set<std::pair<U,U>> keys;
    for(auto& c:clients){
        if(c.entry==e)return 0;
        for(auto& r:c.rows)keys.emplace(U(r.table),r.key);
    }
    for(U i=0;i<b->count;i++){
        auto& r=b->rows[i];auto t=U(r.table);
        if(r.size<sizeof r||t>=4||r.key>=specs[t].empty||r.source==specs[t].empty||
           !keys.emplace(t,r.key).second)return 0;
    }
    if(keys.size()>128)return 0;
    Client next{e,*b,{b->rows,b->rows+b->count}};
    next.batch.rows=nullptr;
    if(hooks.contains("DatabaseInitialize")||hooks.contains("DatabaseReady"))return 0;
    clients.push_back(std::move(next));
    state.unlock();
    if(logger)logger("database-registered",e->id);
    return 1;
}catch(...){return 0;}
// Activation is independent of package registration. Never block the loader
// while the game is still making its native code available.
struct Startup {
    unsigned stable{};
    bool ready(Probe p,bool destroy){
        if(p!=Probe::Ready||!destroy){stable=0;return false;}
        return ++stable>=2;
    }
} startup;
ULONGLONG began{};
void CALLBACK poll(PTP_CALLBACK_INSTANCE,void*,PTP_TIMER timer) noexcept {
    try{
        std::lock_guard lock(lifetime);
        auto p=probe(dbSite);
        if(p==Probe::Ready)p=probe(readySite);
#ifndef ARCHIVE_FIXTURE
        constexpr B expected[]={0xe8,0xb9,0x92,0xed,0xff,0x84,0xc0};
        B actual[sizeof expected]{};
        if(p==Probe::Ready&&(!inventory::read(image+startupReturn-5,actual,sizeof actual)||
           memcmp(actual,expected,sizeof actual)))p=Probe::Mismatch;
#endif
#ifdef ARCHIVE_FIXTURE
        bool destroy=p==Probe::Ready&&probe(resourceDestroy::site)==Probe::Ready;
#else
        bool destroy=p==Probe::Ready&&resourceDestroy::available();
#endif
        auto elapsed=GetTickCount64()-began;
        if(!startup.ready(p,destroy)){
            auto why=p==Probe::Unreadable?"DatabaseInitialize unreadable":
                p==Probe::Mismatch?"DatabaseInitialize bytes not ready":
                !destroy?"ResourceDestroy not ready":"checking stable entries";
            static const char* previous{};
            if(previous!=why){report(why);previous=why;}
            if(elapsed<30000){
                LARGE_INTEGER delay{};delay.QuadPart=-100000;
                FILETIME due{delay.LowPart,DWORD(delay.HighPart)};
                SetThreadpoolTimer(timer,&due,0,0);return;
            }
            disabled=true;report("startup timed out; no database writes");
        }else{
            {
                std::lock_guard state(gate);
                owner.id="HybridAPI";owner.state=Ready;
                if(hooks.contains("DatabaseReady")||!hooks.emplace("DatabaseInitialize",&owner).second){
                    disabled=true;report("DatabaseInitialize already claimed");
                    CloseThreadpoolTimer(timer);return;
                }
                hooks.emplace("DatabaseReady",&owner);
            }
            try{installed=install();}catch(...){installed=false;}
            {
                std::lock_guard state(gate);
                if(!installed){hooks.erase("DatabaseInitialize");hooks.erase("DatabaseReady");}
                dirtySnapshot();
            }
            disabled=!installed;
            report(installed?"DatabaseInitialize installed after stable checks":"install failed after stable checks");
        }
    }catch(...){report("database startup exception");}
    CloseThreadpoolTimer(timer);
}
void arm(Q verified){
    std::lock_guard lock(lifetime);
    if((clients.empty() && fallback::declared.empty())||sealed)return;
    sealed=true;image=verified;
    if(!image){disabled=true;report("game verification failed");return;}
    auto timer=CreateThreadpoolTimer(poll,nullptr,nullptr);
    if(!timer){disabled=true;report("timer creation failed");return;}
    began=GetTickCount64();
    FILETIME now{};SetThreadpoolTimer(timer,&now,0,0);
}
U published(const char* name){
    if(!name)return 0;
    std::lock_guard lock(lifetime);
    for(auto& c:clients)if(c.active&&!strcmp(name,c.entry->id))return 1;
    return 0;
}
U copy(HybridTable kind,U key,void* dest,U bytes){
    std::lock_guard lock(lifetime);
    U id=U(kind);if(!current||!dest||id>=4||bytes!=specs[id].width)return 0;
    auto& e=(*current)[id];if(!e.res)return 0;
    for(auto& d:e.changes)if(d.next.key==key){
        memcpy(dest,e.next.data()+8+size_t(bytes)*d.next.row,bytes);return 1;
    }
    return 0;
}
const HybridDatabases service{sizeof(HybridDatabases),1,submit,published,copy};
}
