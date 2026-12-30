// SPDX-License-Identifier: GPL-3.0-or-later
#include <gamedata_load.hpp>
#include <world.hpp>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>
using namespace d2d::game;
using namespace d2d::d2s;
#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("mana-after-kill line ") + std::to_string(__LINE__) + ": " #x); } while (0)

static void setup(World& w, std::int64_t mana, std::int64_t max_mana, std::int64_t maek) {
    auto& v = w.character.stats.values;
    v[kLevel] = 1; v[kExp] = 0; v[kMana] = mana; v[kMaxMana] = max_mana;
    v[kLife] = v[kMaxLife] = 50 << 8;
    w.fight.psum[kManaAfterKill] = maek;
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
    // Player kill, stat 138 = 5: 10 -> 15 (8.8 fixed point).
    { World w(&*data, -1, -1); setup(w, 10 << 8, 50 << 8, 5); w.fight.killed(0, 1000, true);
      CHECK(w.character.stats.values[kMana] == 15 << 8); }
    // Clamp at kMaxMana.
    { World w(&*data, -1, -1); setup(w, 48 << 8, 50 << 8, 5); w.fight.killed(0, 1000, true);
      CHECK(w.character.stats.values[kMana] == 50 << 8); }
    // Uncredited kill: no mana.
    { World w(&*data, -1, -1); setup(w, 10 << 8, 50 << 8, 5); w.fight.killed(0, 1000, false);
      CHECK(w.character.stats.values[kMana] == 10 << 8); }
    // Merc (1) and pet (2) kills: no player mana.
    for (int actor : {1, 2}) { World w(&*data, -1, -1); setup(w, 10 << 8, 50 << 8, 5);
      w.fight.damage_actor = actor; w.fight.killed(0, 1000, true);
      CHECK(w.character.stats.values[kMana] == 10 << 8); }
    // Dead player: no mana.
    { World w(&*data, -1, -1); setup(w, 10 << 8, 50 << 8, 5); w.fight.pmode = kModeDT;
      w.fight.killed(0, 1000, true); CHECK(w.character.stats.values[kMana] == 10 << 8); }
    // No stat: no mana.
    { World w(&*data, -1, -1); setup(w, 10 << 8, 50 << 8, 0); w.fight.killed(0, 1000, true);
      CHECK(w.character.stats.values[kMana] == 10 << 8); }
    puts("PASS mana after kill: +5 on player kill, clamped at max, none for uncredited/merc/pet/dead/zero");
    return 0;
} catch (const std::exception& e) { std::fprintf(stderr, "FAIL: %s\n", e.what()); return 1; }
