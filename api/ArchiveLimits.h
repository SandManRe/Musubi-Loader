// SPDX-License-Identifier: MPL-2.0
#pragma once
namespace archiveLimits {
inline constexpr unsigned item = 384u << 20;
inline constexpr unsigned payload = 512u << 20;
inline constexpr unsigned chunk = 1u << 20;
// K300: 32 bytes + 65535 directory rows of 32 bytes, already aligned.
inline constexpr unsigned directory = 32u + 65535u * 32u;
inline constexpr unsigned object = payload + directory;
static_assert(object < 0x80000000u);
}
