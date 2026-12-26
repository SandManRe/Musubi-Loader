// SPDX-License-Identifier: MPL-2.0
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "Api.cpp"
#define CHECK(x) do{if(!(x)){printf("FAIL %d\n",__LINE__);return 2;}}while(0)
int main(){
 SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
 CHECK(MusubiBootV1(1,[](const char*,const char*){}));
 auto& e=entries["ReadTest"];e.id="ReadTest";e.state=Accepted;
 auto inv=services.inventory;using R=HybridInventoryResult;
 CHECK(inv->size==96&&inv->prepareReadOnly(&e)==R::Unsupported);
 CHECK(!inventory::enabled&&inventory::rules.empty());
 std::vector<unsigned char> bag(inventory::beginOffset+inventory::slots*inventory::stride);
 auto p=uintptr_t(bag.data());inventory::ownerField=uintptr_t(&p);
 CHECK(inv->prepareReadOnly(&e)==R::Ok);
 auto s=bag.data()+inventory::beginOffset;s[0]=0xf1;s[1]=0xfe;s[4]=1;
 uint32_t n{};
 CHECK(inv->getQuantity(0xfef1,&n)==R::Ok&&n==1);
 CHECK(inv->getSlots(0xfef1,nullptr,0,&n)==R::Ok&&n==1);
 s[4]=0;CHECK(inv->getQuantity(0xfef1,&n)==R::Ok&&!n);
 CHECK(!inventory::enabled&&inventory::rules.empty()&&!inventory::nextClear&&!inventory::nextWrite);
 puts("PASS read-only queries: no filters or inventory detours");
}
