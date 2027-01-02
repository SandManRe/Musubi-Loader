# HybridArchives 接入指南

适用 MusubiAPI 2.5.0，Windows x64，ABI 1。此页描述当前接口。NativeAdd 已在模型、贴图和单事件特效包上实测。能力以服务表长度和函数指针为准。见 [离线工具](TOOLS.md)。

新模型或外部贴图可直接使用[散文件](LOOSE.md)。本页的 NativeAdd 示例沿用归档方式。

## 选择操作

| 场景 | 操作 | 作者负责 |
|---|---|---|
| 独立模型或贴图 | LooseModel 或 LooseTexture | 准备游戏原生文件，查询局部键并在目标对象处绑定 |
| 添加独立 UI 头像 | Add | 取唯一的完整名称、提供文件，处理游戏内绑定 |
| 需要原生查询键的模型或贴图 | NativeAdd | 提供局部名称与文件，在游戏线程查询键并绑定对象 |
| 替换原版动作 | Override | 查明原版名称、归档号和条目，确认原始内容并制作兼容数据 |
| 获取条目位置 | resolve | 只在本次启动使用结果 |
| 给需要原始字节的加载器提供数据 | copyResource | 提供缓冲区，控制其有效期 |

Add 和 Override 使用完整名称，如 `ExampleMod/UI/Portrait`。当前服务将 ASCII 字母转成大写并在游戏内部补前导斜杠。建议每个名字以插件 ID 开头。作者不用指定新归档号、条目或缓存目录。对名为 Add 的新增条目，baseArchive 和 baseIndex 均填零。不要把 resolve 返回的行号当作资源数字键或写入存档。

## 文件布局

在插件清单同目录下放置 resources 文件夹。下面是 `resources/archives.tsv` 的一行，列间用制表符分隔，文件使用不带 BOM 的 UTF-8，不写标题、注释和空行。

```text
ExampleMod/UI/Portrait	portrait.kslt	-
```

第一列是与代码声明相同的资源名，最长 240 个 ASCII 字符，按斜杠分段，每段用字母、数字、下划线、连字符和非开头的点号。第二列是 resources 直属文件的文件名，限 128 个 ASCII 字符，禁止路径、空格和重解析点。第三列 Add 和传统 NativeAdd 填减号，Override 填原版未压缩条目载荷的 SHA-256。声明中的 sha256 始终是新文件内容的 SHA-256，使用 64 个十六进制字符。更新文件要同步更新声明。单项至多 384 MiB，所有插件的归档条目每项向上对齐到 2048 字节后合计至多 512 MiB。K300 目录另计，最多 2 MiB。当前基线为 Steam 1.28.08。

2.1.0 在启动时用 1 MiB 缓冲区分块校验资源并计算归档摘要。首次构建会再读一次源文件，写入临时文件并校验后发布。缓存命中仍需读取源文件和校验缓存内容。容量上限不代表预分配或帧率保证。压缩原版条目仍不支持 Override，特效解析仍有独立的 64 MiB 限制。旧版和新版使用相同 ABI，依赖大文件的插件需注明要求 API 2.1.0 或更高版本。

## 登记

```cpp
#include "Hybrid.h"
bool registerPortrait(const HybridHost* h, const char* newDigest) {
    if (!h || h->abi != HYBRID_ABI || h->size < sizeof(HybridHost)) return false;
    auto s = h->services;
    if (!s || s->version != 1 || s->size < 160) return false;
    auto a = s->archives;
    if (!a || a->version != 1 || a->size < 48 ||
        !a->registerPackage || !a->state || !a->copyResource) return false;
    HybridArchiveEntry row{"ExampleMod/UI/Portrait", newDigest,
                           HybridArchiveMode::Add, 0, 0};
    HybridArchivePackage pkg{sizeof(pkg), 1, &row, nullptr, nullptr};
    return a->registerPackage(h->token, &pkg) != 0;
}
```

初始 start 中使用宿主提供的 token，一次提交本插件所有条目。带 earlyOrder 的插件以及归档登记封闭后才启动的插件不能登记。成功表示宿主复制了声明。可选 onFirst 回调和 context 要持续有效。不要在 start 内阻塞等待状态变化。通过受管任务轮询，设置超时。

