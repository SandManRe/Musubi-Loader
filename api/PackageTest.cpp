#define ARCHIVE_FIXTURE
#include "Api.cpp"
#include <thread>
#include <psapi.h>
#include "../examples/Loose/LoosePair.hpp"
struct Declarations {
    std::deque<std::string> strings;
    std::vector<HybridArchiveEntry> rows;
    explicit Declarations(const std::filesystem::path& dir){
        std::ifstream in(dir/"fixture.txt");
        std::string key,sha;uint32_t mode,slot,index;
        while(in>>key>>sha>>mode>>slot>>index){
            strings.push_back(key);auto name=strings.back().c_str();
            strings.push_back(sha);
            rows.push_back({name,strings.back().c_str(),HybridArchiveMode(mode),slot,index});
        }
    }
};
namespace ar=archives;
#define VERIFY(x) do{if(!(x)){printf("FAIL %d\n",__LINE__);return 2;}}while(0)
std::atomic<int> reads{},calls{};
HANDLE WINAPI readFake(LPCWSTR,DWORD,DWORD,LPSECURITY_ATTRIBUTES,DWORD,DWORD,HANDLE){
    ++reads;return nullptr;
}
void openFake(){ar::first(L"archive_00.lnk",GENERIC_READ,0,nullptr,OPEN_EXISTING,0,nullptr);}
uint32_t initFake(void* p,const wchar_t*){
    ++calls;
    if(ar::state(p)!=ar::State::Dispatching)return 0;
    openFake();
    if(GetLastError()!=ERROR_BUSY)return 0;
    Sleep(20);return 1;
}
int wmain(int argc,wchar_t** argv){
    VERIFY(argc==2||argc==3);
    namespace fs=std::filesystem;
    auto root=fs::current_path();
    VERIFY(root.filename().wstring().starts_with(L"fixture-")&&fs::exists(root/"lab-only")&&!fs::exists(root/"nioh2.exe"));
    std::wstring mode=argv[1];
    logger=[](const char* a,const char* b){printf("%s %s\n",a,b);};
    paths::root=root.native();
    TestArchiveSlot(readFake);
    auto owner=[&](const char* id)->Entry&{
        auto& e=entries[id];e.id=id;e.state=Starting;e.directory=(root/"mods"/id).native();return e;
    };
    auto& x=owner("OverrideFixture");auto& y=owner("JingyuniaoDatabaseProbe");auto& z=owner("Other");
    Declarations first(x.directory),added(y.directory);
    VERIFY(first.rows.size()==1&&added.rows.size()>=2);
    auto d=first.rows[0];
    auto birds=added.rows.data();
    HybridArchivePackage a{sizeof(a),1,&d,initFake,&x},b{sizeof(b),uint32_t(added.rows.size()),birds,nullptr,nullptr};
    auto s=services.archives;
    VERIFY(s->size==96&&s->version==1);
    namespace nk=ar::nativeKeys;
    using K=HybridNativeKeyState;
    uint32_t id=9;
    if(mode==L"loose"||mode==L"mixed"||mode==L"reject-loose"){
        bool mixed=mode==L"mixed";
        y.directory=(root/"mods"/"Example.Folder").native();
        z.directory=(root/"mods"/"Second").native();
        Declarations left(y.directory),right(z.directory);
        HybridArchivePackage l{sizeof(l),uint32_t(left.rows.size()),left.rows.data(),nullptr,nullptr};
        HybridArchivePackage r{sizeof(r),uint32_t(right.rows.size()),right.rows.data(),nullptr,nullptr};
        HybridHost host{};
        host.size=sizeof(host);host.abi=HYBRID_ABI;host.token=&y;host.services=&services;
        looseExample::Keys pair{};
        if(mode==L"loose"){
            VERIFY(left.rows.size()==2);
            HybridArchiveEntry pairRows[]={left.rows[0],left.rows[1]};
            VERIFY(looseExample::submit(&host,pairRows));
        }else VERIFY(s->registerPackage(&y,&l));
        VERIFY(s->registerPackage(&z,&r));
        x.state=y.state=z.state=Accepted;
        ar::arm(1);
        if(mode==L"reject-loose"){VERIFY(ar::phase==ar::State::Failed);return 0;}
        VERIFY(ar::phase==ar::State::Armed);
        VERIFY(nk::checkMounts(mixed?21:20)==K::Ready&&nk::checkMounts(19)==K::Pending&&nk::checkMounts(22)==K::Conflict);
        VERIFY(nk::checkMounts(mixed?20:21)==(mixed?K::Pending:K::Conflict));
        VERIFY(ar::cache::activePins.size()==3);
        VERIFY(looseExample::query(&host,pair)==K::Pending&&!pair.model&&!pair.texture);
        openFake();
        VERIFY(ar::phase==ar::State::Transferred);
        VERIFY(looseExample::query(&host,pair)==K::Ready&&pair.model&&pair.texture&&pair.model!=pair.texture);
        std::set<uint32_t> keys;
        for(auto owner:{&y,&z})for(auto& rec:ar::batches.at(owner->id).rows){
            auto name=rec.name.c_str()+1;
            uint32_t slot=55,row=66;
            if(ar::isLoose(rec.mode)){
                VERIFY(rec.row==UINT32_MAX&&rec.offset==0&&rec.loose.starts_with("mods/"));
                VERIFY(!s->resolve(owner,name,&slot,&row)&&slot==55&&row==66);
                VERIFY(s->nativeKey(owner,name,&id)==K::Ready&&keys.insert(id).second);
                int idx=nk::byId(1,id,-1)-nk::firstIndex;
                VERIFY(idx>=0&&idx<int(nk::ordered.size())&&nk::ordered[idx]==&rec);
                auto expected=owner==&z?"mods/Second/resources/blue.g1t":
                    rec.mode==ar::Mode::LooseModel?"mods/Example.Folder/resources/hero.mdltexpk":"mods/Example.Folder/resources/blue.g1t";
                VERIFY(std::string(rec.nativeName())==expected);
                HANDLE writer=CreateFileW((root/rec.loose).c_str(),GENERIC_WRITE,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
                VERIFY(writer==INVALID_HANDLE_VALUE&&GetLastError()==ERROR_SHARING_VIOLATION);
            }else{
                VERIFY(mixed&&s->resolve(owner,name,&slot,&row)&&slot==20&&row==0);
                VERIFY(std::string(rec.nativeName())==rec.full.substr(1));
            }
            auto bytes=s->copyResource(owner,name,nullptr,0);
            VERIFY(bytes==rec.bytes&&bytes);
            ar::Bytes out(bytes);
            VERIFY(!s->copyResource(owner,name,out.data(),bytes-1));
            VERIFY(s->copyResource(owner,name,out.data(),bytes)==bytes&&ar::cache::digest(out)==rec.digest);
        }
        VERIFY(keys.size()==3&&s->nativeKey(&z,"Hero/Model",&id)==K::Invalid&&!id);
        VERIFY(fs::exists(root/"archive"/"archive_20.lnk")==mixed);
        puts("loose-ok");return 0;
    }
    if(mode==L"keys"||mode==L"flip"){
        nk::Plan plan;
        VERIFY(nk::allocate(2,[](auto k){return k==nk::low;},plan)==K::Exhausted&&!plan.keys[0]);
        VERIFY(nk::allocate(2,[](auto){return -1;},plan)==K::Unsupported);
        VERIFY(nk::allocate(2,[](auto k){return k!=nk::low+1;},plan)==K::Ready&&plan.keys[1]==nk::low+2);
        HybridArchiveEntry twice[]={birds[0],birds[0]};
        HybridArchivePackage one{sizeof(one),2,twice,nullptr,nullptr};
        VERIFY(!s->registerPackage(&y,&one));
        one.count=1;
        auto left=mode==L"flip"?&y:&z,right=left==&y?&z:&y;
        VERIFY(s->registerPackage(left,&one)&&s->registerPackage(right,&one));
        y.state=z.state=Accepted;
        ar::sealed=true;
        nk::install();
        ar::phase=ar::State::Transferred;
        VERIFY(s->nativeKey(&y,"purity/model",&id)==K::Ready&&id==nk::low+1);
        VERIFY(nk::byId(1,id,-1)==30000&&nk::byId(2,id,-1)==-1&&nk::byId(1,nk::low,7)==7);
        VERIFY(s->nativeKey(&z,"purity/model",&id)==K::Ready&&id==nk::low+2);
        VERIFY(s->nativeKey(&x,"purity/model",&id)==K::Invalid&&!id);
        puts("keys-ok");return 0;
    }
    if(mode==L"effects"){
        using namespace ar::effectIds;
        std::set<unsigned> all;
        for(uint32_t k=0xff40;k<0xff80;k++){
            VERIFY(!choose(k,[](uint32_t){return false;}).event);
            for(uint32_t skip=0;skip<32;skip++){
                auto pair=choose(k,[&](uint32_t x){return (x-780000)%32>=skip;});
                VERIFY(pair.event&&pair.visual==pair.event+32&&all.insert(pair.event).second&&all.insert(pair.visual).second);
            }
        }
        VERIFY(all.size()==4096);
        ar::effects::Event e;
        std::ifstream in("pack.bin",std::ios::binary);
        ar::Bytes bytes((std::istreambuf_iterator<char>(in)),{});
        VERIFY(ar::effects::profile(bytes,e));
        auto packHash=ar::cache::digest(bytes);
        ar::Bytes row(36);
        memcpy(row.data(),expected.data(),36);
        auto rowHash=ar::cache::digest(row);
        ar::cache::payload=root/"pair.bin";
        {
            std::ofstream out(ar::cache::payload,std::ios::binary);
            out.write((char*)bytes.data(),bytes.size());out.write((char*)row.data(),36);
        }
        HybridArchiveEntry fx[]={{"spark",packHash.c_str(),HybridArchiveMode::NativeAdd},
                                 {"trigger",rowHash.c_str(),HybridArchiveMode::Add}};
        HybridArchivePackage package{sizeof(package),2,fx};
        for(auto owner:{&y,&z}){
            VERIFY(s->registerPackage(owner,&package));
            owner->state=Accepted;
            auto& rows=ar::batches.at(owner->id).rows;
            rows[0].bytes=uint32_t(bytes.size());rows[1].offset=bytes.size();rows[1].bytes=36;
        }
        ar::sealed=true;nk::install();ar::phase=ar::State::Transferred;
        HybridEffectIds left{sizeof(left)},right{sizeof(right)},again{sizeof(again)};
        VERIFY(s->registerEffect(&y,"spark","trigger",&left)==K::Ready);
        VERIFY(s->registerEffect(&y,"spark","trigger",&again)==K::Ready&&again.event==left.event);
        VERIFY(s->registerEffect(&z,"spark","trigger",&right)==K::Ready);
        VERIFY(left.pack!=right.pack&&left.event!=right.event&&left.visual!=right.visual);
        VERIFY(!s->resolveEffect(&y,left.pack));
        ar::effects::storage[left.pack-nk::low].loaded=1;
        VERIFY(s->resolveEffect(&y,left.pack)==left.event&&!s->resolveEffect(&z,left.pack));
        bytes[220]^=1;
        VERIFY(!ar::effects::profile(bytes,e));
        puts("effects-ok");return 0;
    }
    if(mode==L"empty"){ar::arm(1);VERIFY(ar::phase==ar::State::None);return 0;}
    if(mode==L"large"||mode==L"oversize"||mode==L"large-override"){
        VERIFY(s->registerPackage(&y,&b));
        if(mode==L"large-override")VERIFY(s->registerPackage(&x,&a));
        x.state=y.state=Accepted;
        ar::arm(1);
        if(mode==L"oversize"){VERIFY(ar::phase==ar::State::Failed);return 0;}
        VERIFY(ar::phase==ar::State::Armed);
        PROCESS_MEMORY_COUNTERS_EX counters{};
        VERIFY(GetProcessMemoryInfo(GetCurrentProcess(),reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&counters),sizeof counters));
        printf("assembly-peak-commit=%llu\n",static_cast<unsigned long long>(counters.PeakPagefileUsage));
        if(argc==3){puts("fixture-ready");fflush(stdout);VERIFY(getchar()=='x');}
        auto verifyCopy=[&](Entry& owner,const HybridArchiveEntry& entry){
            auto key=entry.name;
            auto n=s->copyResource(&owner,key,nullptr,0);
            if(!n||n>archiveLimits::item)return false;
            ar::Bytes out(n,0x55);
            if(s->copyResource(&owner,key,out.data(),n-1))return false;
            if(s->copyResource(&owner,key,out.data(),n)!=n||ar::cache::digest(out)!=ar::hexDigest(entry.sha256))return false;
            return true;
        };
        for(unsigned i=0;i<b.count;i++)VERIFY(verifyCopy(y,birds[i]));
        if(mode==L"large-override")VERIFY(verifyCopy(x,d));
        auto& rec=ar::batches.at(y.id).rows[0];
        rec.digest[0]^=1;
        ar::Bytes sentinel(rec.bytes,0x55);
        VERIFY(!s->copyResource(&y,birds[0].name,sentinel.data(),rec.bytes));
        VERIFY(std::all_of(sentinel.begin(),sentinel.end(),[](auto c){return c==0x55;}));
        rec.digest[0]^=1;
        openFake();
        VERIFY(ar::phase==ar::State::Transferred);
        uint32_t slot{},row{};
        VERIFY(s->resolve(&y,birds[0].name,&slot,&row)&&slot==20);
        puts("large-copy-ok");return 0;
    }
    const bool migrated=mode==L"migrated";
    if(migrated)mode=L"both";
    bool spear=mode!=L"bird",bird=mode!=L"spear";
    if(mode==L"badbase")d.baseIndex++;
    if(mode==L"new-as-override"){d.mode=HybridArchiveMode::Add;d.baseIndex=0;}
    if(mode==L"reverse")VERIFY(s->registerPackage(&x,&a));
    if(bird)VERIFY(s->registerPackage(&y,&b));
    if(spear&&mode!=L"reverse")VERIFY(s->registerPackage(&x,&a));
    if(mode==L"duplicate"){z.directory=x.directory;VERIFY(s->registerPackage(&z,&a));}
    if(mode==L"legacy")VERIFY(s->reserve(&z,initFake,&z));
    if(spear)VERIFY(!s->registerPackage(&x,&a)&&!s->reserve(&x,initFake,&x));
    d={};
    x.state=y.state=z.state=Accepted;
    if(mode==L"inactive")y.state=Failed;
    ar::arm(1);
    using S=ar::State;
    if(mode==L"inactive"){VERIFY(!ar::batches.count(y.id));bird=false;mode=L"spear";}
    if(mode==L"legacy"){VERIFY(ar::phase==S::Conflict);return 0;}
    if(mode!=L"both"&&mode!=L"reverse"&&mode!=L"bird"&&mode!=L"spear"){
        VERIFY(ar::phase==S::Failed&&ar::fakeSlot==readFake&&!calls);return 0;
    }
    VERIFY(ar::phase==S::Armed);
    if(bird)VERIFY(s->nativeKey(&y,birds[0].name,&id)==K::Pending&&!id);
    if(bird)for(unsigned i=0;i<b.count;++i){
        auto key=birds[i].name;
        auto size=s->copyResource(&y,key,nullptr,0);
        VERIFY(size&&!s->copyResource(&x,key,nullptr,0));
        std::vector<unsigned char> out(size);
        VERIFY(!s->copyResource(&y,key,out.data(),size-1));
        VERIFY(s->copyResource(&y,key,out.data(),size)==size);
        VERIFY(ar::cache::digest(out)==ar::hexDigest(birds[i].sha256));
    }
    if(argc==3){
        puts("fixture-ready");fflush(stdout);
        VERIFY(getchar()=='x');
    }
    z.state=Starting;VERIFY(!s->registerPackage(&z,&b));
    uint32_t slot{},row{};
    VERIFY(!s->resolve(&y,birds[0].name,&slot,&row));
    std::thread t(openFake);openFake();t.join();openFake();
    VERIFY(ar::fakeSlot==readFake&&reads==3&&calls==int(spear)&&ar::phase==S::Transferred);
    if(bird){
        VERIFY(s->nativeKey(&y,birds[0].name,&id)==K::Ready&&id==nk::low+1);
        VERIFY(s->nativeKey(&y,birds[1].name,&id)==K::Ready&&id==nk::low+2);
        std::set<uint32_t> distinct;
        for(unsigned i=0;i<12;++i){
            VERIFY(s->nativeKey(&y,birds[i].name,&id)==K::Ready&&distinct.insert(id).second);
        }
        VERIFY(s->nativeKey(&y,birds[12].name,&id)==K::Invalid&&!id);
        VERIFY(s->nativeKey(&x,birds[0].name,&id)==K::Invalid&&!id);
    }
    if(bird){
        using T=HybridEffectKind;
        HybridEffectView v{sizeof(v)},second{sizeof(v)};
        for(unsigned i=22;i<49;i++){
            auto key=birds[i].name;
            auto kind=(i==23||i==24)?T::G1T:T::G1E;
            VERIFY(!s->acquireEffect(&x,key,kind,&v)&&!v.lease);
            VERIFY(!s->acquireEffect(&y,key,kind==T::G1T?T::G1E:T::G1T,&v));
            VERIFY(s->acquireEffect(&y,key,kind,&v)&&v.lease&&v.bytes);
            VERIFY(s->acquireEffect(&y,key,kind,&second)&&v.data==second.data&&v.lease!=second.lease);
            VERIFY(!s->parseEffect(&x,v.lease)&&!s->releaseEffect(&x,v.lease));
            VERIFY(s->releaseEffect(&y,v.lease)&&!s->releaseEffect(&y,v.lease)&&!s->parseEffect(&y,v.lease));
            VERIFY(bool(s->parseEffect(&y,second.lease))==(kind==T::G1E));
            VERIFY(s->releaseEffect(&y,second.lease));
        }
        VERIFY(b.count==51);
        HybridEffectIds real{sizeof(real)};
        VERIFY(s->registerEffect(&y,birds[49].name,birds[50].name,&real)==K::Ready);
        VERIFY(real.pack&&real.event&&real.visual==real.event+32&&!s->resolveEffect(&y,real.pack));
        HybridEffectIds invalid{sizeof(invalid)};
        VERIFY(s->registerEffect(&y,birds[0].name,birds[22].name,&invalid)==(migrated?K::Invalid:K::Unsupported));
        VERIFY(!invalid.event&&!s->resolveEffect(&y,0xff41));
    }
    if(spear)VERIFY(s->resolve(&x,first.rows[0].name,&slot,&row)&&slot==20&&row==0);
    if(bird)for(unsigned i=0;i<b.count;i++){
        auto full=[](auto& entry){return (entry.mode==HybridArchiveMode::NativeAdd?std::string("JINGYUNIAODATABASEPROBE/"):std::string{})+entry.name;};
        if(migrated&&i<12){
            VERIFY(!s->resolve(&y,birds[i].name,&slot,&row));
            VERIFY(ar::isLoose(ar::batches.at(y.id).rows[i].mode));
            continue;
        }
        VERIFY(s->resolve(&y,birds[i].name,&slot,&row)&&slot==20&&row==int(spear)+std::count_if(birds+(migrated?12:0),birds+b.count,[&](const auto& r){return full(r)<full(birds[i]);}));
        VERIFY(!s->resolve(&x,birds[i].name,&slot,&row));
    }
    return 0;
}
