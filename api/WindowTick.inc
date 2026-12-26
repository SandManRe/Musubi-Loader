// SPDX-License-Identifier: MPL-2.0
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

// Synchronous notification before the native UI update. No window pointers escape.
namespace windowTick {
constexpr auto site=hookQuery::sites[11];
static_assert(site.rva==0xf31df0);
using Original=void(__fastcall*)(uintptr_t,uintptr_t);
Original original{};
Entry owner{};
struct Watch {Entry* entry;HybridWindowObserver fn;void* context;};
using List=std::vector<Watch>;
List pending;
std::atomic<std::shared_ptr<const List>> snapshot;
std::mutex setup;
bool installed{};
void changed(Entry& e){
 if(e.state!=Ready&&e.state!=Failed&&e.state!=Blocked)return;
 if(std::none_of(pending.begin(),pending.end(),[&](auto& w){return w.entry==&e;}))return;
 if(e.state!=Ready)std::erase_if(pending,[&](auto& w){return w.entry==&e;});
 auto next=std::make_shared<List>();
 for(auto& w:pending)if(w.entry->state==Ready)next->push_back(w);
 snapshot.store(next);
}
void __fastcall dispatch(uintptr_t window,uintptr_t context){
 static thread_local bool notifying{};
 if(!notifying){
  notifying=true;
  auto list=snapshot.load();
  if(list)for(auto& w:*list)try{w.fn(w.context);}catch(...){}
  notifying=false;
 }
 original(window,context);
}
bool attach(){
 std::lock_guard guard(inventory::setupMutex);
 auto base=settings::verifiedGame();
 unsigned char bytes[site.length]{};
 if(!base||!inventory::read(base+site.rva,bytes,sizeof bytes)||memcmp(bytes,site.expected,sizeof bytes))return false;
 auto status=MH_Initialize();
 if(status!=MH_OK&&status!=MH_ERROR_ALREADY_INITIALIZED)return false;
 auto target=reinterpret_cast<void*>(base+site.rva);
 if(MH_CreateHook(target,(void*)dispatch,(void**)&original)!=MH_OK)return false;
 if(MH_EnableHook(target)==MH_OK)return true;
 MH_RemoveHook(target);return false;
}
uint32_t subscribe(void* token,HybridWindowObserver fn,void* ctx,bool (*install)())try{
 if(!fn)return 0;
 std::lock_guard guard(setup);
 std::unique_lock lock(gate);
 auto e=live(token);
 if(!e)return 0;
 if(!installed){
  if(hooks.contains(site.point))return 0;
  owner.id="HybridAPI";owner.state=Ready;
  hooks.emplace(site.point,&owner);
  lock.unlock();
  bool ok=false;
  try{ok=install();}catch(...){}
  lock.lock();
  if(!ok)hooks.erase(site.point);
  installed=ok;dirtySnapshot();
  if(!ok||live(token)!=e)return 0;
 }
 for(auto& w:pending)if(w.entry==e&&w.fn==fn&&w.context==ctx)return 0;
 pending.push_back({e,fn,ctx});changed(*e);
 return 1;
}catch(...){return 0;}
uint32_t observe(void* token,HybridWindowObserver fn,void* ctx){
 return subscribe(token,fn,ctx,attach);
}
}
