// SPDX-License-Identifier: MPL-2.0
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once
#include <windows.h>
#include <array>
#include <charconv>
#include <map>
#include <string>
#include <string_view>
#include <vector>
namespace dependencies {
using Version=std::array<uint32_t,3>;
inline bool parse(std::string_view text,Version& v) {
    for (int i=0;i<3;++i) {
        if (text.empty()) return false;
        auto first=text.data(), end=first+text.size();
        auto [p,ec]=std::from_chars(first,end,v[i]);
        if (ec!=std::errc{} || (p-first>1 && *first=='0')) return false;
        if (i==2) return p==end;
        if (p==end || *p!='.') return false;
        text.remove_prefix(p-first+1);
    }
    return false;
}
inline std::string_view trim(std::string_view s) {
    auto a=s.find_first_not_of(" \t");
    return a==s.npos ? std::string_view{} : s.substr(a,s.find_last_not_of(" \t")-a+1);
}
// A range is a conjunction of numeric comparisons. No implicit version for old packages.
inline bool matches(std::string_view range,const Version* actual) {
    if (range=="*") return true;
    if (!actual || range.empty()) return false;
    while (!range.empty()) {
        auto end=range.find_first_of(" \t");
        auto part=range.substr(0,end);
        auto op=part.substr(0,part.find_first_not_of("<>="));
        Version target{};
        if (!parse(part.substr(op.size()),target)) return false;
        bool ok=(op.empty() || op=="=") ? *actual==target :
            op==">=" ? *actual>=target : op=="<=" ? *actual<=target :
            op==">" ? *actual>target : op=="<" && *actual<target;
        if (!ok) return false;
        if (end==range.npos) break;
        range=trim(range.substr(end));
    }
    return true;
}
struct Metadata {
    std::string version;
    Version numeric{};
    uint32_t earlyOrder{};
    uint32_t afterTimeoutMs{};
    std::map<std::string,std::string> after;
    std::map<std::string,std::string> ranges;
};
inline std::string utf8(const wchar_t* input) {
    int len=static_cast<int>(wcslen(input));
    int size=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,input,len,nullptr,0,nullptr,nullptr);
    std::string out(size,'\0');
    if (size) WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,input,len,out.data(),size,nullptr,nullptr);
    return out;
}
inline bool read(const wchar_t* file,const char* id,Metadata& meta) {
    std::vector<wchar_t> buffer(16384);
    bool declared=false;
    for (auto section:{L"Mod",L"Depends",L"After"}) {
        auto n=GetPrivateProfileSectionW(section,buffer.data(),static_cast<DWORD>(buffer.size()),file);
        bool main=wcscmp(section,L"Mod")==0;
        if (n>=buffer.size()-2 || (!n && main)) return false;
        for (auto p=buffer.data();p<buffer.data()+n;p+=wcslen(p)+1) {
            auto row=utf8(p);
            auto split=row.find('=');
            if (split==row.npos) return false;
            auto key=std::string(trim(std::string_view(row).substr(0,split)));
            auto value=trim(std::string_view(row).substr(split+1));
            if (key.empty()) return false;
            if (!wcscmp(section,L"After")) {
                if (value!="Ready" || !meta.after.emplace(key,value).second) return false;
            } else if (!main) {
                if (value.empty() || !meta.ranges.emplace(key,value).second) return false;
            } else if (!_stricmp(key.c_str(),"Id")) {
                if (declared || value!=id) return false;
                declared=true;
            } else if (!_stricmp(key.c_str(),"AfterTimeoutMs")) {
                if (meta.afterTimeoutMs || value.empty()) return false;
                auto end=value.data()+value.size();
                auto [last,ec]=std::from_chars(value.data(),end,meta.afterTimeoutMs);
                if (ec!=std::errc{} || last!=end || !meta.afterTimeoutMs) return false;
            } else if (!_stricmp(key.c_str(),"EarlyOrder") || !_stricmp(key.c_str(),"Order") || !_stricmp(key.c_str(),"Type")) return false;
            else if (!_stricmp(key.c_str(),"Version")) {
                if (!meta.version.empty() || !parse(value,meta.numeric)) return false;
                meta.version=value;
            }
        }
    }
    return true;
}
}
