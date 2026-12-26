# Musubi

《仁王 2》Windows x64 原生 Mod 加载器、公共 API 与 C++ 插件 SDK。

| 组件 | 版本 | 职责 |
| --- | --- | --- |
| Loader · dinput8.dll | 2.0-alpha15.0 | 转发系统 DirectInput，发现插件清单并提交注册 |
| MusubiAPI.dll | 1.16.1 | 依赖解析、生命周期、任务调度、诊断与共享游戏接口 |
| [插件 SDK](sdk/Hybrid.h) | ABI 1 | 宿主、服务表和插件声明，保留 Hybrid 命名兼容性 |

本仓库从 Alpha 15.9.1 运行基线整理。15.9.2 是无尽深层的源码交接版本。游戏相关代码针对 Steam 1.28.8.0，其他可执行文件版本未经验证。

## 选择入口

- **插件作者**　从 [公开 SDK](sdk/) 和 [Hello 示例](examples/Hello/) 开始。它们使用 MIT，复制到独立项目时请一并保留 [MIT 声明](sdk/LICENSE)。
- **核心贡献者**　先读[贡献规范](CONTRIBUTING.md)。Loader 负责加载，公共 API 管理共享服务。专属玩法由各 Mod 独立维护。
- **玩家和整合包维护者**　请按[官方版本规范](RELEASES.md)核对发布来源、版本组合和文件摘要。仓库中的本地构建不会自动成为官方发行版。

## 构建与离线测试

使用 Windows x64、PowerShell 7、Visual Studio 2026 Community，安装 C++ 桌面开发、Windows SDK 和 Visual Studio 的 CMake 工具。在仓库根目录执行

~~~powershell
./Build.ps1
./Test.ps1
~~~

构建脚本通过 vswhere 定位 VS，在子进程初始化 MSVC x64 环境。产物位于 build/Release。构建与测试不需要游戏、原开发工作区或其他 Mod。测试使用模拟数据和独立目录，不会自动安装。

Test.ps1 运行原生规则、只读背包、数量订阅、定时器和窗口事件测试，再验证 DirectInput 转发、示例插件就绪和缺失 API 的处理。离线通过不代表游戏内所有功能已验证。

## 编写第一个插件

参考 [Hello.cpp](examples/Hello/Hello.cpp) 和 [Hello.musubi.ini](examples/Hello/Hello.musubi.ini)。用 C++20 x64 编译 DLL，添加 sdk 作为头文件目录，或链接 CMake 接口目标 MusubiSDK。插件通过宿主获得服务，无需链接 MusubiAPI.lib。

~~~text
nioh2.exe
dinput8.dll
MusubiAPI.dll
mods/
  Hello/
    Hello.musubi.ini
    Hello.dll
~~~

- 清单文件名为目录名加 .musubi.ini。Id 与插件声明一致，Entry 指定当前目录内的 DLL。
- 优先导出 MusubiQueryV1，Loader 也识别 HybridQueryV1。查询阶段返回长期有效的描述符。初始化放在 start 中。
- start 返回成功表示接受启动。同步和异步初始化都要用 complete 回报最终结果。只声明必要依赖，避免通过固定延时或目录顺序协调启动。
- 使用服务前检查 ABI、结构大小、服务版本及函数指针。事件参数只在回调期间借用。事件定义见 [HybridEventsV1.hpp](sdk/HybridEventsV1.hpp)。
- loader/SDK 是旧 Loader 内部使用的接口快照。开发新插件使用根目录 sdk，当前服务表为 184 字节。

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
