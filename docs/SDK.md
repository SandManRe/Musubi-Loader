# Musubi SDK 接入约定 · ABI 1

适用于新建 Windows x64 原生插件。以下约定以 API 2.4.0 和公开 sdk/Hybrid.h 为准。旧插件的查询入口和保留字段保持兼容。

## 插件包

    mods/
      Hello/
        Hello.dll
        Hello.musubi.ini
        LICENSE

清单文件名使用目录名加 .musubi.ini。新插件显式填写以下三项。

    [Mod]
    Id=Hello
    Version=1.0.0
    Entry=Hello.dll

Id 唯一，大小写与代码声明完全相同。建议使用简短 ASCII 标识。Version 是插件自己的版本，三段非负整数，不加 v 或多余前导零。Entry 仅写同目录 DLL 文件名。不要使用 Type、Order、EarlyOrder。目录名和 DLL 名跟随 Id 是本示例的命名约定。

## 编译和查询

1. 使用默认结构对齐和 x64，包含 Hybrid.h。通过宿主函数表调用 API，不链接框架内部实现。SDK 中的 Hybrid 类型名继续有效。
2. 以 C 链接导出 MusubiQueryV1，返回静态 HybridPlugin，填写 sizeof、HYBRID_ABI、稳定的 ID、依赖和 start。无依赖填 nullptr。查询只返回描述，不在 DllMain 或查询过程中初始化玩法。
3. 确有硬依赖时，使用以 nullptr 结尾的 ID 数组，或在清单 [Depends] 下写 ProviderId=*。需要版本时可写 ProviderId=>=1.0.0 <2.0.0。两种来源合并，提供方 Ready 后才启动。缺失、版本不符或依赖环可能导致 Blocked。不要依赖扫描顺序或固定延时。

## 启动和完成

|场景|start 返回值|完成回调|
|---|---|---|
|无法启动|0|不调用|
|同步成功|1|返回前调用一次 complete(token, 1)|
|接受异步初始化|1|初始化结束调用一次 complete(token, 1 或 0)|

返回 1 只表示接受启动。同步完成在 start 返回后处理。异步失败要报告失败并清理本插件已持有的资源。原样传回宿主 token，不解引用、不释放。不要让异常跨 DLL 边界。Ready 仅表示插件自报初始化成功。

## 表与能力检测

先判断指针，再确认 size 覆盖所访问字段，随后检查 ABI、服务版本和函数指针。推荐用 offsetof(类型, 字段) + sizeof(字段) 计算需要的最小长度。不要要求旧宿主提供新版整张表。

|样例访问|最小可读长度|
|---|---|
|HybridHost.log|40 字节|
|HybridHost.services|48 字节|
|HybridServices.registry|64 字节|
|HybridRegistry.find|24 字节|

样例只使用 version=1 的服务表和注册表。查询前设置 HybridModInfo.size。注册表能找到 Starting 状态的自己，查询成功不代表 Ready。可选能力缺失时跳过，必要能力缺失时明确失败。不要持有临时回调载荷，不要在其他线程随意调用游戏函数。earlyOrder 是保留字段，不参与启动控制。

## 最小验收

在仓库或开发包根目录运行 examples/Hello/Build.ps1。确认能加载 DLL、解析查询入口、正常完成、缺少可选能力时降级、错误 ABI 时拒绝。接入真实 Musubi 后用同一 PID 的日志和状态核对 Ready，再单独验证插件实际功能。

## 资源包

参阅 [HybridArchives 接入指南](ARCHIVES.md)，了解文件布局、登记、读取、冲突、退出和回退。
