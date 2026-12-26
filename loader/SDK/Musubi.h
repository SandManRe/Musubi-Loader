// SPDX-License-Identifier: MPL-2.0
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once
#include <stdint.h>
#include <stddef.h>
#define MUSUBI_ABI 1u
enum MusubiState : uint32_t { Missing, Waiting, Starting, Accepted, Ready, Failed, Blocked };
using MusubiLog = void (*)(const char*, const char*);
// Delivery is synchronous. The payload is borrowed for the duration of the call.
using MusubiListener = void (*)(void* context,const char* sender,const char* topic,
                                const void* data,uint32_t bytes);
// Registry strings are immutable and valid for the host lifetime.
// Empty version means unspecified. external is 1 for platform entries.
struct MusubiModInfo {
    uint32_t size;
    MusubiState state;
    const char* id;
    const char* version;
    uint32_t external, reservedOrder;
};
using MusubiReadyCallback = void (*)(void* context,const char* id);
struct MusubiRegistry {
    uint32_t size, version;
    uint32_t (*count)();
    uint32_t (*find)(const char* id,MusubiModInfo* out);
    uint32_t (*at)(uint32_t index,MusubiModInfo* out);
    // Once both owner and target are Ready. May run before whenReady returns.
    // Context must survive until delivery or process exit.
    uint32_t (*whenReady)(void* token,const char* id,MusubiReadyCallback fn,void* context);
};
enum class MusubiMilestone : uint32_t { FirstArchiveDispatched=1 };
using MusubiMilestoneFn = void (*)(void* context,MusubiMilestone event);
struct MusubiLifecycle {
    uint32_t size,version;
    uint32_t (*occurred)(MusubiMilestone event);
    // Once after start accepts. Late callbacks can run before listen returns.
    uint64_t (*listen)(void* token,MusubiMilestone event,MusubiMilestoneFn fn,void* context);
    // Success guarantees the callback has not begun and will not run.
    uint32_t (*cancel)(void* token,uint64_t handle);
};
// XInput A / PS cross = South. XInput B / PS circle = East.
enum class MusubiPadAction : uint32_t { Confirm=1, Cancel=2, Menu=3, View=4 };
struct MusubiGameSettings {
    uint32_t size,version;
    uint32_t (*button)(MusubiPadAction); // XInput mask, 0 if unavailable
    int32_t (*voiceLevel)(); // 0..10, -1 unavailable
};
using MusubiTaskHandle = uint64_t; // 0 indicates submission failure
enum class MusubiTaskState : uint32_t {
    Unknown, Scheduled, Running, Cancelling, Completed, Failed, Cancelled
};
enum class MusubiTaskResult : uint32_t { Stop, Continue, Fail };
// Borrowed for one callback only. The caller owns data until the task is terminal.
struct MusubiTaskContext {
    uint32_t size,version;
    void* token;
    MusubiTaskHandle handle;
    void* data;
};
using MusubiTaskFn = MusubiTaskResult (*)(const MusubiTaskContext*);
struct MusubiTasks {
    uint32_t size,version;
    MusubiTaskHandle (*runAsync)(void* token,MusubiTaskFn fn,void* data);
    MusubiTaskHandle (*runDelayed)(void* token,uint32_t delayMs,MusubiTaskFn fn,void* data);
    MusubiTaskHandle (*runPeriodic)(void* token,uint32_t intervalMs,MusubiTaskFn fn,void* data);
    // Nonblocking. Cancelling means a callback may still access data.
    MusubiTaskState (*cancel)(void* token,MusubiTaskHandle handle);
    uint32_t (*isCancelled)(const MusubiTaskContext* ctx);
    // Active tasks and the most recent 256 terminal results per owner.
    MusubiTaskState (*getState)(void* token,MusubiTaskHandle handle);
};
// Returned UTF-16 paths are read-only for the host lifetime. Missing paths return nullptr.
struct MusubiPaths {
    uint32_t size, version;
    const wchar_t* (*gameDir)();
    const wchar_t* (*modsDir)();
    const wchar_t* (*modDir)(void* token);
    const wchar_t* (*entryPath)(void* token);
    const wchar_t* (*manifestPath)(void* token);
    const wchar_t* (*findModDir)(const char* id);
    const wchar_t* (*documentsDir)();
};
// Caller sets size. Timestamps are ms since API boot, UINT64_MAX if not observed.
// id/version are immutable host strings. Mutable text is copied into the result.
struct MusubiDiagnosticSnapshot {
    uint32_t size;
    MusubiState state;
    const char* id;
    const char* version;
    uint64_t startMs, acceptedMs, readyMs, errorMs;
    uint32_t activeTasks, errorCode, external, reservedOrder;
    char status[512], lastError[512];
};
using MusubiDiagnosticLog=uint32_t (*)(void* token,const char* utf8);
struct MusubiDiagnostics {
    uint32_t size,version;
    MusubiDiagnosticLog info,warn,error,debug;
    MusubiDiagnosticLog setStatus;
    uint32_t (*reportError)(void* token,uint32_t code,const char* utf8);
    uint32_t (*getSnapshot)(const char* id,MusubiDiagnosticSnapshot* out);
};
// Records exclude the empty slot. No game pointers are borrowed.
struct MusubiGuardianInfo {
    uint32_t id,displayId,skillId,type;
};
enum class MusubiRosterResult : uint32_t {
    Ready, NotReady, Updating, BufferTooSmall, Unsupported, InvalidArgument, InvalidData
};
struct MusubiGuardians {
    uint32_t size,version;
    // count is the required record count. No partial writes. Revision is process-local.
    MusubiRosterResult (*copyRoster)(MusubiGuardianInfo* buffer,uint32_t capacity,
                                     uint32_t* count,uint64_t* revision);
};
static_assert(sizeof(MusubiGuardianInfo)==16 && sizeof(MusubiGuardians)==16);
// Fixed, read-only catalog. No arbitrary addresses or raw pointers cross the ABI.
enum class MusubiHookState : uint32_t { Unsupported, Original, External, Unknown, Unreadable };
struct MusubiHookSnapshot {
    uint32_t size;
    MusubiHookState state;
    uint32_t gameRva,moduleRva,hops,reserved;
    char point[48],module[512],ownerId[256],claimedBy[256];
};
struct MusubiHooks {
    uint32_t size,version;
    uint32_t (*count)();
    const char* (*at)(uint32_t index); // immutable process-lifetime name
    uint32_t (*snapshot)(const char* point,MusubiHookSnapshot* out); // caller sets size
};
static_assert(sizeof(MusubiHookSnapshot)==1096 && sizeof(MusubiHooks)==32);
// V1 cooperative text routing. All strings are copied, handles are owner-scoped.
// A filter may decline an override. Never unregister from inside a filter.
using MusubiTextFilter = uint32_t (*)(void* context,void* languageObject,uint32_t language,uint32_t textId);
using MusubiTextOriginal = const wchar_t* (*)(void* languageObject,uint32_t textId);
struct MusubiTextLookup {
    uint32_t size,version;
    uint32_t (*attach)(void* provider);
    uint64_t (*add)(void* owner,uint32_t language,uint32_t textId,const wchar_t* value,MusubiTextFilter filter,void* context);
    uint32_t (*remove)(void* owner,uint64_t handle);
    const wchar_t* (*dispatch)(void* provider,void* languageObject,uint32_t language,uint32_t textId,MusubiTextOriginal original);
};
static_assert(sizeof(MusubiTextLookup)==40);
// Cooperative gameplay services V1. All callbacks are synchronous.
// Return nonzero for a terminated string (including empty), zero to pass.
using MusubiTextWriter=uint32_t (*)(void*,void* languageObject,uint32_t language,uint32_t textId,wchar_t* out,uint32_t capacity);
enum class MusubiLookupResult:uint32_t { Ready,NotReady,NotFound,Unsupported,InvalidArgument,Updating,InvalidData };
struct MusubiItemInfo { uint32_t size,id,category,reserved; };
struct MusubiItemUse {
    uint32_t size,itemId,slot,quantity,flags,actionId;
    uint64_t actor; // opaque identity; never dereference
};
enum class MusubiUseDecision:uint32_t { Pass,Deny,Confirm };
enum class MusubiItemPoint:uint32_t { Request,Rate,Prompt };
using MusubiUseBefore=MusubiUseDecision (*)(void*,const MusubiItemUse*);
using MusubiUseAfter=void (*)(void*,const MusubiItemUse*,uint32_t forwarded,uint32_t result);
using MusubiUseOriginal=uint32_t (*)(void* originalContext);
// Propose an absolute rate, not a factor. Zero return preserves the downstream value.
using MusubiRateRule=uint32_t (*)(void*,const MusubiItemUse*,float downstream,float* proposed);
struct MusubiGameplay {
    uint32_t size,version;
    MusubiLookupResult (*guardian)(uint32_t id,MusubiGuardianInfo* out,uint64_t* revision);
    MusubiLookupResult (*item)(uint32_t id,MusubiItemInfo* out);
    // Dynamic and static text share the same key and textLookup->remove.
    uint64_t (*addText)(void*,uint32_t language,uint32_t id,MusubiTextWriter,void*);
    uint64_t (*addUse)(void*,uint32_t itemId,MusubiUseBefore,MusubiUseAfter,void*);
    uint64_t (*addRate)(void*,uint32_t itemId,MusubiRateRule,void*);
    uint32_t (*removeItem)(void*,uint64_t handle);
    uint32_t (*attach)(void*,MusubiItemPoint);
    uint32_t (*request)(void*,const MusubiItemUse*,MusubiUseOriginal,void* originalContext);
    float (*rate)(void*,const MusubiItemUse*,float downstream);
    uint32_t (*confirm)(void*,uint64_t actor,uint32_t itemId);
};
static_assert(sizeof(MusubiGameplay)==88 && sizeof(MusubiItemUse)==32 && sizeof(MusubiItemInfo)==16);
enum class MusubiInventoryResult:uint32_t { Ok,NotReady,Invalid,TooSmall,Updating,Unsupported,Conflict };
enum class MusubiInventoryPhase:uint32_t { Quantity,Decrease,Clear,Changed,DetachedDecrease };
enum class MusubiInventoryDecision:uint32_t { Pass,Protect };
struct MusubiInventorySlot {uint32_t index,itemId,quantity;};
struct MusubiInventoryEvent {
    uint32_t size;
    MusubiInventoryPhase phase;
    MusubiInventorySlot before,after; // proposed before dispatch, observed for Changed
};
using MusubiInventoryFilter=MusubiInventoryDecision (*)(void*,const MusubiInventoryEvent*);
using MusubiInventoryObserver=void (*)(void*,const MusubiInventoryEvent*);
using MusubiInventoryRegister=uint64_t (*)(void* token,uint32_t itemId,MusubiInventoryFilter,void* context);
struct MusubiInventory {
    uint32_t size,version;
    MusubiInventoryResult (*enable)(void* token);
    MusubiInventoryResult (*getQuantity)(uint32_t id,uint32_t* total);
    // id=0 lists occupied slots. Null buffer and zero capacity queries required count.
    MusubiInventoryResult (*getSlots)(uint32_t id,MusubiInventorySlot* out,uint32_t capacity,uint32_t* count);
    MusubiInventoryRegister onQuantityChange;
    MusubiInventoryRegister onConsume; // proposed decrease; no assumption about the reason
    MusubiInventoryRegister onSlotClear;
    MusubiInventoryRegister onDetachedDecrease; // optional non-bag quantity setter, index UINT32_MAX
    uint64_t (*onInventoryChanged)(void* token,uint32_t itemId,MusubiInventoryObserver,void* context);
    uint32_t (*remove)(void* token,uint64_t handle);
};
static_assert(sizeof(MusubiInventory)==80 && sizeof(MusubiInventoryEvent)==32);
using MusubiNativeHandler=uint32_t (*)(uintptr_t motion,const MusubiItemUse* use);
// Optional legacy fallbacks. Null means unclaimed. A conflicting release rejects the entire batch.
struct MusubiNativeBackend {
    uint32_t size,version;
    uint8_t (*request)(void*,uint32_t,int32_t,uint32_t,uint8_t);
    float (*rate)(void*);
    MusubiTextOriginal text;
};
// Synchronous notification before forwarding. The ID is requested, not confirmed.
// Treat addresses as opaque, valid only during the callback. No blocking or reentry.
struct MusubiMotionRequest {uint32_t size,actionId;uintptr_t motion,actor;};
using MusubiMotionObserver=void (*)(void*,const MusubiMotionRequest*);
using MusubiMotionOriginal=uintptr_t (*)(void*,uint32_t,uintptr_t);
struct MusubiNativeRoutes {
    uint32_t size,version;
    uint32_t (*channels)();
    uint32_t (*select)(const MusubiItemUse*,MusubiNativeHandler);
    // A managed legacy adapter reserves only while it prepares its original callbacks.
    uint32_t (*reserve)(void* token);
    uint32_t (*release)(void* token,const MusubiNativeBackend* optionalBackend);
    uint32_t (*activate)(); // 0 waiting, 7 active, UINT32_MAX conflict
    // 1.12.0, size >= 72. Context lives until exit. Only ready observers receive requests.
    uint32_t (*onMotionRequest)(void* token,MusubiMotionObserver,void* context,uint32_t needsOriginalDuringStart);
    // Legacy adapters only. Poll before installing a selector, hand back its callback after release.
    uint32_t (*motionReady)(void* token);
    uint32_t (*bindMotion)(void* token,MusubiMotionOriginal fallback);
};
static_assert(sizeof(MusubiNativeRoutes)==72 && sizeof(MusubiNativeBackend)==32);
// Exclusive synchronous handoff. Reserve during initial start, remain Accepted,
// and poll state from a managed task. path is borrowed for this call only.
// The provider installs its own archive route before returning 1. No unload.
// Never wait for other plugins or open archive files through the game here.
enum class MusubiArchiveState : uint32_t {
    None, Reserved, Armed, Dispatching, Transferred, Conflict, Unsupported, Failed
};
using MusubiArchiveAttach = uint32_t (*)(void* context,const wchar_t* path);
struct MusubiArchives {
    uint32_t size,version;
    uint32_t (*reserve)(void* token,MusubiArchiveAttach attach,void* context);
    MusubiArchiveState (*state)(void* token);
};
using MusubiInputUpdate=void(*)(uintptr_t input);
enum class MusubiInputState:uint32_t { Pending,Active,Conflict,Unsupported,Failed };
struct MusubiPlayerInput {
    uint32_t size,version;
    // Consumers subscribe to hook/PlayerInput.v1 then activate from a managed task.
    // Pending means retry on a subsequent task tick. No consumer owns the site.
    MusubiInputState (*activate)(void* token);
    // Optional single synchronous legacy wrapper. Reserve during start, then bind
    // after signature verification. next is valid only inside that invocation.
    uint32_t (*reserve)(void* token);
    uint32_t (*bind)(void* token,MusubiInputUpdate wrapper,MusubiInputUpdate* next);
};
// Experimental local-player observation, game 1.28.8.0. No game pointers.
// A positive separation is not evidence of a deadly fall or a jump action.
enum class MusubiGroundState:uint32_t { Unknown, Surface, AirborneCandidate };
struct MusubiGroundSample {
    uint32_t size;
    MusubiGroundState state;
    uint64_t tick;
    float separation; // controller Y minus reference Y, raw game units
    uint32_t hasLastLand; // independent of current contact
};
struct MusubiGroundContact {
    uint32_t size,version;
    uint32_t (*sampleLocal)(MusubiGroundSample* out); // set size; zero = unavailable
};
static_assert(sizeof(MusubiGroundSample)==24 && sizeof(MusubiGroundContact)==16);
struct MusubiServices {
    uint32_t size, version;
    uint32_t (*subscribe)(void* token,const char* topic,MusubiListener fn,void* context);
    uint32_t (*publish)(void* token,const char* topic,const void* data,uint32_t bytes);
    uint32_t (*provide)(void* token,const char* name,uint32_t version,const void* table);
    const void* (*getInterface)(const char* provider,const char* name,uint32_t version);
    uint32_t (*claimHook)(void* token,const char* point);
    uint32_t (*dispatchHook)(void* token,const char* point,const void* data,uint32_t bytes);
    const MusubiRegistry* registry; // requires services size >= 64
    const MusubiLifecycle* lifecycle; // requires services size >= 72
    const MusubiGameSettings* settings; // requires services size >= 80
    const MusubiTasks* tasks; // requires services size >= 88
    const MusubiPaths* paths; // requires services size >= 96
    const MusubiDiagnostics* diagnostics; // requires services size >= 104
    const MusubiGuardians* guardians; // requires services size >= 112
    const MusubiHooks* hooks; // requires services size >= 120
    const MusubiTextLookup* textLookup; // requires services size >= 128
    const MusubiGameplay* gameplay; // requires services size >= 136
    const MusubiInventory* inventory; // size >= 144
    const MusubiNativeRoutes* nativeRoutes; // 1.11.0, size >= 152
    const MusubiArchives* archives; // 1.13.0, size >= 160
    const MusubiPlayerInput* playerInput; // 1.14.0, size >= 168
    const MusubiGroundContact* groundContact; // 1.15.0, size >= 176
};
struct MusubiHost {
    uint32_t size, abi;
    void* token;
    void (*complete)(void*, uint32_t success);
    MusubiState (*state)(const char* id);
    MusubiLog log; // requires size >= 40
    const MusubiServices* services; // requires size >= 48
    uint32_t reservedOrder; // requires size >= 56, zero for normal startup
};
struct MusubiPlugin {
    uint32_t size, abi;
    const char* id;
    const char* const* dependencies; // null terminated, ready required
    uint32_t (*start)(const MusubiHost*);
};
using MusubiQuery = const MusubiPlugin* (*)();
using MusubiBoot = uint32_t (*)(uint32_t, MusubiLog);
using MusubiRegister = uint32_t (*)(MusubiQuery);
using MusubiRun = void (*)();
static_assert(sizeof(MusubiHost)==56 && offsetof(MusubiServices,playerInput)==160 && offsetof(MusubiServices,groundContact)==168 && sizeof(MusubiServices)==176 && sizeof(MusubiTasks)==56 && sizeof(MusubiTaskContext)==32 && sizeof(MusubiGameSettings)==24 && sizeof(MusubiLifecycle)==32 && sizeof(MusubiModInfo)==32 && sizeof(MusubiRegistry)==40 && sizeof(MusubiPlugin)==32);


static_assert(sizeof(MusubiPaths)==64 && sizeof(MusubiDiagnostics)==64 && sizeof(MusubiDiagnosticSnapshot)==1096);
using MusubiRegisterPackage = uint32_t (*)(MusubiQuery,const wchar_t*);
