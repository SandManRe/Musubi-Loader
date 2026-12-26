// SPDX-License-Identifier: MPL-2.0
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

// Included in Api.cpp. Paths are owned by the host. No directory is created.
namespace paths {
namespace fs=std::filesystem;
std::wstring root,mods;
const wchar_t* value(const std::wstring& s) { return s.empty()?nullptr:s.c_str(); }
void init() noexcept {
    try {
        std::wstring exe(32768,L'\0');
        DWORD n=GetModuleFileNameW(nullptr,exe.data(),static_cast<DWORD>(exe.size()));
        if (!n || n>=exe.size()) return;
        exe.resize(n);
        root=fs::path(exe).parent_path().native();
        mods=(fs::path(root)/L"mods").native();
    } catch (...) { root.clear(); mods.clear(); }
}
const wchar_t* documentsDir() {
    static const auto dir=[] {
        std::wstring result;
        PWSTR folder=nullptr;
        if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Documents,KF_FLAG_DONT_VERIFY,nullptr,&folder))) {
            try { result=(fs::path(folder)/L"KoeiTecmo"/L"NIOH2").native(); } catch (...) {}
        }
        CoTaskMemFree(folder);
        return result;
    }();
    return value(dir);
}
void record(Entry& e,const wchar_t* file) noexcept {
    try {
        auto path=fs::absolute(file).lexically_normal();
        e.manifest=path.native();
        e.directory=path.parent_path().native();
        wchar_t name[260]{};
        auto n=GetPrivateProfileStringW(L"Mod",L"Entry",L"",name,260,path.c_str());
        if (n && n<259 && !wcspbrk(name,L":/\\") && !_wcsicmp(fs::path(name).extension().c_str(),L".dll"))
            e.entryFile=(path.parent_path()/name).native();
    } catch (...) { e.manifest.clear(); e.directory.clear(); e.entryFile.clear(); }
}
const wchar_t* field(void* token,std::wstring Entry::*key) {
    std::lock_guard lock(gate);
    for (auto& [_,e]:entries) if (&e==token) return value(e.*key);
    return nullptr;
}
const wchar_t* find(const char* id) {
    if (!valid(id)) return nullptr;
    std::lock_guard lock(gate);
    auto i=entries.find(id);
    return i==entries.end()?nullptr:value(i->second.directory);
}
const HybridPaths table{sizeof(HybridPaths),1,[]{return value(root);},[]{return value(mods);},
    [](void* t){return field(t,&Entry::directory);},[](void* t){return field(t,&Entry::entryFile);},
    [](void* t){return field(t,&Entry::manifest);},find,documentsDir};
}
