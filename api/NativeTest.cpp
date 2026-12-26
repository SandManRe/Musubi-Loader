// SPDX-License-Identifier: MPL-2.0
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "Api.cpp"
#define CHECK(x) do{if(!(x)){printf("FAIL %d\n",__LINE__);return 2;}}while(0)
int main(){
 SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
 CHECK(MusubiBootV1(1,[](const char*,const char*){}));
 auto& e=entries["NativeTest"];e.id="NativeTest";e.state=Accepted;
 auto& f=entries["Other"];f.id="Other";f.state=Accepted;
 auto a=services.nativeRoutes;using R=HybridNativeRule;
 CHECK(a->size==128&&offsetof(HybridNativeRoutes,addRules)==112);
 R r[]={{sizeof(R),0xcbef,[](uint32_t){return 1u;}},
 {sizeof(R),555871,nullptr,[](uint32_t){return L"";}},
 {sizeof(R),3168,nullptr,nullptr,[](uint64_t actor,uint32_t id){return actor==42?id+1:id;}}};
 CHECK(a->addRules(&e,r,3));
 R dup[]={r[0],r[1]};dup[0].key=1;
 CHECK(!a->addRules(&f,dup,2)&&nativeRules::registered.size()==3);
 CHECK(a->addRules(&f,dup,1));
 static unsigned seen{},calls{};static HybridUseContext context{sizeof context};
 CHECK(motion::add(&e,[](void*,const HybridMotionRequest* q){seen=q->actionId;},nullptr,0));
 CHECK(nativeRoutes::claim());
 nativeRoutes::active=7;
 nativeRoutes::native.request=[](void*,uint32_t,int32_t,uint32_t,uint8_t)->uint8_t{++calls;nativeRoutes::currentUse(&context);return 1;};
 nativeRoutes::native.text=[](void*,uint32_t){return L"original";};
 motion::original=[](void*,uint32_t id,uintptr_t)->uintptr_t{return id;};
 uintptr_t m[512]{};m[10]=42;
 auto use=[&](unsigned id){return nativeRoutes::request(m,id,1,1,0);};
 CHECK(use(0xcbef)&&calls==1&&context.sequence&&context.item==0xcbef&&context.actor==42);CHECK(!a->currentUse(&context));
 change(f,Failed);change(e,Ready);
 CHECK(!use(0xcbef)&&calls==1&&use(1)&&calls==2);
 CHECK(!*nativeRoutes::text(m,555871)&&*nativeRoutes::text(m,42)==L'o');
 CHECK(motion::dispatch(m,3168,0)==3169&&seen==3168);
 m[10]=0;CHECK(motion::dispatch(m,3168,0)==3168);
 CHECK(!a->addRules(&e,r,1));
 change(e,Failed);CHECK(use(0xcbef)&&calls==3&&nativeRules::registered.empty());
 puts("PASS native policy lifecycle, conflict, request, text, motion");
}
