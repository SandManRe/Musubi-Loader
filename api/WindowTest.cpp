// SPDX-License-Identifier: MPL-2.0
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "Api.cpp"
#define CHECK(x) do{if(!(x)){printf("FAIL %d\n",__LINE__);return 2;}}while(0)
int main(){
 SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
 CHECK(MusubiBootV1(1,[](const char*,const char*){}));
 auto& a=entries["A"];a.id="A";a.state=Accepted;
 auto& b=entries["B"];b.id="B";b.state=Starting;
 static int installs{},first{},second{},originals{};static bool correct=true;
 auto install=[](){++installs;return true;};
 auto watch=[](void* p){++*static_cast<int*>(p);if(first==1)windowTick::dispatch(4,9);throw 42;};
 auto other=[](void*){++second;};
 windowTick::original=[](uintptr_t w,uintptr_t c){++originals;if(w!=4||c!=9)correct=false;};
 CHECK(!windowTick::subscribe(&a,watch,&first,[](){return false;}));
 CHECK(!hooks.contains("CommonWindowTick"));
 CHECK(windowTick::subscribe(&a,watch,&first,install));
 auto add=services.nativeRoutes->observeCommonWindow;
 CHECK(!add(&a,watch,&first)&&add(&b,other,nullptr));
 windowTick::dispatch(4,9);CHECK(!first&&!second&&originals==1);
 change(a,Ready);change(b,Ready);
 windowTick::dispatch(4,9);CHECK(first==1&&second==1&&originals==3);
 change(a,Failed);windowTick::dispatch(4,9);CHECK(first==1&&second==2&&originals==4);
 change(b,Blocked);windowTick::dispatch(4,9);
 CHECK(first==1&&second==2&&originals==5&&installs==1&&correct&&windowTick::pending.empty());
 puts("PASS window observer failure rollback, shared install, Ready, duplicate, recursion, exception, cleanup, forwarding");
}
