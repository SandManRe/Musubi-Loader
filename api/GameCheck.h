// SPDX-License-Identifier: MPL-2.0
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once
#include <bcrypt.h>
#include <array>
#include <fstream>
#include <filesystem>
namespace game {
namespace fs=std::filesystem;
inline constexpr const char* gameHash = "D8AEDF1A5BA4D5BD5DC5CB84904C60988AD1574C06ED214D254FD0C673AA39A7";
inline std::string digest(const fs::path& file) {
    std::ifstream f(file,std::ios::binary);
    if (!f) return {};
    BCRYPT_HASH_HANDLE h{};
    if (BCryptCreateHash(BCRYPT_SHA256_ALG_HANDLE,&h,nullptr,0,nullptr,0,0)<0) return {};
    std::array<unsigned char,16384> buf;
    unsigned char bytes[32];
    bool ok = true;
    while (f.read(reinterpret_cast<char*>(buf.data()),buf.size()) || f.gcount()) {
        if (BCryptHashData(h,buf.data(),static_cast<ULONG>(f.gcount()),0)<0) {
            ok=false;
            break;
        }
    }
    ok = ok && f.eof() && BCryptFinishHash(h,bytes,sizeof bytes,0)>=0;
    BCryptDestroyHash(h);
    if (!ok) return {};
    std::string hex;
    for (auto b : bytes) {
        constexpr char digits[]="0123456789ABCDEF";
        hex += digits[b>>4];
        hex += digits[b&15];
    }
    return hex;
}

}
