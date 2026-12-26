// SPDX-License-Identifier: MPL-2.0
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

namespace nativeRules {
using Rule=HybridNativeRule;
enum Kind {Guard,Text,Motion};
struct Binding {Entry* owner; Rule rule;};
using Map=std::map<std::pair<Kind,uint32_t>,Binding>;
Map registered;
std::atomic<std::shared_ptr<const Map>> snapshot;
bool needsMotion(){
 for(auto& [k,b]:registered)if(k.first==Motion)return true;
 return false;
}
void changed(Entry& e){
 if(e.state!=Ready&&e.state!=Failed&&e.state!=Blocked)return;
 if(!std::any_of(registered.begin(),registered.end(),[&](auto& p){return p.second.owner==&e;}))return;
 if(e.state!=Ready)std::erase_if(registered,[&](auto& p){return p.second.owner==&e;});
 auto next=std::make_shared<Map>();
 for(auto& [key,b]:registered)if(b.owner->state==Ready)next->emplace(key,b);
 snapshot.store(next);
}
// Register before the caller becomes Ready. All-or-none. No owner priority.
uint32_t add(void* token,const Rule* rules,uint32_t n)try{
 if(!rules||!n||n>1024)return 0;
 std::lock_guard lock(gate);
 auto e=live(token);
 if(!e||e->state==Ready)return 0;
 auto next=registered;
 for(uint32_t i=0;i<n;i++){
  auto& r=rules[i];
  if(r.size!=sizeof r||!r.key||int(!!r.denyRequest)+int(!!r.fallbackText)+int(!!r.selectMotion)!=1)return 0;
  Kind k=r.denyRequest?Guard:r.fallbackText?Text:Motion;
  if(!next.emplace(std::make_pair(k,r.key),Binding{e,r}).second)return 0;
 }
 registered.swap(next);return 1;
}catch(...){return 0;}
Rule find(Kind k,uint32_t id){
 auto table=snapshot.load();if(!table)return {};
 auto i=table->find({k,id});return i==table->end()?Rule{}:i->second.rule;
}
bool denied(uint32_t item){
 auto fn=find(Guard,item).denyRequest;if(!fn)return false;
 static thread_local bool inside{};
 if(inside)return true;
 struct Reset{~Reset(){inside=false;}} reset;
 inside=true;
 try{return fn(item)!=0;}catch(...){return true;}
}
const wchar_t* text(uint32_t key){
 auto fn=find(Text,key).fallbackText;
 try{return fn?fn(key):nullptr;}catch(...){return nullptr;}
}
uint32_t motion(void* m,uint32_t id){
 auto fn=find(Motion,id).selectMotion;if(!fn)return id;
 uintptr_t actor{};
 if(!inventory::read(uintptr_t(m)+0x50,&actor,sizeof actor)||!actor)return id;
 try{auto out=fn(actor,id);return out?out:id;}catch(...){return id;}
}
}
