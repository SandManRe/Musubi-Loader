// SPDX-License-Identifier: MIT
// Copyright (c) 2026 SandManRe

#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#define HYBRID_ABI 1u
enum HybridState : uint32_t { Missing, Waiting, Starting, Accepted, Ready, Failed, Blocked };
using HybridLog = void (*)(const char*, const char*);
// Delivery is synchronous. The payload is borrowed for the duration of the call.
using HybridListener = void (*)(void* context,const char* sender,const char* topic,
                                const void* data,uint32_t bytes);
// Registry strings are immutable and valid for the host lifetime.
// Empty version means unspecified. external is 1 for platform entries.
struct HybridModInfo {
    uint32_t size;
    HybridState state;
    const char* id;
    const char* version;
    uint32_t external, earlyOrder;
};
using HybridReadyCallback = void (*)(void* context,const char* id);
struct HybridRegistry {
    uint32_t size, version;
    uint32_t (*count)();
    uint32_t (*find)(const char* id,HybridModInfo* out);
    uint32_t (*at)(uint32_t index,HybridModInfo* out);
    // Once both owner and target are Ready. May run before whenReady returns.
    // Context must survive until delivery or process exit.
    uint32_t (*whenReady)(void* token,const char* id,HybridReadyCallback fn,void* context);
};
enum class HybridMilestone : uint32_t { FirstArchiveDispatched=1 };
using HybridMilestoneFn = void (*)(void* context,HybridMilestone event);
struct HybridLifecycle {
    uint32_t size,version;
    uint32_t (*occurred)(HybridMilestone event);
    // Once after start accepts. Late callbacks can run before listen returns.
    uint64_t (*listen)(void* token,HybridMilestone event,HybridMilestoneFn fn,void* context);
    // Success guarantees the callback has not begun and will not run.
    uint32_t (*cancel)(void* token,uint64_t handle);
};
// XInput A / PS cross = South. XInput B / PS circle = East.
enum class HybridPadAction : uint32_t { Confirm=1, Cancel=2, Menu=3, View=4 };
struct HybridGameSettings {
    uint32_t size,version;
    uint32_t (*button)(HybridPadAction); // XInput mask, 0 if unavailable
    int32_t (*voiceLevel)(); // 0..10, -1 unavailable
    // Optional v1 tail. Check size and function pointer before use.
    int32_t (*bgmLevel)(); // size >= 32, 0..10, -1 unavailable
    int32_t (*seLevel)(); // size >= 40, 0..10, -1 unavailable
    int32_t (*controllerStyle)(); // size >= 48, 0 PlayStation, 1 Xbox, -1 unavailable
};
using HybridTaskHandle = uint64_t; // 0 indicates submission failure
enum class HybridTaskState : uint32_t {
    Unknown, Scheduled, Running, Cancelling, Completed, Failed, Cancelled
};
enum class HybridTaskResult : uint32_t { Stop, Continue, Fail };
// Borrowed for one callback only. The caller owns data until the task is terminal.
struct HybridTaskContext {
    uint32_t size,version;
    void* token;
    HybridTaskHandle handle;
    void* data;
};
using HybridTaskFn = HybridTaskResult (*)(const HybridTaskContext*);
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
// Returned UTF-16 paths are read-only for the host lifetime. Missing paths return nullptr.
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
// Caller sets size. Timestamps are ms since API boot, UINT64_MAX if not observed.
// id/version are immutable host strings. Mutable text is copied into the result.
struct HybridDiagnosticSnapshot {
    uint32_t size;
    HybridState state;
    const char* id;
    const char* version;
    uint64_t startMs, acceptedMs, readyMs, errorMs;
    uint32_t activeTasks, errorCode, external, earlyOrder;
    char status[512], lastError[512];
};
using HybridDiagnosticLog=uint32_t (*)(void* token,const char* utf8);
struct HybridDiagnostics {
    uint32_t size,version;
    HybridDiagnosticLog info,warn,error,debug;
    HybridDiagnosticLog setStatus;
    uint32_t (*reportError)(void* token,uint32_t code,const char* utf8);
    uint32_t (*getSnapshot)(const char* id,HybridDiagnosticSnapshot* out);
};
// Records exclude the empty slot. No game pointers are borrowed.
struct HybridGuardianInfo {
    uint32_t id,displayId,skillId,type;
};
enum class HybridRosterResult : uint32_t {
    Ready, NotReady, Updating, BufferTooSmall, Unsupported, InvalidArgument, InvalidData
};
struct HybridGuardians {
    uint32_t size,version;
    // count is the required record count. No partial writes. Revision is process-local.
    HybridRosterResult (*copyRoster)(HybridGuardianInfo* buffer,uint32_t capacity,
                                     uint32_t* count,uint64_t* revision);
};
static_assert(sizeof(HybridGuardianInfo)==16 && sizeof(HybridGuardians)==16);
// Fixed, read-only catalog. No arbitrary addresses or raw pointers cross the ABI.
enum class HybridHookState : uint32_t { Unsupported, Original, External, Unknown, Unreadable };
struct HybridHookSnapshot {
    uint32_t size;
    HybridHookState state;
    uint32_t gameRva,moduleRva,hops,reserved;
    char point[48],module[512],ownerId[256],claimedBy[256];
};
struct HybridHooks {
    uint32_t size,version;
    uint32_t (*count)();
    const char* (*at)(uint32_t index); // immutable process-lifetime name
    uint32_t (*snapshot)(const char* point,HybridHookSnapshot* out); // caller sets size
};
static_assert(sizeof(HybridHookSnapshot)==1096 && sizeof(HybridHooks)==32);
// V1 cooperative text routing. All strings are copied, handles are owner-scoped.
// A filter may decline an override. Never unregister from inside a filter.
using HybridTextFilter = uint32_t (*)(void* context,void* languageObject,uint32_t language,uint32_t textId);
using HybridTextOriginal = const wchar_t* (*)(void* languageObject,uint32_t textId);
struct HybridTextLookup {
    uint32_t size,version;
    uint32_t (*attach)(void* provider);
    uint64_t (*add)(void* owner,uint32_t language,uint32_t textId,const wchar_t* value,HybridTextFilter filter,void* context);
    uint32_t (*remove)(void* owner,uint64_t handle);
    const wchar_t* (*dispatch)(void* provider,void* languageObject,uint32_t language,uint32_t textId,HybridTextOriginal original);
};
static_assert(sizeof(HybridTextLookup)==40);
// Cooperative gameplay services V1. All callbacks are synchronous.
// Return nonzero for a terminated string (including empty), zero to pass.
using HybridTextWriter=uint32_t (*)(void*,void* languageObject,uint32_t language,uint32_t textId,wchar_t* out,uint32_t capacity);
enum class HybridLookupResult:uint32_t { Ready,NotReady,NotFound,Unsupported,InvalidArgument,Updating,InvalidData };
struct HybridItemInfo { uint32_t size,id,category,reserved; };
struct HybridItemUse {
    uint32_t size,itemId,slot,quantity,flags,actionId;
    uint64_t actor; // opaque identity; never dereference
};
enum class HybridUseDecision:uint32_t { Pass,Deny,Confirm };
enum class HybridItemPoint:uint32_t { Request,Rate,Prompt };
using HybridUseBefore=HybridUseDecision (*)(void*,const HybridItemUse*);
using HybridUseAfter=void (*)(void*,const HybridItemUse*,uint32_t forwarded,uint32_t result);
using HybridUseOriginal=uint32_t (*)(void* originalContext);
// Propose an absolute rate, not a factor. Zero return preserves the downstream value.
using HybridRateRule=uint32_t (*)(void*,const HybridItemUse*,float downstream,float* proposed);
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
static_assert(sizeof(HybridGameplay)==88 && sizeof(HybridItemUse)==32 && sizeof(HybridItemInfo)==16);
enum class HybridInventoryResult:uint32_t { Ok,NotReady,Invalid,TooSmall,Updating,Unsupported,Conflict };
enum class HybridInventoryPhase:uint32_t { Quantity,Decrease,Clear,Changed,DetachedDecrease };
enum class HybridInventoryDecision:uint32_t { Pass,Protect };
struct HybridInventorySlot {uint32_t index,itemId,quantity;};
struct HybridInventoryEvent {
    uint32_t size;
    HybridInventoryPhase phase;
    HybridInventorySlot before,after; // proposed before dispatch, observed for Changed
};
using HybridInventoryFilter=HybridInventoryDecision (*)(void*,const HybridInventoryEvent*);
using HybridInventoryObserver=void (*)(void*,const HybridInventoryEvent*);
using HybridInventoryRegister=uint64_t (*)(void* token,uint32_t itemId,HybridInventoryFilter,void* context);
// Snapshot delta for one item across the local bag. No reason or veto implied.
struct HybridInventoryTotal {
 uint32_t size,itemId,before,after;
 int32_t delta;
 uint32_t reserved;
 uint64_t tick;
};
using HybridTotalObserver=void(*)(void*,const HybridInventoryTotal*);
static_assert(sizeof(HybridInventoryTotal)==32);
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
static_assert(offsetof(HybridInventory,prepareReadOnly)==80 && offsetof(HybridInventory,onTotalChanged)==88 && sizeof(HybridInventory)==96 && sizeof(HybridInventoryEvent)==32);
using HybridNativeHandler=uint32_t (*)(uintptr_t motion,const HybridItemUse* use);
// Optional legacy fallbacks. Null means unclaimed. A conflicting release rejects the entire batch.
struct HybridNativeBackend {
    uint32_t size,version;
    uint8_t (*request)(void*,uint32_t,int32_t,uint32_t,uint8_t);
    float (*rate)(void*);
    HybridTextOriginal text;
};
// Extended legacy handoff. The process-lifetime policy is immutable once activated.
// Protected requests always go through their guarded downstream. No replacement.
// factor: 0 uses legacy, MAX native only, 1..4 one native getter and one scale.
struct HybridNativeBackendV2 {
    HybridNativeBackend head;
    uint32_t (*protects)(uint32_t);
    uint32_t (*factor)(const HybridItemUse*);
    void (*sample)(const HybridItemUse*,float,float);
};
static_assert(sizeof(HybridNativeBackendV2)==56);

