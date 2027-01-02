// SPDX-License-Identifier: MPL-2.0
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "Api.cpp"
#define CHECK(x) do{if(!(x)){printf("FAIL %d\n",__LINE__);return 2;}}while(0)
#include <thread>
namespace rd=resourceDestroy;
static thread_local std::string trace;
static std::atomic<int> calls{},errors{};
static uintptr_t native(uintptr_t ptr,uint32_t flags){
    ++calls;
    if(flags!=0x80000105u)++errors;
    trace+="N";
    if(ptr==100)rd::dispatch(101,flags);
    return ptr;
}
static uintptr_t before(void* ctx,uintptr_t ptr,uint32_t flags){
    if(flags!=0x80000105u)++errors;
    trace+=*static_cast<char*>(ctx);
    return ptr;
}
static void after(void* ctx,uintptr_t state){
    trace+=char(*static_cast<char*>(ctx)+32);
    trace+=std::to_string(state);
}
// Exercise MinHook on this test executable only, with no game image.
__declspec(noinline) static uintptr_t fixture(uintptr_t resource,uint32_t flags){
    ++calls;
    return resource+flags;
}
int main(){
    CHECK(MusubiBootV1(1,[](const char*,const char*){}));
    CHECK(HybridGetResourceDestroy(&services)==&rd::service);
    auto old=services;
    for(auto n:{184u,192u,200u,207u}){old.size=n;CHECK(!HybridGetResourceDestroy(&old));}
    auto bad=rd::service;bad.unsubscribe=nullptr;old=services;old.resourceDestroy=&bad;
    CHECK(!HybridGetResourceDestroy(&old));
    auto& a=entries["A"];a.id="A";a.state=Accepted;
    auto& b=entries["B"];b.id="B";b.state=Starting;
    auto& c=entries["C"];c.id="C";c.state=Ready;
    static int installs{};
    auto install=[](){++installs;rd::original=native;return true;};
    auto valid=[](bool){return true;};
    auto reject=[](bool){return false;};
    char A='A',B='B';
    hooks["ResourceDestroy"]=&c;
    CHECK(!rd::add(&a,20,before,after,&A,valid,install));
    CHECK(hooks["ResourceDestroy"]==&c);
    hooks.clear();
    CHECK(!rd::add(&a,20,before,after,&A,reject,install));
    CHECK(!rd::add(&a,20,before,after,&A,valid,[](){return false;}));
    CHECK(!hooks.contains("ResourceDestroy"));
    CHECK(rd::add(&a,20,before,after,&A,valid,install));
    CHECK(!rd::add(&a,20,before,after,&A,valid,install));
    CHECK(!rd::add(&b,10,before,after,&B,reject,install));
    CHECK(rd::add(&b,10,before,after,&B,valid,install));
    CHECK(rd::add(&c,12,[](void*,uintptr_t,uint32_t)->uintptr_t{throw 1;},after,nullptr,valid,install));
    CHECK(installs==1 && rd::dispatch(100,0x80000105u)==100);
    CHECK(trace=="BANBANa101b101a100b100" && calls==2 && !errors);
    auto run=[](){for(int i=0;i<1000;++i){
        trace.clear();
        if(rd::dispatch(42,0x80000105u)!=42 || trace!="BANa42b42")++errors;
    }};
    std::thread x(run),y(run);x.join();y.join();
    CHECK(!errors && calls==2002);
    CHECK(rd::unsubscribe(&c));
    CHECK(rd::add(&c,5,[](void* ctx,uintptr_t,uint32_t)->uintptr_t{
        if(rd::unsubscribe(ctx))++errors;
        return 0;
    },nullptr,&c,valid,install));
    rd::dispatch(42,0x80000105u);
    CHECK(!errors && rd::unsubscribe(&c));
    CHECK(rd::unsubscribe(&a) && rd::unsubscribe(&b));
    trace.clear();CHECK(rd::dispatch(12,0x80000105u)==12 && trace=="N");
    auto target=reinterpret_cast<void*>(&fixture);
    auto status=MH_Initialize();
    CHECK(status==MH_OK || status==MH_ERROR_ALREADY_INITIALIZED);
    CHECK(MH_CreateHook(target,(void*)rd::dispatch,(void**)&rd::original)==MH_OK);
    CHECK(MH_EnableHook(target)==MH_OK);
    auto h=hookQuery::inspect(rd::site,uintptr_t(target)-rd::site.rva,hookQuery::Process{});
    CHECK(rd::verified(h,true) && !strcmp(h.mismatch(),"false"));
    HybridHookSnapshot modern{sizeof(HybridHookSnapshot)};
    CHECK(hookQuery::hostView(h,&modern) && !strcmp(modern.claimedBy,"MusubiAPI"));
    CHECK(!strcmp(h.claimedBy,"HybridAPI"));
    CHECK(rd::add(&a,20,before,after,&A,valid,install));
    rd::Original volatile invoke=fixture;
    trace.clear();
    auto previous=calls.load();
    CHECK(invoke(27,0x80000105u)==27+0x80000105u && trace=="Aa27" && calls==previous+1);
    CHECK(rd::unsubscribe(&a) && MH_DisableHook(target)==MH_OK && MH_RemoveHook(target)==MH_OK);
    puts("PASS ResourceDestroy ABI, ownership, rollback, pairing, nesting, concurrency and drain");
}
