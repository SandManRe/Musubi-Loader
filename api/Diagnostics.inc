// SPDX-License-Identifier: MPL-2.0
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

// Included inside Api.cpp. Copy state under gate, format and publish outside it.
namespace diagnostics {
namespace fs=std::filesystem;
using Snapshot=HybridDiagnosticSnapshot;
PTP_TIMER timer{};
bool dirty{},pending{},debugEnabled{},warned{};
unsigned retries{};
uint64_t revision{};
std::wstring destination;
bool utf8(const char* text) {
    return text && MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,text,-1,nullptr,0)>0;
}
bool message(const char* text) {
    return text && strnlen_s(text,512)<512 && utf8(text);
}
void copy(const Entry& e,Snapshot& out) {
    out={sizeof(Snapshot),e.state,e.id,e.meta.version.c_str(),e.startMs,e.acceptedMs,e.readyMs,e.errorMs,
        e.activeTasks,e.errorCode,static_cast<uint32_t>(e.external),e.meta.earlyOrder,{},{}};
    strcpy_s(out.status,e.status);
    strcpy_s(out.lastError,e.lastError);
}
uint32_t getSnapshot(const char* id,Snapshot* out) {
    if (!valid(id) || !out || out->size<sizeof(Snapshot)) return 0;
    std::lock_guard lock(gate);
    auto i=entries.find(id);
    if (i==entries.end()) return 0;
    copy(i->second,*out);
    return 1;
}
uint32_t status(void* token,const char* text) {
    if (!message(text)) return 0;
    std::lock_guard lock(gate);
    auto e=live(token);
    if (!e) return 0;
    if (strcmp(e->status,text)) {
        strcpy_s(e->status,text);
        dirtySnapshot();
    }
    return 1;
}
uint32_t write(void* token,const char* severity,const char* text,bool error=false,uint32_t code=0) {
    if (!message(text) || !*text) return 0;
    const char* id;
    {
        std::lock_guard lock(gate);
        auto e=live(token);
        if (!e) return 0;
        id=e->id;
        if (error) {
            e->errorCode=code;
            e->errorMs=GetTickCount64()-bootTick;
            strcpy_s(e->lastError,text);
            dirtySnapshot();
        }
    }
    try {
        std::string line=id;
        if (error) line+=" code="+std::to_string(code);
        line+=' ';
        line+=text;
        for (char& ch:line) if (static_cast<unsigned char>(ch)<32) ch=' ';
        logger(severity,line.c_str());
        return 1;
    } catch (...) { return 0; }
}
const HybridDiagnostics table{sizeof(HybridDiagnostics),1,
    [](void* t,const char* m){return write(t,"INFO",m);},
    [](void* t,const char* m){return write(t,"WARN",m);},
    [](void* t,const char* m){return write(t,"ERROR",m,true);},
    [](void* t,const char* m){return debugEnabled?write(t,"DEBUG",m):0u;},
    status,[](void* t,uint32_t code,const char* m){return write(t,"ERROR",m,true,code);},getSnapshot};

