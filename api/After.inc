// SPDX-License-Identifier: MPL-2.0
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

// All graph and timer operations run under gate. Entries live for the process.
void afterLog(const char* event,const Entry& e,const std::string& target) {
    logger(event,(std::string(e.id)+" <- "+target).c_str());
}
bool reaches(const std::string& from,const std::string& goal,std::set<std::string>& seen) {
    if (from==goal) return true;
    auto it=entries.find(from);
    if (it==entries.end() || it->second.state==Blocked || !seen.insert(from).second) return false;
    for (auto& d:it->second.deps) if (reaches(d,goal,seen)) return true;
    for (auto& [d,_]:it->second.meta.after) if (reaches(d,goal,seen)) return true;
    return false;
}
void prepareAfter() {
    // Remove one optional edge at a time in stable registration-name order.
    for (auto& [id,e]:entries) {
        if (e.state==Blocked) continue;
        std::erase_if(e.meta.after,[&](const auto& rule) {
            auto& target=rule.first;
            std::set<std::string> seen;
            if (!reaches(target,id,seen)) return false;
            afterLog("after-cycle",e,target);
            return true;
        });
    }
}
void CALLBACK afterTimeout(PTP_CALLBACK_INSTANCE,void* context,PTP_TIMER timer) {
    std::unique_lock lock(gate);
    auto& e=*static_cast<Entry*>(context);
    if (e.timer!=timer || e.state!=Waiting) return;
    e.expired=true;
    pump(lock);
}
bool afterReady(Entry& e) {
    std::erase_if(e.meta.after,[&](const auto& rule) {
        auto s=lookup(rule.first.c_str());
        const char* event=s==Ready?"after-ready":s==Missing?"after-missing":
            (s==Failed || s==Blocked)?"after-unavailable":e.expired?"after-timeout":nullptr;
        if (!event) return false;
        afterLog(event,e,rule.first);
        return true;
    });
    if (e.meta.after.empty()) return true;
    if (e.timer) return false;
    e.timer=CreateThreadpoolTimer(afterTimeout,&e,nullptr);
    if (!e.timer) {
        logger("after-timer-failed-continuing",e.id);
        return true;
    }
    auto ms=e.meta.afterTimeoutMs?e.meta.afterTimeoutMs:8000u;
    LARGE_INTEGER delay{};
    delay.QuadPart=-10000LL*ms;
    FILETIME due{delay.LowPart,static_cast<DWORD>(delay.HighPart)};
    SetThreadpoolTimer(e.timer,&due,0,0);
    for (auto& [target,_]:e.meta.after) afterLog("after-wait",e,target);
    return false;
}
