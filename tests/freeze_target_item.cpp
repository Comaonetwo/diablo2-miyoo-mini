// SPDX-License-Identifier: GPL-3.0-or-later
#include <world.hpp>
#include <gamedata_load.hpp>
#include <cstdio>
#include <stdexcept>
using namespace d2d::game;using namespace d2d::d2s;namespace rule=d2d::rules;
#define CHECK(x) do{if(!(x))throw std::runtime_error("freeze_target_item line "+std::to_string(__LINE__)+": " #x);}while(0)
int main(int argc,char**argv)try{
 if(argc<2)return 1;
 auto data=load_game_data(argv[1],std::filesystem::path(argv[1])/"LODPatch_114d.exe",3,false);CHECK(data);
 World w(&*data,-1,-1);Level arena;arena.id=2;arena.ds1=d2d::ds1::Map(64,64,0,1);arena.walk.resize(64*5*64*5);
 w.level=&arena;w.player.x=w.player.y=20;auto& f=w.fight;auto& c=w.character;
 c.character_class=6;c.stats.values[kLevel]=50;c.stats.values[kLife]=c.stats.values[kMaxLife]=256000;
 const auto zombie=data->monsters.row("zombie1");CHECK(zombie>=0);
 CHECK(data->monsters.types[std::size_t(zombie)].diff[0].cold_effect<0);
 // Stat 134 (item_freeze), +3: chance = 50 + (alvl + (bonus-1)*4 - dlvl)*5,
 // clamped 0..100; duration = (chance-roll)*5 clamped 25..250 frames.
 const auto fighter_with=[&](int bonus){auto fighter=rule::simple_fighter(100,100,100000,0);fighter.freeze_bonus=bonus;return fighter;};
 const rule::Target target{100000,100000,0,1};
 // At clvl 20 the chance clamps to 100: every hit freezes, at least 25 frames.
 int hits=0;for(unsigned seed=1;seed<=100;++seed){rule::Rng rng{seed};const auto hit=rule::player_blow(fighter_with(3),target,20,rng);if(!hit.hit)continue;++hits;CHECK(hit.freeze_ticks>=25&&hit.freeze_ticks<=250);}CHECK(hits>50);
 // No bonus: never freezes.
 for(unsigned seed=1;seed<=100;++seed){rule::Rng rng{seed};const auto hit=rule::player_blow(fighter_with(0),target,20,rng);CHECK(!hit.hit||hit.freeze_ticks==0);}
 // Melee and ranged (+3, low level) both freeze sometimes over 100 seeds.
 for(const bool ranged:{false,true}){int freezes=0,hits=0;for(unsigned seed=1;seed<=100;++seed){rule::Swing swing;swing.ranged=ranged;rule::Rng rng{seed};const auto hit=rule::player_blow(fighter_with(3),target,1,rng,swing);if(!hit.hit)continue;++hits;if(hit.freeze_ticks>0)++freezes;}CHECK(hits>50&&freezes>0);}
 // A real blow through Fight::land freezes a normal susceptible zombie1.
 const auto make=[&](int type){auto m=make_monster(*data,type,21,20,f.rng,0);m.id=10;m.hit_points=m.stats.hit_points=100000;return m;};
 rule::Blow blow;for(unsigned seed=1;seed<=100&&!(blow.hit&&blow.freeze_ticks>0);++seed){rule::Rng rng{seed};blow=rule::player_blow(fighter_with(3),target,20,rng);}CHECK(blow.hit&&blow.freeze_ticks>0);
 f.monsters={make(zombie)};f.land(0,blow,true,1000);CHECK(f.monsters[0].freeze_until>1000);
 // Boss/champion: freeze_target chills instead of freezing.
 f.monsters={make(zombie)};f.monsters[0].boss=rule::Boss::unique;f.land(0,blow,true,1000);
 CHECK(f.monsters[0].freeze_until==0&&f.monsters[0].chill_until>1000);
 // A type with cold_effect >= 0 is unaffected by freeze.
 int immune=-1;for(std::size_t i=0;i<data->monsters.types.size();++i)if(data->monsters.types[i].diff[0].cold_effect>=0){immune=int(i);break;}
 CHECK(immune>=0);f.monsters={make(immune)};f.land(0,blow,true,1000);
 CHECK(f.monsters[0].freeze_until==0&&f.monsters[0].chill_until==0);
 std::puts("PASS stat 134 Freezes Target +3: 100/100 melee freezes at clvl 20, none without bonus, ranged freezes, normal zombie1 freezes via land, unique chills instead, cold_effect>=0 unaffected");
 return 0;
}catch(const std::exception&e){fprintf(stderr,"%s\n",e.what());return 1;}
