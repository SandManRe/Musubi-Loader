// SPDX-License-Identifier: MPL-2.0
#include "Inputs.inc"
namespace cache {
constexpr const wchar_t* leaves[]={L"archive_20.lnk",L"lfm_order_20.bin",L"load_inf_20.bin"};
// Same-volume hard links. Never truncate, replace or adopt a pre-existing archive.
HANDLE lease=INVALID_HANDLE_VALUE;
#include "Launch.inc"
fs::path payload;
struct Cache {
    fs::path dir,store;
    std::array<fs::path,3> old{},next{};
    bool present(const fs::path& p){
        if(GetFileAttributesW(p.c_str())!=INVALID_FILE_ATTRIBUTES)return true;
        check(GetLastError()==ERROR_FILE_NOT_FOUND||GetLastError()==ERROR_PATH_NOT_FOUND,"path-inaccessible");
        return false;
    }
    explicit Cache(const fs::path& path):dir(path),store(dir/L".musubi-20"){
        plain(dir,true);
        if(!present(store)){
            if(batches.empty())return;
            for(auto n:leaves)check(!present(dir/n),"foreign-archive-20");
            check(fs::create_directory(store),"cache-create");
        }
        plain(store,true);
        for(unsigned retry=0;retry<40;++retry){
            lease=CreateFileW((store/L"session.lock").c_str(),GENERIC_READ|GENERIC_WRITE|DELETE,0,nullptr,CREATE_NEW,
                 FILE_ATTRIBUTE_TEMPORARY|FILE_FLAG_DELETE_ON_CLOSE,nullptr);
            if(lease!=INVALID_HANDLE_VALUE||GetLastError()!=ERROR_FILE_EXISTS)break;
            Sleep(25);
        }
        check(lease!=INVALID_HANDLE_VALUE,"cache-busy");
        for(unsigned i=0;i<3;++i){
            auto p=dir/leaves[i];
            if(!present(p))continue;
            plain(p);
            check(fs::file_size(p)<=archiveLimits::object,"foreign-size");
            auto hash=game::digest(p);
            check(hash.size()==64,"unreadable-cache");
            auto object=store/(hash+".bin");
            check(present(object),"foreign-or-edited-archive");
            plain(object);
            check(fs::equivalent(p,object),"foreign-copy");
            old[i]=object;
        }
    }
    unsigned hits{};
    void stagePayload(Plan& plan,const Pack& pack){
        const auto hash=plan.stream(pack);
        const auto path=store/(hash+".bin");
        if(present(path))++hits;
        else{
            // Only a completely written, verified object may receive its final name.
            auto tmp=store/(hash+"."+std::to_string(GetCurrentProcessId())+"."+
                            std::to_string(GetTickCount64())+".partial");
            HANDLE out=CreateFileW(tmp.c_str(),GENERIC_WRITE|DELETE,0,nullptr,CREATE_NEW,
                                   FILE_ATTRIBUTE_NORMAL,nullptr);
            check(out!=INVALID_HANDLE_VALUE,"object-create");
            try{
                check(plan.stream(pack,out)==hash,"source-changed");
                check(!!FlushFileBuffers(out),"object-write");
                const auto bytes=path.native().size()*sizeof(wchar_t);
                Bytes raw(sizeof(FILE_RENAME_INFO)+bytes);
                auto info=reinterpret_cast<FILE_RENAME_INFO*>(raw.data());
                info->FileNameLength=DWORD(bytes);
                memcpy(info->FileName,path.c_str(),bytes);
                check(!!SetFileInformationByHandle(out,FileRenameInfo,info,DWORD(raw.size())),"object-rename");
            }catch(...){
                FILE_DISPOSITION_INFO dispose{TRUE};
                SetFileInformationByHandle(out,FileDispositionInfo,&dispose,sizeof dispose);
                CloseHandle(out);
                throw;
            }
            CloseHandle(out);
        }
        plain(path);
        check(fs::file_size(path)==pack.length&&game::digest(path)==hash,"corrupt-cache");
        next[0]=path;
    }
    void stage(unsigned i,const Bytes& data){
        auto hash=digest(data);
        auto p=store/(hash+".bin");
        if(!present(p)){
            HANDLE out=CreateFileW(p.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
            check(out!=INVALID_HANDLE_VALUE,"object-create");
            DWORD bytes{};
            bool ok=WriteFile(out,data.data(),DWORD(data.size()),&bytes,nullptr)&&bytes==data.size()&&FlushFileBuffers(out);
            CloseHandle(out);
            if(!ok){DeleteFileW(p.c_str());throw std::runtime_error("object-write");}
        }
        else ++hits;
        plain(p);
        check(fs::file_size(p)==data.size()&&game::digest(p)==hash,"corrupt-cache");
        next[i]=p;
    }
    void unlink(unsigned i,const fs::path& object){
        auto p=dir/leaves[i];
        plain(p);plain(object);
        check(fs::equivalent(p,object)&&fs::remove(p),"unlink-refused");
    }
    void publish(){
        if(old==next){if(!next[0].empty())logger("archive-cache","reused");return;}
        // Remove the discovery file first and publish it last.
        for(unsigned i=0;i<3;++i)if(!old[i].empty())unlink(i,old[i]);
        bool linked[3]{};
        try{
            for(int i=2;i>=0;--i)if(!next[i].empty()){
                fs::create_hard_link(next[i],dir/leaves[i]);
                linked[i]=true;
            }
        }catch(...){
            for(unsigned i=0;i<3;++i)if(linked[i])unlink(i,next[i]);
            throw;
        }
        logger("archive-cache",next[0].empty()?"removed":"published");
        for(auto& p:old)if(!p.empty()&&std::find(next.begin(),next.end(),p)==next.end()){
            std::error_code ec;
            fs::remove(p,ec);
            if(ec)logger("archive-cache","retained-old-object");
        }
        old=next;
    }
};
bool prepare(bool active) try {
    check(!paths::root.empty(),"missing-root");
    Cache cache(fs::path(paths::root)/L"archive");
    if(active){
        try{
            Plan plan;
            auto pack=assemble(cache.dir,plan);
            if(pack){
                cache.stagePayload(plan,*pack);
                cache.stage(1,pack->order);
                cache.stage(2,pack->load);
                logger("archive-objects",cache.hits==3?"reused":"built");
                session::watch(cache.dir,cache.next);
                payload=cache.next[0];
            }else logger("archive-objects","loose-only");
            nativeKeys::archiveRows=U(plan.items.size());
            activePins=std::move(plan.pins);
        }catch(...){
            cache.next={};cache.publish();throw;
        }
    }
    cache.publish();
    return true;
}catch(const fs::filesystem_error&){logger("archive-error","cache-filesystem");return false;}
catch(const std::runtime_error& e){logger("archive-error",e.what());return false;}
catch(...){logger("archive-error","cache-exception");return false;}
}
