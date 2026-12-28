# 从 Hello 开始开发 Musubi 插件

**目标**　在空目录里生成一个真正的 x64 插件 DLL，用离线宿主验证它，再让 Musubi 识别这个插件。最后用第二个插件练习声明依赖、提交任务和报告完成。

[项目源码](../examples/Hello/Hello.cpp) · [接入约定](SDK.md) · [API 查询](API.md) · [类型声明](TYPES.md)

## 1　先跑通原样例

准备 Windows x64、PowerShell 7、Visual Studio 2026 Community。安装“使用 C++ 的桌面开发”、MSVC x64、Windows SDK 和 Visual Studio CMake 工具。构建脚本通过 vswhere 定位 VS 18.x Community，使用子进程配置 x64 编译环境。机器上仅安装其他 VS 版本时，请先查看脚本的版本筛选条件。

克隆仓库或解压开发包。打开包含 sdk 和 examples 的根目录，执行

```powershell
pwsh -NoProfile -File .\examples\Hello\Build.ps1
```

这一步不需要游戏或 API DLL。脚本生成 Release 版 Hello.dll，运行 HelloTest.exe 加载它，最后整理出插件目录。预期输出节选如下。

```text
[Hello] Hello from Musubi
[Hello] Registry found Hello
PASS Hello DLL / ABI 1 / registry / fallback / invalid host
PASS package ...\build\package\mods\Hello
```

额外两次问候来自短宿主表和未知注册表版本的降级测试。测试程序分别模拟不同宿主，不表示真实游戏启动了三次插件。

|文件|在项目中的角色|
|---|---|
|[Hello.cpp](../examples/Hello/Hello.cpp)|实际插件，运行时只调用公开 SDK|
|[Hello.musubi.ini](../examples/Hello/Hello.musubi.ini)|Loader 发现包、定位 DLL 的依据|
|[HelloTest.cpp](../examples/Hello/HelloTest.cpp)|用 LoadLibraryExW 和 GetProcAddress 检查真实 DLL 的小宿主|
|[CMakeLists.txt](../examples/Hello/CMakeLists.txt)|两个目标的编译选项、头文件目录和测试命令|
|[sdk/Hybrid.h](../sdk/Hybrid.h)|入口和服务声明，保留 Hybrid 类型名以兼容 ABI 1|

## 2　从空目录建立自己的项目

如果只想修改现成工程，可直接读第 3 节。以下做法从一个新的 MyFirstMod 目录开始，只借用 SDK、工具和已经跑过的插件代码。示例保留注册表可选检测。请在仓库或开发包根目录执行一次，输出位于同级新目录。

```powershell
$ErrorActionPreference = 'Stop'
$src = '.\examples\Hello'
$dest = New-Item -ItemType Directory ..\MyFirstMod
Copy-Item ".\sdk", ".\Build-NativeDll.ps1", ".\examples\LICENSE" $dest -Recurse
(Get-Content "$src\Hello.cpp" -Raw).Replace('"Hello"', '"MyFirstMod"').Replace('Hello from Musubi', 'My first plugin').Replace('Registry found Hello', 'Registry found MyFirstMod') |
    Set-Content "$dest\MyFirstMod.cpp"
@'
[Mod]
Id=MyFirstMod
Version=1.0.0
Entry=MyFirstMod.dll
'@ | Set-Content "$dest\MyFirstMod.musubi.ini"
@'
cmake_minimum_required(VERSION 3.26)
project(MyFirstMod LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_MSVC_RUNTIME_LIBRARY MultiThreaded)
add_library(MyFirstMod SHARED MyFirstMod.cpp)
target_include_directories(MyFirstMod PRIVATE sdk)
target_compile_options(MyFirstMod PRIVATE /utf-8 /W4 /EHsc)
'@ | Set-Content "$dest\CMakeLists.txt"
$previous = $env:TrackFileAccess
try {
    $env:TrackFileAccess = 'false'
    & "$dest\Build-NativeDll.ps1" -SourceDirectory $dest.FullName -BuildDirectory "$dest\build"
} finally {
    $env:TrackFileAccess = $previous
}
$pkg = New-Item -ItemType Directory -Force "$dest\build\package\mods\MyFirstMod"
Copy-Item "$dest\build\Release\MyFirstMod.dll", "$dest\MyFirstMod.musubi.ini", "$dest\LICENSE" $pkg
```

