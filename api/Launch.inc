// SPDX-License-Identifier: MPL-2.0
// Included in archives::cache. No launch in DllMain.
namespace session {
#include "CleanupHash.h"
struct Owned{
    HANDLE h{};
    ~Owned(){if(h&&h!=INVALID_HANDLE_VALUE)CloseHandle(h);}
    void copy(HANDLE source,DWORD rights){
        auto self=GetCurrentProcess();
        check(!!DuplicateHandle(self,source,self,&h,rights,TRUE,0),"cleanup-handle");
    }
};
struct Attributes{
    LPPROC_THREAD_ATTRIBUTE_LIST p;
    ~Attributes(){DeleteProcThreadAttributeList(p);}
};
void watch(const fs::path& dir,const std::array<fs::path,3>& files){
    auto base=dir.parent_path(),exe=base/L"MusubiArchiveCleanup.exe";
    plain(exe);
    Owned guard{CreateFileW(exe.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
                             FILE_FLAG_OPEN_REPARSE_POINT,nullptr)};
    check(guard.h!=INVALID_HANDLE_VALUE&&game::digest(exe)==cleanupDigest,"cleanup-version");
    for(auto& p:files){
        auto hash=p.stem().string();DWORD wrote{};
        check(hash.size()==64&&WriteFile(lease,hash.data(),64,&wrote,nullptr)&&wrote==64,"cleanup-plan");
    }
    check(!!SetFilePointerEx(lease,{},nullptr,FILE_BEGIN),"cleanup-rewind");
    Owned parent,lock,event{CreateEventW(nullptr,TRUE,FALSE,nullptr)},signal;
    check(!!event.h,"cleanup-event");
    parent.copy(GetCurrentProcess(),SYNCHRONIZE);
    lock.copy(lease,FILE_GENERIC_READ);
    signal.copy(event.h,EVENT_MODIFY_STATE);
    HANDLE list[]={parent.h,lock.h,signal.h};
    SIZE_T bytes=0;
    InitializeProcThreadAttributeList(nullptr,1,0,&bytes);
    check(bytes!=0,"cleanup-attributes-size");
    std::vector<unsigned char> storage(bytes);
    auto p=reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(storage.data());
    check(!!InitializeProcThreadAttributeList(p,1,0,&bytes),"cleanup-attributes");
    Attributes attrs{p};
    check(!!UpdateProcThreadAttribute(p,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,list,sizeof list,nullptr,nullptr),"cleanup-handles");
    std::wstring cmd=L"\""+exe.native()+L"\"";
    for(auto h:list)cmd+=L" "+std::to_wstring(reinterpret_cast<uintptr_t>(h));
    STARTUPINFOEXW si{};si.StartupInfo.cb=sizeof(si);si.lpAttributeList=p;
    PROCESS_INFORMATION pi{};
    check(!!CreateProcessW(exe.c_str(),cmd.data(),nullptr,nullptr,TRUE,
        CREATE_NO_WINDOW|EXTENDED_STARTUPINFO_PRESENT,nullptr,base.c_str(),&si.StartupInfo,&pi),"cleanup-start");
    Owned process{pi.hProcess},thread{pi.hThread};
    HANDLE wait[]={event.h,process.h};
    if(WaitForMultipleObjects(2,wait,FALSE,5000)!=WAIT_OBJECT_0){
        DWORD code{};GetExitCodeProcess(process.h,&code);
        char line[48];sprintf_s(line,"cleanup-startup-code=%lu",code);
        logger("archive-error",line);
        throw std::runtime_error("cleanup-not-ready");
    }
    logger("archive-cleanup","watching");
}
}
