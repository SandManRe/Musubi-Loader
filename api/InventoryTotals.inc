// SPDX-License-Identifier: MPL-2.0
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

// Included in inventory. One shared read-only sampler for all Ready subscribers.
PTP_TIMER totalTimer{};
bool armed{};
std::mutex sampling;
void sampleTotals(){
 std::unique_lock once(sampling,std::try_to_lock);
 if(!once)return;
 std::vector<Handle> pending;
 {
  std::shared_lock lock(mutex);
  for(auto& r:rules)if(r->total&&r->active)pending.push_back(r);
 }
 if(pending.empty())return;
 Snapshot data;
 auto bag=owner();
 auto status=bag?snapshot(data):Result::NotReady;
 if(status!=Result::Ok||owner()!=bag){
  if(status!=Result::Updating||owner()!=bag)
   for(auto& r:pending)r->bag=0;
  return;
 }
 const auto tick=GetTickCount64();
 for(auto& r:pending){
  uint32_t now=0;
  for(auto& s:data)if(s.itemId==r->id)now+=s.quantity;
  if(r->bag!=bag){r->bag=bag;r->last=now;continue;}
  if(now==r->last)continue;
  HybridInventoryTotal event{sizeof event,r->id,r->last,now,int32_t(now)-int32_t(r->last),0,tick};
  r->last=now;
  {
   std::shared_lock lock(mutex);
   if(!r->active)continue;
   ++r->calls;
  }
  notifyingTotal=true;
  try{r->total(r->ctx,&event);}catch(...){}
  notifyingTotal=false;
  if(--r->calls==0)r->calls.notify_all();
 }
}
void CALLBACK totalsTick(PTP_CALLBACK_INSTANCE,void*,PTP_TIMER) noexcept{
 try{sampleTotals();}catch(...){}
}
// mutex held. Never wait for a worker while holding owner or registry locks.
void refreshTotals(){
 if(!totalTimer)return;
 bool want=false;
 for(auto& r:rules)if(r->total&&r->active){want=true;break;}
 if(want==armed)return;
 armed=want;
 if(want){
  FILETIME due{0xffffffffu,0xffffffffu};
#ifndef MUSUBI_TEST_MANUAL_SAMPLE
  SetThreadpoolTimer(totalTimer,&due,250,0);
#endif
 }else SetThreadpoolTimer(totalTimer,nullptr,0,0);
}
uint64_t watchTotal(void* token,uint32_t id,HybridTotalObserver callback,void* ctx)try{
 if(!callback||!validId(id)||inside||notifyingTotal||prepareReadOnly(token)!=Result::Ok)return 0;
 std::lock_guard guard(gate);
 auto e=live(token);if(!e)return 0;
 std::unique_lock lock(mutex);
 if(rules.size()>=1024)return 0;
 for(auto& r:rules)if(r->total&&r->id==id&&r->owner==e)return 0;
 if(!totalTimer)totalTimer=CreateThreadpoolTimer(totalsTick,nullptr,nullptr);
 if(!totalTimer)return 0;
 auto r=std::make_shared<Rule>();
 r->owner=e;r->id=id;r->ctx=ctx;r->total=callback;r->active=e->state==Ready;
 r->handle=(uint64_t(3)<<62)|++serial;
 rules.push_back(r);refreshTotals();return r->handle;
}catch(...){return 0;}