此时得到一个没有私有框架依赖的项目。CMake 的 SHARED 目标产生 DLL，宿主把 API 函数指针传给插件，因此不需要链接 MusubiAPI.lib。以后改源代码时从 $previous 那行开始重跑到复制文件结束。HelloTest 内置了原插件名和日志断言；如果也要移植自测，须同步更改这些预期值。

## 3　清单和入口怎样配对

Loader 扫描游戏根目录下 mods 的一级子目录。可运行包只需以下文件和相应许可证。

```text
mods/
  Hello/
    Hello.musubi.ini
    Hello.dll
    LICENSE
```

文件夹决定清单名，Entry 决定同目录的 DLL 文件名，Id 决定登记身份。让三者使用相同词根能减少排错工作。新版插件显式写 Id 和三段数字 Version。插件版本、API 版本和 ABI 分别是 1.0.0、1.19.0 和 1，不要混用。

```ini
[Mod]
Id=Hello
Version=1.0.0
Entry=Hello.dll
```

宿主查找以下 C 导出。extern "C" 避免 C++ 名字修饰，静态对象使返回的描述符在查询函数退出后仍然有效。

```cpp
extern "C" __declspec(dllexport) const HybridPlugin* MusubiQueryV1() noexcept {
    static const HybridPlugin plugin{sizeof(HybridPlugin), HYBRID_ABI, id, nullptr, start};
    return &plugin;
}
```

五个字段依次是结构长度、ABI、唯一 ID、可空依赖列表和启动函数。使用头文件提供的 HYBRID_ABI 和默认结构对齐。不要在查询函数或 DllMain 中等待游戏数据、创建复杂工作线程或启动玩法。避免让异常越过 DLL 边界。

## 4　让插件真的完成启动

[Hello.cpp](../examples/Hello/Hello.cpp) 的 start 首先检查 host 非空、长度能覆盖 log、ABI 一致且 complete 有效。日志函数可以为空。然后按需使用注册表，最后执行

```cpp
host->complete(host->token, 1);
return 1;
```

返回值回答“是否接手初始化”，complete 回答“初始化结果如何”。同步完成时宿主先记下结果，等 start 返回 1 再推进。预期顺序如下。

```text
waiting Hello
starting Hello
Hello Hello from Musubi
Hello Registry found Hello
accepted Hello
ready Hello
```

|遇到的情况|处理方式|
|---|---|
|必要接口不可用，无法开始|直接返回 0，不调用 complete|
|同步准备成功|先 complete(token,1)，再返回 1|
|工作已提交|返回 1，工作结束后调用一次 complete(token,1 或 0)|
|启动时缺少可选注册表|跳过查询，继续主功能|

不要把启动函数里的局部变量地址交给异步任务。不要用 Sleep 或其他插件的名字推测启动顺序。若需要协作，声明真实依赖，或使用 registry->whenReady。

## 5　第一次服务调用

Hello 的 listed 函数演示查询插件自己。顺序是 **宿主 → 服务总表 → 注册表 → find**。每一级先判断指针和长度，后读目标成员。长度表达式由偏移量加该成员宽度组成。

```cpp
if (!r || r->size < offsetof(HybridRegistry, find) + sizeof(r->find)
    || r->version != 1 || !r->find)
    return false;
HybridModInfo info{};
info.size = sizeof(info);
return r->find(id, &info) != 0;
```

