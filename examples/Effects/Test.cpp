// SPDX-License-Identifier: MIT
#include "Arrival.hpp"
#include <cstring>
#include <initializer_list>
static bool loaded=false;
int main(){
    HybridServices s{}; HybridArchives a{}; HybridEffectIds ids{};
    int owner=0;
    s.size=sizeof s;s.archives=&a;a.size=56;a.version=1;
    a.state=[](void*){return HybridArchiveState::Transferred;};
    a.registerEffect=[](void*,const char* pack,const char* event,HybridEffectIds* out){
        if(out->size!=16 || std::strcmp(pack,"FX/Arrival") || std::strcmp(event,"ExampleMod/FX/Event"))
            return HybridNativeKeyState::Invalid;
        *out={16,1,2,3};return HybridNativeKeyState::Ready;
    };
    a.resolveEffect=[](void*,uint32_t p)->uint32_t{return p==1 && loaded?2:0;};
    if(arrival::prepare(&s,&owner,ids)!=HybridNativeKeyState::Unsupported)return 1;
    a.size=sizeof a;
    if(arrival::prepare(&s,&owner,ids)!=HybridNativeKeyState::Ready)return 2;
    arrival::Capture trace{};
    for(bool active:{false,true,false,true}){
        loaded=active;
        auto id=arrival::select(&s,&owner,ids.pack,9);
        if(id!=(active?2u:9u))return 3;
        trace.add({1,1,1,1,0,1,0,9,0,0,0,0,0,id,1});
    }
    if(!trace.write(stdout))return 4;
    for(int i=0;i<509;i++)trace.add({});
    return trace.used==512 && trace.lost==1 ? 0 : 5;
}
