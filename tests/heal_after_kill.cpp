// SPDX-License-Identifier: GPL-3.0-or-later
#include <gamedata_load.hpp>
#include <world.hpp>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>
using namespace d2d::game;
using namespace d2d::d2s;
#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("heal-after-kill line ") + std::to_string(__LINE__) + ": " #x); } while (0)

static void setup(World& w, std::int64_t life, std::int64_t max_life, std::int64_t heal) {
    auto& v = w.character.stats.values;
    v[kLevel] = 1; v[kExp] = 0; v[kLife] = life; v[kMaxLife] = max_life;
    v[kMana] = v[kMaxMana] = 50 << 8;
    w.fight.psum[kHealAfterKill] = heal;
    w.fight.psum[kManaAfterKill] = 0;
    w.fight.psum[kAddExperience] = 0;
    w.fight.damage_actor = 0;
    w.fight.pmode = kModeNU;
    Monster m; m.no_drop = true; m.type = 0; m.stats.exp = 1; m.stats.level = 1;
    w.fight.monsters.clear();
    w.fight.add_monster(std::move(m));
}

int main(int argc, char** argv) try {
    if (argc < 2) return 1;
    setenv("D2D_SERIAL_LOADING", "1", 1);
    auto data = load_game_data(argv[1], std::filesystem::path(argv[1]) / "LODPatch_114d.exe", 3, false);
    CHECK(data);
    // Player kill, stat 86 = 10: 50 -> 60 (8.8 fixed point).
    { World w(&*data, -1, -1); setup(w, 50 << 8, 100 << 8, 10); w.fight.killed(0, 1000, true);
      CHECK(w.character.stats.values[kLife] == 60 << 8); }
    // Clamp at kMaxLife.
    { World w(&*data, -1, -1); setup(w, 95 << 8, 100 << 8, 10); w.fight.killed(0, 1000, true);
      CHECK(w.character.stats.values[kLife] == 100 << 8); }
    // Uncredited kill: no life.
    { World w(&*data, -1, -1); setup(w, 50 << 8, 100 << 8, 10); w.fight.killed(0, 1000, false);
      CHECK(w.character.stats.values[kLife] == 50 << 8); }
    // Merc (1) and pet (2) kills: no player life.
    for (int actor : {1, 2}) { World w(&*data, -1, -1); setup(w, 50 << 8, 100 << 8, 10);
      w.fight.damage_actor = actor; w.fight.killed(0, 1000, true);
      CHECK(w.character.stats.values[kLife] == 50 << 8); }
    // Dead player: no life.
    { World w(&*data, -1, -1); setup(w, 50 << 8, 100 << 8, 10); w.fight.pmode = kModeDT;
      w.fight.killed(0, 1000, true); CHECK(w.character.stats.values[kLife] == 50 << 8); }
    // No stat: no life.
    { World w(&*data, -1, -1); setup(w, 50 << 8, 100 << 8, 0); w.fight.killed(0, 1000, true);
      CHECK(w.character.stats.values[kLife] == 50 << 8); }
    puts("PASS heal after kill: +10 on player kill, clamped at max, none for uncredited/merc/pet/dead/zero");
    return 0;
} catch (const std::exception& e) { std::fprintf(stderr, "FAIL: %s\n", e.what()); return 1; }