这里的 r 已经在上一步通过 services->registry 取得。find 成功时插件可能仍是 Starting。若要判断其他插件能否提供接口，另看 info.state 或等待 Ready。宿主借出的字符串不要释放。完整判断见 [注册表参考](API.md#hybridregistry)。

## 6　进阶练习：异步启动与依赖

[AsyncHello](../examples/AsyncHello/AsyncHello.cpp) 和 Hello 共用根目录的 sdk/，请保留工程的相对位置。

```powershell
pwsh -NoProfile -File .\examples\AsyncHello\Build.ps1
```

它的 [清单](../examples/AsyncHello/AsyncHello.musubi.ini) 声明了一个用于教学的硬依赖。真实项目只有确实依赖对方功能时才这样写。

```ini
[Depends]
Hello=>=1.0.0 <2.0.0
```

第一个等号是 INI 的键值分隔符，后面的两个条件必须同时满足。Hello=* 接受任何版本，包括未声明版本的插件。也可以在描述符中传以 nullptr 结尾的 ID 数组，两个来源会合并。缺失、版本不匹配、上游失败或强依赖环都会使相关插件 Blocked。

AsyncHello 检查任务表并把常驻 job 传给 runAsync。若提交失败，start 返回 0。提交成功时，宿主在 Accepted 后才安排工作线程。initialize 先检查取消状态，写入 Worker initialized，并用原 token 报告完成。返回 Stop 结束任务。只返回 Stop 不会令插件进入 Ready。

若功能可选，优先在缺少服务时降级。旧清单中可能出现 [After] 下的 Provider=Ready，它表示软等待。缺失、失败、成环或超时会继续，默认超时 8000 ms，[Mod] 的 AfterTimeoutMs 可设正整数。它不保证服务存在。新插件不要用 Order、EarlyOrder 或 Type。

## 7　部署、验证和排错

离线构建不写游戏目录。要在已安装 Musubi 的游戏验证，先退出游戏，检查没有同名目录和重复 ID，再手动复制 examples/Hello/build/package/mods/Hello 到游戏 mods 下。如果也要验证异步样例，同时复制 examples/AsyncHello/build/package/mods/AsyncHello。不要复制整个 build、HelloTest.exe 或 SDK。

在游戏根目录开 PowerShell，按同一 PID 对照状态和日志。

```powershell
$state = Get-Content .\MusubiStatus.json -Raw | ConvertFrom-Json
$state | Select-Object pid, updatedUtc, apiVersion
$state.mods | Where-Object id -in 'Hello','AsyncHello' |
    Format-Table id, version, state, readyMs, lastError
Get-Content .\MusubiLoader.log |
    Where-Object { $_ -match "^$($state.pid) " -and $_ -match 'Hello|dependency-|invalid-|failed' }
```

正常情况下，先看到 ready Hello，再看到 starting AsyncHello、accepted AsyncHello、Worker initialized 和 ready AsyncHello。dispatch-ended 只代表扫描和启动分派结束。检查状态文件更新时间与日志 begin，防止读到上次运行的结果。验证结束后退出游戏，只移走自己新增的示例目录。

|现象|先检查什么|
|---|---|
|没有 discovered|是否多套了一层目录、清单与目录同名、Entry 为同目录普通 DLL 文件|
|invalid-package 或 duplicate-or-unreadable|入口路径、扩展名、文件是否重复或不可读|
|registration-failed|DLL 为 x64、导出名正确、ABI 和结构长度匹配、ID 唯一且大小写一致|
|invalid-metadata|版本为三段整数、无重复字段、不含已拒绝的旧字段|
|blocked|搜索 dependency-unavailable 或 dependency-version-rejected，检查依赖环|
|停在 accepted|检查任务是否提交、是否有异常路径漏调 complete，以及是否在等待自身 Ready|
|有 ready 却没有预期事件|检查发布方、订阅方的状态，核对 topic、实际触发条件及 bytes|
|状态文件缺失|先看日志是否引导了 API，再检查根目录 MusubiAPI.ini 的 Snapshot 开关|

需要源码级调试时，用 VS 打开工程，给 MusubiQueryV1 和 start 下断点，以 HelloTest.exe 为调试目标，命令参数填写 Hello.dll 的绝对路径。Release 优化可能影响单步调试，可用构建脚本的 -Configuration Debug 构建，再配套使用 build/Debug 下的测试程序和 DLL。
