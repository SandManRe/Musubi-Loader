// SPDX-License-Identifier: MPL-2.0
namespace cache {
using namespace archiveFormat;
void plain(const fs::path& p,bool directory=false){
    DWORD a=GetFileAttributesW(p.c_str());
    check(a!=INVALID_FILE_ATTRIBUTES && !(a&FILE_ATTRIBUTE_REPARSE_POINT) &&
          bool(a&FILE_ATTRIBUTE_DIRECTORY)==directory,"unsafe-or-missing-path");
}
Bytes read(const fs::path& p,Q limit,Q offset=0,Q size=0){
    plain(p);
    auto n=fs::file_size(p);
    if(!size)size=n;
    check(size && size<=limit && offset<=n && size<=n-offset,"bad-size");
    Bytes data(size);
    std::ifstream in(p,std::ios::binary);
    in.seekg(offset);
    check(bool(in.read(reinterpret_cast<char*>(data.data()),size)),"short-read");
    return data;
}
std::string digest(const Bytes& data){
    unsigned char hash[32]{};
    check(data.size()<=UINT32_MAX && BCryptHash(BCRYPT_SHA256_ALG_HANDLE,nullptr,0,
        const_cast<PUCHAR>(data.data()),ULONG(data.size()),hash,32)>=0,"digest-failed");
    std::string result;
    for(auto c:hash){result+="0123456789ABCDEF"[c>>4];result+="0123456789ABCDEF"[c&15];}
    return result;
}
template<class T=U>T get(const Bytes& b,size_t offset){
    check(offset<=b.size()&&sizeof(T)<=b.size()-offset,"truncated-directory");
    T value;memcpy(&value,b.data()+offset,sizeof value);return value;
}
using Origin=std::pair<U,U>;
std::map<std::string,Origin> originals(const fs::path& dir){
    std::map<std::string,Origin> names;
    for(U slot=0;slot<20;++slot){
        char file[40];sprintf_s(file,"lfm_order_%02u.bin",slot);
        auto h=read(dir/file,32<<20);
        auto n=get(h,8);
        check(get(h,0)==0x4f4d464c && get(h,4)==1 && n && n<=65535 &&
            get(h,20)==40+12*n && get(h,24)>40+12*n,"invalid-lfmo");
        for(U i=0;i<n;++i){
            auto off=get(h,48+12*i);
            check(get(h,44+12*i)==i && off>=get(h,24) && off<h.size() && h[off]=='/',"invalid-name-pointer");
            auto p=(const char*)h.data()+off;
            auto len=strnlen(p,h.size()-off);
            check(len<h.size()-off,"unterminated-key");
            std::string key(p,len);
            for(auto& c:key)if(c>='a'&&c<='z')c-=32;
            names[key]={slot,i};
        }
    }
    return names;
}
#include "Stream.inc"
void checkBase(Bytes& scratch,const fs::path& dir,const Record& r,const std::string& expected){
    char file[40];sprintf_s(file,"archive_%02u.lnk",r.base);
    auto p=dir/file;
    auto h=read(p,32,0,32);
    check(get(h,0)==0x3030334b && get<Q>(h,8)>r.index && get<Q>(h,16)==fs::file_size(p),"wrong-base-archive");
    auto row=read(p,32,32+32ull*r.index,32);
    auto n=get<Q>(row,8);
    check(n && get<Q>(row,16)==n && !get<Q>(row,24),"unsupported-base-format");
    streamItem(p,get<Q>(row,0),n,false,hexDigest(expected.c_str()),scratch,[](const unsigned char*,U){});
}
#include "Loose.inc"
std::unique_ptr<Pack> assemble(const fs::path& dir,Plan& plan){
    #include "Base.inc"
    auto names=originals(dir);
    auto& sources=plan.sources;
    Q total=0;
    U nativeCount=0;
    for(auto& [id,b]:batches){
        auto dirMod=fs::path(b.request.owner->directory);
        check(dirMod.is_absolute(),"no-mod-directory");
        auto folder=dirMod/L"resources";
        plain(folder,true);
        auto raw=read(folder/L"archives.tsv",4<<20);
        std::istringstream lines(std::string(raw.begin(),raw.end()));
        std::map<std::string,Record*> pending;
        for(auto& r:b.rows)pending.emplace(r.name,&r);
        std::string line;
        while(std::getline(lines,line)){
            std::istringstream fields(line);
            std::string key,file,base,extra;
            check(bool(fields>>key>>file>>base)&&!(fields>>extra),"malformed-manifest");
            auto it=pending.find(normalize(key.c_str()));
            check(it!=pending.end(),"undeclared-key");
            auto& r=*it->second;pending.erase(it);
            check(file.size()<=128 && file[0]!='.' && file.back()!='.' &&
              file.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.-")==std::string::npos,"invalid-filename");
            selectRoute(r,base);
            if(isNative(r.mode))++nativeCount;
            auto pos=names.find(r.full);
            if(r.mode!=HybridArchiveMode::Override)check(pos==names.end()&&base=="-","add-collides");
            else{
                check(pos!=names.end() && pos->second==Origin{r.base,r.index},"override-target");
                checkBase(plan.scratch,dir,r,base);
            }
            auto path=folder/file;
            if(isLoose(r.mode))r.loose=looseRoute(dirMod,file,r.mode);
            plain(path);
            auto size=fs::file_size(path);
            check(size && size<=archiveLimits::item,"bad-size");
            if(!isLoose(r.mode)){
                total+=aligned(size);
                check(total<=archiveLimits::payload,"archive-budget");
            }
            check(sources.size()<65535,"too-many-entries");
            r.bytes=U(size);
            auto [previous,inserted]=sources.try_emplace(r.full,Source{&r,std::move(path),id});
            if(!inserted){
                auto message=previous->second.owner+" + "+id+" key="+r.full;
                logger("archive-conflict",message.c_str());
                throw std::runtime_error("duplicate-name");
            }
        }
        check(pending.empty(),"missing-resource");
    }
    auto& items=plan.items;
    std::set<std::string> routes;
    Q looseBytes=0;
    for(auto& [key,s]:sources){
        if(isLoose(s.record->mode)){
            check(nativeCount<=nativeKeys::capacity,"loose-key-capacity");
            pinLoose(plan,s,names,routes);
            looseBytes+=s.record->bytes;
            continue;
        }
        s.record->row=U(items.size());
        items.push_back({key,s.path,s.record->bytes,0});
    }
    if(!plan.pins.empty()){
        char msg[128]{};
        sprintf_s(msg,"verified=%zu bytes=%llu archiveRows=%zu",plan.pins.size(),looseBytes,items.size());
        logger("loose-plan",msg);
    }
    if(items.empty())return {};
    auto pack=std::make_unique<Pack>(items);
    for(const auto& item:items)sources.at(item.name).record->offset=item.offset;
    return pack;
}
}
