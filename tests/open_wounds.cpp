// SPDX-License-Identifier: GPL-3.0-or-later
#include <gamedata_load.hpp>
#include <world.hpp>

#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <string>

using namespace d2d::game;
using namespace d2d::d2s;

#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("open_wounds line ") + std::to_string(__LINE__) + ": " #x); } while (0)

static Level make_open_level(int id = 2) {
    Level area;
    area.id = id;
    area.ds1 = d2d::ds1::Map(48, 48, 0, 1);
    area.walk.assign(240 * 240, 0);
    return area;
}

int main(int argc, char** argv) try {
    if (argc < 2) return 1;
    setenv("D2D_SERIAL_LOADING", "1", 1);
    auto data = load_game_data(argv[1], std::filesystem::path(argv[1]) / "LODPatch_114d.exe", 3, false);
    CHECK(data);
    auto& d = *data;

    // 1. open_wounds_per_sec scaling for normal/boss and melee/ranged at clvl 99.
    CHECK(d2d::rules::open_wounds_per_sec(99) == 306);
    CHECK(d2d::rules::open_wounds_per_sec(99, false, false) == 306);
    CHECK(d2d::rules::open_wounds_per_sec(99, true, false) == 153);
    CHECK(d2d::rules::open_wounds_per_sec(99, false, true) == 306);
    CHECK(d2d::rules::open_wounds_per_sec(99, true, true) == 153);
    CHECK(d2d::rules::open_wounds_per_sec(99, false, false, true) == 76);
    CHECK(d2d::rules::open_wounds_per_sec(99, false, true, true) == 38);
    CHECK(d2d::rules::open_wounds_per_sec(61, false, false) == 139);
    CHECK(d2d::rules::open_wounds_per_sec(61, true, true) == 69);
    CHECK(d2d::rules::open_wounds_per_sec(61, false, false, true) == 34);
    CHECK(d2d::rules::open_wounds_per_sec(61, false, true, true) == 17);
    std::puts("PASS 1: open_wounds_per_sec scales 1x normal, 1/2x boss (melee/ranged), 1/4x PvP melee, 1/8x PvP ranged");

    // 2. player_blow propagates swing.ranged into Blow::ranged.
    {
        d2d::rules::Rng rng{ 12 };
        auto f = d2d::rules::simple_fighter(10, 10, 1 << 20);
        f.open_wounds = 100;
        d2d::rules::Target t;
        t.level = 1; t.armor_class = 0;
        const auto melee = d2d::rules::player_blow(f, t, 99, rng, { .ranged = false });
        const auto ranged = d2d::rules::player_blow(f, t, 99, rng, { .ranged = true });
        CHECK(melee.hit && melee.bleed && !melee.ranged);
        CHECK(ranged.hit && ranged.bleed && ranged.ranged);
        std::puts("PASS 2: player_blow propagates ranged flag to Blow");
    }

    // 3. Fight::land applies boss/ranged halving and uses mercenary level (not player level).
    {
        d2d::rules::Rng rng{ 77 };
        auto made = new_character(d, kBarbarian, "Bleeder", false, true, rng);
        Character c;
        c.name = made.header.name; c.header = made.header; c.character_class = kBarbarian;
        c.stats = made.stats; c.items = made.items;
        c.stats.values[kLevel] = 99;

        Level area = make_open_level(2);
        World w(&d, -1, -1);
        w.character = c;
        w.arrive(&area, 20.f, 20.f, "ow");

        const int zombie_row = d.monsters.row("zombie1");
        CHECK(zombie_row >= 0);
        auto normal_m = make_monster(d, zombie_row, 21.f, 20.f, rng, 0);
        auto boss_m = make_monster(d, zombie_row, 22.f, 20.f, rng, 0);
        boss_m.boss = d2d::rules::Boss::unique;
        normal_m.stats.hit_points = normal_m.hit_points = 50000;
        boss_m.stats.hit_points = boss_m.hit_points = 50000;
        w.fight.monsters = { normal_m, boss_m };

        d2d::rules::Blow b_melee; b_melee.hit = true; b_melee.bleed = true; b_melee.phys = 1; b_melee.damage = 1; b_melee.ranged = false;
        d2d::rules::Blow b_ranged = b_melee; b_ranged.ranged = true;

        w.fight.damage_actor = 0;
        w.fight.land(0, b_melee, true, 1000);
        w.fight.land(1, b_melee, true, 1000);
        CHECK(std::fabs(w.fight.monsters[0].bleed_rate - 0.306) < 1e-6);
        CHECK(std::fabs(w.fight.monsters[1].bleed_rate - 0.153) < 1e-6);

        w.fight.land(0, b_ranged, true, 1040);
        w.fight.land(1, b_ranged, true, 1040);
        CHECK(std::fabs(w.fight.monsters[0].bleed_rate - 0.306) < 1e-6);
        CHECK(std::fabs(w.fight.monsters[1].bleed_rate - 0.153) < 1e-6);

        // Mercenary at level 30 uses merc_st.level (42 HP/sec melee normal, 21 boss, 10 boss ranged).
        w.fight.merc.emplace(make_monster(d, zombie_row, 20.f, 21.f, rng, 0));
        w.fight.merc_st.level = 30;
        w.fight.damage_actor = 1;
        w.fight.land(0, b_melee, false, 1080);
        w.fight.land(1, b_ranged, false, 1080);
        CHECK(std::fabs(w.fight.monsters[0].bleed_rate - d2d::rules::open_wounds_per_sec(30, false, false) / 1000.0) < 1e-6);
        CHECK(std::fabs(w.fight.monsters[1].bleed_rate - d2d::rules::open_wounds_per_sec(30, true, true) / 1000.0) < 1e-6);
        CHECK(w.fight.monsters[0].bleed_rate < 0.05); // strictly less than clvl 99 (0.306)
        std::puts("PASS 3: Fight::land applies boss/ranged Open Wounds penalties and uses mercenary level");
    }

    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL: %s\n", e.what());
    return 1;
}
