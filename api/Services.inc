// SPDX-License-Identifier: MPL-2.0
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

// Included inside Api.cpp's private namespace. The same gate protects plugin state
// and subscriptions. Never invoke plugin code while holding it.
struct Listener {
    Entry* owner;
    HybridListener fn;
    void* context;
    bool modernInput{};
};
std::map<std::string,std::vector<Listener>> listeners;
std::map<std::tuple<std::string,std::string,uint32_t>,const void*> interfaces;
std::map<std::string,Entry*> hooks;
Entry* live(void* token) {
    for (auto& [id,e]:entries)
        if (token==&e && !e.external &&
            (e.state==Starting || e.state==Accepted || e.state==Ready)) return &e;
    return nullptr;
}
bool valid(const char* s) { return s && *s; }
bool hookTopic(const char* topic) { return !strncmp(topic,"hook/",5); }
uint32_t addListener(void* token,const char* topic,HybridListener fn,void* context,bool modernInput) {
    if (!valid(topic) || !fn) return 0;
    std::lock_guard lock(gate);
    auto e=live(token);
    if (!e) return 0;
    auto& group=listeners[topic];
    for (auto& l:group)
        if (l.owner==e && l.fn==fn && l.context==context) return 0;
    group.push_back({e,fn,context,modernInput});
    return 1;
}
uint32_t subscribe(void* token,const char* topic,HybridListener fn,void* context) {
    return addListener(token,topic,fn,context,false);
}
uint32_t subscribePlayerInput(void* token,HybridListener fn,void* context) try {
    return addListener(token,hybrid14::inputTopic,fn,context,true);
}catch(...){return 0;}
uint32_t provide(void* token,const char* name,uint32_t version,const void* table) {
    if (!valid(name) || !version || !table) return 0;
    std::lock_guard lock(gate);
    auto e=live(token);
    return e && interfaces.emplace(std::make_tuple(std::string(e->id),std::string(name),version),table).second;
}
const void* getInterface(const char* provider,const char* name,uint32_t version) {
    if (!valid(provider) || !valid(name)) return nullptr;
    std::lock_guard lock(gate);
    if (lookup(provider)!=Ready) return nullptr;
    auto i=interfaces.find({provider,name,version});
    return i==interfaces.end()?nullptr:i->second;
}
uint32_t claimHook(void* token,const char* point) {
    if (!valid(point) || !strcmp(point,hybrid14::inputPoint)) return 0;
    std::lock_guard lock(gate);
    auto e=live(token);
    if (!e) return 0;
    auto& owner=hooks[point];
    if (owner) return 0;
    owner=e;
    dirtySnapshot();
    return 1;
}
uint32_t deliver(void* token,const char* name,const void* data,uint32_t bytes,bool hook) {
    static thread_local unsigned depth=0;
    if (depth>=8 || !valid(name) || (bytes && !data) || (!hook && (hookTopic(name) || !strncmp(name,"hybrid/",7)))) return 0;
    std::string topic=hook ? std::string("hook/")+name : name;
    std::vector<Listener> targets;
    const char* sender;
    {
        std::lock_guard lock(gate);
        auto e=live(token);
        if (!e || e->state!=Ready) return 0;
        if (hook) {
            auto i=hooks.find(name);
            if (i==hooks.end() || i->second!=e) return 0;
        }
        sender=e->id;
        auto it=listeners.find(topic);
        if (it!=listeners.end())
            for (auto l:it->second) if (l.owner->state==Ready) targets.push_back(l);
    }
    ++depth;
    for (auto l:targets) {
        try { l.fn(l.context,sender,topic.c_str(),data,bytes); }
        catch (...) { logger("listener-exception",l.owner->id); }
    }
    --depth;
    return 1;
}
uint32_t publish(void* token,const char* topic,const void* data,uint32_t bytes) {
    return deliver(token,topic,data,bytes,false);
}
uint32_t dispatchHook(void* token,const char* point,const void* data,uint32_t bytes) {
    return deliver(token,point,data,bytes,true);
}
#include "Registry.inc"
#include "Lifecycle.inc"
#include "Tasks.inc"
#include "Paths.inc"
#include "HookQuery.inc"
#include "TextRoute.inc"
#include "Gameplay.inc"
#include "Inventory.inc"
#include "NativeRules.inc"
#include "Motion.inc"
#include "WindowTick.inc"
#include "NativeRoutes.inc"
#include "ResourceDestroy.inc"
#include "MapUpdate.inc"
namespace actorGroups {extern Entry owner;}
namespace dbHost {extern Entry owner;}
bool hookQuery::hostClaim(const Entry* e){
    return e==&nativeRoutes::owner || e==&motion::owner || e==&windowTick::owner || e==&resourceDestroy::owner || e==&mapUpdate::owner || e==&actorGroups::owner || e==&dbHost::owner;
}
#include "PlayerInput.inc"
#include "GroundContact.inc"
#include "Diagnostics.inc"
#include "Archives.inc"
#include "ActorGroups.inc"
#include "Databases.inc"
#include "ItemDefinition.inc"
#include "Shortcuts.inc"
#include "Gamepad.inc"
const HybridHostIdentity hostIdentity{sizeof(HybridHostIdentity),1,subscribePlayerInput,hookQuery::hostSnapshot};
const HybridServices services{sizeof(HybridServices),1,subscribe,publish,provide,getInterface,claimHook,dispatchHook,&registry,&lifecycleService,&gameSettings,&taskService,&paths::table,&diagnostics::table,&roster::service,&hookQuery::service,&textRoute::service,&gameplay::service,&inventory::service,&nativeRoutes::service,&archives::service,&playerInput::service,&groundContact::service,&itemDefinition::service,&gamepad::service,&shortcuts::service,&resourceDestroy::service,&hostIdentity,&mapUpdate::service,&actorGroups::service,&dbHost::service};

// Snapshot only listeners that were ready when the transition happened.
struct StateNotice { Listener target; const char* id; HybridState value; };
std::deque<StateNotice> notices;
bool deliveringStates;
void queueState(const Entry& e) {
    gamepad::changed(e);shortcuts::changed(e);
    if (e.state==Ready) {
        for (auto& w:watches)
            if (w.owner==&e || w.target==&e) scheduleReady(w);
    } else {
        std::erase_if(milestones,[&](const auto& pair){ return pair.second.owner==&e; });
        std::erase_if(watches,[&](const ReadyWatch& w){ return w.owner==&e || w.target==&e; });
    }
    auto it=listeners.find("hybrid/state");
    if (it==listeners.end()) return;
    for (auto l:it->second)
        if (l.owner->state==Ready && l.owner!=&e) notices.push_back({l,e.id,e.state});
}
void flushStates(std::unique_lock<std::mutex>& lock) {
    if (deliveringStates) return;
    deliveringStates=true;
    for (;;) {
        if (notices.empty() && readyNotices.empty()) {
            if (deliverMilestone(lock)) continue;
            break;
        }
        if (notices.empty()) {
            auto w=readyNotices.front();
            readyNotices.pop_front();
            lock.unlock();
            try { w.fn(w.context,w.target->id); }
            catch (...) { logger("ready-listener-exception",w.owner->id); }
            lock.lock();
            continue;
        }
        auto n=notices.front();
        notices.pop_front();
        lock.unlock();
        try { n.target.fn(n.target.context,n.id,"hybrid/state",&n.value,sizeof(n.value)); }
        catch (...) { logger("listener-exception",n.target.owner->id); }
        lock.lock();
    }
    deliveringStates=false;
}
