// SPDX-License-Identifier: MPL-2.0
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

// Process milestones are sticky. Registration, cancellation and dequeue share gate.
struct MilestoneWatch {
    Entry* owner;
    HybridMilestone event;
    HybridMilestoneFn fn;
    void* context;
    bool delivered=false;
};
std::map<uint64_t,MilestoneWatch> milestones;
std::set<HybridMilestone> occurred;
uint64_t lastHandle{};
bool supported(HybridMilestone event) {
    return event==HybridMilestone::FirstArchiveDispatched;
}
uint32_t hasOccurred(HybridMilestone event) {
    std::lock_guard lock(gate);
    return occurred.contains(event);
}
uint64_t listenMilestone(void* token,HybridMilestone event,HybridMilestoneFn fn,void* context) {
    if (!supported(event) || !fn) return 0;
    std::unique_lock lock(gate);
    auto owner=live(token);
    if (!owner || lastHandle==UINT64_MAX) return 0;
    for (auto& [_,w]:milestones)
        if (w.owner==owner && w.event==event && w.fn==fn && w.context==context) return 0;
    auto handle=++lastHandle;
    milestones.emplace(handle,MilestoneWatch{owner,event,fn,context});
    if (!pumping && occurred.contains(event)) flushStates(lock);
    return handle;
}
uint32_t cancelMilestone(void* token,uint64_t handle) {
    std::lock_guard lock(gate);
    auto i=milestones.find(handle);
    if (i==milestones.end() || i->second.delivered || i->second.owner!=token) return 0;
    milestones.erase(i);
    return 1;
}
uint32_t signalMilestone(HybridMilestone event) {
    std::unique_lock lock(gate);
    if (!running || !supported(event) || !occurred.insert(event).second) return 0;
    logger("lifecycle","first-archive-dispatched");
    if (!pumping) flushStates(lock);
    return 1;
}
bool deliverMilestone(std::unique_lock<std::mutex>& lock) {
    auto i=std::find_if(milestones.begin(),milestones.end(),[](const auto& item) {
        const auto& w=item.second;
        return !w.delivered && (w.owner->state==Accepted || w.owner->state==Ready) && occurred.contains(w.event);
    });
    if (i==milestones.end()) return false;
    auto w=i->second;
    i->second.delivered=true; lock.unlock();
    try { w.fn(w.context,w.event); }
    catch (...) { logger("lifecycle-listener-exception",w.owner->id); }
    lock.lock();
    return true;
}
const HybridLifecycle lifecycleService{sizeof(HybridLifecycle),1,hasOccurred,listenMilestone,cancelMilestone};