struct Row {
    Snapshot data{};
    uint64_t failedMs=UINT64_MAX;
    std::vector<std::string> required,after;
};
std::vector<Row> capture() {
    std::vector<Row> rows;
    rows.reserve(entries.size());
    for (auto& [_,e]:entries) {
        auto& r=rows.emplace_back();
        copy(e,r.data);
        r.failedMs=e.failedMs;
        if (e.state==Waiting || e.state==Blocked) {
            for (auto& name:e.deps) if (lookup(name.c_str())!=Ready) r.required.push_back(name);
            if (e.timer) for (auto& [name,condition]:e.meta.after) r.after.push_back(name);
        }
    }
    return rows;
}
void quote(std::string& s,const char* text) {
    static constexpr char hex[]="0123456789abcdef";
    if (!utf8(text)) text="<invalid UTF-8>";
    s+='"';
    for (;*text;++text) {
        auto c=static_cast<unsigned char>(*text);
        if (c<32) {
            s+="\\u00"; s+=hex[c>>4]; s+=hex[c&15];
        } else {
            if (c=='"' || c=='\\') s+='\\';
            s+=*text;
        }
    }
    s+='"';
}
void list(std::string& s,const std::vector<std::string>& values) {
    s+='[';
    bool first=true;
    for (auto& v:values) { if(!first) s+=','; first=false; quote(s,v.c_str()); }
    s+=']';
}
std::string timeValue(uint64_t ms) { return ms==UINT64_MAX?"null":std::to_string(ms); }
using Claims=std::vector<std::pair<std::string,std::string>>;
void appendHooks(std::string& s,const hookQuery::Batch& batch,const Claims& claims){
    constexpr const char* states[]={"unsupported","original","external","unknown","unreadable"};
    s+=R"(],"hooks":[)";
    bool first=true;
    for(auto& h:batch){
        if(!first) s+=',';
        first=false;
        s+=R"({"point":)";quote(s,h.point);
        s+=R"(,"state":)";quote(s,states[static_cast<unsigned>(h.state)]);
        s+=R"(,"gameRva":)"+std::to_string(h.gameRva);
        s+=R"(,"module":)";if(*h.module) quote(s,h.module);else s+="null";
        s+=R"(,"moduleRva":)";s+=*h.module?std::to_string(h.moduleRva):"null";
        s+=R"(,"hops":)"+std::to_string(h.hops);
        s+=R"(,"ownerId":)";if(*h.ownerId) quote(s,h.ownerId);else s+="null";
        s+=R"(,"claimedBy":)";if(*h.claimedBy) quote(s,h.claimedBy);else s+="null";
        s+=R"(,"claimMismatch":)";
        s+=h.mismatch();
        s+=R"(,"targetModule":"nioh2.exe","observationReason":)";
        using State=hookQuery::State;
        switch(h.state){
            case State::Original: s+="null";break;
            case State::External: quote(s,*h.ownerId?"external-entry":"unresolved-owner");break;
            case State::Unsupported: quote(s,"unsupported-build");break;
            case State::Unreadable: quote(s,"unreadable");break;
            default: quote(s,"unknown-entry");break;
        }
        s+='}';
    }
    s+=R"(],"hookClaims":[)";
    first=true;
    for(auto& [name,id]:claims){
        if(!first) s+=',';
        first=false;
        s+=R"({"point":)";quote(s,name.c_str());
        s+=R"(,"claimedBy":)";quote(s,id.c_str());s+='}';
    }
}
std::string itemSummary(){ // caller holds gate
    using namespace gameplay;
    std::string s=R"(,"items":{"providers":{)";
    for(unsigned i=0;i<providers.size();++i){
        if(i)s+=',';
        quote(s,names[i]);s+=':';
        if(providers[i])quote(s,providers[i]->id);else s+="null";
    }
    s+=R"(},"registrations":)"+std::to_string(rules.size());
    s+=R"(,"conflicts":)"+std::to_string(conflicts);
    if(conflicts){
        s+=R"(,"lastConflict":{"itemId":)"+std::to_string(conflictId);
        s+=R"(,"point":)";quote(s,names[static_cast<unsigned>(conflictPoint)]);
        s+=R"(,"existing":)";quote(s,winner->id);
        s+=R"(,"rejected":)";quote(s,rejected->id);s+='}';
    }
    return s+"}";
}
std::string textSummary(){ // caller holds gate
    using namespace textRoute;
    std::string out=R"(,"textLookup":{"provider":)";
    if(provider) quote(out,provider->id);else out+="null";
    size_t dynamicCount=0;for(auto& kv:rules)if(kv.second->writer)++dynamicCount;
    out+=R"(,"dynamic":)"+std::to_string(dynamicCount);
    out+=R"(,"conflicts":)"+std::to_string(conflicts);
    if(conflicts){
        out+=R"(,"lastConflict":{"language":)"+std::to_string(collision.first);
        out+=R"(,"textId":)"+std::to_string(collision.second);
        out+=R"(,"existing":)";quote(out,winner->id);
        out+=R"(,"rejected":)";quote(out,rejected->id);out+='}';
    }
    std::map<std::string,size_t> counts;
    for(auto& kv:rules) ++counts[kv.second->owner->id];
    out+=R"(,"registrations":{)";
    bool first=true;
    for(auto& [name,n]:counts){
        if(!first) out+=',';
        first=false;quote(out,name.c_str());out+=':';out+=std::to_string(n);
    }
    return out+"}}";
}
std::string json(const std::vector<Row>& rows,uint64_t seq,uint64_t elapsed,const SYSTEMTIME& utc,
                 const hookQuery::Batch& batch,const Claims& claims,const std::string& summary) {
    char stamp[48]{};
    sprintf_s(stamp,"%04u-%02u-%02uT%02u:%02u:%02u.%03uZ",utc.wYear,utc.wMonth,utc.wDay,
        utc.wHour,utc.wMinute,utc.wSecond,utc.wMilliseconds);
    std::string s=R"({"schema":1,"pid":)"+std::to_string(GetCurrentProcessId());
    s+=R"(,"apiVersion":)"; quote(s,apiVersion);
    s+=R"(,"updatedUtc":)"; quote(s,stamp);
    s+=R"(,"revision":)"+std::to_string(seq)+R"(,"elapsedMs":)"+std::to_string(elapsed)+R"(,"mods":[)";
    bool first=true;
    for (auto& r:rows) {
        const auto& d=r.data;
        if (!first) s+=',';
        first=false;
        s+=R"({"id":)"; quote(s,d.id);
        s+=R"(,"version":)"; quote(s,d.version);
        s+=R"(,"state":)"; quote(s,labels[d.state]);
        s+=R"(,"external":)"; s+=d.external?"true":"false";
        s+=R"(,"earlyOrder":)"+std::to_string(d.earlyOrder);
        s+=R"(,"startMs":)"+timeValue(d.startMs)+R"(,"acceptedMs":)"+timeValue(d.acceptedMs);
        s+=R"(,"readyMs":)"+timeValue(d.readyMs);
        s+=R"(,"failedMs":)"+timeValue(r.failedMs);
        const auto end=d.state==Ready?d.readyMs:d.state==Failed?r.failedMs:UINT64_MAX;
        s+=R"(,"totalStartupMs":)"+timeValue(end!=UINT64_MAX && end>=d.startMs?end-d.startMs:UINT64_MAX);
        s+=R"(,"startupDurationMs":)"+timeValue(d.startMs!=UINT64_MAX && d.acceptedMs!=UINT64_MAX ?
            d.acceptedMs-d.startMs:UINT64_MAX);
        s+=R"(,"activeTasks":)"+std::to_string(d.activeTasks);
        s+=R"(,"requiredNotReady":)"; list(s,r.required);
        s+=R"(,"waitingAfter":)"; list(s,r.after);
        s+=R"(,"status":)"; quote(s,d.status);
        s+=R"(,"lastError":)";
        if (d.errorMs==UINT64_MAX) s+="null";
        else {
            s+=R"({"code":)"+std::to_string(d.errorCode)+R"(,"atMs":)"+timeValue(d.errorMs)+R"(,"message":)";
            quote(s,d.lastError); s+='}';
        }
        s+='}';
    }
    appendHooks(s,batch,claims);
    return s+"]"+summary+"}\n";
}
bool publishFile(const std::string& bytes,uint64_t seq) {
    if (bytes.size()>MAXDWORD) return false;
    const auto temp=destination+L"."+std::to_wstring(GetCurrentProcessId())+L"."+std::to_wstring(seq)+L".tmp";
    auto h=CreateFileW(temp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(h==INVALID_HANDLE_VALUE) return false;
    DWORD n=0;
    bool ok=WriteFile(h,bytes.data(),static_cast<DWORD>(bytes.size()),&n,nullptr) && n==bytes.size();
    if (!CloseHandle(h)) ok=false;
    if (ok && MoveFileExW(temp.c_str(),destination.c_str(),MOVEFILE_REPLACE_EXISTING)) return true;
    DeleteFileW(temp.c_str());
    return false;
}
void arm() {
    if (!timer || pending || !dirty || !running) return;
    pending=true;
    LARGE_INTEGER delay{};
    delay.QuadPart=-10000LL*(retries?1000:250);
    FILETIME due{delay.LowPart,static_cast<DWORD>(delay.HighPart)};
    SetThreadpoolTimer(timer,&due,0,0);
}
hookQuery::Batch lastPublished{};
bool saving{};
void CALLBACK save(PTP_CALLBACK_INSTANCE,void*,PTP_TIMER) {
    bool ok=false;
    std::unique_lock lock(gate);
    if(saving) return;
    saving=true;
    pending=true;
    try {
        lock.unlock();
        auto batch=hookQuery::collect();
        lock.lock();
        if(!dirty && !std::memcmp(batch.data(),lastPublished.data(),sizeof(batch))){
            ok=true;
        }else{
            dirty=false;
            auto rows=capture(); auto summary=textSummary()+itemSummary();
            Claims claims;
            for(auto& [name,owner]:hooks) if(owner) claims.emplace_back(name,owner->id);
            auto seq=++revision;
            auto elapsed=GetTickCount64()-bootTick;
            SYSTEMTIME utc{};
            GetSystemTime(&utc);
            lock.unlock();
            ok=publishFile(json(rows,seq,elapsed,utc,batch,claims,summary),seq);
            lock.lock();
            if(ok) lastPublished=batch;
        }
    } catch (...) {}
    if (!lock.owns_lock()) lock.lock();
    saving=false;
    pending=false;
    bool warn=!ok && !warned;
    warned=!ok;
    if (ok) retries=0;
    else if (retries<3) {++retries; dirty=true;}
    arm();
    if(!pending && ok && lastPublished[0].state!=HybridHookState::Unsupported){
        LARGE_INTEGER delay{};
        delay.QuadPart=-20000000LL;
        FILETIME due{delay.LowPart,static_cast<DWORD>(delay.HighPart)};
        SetThreadpoolTimer(timer,&due,0,0);
    }
    lock.unlock();
    if (warn) logger("snapshot-write-failed","MusubiStatus.json");
}
void init() noexcept {
    if (paths::root.empty()) return;
    try {
        auto config=fs::path(paths::root)/L"MusubiAPI.ini";
        debugEnabled=GetPrivateProfileIntW(L"Diagnostics",L"Debug",0,config.c_str())!=0;
        if (!GetPrivateProfileIntW(L"Diagnostics",L"Snapshot",1,config.c_str())) return;
        destination=(fs::path(paths::root)/L"MusubiStatus.json").native();
        timer=CreateThreadpoolTimer(save,nullptr,nullptr);
        if(!timer) logger("snapshot-disabled","timer unavailable");
    } catch (...) { logger("snapshot-disabled","initialization failed"); }
}
}
void dirtySnapshot() {
    diagnostics::dirty=true;
    diagnostics::arm();
}
