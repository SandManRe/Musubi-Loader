# 自动分解接入 Musubi MapUpdate

适用 Steam 1.28.08 x64，Musubi Loader 2.1.0、MusubiAPI 2.5.0、ABI 1。净御鸟 0.9.0 采用更新后订阅。AutoProcess 需重新编译，旧版 1.0.1 不会自动改用共享接口。

## 迁移步骤

1. 将工程使用的宿主头文件统一到本包 `sdk/Hybrid.h`。公共 UI 头可以保留，检查实际包含路径，避免同时引入两个版本的 Hybrid.h。无需链接 MusubiAPI.lib，也无需依赖净御鸟或 ModMenu。
2. 复制 [MapClient.hpp](../examples/MapUpdate/MapClient.hpp) 到插件工程。将现有大地图处理拆为更新前、更新后两个函数。保留原有线程、角色和就绪校验。只有宿主调用游戏原函数。
3. 在 AutoProcess 的启动校验和安装循环之前选择模式。共享模式应从入口校验、创建、启用、禁用及回滚中一起排除 MapUpdate（RVA 0xD9CF60）。不要再检查它的原始字节，不要 claimHook，也不要在回调里调用 g_mapUpdate。其余入口继续严格校验。
4. 在正常初始化期间调用一次 attach，成功后完成其他初始化，沿用原插件的 complete 流程。若其他步骤失败，在失败路径调用 detach。避免在 DllMain、早期加载回调或游戏更新回调里安装。
5. 如果只支持 2.5.0，遇到 LegacyHost 时可以明确提示升级并结束启动。兼容旧版时，仅在 LegacyHost 分支保留旧版私有安装，且必须检查入口仍属原版。Unavailable、Rejected 和 Invalid 均禁止回退私钩。若安装过早，等待游戏代码就绪后可有限重试 Unavailable，超时写入插件诊断。

## 订阅示例

独立可编译的接口测试见 [Test.cpp](../examples/MapUpdate/Test.cpp)。

```cpp
#include "MapClient.hpp"
static example_map::Client mapClient;

static void BeforeMap(void*, uintptr_t, uintptr_t) {
    // Check the current character before the game updates the map.
}
static void AfterMap(void*, uintptr_t self, uintptr_t context) {
    // Validate the active scene before running plugin tasks.
}

static example_map::Result ConnectMap(const HybridHost* host) {
    return mapClient.attach(host, BeforeMap, AfterMap, nullptr, 0);
}
```

## 调用约定

- 用 `HybridGetMapUpdate(host->services)` 获取 v1。宿主服务表从 216 字节尾增至 224 字节，子表为 32 字节。旧 ABI、已有偏移及 ResourceDestroy 不变。
- `available()` 只报告本次观察能否使用，最终以 `subscribe` 返回 1 为准。首位订阅者触发安装。最多 32 个不同插件，每个 token 一份订阅，before 和 after 至少一个非空。
- 同一次调用先按 order 升序执行 before，同值按插件 ID 字节序升序。游戏原函数执行一次，正常返回后逆序执行 after。AutoProcess 用 0，净御鸟用 100，对应顺序为自动分解前置、游戏更新、净御鸟后置、自动分解后置。不依赖两个插件的加载顺序。
- 回调仅对 Ready 插件生效，运行在原调用线程。每次调用独立快照，可嵌套。两个游戏参数为当次借用的 64 位值，首参是界面对象，次参是游戏上下文。回调第一个参数是订阅者自己的 context，须长期有效。不要跨线程使用游戏指针或抛异常。某个 before 抛出 C++ 异常时仅跳过其配对 after。
- `unsubscribe(token)` 禁止后续帧选入。返回 1 才可释放上下文。存在在途调用时返回 0，已选入的配对回调仍可能执行，稍后在回调外重试。未登记令牌也返回 0。最后一位退出后公共入口保留至进程结束。
- 禁止在分发回调内等待其他订阅者或等待自己退订。回调要短，不做阻塞文件操作。业务写入仍由各插件自行核对角色、场景和游戏状态。

## 验收和排错

SDK 根目录下用 PowerShell 7 和 VS 2026 Community 执行离线测试。

```powershell
./Build-NativeDll.ps1 -SourceDirectory examples/MapUpdate -BuildDirectory build/map
./build/map/Release/MapClientTest.exe
```

实机先备份测试存档和插件。退出游戏后同时更新 MusubiAPI.dll 与 MusubiArchiveCleanup.exe，保留原 dinput8.dll。仅在已有净御鸟 0.8.0 完整资源的目录上应用 0.9.0 增量。未迁移的 AutoProcess 应先停用。

- 单装两端，再双装并交换启动顺序。核对本次进程 MusubiLoader.log 只有一条 `MapUpdate shared hook installed`，净御鸟显示 `MapUpdate shared after`，两个插件都应 Ready。
- MusubiStatus.json 的 hooks 中查找 MapUpdate。预期 ownerId 为 MusubiAPI，claimedBy 沿用 HybridAPI，claimMismatch 为 false。状态 External 配合上述字段代表宿主已接管。可用 HybridGetHostIdentity 返回的 hostHookSnapshot 查询统一名称。
- 若出现 claim conflict、entry check or install failed、unexpected owner or detour，保留诊断并查旧版私有入口。不要强制覆盖。旧插件如仍报告 unsupported startup hook at RVA d9cf60，检查校验表是否也完成迁移。
- 返回单人大地图，分别检查角色规则、奖励、通知、自动分解和守护灵发放。用可丢弃装备测试，核对动作没有重复。切换角色、进入任务、退出重进后复查。归档冲突及取消选档后发放停滞需分别排查。
