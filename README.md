# Musubi

《仁王 2》Windows x64 原生 Mod 加载器、公共 API 和 C++ 插件 SDK。

**2.6.5 开发者入口**　[从零编写插件](docs/TUTORIAL.md) · [接入规范](docs/SDK.md) · [API 参考](docs/API.md) · [类型与回调](docs/TYPES.md) · [接口索引 CSV](docs/API.csv)

dinput8.dll 使用独立的三段数字版本号。可在 DLL 文件属性或 MusubiLoader.log 的 `begin` 行查看。当前源码包含 MusubiAPI 2.6.5。目标游戏为 Steam 版 **1.28.08**，对应 nioh2.exe 的 ProductVersion 1.28.8.0。其他可执行文件版本未经验证。

| 组件 | 当前版本 | 用途 |
| --- | --- | --- |
| [Loader](loader/) · dinput8.dll | 2.1.0 | 转发 DirectInput，发现并登记插件 |
| [MusubiAPI.dll](api/) | 2.6.5 | 管理依赖、生命周期、任务、诊断与共享游戏服务 |
| [MusubiArchiveCleanup.exe](api/Cleanup.cpp) | 随 API 2.6.5 | 在游戏退出后清理本次动态归档链接，保留缓存 |
| [公开 SDK](sdk/Hybrid.h) | ABI 1 | 提供插件描述符、宿主和服务表，保留 Hybrid 类型名 |

## 安装或升级至 API 2.6.5

退出游戏后将同包的 `MusubiAPI.dll` 和 `MusubiArchiveCleanup.exe` 一起放到 `nioh2.exe` 旁。首次安装还需 `dinput8.dll`。使用动态归档时，宿主校验清理程序摘要并自动启动它。缺失或错配会导致动态归档挂载失败。回退时也要同时恢复这两个文件。加载器独立计版。

2.6.5 增加[缺失魂核占位](docs/MissingCores.md)。按声明启用，默认不添加占位。卸载功能插件前先备份存档并解除凭附，保留 API 和声明文件。

2.6 系列增加[公共数据库注册](docs/DATABASES.md)和[角色资源组](docs/ACTORGROUPS.md)，并隔离不同插件的注册失败。2.5.0 增加[大地图更新事件](docs/MAPUPDATE.md)。