// Synchronous notification before forwarding. The ID is requested, not confirmed.
// Treat addresses as opaque, valid only during the callback. No blocking or reentry.
struct HybridMotionRequest {uint32_t size,actionId;uintptr_t motion,actor;};
using HybridMotionObserver=void (*)(void*,const HybridMotionRequest*);
using HybridMotionOriginal=uintptr_t (*)(void*,uint32_t,uintptr_t);
// 1.15.5 diagnostic events. Synchronous, immutable, borrowed. Process lifetime.
// inputRate is the output of the selected source, possibly already modified.
enum class HybridUsePhase:uint32_t {Begin,End,Rate};
enum class HybridSpeedPath:uint32_t {None,Original,Legacy,Provider};
struct HybridUseTrace {
    uint32_t size,item,action,result;
    uint64_t actor,sequence;
    HybridUsePhase phase;
    HybridSpeedPath path;
    float inputRate,outputRate;
};
using HybridTraceObserver=void (*)(const HybridUseTrace*);
static_assert(sizeof(HybridUseTrace)==48);
// 1.15.6 Begin/End only. Check size before reading the tail.
// valid bits: 1 = item/slot/ready, 2 = action. Snapshot, not a decision.
struct HybridRequestState {
    uint64_t tick,counter;
    uint32_t thread,valid,item,slot,ready,action;
};
struct HybridRequestTrace {HybridUseTrace head; HybridRequestState state;};
static_assert(offsetof(HybridRequestTrace,state)==48 && sizeof(HybridRequestTrace)==88);
// 1.15.7, borrowed before the travel answer. Source: 0 unknown, 1 backend, 2 game.
// sequence=0 means outside the observed request on this thread. No veto or reply.
struct HybridDecisionEvent {
    uint32_t size,thread,source,callerRva;
    uint64_t sequence,tick,actor;
    uint32_t requestItem,valid,pending,item;
    int32_t choice;
};
static_assert(sizeof(HybridDecisionEvent)==64);
using HybridDecisionObserver=void (*)(const HybridDecisionEvent*);
struct HybridUseContext {uint32_t size,item;uint64_t sequence,actor;};
#include "NativeRules.h"
using HybridWindowObserver=void (*)(void* context);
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
static_assert(offsetof(HybridNativeRoutes,prepare)==72 && offsetof(HybridNativeRoutes,observeUse)==88 && offsetof(HybridNativeRoutes,observeDecision)==96 && offsetof(HybridNativeRoutes,currentUse)==104 && offsetof(HybridNativeRoutes,addRules)==112 && offsetof(HybridNativeRoutes,observeCommonWindow)==120 && sizeof(HybridNativeRoutes)==128 && sizeof(HybridNativeBackend)==32);
// Legacy reserve only: exclusive synchronous handoff. Remain Accepted,
// and poll state from a managed task. path is borrowed for this call only.
// The provider installs its own archive route before returning 1. No unload.
// Never wait for other plugins or open archive files through the game here.
enum class HybridArchiveState : uint32_t {
    None, Reserved, Armed, Dispatching, Transferred, Conflict, Unsupported, Failed
};
using HybridArchiveAttach = uint32_t (*)(void* context,const wchar_t* path);
// API 2.2+: loose entries use nativeKey and copyResource, never resolve.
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
using HybridInputUpdate=void(*)(uintptr_t input);
enum class HybridInputState:uint32_t { Pending,Active,Conflict,Unsupported,Failed };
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
// Experimental local-player observation, game 1.28.8.0. No game pointers.
// A positive separation is not evidence of a deadly fall or a jump action.
enum class HybridGroundState:uint32_t { Unknown, Surface, AirborneCandidate };
struct HybridGroundSample {
    uint32_t size;
    HybridGroundState state;
    uint64_t tick;
    float separation; // controller Y minus reference Y, raw game units
    uint32_t hasLastLand; // independent of current contact
};
struct HybridGroundContact {
    uint32_t size,version;
    uint32_t (*sampleLocal)(HybridGroundSample* out); // set size; zero = unavailable
};
static_assert(sizeof(HybridGroundSample)==24 && sizeof(HybridGroundContact)==16);
// Caller-owned 1.28.8.0 definition snapshots only. The flag describes the
// native use branch. It grants no discard, transfer or ownership guarantees.
struct HybridItemTraits {uint32_t size,id,category,useType,noConsumeOnUse;};
struct HybridItemDefinitions {
 uint32_t size,version,rowBytes,reserved;
 HybridLookupResult (*inspect)(const void* row,uint32_t bytes,HybridItemTraits* out);
 HybridLookupResult (*copyWithNoConsumeOnUse)(const void* row,uint32_t bytes,uint32_t enabled,void* dest,uint32_t capacity);
    // 1.15.10, size >= 40. Category only. Does not guarantee menu permissions.
    HybridLookupResult (*copyAsKeyItem)(const void* row,uint32_t bytes,void* dest,uint32_t capacity);
};
inline constexpr uint32_t HybridKeyItemCategory=3;
static_assert(offsetof(HybridItemDefinitions,copyAsKeyItem)==32 && sizeof(HybridItemDefinitions)==40&&sizeof(HybridItemTraits)==20);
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
// 2.6.0 experimental. NativeAdd names belong to the caller. One batch per actor.
struct HybridActorGroup {
    uint32_t size,actor,mode,model,texture,camera;
    const char *action,*motion,*timing;
    // Native constructor slots 3,5,7,9..21. 0xffff denotes an absent dependency.
    uint32_t auxiliary[16];
};
struct HybridActorGroups {
    uint32_t size,version;
    uint32_t (*registerGroups)(void* token,const HybridActorGroup*,uint32_t count);
    uint32_t (*lookup)(void* token,uint32_t actor,uint32_t mode,uint32_t* group);
};
static_assert(sizeof(HybridActorGroup)==112 && sizeof(HybridActorGroups)==24);
// Database v1. prepare receives a private clone, plus an optional read-only source row.
// Offsets into the string tail are relocated by the host after prepare.
enum class HybridTable:uint32_t { Actor, Skill, Species, Item };
using HybridEditRow=uint32_t(*)(void*,HybridTable,uint32_t,void*,const void*,uint32_t);
struct HybridRowRequest {
    uint32_t size;
    HybridTable table;
    uint32_t source,key,auxiliary; // UINT32_MAX: no auxiliary source
    HybridEditRow prepare;
    void* context;
};
struct HybridDatabaseBatch {
    uint32_t size,count;
    const HybridRowRequest* rows;
    uint32_t (*prepare)(void*);
    void (*changed)(void*,uint32_t published);
    void* context;
};
struct HybridDatabases {
    uint32_t size,version;
    uint32_t (*submit)(void*,const HybridDatabaseBatch*);
    uint32_t (*published)(const char* owner);
    uint32_t (*copyRow)(HybridTable,uint32_t key,void*,uint32_t bytes);
};
static_assert(sizeof(HybridDatabases)==32 && sizeof(HybridRowRequest)==40 && sizeof(HybridDatabaseBatch)==40);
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
// Check the advertised prefix before accessing optional service pointers.
inline const HybridDatabases* HybridGetDatabases(const HybridServices* s) noexcept {
    if(!s||s->version!=1||s->size<240)return nullptr;
    auto d=s->databases;
    return d&&d->size>=sizeof(*d)&&d->version==1&&d->submit&&d->published&&d->copyRow?d:nullptr;
}
inline const HybridActorGroups* HybridGetActorGroups(const HybridServices* s) noexcept {
    if(!s||s->version!=1||s->size<232)return nullptr;
    auto p=s->actorGroups;
    return p&&p->size>=sizeof(*p)&&p->version==1&&p->registerGroups&&p->lookup?p:nullptr;
}
inline const HybridShortcuts* HybridGetShortcuts(const HybridServices* s) noexcept {
    if(!s || s->size<offsetof(HybridServices,shortcuts)+sizeof(s->shortcuts) || s->version!=1)return nullptr;
    auto k=s->shortcuts;
    return k && k->size>=sizeof(HybridShortcuts) && k->version==1 &&
        k->add && k->count && k->get && k->set && k->take ? k : nullptr;
}
inline const HybridResourceDestroy* HybridGetResourceDestroy(const HybridServices* s) noexcept {
    if(!s || s->size<offsetof(HybridServices,resourceDestroy)+sizeof(s->resourceDestroy) || s->version!=1)return nullptr;
    auto d=s->resourceDestroy;
    return d && d->size>=sizeof(*d) && d->version==1 && d->available && d->subscribe && d->unsubscribe?d:nullptr;
}
inline const HybridHostIdentity* HybridGetHostIdentity(const HybridServices* s) noexcept {
    if(!s || s->size<offsetof(HybridServices,hostIdentity)+sizeof(s->hostIdentity) || s->version!=1)return nullptr;
    auto h=s->hostIdentity;
    return h && h->version==1 && h->size>=sizeof(*h) && h->subscribePlayerInput && h->hostHookSnapshot?h:nullptr;
}
inline const HybridMapUpdate* HybridGetMapUpdate(const HybridServices* s) noexcept {
    if(!s || s->size<offsetof(HybridServices,mapUpdate)+sizeof(s->mapUpdate) || s->version!=1)return nullptr;
    auto m=s->mapUpdate;
    return m && m->size>=sizeof(*m) && m->version==1 && m->available && m->subscribe && m->unsubscribe?m:nullptr;
}
struct HybridHost {
    uint32_t size, abi;
    void* token;
    void (*complete)(void*, uint32_t success);
    HybridState (*state)(const char* id);
    HybridLog log; // requires size >= 40
    const HybridServices* services; // requires size >= 48
    uint32_t earlyOrder; // requires size >= 56, zero for normal startup
};
struct HybridPlugin {
    uint32_t size, abi;
    const char* id;
    const char* const* dependencies; // null terminated, ready required
    uint32_t (*start)(const HybridHost*);
};
using HybridQuery = const HybridPlugin* (*)();
using HybridBoot = uint32_t (*)(uint32_t, HybridLog);
using HybridRegister = uint32_t (*)(HybridQuery);
using HybridRun = void (*)();
static_assert(sizeof(HybridHost)==56 && offsetof(HybridServices,playerInput)==160 && offsetof(HybridServices,groundContact)==168 && offsetof(HybridServices,itemDefinitions)==176 && offsetof(HybridServices,gamepad)==184 && offsetof(HybridServices,shortcuts)==192 && offsetof(HybridServices,resourceDestroy)==200 && offsetof(HybridServices,hostIdentity)==208 && offsetof(HybridServices,mapUpdate)==216 && offsetof(HybridServices,actorGroups)==224 && offsetof(HybridServices,databases)==232 && sizeof(HybridServices)==240 && sizeof(HybridTasks)==56 && sizeof(HybridTaskContext)==32 && sizeof(HybridGameSettings)==48 && sizeof(HybridLifecycle)==32 && sizeof(HybridModInfo)==32 && sizeof(HybridRegistry)==40 && sizeof(HybridPlugin)==32);


static_assert(sizeof(HybridPaths)==64 && sizeof(HybridDiagnostics)==64 && sizeof(HybridDiagnosticSnapshot)==1096);
using HybridRegisterPackage = uint32_t (*)(HybridQuery,const wchar_t*);
static_assert(offsetof(HybridGameSettings,button)==8 && offsetof(HybridGameSettings,voiceLevel)==16);
static_assert(offsetof(HybridGameSettings,bgmLevel)==24 && offsetof(HybridGameSettings,seLevel)==32 &&
              offsetof(HybridGameSettings,controllerStyle)==40 && offsetof(HybridServices,settings)==72);
