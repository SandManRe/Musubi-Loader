// SPDX-License-Identifier: MPL-2.0
#include "ArchiveLimits.h"
#include <windows.h>
#include <bcrypt.h>
#include <array>
#include <filesystem>
#include <string>
#include <cstring>

namespace fs=std::filesystem;
struct File {
    HANDLE h;
    ~File(){if(h!=INVALID_HANDLE_VALUE)CloseHandle(h);}
};
static bool ordinary(const fs::path& p){
    auto flags=GetFileAttributesW(p.c_str());
    return flags!=INVALID_FILE_ATTRIBUTES && (flags&FILE_ATTRIBUTE_DIRECTORY) && !(flags&FILE_ATTRIBUTE_REPARSE_POINT);
}
static bool info(HANDLE h,BY_HANDLE_FILE_INFORMATION& i){
    return GetFileInformationByHandle(h,&i) &&
        !(i.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)) &&
        !i.nFileSizeHigh && i.nFileSizeLow && i.nFileSizeLow<=archiveLimits::object;
}
struct Object {
    fs::path path;
    std::string hash;
    BY_HANDLE_FILE_INFORMATION id{};
    bool matches(HANDLE h)const{
        BY_HANDLE_FILE_INFORMATION i{};
        return info(h,i) && i.dwVolumeSerialNumber==id.dwVolumeSerialNumber &&
            i.nFileIndexHigh==id.nFileIndexHigh && i.nFileIndexLow==id.nFileIndexLow &&
            i.nFileSizeLow==id.nFileSizeLow && i.nNumberOfLinks>=2;
    }
    bool content(HANDLE h)const{
        BCRYPT_HASH_HANDLE ctx{};
        if(BCryptCreateHash(BCRYPT_SHA256_ALG_HANDLE,&ctx,nullptr,0,nullptr,0,0)<0)return false;
        unsigned char buffer[32768],result[32];DWORD n=0,total=0;
        bool ok=false;
        while(ReadFile(h,buffer,sizeof buffer,&n,nullptr)){
            if(!n){ok=total==id.nFileSizeLow && BCryptFinishHash(ctx,result,sizeof result,0)>=0;break;}
            total+=n;
            if(total>id.nFileSizeLow||BCryptHashData(ctx,buffer,n,0)<0)break;
        }
        BCryptDestroyHash(ctx);
        if(!ok)return false;
        const char* hex="0123456789ABCDEF";
        for(int j=0;j<32;++j)
            if(hash[2*j]!=hex[result[j]>>4]||hash[2*j+1]!=hex[result[j]&15])return false;
        return true;
    }
    bool detach(const fs::path& link)const{
        // Delete by the verified open handle. Never fall back to a path delete.
        for(int attempt=0;attempt<30;++attempt){
            if(!ordinary(link.parent_path())||!ordinary(path.parent_path()))return false;
            File l{CreateFileW(link.c_str(),GENERIC_READ|DELETE,FILE_SHARE_READ,nullptr,
                   OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr)};
            if(l.h==INVALID_HANDLE_VALUE){
                auto err=GetLastError();
                if(err==ERROR_FILE_NOT_FOUND)return true;
                if(err!=ERROR_SHARING_VIOLATION&&err!=ERROR_ACCESS_DENIED)return false;
                Sleep(100);continue;
            }
            File ref{CreateFileW(path.c_str(),FILE_READ_ATTRIBUTES,FILE_SHARE_READ|FILE_SHARE_DELETE,
                     nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr)};
            if(!matches(l.h)||!matches(ref.h)||!content(l.h))return false;
            FILE_DISPOSITION_INFO disposition{TRUE};
            return !!SetFileInformationByHandle(l.h,FileDispositionInfo,&disposition,sizeof disposition);
        }
        return false;
    }
};
int wmain(int argc,wchar_t** argv) try {
    if(argc!=4)return 2;
    auto parse=[](const wchar_t* s){return reinterpret_cast<HANDLE>(_wcstoui64(s,nullptr,10));};
    HANDLE parent=parse(argv[1]),lease=parse(argv[2]),ready=parse(argv[3]);
    if(WaitForSingleObject(parent,0)==WAIT_FAILED||GetFileType(lease)!=FILE_TYPE_DISK)return 3;
    wchar_t exe[32768]{},lockName[32768]{};
    auto n=GetModuleFileNameW(nullptr,exe,32768);
    if(!n||n>=32768)return 4;
    fs::path dir=fs::path(exe).parent_path()/L"archive",store=dir/L".musubi-20";
    if(!ordinary(dir)||!ordinary(store))return 5;
    n=GetFinalPathNameByHandleW(lease,lockName,32768,FILE_NAME_NORMALIZED);
    if(!n||n>=32768)return 6;
    std::wstring actual(lockName);
    if(actual.starts_with(L"\\\\?\\"))actual.erase(0,4);
    if(_wcsicmp(actual.c_str(),(store/L"session.lock").c_str()))return 6;
    std::array<Object,3> objects;
    for(auto& o:objects){
        char text[64];DWORD got{};
        if(!ReadFile(lease,text,sizeof text,&got,nullptr)||got!=sizeof text)return 7;
        o.hash.assign(text,sizeof text);
        if(o.hash.find_first_not_of("0123456789ABCDEF")!=std::string::npos)return 8;
        o.path=store/(o.hash+".bin");
        File f{CreateFileW(o.path.c_str(),FILE_READ_ATTRIBUTES,FILE_SHARE_READ,nullptr,
                OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr)};
        if(!info(f.h,o.id))return 9;
    }
    if(!SetEvent(ready))return 10;
    CloseHandle(ready);
    if(WaitForSingleObject(parent,INFINITE)!=WAIT_OBJECT_0)return 11;
    constexpr const wchar_t* names[]={L"archive_20.lnk",L"lfm_order_20.bin",L"load_inf_20.bin"};
    int failed=0;
    for(unsigned i=0;i<3;++i)if(!objects[i].detach(dir/names[i]))failed|=1<<i;
    CloseHandle(lease);
    return failed?16+failed:0;
}catch(...){return 32;}
