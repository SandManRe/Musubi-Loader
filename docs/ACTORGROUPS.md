# 角色资源组 · MusubiAPI 2.6.0 实验接口

本版面向 Steam 1.28.08 的 x64 开发测试。接口保持 ABI 1，HybridServices 尾部扩到 232 字节。旧宿主使用 HybridGetActorGroups 判空。服务在首次有效请求时检查游戏版本并接管 ActorGroupLookup 和 ActorGroupAcquire。不要由功能 MOD 再占用这两个入口。

## 何时注册

1. 在 start 中向 archives 提交独立的动作表、动画包和时间轴，三项都用 NativeAdd。资源名只写本插件的局部名称。
2. 在 Transferred 且三个 nativeKey 均返回 Ready 后，由同一插件的 token 一次提交同一角色的全部模式。Pending 时等待资源就绪。不要在游戏帧回调中循环等待。
3. 检查 registerGroups 返回值。成功后可以通过 lookup 取回本插件的组号。插件切换到 Ready 才会响应游戏查询。插件还需自行提供角色表行、召唤入口及相关数据库。
4. 不要写死分配的资源键或组号，也不要把它们写进存档。模式、变体和动画 ID 是不同的字段。

```cpp
bool installGroups(const HybridHost* h, uint32_t actor, uint32_t model, uint32_t texture) {
    auto api = HybridGetActorGroups(h->services);
    if (!api) return false;
    HybridActorGroup d[2]{};
    for (uint32_t mode = 0; mode != 2; ++mode) {
        auto& g = d[mode];
        g.size = sizeof g;
        g.actor = actor;
        g.mode = mode;
        g.model = model;
        g.texture = mode ? 0xffff : texture;
        g.camera = 0xffff;
        g.action = "Example/Child.bin";
        g.motion = "Example/Motion.g2a_pack";
        g.timing = "Example/Timing.tmg_pack";
        for (auto& key : g.auxiliary) key = 0xffff;
    }
    return api->registerGroups(h->token, d, 2) != 0;
}
```

## 约束和生命周期

- 实验版使用 1 至 0xFFFFF 的角色 ID 和 0 至 255 的模式。原生 1464 条记录优先，不替换原版角色。同一角色只允许一个批次，重复、跨所有者冲突或任一资源键不可用时整批拒绝。
- 模型、独立贴图、相机及辅助参数为现有资源键，缺省填 0xFFFF。示例的模式 1 依赖模型支持内嵌贴图。辅助参数依次对应原生构造函数的资源槽 3、5、7、9 至 21，编号从 0 开始。不同角色应单独核对。
- 最多 64 个模式，使用进程内 0x6000 至 0x603F 组号。三种独立资源另受 NativeAdd 的共享容量限制。组号只在公共服务的路径中解析，不能直接作为原生工厂数组下标。
- 原生资源组仍由原函数创建。扩展组按组号和变体查缓存，未命中时经原生分配器、构造器和加载请求进入相同缓存树。释放沿用游戏引用计数。Failed 或 Blocked 停止后续分派，已发放的编号不回收。当前不支持热卸载。
- 隔离测试模拟工厂和缓存插入，不能证明未测试的游戏路径会接受扩展组号。未验证实际骨架、表现、释放时序和多人兼容性。
