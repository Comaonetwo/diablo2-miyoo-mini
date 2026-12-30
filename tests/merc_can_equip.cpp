// SPDX-License-Identifier: GPL-3.0-or-later
#include <merc_inventory.hpp>
#include <cstdio>
#include <stdexcept>
using namespace d2d::game;
using namespace d2d::d2s;
#define CHECK(x) do{if(!(x))throw std::runtime_error("merc_can_equip test line "+std::to_string(__LINE__));}while(false)
int main(){
 GameData data;
 for(int act:{1,2,3,5}){d2d::rules::Hireling h;h.id=act;h.act=act;h.version=100;h.level=1;h.exp_per_level=1;h.str=h.dex=60;data.rules.hirelings.push_back(h);}
 auto add=[&](const char* code,const char* type,int kind,int slot,int other=0){auto& t=data.rules.types[type];t.body={slot,other};auto& i=data.rules.item_info[code];i.type=type;i.kind=kind;i.req_lvl=1;};
 add("cap","helm",1,body_location::kHead);add("bhl","phlm",1,body_location::kHead);data.rules.types["phlm"].cls="bar";
 add("qui","tors",1,body_location::kTorso);add("swd","swor",2,body_location::kRightArm,body_location::kLeftArm);
 add("bow","bow",2,body_location::kRightArm);add("xbw","xbow",2,body_location::kRightArm);
 add("spe","spea",2,body_location::kRightArm);add("pol","pole",2,body_location::kRightArm);add("jav","jave",2,body_location::kRightArm);
 add("buc","shld",1,body_location::kLeftArm);add("abow","abow",2,body_location::kRightArm);data.rules.types["abow"].equiv[0]="bow";data.rules.types["abow"].cls="ama";
 const auto item=[](const char* code,int id=1){Item x;x.code=code;x.id=id;x.quality=2;x.identified=true;return x;};
 Header h;h.status=0x20;h.merc_seed=123;std::vector<Item> worn;
 // LoD 1.14d weapon families: Act I bow, Act II spear/polearm/javelin, Act III 1H sword, Act V sword.
 for(auto [act,good,bad]:{std::tuple{1,"bow","xbw"},std::tuple{2,"pol","swd"},std::tuple{3,"swd","bow"},std::tuple{5,"swd","pol"}}){
  h.merc_type=act;
  CHECK(merc_can_equip(data,h,worn,item(good),body_location::kRightArm)==MercItemResult::Ok);
  CHECK(merc_can_equip(data,h,worn,item(bad),body_location::kRightArm)==MercItemResult::Type);
  CHECK(merc_can_equip(data,h,worn,item("cap"),body_location::kHead)==MercItemResult::Ok);
  CHECK(merc_can_equip(data,h,worn,item("qui"),body_location::kTorso)==MercItemResult::Ok);
 }
 for(const char* code:{"spe","jav"}){h.merc_type=2;CHECK(merc_can_equip(data,h,worn,item(code),body_location::kRightArm)==MercItemResult::Ok);}
 h.merc_type=1;CHECK(merc_can_equip(data,h,worn,item("abow"),body_location::kRightArm)==MercItemResult::Type); // amazon-only class
 h.merc_type=5;CHECK(merc_can_equip(data,h,worn,item("bhl"),body_location::kHead)==MercItemResult::Ok); // Act V barbarian helm exception
 h.merc_type=2;CHECK(merc_can_equip(data,h,worn,item("bhl"),body_location::kHead)==MercItemResult::Type);
 // Act III only: shield in left hand, and one-handed swords only.
 h.merc_type=3;CHECK(merc_can_equip(data,h,worn,item("buc"),body_location::kLeftArm)==MercItemResult::Ok);
 data.rules.item_info["swd"].two_handed=true;CHECK(merc_can_equip(data,h,worn,item("swd"),body_location::kRightArm)==MercItemResult::Type);data.rules.item_info["swd"].two_handed=false;
 // Invalid slots are Slot, not Type: non-weapon slots, left hand for other acts, unknown slots.
 for(int act:{1,2,3,5}){h.merc_type=act;
  CHECK(merc_can_equip(data,h,worn,item("cap"),body_location::kTorso)==MercItemResult::Type);
  CHECK(merc_can_equip(data,h,worn,item("qui"),body_location::kHead)==MercItemResult::Type);
  CHECK(merc_can_equip(data,h,worn,item("bow"),body_location::kHead)==MercItemResult::Type);
  CHECK(merc_can_equip(data,h,worn,item("cap"),body_location::kRightArm)==MercItemResult::Type);
  for(int slot:{0,2,6,99})CHECK(merc_can_equip(data,h,worn,item("cap"),slot)==MercItemResult::Slot);
  if(act!=3)CHECK(merc_can_equip(data,h,worn,item("buc"),body_location::kLeftArm)==MercItemResult::Slot);
 }
 CHECK(merc_can_equip(data,h,worn,item("buc"),body_location::kRightArm)==MercItemResult::Type);
 // No mercenary hired.
 h.merc_seed=0;CHECK(merc_can_equip(data,h,worn,item("cap"),body_location::kHead)==MercItemResult::NoMerc);h.merc_seed=123;
 // Strength / dexterity / level gates, with worn dex bonus counting toward a bow.
 h.merc_type=1;data.rules.item_info["bow"].req_dex=65;
 CHECK(merc_can_equip(data,h,worn,item("bow"),body_location::kRightArm)==MercItemResult::Dexterity);
 auto dex_cap=item("cap",10);dex_cap.location=item_location::kEquipped;dex_cap.slot=body_location::kHead;dex_cap.props.push_back({kDex,0,10});
 CHECK(merc_can_equip(data,h,{dex_cap},item("bow"),body_location::kRightArm)==MercItemResult::Ok);
 data.rules.item_info["bow"].req_dex=0;data.rules.item_info["bow"].req_str=61;
 CHECK(merc_can_equip(data,h,worn,item("bow"),body_location::kRightArm)==MercItemResult::Strength);
 data.rules.item_info["bow"].req_str=0;data.rules.item_info["bow"].req_lvl=2;
 CHECK(merc_can_equip(data,h,worn,item("bow"),body_location::kRightArm)==MercItemResult::Level);
 data.rules.item_info["bow"].req_lvl=1;
 std::puts("PASS: merc_can_equip slot, weapon-family, class, Str/Dex/level restrictions for Acts I, II, III, V");
}
