// SPDX-License-Identifier: GPL-3.0-or-later
// Verify LoD 1.14d chill stacking & minimum velocity caps:
//   - Fight::monster_states() adds MonStats coldeffect to BOTH speed_pct (stat 67)
//     and anim_pct (stat 68) when chilled, clamping anim_pct at -85 (15% min attack rate).
//   - Monster movement speed stacks chill additively and floors at 25% of base
//     velocity (never the old 10% floor or multiplicative chill factor).
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <iostream>
#include <vector>

#include <ai.hpp>
#include <fight.hpp>
#include <gamedata_load.hpp>
#include <world.hpp>

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "usage: d2-monster-chill-velocity-caps-test <game-data-dir>\n";
        return 2;
    }
    const std::filesystem::path data_dir(argv[1]);
    auto gd_opt = d2d::game::load_game_data(data_dir, data_dir / "LODPatch_114d.exe", 3, false);
    assert(gd_opt && "load_game_data failed");
    auto& gd = *gd_opt;

    const int zombie_type = gd.monsters.row("zombie1");
    assert(zombie_type >= 0);
    const auto& ztype = gd.monsters.types[std::size_t(zombie_type)];
    const int cold_eff = ztype.diff[0].cold_effect;
    std::printf("zombie1 norm coldeffect=%d velocity=%d run=%d\n", cold_eff, ztype.velocity, ztype.run);
    std::fflush(stdout);
    assert(cold_eff < 0);

    auto make_arena = [&]() {
        d2d::game::Level arena;
        arena.id = 2;
        arena.ds1 = d2d::ds1::Map(64, 64, 0, 1);
        arena.walk.resize(64 * 5 * 64 * 5);
        return arena;
    };

    // 1. monster_states(): chill adds cold_effect to BOTH speed_pct and anim_pct.
    {
        auto arena = make_arena();
        d2d::game::World world(&gd, -1, -1);
        world.level = &arena;
        world.player.x = world.player.y = 20.f;
        auto& f = world.fight;
        f.monsters.clear();
        d2d::rules::Rng rng{ 3 };
        auto m = d2d::game::make_monster(gd, zombie_type, 20.f, 20.f, rng, 0);
        m.chill_until = 5000;
        f.monsters.push_back(m);

        f.monster_states(1000);
        std::printf("chilled only: speed_pct=%d anim_pct=%d\n", f.monsters[0].speed_pct, f.monsters[0].anim_pct);
        std::fflush(stdout);
        assert(f.monsters[0].speed_pct == cold_eff);
        assert(f.monsters[0].anim_pct == cold_eff);

        // Once chill expires, both revert to 0.
        f.monster_states(5000);
        assert(f.monsters[0].speed_pct == 0);
        assert(f.monsters[0].anim_pct == 0);

        // Stacked chill + Slows Target 75%: speed_pct sums additively (no premature clamp
        // before boss_speed/pace), anim_pct floors at -85 (15% min attack rate).
        f.monsters[0].chill_until = 9000;
        f.monsters[0].slow_pct = 75;
        f.monsters[0].slow_until = 9000;
        f.monster_states(2000);
        std::printf("chilled+slow75: speed_pct=%d anim_pct=%d\n", f.monsters[0].speed_pct, f.monsters[0].anim_pct);
        std::fflush(stdout);
        assert(f.monsters[0].speed_pct == cold_eff - 75);
        assert(f.monsters[0].anim_pct == -85);

        // Cold-immune / chill-immune monster (coldeffect == 0) is unaffected.
        int immune_type = -1;
        for (std::size_t i = 0; i < gd.monsters.types.size(); ++i) {
            if (gd.monsters.types[i].diff[2].cold_effect == 0 && gd.monsters.types[i].velocity > 0) {
                immune_type = int(i);
                break;
            }
        }
        assert(immune_type >= 0);
        f.monsters[0].type = immune_type;
        f.monsters[0].difficulty = 2;
        f.monsters[0].slow_pct = 0;
        f.monsters[0].slow_until = 0;
        f.monsters[0].chill_until = 9000;
        f.monster_states(2000);
        assert(f.monsters[0].speed_pct == 0);
        assert(f.monsters[0].anim_pct == 0);
    }

    // 2. Real monster movement step: chilled + slow_pct 75% MUST move at 25% floor,
    //    NOT old multiplicative chill * 10% floor (which would be 5% for coldeffect=-50).
    {
        auto walk_dist = [&](bool chilled, int slow_pct) -> float {
            auto arena = make_arena();
            d2d::game::World world(&gd, -1, -1);
            world.level = &arena;
            world.player.x = world.player.y = 50.f;
            auto& f = world.fight;
            f.monsters.clear();

            d2d::rules::Rng rng{ 3 };
            const int runner_type = gd.monsters.row("fallen1");
            assert(runner_type >= 0);
            auto m = d2d::game::make_monster(gd, runner_type, 10.1f, 10.1f, rng, 0);
            const float x0 = m.unit.x, y0 = m.unit.y;
            const int sx = int(std::floor(x0 * 5.f)), sy = int(std::floor(y0 * 5.f));
            m.mode = "WL";
            m.aware = true;
            m.wandering = true;
            m.chase = -1;
            m.unit.walking = true;
            m.steps = { { sx + 50, sy } };
            m.step = 0;
            m.end_x = sx + 50;
            m.end_y = sy;
            m.next_act = 10000;
            if (chilled) m.chill_until = 10000;
            if (slow_pct > 0) { m.slow_pct = slow_pct; m.slow_until = 10000; }
            f.monsters.push_back(m);
            f.monster_states(1000);
            d2d::game::Crowd crowd{};
            d2d::game::Foe foe{};
            foe.x = 30.f;
            foe.y = 10.1f;
            foe.alive = true;
            foe.level = 15;
            std::vector<d2d::game::Missile> missiles{};
            (void)d2d::game::monster_update(gd, arena, f.monsters[0], { &foe, 1 }, rng, 1000, 1.0f, crowd, missiles, f.monsters);
            return std::hypot(f.monsters[0].unit.x - x0, f.monsters[0].unit.y - y0);
        };
        const float d_base = walk_dist(false, 0);
        const float d_chill = walk_dist(true, 0);
        const float d_extreme = walk_dist(true, 75);
        std::printf("walk_dist: base=%.4f chill=%.4f extreme=%.4f ratio_chill=%.3f ratio_extreme=%.3f\n",
                    d_base, d_chill, d_extreme, d_chill / d_base, d_extreme / d_base);
        std::fflush(stdout);
        assert(d_base > 0.1f);
        const int runner_cold = gd.monsters.types[std::size_t(gd.monsters.row("fallen1"))].diff[0].cold_effect;
        const float exp_chill = float(std::max(100 + runner_cold, 25)) / 100.f;
        assert(std::fabs(d_chill / d_base - exp_chill) < 0.03f);
        // Extreme slow + chill MUST hit the 25% velocity floor, NOT 5% or 10%.
        assert(std::fabs(d_extreme / d_base - 0.25f) < 0.03f);
    }

    std::puts("PASS: monster chill stacking and 25% velocity floor verified on 1.14d MPQs");
    return 0;
}
