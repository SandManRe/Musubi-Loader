// SPDX-License-Identifier: MIT
// 本地测试宿主只提供样例需要的接口，不启动游戏。
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <cstdio>
#include <cstring>
#include "Hybrid.h"

static unsigned completed, greetings, found, calls;
static int token;
static void finish(void* t, uint32_t ok) {
    completed += t == &token && ok == 1 ? 1 : 100;
}
static void logLine(const char* id, const char* message) {
    std::printf("[%s] %s\n", id, message);
    if (std::strcmp(id, "Hello")) return;
    if (!std::strcmp(message, "Hello from Musubi")) ++greetings;
    if (!std::strcmp(message, "Registry found Hello")) ++found;
}
static uint32_t findSelf(const char* id, HybridModInfo* out) {
    ++calls;
    if (std::strcmp(id, "Hello") || !out || out->size < sizeof(*out)) return 0;
    out->id = "Hello";
    out->state = Starting;
    return 1;
}
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#expr); return 1; } } while (0)

int wmain(int argc, wchar_t** argv) {
    CHECK(argc == 2);
    HMODULE dll = LoadLibraryExW(argv[1], nullptr,
        LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
    CHECK(dll);
    auto query = reinterpret_cast<HybridQuery>(GetProcAddress(dll, "MusubiQueryV1"));
    CHECK(query);
    const auto* p = query();
    CHECK(p && p->size >= sizeof(*p) && p->abi == HYBRID_ABI && p->start);
    CHECK(p->id && !std::strcmp(p->id, "Hello") && !p->dependencies);
    HybridRegistry registry{};
    registry.size = sizeof(registry);
    registry.version = 1;
    registry.find = findSelf;
    HybridServices services{};
    services.size = sizeof(services);
    services.version = 1;
    services.registry = &registry;
    HybridHost host{sizeof(HybridHost), HYBRID_ABI, &token, finish, nullptr, logLine, &services, 0};
    CHECK(p->start(&host) == 1 && completed == 1 && greetings == 1 && found == 1 && calls == 1);
    host.size = 40;
    CHECK(p->start(&host) == 1 && completed == 2 && greetings == 2 && calls == 1);
    host.size = sizeof(host);
    registry.version = 2;
    CHECK(p->start(&host) == 1 && completed == 3 && calls == 1);
    host.abi = 2;
    CHECK(!p->start(&host) && !p->start(nullptr) && completed == 3);
    std::puts("PASS Hello DLL / ABI 1 / registry / fallback / invalid host");
}
