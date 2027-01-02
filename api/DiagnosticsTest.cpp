// SPDX-License-Identifier: MPL-2.0
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "Api.cpp"
#define CHECK(x) do{if(!(x)){printf("FAIL %d\n",__LINE__);return 2;}}while(0)

struct FakeMemory {
    hookQuery::Bytes bytes{};
    hookQuery::Image target;
    bool readable=true;
    bool read(uintptr_t,hookQuery::Bytes& out) const {out=bytes;return readable;}
    hookQuery::Image image(uintptr_t) const {return target;}
    void redirect(uintptr_t base,const wchar_t* path){
        target={base,path};
        bytes={0xff,0x25};
        uintptr_t at=base+0x123;
        memcpy(bytes.data()+6,&at,sizeof(at));
    }
};
int main(){
    using namespace hookQuery;
    constexpr uintptr_t game=0x140000000;
    FakeMemory mem;
    mem.redirect(reinterpret_cast<uintptr_t>(&__ImageBase),L"MusubiAPI.dll");
    for(unsigned i:{0u,3u,5u,8u,11u}){
        auto& site=sites[i];
        Entry* owner=i==8?&motion::owner:i==11?&windowTick::owner:&nativeRoutes::owner;
        owner->id="HybridAPI";
        hooks[site.point]=owner;
        auto h=inspect(site,game,mem);
        Snapshot modern{sizeof(Snapshot)};
        CHECK(hostView(h,&modern) && !strcmp(modern.claimedBy,"MusubiAPI"));
        CHECK(!strcmp(modern.ownerId,h.ownerId) && modern.gameRva==h.gameRva);
        CHECK(h.size==sizeof(HybridHookSnapshot) && !strcmp(h.mismatch(),"false"));
        CHECK(!strcmp(h.ownerId,"MusubiAPI") && !strcmp(h.claimedBy,"HybridAPI"));
    }
    auto& plugin=entries["HybridAPI"];
    plugin.id="HybridAPI";plugin.directory=L"mods\\Example";
    hooks[sites[0].point]=&plugin;
    CHECK(!strcmp(inspect(sites[0],game,mem).mismatch(),"true"));
    Snapshot denied{sizeof(Snapshot)};
    CHECK(!hostView(inspect(sites[0],game,mem),&denied));
    auto& site=sites[12];
    CHECK(!strcmp(site.point,"ResourceDestroy") && site.rva==0x8bdc40);
    mem.redirect(0x180000000,L"mods\\Example\\MusubiAPI.dll");
    CHECK(!strcmp(inspect(sites[3],game,mem).mismatch(),"true"));
    CHECK(!hostView(inspect(sites[3],game,mem),&denied));
    auto h=inspect(site,game,mem);
    CHECK(h.state==State::External && h.moduleRva==0x123 && !strcmp(h.ownerId,plugin.id));
    CHECK(!strcmp(h.mismatch(),"null"));
    hooks[site.point]=&plugin;
    CHECK(!strcmp(inspect(site,game,mem).mismatch(),"false"));
    mem.target.path=L"unknown.dll";
    CHECK(!strcmp(inspect(site,game,mem).mismatch(),"null"));
    memcpy(mem.bytes.data(),site.expected,16);
    CHECK(inspect(site,game,mem).state==State::Original);
    mem.bytes[15]^=1;
    CHECK(inspect(site,game,mem).state==State::Unknown);
    mem.readable=false;
    CHECK(inspect(site,game,mem).state==State::Unreadable);
    CHECK(inspect(site,0,mem).state==State::Unsupported);

    auto contains=[](const char* needle){
        return diagnostics::json(diagnostics::capture(),1,100,{}, {},{},"").find(needle)!=std::string::npos;
    };
    plugin.state=Blocked;
    CHECK(contains(R"("failedMs":null,"totalStartupMs":null,"startupDurationMs":null)"));
    plugin.state=Accepted;plugin.startMs=10;plugin.acceptedMs=12;
    CHECK(contains(R"("totalStartupMs":null,"startupDurationMs":2)"));
    plugin.state=Ready;plugin.readyMs=50;
    CHECK(contains(R"("totalStartupMs":40,"startupDurationMs":2)"));
    plugin.state=Failed;plugin.readyMs=UINT64_MAX;plugin.failedMs=74;
    CHECK(contains(R"("failedMs":74,"totalStartupMs":64,"startupDurationMs":2)"));
    plugin.acceptedMs=UINT64_MAX;
    CHECK(contains(R"("totalStartupMs":64,"startupDurationMs":null)"));
    plugin.startMs=UINT64_MAX;
    CHECK(contains(R"("totalStartupMs":null)"));
    // Drive both failure paths without starting the status writer.
    logger=[](const char*,const char*){};
    bootTick=GetTickCount64();
    running=true;earlyThrough=UINT32_MAX;
    auto& sync=entries["Sync"];
    sync.id="Sync";sync.start=[](const HybridHost*){return 0u;};
    auto& async=entries["Async"];
    async.id="Async";async.start=[](const HybridHost*){return 1u;};
    {
        std::unique_lock lock(gate);
        pump(lock);
    }
    CHECK(sync.state==Failed && sync.failedMs!=UINT64_MAX && sync.failedMs>=sync.startMs);
    CHECK(sync.acceptedMs==UINT64_MAX && async.state==Accepted && async.failedMs==UINT64_MAX);
    complete(&async,0);
    CHECK(async.state==Failed && async.failedMs!=UINT64_MAX && async.failedMs>=async.acceptedMs);
    auto identity=HybridGetHostIdentity(&services);
    CHECK(identity && identity->size==24);
    auto old=services;
    old.hostIdentity=reinterpret_cast<const HybridHostIdentity*>(uintptr_t(1));
    for(uint32_t size:{184u,200u,208u,215u}){
        old.size=size;
        CHECK(!HybridGetHostIdentity(&old));
    }
    old=services;
    auto partial=*identity;
    old.hostIdentity=&partial;
    partial.size=16;CHECK(!HybridGetHostIdentity(&old));
    partial=*identity;partial.version=2;CHECK(!HybridGetHostIdentity(&old));
    partial=*identity;partial.subscribePlayerInput=nullptr;CHECK(!HybridGetHostIdentity(&old));
    CHECK(!identity->hostHookSnapshot("unknown",&denied));
    struct Receiver {const char* expected;unsigned calls{};bool valid=true;};
    Receiver legacy{"HybridAPI"},current{"MusubiAPI"};
    auto listener=[](void* p,const char* from,const char* topic,const void* payload,uint32_t n){
        auto& r=*static_cast<Receiver*>(p);
        ++r.calls;
        r.valid=r.valid && MusubiIsHostName(from) && !strcmp(from,r.expected) &&
            !strcmp(topic,hybrid14::inputTopic) && n==sizeof(hybrid14::PlayerInput) &&
            static_cast<const hybrid14::PlayerInput*>(payload)->trigger==9;
    };
    plugin.state=Ready;
    CHECK(services.subscribe(&plugin,hybrid14::inputTopic,listener,&legacy));
    CHECK(!identity->subscribePlayerInput(&plugin,listener,&legacy));
    CHECK(identity->subscribePlayerInput(&plugin,listener,&current));
    CHECK(!services.subscribe(&plugin,hybrid14::inputTopic,listener,&current));
    CHECK(!services.claimHook(&plugin,hybrid14::inputPoint));
    CHECK(!services.publish(&plugin,hybrid14::inputTopic,nullptr,0));
    CHECK(!services.dispatchHook(&plugin,hybrid14::inputPoint,nullptr,0));
    uintptr_t player[80]{},controller[2]{},action[3]{},input[12]{};
    uintptr_t root=uintptr_t(player);
    playerInput::base=uintptr_t(&root)-0x1e661d0;
    player[0x260/8]=uintptr_t(controller);controller[1]=uintptr_t(action);
    action[2]=uintptr_t(input);input[10]=9;
    playerInput::publishLocal(uintptr_t(input));
    CHECK(legacy.valid && current.valid && legacy.calls==1 && current.calls==1);
    plugin.state=Failed;
    playerInput::publishLocal(uintptr_t(input));
    CHECK(legacy.calls==1 && current.calls==1);
    puts("PASS host identity 2.4, legacy and modern single input dispatch");
    puts("PASS hook identity, resource observation and startup timing");
}
