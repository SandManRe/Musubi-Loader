// SPDX-License-Identifier: MPL-2.0
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

namespace groundContact {
std::atomic<uintptr_t> image{};
using State=HybridGroundState;
State classify(float gap,float ny,unsigned adjustment,unsigned hazard){
    if(hazard||!std::isfinite(gap)||!std::isfinite(ny)||ny<=0||ny>1.001f)return State::Unknown;
    if(gap==0)return State::Surface;
    if(gap>0&&!adjustment)return State::AirborneCandidate;
    return State::Unknown;
}
struct Body{
    unsigned char bytes[0x290];
    template<class T> T get(unsigned o)const{T v{};memcpy(&v,bytes+o,sizeof v);return v;}
};
bool pointer(uintptr_t p){return p>=0x10000&&p<=0x7ffffffff000ULL&&!(p&7);}
bool resolve(uintptr_t base,uintptr_t& actor,uintptr_t& body){
    uintptr_t controls{};
    return base&&settings::read(base+0x1e661d0,actor)&&pointer(actor)&&
        settings::read(actor+0x260,controls)&&pointer(controls)&&
        settings::read(controls+0x28,body)&&pointer(body);
}
uint32_t sampleLocal(HybridGroundSample* out){
    if(!out||out->size<sizeof(*out))return 0;
    *out={sizeof(*out),State::Unknown,0,0,0};
    uintptr_t base=image.load(),actor{},body{},actor2{},body2{},getter{};
    Body data{}; unsigned char land{},hazard[4]{};
    if(!resolve(base,actor,body)||!settings::read(body,data))return 0;
    auto vt=data.get<uintptr_t>(0);
    if(!pointer(vt)||!settings::read(vt+0xe8,getter)||getter!=base+0x891010||
       !settings::read(actor+0x1b0,land)||land>1||!settings::read(actor+0x557,hazard)||
       !resolve(base,actor2,body2)||actor!=actor2||body!=body2)return 0;
    auto gap=data.get<float>(0x24)-data.get<float>(0x280);
    if(!std::isfinite(gap)||data.bytes[0x225]>1)return 0;
    auto state=classify(gap,data.get<float>(0x274),data.bytes[0x225],hazard[0]|hazard[3]);
    *out={sizeof(*out),state,GetTickCount64(),gap,land};
    return 1;
}
const HybridGroundContact service{sizeof(HybridGroundContact),1,sampleLocal};
}
