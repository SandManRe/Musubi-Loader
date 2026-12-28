// SPDX-License-Identifier: MPL-2.0
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "Api.cpp"
#define CHECK(x) do{if(!(x)){printf("FAIL %d\n",__LINE__);return 2;}}while(0)
int main(){
 SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
 CHECK(MusubiBootV1(1,[](const char*,const char*){}));
 const auto opts=services.settings;
 CHECK(opts && opts->version==1 && opts->size==48);
 CHECK(opts->voiceLevel()==-1 && opts->bgmLevel()==-1 && opts->seLevel()==-1 && opts->controllerStyle()==-1);
 for(unsigned i=0;i<=10;i++)CHECK(settings::level(i)==int(i));
 CHECK(settings::level(11)==-1 && settings::level(UINT32_MAX)==-1);
 CHECK(settings::style(0)==0 && settings::style(1)==1 && settings::style(2)==-1 && settings::style(UINT32_MAX)==-1);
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
 auto& padOwner=entries["PadFixture"];padOwner.id="PadFixture";padOwner.state=Accepted;
 auto pads=services.gamepad;
 CHECK(services.size>=192&&pads&&pads->version==1);
 static unsigned capture{},events{},cancelled{},outputs{};
 using P=HybridPadPhase;
 auto gesture=[](void*,uint32_t,HybridPadState* s,uint32_t rc,uint32_t reset){
    ++events;cancelled=reset;s->buttons&=~0x10;s->packet++;return rc;
 };
 CHECK(!pads->bind(nullptr,P::Gesture,gesture,nullptr));
 CHECK(pads->bind(&padOwner,P::Gesture,gesture,nullptr));
 CHECK(pads->bind(&padOwner,P::Gesture,gesture,nullptr));
 CHECK(!pads->bind(&padOwner,P::Gesture,gesture,&padOwner));
 CHECK(pads->bind(&padOwner,P::Output,[](void*,uint32_t,HybridPadState* s,uint32_t rc,uint32_t){
    ++outputs;s->buttons|=0x20;return rc;},nullptr));
 CHECK(pads->bind(&padOwner,P::Capture,[](void*,uint32_t,HybridPadState*,uint32_t,uint32_t){return capture;},nullptr));
 HybridPadState pad{1,0x10,4};
 CHECK(gamepad::dispatch(0,pad,0)==0 && !events && pad.buttons==0x10);
 change(padOwner,Ready);
 CHECK(!gamepad::dispatch(0,pad,0)&&events==1&&!cancelled&&outputs==1&&pad.buttons==0x20&&pad.packet==2&&pad.lt==4);
 capture=1;pad.buttons=0x10;
 CHECK(!gamepad::dispatch(0,pad,0)&&cancelled&&pad.buttons==0x30&&pad.packet==2);
 capture=2;
 auto fn=reinterpret_cast<gamepad::Reader>(GetProcAddress(GetModuleHandleW(L"xinput1_4.dll"),"XInputGetState"));
 CHECK(fn && !fn(0,&pad) && events==3 && cancelled && !pad.buttons && !pad.lt && outputs==2);
 capture=0;
 CHECK(gamepad::dispatch(0,pad,1167)==1167 && cancelled && events==4);
 change(padOwner,Failed);
 CHECK(!gamepad::dispatch(0,pad,0)&&events==4);
 puts("PASS Musubi gamepad: XInput, phase order, duplicate, lifecycle, capture, disconnect");
 using Kind=HybridShortcutKind;using Mode=HybridShortcutMode;using Result=HybridShortcutResult;
 auto& menuMod=entries["PadMenu"];menuMod.id="PadMenu";menuMod.state=Ready;
 auto& travelMod=entries["PadTravel"];travelMod.id="PadTravel";travelMod.state=Ready;
 auto keys=HybridGetShortcuts(&services);
 auto oldHost=services;
 oldHost.shortcuts=reinterpret_cast<const HybridShortcuts*>(uintptr_t(1));
 for(unsigned bytes:{184u,192u,199u}){
    oldHost.size=bytes;
    CHECK(!HybridGetShortcuts(&oldHost));
    if(bytes>=192)CHECK(oldHost.gamepad==pads);
 }
 auto partial=*keys;oldHost.size=200;oldHost.shortcuts=&partial;
 partial.size=40;CHECK(!HybridGetShortcuts(&oldHost));
 partial=*keys;partial.take=nullptr;CHECK(!HybridGetShortcuts(&oldHost));
 partial=*keys;partial.version=2;CHECK(!HybridGetShortcuts(&oldHost));
 puts("PASS shortcuts optional service: 184/192/199 byte hosts, short table, missing callback, unknown version");
 CHECK(services.size==200&&keys&&keys->version==1);
 static bool swapped=false;
 shortcuts::mapping=[](HybridPadAction a){return (a==HybridPadAction::Menu)!=swapped?16u:32u;};
 const auto dir=std::filesystem::path(paths::root)/(L"ShortcutTest-"+std::to_wstring(GetTickCount64()));
 CHECK(std::filesystem::create_directory(dir));
 paths::root=dir.native();
 auto scope=[](void*,unsigned index)->uint64_t{return index==0?77:0;};
 HybridShortcut tap{sizeof tap,0,0,HybridPadAction::View,Kind::Tap,350,1,"Return",scope};
 HybridShortcut open{sizeof open,512,0,HybridPadAction::Menu,Kind::Press,0,1,"Open",scope};
 unsigned th=keys->add(&travelMod,&tap),mh=keys->add(&menuMod,&open);
 CHECK(th && mh && !keys->add(&menuMod,&open) && keys->count()==2);
 auto frame=[](unsigned raw,bool cancel=false,unsigned index=0){
    HybridPadState s{1,uint16_t(raw),uint8_t(raw&65536?255:0)};
    shortcuts::process(index,s,cancel);return s.buttons;
 };
 auto got=[&](Entry* owner,unsigned handle){return keys->take(owner,handle,0,77);};
 for(bool swap:{false,true}){
    swapped=swap;shortcuts::nextMap=0;unsigned view=swap?16:32,menu=swap?32:16;
    frame(0);CHECK(frame(view)==0);frame(0);
    CHECK(!got(&menuMod,th)&&got(&travelMod,th)&&!got(&travelMod,th));
    CHECK(frame(512|view)==(512|view));frame(view);frame(0);CHECK(!got(&travelMod,th));
    frame(view);CHECK(frame(512|view)==(512|view));frame(0);CHECK(!got(&travelMod,th));
    frame(view);frame(view|65536);frame(0);CHECK(!got(&travelMod,th));
    frame(view);frame(0,true);frame(0);CHECK(!got(&travelMod,th));
    CHECK(frame(512|menu)==512&&got(&menuMod,mh));frame(512|menu);CHECK(!got(&menuMod,mh));frame(0);
    CHECK(frame(512|menu|1)==(512|menu|1));frame(0);CHECK(!got(&menuMod,mh));
    CHECK(frame(view,false,1)==view);
 }
 CHECK(keys->set(&menuMod,mh,Mode::Physical,16)==Result::Conflict);
 CHECK(keys->set(&menuMod,mh,Mode::Disabled,0)==Result::Ok);
 frame(0);CHECK(frame(544)==544&&!got(&menuMod,mh));frame(0);
 CHECK(keys->set(&menuMod,mh,Mode::Physical,32)==Result::Ok);
 CHECK(GetPrivateProfileIntW(L"Gamepad",L"PadMenu.Open",0,shortcuts::storage().c_str())==32);
 swapped=false;shortcuts::nextMap=0;frame(0);
 HybridShortcutInfo info{sizeof info};CHECK(keys->get(0,&info)&&info.conflict==mh);
 CHECK(frame(32)==32);frame(0);CHECK(!got(&travelMod,th)&&!got(&menuMod,mh));
 CHECK(keys->set(&menuMod,mh,Mode::Default,0)==Result::Ok);
 CHECK(keys->get(1,&info)&&!info.conflict&&info.mask==528);
 CHECK(keys->set(&menuMod,mh,Mode::Physical,512|4096)==Result::Ok);
 frame(0);CHECK(frame(512|4096)==512 && got(&menuMod,mh));
 CHECK(frame(4096)==0);frame(0);
 CHECK(keys->set(&menuMod,mh,Mode::Default,0)==Result::Ok);
 shortcuts::Button key;
 key.sample(tap,544,32,0,77,1);key.sample(tap,544,32,544,77,2);
 CHECK(key.sample(tap,544,32,32,77,3)&&!key.pending);
 key.sample(tap,544,32,0,77,4);CHECK(key.pending);
 key={};
 CHECK(!key.sample(tap,32,32,0,77,1)&&key.sample(tap,32,32,32,77,2));
 CHECK(!key.sample(tap,32,32,32,77,352)&&!key.pending);
 HybridShortcut hold{sizeof hold,0,1,{},Kind::Hold,400,1,"Hold",scope};
 key={};key.sample(hold,1,1,0,77,1);key.sample(hold,1,1,1,77,10);
 CHECK(!key.pending);key.sample(hold,1,1,1,77,410);CHECK(key.pending);
 key.sample(hold,1,1,0,78,411);CHECK(!key.pending);
 change(travelMod,Failed);CHECK(keys->count()==1);
 puts("PASS shortcuts: physical/logical, tap/hold, exact chords, cancellation, conflict, remap, disable, restore, storage");
}
