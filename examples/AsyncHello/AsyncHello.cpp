// SPDX-License-Identifier: MIT
#include "Hybrid.h"

namespace {
constexpr char id[] = "AsyncHello";
struct Job {
    const HybridHost* host;
    const HybridTasks* tasks;
};
Job job{};

HybridTaskResult initialize(const HybridTaskContext* ctx) noexcept {
    auto& j = *static_cast<const Job*>(ctx->data);
    const bool ok = !j.tasks->isCancelled(ctx);
    if (ok && j.host->log)
        j.host->log(id, "Worker initialized");
    j.host->complete(ctx->token, ok ? 1u : 0u);
    return ok ? HybridTaskResult::Stop : HybridTaskResult::Fail;
}

uint32_t start(const HybridHost* h) noexcept {
    if (!h || h->size < offsetof(HybridHost, services) + sizeof(h->services)
        || h->abi != HYBRID_ABI || !h->complete)
        return 0;
    const auto* s = h->services;
    if (!s || s->size < offsetof(HybridServices, tasks) + sizeof(s->tasks)
        || s->version != 1)
        return 0;
    const auto* t = s->tasks;
    if (!t || t->size < offsetof(HybridTasks, isCancelled) + sizeof(t->isCancelled)
        || t->version != 1 || !t->runAsync || !t->isCancelled)
        return 0;
    job = {h, t};
    return t->runAsync(h->token, initialize, &job) != 0 ? 1u : 0u;
}
}

extern "C" __declspec(dllexport) const HybridPlugin* MusubiQueryV1() noexcept {
    static const HybridPlugin plugin{sizeof(HybridPlugin), HYBRID_ABI, id, nullptr, start};
    return &plugin;
}
