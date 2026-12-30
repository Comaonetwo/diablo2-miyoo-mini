// SPDX-License-Identifier: GPL-3.0-or-later
#include <world.hpp>
#include <gamedata_load.hpp>
#include <cstdio>
#include <stdexcept>
using namespace d2d::game;using namespace d2d::d2s;namespace rule=d2d::rules;
#define CHECK(x) do{if(!(x))throw std::runtime_error("hit_blinds_target line "+std::to_string(__LINE__)+": " #x);}while(0)
int main(int argc,char**argv)try{
 if(argc<2)return 1;setenv("D2D_SERIAL_LOADING","1",1);
 auto data=load_game_data(argv[1],std::filesystem::path(argv[1])/"LODPatch_114d.exe",3,false);CHECK(data);auto& d=*data;
 // Formula: 50 + (alvl + (bonus-1)*4 - dlvl)*5, clamped 0..100.
 CHECK(rule::blind_chance(1,1,1)==50);
 CHECK(rule::blind_chance(10,1,2)==100); // 50+(10+4-1)*5=115 -> 100
 CHECK(rule::blind_chance(1,20,1)==0);   // 50+(1-20)*5=-45 -> 0
 CHECK(rule::blind_chance(6,6,1)==50);
 const auto* dim=d.skills.get(71);CHECK(dim&&dim->auratarget=="dimvision");
 World w(&d,-1,-1);Level arena;arena.id=37;arena.ds1=d2d::ds1::Map(64,64,0,1);arena.walk.resize(320*320);
 w.level=&arena;w.player.x=w.player.y=20;auto& f=w.fight;auto& c=w.character;
 c.character_class=kBarbarian;c.stats.values[kLevel]=1;c.stats.values[kLife]=c.stats.values[kMaxLife]=256000;
 rule::Rng rng{7};
 auto enemy=[&](int id){auto m=make_monster(d,d.monsters.row("fallen1"),21,20,rng,0);m.id=id;m.hit_points=m.stats.hit_points=100000;m.stats.level=1;m.stats.armor_class=0;return m;};
 // Normal fallen1: repeated {113,0,1} hits until proc -> Dim Vision curse.
 f.monsters={enemy(1)};f.game_difficulty=0;
 int procs=0;for(int n=0;n<200&&procs==0;++n){f.monsters[0].curse={};rule::Blow b;b.hit=true;b.damage=1;b.blind_level=1;f.land(0,b,true,1000);if(f.monsters[0].curse.skill==71){CHECK(f.monsters[0].curse.level==1);CHECK(f.monsters[0].curse.until>1000);++procs;}}
 CHECK(procs==1);
 // AiCurseDivisor: longer divisor shortens the curse on Normal vs Hell (divisor may be 1 on Normal).
 const int div0=d.curse_divisor[0], div2=d.curse_divisor[2];CHECK(div0>=1&&div2>=1);
 auto until_for=[&](int diff){f.monsters={enemy(2)};f.game_difficulty=diff;rule::Blow b;b.hit=true;b.damage=1;b.blind_level=1;f.land(0,b,true,1000);return f.monsters[0].curse.until;};
 const auto u0=until_for(0), u2=until_for(2);CHECK(u0>1000&&u2>1000);if(div2>div0)CHECK(u2<u0);
 // Bosses / champions / uniques / superuniques are immune; minions are not.
 for(auto boss:{rule::Boss::champion,rule::Boss::unique,rule::Boss::superunique}){f.monsters={enemy(3)};f.monsters[0].boss=boss;rule::Blow b;b.hit=true;b.damage=1;b.blind_level=1;f.land(0,b,true,1000);CHECK(f.monsters[0].curse.skill!=71);}
 f.monsters={enemy(4)};f.monsters[0].boss=rule::Boss::minion;rule::Blow b;b.hit=true;b.damage=1;b.blind_level=1;f.land(0,b,true,1000);CHECK(f.monsters[0].curse.skill==71);
 // player_blow proc: blind=1, clvl 1 vs dlvl 1 -> 50% chance; some seed procs.
 rule::Fighter fighter;fighter.blind=1;fighter.ar_base=100000;fighter.min=1;fighter.max=1;fighter.phys_lo=256;fighter.phys_hi=256;
 rule::Target target;target.level=1;target.hit_points=100;target.max_hp=100;bool any=false;for(unsigned s=0;s<100;++s){rule::Rng r{s};auto blow=rule::player_blow(fighter,target,1,r);if(blow.hit&&blow.blind_level==1)any=true;}CHECK(any);
 puts("PASS hit blinds target: stat 113 chance formula, Dim Vision curse on normal/minion, AiCurseDivisor length, bosses immune");
 return 0;
}catch(const std::exception& e){fprintf(stderr,"FAIL %s\n",e.what());return 1;}
