// SPDX-License-Identifier: MPL-2.0
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

namespace gameplay {
using Result=HybridLookupResult;
using Point=HybridItemPoint;
using Decision=HybridUseDecision;
Result findGuardian(uint32_t id,HybridGuardianInfo* out,uint64_t* rev,decltype(roster::service.copyRoster) copy){
    if(!out || !rev) return Result::InvalidArgument;
    HybridGuardianInfo rows[roster::maxSlots-1]{};
    uint32_t count{};uint64_t version{};
    switch(copy(rows,roster::maxSlots-1,&count,&version)){
        case HybridRosterResult::NotReady:return Result::NotReady;
        case HybridRosterResult::Updating:return Result::Updating;
        case HybridRosterResult::Unsupported:return Result::Unsupported;
        case HybridRosterResult::Ready:break;
        default:return Result::InvalidData;
    }
    if(count>std::size(rows)) return Result::InvalidData;
    for(uint32_t i=0;i<count;++i) if(rows[i].id==id){
        *out=rows[i];*rev=version;return Result::Ready;
    }
    return Result::NotFound;
}
Result guardian(uint32_t id,HybridGuardianInfo* out,uint64_t* rev){
    return findGuardian(id,out,rev,roster::service.copyRoster);
}
struct Table {
    uintptr_t resource{},data{};
    uint32_t count{};
    bool operator==(const Table&)const=default;
};
bool itemTable(uintptr_t base,Table& table){
    uintptr_t manager{};
    return settings::read(base+0x1e19c68,manager) && manager>=65536 &&
        settings::read(manager+0x20,table.resource) && table.resource>=65536 &&
        settings::read(table.resource+0x428,table.data) && table.data>=65536 &&
        settings::read(table.data+4,table.count) && table.count!=0;

}
using Lookup=uintptr_t (*)(uintptr_t,uint32_t);
struct ItemFields {uint32_t id;uint8_t category;};
Result readItem(uintptr_t base,Lookup lookup,uint32_t id,HybridItemInfo* out){
    Table table{},again{};
    if(!itemTable(base,table)) return Result::NotReady;
    auto row=lookup(table.data,id);
    ItemFields a{},b{};
    if(row && (row<65536 || !roster::ReadBytes(row,&a,5) || !roster::ReadBytes(row,&b,5) ||
       a.id!=b.id || a.category!=b.category)) return Result::Updating;
    if(!itemTable(base,again) || again!=table) return Result::Updating;
    if(!row) return Result::NotFound;
    if(a.id!=id) return Result::InvalidData;
    *out={sizeof(*out),id,a.category,0};
    return Result::Ready;
}
thread_local bool reading{};
Result item(uint32_t id,HybridItemInfo* out){
    if(!out || out->size<sizeof(*out)) return Result::InvalidArgument;
    static const auto base=settings::verifiedGame();
    if(!base) return Result::Unsupported;
    if(reading) return Result::Updating;
    HybridHookSnapshot info{};info.size=sizeof(info);
    if(!hookQuery::snapshot("ItemLookup",&info) ||
       (info.state!=HybridHookState::Original && info.state!=HybridHookState::External)) return Result::Unsupported;
    reading=true;
    struct Reset {~Reset(){reading=false;}} reset;
    return readItem(base,reinterpret_cast<Lookup>(base+info.gameRva),id,out);
}
struct Rule {
    Entry* owner{};
    uint64_t handle{};
    HybridUseBefore before{};
    HybridUseAfter after{};
    HybridRateRule rate{};
    void* context{};
    bool active{};
    std::atomic<unsigned> calls{};
};
constexpr const char* names[]{"ItemUseRequest","ItemUseRate","ItemUsePrompt"};
std::shared_mutex mutex;
std::array<Entry*,3> providers{};
std::map<std::pair<Point,uint32_t>,std::shared_ptr<Rule>> rules;
uint64_t serial{},conflicts{};
Entry *winner{},*rejected{};
uint32_t conflictId{};
Point conflictPoint{};
void changed(Entry& e){
    if(e.state!=Ready && e.state!=Failed && e.state!=Blocked)return;
    std::unique_lock lock(mutex);
    for(auto it=rules.begin();it!=rules.end();){
        if(it->second->owner!=&e){++it;continue;}
        if(e.state==Ready){it->second->active=true;++it;}
        else it=rules.erase(it);
    }
    for(size_t i=0;i<providers.size();++i)if(providers[i]==&e && e.state!=Ready){
        providers[i]=nullptr;hooks.erase(names[i]);
    }
}
uint32_t attach(void* token,Point point){
    auto i=static_cast<uint32_t>(point);
    if(i>=providers.size())return 0;
    std::lock_guard guard(gate);
    auto owner=live(token);
    if(!owner || owner->state!=Ready)return 0;
    std::unique_lock lock(mutex);
    if(providers[i])return 0;
    auto [it,created]=hooks.emplace(names[i],owner);
    if(!created && it->second!=owner)return 0;
    providers[i]=owner;dirtySnapshot();return 1;
}
uint64_t add(void* token,uint32_t id,HybridUseBefore before,HybridUseAfter after,HybridRateRule rate,void* ctx){
    if(!before && !after && !rate)return 0;
    std::lock_guard guard(gate);
    auto owner=live(token);
    if(!owner)return 0;
    std::unique_lock lock(mutex);
    auto point=rate?Point::Rate:Point::Request;
    auto key=std::make_pair(point,id);
    auto it=rules.find(key);
    if(it!=rules.end()){
        ++conflicts;winner=it->second->owner;rejected=owner;conflictId=id;conflictPoint=point;
        dirtySnapshot();return 0;
    }
    if(rules.size()>=16384)return 0;
    auto r=std::make_shared<Rule>();
    r->owner=owner;r->handle=(1ull<<63)|++serial;r->active=owner->state==Ready;
    r->before=before;r->after=after;r->rate=rate;r->context=ctx;
    rules.emplace(key,r);dirtySnapshot();return r->handle;
}
uint64_t addUse(void* t,uint32_t id,HybridUseBefore b,HybridUseAfter a,void* ctx){
    return add(t,id,b,a,nullptr,ctx);
}
uint64_t addRate(void* t,uint32_t id,HybridRateRule f,void* ctx){
    return add(t,id,nullptr,nullptr,f,ctx);
}
uint32_t removeItem(void* token,uint64_t handle){
    if(!handle || textRoute::inside || textRoute::itemDepth)return 0;
    std::shared_ptr<Rule> r;
    {
        std::lock_guard guard(gate);
        std::unique_lock lock(mutex);
        for(auto it=rules.begin();it!=rules.end();++it){
            if(it->second->owner==token && it->second->handle==handle){
                r=it->second;rules.erase(it);dirtySnapshot();break;
            }
        }
    }
    if(!r)return 0;
    for(auto n=r->calls.load();n;n=r->calls.load())r->calls.wait(n);
    return 1;
}
// Keep a reference until the downstream call and both callbacks have finished.
thread_local bool requesting{},adjusting{};
thread_local const HybridItemUse* prompt{};
struct Scope {
    std::shared_ptr<Rule> rule;
    bool& busy;
    bool nested,authorized{};
    Scope(void* token,Point point,uint32_t id,bool& flag):busy(flag),nested(flag){
        std::shared_lock lock(mutex);
        authorized=token && providers[static_cast<unsigned>(point)]==token;
        if(authorized && !nested){
            auto it=rules.find({point,id});
            if(it!=rules.end() && it->second->active){rule=it->second;++rule->calls;}
        }
        busy=true;++textRoute::itemDepth;
    }
    ~Scope(){
        --textRoute::itemDepth;busy=nested;
        if(rule && --rule->calls==0)rule->calls.notify_all();
    }
};
uint32_t confirm(void* token,uint64_t actor,uint32_t id){
    if(!prompt || !actor || actor!=prompt->actor || id!=prompt->itemId)return 0;
    std::shared_lock lock(mutex);
    if(!token || token!=providers[2])return 0;
    prompt=nullptr;return 1;
}
uint32_t request(void* token,const HybridItemUse* use,HybridUseOriginal original,void* context){
    if(!use || use->size<sizeof(*use) || !original)return 0;
    Scope scope(token,Point::Request,use->itemId,requesting);
    if(!scope.authorized)return 0;
    struct Restore {const HybridItemUse* saved;~Restore(){prompt=saved;}} restore{prompt};
    prompt=nullptr;
    auto r=scope.rule.get();
    if(!r)return original(context);
    Decision decision=Decision::Pass;
    try{if(r->before)decision=r->before(r->context,use);}catch(...){decision=Decision::Pass;}
    bool forward=decision!=Decision::Deny;
    if(decision==Decision::Confirm)prompt=use;
    auto result=forward?original(context):0u;
    prompt=nullptr;
    try{if(r->after)r->after(r->context,use,forward,result);}catch(...){}
    return result;
}
float rate(void* token,const HybridItemUse* use,float downstream){
    if(!use || use->size<sizeof(*use) || !std::isfinite(downstream) || downstream<=0)return downstream;
    Scope scope(token,Point::Rate,use->itemId,adjusting);
    auto r=scope.rule.get();
    float value{};
    try{
        if(r && r->rate(r->context,use,downstream,&value) && std::isfinite(value) && value>0)return value;
    }catch(...){}
    return downstream;
}
const HybridGameplay service{sizeof(HybridGameplay),1,guardian,item,textRoute::addText,addUse,addRate,removeItem,attach,request,rate,confirm};
}
