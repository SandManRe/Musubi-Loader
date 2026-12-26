// SPDX-License-Identifier: MPL-2.0
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#define MUSUBI_TEST_MANUAL_SAMPLE
#include "Api.cpp"
#define CHECK(x) do{if(!(x)){printf("FAIL %d\n",__LINE__);return 2;}}while(0)
using Total=HybridInventoryTotal;
using Rows=std::vector<Total>;
void collect(void* p,const Total* e){static_cast<Rows*>(p)->push_back(*e);}
int main(){
 SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
 CHECK(MusubiBootV1(1,[](const char*,const char*){}));
 auto& a=entries["A"];a.id="A";a.state=Accepted;
 auto& b=entries["B"];b.id="B";b.state=Ready;
 auto inv=services.inventory;
 std::vector<unsigned char> bag(inventory::beginOffset+inventory::slots*inventory::stride);
 auto p=uintptr_t(bag.data());inventory::ownerField=uintptr_t(&p);
 auto put=[&](unsigned i,uint16_t id,uint16_t n){
  auto s=bag.data()+inventory::beginOffset+i*inventory::stride;
  memcpy(s,&id,2);memcpy(s+4,&n,2);
 };
 Rows x,y,z;constexpr auto id=0xcbef;
 auto sample=inventory::sampleTotals;
 CHECK(!inv->onTotalChanged(&a,0,collect,&x)&&!inv->onTotalChanged(&a,65535,collect,&x));
 auto h=inv->onTotalChanged(&a,id,collect,&x);
 CHECK(h&&!inventory::armed&&!inv->onTotalChanged(&a,id,collect,&x));
 auto k=inv->onTotalChanged(&b,id,collect,&y);
 auto j=inv->onTotalChanged(&a,0xfef1,collect,&z);
 CHECK(k&&j&&inventory::armed&&!inv->remove(&b,h));
 sample();put(1,id,3);put(399,id,2);sample();
 CHECK(x.empty()&&y.size()==1&&y[0].before==0&&y[0].after==5&&y[0].delta==5);
 a.state=Ready;inventory::changed(a);sample();CHECK(x.empty());
 put(1,id,5);put(399,0,0);put(4,99,10);sample();CHECK(x.empty()&&y.size()==1);
 put(1,id,4);sample();CHECK(x.size()==1&&x[0].delta==-1&&y.size()==2&&z.empty());
 put(1,0xfef1,1);sample();CHECK(x.back().after==0&&z.size()==1&&z[0].after==1);
 p=0;sample();p=uintptr_t(bag.data());put(1,id,9);sample();
 CHECK(x.size()==2&&z.size()==1);
 CHECK(inv->remove(&a,h)&&!inv->remove(&a,h));
 put(1,id,8);sample();CHECK(x.size()==2&&y.back().after==8);
 a.state=Failed;inventory::changed(a);CHECK(!inv->remove(&a,j));
 CHECK(inv->remove(&b,k)&&!inventory::armed&&inventory::rules.empty()&&!inventory::enabled);
 puts("PASS totals: baseline, ready, add, merge, remove, replace, gap, isolation, cleanup");
}
