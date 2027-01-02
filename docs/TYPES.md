# 类型、枚举与回调声明

[返回 API](API.md) · [教程](TUTORIAL.md)

以下摘录自随包 MIT 头文件，© 2026 SandManRe。[许可证](../sdk/LICENSE)。按类型查字段，用法见对应服务。请直接包含原头文件，不要复制局部布局。

[HybridModInfo](#hybridmodinfo) ·
[HybridRegistry](#hybridregistry) ·
[HybridLifecycle](#hybridlifecycle) ·
[HybridGameSettings](#hybridgamesettings) ·
[HybridTaskContext](#hybridtaskcontext) ·
[HybridTasks](#hybridtasks) ·
[HybridPaths](#hybridpaths) ·
[HybridDiagnosticSnapshot](#hybriddiagnosticsnapshot) ·
[HybridDiagnostics](#hybriddiagnostics) ·
[HybridGuardianInfo](#hybridguardianinfo) ·
[HybridGuardians](#hybridguardians) ·
[HybridHookSnapshot](#hybridhooksnapshot) ·
[HybridHooks](#hybridhooks) ·
[HybridTextLookup](#hybridtextlookup) ·
[HybridItemInfo](#hybriditeminfo) ·
[HybridItemUse](#hybriditemuse) ·
[HybridGameplay](#hybridgameplay) ·
[HybridInventorySlot](#hybridinventoryslot) ·
[HybridInventoryEvent](#hybridinventoryevent) ·
[HybridInventoryTotal](#hybridinventorytotal) ·
[HybridInventory](#hybridinventory) ·
[HybridNativeBackend](#hybridnativebackend) ·
[HybridNativeBackendV2](#hybridnativebackendv2) ·
[HybridMotionRequest](#hybridmotionrequest) ·
[HybridUseTrace](#hybridusetrace) ·
[HybridRequestState](#hybridrequeststate) ·
[HybridRequestTrace](#hybridrequesttrace) ·
[HybridDecisionEvent](#hybriddecisionevent) ·
[HybridUseContext](#hybridusecontext) ·
[HybridNativeRoutes](#hybridnativeroutes) ·
[HybridArchives](#hybridarchives) ·
[HybridPlayerInput](#hybridplayerinput) ·
[HybridGroundSample](#hybridgroundsample) ·
[HybridGroundContact](#hybridgroundcontact) ·
[HybridItemTraits](#hybriditemtraits) ·
[HybridItemDefinitions](#hybriditemdefinitions) ·
[HybridGamepad](#hybridgamepad) ·
[HybridShortcuts](#hybridshortcuts) ·
[HybridResourceDestroy](#hybridresourcedestroy) ·
[HybridMapUpdate](#hybridmapupdate) ·
[HybridHostIdentity](#hybridhostidentity) ·
[HybridServices](#hybridservices) ·
[HybridHost](#hybridhost) ·
[HybridPlugin](#hybridplugin) ·
[PickupDecision](#pickupdecision) ·
[PlayerInput](#playerinput) ·
[HybridNativeRule](#hybridnativerule) ·

## 回调和别名

未具名参数的角色见 [API 对应方法](API.md)。HybridTaskHandle 是 64 位数。以下定义按名称查阅，不表示编译顺序。

```cpp
using HybridLog = void (*)(const char*, const char*);
using HybridListener = void (*)(void* context,const char* sender,const char* topic, const void* data,uint32_t bytes);
using HybridReadyCallback = void (*)(void* context,const char* id);
using HybridMilestoneFn = void (*)(void* context,HybridMilestone event);
using HybridTaskHandle = uint64_t;
using HybridTaskFn = HybridTaskResult (*)(const HybridTaskContext*);
using HybridDiagnosticLog = uint32_t (*)(void* token,const char* utf8);
using HybridTextFilter = uint32_t (*)(void* context,void* languageObject,uint32_t language,uint32_t textId);
using HybridTextOriginal = const wchar_t* (*)(void* languageObject,uint32_t textId);
using HybridTextWriter = uint32_t (*)(void*,void* languageObject,uint32_t language,uint32_t textId,wchar_t* out,uint32_t capacity);
using HybridUseBefore = HybridUseDecision (*)(void*,const HybridItemUse*);
using HybridUseAfter = void (*)(void*,const HybridItemUse*,uint32_t forwarded,uint32_t result);
using HybridUseOriginal = uint32_t (*)(void* originalContext);
using HybridRateRule = uint32_t (*)(void*,const HybridItemUse*,float downstream,float* proposed);
using HybridInventoryFilter = HybridInventoryDecision (*)(void*,const HybridInventoryEvent*);
using HybridInventoryObserver = void (*)(void*,const HybridInventoryEvent*);
using HybridInventoryRegister = uint64_t (*)(void* token,uint32_t itemId,HybridInventoryFilter,void* context);
using HybridTotalObserver = void(*)(void*,const HybridInventoryTotal*);
using HybridNativeHandler = uint32_t (*)(uintptr_t motion,const HybridItemUse* use);
using HybridMotionObserver = void (*)(void*,const HybridMotionRequest*);
using HybridMotionOriginal = uintptr_t (*)(void*,uint32_t,uintptr_t);
using HybridTraceObserver = void (*)(const HybridUseTrace*);
using HybridDecisionObserver = void (*)(const HybridDecisionEvent*);
using HybridWindowObserver = void (*)(void* context);
using HybridArchiveAttach = uint32_t (*)(void* context,const wchar_t* path);
using HybridInputUpdate = void(*)(uintptr_t input);
using HybridQuery = const HybridPlugin* (*)();
using HybridBoot = uint32_t (*)(uint32_t, HybridLog);
using HybridRegister = uint32_t (*)(HybridQuery);
using HybridRun = void (*)();
using HybridRegisterPackage = uint32_t (*)(HybridQuery,const wchar_t*);
```

## 枚举与常量

```cpp
#define HYBRID_ABI 1u
enum HybridState : uint32_t { Missing, Waiting, Starting, Accepted, Ready, Failed, Blocked };
enum class HybridMilestone : uint32_t { FirstArchiveDispatched=1 };
enum class HybridPadAction : uint32_t { Confirm=1, Cancel=2, Menu=3, View=4 };
enum class HybridTaskState : uint32_t {
    Unknown, Scheduled, Running, Cancelling, Completed, Failed, Cancelled
};
enum class HybridTaskResult : uint32_t { Stop, Continue, Fail };
enum class HybridRosterResult : uint32_t {
    Ready, NotReady, Updating, BufferTooSmall, Unsupported, InvalidArgument, InvalidData
};
enum class HybridHookState : uint32_t { Unsupported, Original, External, Unknown, Unreadable };
enum class HybridLookupResult:uint32_t { Ready,NotReady,NotFound,Unsupported,InvalidArgument,Updating,InvalidData };
enum class HybridUseDecision:uint32_t { Pass,Deny,Confirm };
enum class HybridItemPoint:uint32_t { Request,Rate,Prompt };
enum class HybridInventoryResult:uint32_t { Ok,NotReady,Invalid,TooSmall,Updating,Unsupported,Conflict };
enum class HybridInventoryPhase:uint32_t { Quantity,Decrease,Clear,Changed,DetachedDecrease };
enum class HybridInventoryDecision:uint32_t { Pass,Protect };
enum class HybridUsePhase:uint32_t {Begin,End,Rate};
enum class HybridSpeedPath:uint32_t {None,Original,Legacy,Provider};
enum class HybridArchiveState : uint32_t {
    None, Reserved, Armed, Dispatching, Transferred, Conflict, Unsupported, Failed
};
enum class HybridInputState:uint32_t { Pending,Active,Conflict,Unsupported,Failed };
enum class HybridGroundState:uint32_t { Unknown, Surface, AirborneCandidate };
inline constexpr uint32_t HybridKeyItemCategory=3;
```

## hybrid14 事件常量

```cpp
inline constexpr char pickupPoint[]="PickupDecision.v1", pickupTopic[]="hook/PickupDecision.v1";
inline constexpr char inputPoint[]="PlayerInput.v1", inputTopic[]="hook/PlayerInput.v1";
// Synchronous, borrowed snapshots. No veto, no inventory result.
enum : uint32_t { Kind=1, Item=2, Rarity=4 };
```

<a id="hybridmodinfo"></a>
### HybridModInfo

[原始头文件](../sdk/Hybrid.h)

```cpp
struct HybridModInfo {
    uint32_t size;
    HybridState state;
    const char* id;
    const char* version;
    uint32_t external, earlyOrder;
};
```

<a id="hybridregistry"></a>
### HybridRegistry

[原始头文件](../sdk/Hybrid.h) · [逐项说明](API.md#hybridregistry)

```cpp
struct HybridRegistry {
    uint32_t size, version;
    uint32_t (*count)();
    uint32_t (*find)(const char* id,HybridModInfo* out);
    uint32_t (*at)(uint32_t index,HybridModInfo* out);
    // Once both owner and target are Ready. May run before whenReady returns.
    // Context must survive until delivery or process exit.
    uint32_t (*whenReady)(void* token,const char* id,HybridReadyCallback fn,void* context);
};
```

<a id="hybridlifecycle"></a>
### HybridLifecycle

[原始头文件](../sdk/Hybrid.h) · [逐项说明](API.md#hybridlifecycle)

```cpp
struct HybridLifecycle {
    uint32_t size,version;
    uint32_t (*occurred)(HybridMilestone event);
    // Once after start accepts. Late callbacks can run before listen returns.
    uint64_t (*listen)(void* token,HybridMilestone event,HybridMilestoneFn fn,void* context);
    // Success guarantees the callback has not begun and will not run.
    uint32_t (*cancel)(void* token,uint64_t handle);
};
```

<a id="hybridgamesettings"></a>
### HybridGameSettings

[原始头文件](../sdk/Hybrid.h) · [逐项说明](API.md#hybridgamesettings)

```cpp
struct HybridGameSettings {
    uint32_t size,version;
    uint32_t (*button)(HybridPadAction); // XInput mask, 0 if unavailable
    int32_t (*voiceLevel)(); // 0..10, -1 unavailable
    // Optional v1 tail. Check size and function pointer before use.
    int32_t (*bgmLevel)(); // size >= 32, 0..10, -1 unavailable
    int32_t (*seLevel)(); // size >= 40, 0..10, -1 unavailable
    int32_t (*controllerStyle)(); // size >= 48, 0 PlayStation, 1 Xbox, -1 unavailable
};
```

<a id="hybridtaskcontext"></a>
### HybridTaskContext

[原始头文件](../sdk/Hybrid.h)

```cpp
struct HybridTaskContext {
    uint32_t size,version;
    void* token;
    HybridTaskHandle handle;
    void* data;
};
```

<a id="hybridtasks"></a>
### HybridTasks

[原始头文件](../sdk/Hybrid.h) · [逐项说明](API.md#hybridtasks)

```cpp
struct HybridTasks {
    uint32_t size,version;
    HybridTaskHandle (*runAsync)(void* token,HybridTaskFn fn,void* data);
    HybridTaskHandle (*runDelayed)(void* token,uint32_t delayMs,HybridTaskFn fn,void* data);
    HybridTaskHandle (*runPeriodic)(void* token,uint32_t intervalMs,HybridTaskFn fn,void* data);
    // Nonblocking. Cancelling means a callback may still access data.
    HybridTaskState (*cancel)(void* token,HybridTaskHandle handle);
    uint32_t (*isCancelled)(const HybridTaskContext* ctx);
    // Active tasks and the most recent 256 terminal results per owner.
    HybridTaskState (*getState)(void* token,HybridTaskHandle handle);
};
```

<a id="hybridpaths"></a>
### HybridPaths

[原始头文件](../sdk/Hybrid.h) · [逐项说明](API.md#hybridpaths)

```cpp
struct HybridPaths {
    uint32_t size, version;
    const wchar_t* (*gameDir)();
    const wchar_t* (*modsDir)();
    const wchar_t* (*modDir)(void* token);
    const wchar_t* (*entryPath)(void* token);
    const wchar_t* (*manifestPath)(void* token);
    const wchar_t* (*findModDir)(const char* id);
    const wchar_t* (*documentsDir)();
};
```

<a id="hybriddiagnosticsnapshot"></a>
### HybridDiagnosticSnapshot

[原始头文件](../sdk/Hybrid.h)

```cpp
struct HybridDiagnosticSnapshot {
    uint32_t size;
    HybridState state;
    const char* id;
    const char* version;
    uint64_t startMs, acceptedMs, readyMs, errorMs;
    uint32_t activeTasks, errorCode, external, earlyOrder;
    char status[512], lastError[512];
};
```

<a id="hybriddiagnostics"></a>
### HybridDiagnostics

[原始头文件](../sdk/Hybrid.h) · [逐项说明](API.md#hybriddiagnostics)

```cpp
struct HybridDiagnostics {
    uint32_t size,version;
    HybridDiagnosticLog info,warn,error,debug;
    HybridDiagnosticLog setStatus;
    uint32_t (*reportError)(void* token,uint32_t code,const char* utf8);
    uint32_t (*getSnapshot)(const char* id,HybridDiagnosticSnapshot* out);
};
```

<a id="hybridguardianinfo"></a>
### HybridGuardianInfo

[原始头文件](../sdk/Hybrid.h)

```cpp
struct HybridGuardianInfo {
    uint32_t id,displayId,skillId,type;
};
```

<a id="hybridguardians"></a>
### HybridGuardians

[原始头文件](../sdk/Hybrid.h) · [逐项说明](API.md#hybridguardians)

```cpp
struct HybridGuardians {
    uint32_t size,version;
    // count is the required record count. No partial writes. Revision is process-local.
    HybridRosterResult (*copyRoster)(HybridGuardianInfo* buffer,uint32_t capacity,
                                     uint32_t* count,uint64_t* revision);
};
```

<a id="hybridhooksnapshot"></a>
### HybridHookSnapshot

[原始头文件](../sdk/Hybrid.h)

```cpp
struct HybridHookSnapshot {
    uint32_t size;
    HybridHookState state;
    uint32_t gameRva,moduleRva,hops,reserved;
    char point[48],module[512],ownerId[256],claimedBy[256];
};
```

<a id="hybridhooks"></a>
### HybridHooks

[原始头文件](../sdk/Hybrid.h) · [逐项说明](API.md#hybridhooks)

```cpp
struct HybridHooks {
    uint32_t size,version;
    uint32_t (*count)();
    const char* (*at)(uint32_t index); // immutable process-lifetime name
    uint32_t (*snapshot)(const char* point,HybridHookSnapshot* out); // caller sets size
};
```

<a id="hybridtextlookup"></a>
### HybridTextLookup

[原始头文件](../sdk/Hybrid.h) · [逐项说明](API.md#hybridtextlookup)

```cpp
struct HybridTextLookup {
    uint32_t size,version;
    uint32_t (*attach)(void* provider);
    uint64_t (*add)(void* owner,uint32_t language,uint32_t textId,const wchar_t* value,HybridTextFilter filter,void* context);
    uint32_t (*remove)(void* owner,uint64_t handle);
    const wchar_t* (*dispatch)(void* provider,void* languageObject,uint32_t language,uint32_t textId,HybridTextOriginal original);
};
```

<a id="hybriditeminfo"></a>
### HybridItemInfo

[原始头文件](../sdk/Hybrid.h)

```cpp
struct HybridItemInfo { uint32_t size,id,category,reserved; };
```

<a id="hybriditemuse"></a>
### HybridItemUse

[原始头文件](../sdk/Hybrid.h)

```cpp
struct HybridItemUse {
    uint32_t size,itemId,slot,quantity,flags,actionId;
    uint64_t actor; // opaque identity; never dereference
};
```

<a id="hybridgameplay"></a>
### HybridGameplay

[原始头文件](../sdk/Hybrid.h) · [逐项说明](API.md#hybridgameplay)

```cpp
struct HybridGameplay {
    uint32_t size,version;
    HybridLookupResult (*guardian)(uint32_t id,HybridGuardianInfo* out,uint64_t* revision);
    HybridLookupResult (*item)(uint32_t id,HybridItemInfo* out);
    // Dynamic and static text share the same key and textLookup->remove.
    uint64_t (*addText)(void*,uint32_t language,uint32_t id,HybridTextWriter,void*);
    uint64_t (*addUse)(void*,uint32_t itemId,HybridUseBefore,HybridUseAfter,void*);
    uint64_t (*addRate)(void*,uint32_t itemId,HybridRateRule,void*);
    uint32_t (*removeItem)(void*,uint64_t handle);
    uint32_t (*attach)(void*,HybridItemPoint);
    uint32_t (*request)(void*,const HybridItemUse*,HybridUseOriginal,void* originalContext);
    float (*rate)(void*,const HybridItemUse*,float downstream);
    uint32_t (*confirm)(void*,uint64_t actor,uint32_t itemId);
};
```

<a id="hybridinventoryslot"></a>
### HybridInventorySlot

[原始头文件](../sdk/Hybrid.h)

```cpp
struct HybridInventorySlot {uint32_t index,itemId,quantity;};
```

<a id="hybridinventoryevent"></a>
### HybridInventoryEvent

[原始头文件](../sdk/Hybrid.h)

```cpp
struct HybridInventoryEvent {
    uint32_t size;
    HybridInventoryPhase phase;
    HybridInventorySlot before,after; // proposed before dispatch, observed for Changed
};
```

<a id="hybridinventorytotal"></a>
### HybridInventoryTotal

[原始头文件](../sdk/Hybrid.h)

```cpp
struct HybridInventoryTotal {
 uint32_t size,itemId,before,after;
 int32_t delta;
 uint32_t reserved;
 uint64_t tick;
};
```

<a id="hybridinventory"></a>
### HybridInventory

[原始头文件](../sdk/Hybrid.h) · [逐项说明](API.md#hybridinventory)

```cpp
struct HybridInventory {
    uint32_t size,version;
    HybridInventoryResult (*enable)(void* token);
    HybridInventoryResult (*getQuantity)(uint32_t id,uint32_t* total);
    // id=0 lists occupied slots. Null buffer and zero capacity queries required count.
    HybridInventoryResult (*getSlots)(uint32_t id,HybridInventorySlot* out,uint32_t capacity,uint32_t* count);
    HybridInventoryRegister onQuantityChange;
    HybridInventoryRegister onConsume; // proposed decrease; no assumption about the reason
    HybridInventoryRegister onSlotClear;
    HybridInventoryRegister onDetachedDecrease; // optional non-bag quantity setter, index UINT32_MAX
    uint64_t (*onInventoryChanged)(void* token,uint32_t itemId,HybridInventoryObserver,void* context);
    uint32_t (*remove)(void* token,uint64_t handle);
    // 1.15.10, size >= 88. No inventory detours or filter registrations.
    HybridInventoryResult (*prepareReadOnly)(void* token);
    // 1.15.11, size >= 96. One observer per owner and item. Remove via remove().
    uint64_t (*onTotalChanged)(void*,uint32_t itemId,HybridTotalObserver,void* context);
};
```

<a id="hybridnativebackend"></a>
### HybridNativeBackend

[原始头文件](../sdk/Hybrid.h) · [逐项说明](API.md#hybridnativebackend)

```cpp
struct HybridNativeBackend {
    uint32_t size,version;
    uint8_t (*request)(void*,uint32_t,int32_t,uint32_t,uint8_t);
    float (*rate)(void*);
    HybridTextOriginal text;
};
```

<a id="hybridnativebackendv2"></a>
### HybridNativeBackendV2

[原始头文件](../sdk/Hybrid.h) · [逐项说明](API.md#hybridnativebackendv2)

```cpp
struct HybridNativeBackendV2 {
    HybridNativeBackend head;
    uint32_t (*protects)(uint32_t);
    uint32_t (*factor)(const HybridItemUse*);
    void (*sample)(const HybridItemUse*,float,float);
};
```

<a id="hybridmotionrequest"></a>
### HybridMotionRequest

[原始头文件](../sdk/Hybrid.h)

```cpp
struct HybridMotionRequest {uint32_t size,actionId;uintptr_t motion,actor;};
```

<a id="hybridusetrace"></a>
### HybridUseTrace

[原始头文件](../sdk/Hybrid.h)

```cpp
struct HybridUseTrace {
    uint32_t size,item,action,result;
    uint64_t actor,sequence;
    HybridUsePhase phase;
    HybridSpeedPath path;
    float inputRate,outputRate;
};
```

<a id="hybridrequeststate"></a>
### HybridRequestState

[原始头文件](../sdk/Hybrid.h)

```cpp
struct HybridRequestState {
    uint64_t tick,counter;
    uint32_t thread,valid,item,slot,ready,action;
};
```

<a id="hybridrequesttrace"></a>
### HybridRequestTrace

[原始头文件](../sdk/Hybrid.h)

```cpp
struct HybridRequestTrace {HybridUseTrace head; HybridRequestState state;};
```

<a id="hybriddecisionevent"></a>
### HybridDecisionEvent

[原始头文件](../sdk/Hybrid.h)

```cpp
struct HybridDecisionEvent {
    uint32_t size,thread,source,callerRva;
    uint64_t sequence,tick,actor;
    uint32_t requestItem,valid,pending,item;
    int32_t choice;
};
```

<a id="hybridusecontext"></a>
### HybridUseContext

[原始头文件](../sdk/Hybrid.h)

```cpp
struct HybridUseContext {uint32_t size,item;uint64_t sequence,actor;};
```

<a id="hybridnativeroutes"></a>
### HybridNativeRoutes

[原始头文件](../sdk/Hybrid.h) · [逐项说明](API.md#hybridnativeroutes)

```cpp
struct HybridNativeRoutes {
    uint32_t size,version;
    uint32_t (*channels)();
    uint32_t (*select)(const HybridItemUse*,HybridNativeHandler);
    // A managed legacy adapter reserves only while it prepares its original callbacks.
    uint32_t (*reserve)(void* token);
    uint32_t (*release)(void* token,const HybridNativeBackend* optionalBackend);
    uint32_t (*activate)(); // 0 waiting, 7 active, UINT32_MAX conflict
    // 1.12.0, size >= 72. Context lives until exit. Only ready observers receive requests.
    uint32_t (*onMotionRequest)(void* token,HybridMotionObserver,void* context,uint32_t needsOriginalDuringStart);
    // Legacy adapters only. Poll before installing a selector, hand back its callback after release.
    uint32_t (*motionReady)(void* token);
    uint32_t (*bindMotion)(void* token,HybridMotionOriginal fallback);
    // Optional 1.15.2 tail. Final holder only. 0 wait with old chain, 1 commit, MAX reject.
    uint32_t (*prepare)(void* token);
    uint32_t backendVersion;
    uint32_t (*observeUse)(void*,HybridTraceObserver);
    uint32_t (*observeDecision)(void*,HybridDecisionObserver);
    // 1.15.8, size >= 112. Current downstream request on this thread only.
    uint32_t (*currentUse)(HybridUseContext*);
    // 1.16.0, size >= 120. Register while Starting/Accepted, active when Ready.
    uint32_t (*addRules)(void* token,const HybridNativeRule*,uint32_t count);
    // 1.16.1 size >= 128. Synchronous before original, process-resident callback and context.
    uint32_t (*observeCommonWindow)(void* token,HybridWindowObserver,void* context);
};
```

<a id="hybridarchives"></a>
### HybridArchives

[原始头文件](../sdk/Hybrid.h) · [逐项说明](API.md#hybridarchives)

```cpp
enum class HybridArchiveState : uint32_t {
    None, Reserved, Armed, Dispatching, Transferred, Conflict, Unsupported, Failed
};
using HybridArchiveAttach = uint32_t (*)(void* context,const wchar_t* path);
enum class HybridArchiveMode : uint32_t { Add, Override, NativeAdd, LooseModel, LooseTexture };
enum class HybridNativeKeyState : uint32_t { Pending, Ready, Invalid, Conflict, Unsupported, Exhausted };
struct HybridArchiveEntry {
    const char *name,*sha256;
    HybridArchiveMode mode;
    uint32_t baseArchive,baseIndex;
};
struct HybridArchivePackage {
    uint32_t size,count;
    const HybridArchiveEntry* entries;
    HybridArchiveAttach onFirst; // Optional. Synchronous, no slot takeover.
    void* context;
};
// Process-local handles. A view borrows immutable bytes until releaseEffect.
enum class HybridEffectKind : uint32_t { G1E=1, G1T=2 };
struct HybridEffectView {
    uint32_t size,bytes;
    const unsigned char* data;
    uint64_t lease;
};
struct HybridEffectIds { uint32_t size,pack,event,visual; };
struct HybridArchives {
    uint32_t size,version;
    uint32_t (*reserve)(void* token,HybridArchiveAttach attach,void* context);
    HybridArchiveState (*state)(void* token);
    // v1, size >= 40. Input copied during start. Resolve after Transferred.
    uint32_t (*registerPackage)(void*,const HybridArchivePackage*);
    uint32_t (*resolve)(void*,const char*,uint32_t* archive,uint32_t* index);
    // v1, size >= 48. Armed through Transferred. Null output + zero capacity queries length.
    uint32_t (*copyResource)(void* token,const char* name,void* out,uint32_t capacity);
    // 2.0.0, size >= 56. Game thread only. Output valid only on Ready, for this process.
    HybridNativeKeyState (*nativeKey)(void* token,const char* localName,uint32_t* key);
    // v1 tail. Caller initializes output.size. Only own Add entries.
    uint32_t (*acquireEffect)(void*,const char*,HybridEffectKind,HybridEffectView*);
    uint32_t (*releaseEffect)(void*,uint64_t lease);
    // Native effect creation thread only. Borrowed G1E object, never free.
    uintptr_t (*parseEffect)(void*,uint64_t lease);
    // One NativeAdd pack + Add event template. Game thread before pack load.
    HybridNativeKeyState (*registerEffect)(void*,const char* pack,const char* event,HybridEffectIds*);
    // Zero unless the current native pack and private row are ready.
    uint32_t (*resolveEffect)(void*,uint32_t packKey);
};
```

<a id="hybridplayerinput"></a>
### HybridPlayerInput

[原始头文件](../sdk/Hybrid.h) · [逐项说明](API.md#hybridplayerinput)

```cpp
struct HybridPlayerInput {
    uint32_t size,version;
    // Consumers subscribe to hook/PlayerInput.v1 then activate from a managed task.
    // Pending means retry on a subsequent task tick. No consumer owns the site.
    HybridInputState (*activate)(void* token);
    // Optional single synchronous legacy wrapper. Reserve during start, then bind
    // after signature verification. next is valid only inside that invocation.
    uint32_t (*reserve)(void* token);
    uint32_t (*bind)(void* token,HybridInputUpdate wrapper,HybridInputUpdate* next);
};
```

<a id="hybridgroundsample"></a>
### HybridGroundSample

[原始头文件](../sdk/Hybrid.h)

```cpp
struct HybridGroundSample {
    uint32_t size;
    HybridGroundState state;
    uint64_t tick;
    float separation; // controller Y minus reference Y, raw game units
    uint32_t hasLastLand; // independent of current contact
};
```

<a id="hybridgroundcontact"></a>
### HybridGroundContact

[原始头文件](../sdk/Hybrid.h) · [逐项说明](API.md#hybridgroundcontact)

```cpp
struct HybridGroundContact {
    uint32_t size,version;
    uint32_t (*sampleLocal)(HybridGroundSample* out); // set size; zero = unavailable
};
```

<a id="hybriditemtraits"></a>
### HybridItemTraits

[原始头文件](../sdk/Hybrid.h)

```cpp
struct HybridItemTraits {uint32_t size,id,category,useType,noConsumeOnUse;};
```

<a id="hybriditemdefinitions"></a>
### HybridItemDefinitions

[原始头文件](../sdk/Hybrid.h) · [逐项说明](API.md#hybriditemdefinitions)

```cpp
struct HybridItemDefinitions {
 uint32_t size,version,rowBytes,reserved;
 HybridLookupResult (*inspect)(const void* row,uint32_t bytes,HybridItemTraits* out);
 HybridLookupResult (*copyWithNoConsumeOnUse)(const void* row,uint32_t bytes,uint32_t enabled,void* dest,uint32_t capacity);
    // 1.15.10, size >= 40. Category only. Does not guarantee menu permissions.
    HybridLookupResult (*copyAsKeyItem)(const void* row,uint32_t bytes,void* dest,uint32_t capacity);
};
```

<a id="hybridgamepad"></a>
### HybridGamepad

```cpp
// Optional game-facing XInput pipeline. ABI layout matches XINPUT_STATE.
struct HybridPadState {
    uint32_t packet;
    uint16_t buttons;
    uint8_t lt,rt;
    int16_t lx,ly,rx,ry;
};
enum class HybridPadPhase:uint32_t { Capture=1, Gesture=2, Output=3 };
// Capture returns 1 to cancel gestures or 2 to also neutralize game input.
// Gesture receives cancelled=1 for blocked input or disconnect and must reset.
// Output runs last. Gesture and Output return the XInput result code.
using HybridPadFilter=uint32_t(*)(void* context,uint32_t index,HybridPadState* state,
                                  uint32_t result,uint32_t cancelled);
struct HybridGamepad {
    uint32_t size,version;
    // One process-resident registration per owner/phase. Only Ready owners run.
    uint32_t (*bind)(void* token,HybridPadPhase phase,HybridPadFilter filter,void* context);
};
static_assert(sizeof(HybridPadState)==16 && sizeof(HybridGamepad)==16);
```

<a id="hybridshortcuts"></a>
### HybridShortcuts

[注册与使用](API.md#hybridshortcuts) · [HybridGetShortcuts](../sdk/Hybrid.h)

```cpp
// Optional v1. Physical masks use XInput buttons plus LT=0x10000, RT=0x20000.
enum class HybridShortcutKind:uint32_t { Press=1,Tap=2,Hold=3 };
enum class HybridShortcutMode:uint32_t { Default=0,Physical=1,Disabled=2 };
enum class HybridShortcutResult:uint32_t { Invalid,Ok,Conflict,Storage };
using HybridShortcutScope=uint64_t(*)(void*,uint32_t controller); // zero disables, change invalidates pending input
struct HybridShortcut {
    uint32_t size,modifiers,trigger; // trigger is one physical bit, or zero for logical
    HybridPadAction logical;
    HybridShortcutKind kind;
    uint32_t thresholdMs,consume; // 0 or 1, suppress trigger only
    const char* id; // stable per plugin, ASCII identifier
    HybridShortcutScope scope;
    void* context;
};
struct HybridShortcutInfo {
    uint32_t size,handle,mask,conflict; // conflict is the other handle or zero
    HybridShortcutMode mode;
    HybridShortcutKind kind;
    HybridPadAction logical;
    uint32_t thresholdMs,consume;
    char owner[128],id[48];
};
struct HybridShortcuts {
    uint32_t size,version;
    uint32_t (*add)(void* token,const HybridShortcut*);
    uint32_t (*count)();
    uint32_t (*get)(uint32_t index,HybridShortcutInfo*);
    HybridShortcutResult (*set)(void* token,uint32_t handle,HybridShortcutMode,uint32_t physicalMask);
    uint32_t (*take)(void* token,uint32_t handle,uint32_t controller,uint64_t scope);
};
static_assert(sizeof(HybridShortcuts)==48 && sizeof(HybridShortcut)==56 && sizeof(HybridShortcutInfo)==212);
```

<a id="hybridresourcedestroy"></a>
### HybridResourceDestroy

[原始头文件](../sdk/Hybrid.h) · [逐项说明](API.md#hybridresourcedestroy)

```cpp
// Synchronous borrowed resource. Return per-invocation state for after, never retain the resource.
using HybridDestroyBefore=uintptr_t (*)(void* context,uintptr_t resource,uint32_t flags);
using HybridDestroyAfter=void (*)(void* context,uintptr_t state);
struct HybridResourceDestroy {
    uint32_t size,version;
    uint32_t (*available)(); // advisory, subscribe rechecks ownership
    uint32_t (*subscribe)(void* token,int32_t order,HybridDestroyBefore before,HybridDestroyAfter after,void* context);
    uint32_t (*unsubscribe)(void* token); // disarm, retry until 1 before freeing context
};
static_assert(sizeof(HybridResourceDestroy)==32);
```

<a id="hybridmapupdate"></a>
### HybridActorGroups

[声明与注册流程](ACTORGROUPS.md)

### HybridMapUpdate

[调用约定](MAPUPDATE.md)

```cpp
// 2.5.0. Map arguments are borrowed for this call only. Optional callbacks;
// at least one is required. Before runs in ascending (order,id), after in reverse.
// Ready owners only. No callbacks under host locks. Never invoke the original.
using HybridMapCallback=void(*)(void* context,uintptr_t self,uintptr_t gameContext);
struct HybridMapUpdate {
    uint32_t size,version;
    uint32_t (*available)();
    uint32_t (*subscribe)(void* token,int32_t order,HybridMapCallback before,HybridMapCallback after,void* context);
    // 0 while a frame is in flight. Keep callbacks and context alive and retry later.
    uint32_t (*unsubscribe)(void* token);
};
static_assert(sizeof(HybridMapUpdate)==32);
```

<a id="hybridhostidentity"></a>
### HybridHostIdentity

[原始头文件](../sdk/Hybrid.h) · [逐项说明](API.md#hybridhostidentity)

```cpp
// Optional 2.4.0 view. Legacy subscriptions and snapshots keep their original spelling.
struct HybridHostIdentity {
    uint32_t size,version;
    uint32_t (*subscribePlayerInput)(void* token,HybridListener fn,void* context);
    uint32_t (*hostHookSnapshot)(const char* point,HybridHookSnapshot* out);
};
static_assert(sizeof(HybridHostIdentity)==24);
// Only for host-owned fields after checking their origin. Never alias arbitrary plugin ids.
inline bool MusubiIsHostName(const char* id) noexcept {
    return id && (!strcmp(id,"MusubiAPI") || !strcmp(id,"HybridAPI"));
}
```

<a id="hybridservices"></a>
### HybridServices

[原始头文件](../sdk/Hybrid.h) · [逐项说明](API.md#hybridservices)

```cpp
struct HybridServices {
    uint32_t size, version;
    uint32_t (*subscribe)(void* token,const char* topic,HybridListener fn,void* context);
    uint32_t (*publish)(void* token,const char* topic,const void* data,uint32_t bytes);
    uint32_t (*provide)(void* token,const char* name,uint32_t version,const void* table);
    const void* (*getInterface)(const char* provider,const char* name,uint32_t version);
    uint32_t (*claimHook)(void* token,const char* point);
    uint32_t (*dispatchHook)(void* token,const char* point,const void* data,uint32_t bytes);
    const HybridRegistry* registry; // requires services size >= 64
    const HybridLifecycle* lifecycle; // requires services size >= 72
    const HybridGameSettings* settings; // requires services size >= 80
    const HybridTasks* tasks; // requires services size >= 88
    const HybridPaths* paths; // requires services size >= 96
    const HybridDiagnostics* diagnostics; // requires services size >= 104
    const HybridGuardians* guardians; // requires services size >= 112
    const HybridHooks* hooks; // requires services size >= 120
    const HybridTextLookup* textLookup; // requires services size >= 128
    const HybridGameplay* gameplay; // requires services size >= 136
    const HybridInventory* inventory; // size >= 144
    const HybridNativeRoutes* nativeRoutes; // 1.11.0, size >= 152
    const HybridArchives* archives; // 1.13.0, size >= 160
    const HybridPlayerInput* playerInput; // 1.14.0, size >= 168
    const HybridGroundContact* groundContact; // 1.15.0, size >= 176
    const HybridItemDefinitions* itemDefinitions; // 1.15.9, size >= 184
    const HybridGamepad* gamepad; // 1.18.0, size >= 192
    const HybridShortcuts* shortcuts; // 1.19.0, size >= 200
    const HybridResourceDestroy* resourceDestroy; // 2.3.0, size >= 208
    const HybridHostIdentity* hostIdentity; // 2.4.0, size >= 216
    const HybridMapUpdate* mapUpdate; // 2.5.0, size >= 224
    const HybridActorGroups* actorGroups; // 2.6.0, size >= 232
    const HybridDatabases* databases; // 2.6.1, size >= 240
};
```

<a id="hybridhost"></a>
### HybridHost

[原始头文件](../sdk/Hybrid.h) · [逐项说明](API.md#hybridhost)

```cpp
struct HybridHost {
    uint32_t size, abi;
    void* token;
    void (*complete)(void*, uint32_t success);
    HybridState (*state)(const char* id);
    HybridLog log; // requires size >= 40
    const HybridServices* services; // requires size >= 48
    uint32_t earlyOrder; // requires size >= 56, zero for normal startup
};
```

<a id="hybridplugin"></a>
### HybridPlugin

[原始头文件](../sdk/Hybrid.h) · [逐项说明](API.md#hybridplugin)

```cpp
struct HybridPlugin {
    uint32_t size, abi;
    const char* id;
    const char* const* dependencies; // null terminated, ready required
    uint32_t (*start)(const HybridHost*);
};
```

<a id="pickupdecision"></a>
### hybrid14::PickupDecision

[原始头文件](../sdk/HybridEventsV1.hpp)

```cpp
struct PickupDecision {
    uint64_t tick;
    uint32_t flags,kind;
    uint16_t item;
    uint8_t rarity,reserved[5];
};
```

<a id="playerinput"></a>
### hybrid14::PlayerInput

[原始头文件](../sdk/HybridEventsV1.hpp)

```cpp
struct PlayerInput { uint64_t tick,trigger,held; };
```

<a id="hybridnativerule"></a>
### HybridNativeRule

[原始头文件](../sdk/NativeRules.h) · [逐项说明](API.md#hybridnativerule)

```cpp
struct HybridNativeRule {
 uint32_t size,key;
 uint32_t (*denyRequest)(uint32_t item);
 const wchar_t* (*fallbackText)(uint32_t key); // nullptr: pass, empty: suppress
 uint32_t (*selectMotion)(uint64_t actor,uint32_t requested); // 0: keep
};
```

## 特效类型

- HybridEffectKind 表示 G1E 特效或 G1T 贴图包。
- HybridEffectView 为 24 字节，调用者设置 size，宿主填充 bytes、只读 data 与 lease。
- HybridEffectIds 为 16 字节，调用者设置 size，宿主填充包查询键 pack、事件号 event 和视觉号 visual。仅在 Ready 时有效。
- 生命周期和线程约束见 [HybridArchives](ARCHIVES.md)。
