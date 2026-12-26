// SPDX-License-Identifier: MPL-2.0
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once
#include "GameSettings.h"
#include <cstring>
#include <mutex>
namespace roster {
using Result=HybridRosterResult;
constexpr uint32_t maxSlots=256; // bounded by the game's selection list
constexpr std::uintptr_t kResourceManager = 0x1E19C68;
constexpr std::uintptr_t kGuardianIndex = 0x1E96B38;
constexpr std::uintptr_t kResourceVtable = 0x15DB308;
constexpr std::size_t kRecordSize = 0x130;
constexpr std::uint32_t kNativeCount = 38;
constexpr std::size_t kTypeOffset = 0x30;
constexpr std::uint32_t kSohayaSlot = 34;
constexpr std::uint32_t kSohayaDisplayId = 134;



constexpr std::array<unsigned, kNativeCount> kOriginalIdsBySlot{
    0, 89, 338, 418, 357, 482, 368, 143, 90, 9, 292, 227, 309, 306, 393, 250, 293, 399, 505,
    115, 197, 186, 118, 335, 508, 40, 53, 273, 137, 367, 455, 37, 349, 420, 361, 398, 47, 4,
};

struct Database {
    std::uintptr_t resource{};
    std::uintptr_t data{};
    std::uintptr_t index{};
    std::uint32_t count{};
    bool operator==(const Database&) const = default;
};
using Rows = std::array<std::array<unsigned char, kRecordSize>, maxSlots>;
inline bool ReadBytes(std::uintptr_t address, void* destination, std::size_t length) {
    SIZE_T copied = 0;
    return address >= 0x10000 && ReadProcessMemory(GetCurrentProcess(),
        reinterpret_cast<const void*>(address), destination, length, &copied) && copied == length;
}

template <class Value>
bool Read(std::uintptr_t address, Value& value) {
    return ReadBytes(address, &value, sizeof(value));
}

inline bool LocateDatabase(std::uintptr_t game, Database& result) {
    std::uintptr_t manager = 0;
    std::uintptr_t vtable = 0;
    return Read(game + kResourceManager, manager) && Read(manager + 0x70, result.resource) &&
        Read(result.resource, vtable) && vtable == game + kResourceVtable &&
        Read(result.resource + 0x428, result.data) && Read(game + kGuardianIndex, result.index) &&
        Read(result.index, result.count) &&
        result.count != 0;
}
inline std::uint32_t RowWord(const Rows::value_type& row, std::size_t offset) {
    std::uint32_t word = 0;
    std::memcpy(&word, row.data() + offset, sizeof(word));
    return word;
}

inline bool CaptureRows(std::uintptr_t game, Database& database, Rows& rows, std::uint32_t wantedCount) {
    Database before{};
    std::uint32_t dataCount = 0;
    if (!LocateDatabase(game, before) || before.count != wantedCount ||
        !Read(before.data + 4, dataCount) || dataCount != before.count) {
        return false;
    }
    const auto length = before.count * kRecordSize;
    Rows repeated{};
    if (!ReadBytes(before.data + 8, rows.data(), length) ||
        !ReadBytes(before.data + 8, repeated.data(), length) ||
        std::memcmp(rows.data(), repeated.data(), length) != 0 ||
        RowWord(rows[1], 0) != 101 || RowWord(rows[2], 0) != 102 ||
        RowWord(rows[kSohayaSlot], 0) != kSohayaDisplayId) {
        return false;
    }
    Database after{};
    if (!LocateDatabase(game, after) || before != after) {
        return false;
    }
    database = before;
    return true;
}

using GuardianIds = std::array<std::uint32_t, maxSlots>;

inline bool ReadIndex(const Database& database, GuardianIds& ids) {
    struct Entry {
        std::uint32_t id;
        std::uint32_t slot;
    };
    struct IndexHeader {
        std::uint32_t count;
        std::uint32_t emptyKey;
        std::uintptr_t begin;
        std::uintptr_t end;
    };
    static_assert(sizeof(IndexHeader) == 24);
    IndexHeader header{};
    std::array<Entry, 512> entries{};
    if (!Read(database.index, header) || header.count != database.count ||
        header.count > ids.size() || header.emptyKey != UINT32_MAX ||
        header.begin < 0x10000 || header.end <= header.begin) {
        return false;
    }
    const auto byteCount = header.end - header.begin;
    if (byteCount > sizeof(entries) || byteCount % sizeof(Entry) != 0 ||
        !ReadBytes(header.begin, entries.data(), byteCount)) {
        return false;
    }
    unsigned occupied = 0;
    ids.fill(UINT32_MAX);
    for (std::size_t i = 0; i < byteCount / sizeof(Entry); ++i) {
        const auto [id, slot] = entries[i];
        if (id == header.emptyKey) {
            continue;
        }
        if (slot >= header.count || ids[slot] != UINT32_MAX || (id == 0) != (slot == 0)) {
            return false;
        }
        for (std::uint32_t slotId : ids) {
            if (slotId == id) {
                return false;
            }
        }
        ids[slot] = id;
        ++occupied;
    }
    return occupied == header.count &&
        std::memcmp(ids.data(), kOriginalIdsBySlot.data(), sizeof(kOriginalIdsBySlot)) == 0;
}
struct Snapshot {
    Database db{};
    std::array<HybridGuardianInfo,maxSlots-1> items{};
};
inline Result capture(uintptr_t game,Snapshot& out){
    Database db{};
    if(!LocateDatabase(game,db)) return Result::NotReady;
    if(db.count>maxSlots) return Result::Unsupported;
    if(db.count<kNativeCount) return Result::Updating;
    GuardianIds ids{},again{};
    Rows rows{};
    if(!ReadIndex(db,ids)) return Result::InvalidData;
    if(!CaptureRows(game,out.db,rows,db.count) || db!=out.db ||
       !ReadIndex(db,again) || ids!=again) return Result::Updating;
    for(uint32_t i=1;i<db.count;++i){
        auto& e=out.items[i-1];
        e={ids[i],RowWord(rows[i],0),RowWord(rows[i],0x1C),RowWord(rows[i],kTypeOffset)};
        if(!e.displayId || e.type>2) return Result::InvalidData;
    }
    Database last{};
    return LocateDatabase(game,last) && last==db ? Result::Ready : Result::Updating;
}
struct Reader {
    std::mutex lock;
    Snapshot last{};
    uint64_t version{};
    Result copy(uintptr_t game,HybridGuardianInfo* buffer,uint32_t capacity,uint32_t* count,uint64_t* revision){
        if(!count || !revision || (!buffer && capacity)) return Result::InvalidArgument;
        *count=0;
        *revision=0;
        if(!game) return Result::Unsupported;
        std::lock_guard guard(lock);
        Snapshot next{};
        auto result=capture(game,next);
        if(result!=Result::Ready) return result;
        *count=next.db.count-1;
        auto bytes=*count*sizeof(HybridGuardianInfo);
        if(next.db!=last.db || std::memcmp(next.items.data(),last.items.data(),bytes)){
            last=next;
            ++version;
        }
        *revision=version;
        if(capacity<*count) return Result::BufferTooSmall;
        std::memcpy(buffer,last.items.data(),bytes);
        return Result::Ready;
    }
};
inline Result copyRoster(HybridGuardianInfo* buffer,uint32_t capacity,uint32_t* count,uint64_t* revision){
    static const auto game=settings::verifiedGame();
    static Reader reader;
    return reader.copy(game,buffer,capacity,count,revision);
}
inline const HybridGuardians service{sizeof(HybridGuardians),1,copyRoster};
}
