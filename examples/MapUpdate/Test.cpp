// SPDX-License-Identifier: MIT
#include "MapClient.hpp"
#include <cstdio>
#define REQUIRE(expr) do{ if(!(expr)){printf("FAIL line %d\n",__LINE__);return 1;} }while(0)
static unsigned allowed=1,accepted=1,drained=0;
static HybridMapCallback pre{},post{};
static void* data{};
static void before(void* p,uintptr_t,uintptr_t){*static_cast<int*>(p)=1;}
static void after(void* p,uintptr_t self,uintptr_t arg){
    auto& i=*static_cast<int*>(p);
    if(i==2 && self==17 && arg==0x100000123ull)i=3;
}
int main(){
    using namespace example_map;
    HybridMapUpdate service{sizeof service,1,[](){return allowed;},
        [](void*,int32_t,HybridMapCallback b,HybridMapCallback a,void* p){
            if(!accepted)return 0u;
            pre=b;post=a;data=p;return 1u;
        },[](void*){return drained;}};
    HybridServices s{216,1}; s.mapUpdate=&service;
    HybridHost host{sizeof host,1,&s};host.services=&s;
    Client client;
    int state=0;
    auto start=[&](){return client.attach(&host,before,after,&state);};
    REQUIRE(start()==Result::LegacyHost);
    s.size=sizeof s;service.size=24;REQUIRE(start()==Result::Invalid);
    service.size=sizeof service;allowed=0;REQUIRE(start()==Result::Unavailable);
    allowed=1;accepted=0;REQUIRE(start()==Result::Rejected);
    accepted=1;REQUIRE(start()==Result::Shared);
    REQUIRE(start()==Result::Invalid&&pre&&post);
    pre(data,17,0x100000123ull);REQUIRE(state==1);
    state=2; // stand-in for the game's update
    post(data,17,0x100000123ull);REQUIRE(state==3);
    REQUIRE(!client.detach());drained=1;REQUIRE(client.detach());
    puts("PASS MapUpdate SDK negotiation, callbacks and drain");
}
