// SPDX-License-Identifier: MPL-2.0
// Keep one read-only file handle throughout verification and copying.
// Hash the mapped range before touching the caller's buffer.
namespace cache {
struct ReadView {
    HANDLE section{};
    const unsigned char* base{};
    ~ReadView(){if(base)UnmapViewOfFile(base);if(section)CloseHandle(section);}
};
bool mappedCopy(const unsigned char* src,U length,const char* expected,void* out){
    unsigned char hash[32]{};
    constexpr char hex[]="0123456789ABCDEF";
    __try{
        if(BCryptHash(BCRYPT_SHA256_ALG_HANDLE,nullptr,0,const_cast<PUCHAR>(src),length,hash,32)<0)return false;
        for(unsigned i=0;i<32;i++)
            if(expected[2*i]!=hex[hash[i]>>4]||expected[2*i+1]!=hex[hash[i]&15])return false;
        memcpy(out,src,length);
        return true;
    }__except(GetExceptionCode()==EXCEPTION_IN_PAGE_ERROR?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH){
        return false;
    }
}
bool verifiedCopy(const Record& row,void* out){
    InputFile file(row.loose.empty()?payload:fs::path(paths::root)/row.loose);
    auto n=file.size();
    if(row.bytes>archiveLimits::item||row.offset>n||row.bytes>n-row.offset||row.digest.size()!=64)return false;
    SYSTEM_INFO sys{};GetSystemInfo(&sys);
    const auto skip=row.offset%sys.dwAllocationGranularity;
    const auto start=row.offset-skip;
    ReadView view;
    view.section=CreateFileMappingW(file.h,nullptr,PAGE_READONLY,0,0,nullptr);
    if(!view.section)return false;
    view.base=static_cast<const unsigned char*>(MapViewOfFile(view.section,FILE_MAP_READ,
                                  DWORD(start>>32),DWORD(start),skip+row.bytes));
    return view.base&&mappedCopy(view.base+skip,row.bytes,row.digest.c_str(),out);
}
}
// Synchronous snapshot of the calling package's validated, uncompressed bytes.
// Copy metadata under the host lock, perform disk I/O without holding it.
uint32_t copyResource(void* token,const char* name,void* out,uint32_t capacity) try {
    Record row{};
    {
        std::lock_guard lock(gate);
        auto e=live(token);
        auto state=phase.load();
        if(!e||(state!=State::Armed&&state!=State::Dispatching&&state!=State::Transferred))return 0;
        auto it=batches.find(e->id);
        if(it==batches.end())return 0;
        auto key=normalize(name);
        for(const auto& r:it->second.rows)if(r.name==key){row=r;break;}
    }
    if(!row.bytes)return 0;
    if(!out)return capacity?0:row.bytes;
    if(capacity<row.bytes)return 0;
    return cache::verifiedCopy(row,out)?row.bytes:0;
}catch(...){return 0;}
