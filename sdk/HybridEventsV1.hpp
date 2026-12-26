// SPDX-License-Identifier: MIT
// Copyright (c) 2026 SandManRe

#pragma once
#include <cstdint>
namespace hybrid14 {
inline constexpr char pickupPoint[]="PickupDecision.v1", pickupTopic[]="hook/PickupDecision.v1";
inline constexpr char inputPoint[]="PlayerInput.v1", inputTopic[]="hook/PlayerInput.v1";
// Synchronous, borrowed snapshots. No veto, no inventory result.
enum : uint32_t { Kind=1, Item=2, Rarity=4 };
struct PickupDecision {
    uint64_t tick;
    uint32_t flags,kind;
    uint16_t item;
    uint8_t rarity,reserved[5];
};
struct PlayerInput { uint64_t tick,trigger,held; };
static_assert(sizeof(PlayerInput)==24 && sizeof(PickupDecision)==24);
}