2.4.0 支持[宿主新旧名称兼容](docs/API.md#hybridhostidentity)。旧插件无需重编，新插件可单独选择 MusubiAPI 名称。

2.3.0 新增[资源销毁共享服务](docs/API.md#hybridresourcedestroy)。按需安装单个入口，支持多个插件在原函数前后清理资源。需要插件主动接入。

2.2.1 修正宿主 Hook 归属误报，增加完整启动耗时和 ResourceDestroy 只读观测。见[诊断说明](docs/API.md#启动和入口诊断)。

2.2.0 新增[独立模型与贴图声明](docs/LOOSE.md)，支持 [流式归档合并](docs/ARCHIVES.md)，单项最大 384 MiB，所有插件对齐后的归档载荷合计最大 512 MiB。[SDK 离线工具](docs/TOOLS.md) 同步更新。插件 ABI 保持 1。使用可选能力前请检查服务表长度和函数指针。

### 2.1 插件如何升级

`NativeAdd` 的清单第三列保持 `-`，资源仍写入 20 号归档。已有插件若通过 `nativeKey` 加载原生模型和贴图，且不依赖归档行号，可逐项改用 `loose-model` 与 `loose-texture`。新插件直接声明 `LooseModel` 和 `LooseTexture`。全部资源都走散文件时不生成 20 号归档。既有 `Add`、`Override` 和特效包保持原来的声明。

## 其他兼容能力

- 1.17.0 扩展游戏设置查询，提供背景音乐音量、音效音量和手柄图标样式。
- 1.18.0 增加[共享手柄输入](docs/API.md#hybridgamepad)，多个插件可以按阶段处理同一次输入。
- 1.19.0 增加[快捷键注册](docs/API.md#hybridshortcuts)，支持组合键、按下、短按、长按、禁用和冲突检测。只有主动注册的动作参与管理。游戏原生拍照等自定义组合需手动避开。

插件 ABI 保持为 1。旧插件仍可使用原有接口。新插件可通过 `HybridGetShortcuts` 判断宿主是否支持快捷键服务。加载器版本保持不变。

## 编译第一个插件

准备 Windows x64、PowerShell 7 和 Visual Studio 2026 Community。安装“使用 C++ 的桌面开发”、Windows SDK 和 Visual Studio 的 CMake 工具。下列命令均在仓库根目录执行。

```powershell
./examples/Hello/Build.ps1
```

脚本编译 Hello.dll 并用独立宿主加载它。看到 `Registry found Hello` 和 `PASS Hello DLL` 表示注册表查询和自测成功。可部署目录为 `examples/Hello/build/package/mods/Hello/`。构建与测试无需游戏，不会自动部署。

| 示例 | 学习内容 | 运行条件 |
| --- | --- | --- |
| [Hello](examples/Hello/Hello.cpp) | 清单、查询入口、服务检测、同步完成 | 可用附带的 HelloTest 离线运行 |
| [Loose](examples/Loose/LoosePair.hpp) | 声明模型和外部贴图，查询两个本次启动有效的键 | 自备原生文件，见[散文件接入](docs/LOOSE.md) |
| [Effects](examples/Effects/Arrival.hpp) | 单事件注册、查询、回退和采集 | 使用模拟服务，见[离线工具](docs/TOOLS.md) |
| [AsyncHello](examples/AsyncHello/AsyncHello.cpp) | 版本依赖、线程池任务、异步完成 | 需要 Hello 1.x 先进入 Ready，详见[清单](examples/AsyncHello/AsyncHello.musubi.ini) |

```powershell
./examples/AsyncHello/Build.ps1
./Export-SDK.ps1
```

第二条命令可单独运行，生成 `build/Musubi-SDK-2.6.5.zip`。解压后打开 `docs/index.html` 离线阅读。包内有 SDK、教程、五个示例和构建工具，无需框架源码。示例共用根目录的 `sdk/`，请保留相对路径。[教程第二节](docs/TUTORIAL.md) 演示把必要文件复制到独立工程。

## 构建框架与验证依赖

```powershell
./Build.ps1
./Test.ps1
```

构建脚本通过 vswhere 定位 VS，在子进程初始化 MSVC x64，产物位于 `build/Release/`。测试覆盖原生规则、背包、定时器、窗口事件、DirectInput 转发和示例启动。两个示例会在隔离目录联合运行，并检查缺少 API、缺少 Hello 和 Hello 版本过低的情况。

核心贡献者请阅读[贡献规范](CONTRIBUTING.md)。开发插件使用根目录的 [sdk/](sdk/)，`loader/SDK/` 是加载器内部接口快照。插件只需导出 MusubiQueryV1，start 返回 1 后仍须调用 complete 报告最终结果。

## 玩家与整合包维护者

请先看[官方版本规范](RELEASES.md)，核对发布来源、版本组合与文件摘要。本地构建不自动成为官方发行版。

### nioh2Manager 挂载

加载器仍只枚举游戏目录下的 `mods/`。普通插件目录可与管理器挂载混用。例如，启用 Hello 时，管理器将 `mods/Hello` 作为目录联接（Junction）或目录符号链接指向同一游戏目录下的 `nioh2Manager/MOD/Hello`。取消挂载后，下次启动不会加载仓库里保留的 Hello。

`nioh2Manager`、`MOD` 和仓库内的同名插件目录都必须是普通目录。加载器核对链接目标与同名目录的卷序列号和文件 ID，匹配后从仓库目录读取 `Hello.musubi.ini` 和 `Entry` 指定的 DLL。清单和 DLL 仍须是普通文件，`Entry` 仅接受文件名。无法核对或指向其他目录的挂载会被跳过。

日志中的 `manager-link Hello` 表示挂载已通过发现检查，启动结果请查 `MusubiStatus.json`。回退到不支持挂载的旧版 Loader 前，请先退出游戏，在管理器中取消挂载，将需要的插件复制为 `mods/` 下的普通目录，再恢复备份的 `dinput8.dll`。

## 排查与回退

按进程号查看 MusubiLoader.log 中的发现、注册和启动记录，再检查 MusubiStatus.json 的状态和依赖。Ready 表示插件已报告就绪，实际效果还需在对应场景验证。

原生插件运行在游戏进程中，请仅使用可信来源。若游戏目录已有 dinput8.dll，先确认代理归属和兼容方式。部署前退出游戏并备份原文件，回退时恢复整套匹配文件。仓库不含游戏及其他 Mod。

## 许可与再分发

[授权索引](LICENSE)按文件划分。各组件使用下表对应的许可。

| 范围 | 许可 |
| --- | --- |
| loader/ 和 api/，含内部快照及目录内测试 | [MPL 2.0](LICENSES/MPL-2.0.txt) |
| sdk/、examples/、项目文档、根目录构建与测试脚本 | [MIT](LICENSES/MIT.txt) |
| vendor/minhook/ | [MinHook 与 HDE 原许可](vendor/minhook/LICENSE.txt) |

独立插件可以自行选择许可证。仅使用 MIT 公开头文件接入时，请保留 MIT 声明。若复制了核心代码，还需按对应文件的许可处理。

分发包含 MPL 代码的 DLL 时，请告知接收者如何及时取得该版本对应的 MPL 源码（包括实际修改），并保留适用许可及声明。可以随包附上对应源码压缩包，或提供可用的固定版本下载地址。仅在本地修改无需向项目提交 PR。详见 [MPL 第 3 节](https://www.mozilla.org/en-US/MPL/2.0/#responsibilities)和[第三方声明](THIRD_PARTY.md)。

本次分层授权从 bf19f2b 之后的许可变更提交开始。原提交中已按 MIT 授予的权利继续有效。
