# 资源定位和特效工具

从解压后的 SDK 根目录运行。使用 Python 3.10 或更高版本，仅依赖标准库。例子中的 game、work 和 ExampleMod 是相对路径占位符。先创建空的 work 目录。工具不会启动游戏或挂载归档。导出和封包使用新文件，请在游戏目录外操作。原始素材、捕获文件和个人配置留在本机。

## 生成模型与贴图声明

参见[散文件接入](LOOSE.md)。在新的纯散文件工程中运行 `python tools/musubi.py loose ExampleMod` 生成 Package.h。已有声明会被保留。混合包手动合并声明后运行 verify。

## 定位替换目标

```powershell
python tools/musubi.py find game/archive 0 292
python tools/musubi.py find game/archive 0 --name 4DA33C56
python tools/musubi.py export game/archive 0 292 work/base.bin
```

归档和条目从零开始计数。find 可按名称片段筛选，指定单行才计算未压缩数据的 SHA-256。原生名可能只有哈希。使用者负责通过游戏行为或已知文件确认目标。长枪示例定位到 00 的 292 条，原版有 464 个动作。不要从当前合并归档反推原版摘要。工具只接受 00 到 19，拒绝解压和覆盖已有文件。普通未压缩条目按 1 MiB 分块导出，上限 384 MiB。--visual 仍限制源包 128 MiB、单个视觉资源 64 MiB。

## 核对全部参与者

```powershell
python tools/musubi.py verify game/archive ExampleMod=work/ExampleMod AnotherMod=work/AnotherMod
```

等号前是实际插件 ID，等号后是包含 Package.h 和 resources/archives.tsv 的源码目录。校验器只解析以下固定格式的 ASCII 声明，每行一项。把示意摘要换成实际文件的 64 位十六进制 SHA-256。已编译的 DLL 不含可供此工具读取的源码清单。改声明后须重新编译。

```cpp
static constexpr HybridArchiveEntry resources[]={
{"FX/Arrival","<pack-sha256>",HybridArchiveMode::NativeAdd,0,0},
{"ExampleMod/FX/Event","<event-sha256>",HybridArchiveMode::Add,0,0},
};
```

将 pack 输出的两个文件放在 resources 下。对应 archives.tsv 如下。

```text
FX/Arrival	arrival.effrespk	-
ExampleMod/FX/Event	arrival.event	-
```

Override 填原生名称（去掉前导斜杠）、新内容摘要和原版归档及行号。TSV 第三列填原始载荷摘要。原版多次出现同名资源时，检查最后生效的一项。Add 应使用完整唯一名。NativeAdd、LooseModel 和 LooseTexture 会加插件名前缀。NativeAdd 的第三列为 `-` 时仍写入 20 号归档。作者无需指定 20 号归档的行、查询键、事件号或视觉号。

| 报错 | 排查方法 |
|---|---|
| conflict | 两个插件的最终名称重复。相同替换目标需要协调版本或提供合并文件。宿主不会自动合并动作。 |
| override target / base digest | 检查版本、原版行号、优先级及原始载荷摘要。 |
| size or payload digest | 检查单文件 384 MiB、归档载荷合计对齐后 512 MiB 及头文件摘要。 |
| unsupported Package.h format | 使用示例所示的声明格式，宏和任意 C++ 表达式不在解析范围。 |
| invalid addition | 检查新增项是否与原版同名，位置是否都为零，原版摘要列是否为减号。 |

离线检查不能预测其他插件稍后占用的编号、游戏缓存和宿主状态。运行时仍须检查 [服务表与登记结果](ARCHIVES.md)。

## 从事件记录查视觉文件

```powershell
python tools/musubi.py effects game/archive --visual 142065
python tools/musubi.py export game/archive 4 0 work/visual.g1e --visual 142065
python tools/musubi.py trace game/archive work/capture.csv --resources work/ExampleMod/resources
```

effects 枚举未压缩的 EFFRESPK，输出视觉编号、位置、长度及 FNV-1a 64。按视觉号导出时需明确归档和行，容器最多 128 MiB。effects 和 trace 默认扫描 00 至 19，可用 --slots 4 10 缩小范围。trace 可重复指定 --resources，按清单顺序读取独立 G1E 和包内行。结果中的 mod0 代表第一个资源目录。核对长度和指纹后列出全部候选，不以事件号直接猜文件。指纹用于定位，内容确认仍需逐字节比较。

[Arrival.hpp](../examples/Effects/Arrival.hpp) 提供单写入者的定长采集示例。在自己的事件入口记录角色、动作、相对毫秒、原始请求 effect、实际提交 submitted 和创建结果 created。verified 为 1 时 size 与 fnv 须来自已核实的 G1E 字节，使用十进制。要比较前后文件，可为同一请求分别记录替换前和创建后的样本并用 kind 区分。生产端停止后再向新建文件写 CSV，检查 lost 和 write 返回值。工具兼容旧 13 列记录，缺少的后两列留空。零事件标记行跳过。样例不安装全局监听，原生触发位置和归属判断由作者定位。

## 单事件封包和回退

```powershell
python tools/musubi.py pack work/arrival.g1e work/atlas.g1t work/new
./Build-NativeDll.ps1 -SourceDirectory (Resolve-Path examples/Effects).Path -BuildDirectory "$PWD/work/effects"
./work/effects/Release/ArrivalTest.exe
```

提供已适配图集槽号的 XF1G5200 与 GT1G0600，输出目录须不存在。生成单行三桶 EFFRESPK 和 36 字节出场配置。工具检查容器字段，不重写采样器，不保证任意素材可渲染。内置索引值只是占位。不要把占位值或本轮编号固化到 Mod。

示例测试使用模拟服务。实际插件在 start 合并登记两项。确认服务表版本、长度和指针后，在游戏线程调用 prepare。Pending 稍后重试，Ready 后由插件按场景加载包。只在本角色对应的触发处调用 select。卸载后查询为零时保留原事件，重载后再次查询。旧宿主缺少能力时跳过此功能。实机应另测原版对照、切出释放和切回重载。登记事件不会自动添加动作播放时点。
