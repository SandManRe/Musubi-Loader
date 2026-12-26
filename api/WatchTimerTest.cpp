// SPDX-License-Identifier: MPL-2.0
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "Api.cpp"
#include <thread>
#include <chrono>
#define CHECK(x) do{if(!(x)){printf("FAIL %d\n",__LINE__);return 2;}}while(0)
struct State {
 HANDLE entered=CreateEventW(nullptr,TRUE,FALSE,nullptr);
 HANDLE resume=CreateEventW(nullptr,TRUE,FALSE,nullptr);
 HybridInventoryTotal event{};
};
int main(){
 SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
 CHECK(MusubiBootV1(1,[](const char*,const char*){}));
 auto& a=entries["Test"];a.id="Test";a.state=Ready;
 auto inv=services.inventory;
 std::vector<unsigned char> bag(inventory::beginOffset+inventory::slots*inventory::stride);
 auto p=uintptr_t(bag.data());inventory::ownerField=uintptr_t(&p);
 auto s=bag.data()+inventory::beginOffset;s[0]=0xef;s[1]=0xcb;s[4]=3;
 State t;
 auto h=inv->onTotalChanged(&a,0xcbef,[](void* ctx,const HybridInventoryTotal* event){
  auto& t=*static_cast<State*>(ctx);t.event=*event;
  SetEvent(t.entered);WaitForSingleObject(t.resume,3000);
 },&t);
 CHECK(h);
 bool baseline=false;
 for(int i=0;i<200&&!baseline;++i){
  Sleep(10);
  std::lock_guard lock(inventory::sampling);
  if(inventory::rules[0]->bag==p){baseline=true;s[4]=1;}
 }
 CHECK(baseline&&WaitForSingleObject(t.entered,2000)==WAIT_OBJECT_0);
 CHECK(t.event.before==3&&t.event.after==1&&t.event.delta==-2);
 std::atomic<unsigned> result{};
 std::thread cleanup([&]{result=inv->remove(&a,h);});
 bool disarmed=false;
 for(int i=0;i<100&&!disarmed;++i){
  Sleep(5);std::shared_lock lock(inventory::mutex);disarmed=!inventory::armed;
 }
 bool waited=disarmed&&!result;
 SetEvent(t.resume);cleanup.join();
 CHECK(waited&&result==1&&!inventory::enabled);
 WaitForThreadpoolTimerCallbacks(inventory::totalTimer,TRUE);
 CloseThreadpoolTimer(inventory::totalTimer);
 CloseHandle(t.entered);CloseHandle(t.resume);
 puts("PASS real timer: 3 -> 1, remove waits for callback, no inventory hooks");
}
