// SPDX-License-Identifier: GPL-3.0-or-later
#include <gamedata_load.hpp>
#include <world.hpp>
#include <cstdio>
#include <stdexcept>
using namespace d2d::game;using namespace d2d::d2s;
#define CHECK(x) do{if(!(x))throw std::runtime_error("damage-to-mana line "+std::to_string(__LINE__)+": " #x);}while(0)
int main(int argc,char**argv)try{
 if(argc<2)return 1;setenv("D2D_SERIAL_LOADING","1",1);auto data=load_game_data(argv[1],std::filesystem::path(argv[1])/"LODPatch_114d.exe",3,false);CHECK(data);auto& d=*data;
 World w(&d,-1,-1);w.character.character_class=kBarbarian;auto& s=w.character.stats.values;
 auto hit=[&](d2d::rules::IncomingChannels raw,std::uint32_t ms){
  Foe foe;foe.fighter={};foe.level=1;foe.alive=true;w.fight.bind_incoming(foe,0,-1,ms);
  return foe.take(d2d::rules::incoming_damage(foe.fighter,raw));
 };
 // 50% DTM: 40 HP physical hit restores 20 mana, life loss unchanged.
 s[kMaxLife]=s[kLife]=100*256;s[kMaxMana]=100*256;s[kMana]=0;w.fight.psum[kDamageToMana]=50;
 auto taken=hit({40*256,0,0,0,0},1000);
 CHECK(taken.physical==40&&s[kLife]==60*256&&s[kMana]==20*256);
 puts("PASS 50% damage-to-mana on 40 HP physical hit restores 20 mana without reducing life lost");
 // Clamped at kMaxMana.
 s[kLife]=100*256;s[kMana]=95*256;hit({40*256,0,0,0,0},2000);
 CHECK(s[kLife]==60*256&&s[kMana]==100*256);
 puts("PASS damage-to-mana clamps at kMaxMana");
 // Elemental-only hit: no mana.
 s[kLife]=100*256;s[kMana]=0;hit({0,40*256,0,0,0},3000);
 CHECK(s[kLife]==60*256&&s[kMana]==0);
 puts("PASS elemental damage grants no damage-to-mana");
 // Lethal physical hit: no mana.
 s[kLife]=30*256;s[kMana]=0;hit({40*256,0,0,0,0},4000);
 CHECK(s[kLife]==0&&s[kMana]==0);
 puts("PASS lethal physical hit grants no damage-to-mana");
 // Poison DoT (regen path, not a physical commit): no mana.
 World p(&d,-1,-1);p.character.character_class=kBarbarian;auto& ps=p.character.stats.values;
 ps[kMaxLife]=ps[kLife]=100*256;ps[kMaxMana]=ps[kMana]=0;p.fight.psum[kDamageToMana]=50;p.fight.prayer_no_mana_regen=true;
 p.fight.regen.push_back(Fight::Regen{-10.0,0,1040,true});
 p.fight.apply_regen(1040,1000);
 CHECK(ps[kLife]<100*256&&ps[kMana]==0);
 puts("PASS poison damage over time grants no damage-to-mana");
 puts("PASS damage-to-mana (stat 114)");
 return 0;
}catch(const std::exception& e){fprintf(stderr,"FAIL %s\n",e.what());return 1;}
