// SPDX-License-Identifier: MPL-2.0
// Included inside dbHost. Startup publication is serialized by lifetime.
// Read-only copies remain valid across retire/reload. Extra rows have no
// implicit dependencies. No game data is written into the original tables.
namespace actorDeps {
constexpr U base=0x156c150, second=0x1586190, count=specs[0].count;
constexpr U capacity=specs[0].capacity, bytes=capacity*144;
static_assert(second-base==count*80 && count==1332);
constexpr U sites[]={
    0x7d71f4,0x7d9598,0x80665a,0x87ff0b,0x988289,0x98899e,0xa33885,0xa33a55,0xa546e1,0xa548a1,
    0x7d7297,0x7d95d8,0x806696,0x9882c4,0x988819,0x988bf0,0xa338b7,0xa33a87,0xa33cdf,0xa54713,0xa548d3,0xa54beb
};
constexpr U expected=0x60dfe4aa;
U digest(const B* p,U n,U h=2166136261u){
    while(n--)h=(h^*p++)*16777619u;
    return h;
}
B* reserve(Q exe){
    // Reserve in a free region above the verified image, within RIP range.
    Q pos=exe+0x2000000,limit=exe+0x70000000;
    while(pos<limit){
        MEMORY_BASIC_INFORMATION m{};
        if(!VirtualQuery((void*)pos,&m,sizeof m))break;
        Q end=Q(m.BaseAddress)+m.RegionSize;
        if(end<=pos)break;
        if(m.State==MEM_FREE){
            Q addr=(pos+65535)&~Q(65535);
            if(addr+bytes<=end&&addr+bytes<limit)
                if(auto p=VirtualAlloc((void*)addr,bytes,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE))return (B*)p;
        }
        pos=end;
    }
    return nullptr;
}
struct Tables {
    B* block{};
    bool failed{};
    bool matches(Q exe,B* dest) const{
        for(U i=0;i<std::size(sites);++i){
            U site=sites[i];B op[7]{};
            B mod=(site==0x988819||site==0x988bf0)?0x2d:0x05;
            Q target=dest?Q(dest)+(i<10?0:capacity*80):exe+(i<10?base:second);
            if(!inventory::read(exe+site,op,7)||op[0]!=0x48||op[1]!=0x8d||op[2]!=mod||
                exe+site+7+int32_t(get(op+3))!=target)return false;
        }
        return true;
    }
    bool install(Q exe,U checksum){
        if(failed)return false;
        if(block)return matches(exe,block);
        failed=true;
        if(!matches(exe,nullptr))return false;
        auto mem=reserve(exe);
        if(!mem)return false;
        auto cleanup=[&](){VirtualFree(mem,0,MEM_RELEASE);return false;};
        B* tail=mem+capacity*80;
        DWORD old{};
        if(!inventory::read(exe+base,mem,count*80)||!inventory::read(exe+second,tail,count*64)||
           digest(tail,count*64,digest(mem,count*80))!=checksum||
           !VirtualProtect(mem,bytes,PAGE_READONLY,&old))return cleanup();
        // Only before the first actor row is exposed. All consumers see
        // identical original rows, even during startup and rollback.
        struct Page {void* p;DWORD protection;};
        Page pages[std::size(sites)]{};U used=0;
        auto restore=[&](){
            bool ok=true;
            while(used){
                auto page=pages[--used];
                if(!VirtualProtect(page.p,4096,page.protection,&old))ok=false;
            }
            return ok;
        };
        for(U site:sites){
            Q addr=exe+site;
            void* page=(void*)(addr&~Q(4095));
            bool seen=false;
            for(U j=0;j<used;j++)if(pages[j].p==page)seen=true;
            if(seen)continue;
            if((addr&4095)>4089||!VirtualProtect(page,4096,PAGE_EXECUTE_READWRITE,&old)){
                restore();return cleanup();
            }
            pages[used++]={page,old};
        }
        if(!matches(exe,nullptr)){restore();return cleanup();}
        auto redirect=[&](bool useCopy){
            for(U i=0;i<std::size(sites);++i){
                auto ip=exe+sites[i];
                Q target=useCopy?Q(i<10?mem:tail):exe+(i<10?base:second);
                put((B*)(ip+3),U(target-ip-7));
            }
            bool ok=true;
            for(U j=0;j<used;j++)
                if(!FlushInstructionCache(GetCurrentProcess(),pages[j].p,4096))ok=false;
            return ok&&matches(exe,useCopy?mem:nullptr);
        };
        if(!redirect(true)){
            bool reverted=redirect(false);
            restore();
            if(reverted)return cleanup();
            return false; // Keep potentially referenced storage alive.
        }
        block=mem;
        if(!restore())return false;
        failed=false;
        return true;
    }
};
Tables tables;
#ifdef ARCHIVE_FIXTURE
bool available=true;
bool ready(){return available;}
#else
bool ready(){
    std::lock_guard lock(inventory::setupMutex);
    bool first=!tables.block;
    bool ok=tables.install(image,expected);
    if(first&&ok)report("actor dependency tables ready: rows=1332 capacity=2665 sites=22");
    return ok;
}
#endif
}
