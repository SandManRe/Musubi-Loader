// SPDX-License-Identifier: MPL-2.0
// Inside archives. Registration retains copies of values, never descriptor pointers.
namespace fs=std::filesystem;
using namespace archiveFormat;
using Mode=HybridArchiveMode;
constexpr bool isLoose(Mode mode){return mode==Mode::LooseModel||mode==Mode::LooseTexture;}
constexpr bool isNative(Mode mode){return mode==Mode::NativeAdd||isLoose(mode);}
static_assert(U(Mode::NativeAdd)==2 && U(Mode::LooseModel)==3 && U(Mode::LooseTexture)==4);
struct Record {
    std::string name,digest;
    HybridArchiveMode mode;
    U base,index;
    U row=UINT32_MAX;
    Q offset{}; U bytes{};
    std::string full,loose;
    const char* nativeName()const{return loose.empty()?full.c_str()+1:loose.c_str();}
};
struct Batch { Request request; std::vector<Record> rows; };
std::map<std::string,Batch> batches;
static_assert(offsetof(HybridArchives,registerPackage)==24);
static_assert(offsetof(HybridArchives,resolve)==32 && offsetof(HybridArchives,copyResource)==40);
static_assert(sizeof(HybridArchiveEntry)==32 && sizeof(HybridArchivePackage)==32);
std::string normalize(const char* s){
    check(s && strnlen(s,241)<=240,"invalid-key");
    return canonicalName(std::wstring(s,s+strlen(s)));
}
std::string hexDigest(const char* p){
    check(p && strnlen(p,65)==64,"invalid-digest");
    std::string s=p;
    for(auto& c:s){
        if(c>='a'&&c<='f')c-=32;
        check((c>='0'&&c<='9')||(c>='A'&&c<='F'),"invalid-hex");
    }
    return s;
}
uint32_t submit(void* token,const HybridArchivePackage* p) try {
    std::lock_guard lock(gate);
    auto e=live(token);
    if(sealed||!e||e->state!=Starting||e->meta.earlyOrder||!p||p->size<sizeof(*p)||
       !p->entries||!p->count||p->count>65535||batches.count(e->id))return 0;
    for(auto& r:requests)if(r.owner==e)return 0;
    Batch b{{e,p->onFirst,p->context},{}};
    std::set<std::string> keys;
    for(uint32_t i=0;i<p->count;++i){
        auto& d=p->entries[i];
        auto key=normalize(d.name);
        if(!keys.insert(key).second)return 0;
        auto full=key;
        if(isNative(d.mode)){
            auto owner=normalize(e->id);
            if(owner.find('/',1)!=std::string::npos||owner.size()+key.size()>241)return 0;
            full=owner+key;
        }
        if(d.mode==HybridArchiveMode::Add||isNative(d.mode)){if(d.baseArchive||d.baseIndex)return 0;}
        else if(d.mode!=HybridArchiveMode::Override||d.baseArchive>=20)return 0;
        b.rows.push_back({key,hexDigest(d.sha256),d.mode,d.baseArchive,d.baseIndex});
        b.rows.back().full=std::move(full);
    }
    batches.emplace(e->id,std::move(b));
    phase=State::Reserved;
    return 1;
}catch(...){return 0;}
bool completePlan(){
    for(auto& [id,b]:batches)
        if(!live(b.request.owner)||b.request.owner->state==Starting)return false;
    return true;
}
uint32_t locate(void* token,const char* name,uint32_t* archive,uint32_t* index) try {
    std::lock_guard lock(gate);
    auto e=live(token);
    if(!e||!name||!archive||!index||phase!=State::Transferred)return 0;
    auto it=batches.find(e->id);
    auto key=normalize(name);
    if(it!=batches.end())for(auto& r:it->second.rows)if(r.name==key&&r.row!=UINT32_MAX){
        *archive=20;*index=r.row;return 1;
    }
    return 0;
}catch(...){return 0;}
#include "NativeKeys.inc"
bool dispatchPackages(const wchar_t* path) try {
    // Once sealed, keep resource offsets stable even if a client stops.
    nativeKeys::install();
    for(auto& [id,b]:batches){
        auto& r=b.request;
        {std::lock_guard lock(gate);if(!live(r.owner))continue;}
        if(r.attach&&!r.attach(r.context,path)){
            if(logger)logger("archive-attach-failed",r.owner->id);
            return false;
        }
    }
    return true;
}catch(...){return false;}
#include "Cache.inc"
#include "CopyResource.inc"
