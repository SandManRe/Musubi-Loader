// SPDX-License-Identifier: MPL-2.0
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

namespace hookQuery {
using State=HybridHookState;
using Snapshot=HybridHookSnapshot;
// Keep physical and logical identity private. The public snapshot retains both raw ids.
bool hostClaim(const Entry*);
struct Observation : Snapshot {
    uint32_t claimedByHost{},ownedByHost{};
    const char* mismatch() const {
        if(!*claimedBy || !*ownerId) return "null";
        if(claimedByHost || ownedByHost) return claimedByHost==ownedByHost?"false":"true";
        return strcmp(ownerId,claimedBy)?"true":"false";
    }
};
struct Site {const char* point;uint32_t rva,length;unsigned char expected[16];};
constexpr Site sites[]={
        {"TextLookup",0x1152330,14,{0x44,0x8b,0xc2,0x8b,0x91,0x98,0x0e,0,0,0xe9,2,0,0,0}},
        {"GuardianLookup",0x7b9c00,10,{0x48,0x89,0x5c,0x24,8,0x48,0x89,0x74,0x24,0x10}},
        {"AnimationStep",0x873040,12,{0x40,0x53,0x48,0x83,0xec,0x20,0xf3,0x0f,0x11,0x89,0xf0,5}},
        {"ItemUseRate",0x8bb870,12,{0x48,0x89,0x5c,0x24,8,0x48,0x89,0x6c,0x24,0x10,0x48,0x89}},
        {"ItemLookup",0x7b9d30,14,{0x40,0x53,0x48,0x83,0xec,0x20,0x48,0x8b,0xd9,0x41,0xb8,0xff,0xff,0xff}},
        {"ItemUseRequest",0x8a5e40,14,{0x40,0x53,0x56,0x41,0x55,0x48,0x81,0xec,0xf0,0,0,0,0x48,0x8b}},
        {"InventoryQuantity",0xc4d030,14,{0x8b,0x41,0x10,0xc1,0xe8,0x12,0xa8,1,0x75,4,0x66,0x89,0x51,4}},
        {"InventoryClear",0x78b410,14,{0x40,0x53,0x48,0x83,0xec,0x20,0x33,0xc0,0x48,0x8b,0xd9,0x89,0x41,0x10}},
        {"MotionSelector",0x8662c0,14,{0x48,0x8b,0xc4,0x55,0x56,0x57,0x41,0x54,0x41,0x55,0x41,0x56,0x41,0x57}},
        {"PlayerInput.v1",0x871d70,14,{0x40,0x55,0x53,0x57,0x48,0x8d,0x6c,0x24,0xb9,0x48,0x81,0xec,0xb0,0}},
        {"ItemUseAnswer",0x8a37c0,12,{0x40,0x53,0x48,0x83,0xec,0x20,0x8b,0xd9,0x33,0xc9,0xe8,0xb1}},
        {"CommonWindowTick",0xf31df0,12,{0x48,0x8b,0xc4,0x53,0x57,0x48,0x81,0xec,0xc8,0,0,0}},
        {"ResourceDestroy",0x8bdc40,16,{0x40,0x57,0x48,0x83,0xec,0x30,0x48,0xc7,0x44,0x24,0x20,0xfe,0xff,0xff,0xff,0x48}},
        {"MapUpdate",0xD9CF60,16,{0x48,0x89,0x5c,0x24,0x18,0x48,0x89,0x7c,0x24,0x20,0x41,0x56,0x48,0x83,0xec,0x40}},
        {"ActorGroupLookup",0x13d06c0,16,{0x41,0x0f,0xb6,0xc0,0x4c,0x8b,0x41,0x10,0x89,0x54,0x24,8,0x89,0x44,0x24,12}},
        {"ActorGroupAcquire",0x13d1220,16,{0x40,0x56,0x48,0x83,0xec,0x40,0x4c,0x63,0xd2,0x48,0x8b,0xf1,0x41,0x81,0xfa,0x29}},
        {"DatabaseInitialize",0x9373b0,16,{0x40,0x55,0x41,0x54,0x41,0x55,0x41,0x56,0x41,0x57,0x48,0x8d,0xac,0x24,0x90,0xe7}},
        {"DatabaseReady",0x936cf0,16,{0x48,0x8b,0x01,0x83,0x78,0x18,0,0x0f,0x84,0x1c,0x04,0,0,0x48,0x8b,0x41}}
};
using Bytes=std::array<unsigned char,16>;
struct Image { uintptr_t base{}; std::wstring path; };
struct Process {
    bool read(uintptr_t at,Bytes& data) const {
        MEMORY_BASIC_INFORMATION mi{};
        if(!VirtualQuery(reinterpret_cast<void*>(at),&mi,sizeof(mi)) || mi.State!=MEM_COMMIT ||
           mi.Protect&(PAGE_GUARD|PAGE_NOACCESS) || !(mi.Protect&0xf0)) return false;
        SIZE_T got{};
        return ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(at),data.data(),
            data.size(),&got) && got==data.size();
    }
    Image image(uintptr_t at) const {
        MEMORY_BASIC_INFORMATION mi{};
        if(!VirtualQuery(reinterpret_cast<void*>(at),&mi,sizeof(mi)) || mi.Type!=MEM_IMAGE ||
            mi.State!=MEM_COMMIT || mi.Protect&(PAGE_GUARD|PAGE_NOACCESS) || !(mi.Protect&0xf0)) return {};
        std::wstring path(32768,0);
        auto n=GetModuleFileNameW(static_cast<HMODULE>(mi.AllocationBase),path.data(),32768);
        if(!n || n>=32768) return {};
        path.resize(n);
        return {reinterpret_cast<uintptr_t>(mi.AllocationBase),std::move(path)};
    }
};
template<size_t N> void copyId(char (&out)[N],const std::string& id){
    if(id.size()<N) std::memcpy(out,id.c_str(),id.size()+1);
}
void identify(const std::wstring& file,Observation& out){
    std::lock_guard lock(gate);
    auto claim=hooks.find(out.point);
    if(claim!=hooks.end() && claim->second){
        copyId(out.claimedBy,claim->second->id);
        out.claimedByHost=hostClaim(claim->second);
    }
    if(file.empty()) return;
    if(out.ownedByHost){copyId(out.ownerId,"MusubiAPI");return;}
    const std::string* match=nullptr;
    for(auto& [id,e]:entries){
        auto& dir=e.directory;
        if(dir.empty() || file.size()<=dir.size() || file[dir.size()]!=L'\\' ||
           CompareStringOrdinal(file.data(),int(dir.size()),dir.data(),int(dir.size()),TRUE)!=CSTR_EQUAL) continue;
        if(match) return; // ambiguous registration
        match=&id;
    }
    if(match) copyId(out.ownerId,*match);
}
template<class Memory>
Observation inspect(const Site& site,uintptr_t base,const Memory& memory){
    Observation out{};
    out.size=sizeof(Snapshot);
    strcpy_s(out.point,site.point);
    out.gameRva=site.rva;
    out.state=base?State::Unknown:State::Unsupported;
    auto at=base+site.rva;
    std::wstring file;
    for(unsigned hop=0;base && hop<=4;++hop){
        if(hop){
            auto image=memory.image(at);
            if(image.base){
                if(image.base!=base && at>=image.base && at-image.base<=UINT32_MAX){
                    auto leaf=std::filesystem::path(image.path).filename().u8string();
                    if(!leaf.empty() && leaf.size()<sizeof(out.module)){
                        std::memcpy(out.module,leaf.data(),leaf.size());
                        out.state=State::External;
                        out.moduleRva=static_cast<uint32_t>(at-image.base);
                        out.ownedByHost=image.base==reinterpret_cast<uintptr_t>(&__ImageBase);
                        file=std::move(image.path);
                    }
                }
                break;
            }
        }
        if(hop==4) break;
        Bytes b{};
        if(!memory.read(at,b)){out.state=State::Unreadable;break;}
        if(!hop && !std::memcmp(b.data(),site.expected,site.length)){out.state=State::Original;break;}
        uintptr_t next{};
        if(b[0]==0xe9){
            int32_t displacement{};
            std::memcpy(&displacement,b.data()+1,4);
            next=at+5+displacement;
        }else if(b[0]==0xff && b[1]==0x25 && !b[2] && !b[3] && !b[4] && !b[5]){
            std::memcpy(&next,b.data()+6,8);
        }else if(b[0]==0x48 && b[1]==0xb8 && b[10]==0xff && b[11]==0xe0){
            std::memcpy(&next,b.data()+2,8);
        }else break;
        if(next<65536 || next==at) break;
        ++out.hops;
        at=next;
    }
    identify(file,out);
    return out;
}
uint32_t count(){return static_cast<uint32_t>(std::size(sites));}
const char* at(uint32_t i){return i<count()?sites[i].point:nullptr;}
Observation sample(const Site& site){
    static const uintptr_t base=settings::verifiedGame();
    return inspect(site,base,Process{});
}
uint32_t snapshot(const char* name,Snapshot* out) try {
    if(!name || !out || out->size<sizeof(Snapshot)) return 0;
    for(auto& site:sites) if(!strcmp(site.point,name)){
        *out=sample(site);
        return 1;
    }
    return 0;
}catch(...){return 0;}
uint32_t hostView(const Observation& observed,Snapshot* out){
    if(!out || out->size<sizeof(Snapshot) || observed.state!=State::External ||
       !observed.ownedByHost || !observed.claimedByHost)return 0;
    *out=observed;
    strcpy_s(out->claimedBy,"MusubiAPI");
    return 1;
}
uint32_t hostSnapshot(const char* name,Snapshot* out) try {
    if(!name || !out || out->size<sizeof(Snapshot))return 0;
    for(auto& site:sites)if(!strcmp(site.point,name))return hostView(sample(site),out);
    return 0;
}catch(...){return 0;}
const HybridHooks service{sizeof(HybridHooks),1,count,at,snapshot};
using Batch=std::array<Observation,std::size(sites)>;
Batch collect(){
    Batch batch{};
    for(size_t i=0;i<batch.size();++i) batch[i]=sample(sites[i]);
    return batch;
}
}
