// SPDX-License-Identifier: GPL-3.0-or-later
#include <gamedata_load.hpp>
#include <world.hpp>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>
using namespace d2d::game;
using namespace d2d::d2s;
#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("heal-after-demon-kill line ") + std::to_string(__LINE__) + ": " #x); } while (0)

static void setup(World& w, std::int64_t life, std::int64_t max_life, std::int64_t heal, std::int64_t heal_after_kill, int type) {
    auto& v = w.character.stats.values;
    v[kLevel] = 1; v[kExp] = 0; v[kLife] = life; v[kMaxLife] = max_life;
    v[kMana] = v[kMaxMana] = 50 << 8;
    w.fight.psum[kHealAfterDemonKill] = heal;
    w.fight.psum[kHealAfterKill] = heal_after_kill;
    w.fight.psum[kManaAfterKill] = 0;
    w.fight.psum[kAddExperience] = 0;
    w.fight.damage_actor = 0;
    w.fight.pmode = kModeNU;
    Monster m; m.no_drop = true; m.type = type; m.stats.exp = 1; m.stats.level = 1;
    w.fight.monsters.clear();
    w.fight.add_monster(std::move(m));
}

int main(int argc, char** argv) try {
    if (argc < 2) return 1;
    setenv("D2D_SERIAL_LOADING", "1", 1);
    auto data = load_game_data(argv[1], std::filesystem::path(argv[1]) / "LODPatch_114d.exe", 3, false);
    CHECK(data);
    const int demon = data->monsters.row("fallen1");
    const int undead = data->monsters.row("zombie1");
    CHECK(demon >= 0 && data->monsters.types[std::size_t(demon)].demon);
    CHECK(undead >= 0 && !data->monsters.types[std::size_t(undead)].demon);
    // Demon kill, stat 139 = 12: 50 -> 62 (8.8 fixed point).
    { World w(&*data, -1, -1); setup(w, 50 << 8, 100 << 8, 12, 0, demon); w.fight.killed(0, 1000, true);
      CHECK(w.character.stats.values[kLife] == 62 << 8); }
    // Undead kill: no life from stat 139.
    { World w(&*data, -1, -1); setup(w, 50 << 8, 100 << 8, 12, 0, undead); w.fight.killed(0, 1000, true);
      CHECK(w.character.stats.values[kLife] == 50 << 8); }
    // Clamp at kMaxLife.
    { World w(&*data, -1, -1); setup(w, 95 << 8, 100 << 8, 12, 0, demon); w.fight.killed(0, 1000, true);
      CHECK(w.character.stats.values[kLife] == 100 << 8); }
    // Uncredited kill: no life.
    { World w(&*data, -1, -1); setup(w, 50 << 8, 100 << 8, 12, 0, demon); w.fight.killed(0, 1000, false);
      CHECK(w.character.stats.values[kLife] == 50 << 8); }
    // Merc (1) and pet (2) demon kills: no player life.
    for (int actor : {1, 2}) { World w(&*data, -1, -1); setup(w, 50 << 8, 100 << 8, 12, 0, demon);
      w.fight.damage_actor = actor; w.fight.killed(0, 1000, true);
      CHECK(w.character.stats.values[kLife] == 50 << 8); }
    // Dead player: no life.
    { World w(&*data, -1, -1); setup(w, 50 << 8, 100 << 8, 12, 0, demon); w.fight.pmode = kModeDT;
      w.fight.killed(0, 1000, true); CHECK(w.character.stats.values[kLife] == 50 << 8); }
    // No stat: no life.
    { World w(&*data, -1, -1); setup(w, 50 << 8, 100 << 8, 0, 0, demon); w.fight.killed(0, 1000, true);
      CHECK(w.character.stats.values[kLife] == 50 << 8); }
    // Stacks additively with stat 86: 5 + 12 on a demon kill.
    { World w(&*data, -1, -1); setup(w, 50 << 8, 100 << 8, 12, 5, demon); w.fight.killed(0, 1000, true);
      CHECK(w.character.stats.values[kLife] == 67 << 8); }
    puts("PASS heal after demon kill: +12 on demon player kill, 0 on undead/merc/pet/uncredited/dead/zero, stacks with stat 86");
    return 0;
} catch (const std::exception& e) { std::fprintf(stderr, "FAIL: %s\n", e.what()); return 1; }
