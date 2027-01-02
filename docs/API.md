# Musubi API 参考 · 2.5.0

适用 Windows x64 · MusubiAPI 2.5.0 · ABI 1 · [对应 SDK](../sdk/Hybrid.h)。游戏版本按玩家界面写 1.28.08，旧头文件中的 1.28.8.0 对应 EXE ProductVersion。游戏专用能力在其他镜像或离线宿主可能不可用。

[从 Hello 开始](TUTORIAL.md) · [声明及布局](TYPES.md) · [全部函数 CSV](API.csv) · [事件和宿主入口](#contracts)

## 先看调用方向

- 插件向 Loader 导出 `extern "C" __declspec(dllexport) const HybridPlugin* MusubiQueryV1()`。返回稳定描述符，无法提供时返回 nullptr。历史 HybridQueryV1 仅供兼容。宿主调用 plugin->start，插件通过 host 访问服务。旧后端及规则三张表由适配器或插件实现，供框架回调。
- 接口索引列出 123 个函数指针成员，含插件 start、宿主函数、公共服务、20 个子服务和三张后端或规则表。成员声明直接来自头文件，别名形式可在 TYPES.md 搜索。表内字节数由 MSVC x64 实测 offsetof 加成员长度。优先检查宿主 abi=1，以及每张服务表 version=1。HybridNativeBackendV2 另有版本规则，nativeRoutes->backendVersion 在该表 size 至少 84 时读取。
- 访问 registry->find 需要按顺序检查 host 非空、size 至少 48、ABI 匹配、services 非空且 size 至少 64、服务版本、registry 非空且 size 至少 24、注册表版本及 find 指针。每一级都按本级的 size 判断。原始 SDK 中 static_assert 用于检查本地布局，不能替代运行时检查。

## 所有接口的共同约定

|项目|调用规则|
|---|---|
|所有者|token、owner 或 provider 传宿主发给本插件的 token。设有 live 检查的注册通常允许 Starting、Accepted、Ready，个别方法更严格，见各行。不要跨插件冒用。|
|返回值|描述为成功或拒绝的 uint32_t 默认 1 成功、0 失败。句柄 0 无效。计数、位掩码、原调用结果、枚举分别按各行解释。不要把枚举直接转 bool，若干成功值恰好是 0。|
|输出参数|带 size 的输出先清零并填 sizeof，按类型说明传有效可写内存。除明确的所需容量外，只在成功后读取。没有通用 GetLastError 约定。|
|线程|start 由推进状态的线程调用，不保证游戏主线程。普通查询同步返回，返回的状态可能立即过时。回调默认在事件来源线程同步执行，任务和总量采样使用线程池。没有通用主线程切换接口。|
|有效期|回调参数中的对象、原函数上下文、事件和负载只借到本次返回。异步保留数据请复制值，不能延长游戏指针的寿命。回调函数、插件提供的表与 context 由插件负责存活。没有撤销入口时按进程常驻处理。|
|回调安全|同一接口可能来自不同线程。共享数据自行同步。避免持锁进入可能回调自己的接口，不在热路径等待、做磁盘 I/O 或抛出异常。不要把失败状态当作 DLL 可卸载的证明。|
|诊断|日志用 UTF-8，路径和文本用宽字符。根目录 MusubiAPI.ini 的 [Diagnostics] 下 Debug 默认 0，Snapshot 默认 1。快照异步刷新，需和本次 PID 的 MusubiLoader.log 交叉核对。|

<a id="index"></a>

## 快速索引

|类型|用途|入口|最低外层长度|
|---|---|---|---:|
|[HybridPlugin](#hybridplugin)|插件描述符|`插件或适配器实现`|—|
|[HybridHost](#hybridhost)|宿主|`start(host)`|—|
|[HybridServices](#hybridservices)|公共服务|`host->services`|48|
|[HybridRegistry](#hybridregistry)|注册表|`services->registry`|64|
|[HybridLifecycle](#hybridlifecycle)|生命周期里程碑|`services->lifecycle`|72|
|[HybridGameSettings](#hybridgamesettings)|游戏选项|`services->settings`|80|
|[HybridTasks](#hybridtasks)|线程池任务|`services->tasks`|88|
|[HybridPaths](#hybridpaths)|路径|`services->paths`|96|
|[HybridDiagnostics](#hybriddiagnostics)|诊断|`services->diagnostics`|104|
|[HybridGuardians](#hybridguardians)|守护灵名册|`services->guardians`|112|
|[HybridHooks](#hybridhooks)|Hook 观测|`services->hooks`|120|
|[HybridTextLookup](#hybridtextlookup)|文本|`services->textLookup`|128|
|[HybridGameplay](#hybridgameplay)|游戏查询和物品规则|`services->gameplay`|136|
|[HybridInventory](#hybridinventory)|背包|`services->inventory`|144|
|[HybridNativeRoutes](#hybridnativeroutes)|原生通道|`services->nativeRoutes`|152|
|[HybridArchives](#hybridarchives)|资源包与首次归档|`services->archives`|160|
|[HybridPlayerInput](#hybridplayerinput)|玩家输入|`services->playerInput`|168|
|[HybridGroundContact](#hybridgroundcontact)|地面观测|`services->groundContact`|176|
|[HybridItemDefinitions](#hybriditemdefinitions)|物品定义副本|`services->itemDefinitions`|184|
|[HybridGamepad](#hybridgamepad)|共享手柄输入|`services->gamepad`|192|
|[HybridShortcuts](#hybridshortcuts)|手柄快捷键注册与改键|`services->shortcuts`|200|
|[HybridResourceDestroy](#hybridresourcedestroy)|资源销毁通知|`services->resourceDestroy`|208|
|[HybridMapUpdate](#hybridmapupdate)|大地图更新前后通知|`services->mapUpdate`|224|
|[HybridHostIdentity](#hybridhostidentity)|宿主身份兼容|`services->hostIdentity`|216|
|[HybridNativeBackend](#hybridnativebackend)|旧后端 V1|`插件或适配器实现`|—|
|[HybridNativeBackendV2](#hybridnativebackendv2)|旧后端 V2|`插件或适配器实现`|—|
|[HybridNativeRule](#hybridnativerule)|原生规则回调|`插件或适配器实现`|—|

[类型、枚举与回调声明](TYPES.md) · [事件、错误与宿主导出](#contracts) · [开发教程](TUTORIAL.md)

<a id="hybridplugin"></a>
## HybridPlugin · 插件描述符

插件实现，宿主调用。查询使用 C 导出，描述符及其指针指向的对象保持有效。size 填完整结构长度，abi 填 HYBRID_ABI，id 为非空唯一标识，dependencies 是以空指针结尾的 ID 数组或 nullptr。

实现依据　[Api.cpp](https://github.com/SandManRe/Musubi-Loader/blob/5b3dc812f52f4a6f670d9a9b054027b44f85b59d/api/Api.cpp)

|成员|当前表至少需要的字节数|声明与行为|
|---|---:|---|
|`start`|32|`uint32_t (*start)(const HybridHost*)`<br>宿主在依赖满足后传入 host，调用期间状态 Starting。无法接管就返回 0；返回 1 后还须完成一次 complete。不要等待其他插件启动。C++ 异常在此实现中按启动失败处理。|

[回到索引](#index)

<a id="hybridhost"></a>
## HybridHost · 宿主

启动入口收到的宿主表。宿主拥有表和 token，禁止修改、释放、跨插件借用。先验 abi 再依长度访问。earlyOrder 保留为零。

实现依据　[Api.cpp](https://github.com/SandManRe/Musubi-Loader/blob/5b3dc812f52f4a6f670d9a9b054027b44f85b59d/api/Api.cpp)

|成员|当前表至少需要的字节数|声明与行为|
|---|---:|---|
|`complete`|24|`void (*complete)(void*, uint32_t success)`<br>原样传 token。success 非零表示初始化完成，0 表示失败。Starting 时记录第一次报告，Accepted 时立即转换状态，可能同步触发依赖者。返回 void，勿重复报告。|
|`state`|32|`HybridState (*state)(const char* id)`<br>按区分大小写的插件 ID 查即时状态；不存在返回 Missing。仅传有效字符串，查询不等待。|
|`log`|40|`void (*log)(const char*, const char*)`<br>可选。传来源标签和单行消息，调用后无返回值。示例以自身 ID 为标签。优先用 diagnostics 记录结构化错误。|

[回到索引](#index)

<a id="hybridservices"></a>
## HybridServices · 公共服务

由 host->services 获取。token 表示调用者。subscribe、provide、claimHook 可在 start 登记。事件调用线程就是发送线程；收件人按当时的 Ready 列表快照选择。

实现依据　[Services.inc](https://github.com/SandManRe/Musubi-Loader/blob/5b3dc812f52f4a6f670d9a9b054027b44f85b59d/api/Services.inc)

|成员|当前表至少需要的字节数|声明与行为|
|---|---:|---|
|`subscribe`|16|`uint32_t (*subscribe)(void* token,const char* topic,HybridListener fn,void* context)`<br>订阅 topic。按 owner、topic、fn、context 去重，重复返回 0。只有 Ready 的订阅者收到事件，当前无通用退订，context 保留到退出。|
|`publish`|24|`uint32_t (*publish)(void* token,const char* topic,const void* data,uint32_t bytes)`<br>Ready 后同步广播。bytes 非零要求 data 非空，不能发布 hook/ 或 hybrid/ 前缀。递归深度已达 8 时拒绝。1 只说明分发获准，可能没有监听者。|
|`provide`|32|`uint32_t (*provide)(void* token,const char* name,uint32_t version,const void* table)`<br>按自身 ID、name、正整数 version 发布非空 table。精确键重复返回 0。宿主只保存指针，接口表和函数必须常驻。|
|`getInterface`|40|`const void* (*getInterface)(const char* provider,const char* name,uint32_t version)`<br>按提供者 ID、服务名和精确版本取借用表；提供者未 Ready、查无此版本或参数无效返回 nullptr。转换前双方须约定结构和版本。|
|`claimHook`|48|`uint32_t (*claimHook)(void* token,const char* point)`<br>按 point 独占登记；已被占用或为保留的 PlayerInput.v1 时返回 0。登记只声明逻辑所有权，不安装物理 Hook。|
|`dispatchHook`|56|`uint32_t (*dispatchHook)(void* token,const char* point,const void* data,uint32_t bytes)`<br>Ready 的占用方用无前缀 point 同步发送至 hook/ 加点名。负载约束同 publish，未持有则返回 0。|

[回到索引](#index)

<a id="hybridregistry"></a>
## HybridRegistry · 注册表

只读枚举。find 或 at 先清零输出并写 size。不要在 whenReady 内等待当前调用返回。

实现依据　[Registry.inc](https://github.com/SandManRe/Musubi-Loader/blob/5b3dc812f52f4a6f670d9a9b054027b44f85b59d/api/Registry.inc)

|成员|当前表至少需要的字节数|声明与行为|
|---|---:|---|
|`count`|16|`uint32_t (*count)()`<br>返回当前登记条目总数，含未 Ready 项。不能据此判断插件全部启动。|
|`find`|24|`uint32_t (*find)(const char* id,HybridModInfo* out)`<br>按 id 输出 HybridModInfo。先设置 out->size；未找到、空参数或短结构返回 0。id 和 version 是借用字符串，未声明版本时为空串。|
|`at`|32|`uint32_t (*at)(uint32_t index,HybridModInfo* out)`<br>按从 0 开始的索引查询，与 find 同样初始化 out。越界返回 0。枚举顺序不代表启动顺序。|
|`whenReady`|40|`uint32_t (*whenReady)(void* token,const char* id,HybridReadyCallback fn,void* context)`<br>双方都 Ready 后一次性 fn(context,id)，可能在注册返回前同步执行。目标缺失、失败、阻塞或重复注册返回 0。没有取消入口，context 保留至回调或退出。|

[回到索引](#index)

<a id="hybridlifecycle"></a>
## HybridLifecycle · 生命周期里程碑

按进程记录。回调可在触发里程碑或刷新通知的线程执行。单次交付不代表成功取得归档。

实现依据　[Lifecycle.inc](https://github.com/SandManRe/Musubi-Loader/blob/5b3dc812f52f4a6f670d9a9b054027b44f85b59d/api/Lifecycle.inc)

|成员|当前表至少需要的字节数|声明与行为|
|---|---:|---|
|`occurred`|16|`uint32_t (*occurred)(HybridMilestone event)`<br>检查进程内里程碑是否已发生。当前只支持 FirstArchiveDispatched，0 也可能表示不支持。|
|`listen`|24|`uint64_t (*listen)(void* token,HybridMilestone event,HybridMilestoneFn fn,void* context)`<br>接受启动后且事件已发生时一次性调用 fn(context,event)。晚注册可能同步收到。重复或无效返回 0；保留 context 至执行、成功取消或退出。|
|`cancel`|32|`uint32_t (*cancel)(void* token,uint64_t handle)`<br>用原 token 和 handle 撤销。1 保证从未开始且不会执行，0 包含已经分派、句柄无效或不属于自己，不能据此释放 context。|

[回到索引](#index)

<a id="hybridgamesettings"></a>
## HybridGameSettings · 游戏选项

即取即用，不缓存为永久配置。离线宿主或游戏数据未建立时要处理不可用值。

实现位于源码目录的 api/GameSettings.h。

|成员|当前表至少需要的字节数|声明与行为|
|---|---:|---|
|`button`|16|`uint32_t (*button)(HybridPadAction)`<br>传 Confirm、Cancel、Menu 或 View，返回当前 XInput 键位掩码，0 表示不可用。它不报告按下状态。|
|`voiceLevel`|24|`int32_t (*voiceLevel)()`<br>读取语音音量级别 0 至 10，-1 表示不可用。0 是有效静音设置。|
|`bgmLevel`|32|`int32_t (*bgmLevel)()`<br>背景音乐音量 0 至 10，0 静音，-1 不可用。|
|`seLevel`|40|`int32_t (*seLevel)()`<br>音效音量 0 至 10，0 静音，-1 不可用。|
|`controllerStyle`|48|`int32_t (*controllerStyle)()`<br>手柄提示图标风格。0 为 PlayStation，1 为 Xbox，-1 不可用。与设备类型、确认键映射独立。|

后三项从 MusubiAPI 1.17.0 起作为 v1 可选扩展提供。先确认 `services->size >= 80`，再检查设置表的版本、对应成员的最小长度和函数指针。旧版表长为 24 字节，继续使用已有功能。不要用新版结构体的总长度判断旧成员是否可用。

```cpp
const auto* s = services && services->size >= 80 ? services->settings : nullptr;
int se = s && s->version == 1 && s->size >= 40 && s->seLevel ? s->seLevel() : -1;
```

[回到索引](#index)

<a id="hybridtasks"></a>
## HybridTasks · 线程池任务

回调在线程池执行。ctx 仅在本次调用有效，data 由插件持有。Stop 完成，Continue 仅周期任务重排，Fail 或异常使任务失败。任务失败不会自动完成插件。

实现依据　[Tasks.inc](https://github.com/SandManRe/Musubi-Loader/blob/5b3dc812f52f4a6f670d9a9b054027b44f85b59d/api/Tasks.inc)

|成员|当前表至少需要的字节数|声明与行为|
|---|---:|---|
|`runAsync`|16|`HybridTaskHandle (*runAsync)(void* token,HybridTaskFn fn,void* data)`<br>投递一次 fn(ctx)。Starting 时提交的任务等接受启动后才调度。返回非零任务句柄，失败为 0。工作线程不保证游戏线程亲和性。|
|`runDelayed`|24|`HybridTaskHandle (*runDelayed)(void* token,uint32_t delayMs,HybridTaskFn fn,void* data)`<br>delayMs 毫秒后安排一次执行，允许 0。延迟是调度参数，不保证准点。返回句柄或 0。|
|`runPeriodic`|32|`HybridTaskHandle (*runPeriodic)(void* token,uint32_t intervalMs,HybridTaskFn fn,void* data)`<br>intervalMs 必须非零。第一次也等待一个间隔。返回 Continue 才在回调结束后重新计时，同一句柄不会并发执行。失败返回 0。|
|`cancel`|40|`HybridTaskState (*cancel)(void* token,HybridTaskHandle handle)`<br>非阻塞，返回 HybridTaskState。尚未运行可直接 Cancelled；Cancelling 时回调可能仍访问 data。非本人、无记录返回 Unknown，终态可直接返回。|
|`isCancelled`|48|`uint32_t (*isCancelled)(const HybridTaskContext* ctx)`<br>仅在当前 fn 内传原 ctx。任务不再 Running、ctx 为空或大小和版本不匹配时返回 1。长任务应主动检查并退出。|
|`getState`|56|`HybridTaskState (*getState)(void* token,HybridTaskHandle handle)`<br>查询自己的句柄。保留活动任务及每个所有者最近 256 条终态，过期或外部句柄返回 Unknown。|

[回到索引](#index)

<a id="hybridpaths"></a>
## HybridPaths · 路径

所有返回值都是只读、宿主持有的宽字符串。未解析路径返回 nullptr。不会替你创建目录。

实现依据　[Paths.inc](https://github.com/SandManRe/Musubi-Loader/blob/5b3dc812f52f4a6f670d9a9b054027b44f85b59d/api/Paths.inc)

|成员|当前表至少需要的字节数|声明与行为|
|---|---:|---|
|`gameDir`|16|`const wchar_t* (*gameDir)()`<br>返回宿主可执行文件所在目录。离线测试时是测试宿主目录。|
|`modsDir`|24|`const wchar_t* (*modsDir)()`<br>返回宿主的 mods 路径。返回路径不保证目录已创建。|
|`modDir`|32|`const wchar_t* (*modDir)(void* token)`<br>传自身 token，取当前包目录。无对应包记录时返回 nullptr。|
|`entryPath`|40|`const wchar_t* (*entryPath)(void* token)`<br>传自身 token，取入口文件路径。无法解析时返回 nullptr。|
|`manifestPath`|48|`const wchar_t* (*manifestPath)(void* token)`<br>传自身 token，取注册时记录的清单路径。直接注册未携带清单时可能为空。|
|`findModDir`|56|`const wchar_t* (*findModDir)(const char* id)`<br>按已登记 id 查包目录。无效或未知 ID 返回 nullptr，无需等待 Ready。|
|`documentsDir`|64|`const wchar_t* (*documentsDir)()`<br>取当前用户 Documents 下的 KoeiTecmo/NIOH2 路径。查询失败返回 nullptr，不保证目录存在。|

[回到索引](#index)

<a id="hybriddiagnostics"></a>
## HybridDiagnostics · 诊断

消息为以零结尾的有效 UTF-8，最多 511 字节。除 setStatus 外不能为空。诊断写入和插件状态独立。

实现依据　[Diagnostics.inc](https://github.com/SandManRe/Musubi-Loader/blob/5b3dc812f52f4a6f670d9a9b054027b44f85b59d/api/Diagnostics.inc)

|成员|当前表至少需要的字节数|声明与行为|
|---|---:|---|
|`info`|16|`uint32_t (*info)(void* token,const char* utf8)`<br>写 INFO。传 token 和非空 UTF-8 消息，校验或写入失败返回 0。|
|`warn`|24|`uint32_t (*warn)(void* token,const char* utf8)`<br>写 WARN，不改变生命周期状态。|
|`error`|32|`uint32_t (*error)(void* token,const char* utf8)`<br>写 ERROR，更新 lastError、errorMs 和默认错误码 0。不会替代 complete(token,0)。|
|`debug`|40|`uint32_t (*debug)(void* token,const char* utf8)`<br>写 DEBUG。未启用调试时返回 0，勿因此判插件失败。|
|`setStatus`|48|`uint32_t (*setStatus)(void* token,const char* utf8)`<br>更新快照的 status。空串可清除，内容相同不重复标脏。只报告状态，不负责进入 Ready。|
|`reportError`|56|`uint32_t (*reportError)(void* token,uint32_t code,const char* utf8)`<br>写 ERROR 并保存调用者指定的 code、错误消息和时刻。code 的业务含义由插件定义。|
|`getSnapshot`|64|`uint32_t (*getSnapshot)(const char* id,HybridDiagnosticSnapshot* out)`<br>按 id 复制即时诊断数据，先设 out->size。无记录或短结构返回 0。时间为自 API 引导以来的毫秒数，UINT64_MAX 表示未观察到。|

[回到索引](#index)

<a id="hybridguardians"></a>
## HybridGuardians · 守护灵名册

使用调用方数组。首次可传 nullptr、0、有效 count 和 revision。Updating 表示正在变化，稍后从头取，勿在同步回调忙等。

实现依据　[GuardianRoster.h](https://github.com/SandManRe/Musubi-Loader/blob/5b3dc812f52f4a6f670d9a9b054027b44f85b59d/api/GuardianRoster.h)

|成员|当前表至少需要的字节数|声明与行为|
|---|---:|---|
|`copyRoster`|16|`HybridRosterResult (*copyRoster)(HybridGuardianInfo* buffer,uint32_t capacity, uint32_t* count,uint64_t* revision)`<br>传记录容量、count 和 revision 输出指针。按所需条数分配后重试，容量不足不部分写。只在 Ready 时读取记录，revision 只在当前进程内比较。|

[回到索引](#index)

<a id="hybridhooks"></a>
## HybridHooks · Hook 观测

这是只读目录。不要将快照当作修改许可或持有锁。gameRva 相对游戏，moduleRva 相对识别出的模块，hops 是跟踪跳转次数。

实现依据　[HookQuery.inc](https://github.com/SandManRe/Musubi-Loader/blob/5b3dc812f52f4a6f670d9a9b054027b44f85b59d/api/HookQuery.inc)

|成员|当前表至少需要的字节数|声明与行为|
|---|---:|---|
|`count`|16|`uint32_t (*count)()`<br>内置可检查点数量，包含未安装的点。不是其他 Mod 所有私有 Hook 的枚举。|
|`at`|24|`const char* (*at)(uint32_t index)`<br>从 0 起取不可变的常驻点名，越界返回 nullptr。|
|`snapshot`|32|`uint32_t (*snapshot)(const char* point,HybridHookSnapshot* out)`<br>传点名和已设 size 的 out，返回 1 表示取得快照，仍须检查 state。Unknown、Unreadable 和 Unsupported 都不能判成原始入口。ownerId 是观察归属，claimedBy 是声明归属。|

[回到索引](#index)

<a id="hybridtextlookup"></a>
## HybridTextLookup · 文本

静态和动态规则按语言与文本 ID 独占，Ready 后参与同步查找。正文由宿主驻留，返回值不释放。当前最多 16384 条规则、累计 1048576 个宽字符含终止符。

实现依据　[TextRoute.inc](https://github.com/SandManRe/Musubi-Loader/blob/5b3dc812f52f4a6f670d9a9b054027b44f85b59d/api/TextRoute.inc)

|成员|当前表至少需要的字节数|声明与行为|
|---|---:|---|
|`attach`|16|`uint32_t (*attach)(void* provider)`<br>提供方专用。Ready 后以自己的 token 独占 TextLookup，已有提供者或声明冲突返回 0。普通文本消费者不调用。|
|`add`|24|`uint64_t (*add)(void* owner,uint32_t language,uint32_t textId,const wchar_t* value,HybridTextFilter filter,void* context)`<br>按 language 和 textId 注册静态宽字符串。value 会复制，最多 4096 个宽字符。filter 可空，返回非零才采用。与 addText 共用键，重复返回 0。context 由调用者保存。|
|`remove`|32|`uint32_t (*remove)(void* owner,uint64_t handle)`<br>用原 owner 和句柄移除静态或动态文本，等待正在使用的规则退出。不能在文本或物品分发中调用。0 表示未移除。|
|`dispatch`|40|`const wchar_t* (*dispatch)(void* provider,void* languageObject,uint32_t language,uint32_t textId,HybridTextOriginal original)`<br>提供者在查询现场传语言对象、语言号、文本 ID 和原函数。规则未命中时转 original。未授权或缺少原函数返回 nullptr。结果为借用字符串。|

[回到索引](#index)

<a id="hybridgameplay"></a>
## HybridGameplay · 游戏查询和物品规则

查询与规则可分开使用。规则从 Ready 起参与分发，文本和物品回调中不要递归移除规则。无名首个 void* 在注册及分发入口为 token，在回调中为 context。

实现依据　[Gameplay.inc](https://github.com/SandManRe/Musubi-Loader/blob/5b3dc812f52f4a6f670d9a9b054027b44f85b59d/api/Gameplay.inc)

|成员|当前表至少需要的字节数|声明与行为|
|---|---:|---|
|`guardian`|16|`HybridLookupResult (*guardian)(uint32_t id,HybridGuardianInfo* out,uint64_t* revision)`<br>按 id 查守护灵，out 和 revision 都要提供。返回 HybridLookupResult。仅 Ready 时使用 id、displayId、skillId、type。|
|`item`|24|`HybridLookupResult (*item)(uint32_t id,HybridItemInfo* out)`<br>按 id 读取物品分类，先设 HybridItemInfo.size。返回 Ready 才使用 id/category，表未建立为 NotReady，读取变化为 Updating。|
|`addText`|32|`uint64_t (*addText)(void*,uint32_t language,uint32_t id,HybridTextWriter,void*)`<br>依次传 token、语言、文本 ID、writer、context。writer 在查询线程向缓冲区写含终止符的字符串，当前容量 1024 个宽字符，返回 0 放弃。用 textLookup->remove 撤销。|
|`addUse`|40|`uint64_t (*addUse)(void*,uint32_t itemId,HybridUseBefore,HybridUseAfter,void*)`<br>依次传 token、itemId、before、after、context，两个回调至少有一个。每物品独占请求规则，重复返回 0。before 返回 Pass、Deny 或 Confirm；after 收到是否转发和结果。|
|`addRate`|48|`uint64_t (*addRate)(void*,uint32_t itemId,HybridRateRule,void*)`<br>依次传 token、itemId、规则、context。每物品独占速率规则。回调写 proposed 并返回非零，只有有限正数被采用，其他情况保留下游值。|
|`removeItem`|56|`uint32_t (*removeItem)(void*,uint64_t handle)`<br>按 token 和句柄移除请求或速率规则。等待在途调用，分发中、错所有者或无效句柄返回 0。文本改用 textLookup->remove。|
|`attach`|64|`uint32_t (*attach)(void*,HybridItemPoint)`<br>提供方专用。传 token 和 Request、Rate 或 Prompt。仅 Ready 可占一个点，重复或冲突返回 0。|
|`request`|72|`uint32_t (*request)(void*,const HybridItemUse*,HybridUseOriginal,void* originalContext)`<br>请求提供方同步传 token、use、original、originalContext。无规则转原调用，Deny 不转发，Confirm 在下游调用期间开放匹配确认。未授权、参数无效或拒绝均可返回 0。|
|`rate`|80|`float (*rate)(void*,const HybridItemUse*,float downstream)`<br>速率提供方传 token、use 和 downstream，返回最终速率。无有效替换时返回原输入。|
|`confirm`|88|`uint32_t (*confirm)(void*,uint64_t actor,uint32_t itemId)`<br>Prompt 提供方在同线程转发请求期间，以匹配的非零 actor 和 itemId 消费一次确认。返回 1 表示匹配并清除，未匹配为 0。|

[回到索引](#index)

<a id="hybridinventory"></a>
## HybridInventory · 背包

合法物品 ID 为 1 至 65534。非零注册句柄交给 remove。每种过滤阶段对同一物品独占，规则总上限 1024。写入回调同步执行，规则只在拥有者 Ready 后生效。

实现依据　[Inventory.inc](https://github.com/SandManRe/Musubi-Loader/blob/5b3dc812f52f4a6f670d9a9b054027b44f85b59d/api/Inventory.inc)、[InventoryTotals.inc](https://github.com/SandManRe/Musubi-Loader/blob/5b3dc812f52f4a6f670d9a9b054027b44f85b59d/api/InventoryTotals.inc)

|成员|当前表至少需要的字节数|声明与行为|
|---|---:|---|
|`enable`|16|`HybridInventoryResult (*enable)(void* token)`<br>写入过滤器或逐槽变化通知需要显式启用物理入口。先检查游戏版本及现场签名。返回 Ok 才表示已启用；Conflict 时停止，不要强占。单纯读取用 prepareReadOnly。|
|`getQuantity`|24|`HybridInventoryResult (*getQuantity)(uint32_t id,uint32_t* total)`<br>按物品 ID 汇总本地背包，total 为数量输出指针。先准备读取，只在 Ok 时使用。未建立本地背包返回 NotReady。|
|`getSlots`|32|`HybridInventoryResult (*getSlots)(uint32_t id,HybridInventorySlot* out,uint32_t capacity,uint32_t* count)`<br>id=0 枚举所有非空槽，其他值按物品筛选。先用 nullptr、0 和 count 查询条数，再按记录数分配；TooSmall 时按新 count 重试。|
|`onQuantityChange`|40|`uint64_t (*onQuantityChange)(void* token,uint32_t itemId,HybridInventoryFilter,void* context)`<br>按 token、itemId、filter、context 注册本地数量变化前过滤器。即将写入的值在 after 中。Protect 阻止本次写入，后续减少过滤器也不会执行。|
|`onConsume`|48|`uint64_t (*onConsume)(void* token,uint32_t itemId,HybridInventoryFilter,void* context)`<br>仅针对拟减少的本地数量，排在 Quantity 之后。不能推断减少原因。Protect 可中止写入。|
|`onSlotClear`|56|`uint64_t (*onSlotClear)(void* token,uint32_t itemId,HybridInventoryFilter,void* context)`<br>本地清槽前单独分发，不经过普通数量回调。Protect 阻止清除。|
|`onDetachedDecrease`|64|`uint64_t (*onDetachedDecrease)(void* token,uint32_t itemId,HybridInventoryFilter,void* context)`<br>非背包数量减少的独立路径，index 为 UINT32_MAX；不要据此操作本地槽。Protect 可阻止该写入。|
|`onInventoryChanged`|72|`uint64_t (*onInventoryChanged)(void* token,uint32_t itemId,HybridInventoryObserver,void* context)`<br>传 token、itemId、observer、context。写入后重新观测本地槽，确认变化才通知，不可否决。每个所有者与物品只能登记一次，当前每物品最多 16 个观察者。|
|`remove`|80|`uint32_t (*remove)(void* token,uint64_t handle)`<br>在回调之外用原 token 和句柄撤销过滤器或观察者。成功返回前等待在途调用。回调中、无效句柄或其他所有者返回 0。|
|`prepareReadOnly`|88|`HybridInventoryResult (*prepareReadOnly)(void* token)`<br>1.15.10 起。准备只读访问，不安装库存写入 Hook。返回 Ok 后仍可能暂时没有可读背包。Invalid 表示无效 token，Unsupported 表示当前镜像不支持。|
|`onTotalChanged`|96|`uint64_t (*onTotalChanged)(void*,uint32_t itemId,HybridTotalObserver,void* context)`<br>1.15.11 起。传 token、itemId、observer、context，自动准备只读访问。每个所有者与物品仅一次，首次有效采样建立基线，之后比较总量。定时线程约 250 ms 采样，可合并中间变化。通过 remove 撤销。|

[回到索引](#index)

<a id="hybridnativeroutes"></a>
## HybridNativeRoutes · 原生通道

游戏专用。同步回调不阻塞、不重入，快照当次有效；没有退订的观察者及 context 保留到退出。无名 void* 注册参数是 token。普通插件优先选择只读观察，不接管旧后端。

实现依据　[NativeRoutes.inc](https://github.com/SandManRe/Musubi-Loader/blob/5b3dc812f52f4a6f670d9a9b054027b44f85b59d/api/NativeRoutes.inc)、[NativeRules.inc](https://github.com/SandManRe/Musubi-Loader/blob/5b3dc812f52f4a6f670d9a9b054027b44f85b59d/api/NativeRules.inc)、[Motion.inc](https://github.com/SandManRe/Musubi-Loader/blob/5b3dc812f52f4a6f670d9a9b054027b44f85b59d/api/Motion.inc)、[Decision.inc](https://github.com/SandManRe/Musubi-Loader/blob/5b3dc812f52f4a6f670d9a9b054027b44f85b59d/api/Decision.inc)、[TraceApi.inc](https://github.com/SandManRe/Musubi-Loader/blob/5b3dc812f52f4a6f670d9a9b054027b44f85b59d/api/TraceApi.inc)、[WindowTick.inc](https://github.com/SandManRe/Musubi-Loader/blob/5b3dc812f52f4a6f670d9a9b054027b44f85b59d/api/WindowTick.inc)

|成员|当前表至少需要的字节数|声明与行为|
|---|---:|---|
|`channels`|16|`uint32_t (*channels)()`<br>读当前启用掩码，0 未激活，7 表示请求、速率和文本三条通道已激活。不含动作、窗口等独立观察点。|
|`select`|24|`uint32_t (*select)(const HybridItemUse*,HybridNativeHandler)`<br>在当前请求转发前传原 use 指针和 handler，选作本次下游。只允许当前线程同一请求选一次。已转发、指针不符或无请求返回 0。受保护的请求绕过替换。|
|`reserve`|32|`uint32_t (*reserve)(void* token)`<br>旧适配器在准备原回调前预留，普通消费者跳过。每个 token 仅一次，封闭预留、启动中、已激活或损坏时拒绝。|
|`release`|40|`uint32_t (*release)(void* token,const HybridNativeBackend* optionalBackend)`<br>持有方传原 token 和可空的 backend。nullptr 仅释放。非空时按版本和大小验证，非空回调与已有提供方冲突则整批拒绝。后端代码必须常驻。|
|`activate`|48|`uint32_t (*activate)()`<br>尝试激活三通道。0 等待，7 成功，UINT32_MAX 失败或冲突。通常由宿主负责，普通插件无需手动调用。|
|`onMotionRequest`|56|`uint32_t (*onMotionRequest)(void* token,HybridMotionObserver,void* context,uint32_t needsOriginalDuringStart)`<br>1.12.0 起。传 token、observer、context、needsOriginalDuringStart。最后一项仅 0 或 1，1 必须在 Starting 且封闭前登记。Ready 后同步接收转发前请求，动作 ID 不保证执行成功。重复注册失败。|
|`motionReady`|64|`uint32_t (*motionReady)(void* token)`<br>旧适配器用 token 查询动作链能否交接。1 同时封闭相关预留，0 未准备好或无效。普通观察者不要轮询它。|
|`bindMotion`|72|`uint32_t (*bindMotion)(void* token,HybridMotionOriginal fallback)`<br>旧适配器交回原调用 fallback。需要有效 token、已准备且未被占用，成功返回 1。失败不能假设已取得入口。|
|`prepare`|80|`uint32_t (*prepare)(void* token)`<br>1.15.2 起，最后一个持有方提交前检查。0 保留旧链稍后再试，1 可提交，UINT32_MAX 拒绝。backendVersion 是支持的后端版本，读取前单独检查长度。|
|`observeUse`|96|`uint32_t (*observeUse)(void*,HybridTraceObserver)`<br>1.15.5 起。Ready 后传 token 和 fn。同步观察 Begin、End、Rate；每个函数指针一次，共 8 个名额。无退订。读扩展状态前检查事件 size。|
|`observeDecision`|104|`uint32_t (*observeDecision)(void*,HybridDecisionObserver)`<br>1.15.7 起。Ready 后传 token 和 fn，要求三通道已激活且已有旧请求后端。首次安装需匹配现场，最多 8 个不同函数。只读，无权答复。|
|`currentUse`|112|`uint32_t (*currentUse)(HybridUseContext*)`<br>1.15.8 起。out 先设 size，仅当前线程下游请求期间返回 1 并填 item、sequence、actor，脱离上下文为 0。|
|`addRules`|120|`uint32_t (*addRules)(void* token,const HybridNativeRule*,uint32_t count)`<br>1.16.0 起。在 Starting 或 Accepted 成批传 1 至 1024 条规则。每条 size 必须精确匹配，key 非零且仅一个回调。同类同键独占，任一冲突整批失败。Ready 后生效。|
|`observeCommonWindow`|128|`uint32_t (*observeCommonWindow)(void* token,HybridWindowObserver,void* context)`<br>1.16.1 起。传 token、fn、context，首次订阅验证并安装公共窗口观察点。Ready 后在原调用前同步通知。重复、冲突或不支持返回 0，无退订。|

[回到索引](#index)

<a id="hybridarchives"></a>
## HybridArchives · 资源包与首次归档

[接入指南](ARCHIVES.md) · [结构定义](TYPES.md#hybridarchives)。服务表版本 1，先检查 HybridServices 长度至少 160。

|成员|当前表至少需要的字节数|行为|
|---|---:|---|
|reserve|16|旧版独占模式。初始 start 中预留，首个请求同步回调，由旧提供方接管路由。|
|state|24|按 token 读取 HybridArchiveState，登记成功后异步检查。|
|registerPackage|32|[散文件接入](LOOSE.md)要求 API 2.2.0 或更新版本。初始 start 提交一批 Add、NativeAdd、Override、LooseModel 或 LooseTexture。成功返回 1。与旧独占模式冲突。|
|resolve|40|Transferred 后按登记名称查询自己的归档条目。散文件返回 0。成功写入归档号和行号并返回 1。|
|copyResource|48|Armed 至 Transferred，按名称取得自己的校验后字节。空指针和零容量查询长度。失败返回零。|
|nativeKey|56|游戏线程按局部名查询自己的 NativeAdd、LooseModel 或 LooseTexture。仅 Ready 时可用，Pending 可稍后重试。|
|acquireEffect|64|获取本插件 Add 的 G1E 或 G1T 只读视图，预填 size。成功后持有租约。|
|releaseEffect|72|由原插件归还租约一次，之后停止使用视图。|
|parseEffect|80|Transferred 后在原生特效创建线程解析 G1E，返回借用对象或零。|
|registerEffect|88|游戏线程登记 NativeAdd 包和 Add 事件，先填 size，Ready 才使用返回值。|
|resolveEffect|96|按 pack 查询本次可用事件。零表示不可用，保留原事件。|

[回到索引](#index)

<a id="hybridplayerinput"></a>
## HybridPlayerInput · 玩家输入

普通消费者只订阅和激活。宿主执行更新，再发布本地输入快照。旧 wrapper 未调用 next 时由宿主补调用。

实现依据　[PlayerInput.inc](https://github.com/SandManRe/Musubi-Loader/blob/5b3dc812f52f4a6f670d9a9b054027b44f85b59d/api/PlayerInput.inc)

|成员|当前表至少需要的字节数|声明与行为|
|---|---:|---|
|`activate`|16|`HybridInputState (*activate)(void* token)`<br>订阅 hook/PlayerInput.v1 后从受管任务调用。Pending 时下个任务周期重试，Active 成功，Conflict、Unsupported、Failed 按失败处理。消费者不持有物理入口。|
|`reserve`|24|`uint32_t (*reserve)(void* token)`<br>旧包装器才需要，初始 Starting 时独占预留，已安装、重复或不在 Pending 返回 0。|
|`bind`|32|`uint32_t (*bind)(void* token,HybridInputUpdate wrapper,HybridInputUpdate* next)`<br>持有者提供 wrapper 和 next 输出指针，原始签名确认后绑定。成功时将 next 保存到常驻位置，但只可在对应 wrapper 调用中使用一次。|

[回到索引](#index)

<a id="hybridgroundcontact"></a>
## HybridGroundContact · 地面观测

现场只读样本。调用方保存副本，不包含可用于读写玩家的指针。

实现依据　[GroundContact.inc](https://github.com/SandManRe/Musubi-Loader/blob/5b3dc812f52f4a6f670d9a9b054027b44f85b59d/api/GroundContact.inc)

|成员|当前表至少需要的字节数|声明与行为|
|---|---:|---|
|`sampleLocal`|16|`uint32_t (*sampleLocal)(HybridGroundSample* out)`<br>实验接口。传已设 size 的 out，0 表示暂不可用。读取本地角色的状态、tick、原始单位高度差以及独立的 hasLastLand。AirborneCandidate 不代表跳跃、坠亡或需要干预。|

[回到索引](#index)

<a id="hybriditemdefinitions"></a>
## HybridItemDefinitions · 物品定义副本

由调用方管理输入和输出，接口不会寻找或写回游戏数据。先按表的 rowBytes 检查，当前行长 416 字节。

实现依据　[ItemDefinition.inc](https://github.com/SandManRe/Musubi-Loader/blob/5b3dc812f52f4a6f670d9a9b054027b44f85b59d/api/ItemDefinition.inc)

|成员|当前表至少需要的字节数|声明与行为|
|---|---:|---|
|`inspect`|24|`HybridLookupResult (*inspect)(const void* row,uint32_t bytes,HybridItemTraits* out)`<br>传调用者持有的完整定义行、字节数与已设 size 的 out。返回 Ready 时读取分类、使用类型和 noConsumeOnUse。ID 为 0 或大于等于 65535 时为 InvalidData。|
|`copyWithNoConsumeOnUse`|32|`HybridLookupResult (*copyWithNoConsumeOnUse)(const void* row,uint32_t bytes,uint32_t enabled,void* dest,uint32_t capacity)`<br>复制到调用者独立缓冲区，仅按 enabled=0 或 1 修改使用分支标志。bytes 必须等于 rowBytes，capacity 按字节且足够，源与目标不可重叠。返回 Ready 才可使用。|
|`copyAsKeyItem`|40|`HybridLookupResult (*copyAsKeyItem)(const void* row,uint32_t bytes,void* dest,uint32_t capacity)`<br>1.15.10 起。以同样的长度与不重叠要求复制，设置分类为 HybridKeyItemCategory 即 3。只变更副本，不保证菜单、转移或丢弃权限。|

[回到索引](#index)

<a id="hybridnativebackend"></a>
## HybridNativeBackend · 旧后端 V1

旧适配器交给 release 的表。size 与 version 缺一不可。V1 回调可空，空即不提供该通道。宿主调用时原样转交现场参数。

实现依据　[NativeRoutes.inc](https://github.com/SandManRe/Musubi-Loader/blob/5b3dc812f52f4a6f670d9a9b054027b44f85b59d/api/NativeRoutes.inc)

|成员|当前表至少需要的字节数|声明与行为|
|---|---:|---|
|`request`|16|`uint8_t (*request)(void*,uint32_t,int32_t,uint32_t,uint8_t)`<br>旧请求下游。依次接收动作对象、物品 ID、有符号槽号、数量和标志，返回原请求结果字节。受保护请求走此通道。|
|`rate`|24|`float (*rate)(void*)`<br>传入现场动作对象，返回下游速率。结果可能已经调整，不能假定是原始倍率。|
|`text`|32|`const wchar_t* (*text)(void* languageObject,uint32_t textId)`<br>按语言对象和文本 ID 返回借用宽字符串。无旧后端时宿主改用游戏原查询。|

[回到索引](#index)

<a id="hybridnativebackendv2"></a>
## HybridNativeBackendV2 · 旧后端 V2

以 head 为首字段，head.version=2，head.size 填整个扩展长度。要求 request、rate、protects、factor、sample 都有效。激活后策略保持到退出。

实现依据　[NativeRoutes.inc](https://github.com/SandManRe/Musubi-Loader/blob/5b3dc812f52f4a6f670d9a9b054027b44f85b59d/api/NativeRoutes.inc)

|成员|当前表至少需要的字节数|声明与行为|
|---|---:|---|
|`protects`|40|`uint32_t (*protects)(uint32_t)`<br>按物品 ID 返回非零表示受保护，正常替换链不能替换其下游。若拒绝规则已阻断则不再转发。|
|`factor`|48|`uint32_t (*factor)(const HybridItemUse*)`<br>受保护速率策略。0 使用旧后端，UINT32_MAX 只读原值，1 至 4 对有效原值缩放一次。不要返回其他值。|
|`sample`|56|`void (*sample)(const HybridItemUse*,float,float)`<br>缩放分支记录 use、原始值和输出值，只观察，不返回决策。|

[回到索引](#index)

<a id="hybridnativerule"></a>
## HybridNativeRule · 原生规则回调

供 addRules 提交，key 分别是物品 ID、文本键或动作 ID。只设置一个回调。回调模块和返回文本须常驻。

实现依据　[NativeRules.inc](https://github.com/SandManRe/Musubi-Loader/blob/5b3dc812f52f4a6f670d9a9b054027b44f85b59d/api/NativeRules.inc)

|成员|当前表至少需要的字节数|声明与行为|
|---|---:|---|
|`denyRequest`|16|`uint32_t (*denyRequest)(uint32_t item)`<br>物品 ID 命中后返回非零拒绝，0 放行。当前实现遇到回调异常或递归保护时拒绝。|
|`fallbackText`|24|`const wchar_t* (*fallbackText)(uint32_t key)`<br>按键返回常驻宽文本。nullptr 表示继续下游，空字符串表示显示为空。异常按未命中处理。|
|`selectMotion`|32|`uint32_t (*selectMotion)(uint64_t actor,uint32_t requested)`<br>按不透明 actor 和请求动作 ID 返回替换动作 ID。返回 0、无法取得 actor 或异常时保留原动作。|

[回到索引](#index)

<a id="contracts"></a>
## 事件、错误与宿主导出

### 事件负载

在使用事件常量时包含 `HybridEventsV1.hpp`。订阅参数为完整 topic；声明和分发 Hook 时用不带 hook/ 的点名。listener 依次收到 context、sender、topic、data 和 bytes，无返回值。先检查 data 与 bytes，再复制到局部结构。不要保留局部指针。

|topic|生产者、负载和时机|
|---|---|
|hybrid/state|宿主在其他插件进入 Ready、Failed 或 Blocked 时通知当时已 Ready 的订阅者。sender 为状态变化的插件 ID，data 指向 HybridState。不补发旧状态，首次查询用 registry。|
|hook/PlayerInput.v1|hybrid14::inputTopic，点名 inputPoint。旧订阅以 HybridAPI 为 sender，HybridHostIdentity 订阅以 MusubiAPI 为 sender，在更新后发出 24 字节 hybrid14::PlayerInput。tick 是时间标记，trigger 和 held 是本地触发与保持掩码，不能直接当作 XInput 按钮枚举。|
|hook/PickupDecision.v1|hybrid14::pickupTopic，点名 pickupPoint。由拾取模块发送 24 字节 hybrid14::PickupDecision。仅在 flags 中对应 Kind=1、Item=2、Rarity=4 位有效时使用 kind、item、rarity。观察决策不代表实际入包，不能否决。|

### 读懂返回值和结构

- HybridState 的 Missing 表示未登记，Waiting 等待条件，Starting 正在执行 start，Accepted 已接手，Ready 已完成，Failed 初始化失败，Blocked 未能满足依赖。Ready 不保证某项游戏操作成功。状态通知和依赖推进可能重入。
- HybridRosterResult、HybridLookupResult 和 HybridInventoryResult 中，Ready 或 Ok 表示对应操作成功，NotReady 表示尚未准备，Updating 表示快照不稳定，NotFound 表示找不到该 ID。BufferTooSmall 或 TooSmall 需要扩容。InvalidArgument 或 Invalid 先查参数和 token，InvalidData 不应继续消费。Unsupported 需降级，Conflict 不得强占。不同枚举仅含适用子集。
- HybridHookState 中 Original 表示采样符合预期，External 表示检测到外部路径；Unknown、Unreadable 和 Unsupported 都不代表空闲。当前目录含 TextLookup、GuardianLookup、AnimationStep、ItemUseRate、ItemLookup、ItemUseRequest、InventoryQuantity、InventoryClear、MotionSelector、PlayerInput.v1、ItemUseAnswer、CommonWindowTick、ResourceDestroy、MapUpdate。用 count 和 at 枚举，不固定索引。
- HybridInventoryEvent.before 是旧槽，after 在过滤阶段为候选值，在 Changed 为重新读取的值。HybridInventoryTotal.delta 是 after 减 before，tick 为采样时刻。快照缺口或背包切换可能引起重新建基线，不能据总量推断单次消耗。
- HybridItemUse.actor、HybridMotionRequest.actor 和 motion 是不透明身份。slot 表示槽号，quantity 表示数量，actionId 可能未知。请求被转发与游戏接受是两层结果。HybridUseAfter 的 forwarded 记录前者，result 是该次返回值。
- HybridUseTrace.phase 为 Begin、End 或 Rate。path 是 None、Original、Legacy 或 Provider。inputRate 可能已修改。Begin/End 且 size 至少 88 才可按 HybridRequestTrace 读取尾部；state.valid 的位 1 表示 item、slot、ready 可读，位 2 表示 action 可读。不要将请求 ID 当成动作完成证明。
- HybridDecisionEvent 在旅行答复前借用。source 为 0 未知、1 后端、2 游戏。callerRva 相对该来源模块，sequence 为 0 表示不在本线程已观察请求内。valid 有效才读 pending 与 item。choice 是原始答复值。HybridUseContext 仅描述当前线程下游请求。
- HybridTaskContext.data 来自提交者；handle 区分任务。Scheduled 等待执行，Running 执行中，Cancelling 正在取消，Completed、Failed、Cancelled 为终态。Unknown 不能用来证明任务已安全结束。

### 框架引导边界

以下是 Loader 使用的四个 C 导出，普通插件无需链接或调用。调用顺序为引导、登记、运行。签名中的类型别名见 [TYPES.md](TYPES.md)。

|宿主导出|契约|
|---|---|
|`uint32_t MusubiBootV1(uint32_t abi, HybridLog log)`|仅初始化一次。ABI 不符、空日志函数或重复引导返回 0。日志函数需常驻。|
|`uint32_t MusubiRegisterV1(HybridQuery query)`|无清单登记。查询返回的描述符必须有效。没有清单时包路径和版本可能为空。|
|`uint32_t MusubiRegisterModV1(HybridQuery query, const wchar_t* file)`|file 是清单路径。校验描述符、ABI、唯一 ID 与元数据；注册成功返回 1。未引导、运行后、重复或无效时返回 0。|
|`void MusubiRunV1()`|首次有效调用检测依赖环并推进启动，随后准备游戏服务。无返回值，不等待所有异步插件 Ready。|

宿主查询使用 HybridQuery。HybridBoot、HybridRegister、HybridRegisterPackage、HybridRun 分别是上述导出对应的函数指针类型。普通插件只实现查询入口和描述符里的 start。

<a id="hybridgamepad"></a>
### HybridGamepad

MusubiAPI 1.18.0 起提供可选的 XInput 处理服务。已有的 PlayerInput 事件保持原有时序。新服务仅在首次有效注册时安装，处理游戏主程序对 xinput1_4 的 XInputGetState 调用。插件自行轮询时读取未经过该服务处理的输入。

注册前检查 host 长度至少 48、services 版本 1 且长度至少 192。gamepad 版本应为 1，长度至少 16，bind 非空。传入插件 token、阶段、回调和上下文。成功返回 1。同一插件在同一阶段只能注册一个回调，重复注册相同参数视为成功。最多 32 个注册，按阶段执行，同阶段按注册顺序执行。回调和上下文必须在进程内常驻。仅 Ready 插件参与。

1. Capture 查询输入占用。返回 0 放行，1 取消手势但允许游戏接收按键，2 取消手势并让游戏收到中立状态。多个结果取最大值，状态修改丢弃。
2. Capture 结束后，宿主先匹配已注册的快捷键，再调用 Gesture 回调。已消费的触发键不会传给后续回调。Gesture 可自行处理短按和长按。取消或断连时 cancelled 为 1，插件应清空手势状态，此时修改被丢弃。正常时可修改按键与包号，返回 XInput 结果码。
3. Output 最后处理改键、屏蔽与注入，返回 XInput 结果码。完全屏蔽时不调用。

回调运行在读取手柄的线程中，应快速返回，禁止保存帧指针。不能在回调里执行耗时操作。优先在游戏线程再次核对角色、前台、场景和可用性。缺少该服务的旧 API 仍能使用插件原有的兼容路径，但独立接管相同手柄入口的旧插件可能彼此影响。

<a id="hybridshortcuts"></a>
### HybridShortcuts

从 1.19.0 开始提供。ABI 1 不变。[类型定义](TYPES.md#hybridshortcuts)中的 HybridGetShortcuts 先检查服务表长度和版本。旧宿主返回空指针，插件可以继续走 1.18 的 HybridGamepad 或自己的旧输入路径。注册成功后应关闭同一动作的旧监听。

```cpp
// 在初始化期间注册一次。示例只允许第一个手柄，实际插件还应检查游戏场景。
auto keys=HybridGetShortcuts(host->services);
HybridShortcut def{sizeof def,0,0,HybridPadAction::View,HybridShortcutKind::Tap,
    350,1,"ReturnToShrine",[](void*,uint32_t i)->uint64_t{return i==0?1:0;},nullptr};
auto handle=keys?keys->add(host->token,&def):0;
// 保存 keys 和 handle，在插件自己的更新回调中领取，执行前复核场景。
// if(handle && keys->take(host->token,handle,0,1)) { ... }
```

- add 返回非零句柄。最多注册 32 个动作。id 在本插件内唯一，使用 1–47 个 ASCII 字母、数字、下划线或连字符。插件 Ready 后才参与匹配。scope 在输入线程执行，须快速返回，context 在注册后保持有效。返回 0 暂停，非零值标识场景。换角色、切场景时应变更该值。
- modifiers 使用 XInput 位，加 LT 0x10000 和 RT 0x20000，扳机阈值为 30。trigger 选择一个物理位并将 logical 置零，或 trigger 置零并指定逻辑按钮。Press 阈值为 0，Tap 和 Hold 使用 50–10000 毫秒。完全匹配才触发，多按其他键取消。consume 为 1 时只屏蔽触发键。手动改键按 Menu/View、面键、方向键、其余键的顺序确定触发键，同组取最低位。
- take 仅限注册者，手柄索引为 0–3。每个动作每个手柄暂存一次事件，最长 500 毫秒。捕获输入、断开、场景变化会取消待领取事件。
- count 和 get 枚举就绪动作，索引从 0 开始。先填 info.size。设置界面使用自己的有效 token 调用 set，允许跨插件调整已注册动作。Physical 传非零掩码，Default 和 Disabled 传 0。成功后按插件和动作 ID 保存到游戏根目录 MusubiHotkeys.ini 的 Gamepad 节。恢复默认删除对应项。
- 完全相同的组合返回 Conflict，写入失败返回 Storage，均保留旧设置。映射变更引起冲突时双方暂停，info.conflict 给出另一方句柄。服务不识别原版拍照、旧插件私有监听或组合的子集冲突。

<a id="hybridresourcedestroy"></a>
## HybridResourceDestroy · 资源销毁通知

2.3.0 起用 `HybridGetResourceDestroy(host->services)` 取得可选的 v1 服务。需要 ABI 1、服务表至少 208 字节和完整的 32 字节子表。旧版没有这个字段。见[类型和回调](TYPES.md#hybridresourcedestroy)。

|函数|最小字节数|说明|
|---|---|---|
|available()|16|返回 1 表示此刻入口原始且无其他登记，或由该服务持有。不会安装或预留。|
|subscribe(token, order, before, after, context)|24|Starting、Accepted、Ready 可登记。每插件一组，最多 32 组。成功返回 1，即时生效。初始化上下文后、发布资源前登记。before 必填，after 可空。|
|unsubscribe(token)|32|先撤回插件发布的数据，再取消。停止接收新调用，返回 1 后才可释放上下文。有效订阅返回 0 表示仍在回调中，稍后在回调外重试。无效 token 或不存在的订阅也返回 0。|

- 首次订阅校验 Steam 1.28.08 的 0x8BDC40。遇到未知或外部 Hook 时拒绝，禁止再走私有安装路径。最后一个订阅退出后保留宿主入口到进程结束。插件变为 Failed 时不会自动取消，防止已发布数据失去清理机会。回调代码与上下文必须保持有效。
- 在销毁线程同步调用 before(context, resource, flags)，按 order 从小到大执行，同值不保证次序。resource 仅在 before 内借用，flags 为完整 32 位。返回值只传给本次配对的 after(context, state)。每次调用独立记录状态，支持嵌套和并发。回调应自行过滤无关资源，不得保留或释放对象、调用原函数或抛异常。
- 宿主原样转发一次原函数，按逆序调用已完成 before 的 after。此时对象可能已释放。回调期间不持有订阅锁。不要在回调里等待本次订阅退出。
- 该入口覆盖多种文件资源。操作同一数据表的插件要自行协调发布顺序和所有权，后发布者应先撤销。共享入口不会合并物品表。

<a id="hybridhostidentity"></a>
## HybridHostIdentity · 宿主身份兼容

2.4.0 起用 `HybridGetHostIdentity(host->services)` 获取可选 v1 服务。要求 ABI 1、服务表至少 216 字节、完整的 24 字节子表及两个函数指针。旧宿主返回空指针。见[类型和回调](TYPES.md#hybridhostidentity)。

|函数|最小字节数|行为|
|---|---|---|
|subscribePlayerInput(token, fn, context)|16|订阅保留的 hook/PlayerInput.v1 主题。sender 为 MusubiAPI，事件时序和 24 字节载荷不变。旧 subscribe 仍给出 HybridAPI。两种方式共享去重，同一 token、fn 和 context 的重复登记返回 0，首次登记决定名称。|
|hostHookSnapshot(point, out)|24|调用方设置 out->size。仅当本次采样的跳转落在宿主映像且登记对象确属宿主时返回 1，返回副本中 ownerId 和 claimedBy 均为 MusubiAPI。失败返回 0，不能使用输出或改用名称猜测。普通 hooks->snapshot 和状态 JSON 保留原始登记名。|

输入订阅只选一种方式。仅在服务缺失时走旧接口，已提供的服务返回失败时直接处理失败。

```cpp
auto s = host->services;
auto identity = HybridGetHostIdentity(s);
if (identity) return identity->subscribePlayerInput(host->token, onInput, nullptr);
return s->subscribe && s->subscribe(host->token, hybrid14::inputTopic, onInput, nullptr);
```

`MusubiIsHostName` 仅精确识别 HybridAPI 和 MusubiAPI。只在已核实来源的宿主字段中使用。接收输入时检查保留主题、指针和载荷大小。校验 Hook 时仍需核对入口 RVA、状态、模块和 ownerId。插件 ID、依赖关系和接口提供方均按原名匹配，不能用名字判断普通插件是否可信。

## 启动和入口诊断

2.2.1 扩充 MusubiStatus.json，保留 schema 1 和 ABI 1 的公开快照布局。时间戳均为自宿主启动以来的毫秒数。

- mods[].startupDurationMs 仍等于 acceptedMs 减 startMs。未进入 Accepted 时为 null。
- failedMs 记录进入 Failed 的时刻。totalStartupMs 从 Starting 计到 Ready 或 Failed，包含异步等待。尚未结束、未进入 Starting 或被阻止时为 null。0 表示在同一计时刻度内完成。
- hooks[].ownerId 是观测归属，claimedBy 是同名入口的逻辑登记者。仅在确认跳转落入宿主自身映像且登记对象属于宿主时，MusubiAPI 和 HybridAPI 才视作同一宿主。claimMismatch 在双方可识别且归属不同时为 true，同一方为 false，缺任一方为 null。保留原名以兼容已有插件。
- ResourceDestroy 只读检查 Steam 1.28.08 的 nioh2.exe + 0x8BDC40 入口前 16 字节。查询本身不安装 Hook。2.3.0 起首次订阅共享服务时由宿主登记并安装。未按此名登记的插件可能留下空的 claimedBy。
- targetModule 和 gameRva 表示目标，module 和 moduleRva 表示可解析的跳转目标。JSON 的 RVA 用十进制。observationReason 在原始入口时为 null，其余取值为 external-entry（跳到已识别模块且归属已知）、unresolved-owner（已知模块但归属未知）、unknown-entry（无法解析）、unreadable（读取失败）、unsupported-build（无法确认游戏版本）。
- 入口采样反映当前状态，不能还原插件校验失败瞬间的归属。失败原因仍需核对插件的 lastError 和日志。仅凭 external 或登记缺失无法判定冲突。

<a id="hybridmapupdate"></a>
## HybridMapUpdate · 大地图更新通知

2.5.0 起用 HybridGetMapUpdate 获取可选 v1 服务。宿主表至少 224 字节。[类型定义](TYPES.md#hybridmapupdate) · [接入与联测](MAPUPDATE.md)

|成员|长度|说明|
|---|---|---|
|available|16|当前可用返回 1，不安装、不保留名额|
|subscribe|24|传 token、顺序、前后回调和上下文。至少一个回调有效，成功返回 1。只分发给 Ready 插件|
|unsubscribe|32|传 token，退订完成返回 1。在途调用结束前保留上下文，稍后重试|
