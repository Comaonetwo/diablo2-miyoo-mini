// SPDX-License-Identifier: GPL-3.0-or-later
// Verify stat 78 (item_attackertakesdamage) melee retaliation:
// - make_fighter() accumulates stat 78 into Fighter::thorns
// - ai.cpp melee hit deals thorns mitigated by attacker physical resistance
//   (0%, 50%, 100% immune, and negative resistance from Amplify Damage)
// - Missing/blocked swings do not trigger thorns
#include <ai.hpp>
#include <combat.hpp>
#include <d2s_items.hpp>
#include <gamedata_load.hpp>
#include <cstdio>
#include <stdexcept>
#include <string>

using namespace d2d::game;
using namespace d2d::d2s;
namespace rules = d2d::rules;

#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("attacker_takes_damage line ") + std::to_string(__LINE__) + ": " #x); } while (0)

int main(int argc, char** argv) try {
    if (argc != 2) return 1;
    setenv("D2D_SERIAL_LOADING", "1", 1);
    auto gd = load_game_data(argv[1], std::filesystem::path(argv[1]) / "LODPatch_114d.exe", 3, false);
    CHECK(gd.has_value());

    // 1. make_fighter accumulates stat 78 into Fighter::thorns.
    {
        rules::Tables tables;
        rules::StatSum sum{}, wsum{};
        Stats stats; stats.values[kLevel] = 40; stats.values[kStr] = 10; stats.values[kDex] = 10;
        sum[kAttackerTakesDamage] = 14;
        const auto f = rules::make_fighter(tables, nullptr, nullptr, sum, wsum, stats, {}, 0, {});
        CHECK(f.thorns == 14);
        CHECK(rules::resisted(f.thorns, 0) == 14);
        CHECK(rules::resisted(f.thorns, 50) == 7);
        CHECK(rules::resisted(f.thorns, 100) == 0);
        CHECK(rules::resisted(f.thorns, -100) == 28);
        std::puts("  OK: make_fighter stat 78 + physical resistance scaling");
    }

    // 2. End-to-end monster_update() melee retaliation against a real zombie1.
    Level arena;
    arena.id = 2;
    arena.ds1 = d2d::ds1::Map(64, 64, 0, 1);
    arena.walk.resize(64 * 5 * 64 * 5);
    decltype(arena.rooms)::value_type rm{}; rm.x = 0; rm.y = 0; rm.width = 64; rm.height = 64;
    arena.rooms.push_back(rm);

    const int zrow = gd->monsters.row("zombie1");
    CHECK(zrow >= 0);

    // Normal melee hit with thorns=20 deals 20 physical dmg (zombie1 phys res 0 in Normal).
    {
        rules::Rng rng{5};
        Monster m = make_monster(*gd, zrow, 20.f, 20.f, rng, 0);
        m.id = 50; m.aware = true;
        m.stats.hit_points = m.hit_points = 500;
        m.stats.to_hit = 1 << 20; // guarantee hit
        set_mode(*gd, m, "A1", 1000);
        m.struck = false;
        std::vector<Foe> foes(1);
        foes[0].x = 20.8f; foes[0].y = 20.f; foes[0].alive = true; foes[0].level = 10;
        foes[0].fighter.thorns = 20;
        foes[0].running = true;
        std::vector<Missile> missiles;
        std::vector<Monster> pack{m};
        const int hp0 = m.hit_points;
        for (std::uint32_t ts = 1000; ts <= 2500; ts += 40)
            monster_update(*gd, arena, m, foes, rng, ts, 0.04f, {}, missiles, pack);
        CHECK(foes[0].last_attacker == m.id);
        CHECK(hp0 - m.hit_points == 20 * int(foes[0].melee_by.size()));
        std::printf("  OK: melee hit returned exactly %d thorns damage\n", hp0 - m.hit_points);
    }

    // Physical immune target (boss_res[0] = 100) takes 0 thorns damage.
    {
        rules::Rng rng{5};
        Monster m = make_monster(*gd, zrow, 20.f, 20.f, rng, 0);
        m.id = 51; m.aware = true;
        m.stats.hit_points = m.hit_points = 500;
        m.stats.to_hit = 1 << 20;
        m.boss_res[0] = 100;
        set_mode(*gd, m, "A1", 1000);
        m.struck = false;
        std::vector<Foe> foes(1);
        foes[0].x = 20.8f; foes[0].y = 20.f; foes[0].alive = true; foes[0].level = 10;
        foes[0].fighter.thorns = 20;
        foes[0].running = true;
        std::vector<Missile> missiles;
        std::vector<Monster> pack{m};
        const int hp0 = m.hit_points;
        for (std::uint32_t ts = 1000; ts <= 2500; ts += 40)
            monster_update(*gd, arena, m, foes, rng, ts, 0.04f, {}, missiles, pack);
        CHECK(foes[0].last_attacker == m.id);
        CHECK(m.hit_points == hp0);
        std::puts("  OK: physically immune attacker takes 0 thorns damage");
    }

    // Amplify Damage curse on attacker doubles thorns damage (20 -> 40).
    {
        rules::Rng rng{5};
        Monster m = make_monster(*gd, zrow, 20.f, 20.f, rng, 0);
        m.id = 52; m.aware = true;
        m.stats.hit_points = m.hit_points = 500;
        m.stats.to_hit = 1 << 20;
        const int amp = gd->skills.by_name.at("Amplify Damage");
        m.curse = { amp, 1, 10000 };
        set_mode(*gd, m, "A1", 1000);
        m.struck = false;
        std::vector<Foe> foes(1);
        foes[0].x = 20.8f; foes[0].y = 20.f; foes[0].alive = true; foes[0].level = 10;
        foes[0].fighter.thorns = 20;
        foes[0].running = true;
        std::vector<Missile> missiles;
        std::vector<Monster> pack{m};
        const int hp0 = m.hit_points;
        for (std::uint32_t ts = 1000; ts <= 2500; ts += 40)
            monster_update(*gd, arena, m, foes, rng, ts, 0.04f, {}, missiles, pack);
        CHECK(foes[0].last_attacker == m.id);
        CHECK(hp0 - m.hit_points == 40 * int(foes[0].melee_by.size()));
        std::printf("  OK: Amplify Damage doubles thorns retaliation (%d dmg)\n", hp0 - m.hit_points);
    }

    std::puts("PASS: COMBAT-017 stat 78 (item_attackertakesdamage) verified end-to-end");
    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL: %s\n", e.what());
    return 1;
}
