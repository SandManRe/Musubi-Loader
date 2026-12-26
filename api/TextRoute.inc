// SPDX-License-Identifier: MPL-2.0
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

namespace textRoute {
using Key=std::pair<uint32_t,uint32_t>;
struct Rule {
    Entry* owner{};
    uint64_t handle{};
    const wchar_t* value{};
    HybridTextFilter filter{}; HybridTextWriter writer{};
    void* context{};
    bool active{};
    std::atomic<unsigned> calls{};
};
// Writers acquire gate before routes. Readers drop routes before calling foreign code.
std::shared_mutex routes;
std::map<Key,std::shared_ptr<Rule>> rules;
std::set<std::wstring> strings;
size_t retained{};
uint64_t serial{},conflicts{};
Entry *provider{},*winner{},*rejected{};
Key collision{};
thread_local bool inside{};
thread_local unsigned itemDepth{};
std::mutex poolLock;
const wchar_t* intern(const wchar_t* value,size_t n){
    std::lock_guard guard(poolLock);
    auto str=strings.find(value);
    if(str==strings.end()){
        if(retained+n+1>1048576) return nullptr;
        str=strings.emplace(value).first;
        retained+=n+1;
    }
    return str->c_str();
}
void changed(Entry& e) { // gate held. A failed startup never published active rules.
    if(e.state!=Ready && e.state!=Failed && e.state!=Blocked) return;
    std::unique_lock lock(routes);
    for(auto it=rules.begin();it!=rules.end();){
        if(it->second->owner!=&e){++it;continue;}
        if(e.state==Ready){it->second->active=true;++it;}
        else it=rules.erase(it);
    }
    if(provider==&e && e.state!=Ready){
        provider=nullptr;
        hooks.erase("TextLookup");
    }
}
uint32_t attach(void* token){
    std::lock_guard lock(gate);
    auto e=live(token);
    if(!e || e->state!=Ready) return 0;
    std::unique_lock write(routes);
    if(provider) return 0;
    auto [it,created]=hooks.emplace("TextLookup",e);
    if(!created && it->second!=e) return 0;
    provider=e;
    dirtySnapshot();
    return 1;
}
uint64_t install(void* token,uint32_t lang,uint32_t id,const wchar_t* value,HybridTextFilter filter,void* context,HybridTextWriter writer){
    if(!value) return 0;
    size_t n=wcsnlen(value,4097);
    if(n>4096) return 0;
    std::lock_guard lock(gate);
    auto e=live(token);
    if(!e) return 0;
    std::unique_lock write(routes);
    Key k{lang,id};
    auto it=rules.find(k);
    if(it!=rules.end()){
        ++conflicts;collision=k;winner=it->second->owner;rejected=e;
        dirtySnapshot();return 0;
    }
    if(rules.size()>=16384) return 0;
    auto stored=writer?nullptr:intern(value,n); if(!writer && !stored) return 0;
    auto r=std::make_shared<Rule>();
    r->owner=e;r->handle=++serial;r->value=stored;r->writer=writer;
    r->filter=filter;r->context=context;r->active=e->state==Ready;
    rules.emplace(k,r);
    dirtySnapshot();
    return r->handle;
}
uint64_t add(void* token,uint32_t lang,uint32_t id,const wchar_t* value,HybridTextFilter filter,void* context){
    return install(token,lang,id,value,filter,context,nullptr);
}
uint64_t addText(void* token,uint32_t lang,uint32_t id,HybridTextWriter writer,void* context){
    return writer?install(token,lang,id,L"",nullptr,context,writer):0;
}
const wchar_t* render(Rule& r,void* object,uint32_t lang,uint32_t id){
    wchar_t buf[1024]{};
    if(!r.writer(r.context,object,lang,id,buf,1024)) return nullptr;
    auto n=wcsnlen(buf,1024);
    return n<1024?intern(buf,n):nullptr;
}
uint32_t remove(void* token,uint64_t handle){
    if(inside || itemDepth || !handle) return 0;
    std::shared_ptr<Rule> r;
    {
        std::lock_guard lock(gate);
        std::unique_lock write(routes);
        for(auto it=rules.begin();it!=rules.end();++it){
            if(it->second->handle!=handle || it->second->owner!=token) continue;
            r=it->second;rules.erase(it);dirtySnapshot();break;
        }
    }
    if(!r) return 0;
    for(auto n=r->calls.load();n;n=r->calls.load()) r->calls.wait(n);
    return 1;
}
const wchar_t* dispatch(void* token,void* object,uint32_t lang,uint32_t id,HybridTextOriginal original){
    if(!token || !original) return nullptr;
    std::shared_ptr<Rule> r;
    {
        std::shared_lock read(routes);
        if(token!=provider) return nullptr;
        if(!inside){
            auto it=rules.find({lang,id});
            if(it!=rules.end() && it->second->active){
                r=it->second;
                ++r->calls;
            }
        }
    }
    if(r){
        inside=true;
        const wchar_t* result=nullptr;
        try {if(r->writer) result=render(*r,object,lang,id); else if(!r->filter || r->filter(r->context,object,lang,id)) result=r->value;}
        catch(...){result=nullptr;}
        inside=false;
        if(--r->calls==0) r->calls.notify_all();
        if(result) return result;
    }
    return original(object,id);
}
const HybridTextLookup service{sizeof(HybridTextLookup),1,attach,add,remove,dispatch};
}
