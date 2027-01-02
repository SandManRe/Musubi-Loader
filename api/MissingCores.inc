// SPDX-License-Identifier: MPL-2.0
// Included inside dbHost. Only definitions are synthesized. No inventory writes.
namespace fallback {
struct Core {
    std::string owner;
    std::wstring en,cn,ja;
};
std::map<U,Core> declared; // immutable after boot, including all returned strings
using Set=std::set<U>;
std::atomic<std::shared_ptr<const Set>> active;
constexpr U textBase=0x7e0000;
bool blocked(U id){
    auto s=active.load();return s && s->contains(id);
}
const wchar_t* label(U key,U lang){
    if((key&0xffff0000u)!=textBase || !blocked(key&65535))return nullptr;
    auto i=declared.find(key&65535);
    if(i==declared.end())return nullptr;
    const auto& c=i->second;
    return (lang==0?c.ja:lang==13||lang==14?c.cn:c.en).c_str();
}
bool parse(const std::string& line,U& id,Core& c){
    auto p=line.find('=');
    if(!p||p>64||p+1>=line.size()||line[p+1]=='0')return false;
    auto owner=line.substr(0,p);
    if(owner.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-." )!=std::string::npos)return false;
    auto end=line.data()+line.size();
    auto result=std::from_chars(line.data()+p+1,end,id);
    if(result.ec!=std::errc{}||result.ptr!=end||!id||id>=65535)return false;
    std::wstring suffix(owner.begin(),owner.end());
    suffix+=L" #"+std::to_wstring(id);
    c={owner,L"[Disabled] "+suffix,L"[已停用] "+suffix,L"[無効] "+suffix};
    return true;
}
void load(const std::wstring& root) noexcept try {
    if(root.empty())return;
    auto path=std::filesystem::path(root)/L"MusubiMissingCores.txt";
    if(!std::filesystem::exists(path))return;
    if(!std::filesystem::is_regular_file(path)||std::filesystem::file_size(path)>8192){report("invalid missing-core list");return;}
    std::ifstream in(path,std::ios::binary);
    if(!in){report("missing-core list unavailable");return;}
    std::map<U,Core> next;Set duplicates;std::string line;
    while(std::getline(in,line)){
        if(line.ends_with('\r'))line.pop_back();
        if(line.empty()||line[0]=='#')continue;
        U key{};Core c;
        if(!parse(line,key,c)){report("ignored malformed missing-core declaration");continue;}
        if(!next.emplace(key,std::move(c)).second)duplicates.insert(key);
        if(next.size()>32){report("missing-core limit exceeded");return;}
    }
    for(auto k:duplicates){next.erase(k);report("ignored duplicate missing-core key");}
    if(in.eof() && !in.bad())declared.swap(next);
}catch(...){report("missing-core list rejected");}
U inert(void*,HybridTable t,U key,void* data,const void*,U width){
    auto r=static_cast<B*>(data);
    if(t==HybridTable::Species && width==20){
        if(get(r)!=4 || get(r+4)||get(r+8)||get(r+12)!=4473887)return 0;
        put(r,99);put(r+12,textBase+key);put(r+16,0);
        return 1;
    }
    if(t!=HybridTable::Item||width!=416||get(r)!=62571||r[4]!=33||(get(r+388)&65535)!=3343)return 0;
    put(r+388,(get(r+388)&0xffff0000u)|key);
    for(auto off:{232,236,280,284})put(r+off,0);
    return 1;
}
std::shared_ptr<const Set> stage(std::array<std::vector<Request>,4>& requests,Resource* const* rr,Index* const* tt){
    if(declared.empty())return {};
    Set selected;
    for(auto& [id,c]:declared){
        bool occupied=false;
        for(auto i:{2,3})for(auto& r:requests[i])if(r.key==id)occupied=true;
        if(occupied)continue;
        // A failed real registration may safely fall back, but never claim
        // a key requested by another owner, even if its batch failed.
        bool conflict=false;
        for(auto& client:clients)for(auto& r:client.rows)
            if(r.key==id && (r.table==HybridTable::Item||r.table==HybridTable::Species) &&
               client.entry->id && client.entry->id!=c.owner)conflict=true;
        if(conflict){report("missing-core ownership conflict");continue;}
        try{
            auto species=requests[2],items=requests[3];
            species.push_back({sizeof(Request),HybridTable::Species,3343,id,~0u,inert,nullptr});
            items.push_back({sizeof(Request),HybridTable::Item,62571,id,~0u,inert,nullptr});
            Edit s,i;
            s.prepare(2,rr[2],tt[2],species);
            i.prepare(3,rr[3],tt[3],items);
            selected.insert(id);
            requests[2].swap(species);requests[3].swap(items);
        }catch(...){report("missing-core validation failed; real registrations retained");}
    }
    if(selected.empty())return {};
    return std::make_shared<const Set>(std::move(selected));
}
}
