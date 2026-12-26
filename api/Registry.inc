// SPDX-License-Identifier: MPL-2.0
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

// Included by Services.inc. Entry addresses and metadata are stable after registration.
uint32_t registryCount() {
    std::lock_guard lock(gate);
    return static_cast<uint32_t>(entries.size());
}
uint32_t describe(const Entry& e,HybridModInfo* out) {
    if (!out || out->size<sizeof(HybridModInfo)) return 0;
    *out={sizeof(HybridModInfo),e.state,e.id,e.meta.version.c_str(),
          static_cast<uint32_t>(e.external),e.meta.earlyOrder};
    return 1;
}
uint32_t registryFind(const char* id,HybridModInfo* out) {
    if (!valid(id)) return 0;
    std::lock_guard lock(gate);
    auto i=entries.find(id);
    return i!=entries.end() && describe(i->second,out);
}
uint32_t registryAt(uint32_t index,HybridModInfo* out) {
    std::lock_guard lock(gate);
    if (index>=entries.size()) return 0;
    return describe(std::next(entries.begin(),index)->second,out);
}
struct ReadyWatch {
    Entry* owner;
    Entry* target;
    HybridReadyCallback fn;
    void* context;
    bool queued=false;
};
std::vector<ReadyWatch> watches;
std::deque<ReadyWatch> readyNotices;
void scheduleReady(ReadyWatch& w) {
    if (!w.queued && w.owner->state==Ready && w.target->state==Ready) {
        readyNotices.push_back(w);
        w.queued=true;
    }
}
uint32_t whenReady(void* token,const char* id,HybridReadyCallback fn,void* context) {
    if (!valid(id) || !fn) return 0;
    std::unique_lock lock(gate);
    auto owner=live(token);
    auto i=entries.find(id);
    if (!owner || i==entries.end()) return 0;
    auto target=&i->second;
    if (target->state==Failed || target->state==Blocked) return 0;
    for (auto& w:watches)
        if (w.owner==owner && w.target==target && w.fn==fn && w.context==context) return 0;
    watches.push_back({owner,target,fn,context});
    scheduleReady(watches.back());
    if (!pumping) flushStates(lock);
    return 1;
}
const HybridRegistry registry{sizeof(HybridRegistry),1,registryCount,registryFind,registryAt,whenReady};
