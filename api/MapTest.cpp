// SPDX-License-Identifier: MPL-2.0
#include "Api.cpp"
#include <thread>
#define CHECK(x) do{if(!(x)){printf("FAIL MapUpdate %d\n",__LINE__);return 2;}}while(0)
namespace mu=mapUpdate;
static thread_local std::string trace;
static std::atomic<unsigned> calls{},errors{};
constexpr uintptr_t context=0x100000009ull;
static void native(uintptr_t self,uintptr_t arg){
    ++calls;
    if(arg!=context)++errors;
    trace+="N";
    if(self==100)mu::dispatch(101,arg);
}
static void before(void* ctx,uintptr_t self,uintptr_t arg){
    if(arg!=context)++errors;
    trace+=*static_cast<char*>(ctx);
}
static void after(void* ctx,uintptr_t self,uintptr_t arg){
    if(arg!=context)++errors;
    trace+=char(*static_cast<char*>(ctx)+32);
    trace+=std::to_string(self);
}
__declspec(noinline) static void fixture(uintptr_t self,uintptr_t arg){
    ++calls;
    if(self==27 && arg==context)trace+="X";
}
int main(){
    CHECK(MusubiBootV1(1,[](const char*,const char*){}));
    CHECK(HybridGetMapUpdate(&services)==&mu::service);
    auto old=services;
    for(auto size:{160u,200u,208u,216u,223u}){old.size=size;CHECK(!HybridGetMapUpdate(&old));}
    old.size=216;CHECK(HybridGetHostIdentity(&old)&&HybridGetResourceDestroy(&old));
    auto bad=mu::service;old=services;old.mapUpdate=&bad;
    bad.unsubscribe=nullptr;CHECK(!HybridGetMapUpdate(&old));
    bad=mu::service;bad.version=2;CHECK(!HybridGetMapUpdate(&old));
    CHECK(!mu::available());
    auto& a=entries["AutoProcess"];a.id="AutoProcess";a.state=Accepted;
    auto& b=entries["Bird"];b.id="Bird";b.state=Ready;
    auto& c=entries["C"];c.id="C";c.state=Ready;
    static int installs{};
    auto install=[](){++installs;mu::original=native;return true;};
    auto valid=[](bool){return true;};
    auto reject=[](bool){return false;};
    char A='A',B='B';
    CHECK(!mu::add(&a,0,nullptr,nullptr,nullptr,valid,install));
    CHECK(!mu::add(nullptr,0,before,nullptr,&A,valid,install));
    hooks["MapUpdate"]=&c;
    CHECK(!mu::add(&a,0,before,after,&A,valid,install)&&hooks["MapUpdate"]==&c);
    hooks.erase("MapUpdate");
    CHECK(!mu::add(&a,0,before,after,&A,reject,install));
    CHECK(!mu::add(&a,0,before,after,&A,valid,[](){return false;}));
    CHECK(!hooks.contains("MapUpdate"));
    CHECK(mu::add(&b,100,nullptr,after,&B,valid,install));
    CHECK(!mu::add(&a,0,before,after,&A,reject,install));
    CHECK(mu::add(&a,0,before,after,&A,valid,install));
    CHECK(!mu::add(&a,0,before,after,&A,valid,install));
    mu::dispatch(8,context);CHECK(trace=="Nb8");
    a.state=Ready;mu::changed(a);trace.clear();
    c.state=Starting;
    CHECK(mu::add(&c,0,before,nullptr,&A,valid,install));
    c.state=Failed;mu::changed(c);
    CHECK(!mu::unsubscribe(&c));
    c.state=Ready;
    CHECK(mu::add(&c,0,[](void*,uintptr_t,uintptr_t){throw 1;},after,nullptr,valid,install));
    mu::dispatch(100,context);
    CHECK(trace=="ANANb101a101b100a100"&&calls==3&&!errors&&installs==1);
    CHECK(mu::unsubscribe(&c)&&mu::unsubscribe(&a)&&mu::unsubscribe(&b));
    CHECK(mu::add(&a,0,before,after,&A,valid,install));
    CHECK(mu::add(&b,100,nullptr,after,&B,valid,install));
    auto run=[](){for(int i=0;i<1000;++i){
        trace.clear();mu::dispatch(42,context);if(trace!="ANb42a42")++errors;
    }};
    std::thread x(run),y(run);x.join();y.join();
    CHECK(!errors&&calls==2003&&installs==1);
    CHECK(mu::add(&c,10,[](void* t,uintptr_t,uintptr_t){
        if(mu::unsubscribe(t))++errors;
    },nullptr,&c,valid,install));
    mu::dispatch(42,context);
    CHECK(!errors&&mu::unsubscribe(&c)&&mu::unsubscribe(&b));
    auto target=reinterpret_cast<void*>(&fixture);
    auto status=MH_Initialize();
    CHECK(status==MH_OK || status==MH_ERROR_ALREADY_INITIALIZED);
    CHECK(MH_CreateHook(target,(void*)mu::dispatch,(void**)&mu::original)==MH_OK);
    CHECK(MH_EnableHook(target)==MH_OK);
    auto h=hookQuery::inspect(mu::site,uintptr_t(target)-mu::site.rva,hookQuery::Process{});
    CHECK(mu::verified(h,true)&&!strcmp(h.mismatch(),"false"));
    HybridHookSnapshot modern{sizeof modern};
    CHECK(hookQuery::hostView(h,&modern)&&!strcmp(modern.claimedBy,"MusubiAPI"));
    mu::Original volatile invoke=fixture;
    trace.clear();invoke(27,context);
    CHECK(trace=="AXa27"&&calls==2005&&!errors);
    CHECK(mu::unsubscribe(&a)&&MH_DisableHook(target)==MH_OK&&MH_RemoveHook(target)==MH_OK);
    puts("PASS MapUpdate: ABI, startup, ownership, rollback, order, nested, concurrency, drain, fixture");
}
