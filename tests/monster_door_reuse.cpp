// SPDX-License-Identifier: GPL-3.0-or-later
#include <gamedata.hpp>
#include <world.hpp>
#include <cstdio>
#include <stdexcept>
void check(bool v){if(!v)throw std::runtime_error("monster_door scratch reuse regression");}
using namespace d2d::game;
static Npc make_door(float x, bool monster_ok){
    Npc door; door.root="objects"; door.mode="NU"; door.x=x; door.y=4;
    door.size_x=door.size_y=3; door.door=true; door.monster_ok=monster_ok;
    return door;
}
int main() try {
    GameData data;
    d2d::rules::MonType type; type.size=2; data.monsters.types.push_back(type);
    Level arena; arena.ds1=d2d::ds1::Map(8,8,0,1);
    World world(&data,-1,-1); world.level=&arena; world.fight.mon_level=&arena;
    Monster monster; monster.type=0; monster.unit.x=4; monster.unit.y=4;
    // First call: only a near, MonsterOK door. It fills the scratch vectors.
    arena.npcs={ make_door(4.0f, true) };
    check(world.fight.open_door(monster, 1000));
    check(world.doors.at({&arena, 0}).mode==2);
    // Second call: a far non-MonsterOK door precedes the near one. Without
    // clearing the reused vectors, the stale near spot would win the pick
    // and map to index 0, wrongly rejecting the near door.
    world.doors.clear();
    arena.npcs={ make_door(10.0f, false), make_door(4.0f, true) };
    check(world.fight.open_door(monster, 1000));
    check(world.doors.at({&arena, 1}).mode==2);
    std::printf("PASS monster_door reuses cleared scratch vectors and preserves door_pick index mapping\n");
    return 0;
} catch(const std::exception& e){ std::fprintf(stderr, "FAIL %s\n", e.what()); return 1; }
