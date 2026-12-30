// SPDX-License-Identifier: GPL-3.0-or-later
#include <world.hpp>
#include <gamedata_load.hpp>
#include <cstdio>
#include <stdexcept>
using namespace d2d::game;using namespace d2d::d2s;namespace rule=d2d::rules;
#define CHECK(x) do{if(!(x))throw std::runtime_error("shadow bow isolation line "+std::to_string(__LINE__));}while(false)
static Item worn(const char* code,int slot){Item i;i.code=code;i.slot=slot;i.location=1;i.identified=true;i.quality=2;return i;}
static bool is_missile(const GameData& data,const Item& item){
    const auto found=data.rules.item_info.find(item.code);
    return found!=data.rules.item_info.end()&&(rule::type_is(data.rules,found->second.type,"bow")||rule::type_is(data.rules,found->second.type,"xbow"));
}
int main(int argc,char**argv)try{
    CHECK(argc>1);
    auto data=load_game_data(argv[1],std::filesystem::path(argv[1])/"LODPatch_114d.exe",3,false);CHECK(data);
    // A real bow code from the loaded item tables.
    std::string bow_code;for(const auto& [code,info]:data->rules.item_info)if(rule::type_is(data->rules,info.type,"bow")){bow_code=code;break;}
    CHECK(!bow_code.empty());
    World w(&*data,-1,-1);Level arena;arena.id=2;arena.ds1=d2d::ds1::Map(64,64,0,1);arena.walk.resize(64*5*64*5);w.level=&arena;w.player.x=w.player.y=20;
    auto& f=w.fight;auto& c=w.character;c.character_class=6;c.stats.values[kLevel]=60;c.stats.values[kLife]=c.stats.values[kMaxLife]=256000;
    // Owner wears the bow in the right hand (slot 4).
    c.items={worn(bow_code.c_str(),4)};f.update_fighters(1000);
    const auto* warrior=f.skill_named("Shadow Warrior");const auto* master=f.skill_named("Shadow Master");CHECK(warrior&&master);
    const auto* attack=data->skills.get(0);CHECK(attack&&attack->range=="both");
    // Summoning must not copy the owner's bow into either Shadow's own gear.
    for(const auto* skill:{warrior,master}){
        f.pets.clear();f.summon(*skill,20,21,20,2000);CHECK(f.pets.size()==1&&f.pets[0].shadow_gear);
        for(const auto& item:f.pets[0].shadow_gear->items)CHECK(!is_missile(*data,item)&&item.code!=bow_code);
        // A "both" skill on a Shadow with no missile weapon of its own is kind 1 (melee).
        f.shadow_give(f.pets[0],0,1);
        const auto attack_entry=std::ranges::find(f.pets[0].skill_list,0,&decltype(f.pets[0].skill_list)::value_type::id);
        CHECK(attack_entry!=f.pets[0].skill_list.end()&&attack_entry->kind==1);
    }
    // Only a missile weapon in the Shadow's own gear makes "both" count as 2.
    f.pets.clear();f.summon(*warrior,20,21,20,3000);CHECK(f.pets.size()==1&&f.pets[0].shadow_gear);
    f.pets[0].shadow_gear->items.push_back(worn(bow_code.c_str(),4));
    f.pets[0].skill_list.erase(std::ranges::remove(f.pets[0].skill_list,0,&decltype(f.pets[0].skill_list)::value_type::id).begin(),f.pets[0].skill_list.end());
    f.shadow_give(f.pets[0],0,1);
    const auto attack_entry=std::ranges::find(f.pets[0].skill_list,0,&decltype(f.pets[0].skill_list)::value_type::id);
    CHECK(attack_entry!=f.pets[0].skill_list.end()&&attack_entry->kind==2);
    std::puts("PASS shadow bow isolation: owner bow never copied into Shadow Warrior/Master gear; 'both' Attack is kind 1 without own missile weapon and kind 2 only with one in own gear");
    return 0;
}catch(const std::exception& e){std::fprintf(stderr,"FAIL %s\n",e.what());return 1;}
