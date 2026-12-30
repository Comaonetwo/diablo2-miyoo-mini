// SPDX-License-Identifier: GPL-3.0-or-later
#include <world.hpp>
#include <gamedata_load.hpp>
#include <cstdio>
#include <stdexcept>
using namespace d2d::game;using namespace d2d::d2s;namespace rule=d2d::rules;
#define CHECK(x) do{if(!(x))throw std::runtime_error("item indestructible line "+std::to_string(__LINE__));}while(false)

// Stat 152 (kIndestructible) is item-local: it must be present on the item
// itself or, via socketed children, on a jewel or a gem property. Ethereal
// alone is not indestructibility in LoD 1.14d -- ethereal items wear.
static void synthetic_cases(){
 rule::Tables t;
 t.types["swor"].equiv[0]="weap";t.types["weap"];
 t.item_info["swd"].type="swor";t.item_info["swd"].kind=2;
 t.item_info["gem"].type="gem";
 Item sword;sword.code="swd";sword.identified=true;sword.max_durability=40;sword.durability=10;
 CHECK(!rule::indestructible(sword)&&!rule::indestructible(t,sword));
 sword.props={{kIndestructible,0,1}};
 CHECK(rule::indestructible(sword)&&rule::indestructible(t,sword));
 sword.props={{kIndestructible,1,1}}; // wrong param: not the indestructible stat
 CHECK(!rule::indestructible(sword)&&!rule::indestructible(t,sword));
 sword.props.clear();
 Item jewel;jewel.code="jwl";jewel.props={{kIndestructible,0,1}};
 sword.socketed_items={jewel};
 CHECK(rule::indestructible(sword)&&rule::indestructible(t,sword));
 sword.socketed_items.clear();
 Item gem;gem.code="gem";sword.socketed_items={gem};
 t.gem_props["gem"][0].push_back({kIndestructible,0,1}); // weapon context
 CHECK(rule::indestructible(t,sword));
 t.gem_props["gem"][0].clear();
 CHECK(!rule::indestructible(t,sword));
 sword.ethereal=true; // ethereal alone does not make an item indestructible
 CHECK(!rule::indestructible(sword)&&!rule::indestructible(t,sword));
 std::puts("PASS synthetic stat 152: own/jewel/gem indestructibility, param guard, ethereal alone wears");
}

// Real LoD 1.14d data: Zod (r33) grants stat 152. Fight::wear (hit/block
// wear, weapon and armor) and Fight::impale_wear must never reduce the
// durability of an indestructible item, but must still wear the same item
// once the indestructible source is removed, and an ethereal item without
// stat 152 must still wear.
static void real_cases(GameData& data){
 World w(&data,-1,-1);auto& f=w.fight;auto& c=w.character;auto& t=data.rules;
 rule::Rng rng{42};
 auto socketed=[&](const char* code,int slot){
  auto item=rule::generate_item(t,code,90,2,rng);item.location=item_location::kEquipped;item.slot=slot;item.socketed=true;item.sockets=1;
  auto rune=rule::generate_item(t,"r33",90,2,rng);std::optional<Item> held=rune;
  CHECK(rule::insert_socket(t,item,held)&&!held&&item.socketed_items.size()==1);
  return item;};
 auto sword=socketed("crs",4);
 CHECK(sword.max_durability>0&&rule::indestructible(t,sword));
 c.items={sword};const int before=c.items[0].durability;
 for(int k=0;k<1000;++k)f.wear(0);
 CHECK(c.items[0].durability==before&&!rule::broken(c.items[0]));
 auto plain=sword;plain.socketed_items.clear();c.items={plain};
 for(int k=0;k<1000;++k)f.wear(0);
 CHECK(c.items[0].durability<before);
 // Armor wear (wear_armor funnels into wear): indestructible cap never
 // breaks; the same cap without Zod wears.
 auto cap=socketed("cap",1);CHECK(rule::indestructible(t,cap));
 c.items={cap};const int cap_before=c.items[0].durability;
 for(int k=0;k<1000;++k)f.wear_armor();
 CHECK(c.items[0].durability==cap_before&&!rule::broken(c.items[0]));
 auto plain_cap=cap;plain_cap.socketed_items.clear();c.items={plain_cap};
 for(int k=0;k<1000;++k)f.wear_armor();
 CHECK(c.items[0].durability<cap_before);
 // Impale wear on a spear: Zod protects, unsocketed spear wears.
 auto spear=socketed("spr",4);CHECK(rule::indestructible(t,spear));
 const auto* impale=f.skill_named("Impale");CHECK(impale);
 c.character_class=0;c.stats.skills[std::size_t(std::ranges::find(data.skills.class_ids[0],impale->id)-data.skills.class_ids[0].begin())]=20;
 c.items={spear};const int spear_before=c.items[0].durability;
 for(int k=0;k<100;++k)f.impale_wear(*impale);
 CHECK(c.items[0].durability==spear_before&&!rule::broken(c.items[0]));
 c.items[0].socketed_items.clear();
 for(int k=0;k<100;++k)f.impale_wear(*impale);
 CHECK(c.items[0].durability<spear_before);
 // Ethereal with Zod is protected by stat 152; ethereal without it wears.
 auto eth=sword;eth.ethereal=true;c.items={eth};
 for(int k=0;k<1000;++k)f.wear(0);
 CHECK(c.items[0].durability==before&&!rule::broken(c.items[0]));
 eth.socketed_items.clear();c.items={eth};
 for(int k=0;k<1000;++k)f.wear(0);
 CHECK(c.items[0].durability<before);
 std::puts("PASS real stat 152: Zod weapon/armor/impale wear immunity, unsocketed and ethereal-only items still wear");
}
int main(int argc,char**argv)try{
 synthetic_cases();
 if(argc>1){auto data=load_game_data(argv[1],std::filesystem::path(argv[1])/"LODPatch_114d.exe",3,false);CHECK(data);real_cases(*data);}
 return 0;
}catch(const std::exception& e){std::fprintf(stderr,"FAIL %s\n",e.what());return 1;}
