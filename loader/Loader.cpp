// SPDX-License-Identifier: MPL-2.0
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include <windows.h>
#include "Version.h"
#include "SDK/Musubi.h"
#include <charconv>
#include <cwchar>
namespace {
constexpr char version[]=LOADER_VERSION;
constexpr DWORD capacity=32768;
wchar_t logPath[capacity]{};
SRWLOCK logLock=SRWLOCK_INIT;
void logLine(const char* event,const char* name) {
    if(!event||!name)return;
    AcquireSRWLockExclusive(&logLock);
    HANDLE f=CreateFileW(logPath,FILE_APPEND_DATA,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
        nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(f!=INVALID_HANDLE_VALUE){
        char line[48]{};
        auto p=std::to_chars(line,line+16,GetCurrentProcessId()).ptr;
        *p++=' ';p=std::to_chars(p,line+46,GetTickCount64()).ptr;*p=' ';
        auto prefix=strlen(line),key=strlen(event),value=strlen(name);
        auto n=prefix+key+value+3;
        char local[1024];
        auto bytes=n<=sizeof local?local:static_cast<char*>(HeapAlloc(GetProcessHeap(),0,n));
        if(bytes){
            memcpy(bytes,line,prefix);
            memcpy(bytes+prefix,event,key);
            bytes[prefix+key]=' ';
            memcpy(bytes+prefix+key+1,name,value);
            bytes[n-2]='\r';bytes[n-1]='\n';
            DWORD written{};
            WriteFile(f,bytes,static_cast<DWORD>(n),&written,nullptr);
            if(bytes!=local)HeapFree(GetProcessHeap(),0,bytes);
        }
        CloseHandle(f);
    }
    ReleaseSRWLockExclusive(&logLock);
}
void report(const char* event,const wchar_t* path){
    auto text=static_cast<char*>(HeapAlloc(GetProcessHeap(),0,capacity*3));
    if(!text)return;
    logLine(event,WideCharToMultiByte(CP_UTF8,0,path,-1,text,capacity*3,nullptr,nullptr)?text:"<path>");
    HeapFree(GetProcessHeap(),0,text);
}
bool plain(const wchar_t* path,bool directory=false){
    auto a=GetFileAttributesW(path);
    return a!=INVALID_FILE_ATTRIBUTES&&!(a&FILE_ATTRIBUTE_REPARSE_POINT)&&bool(a&FILE_ATTRIBUTE_DIRECTORY)==directory;
}
HMODULE load(const wchar_t* path){
    auto m=LoadLibraryExW(path,nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|
        LOAD_LIBRARY_SEARCH_SYSTEM32|LOAD_LIBRARY_SEARCH_APPLICATION_DIR);
    if(!m){
        char msg[32]="load-error-";
        std::to_chars(msg+11,msg+31,GetLastError());
        report(msg,path);
    }else report("loaded",path);
    return m;
}
struct Seen {DWORD volume,high,low;Seen* next;};
// Resolve only enabled, same-name directory links to this game's local manager.
// Use the checked repository path for all later reads, never the mutable link.
bool managerLink(const wchar_t* link,const wchar_t* expected){
    auto directory=[](const wchar_t* name,BY_HANDLE_FILE_INFORMATION& info){
        HANDLE h=CreateFileW(name,FILE_READ_ATTRIBUTES,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
            nullptr,OPEN_EXISTING,FILE_FLAG_BACKUP_SEMANTICS,nullptr);
        if(h==INVALID_HANDLE_VALUE)return false;
        auto ok=GetFileInformationByHandle(h,&info);
        CloseHandle(h);
        return ok&&(info.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY);
    };
    BY_HANDLE_FILE_INFORMATION a{},b{};
    return plain(expected,true)&&directory(expected,a)&&directory(link,b)&&
        a.dwVolumeSerialNumber==b.dwVolumeSerialNumber&&a.nFileIndexHigh==b.nFileIndexHigh&&
        a.nFileIndexLow==b.nFileIndexLow&&(a.nFileIndexHigh||a.nFileIndexLow);
}
struct Scan {
    wchar_t root[capacity],path[capacity],ini[capacity],repo[capacity];
    Seen* seen;
    MusubiRegisterPackage reg;
    bool unique(const wchar_t* dll){
        HANDLE file=CreateFileW(dll,FILE_READ_ATTRIBUTES,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
            nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
        if(file==INVALID_HANDLE_VALUE)return false;
        BY_HANDLE_FILE_INFORMATION info{};
        auto ok=GetFileInformationByHandle(file,&info);
        CloseHandle(file);
        if(!ok||(info.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY)))return false;
        for(auto p=seen;p;p=p->next)
            if(p->volume==info.dwVolumeSerialNumber&&p->high==info.nFileIndexHigh&&p->low==info.nFileIndexLow)return false;
        auto p=static_cast<Seen*>(HeapAlloc(GetProcessHeap(),0,sizeof(Seen)));
        if(!p)return false;
        *p={info.dwVolumeSerialNumber,info.nFileIndexHigh,info.nFileIndexLow,seen};
        seen=p;return true;
    }
    bool join(wchar_t* dst,const wchar_t* parent,const wchar_t* folder,const wchar_t* entry){
        return !wcscpy_s(dst,capacity,parent)&&!wcscat_s(dst,capacity,folder)&&
            !wcscat_s(dst,capacity,L"\\")&&!wcscat_s(dst,capacity,entry);
    }
    void package(const wchar_t* folder,bool managed){
        wchar_t kind[32]{},entry[260]{},legacy[8]{};
        auto parent=managed?repo:root;
        if(!join(ini,parent,folder,folder)||wcscat_s(ini,capacity,L".musubi.ini")||!plain(ini))return;
        auto field=[&](const wchar_t* key,wchar_t* buf,DWORD n){
            return GetPrivateProfileStringW(L"Mod",key,L"",buf,n,ini);
        };
        field(L"Type",kind,_countof(kind));
        if(*kind){report("unsupported-type",ini);return;}
        if(field(L"EarlyOrder",legacy,_countof(legacy))||field(L"Order",legacy,_countof(legacy))){
            report("unsupported-order",ini);return;
        }
        auto n=field(L"Entry",entry,_countof(entry));
        if(n<=4||n>=259||wcspbrk(entry,L":/\\")||_wcsicmp(entry+n-4,L".dll")||
            !join(path,parent,folder,entry)||!plain(path)){report("invalid-package",ini);return;}
        if(!unique(path)){report("duplicate-or-unreadable",path);return;}
        if(managed)report("manager-link",folder);
        report("discovered",path);
        auto m=load(path);
        if(!m)return;
        auto query=reinterpret_cast<MusubiQuery>(GetProcAddress(m,"MusubiQueryV1"));
        if(!query)query=reinterpret_cast<MusubiQuery>(GetProcAddress(m,"HybridQueryV1"));
        if(!query||!reg(query,ini))report("registration-failed",path);
    }
    DWORD dispatch(){
        DWORD n=GetModuleFileNameW(nullptr,root,capacity);
        if(!n||n>=capacity)return 1;
        auto slash=wcsrchr(root,L'\\');
        if(!slash||slash-root>capacity-600)return 1;
        slash[1]=0;
        wcscpy_s(logPath,root);wcscat_s(logPath,L"MusubiLoader.log");
        logLine("begin",version);
        wcscpy_s(path,root);wcscat_s(path,L"MusubiAPI.dll");
        auto api=plain(path)?load(path):nullptr;
        if(!api){logLine("api-disabled","unavailable");return 2;}
        auto boot=reinterpret_cast<MusubiBoot>(GetProcAddress(api,"MusubiBootV1"));
        reg=reinterpret_cast<MusubiRegisterPackage>(GetProcAddress(api,"MusubiRegisterModV1"));
        auto run=reinterpret_cast<MusubiRun>(GetProcAddress(api,"MusubiRunV1"));
        if(!boot||!reg||!run||!boot(MUSUBI_ABI,logLine)){logLine("api-disabled","incompatible");return 2;}
        wcscpy_s(repo,root);wcscat_s(repo,L"nioh2Manager");
        bool manager=plain(repo,true);
        wcscat_s(repo,L"\\MOD");
        manager=manager&&plain(repo,true);
        wcscat_s(repo,L"\\");
        wcscat_s(root,L"mods");
        if(plain(root,true)){
            wcscat_s(root,L"\\");wcscpy_s(path,root);wcscat_s(path,L"*");
            WIN32_FIND_DATAW data{};
            auto find=FindFirstFileW(path,&data);
            if(find!=INVALID_HANDLE_VALUE){
                do{
                    auto name=data.cFileName;
                    if(!(data.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)||!wcscmp(name,L".")||!wcscmp(name,L".."))continue;
                    bool linked=(data.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)!=0;
                    if(linked){
                        if(!manager||(data.dwReserved0!=IO_REPARSE_TAG_SYMLINK&&data.dwReserved0!=IO_REPARSE_TAG_MOUNT_POINT))continue;
                        wcscpy_s(path,root);wcscat_s(path,name);
                        wcscpy_s(ini,repo);wcscat_s(ini,name);
                        if(!managerLink(path,ini))continue;
                    }
                    package(name,linked);
                }while(FindNextFileW(find,&data));
                if(GetLastError()!=ERROR_NO_MORE_FILES)report("scan-error",root);
                FindClose(find);
            }else if(GetLastError()!=ERROR_FILE_NOT_FOUND)report("scan-error",root);
        }
        run();logLine("dispatch-ended",version);return 0;
    }
};
}
DWORD WINAPI StartLoader(void*){
    auto scan=static_cast<Scan*>(HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,sizeof(Scan)));
    if(!scan)return 1;
    DWORD result=3;
    try{result=scan->dispatch();}catch(...){logLine("loader-error","exception");}
    while(scan->seen){auto p=scan->seen;scan->seen=p->next;HeapFree(GetProcessHeap(),0,p);}
    HeapFree(GetProcessHeap(),0,scan);
    return result;
}