## 时序和错误处理

- Reserved 表示等待归档方案确定。Armed 后已验证并发布。需要提前准备 UI 数据时可以开始 copyResource。
- Dispatching 时首个归档请求线程同步调用 onFirst。path 仅本次有效，成功返回 1。不得接管文件入口、递归打开游戏归档、等待其他插件或执行耗时 I/O。
- Transferred 表示首次分派成功，此时可以调用 resolve。它只解析调用者自己的归档条目，散文件返回 0。实际挂载和游戏内显示仍需由客户端核验。
- copyResource 在 Armed、Dispatching、Transferred 可用。第一次传 nullptr 和零查询长度，第二次传调用者缓冲区和容量。返回实际字节数，零表示失败。同步读取会映射并校验载荷，调用者仍需分配整项缓冲区。失败时丢弃输出。不要在渲染循环反复调用。原生加载器借用数据时保持缓冲区地址稳定。
- None、Failed、Unsupported 或 Conflict 时停止等待并记录失败。重复名称、两个覆盖相同目标、来源不匹配或损坏资源均不能静默覆盖。2.6.2 在归档封存前剔除 Failed 和 Blocked 的插件，记录 archive-skipped-inactive。封存后失活的插件保留已分配的行号，跳过它的首次打开回调。仍处于活动状态的插件若提交冲突资源、校验失败或首次打开回调返回失败，仍可能使合并计划失败。宿主不合并文件内部内容。
- 旧 reserve 是独占交接。多包 registerPackage 模式不允许混用 reserve。不要从旧表读取新增成员，详见 [API 参考](API.md#hybridarchives)。

## 部署和回退

宿主根目录的 MusubiAPI.dll 与 MusubiArchiveCleanup.exe 必须来自同一构建，Mod 只分发自己的插件和 resources。需要支持同卷硬链接并可写入缓存。首次启动会重新收集资源，已有相同内容时复用缓存。正常退出后监视程序移除本次链接并结束，缓存保留。两进程同时异常结束可能留下链接。外来同名文件会拒绝接管，游戏仍可能自行发现这些文件。先核实来源再处理。停用或更新要在进程退出后操作，当前不支持热卸载。

## 原生查询键

先检查 HybridServices 长度至少 160、archives 非空、版本为 1、长度至少 56 以及 nativeKey 非空。旧版仅支持 Add 或 Override 时，依赖新功能的插件应在登记前停止启动。

在 start 的同一批声明中加入模型与贴图。示例中的摘要变量是各自文件内容的 SHA-256 十六进制字符串。

```cpp
HybridArchiveEntry entries[] = {
    {"Purity/Model", modelDigest, HybridArchiveMode::NativeAdd, 0, 0},
    {"Purity/Texture", textureDigest, HybridArchiveMode::NativeAdd, 0, 0}
};
```

对应 resources/archives.tsv 的两行如下。

```text
Purity/Model    bird.mdltexpk    -
Purity/Texture  bird.g1t         -
```

宿主按插件 ID 和局部名生成完整名称。插件 ID 必须是一个合法名称段，拼接后最长 240 个字符。两个插件可使用相同局部名。同一插件内名称不区分 ASCII 大小写且不可重复。与显式全名冲突时归档发布失败。resolve、copyResource 和 nativeKey 都传登记时的名字。

仅在游戏线程的资源更新阶段调用，不在 start 或 onFirst 中等待。

```cpp
uint32_t key{};
auto status = a->nativeKey(token, "Purity/Model", &key);
```

- Pending 时稍后重试。Transferred 只说明首次归档分派完成，游戏原生表仍可能未就绪。
- Ready 后按名称分别读取每个键。所有依赖都就绪才创建实例。不要推算相邻编号或写入存档。重启、启停插件都可能改变编号。
- Invalid 表示 token、名称、输出参数或模式错误。Conflict 表示映射冲突。Unsupported 表示当前环境无法确认映射。Exhausted 表示候选不足。以上情况应停止该功能。
- 宿主按规范化全名排序，检查已挂载名称、原生查询和两个缓存，成批发布。当前最多检查 64 个候选，已占用的会跳过。查询映射持续到进程结束，模型与贴图引用仍由插件按需释放。
- 角色、图标槽、技能和存档编号不参与分配。Override 仍由作者定位目标，同一目标不会自动合并。

## 特效资源

继续使用 HybridArchives v1。先确认 HybridServices.size 至少为 160，archives 非空，版本为 1，再按字段末尾长度和函数指针检查能力。旧接口截至 nativeKey 的 56 字节保持不变。SDK 头文件更新后，使用旧功能的插件应按最后实际使用的字段检查长度。不要按新版结构总长推断旧宿主的能力。

| 函数 | 最小字节数 | 用途 |
|---|---:|---|
| acquireEffect | 64 | 从本 Mod 的 Add 项按名称取得校验后的 G1E 或 G1T 视图 |
| releaseEffect | 72 | 释放同一 token 创建的一次借用 |
| parseEffect | 80 | 在游戏原生特效创建线程按需解析并复用 G1E |
| registerEffect | 88 | 为自己的 NativeAdd 特效包和 Add 事件配置分配编号 |
| resolveEffect | 96 | 包已加载且仍由原生查找命中时返回事件号，其余情况返回零 |

### 为现有事件选择特效

开发者负责定位原版事件及作用对象。分别记录空放、对敌、切换原版的事件号、相对时序和资源指纹。相对时间只用于辨认阶段。两个角色可能共用同一个事件，同一角色同一阶段的两个替换仍可能冲突。宿主不决定角色、动作时机、伤害、调色或具体贴图槽。新增编号无法解决两个 Mod 对同一原版目标的覆盖冲突。

在启动时用 registerPackage 声明资源。Armed、Dispatching 或 Transferred 时可以在加载准备阶段取得视图。避免在每帧和粒子回调里读取文件。

```cpp
HybridEffectView fx{sizeof(fx)};
if (a && a->version == 1 && a->size >= 80 && a->acquireEffect &&
    a->releaseEffect && a->parseEffect &&
    a->acquireEffect(token, "Sample/FX/Water", HybridEffectKind::G1E, &fx)) {
    // 保存 fx。Transferred 后在原生创建线程调用下行。
    // uintptr_t object = a->parseEffect(token, fx.lease);
    // 所有使用者结束后仅释放一次。
    // a->releaseEffect(token, fx.lease);
}
```

视图只读。重复取得同一资源会得到不同的 lease。未交给原生解析器的字节在最后一次释放后可回收。已经交给原生 G1E 解析器的缓冲区及解析结果保留到进程结束，不能自行销毁。G1T 只提供文件视图，渲染线程解析、槽位兼容和引用由使用方负责。不要把 lease、原生地址或本轮编号写进存档。宿主校验清单摘要及基本容器字段，作者仍须验证内部数据。失败返回零，应保留游戏原有行为。

### 注册独立事件

在 Transferred 后、游戏加载目标包之前，在游戏线程初始化 HybridEffectIds 的 size，调用 registerEffect(token, 包名, 事件配置名, &ids)。Pending 时稍后重试，Ready 时保存本轮的 ids.pack。包由 Mod 的角色或场景生命周期按需加载。播放前先检查归属，再用 resolveEffect(token, ids.pack) 取得当前可用事件号。其他状态停止该功能。相同包与配置重复登记复用同一对编号。

当前每个独立包只支持一个事件，单行 EFFRESPK 使用三桶视觉索引，事件配置为 36 字节标准出场模板。模板中的编号只作输入占位。宿主按包查询键划分 64 个区间，各有 32 对候选，跳过原生事件和已加载视觉资源占用的编号。仅重排私有输入的内存索引。原生查询优先，独立配置由旁表提供，枚举原表看不到新增行。登记不会新增播放时机。独立时间轴、多个事件共用同一包及未来加载的第三方资源冲突尚未覆盖。

澜御鸟示例中，142110 是出场，142115 是落雷阶段。保留后者的动作时机，选择影鳄 142065 的冰花文件即可。原版天御鸟走原生资源。
