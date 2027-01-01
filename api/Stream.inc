// SPDX-License-Identifier: MPL-2.0
// Included in archives::cache. All stages hash the same bytes that they consume.
struct StreamHash {
    BCRYPT_HASH_HANDLE h{};
    StreamHash(){
        check(BCryptCreateHash(BCRYPT_SHA256_ALG_HANDLE,&h,nullptr,0,nullptr,0,0)>=0,"digest-init");
    }
    StreamHash(const StreamHash&)=delete;
    ~StreamHash(){BCryptDestroyHash(h);}
    void add(const unsigned char* p,U n){
        check(BCryptHashData(h,const_cast<PUCHAR>(p),n,0)>=0,"digest-update");
    }
    std::string finish(){
        unsigned char hash[32];
        check(BCryptFinishHash(h,hash,32,0)>=0,"digest-finish");
        std::string text;
        for(auto c:hash){text+="0123456789ABCDEF"[c>>4];text+="0123456789ABCDEF"[c&15];}
        return text;
    }
};

struct InputFile {
    HANDLE h;
    explicit InputFile(const fs::path& p):h(CreateFileW(p.c_str(),GENERIC_READ,FILE_SHARE_READ,
        nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_SEQUENTIAL_SCAN,nullptr)){}
    InputFile(const InputFile&)=delete;
    ~InputFile(){if(h!=INVALID_HANDLE_VALUE)CloseHandle(h);}
    Q size()const{
        BY_HANDLE_FILE_INFORMATION info{};
        check(h!=INVALID_HANDLE_VALUE && GetFileInformationByHandle(h,&info) &&
              !(info.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY)),
              "unsafe-or-missing-path");
        return (Q(info.nFileSizeHigh)<<32)|info.nFileSizeLow;
    }
};

template<class Sink>
void streamItem(const fs::path& path,Q offset,Q length,bool whole,const std::string& expected,
                Bytes& scratch,Sink sink){
    InputFile file(path);
    auto size=file.size();
    check(length && length<=archiveLimits::item && offset<=size && length<=size-offset &&
          (!whole||length==size),"bad-size");
    LARGE_INTEGER pos{};pos.QuadPart=offset;
    check(!!SetFilePointerEx(file.h,pos,nullptr,FILE_BEGIN),"invalid-offset");
    StreamHash hash;
    while(length){
        DWORD got{},n=DWORD(std::min<Q>(length,scratch.size()));
        check(ReadFile(file.h,scratch.data(),n,&got,nullptr)&&got==n,"short-read");
        hash.add(scratch.data(),n);
        sink(scratch.data(),n);
        length-=n;
    }
    check(hash.finish()==expected,whole?"size-or-content-mismatch":"base-mismatch");
}

struct Source {Record* record;fs::path path;std::string owner;};
using Pins=std::vector<std::unique_ptr<InputFile>>;
Pins activePins;
struct Plan {
    Pins pins;
    std::map<std::string,Source> sources;
    std::vector<Item> items;
    Bytes scratch=Bytes(archiveLimits::chunk);

    // First pass computes the object name without touching the cache. A miss
    // repeats the checked reads into a private file. No payload-sized vector.
    std::string stream(const Pack& pack,HANDLE out=INVALID_HANDLE_VALUE){
        StreamHash hash;
        Q position=0;
        auto emit=[&](const unsigned char* p,U n){
            hash.add(p,n);
            if(out!=INVALID_HANDLE_VALUE){
                DWORD wrote{};
                check(WriteFile(out,p,n,&wrote,nullptr)&&wrote==n,"object-write");
            }
            position+=n;
        };
        const unsigned char zero[2048]{};
        auto pad=[&](Q end){
            check(end>=position && end-position<2048,"alignment");
            if(end>position)emit(zero,U(end-position));
        };
        emit(pack.directory.data(),U(pack.directory.size()));
        for(const auto& item:items){
            pad(item.offset);
            auto record=sources.at(item.name).record;
            streamItem(item.path,0,item.size,true,record->digest,scratch,emit);
        }
        pad(pack.length);
        check(position==pack.length && position<=archiveLimits::object,"archive-size");
        return hash.finish();
    }
};
