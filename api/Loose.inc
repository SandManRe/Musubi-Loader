// SPDX-License-Identifier: MPL-2.0
// Included within archives::cache. Only explicit declarations change routing.
void selectRoute(Record& r,std::string& base){
    if(base!="loose-model"&&base!="loose-texture")return;
    const auto kind=base=="loose-model"?Mode::LooseModel:Mode::LooseTexture;
    check(r.mode==Mode::NativeAdd||r.mode==kind,"loose-mode");
    r.mode=kind;
    base="-";
}
bool portableLeaf(const std::string& part){
    if(part.empty()||part.front()=='.'||part.back()=='.'||
       part.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.-")!=std::string::npos)return false;
    auto stem=normalize(part.c_str());
    if(auto dot=stem.find('.');dot!=std::string::npos)stem.resize(dot);
    return stem!="/CON"&&stem!="/PRN"&&stem!="/AUX"&&stem!="/NUL"&&
        !(stem.size()==5&&(stem.starts_with("/COM")||stem.starts_with("/LPT"))&&stem[4]>='0'&&stem[4]<='9');
}
std::string looseRoute(const fs::path& mod,const std::string& file,Mode kind){
    const auto mods=fs::path(paths::root)/L"mods";
    check(mod.parent_path()==mods,"loose-directory");
    plain(mods,true);plain(mod,true);
    auto folder=mod.filename().wstring();
    check(folder.size()<=128&&std::all_of(folder.begin(),folder.end(),[](wchar_t c){return c<128;}),"loose-folder");
    std::string leaf;
    for(wchar_t c:folder)leaf.push_back(static_cast<char>(c));
    check(portableLeaf(leaf)&&portableLeaf(file),"loose-filename");
    auto name=normalize(file.c_str());
    check(name.ends_with(kind==Mode::LooseModel?".MDLTEXPK":".G1T"),"loose-type");
    auto route="mods/"+leaf+"/resources/"+file;
    check(route.size()<=240,"loose-path-length");
    return route;
}
void pinLoose(Plan& plan,const Source& src,const std::map<std::string,Origin>& names,std::set<std::string>& routes){
    const auto& r=*src.record;
    auto key=normalize(r.loose.c_str());
    check(!names.contains(key)&&!plan.sources.contains(key)&&routes.insert(key).second,"loose-path-collision");
    check(src.path==fs::path(paths::root)/r.loose,"loose-source");
    auto pin=std::make_unique<InputFile>(src.path);
    check(pin->size()==r.bytes,"source-changed");
    streamItem(src.path,0,r.bytes,true,r.digest,plan.scratch,[](const unsigned char*,U){});
    plan.pins.push_back(std::move(pin));
}
