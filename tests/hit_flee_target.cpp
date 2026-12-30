// SPDX-License-Identifier: GPL-3.0-or-later
#include <world.hpp>
#include <gamedata_load.hpp>
#include <cstdio>
#include <stdexcept>
using namespace d2d::game; using namespace d2d::d2s; namespace rule = d2d::rules;
#define CHECK(x) do { if (!(x)) throw std::runtime_error("hit_flee_target line " + std::to_string(__LINE__) + ": " #x); } while (0)
int main(int argc, char** argv) try {
    if (argc < 2) return 1;
    setenv("D2D_SERIAL_LOADING", "1", 1);
    auto data = load_game_data(argv[1], std::filesystem::path(argv[1]) / "LODPatch_114d.exe", 3, false);
    CHECK(data); auto& d = *data;
    const auto* terror = d.skills.get(77);
    CHECK(terror && terror->par[2] > 0);
    World w(&d, -1, -1); Level arena; arena.id = 37; arena.ds1 = d2d::ds1::Map(64, 64, 0, 1); arena.walk.resize(320 * 320);
    w.level = &arena; w.player.x = w.player.y = 20; auto& f = w.fight; auto& c = w.character;
    c.character_class = kBarbarian; c.stats.values[kLevel] = 1; c.stats.values[kLife] = c.stats.values[kMaxLife] = 256000;
    rule::Rng rng{7};
    auto enemy = [&](int id) {
        auto m = make_monster(d, d.monsters.row("zombie1"), 21, 20, rng, 0);
        m.id = id; m.hit_points = m.stats.hit_points = 100000; m.stats.level = 1; m.stats.armor_class = 0;
        return m;
    };
    // 1. Normal zombie1: blow.flee applies Terror (skill 77).
    f.monsters = { enemy(1) }; f.game_difficulty = 0;
    rule::Blow b; b.hit = true; b.damage = 1; b.flee = true;
    f.land(0, b, true, 1000);
    CHECK(f.monsters[0].curse.skill == 77);
    CHECK(f.monsters[0].curse.until > 1000);
    // 2. Bosses / champions / uniques / superuniques are immune; minions are not.
    for (auto boss : { rule::Boss::champion, rule::Boss::unique, rule::Boss::superunique }) {
        f.monsters = { enemy(2) }; f.monsters[0].boss = boss;
        f.land(0, b, true, 1000);
        CHECK(f.monsters[0].curse.skill != 77);
    }
    f.monsters = { enemy(3) }; f.monsters[0].boss = rule::Boss::minion;
    f.land(0, b, true, 1000);
    CHECK(f.monsters[0].curse.skill == 77);
    // 3. player_blow: howl=128 (100% in 1/128 units) always procs blow.flee.
    rule::Fighter fighter; fighter.howl = 128; fighter.ar_base = 100000; fighter.min = 1; fighter.max = 1; fighter.phys_lo = 256; fighter.phys_hi = 256;
    rule::Target target; target.level = 1; target.hit_points = 100; target.max_hp = 100;
    int hits = 0, flees = 0;
    for (unsigned s = 0; s < 50; ++s) { rule::Rng r{s}; auto bl = rule::player_blow(fighter, target, 1, r); if (bl.hit) { ++hits; if (bl.flee) ++flees; } }
    CHECK(hits > 0 && flees == hits);
    // 4. player_blow: howl=0 never procs.
    fighter.howl = 0; flees = 0;
    for (unsigned s = 0; s < 50; ++s) { rule::Rng r{s}; auto bl = rule::player_blow(fighter, target, 1, r); if (bl.flee) ++flees; }
    CHECK(flees == 0);
    puts("PASS hit causes monster to flee (stat 112): Terror 77 on normal/minion, bosses immune, 1/128 proc");
    return 0;
} catch (const std::exception& e) { fprintf(stderr, "FAIL %s\n", e.what()); return 1; }
