// SPDX-License-Identifier: GPL-3.0-or-later
#include <gamedata_load.hpp>
#include <world.hpp>

#include <cstdio>
#include <stdexcept>
#include <string>

using namespace d2d::game;
using namespace d2d::d2s;

#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("difficulty_leech line ") + std::to_string(__LINE__) + ": " #x); } while (0)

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

    // 1. DifficultyLevels.txt divisors loaded from real 1.14d MPQs.
    CHECK(d.life_steal_divisor[0] == 1);
    CHECK(d.life_steal_divisor[1] == 2);
    CHECK(d.life_steal_divisor[2] == 3);
    CHECK(d.mana_steal_divisor[0] == 1);
    CHECK(d.mana_steal_divisor[1] == 2);
    CHECK(d.mana_steal_divisor[2] == 3);
    std::puts("PASS 1: DifficultyLevels.txt LifeStealDivisor/ManaStealDivisor are {1,2,3}");

    // 2. player_blow applies life_steal_divisor / mana_steal_divisor cleanly.
    {
        d2d::rules::Rng rng{ 42 };
        d2d::rules::Fighter fighter = d2d::rules::simple_fighter(300, 300, 1 << 20);
        fighter.life_steal = 20;
        fighter.mana_steal = 10;

        auto make_target = [&](int diff, int res_phys, int drain) {
            d2d::rules::Target t;
            t.level = 1;
            t.armor_class = 0;
            t.res[0] = res_phys;
            t.drain = drain;
            t.life_steal_divisor = d.life_steal_divisor[std::size_t(diff)];
            t.mana_steal_divisor = d.mana_steal_divisor[std::size_t(diff)];
            return t;
        };

        const auto hit_n = d2d::rules::player_blow(fighter, make_target(0, 0, 100), 99, rng);
        const auto hit_nm = d2d::rules::player_blow(fighter, make_target(1, 0, 100), 99, rng);
        const auto hit_h = d2d::rules::player_blow(fighter, make_target(2, 0, 100), 99, rng);
        CHECK(hit_n.hit && hit_nm.hit && hit_h.hit);
        CHECK(hit_n.life == 60 && hit_n.mana == 30);
        CHECK(hit_nm.life == 30 && hit_nm.mana == 15);
        CHECK(hit_h.life == 20 && hit_h.mana == 10);

        // Drain effectiveness, physical resist, and 64-bit intermediate math.
        d2d::rules::Fighter big = d2d::rules::simple_fighter(10000, 10000, 1 << 20);
        big.life_steal = 10;
        big.mana_steal = 10;
        const auto scaled = d2d::rules::player_blow(big, make_target(2, 50, 50), 99, rng);
        CHECK(scaled.hit && scaled.life == 83 && scaled.mana == 83);

        // Drain=0 and physical immune yield zero leech.
        const auto zero_drain = d2d::rules::player_blow(fighter, make_target(2, 0, 0), 99, rng);
        const auto immune = d2d::rules::player_blow(fighter, make_target(2, 100, 100), 99, rng);
        CHECK(zero_drain.hit && zero_drain.life == 0 && zero_drain.mana == 0);
        CHECK(immune.hit && immune.life == 0 && immune.mana == 0);
        std::puts("PASS 2: player_blow scales life/mana leech by 1/1, 1/2, 1/3 with drain and resist");
    }

    // 3. Monster::target() propagates divisors by difficulty and Life Tap bypasses them.
    {
        d2d::rules::Rng rng{ 99 };
        auto made = new_character(d, kBarbarian, "LeechTest", false, true, rng);
        Character c;
        c.name = made.header.name; c.header = made.header; c.character_class = kBarbarian;
        c.stats = made.stats; c.items = made.items;
        c.stats.values[kLevel] = 80;
        c.stats.values[kMaxLife] = 1000 * 256;
        c.stats.values[kLife] = 100 * 256;
        c.stats.values[kMaxMana] = 500 * 256;
        c.stats.values[kMana] = 50 * 256;

        c.header.difficulty = { 0, 0, 0x80 }; // Hell
        Level area = make_open_level(2);
        World w(&d, -1, -1);
        w.character = c;
        w.arrive(&area, 20.f, 20.f, "leech");

        const int zombie_row = d.monsters.row("zombie1");
        CHECK(zombie_row >= 0);
        for (int diff = 0; diff < 3; ++diff) {
            auto m = make_monster(d, zombie_row, 21.f, 20.f, rng, diff);
            const auto t = m.target(d);
            CHECK(t.life_steal_divisor == d.life_steal_divisor[std::size_t(diff)]);
            CHECK(t.mana_steal_divisor == d.mana_steal_divisor[std::size_t(diff)]);
        }

        // End-to-end Hell leech via target_of() + Fight::land().
        auto hell_m = make_monster(d, zombie_row, 21.f, 20.f, rng, 2);
        hell_m.stats.hit_points = hell_m.hit_points = 50000;
        hell_m.stats.armor_class = 0;
        hell_m.stats.level = 1;
        hell_m.boss_res.fill(0);
        const int base_phys_res = d.monsters.types[std::size_t(zombie_row)].diff[2].res[0];
        hell_m.boss_res[0] = -base_phys_res; // normalize physical resist to 0%
        const int drain = d.monsters.types[std::size_t(zombie_row)].diff[2].drain;
        CHECK(drain > 0);
        w.fight.monsters = { hell_m };

        d2d::rules::Fighter fighter = d2d::rules::simple_fighter(300, 300, 1 << 20);
        fighter.life_steal = 20;
        fighter.mana_steal = 10;

        auto blow = d2d::rules::player_blow(fighter, w.fight.target_of(0), 99, rng);
        CHECK(blow.hit && !blow.blocked);
        const int expected_life = int(std::int64_t(blow.phys) * 20 * drain / 30000);
        const int expected_mana = int(std::int64_t(blow.phys) * 10 * drain / 30000);
        CHECK(blow.life == expected_life && blow.mana == expected_mana);

        const auto life_before = w.character.stats.values[kLife];
        const auto mana_before = w.character.stats.values[kMana];
        w.fight.damage_actor = 0;
        w.fight.land(0, blow, true, 1000);
        CHECK(w.character.stats.values[kLife] - life_before == (std::int64_t(expected_life) << 8));
        CHECK(w.character.stats.values[kMana] - mana_before == (std::int64_t(expected_mana) << 8));

        // Life Tap on Hell must still heal full 50% of physical damage (NOT divided by 3).
        const int life_tap_id = d.skills.by_name.at("Life Tap");
        const auto* lt_row = d.skills.get(life_tap_id);
        CHECK(lt_row && lt_row->auratarget == "lifetap");
        const int lt_pct = d2d::rules::eval_calc(d.skills, lt_row->calc[0], w.fight.calc_env(), lt_row->id, 1);
        CHECK(lt_pct == 50);

        w.character.stats.values[kLife] = 100 * 256;
        w.fight.monsters[0].curse = { life_tap_id, 1, 10000 };
        d2d::rules::Blow tap_blow;
        tap_blow.hit = true;
        tap_blow.phys = 300;
        tap_blow.damage = 300;
        tap_blow.life = 0; // isolate Life Tap healing from gear leech
        w.fight.land(0, tap_blow, true, 1040);
        CHECK(w.character.stats.values[kLife] - (100 * 256) == (std::int64_t(150) << 8));
        std::puts("PASS 3: Monster::target() propagates difficulty divisors; Life Tap stays full 50% on Hell");
    }

    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL: %s\n", e.what());
    return 1;
}
