// SPDX-License-Identifier: GPL-3.0-or-later
#include <fight.hpp>
#include <gamedata_load.hpp>
#include <world.hpp>

#include <cstdlib>
#include <iostream>
#include <limits>

namespace {
void require(bool cond, const char* expr, int line) {
    if (!cond) {
        std::cerr << "FAIL line " << line << ": " << expr << "\n";
        std::exit(1);
    }
}
#define REQ(x) require((x), #x, __LINE__)
}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) return 2;
    auto gd_opt = d2d::game::load_game_data(argv[1], {}, 3);
    REQ(gd_opt.has_value());
    auto& gd = *gd_opt;

    const auto it = gd.skills.by_name.find("Dragon Tail");
    REQ(it != gd.skills.by_name.end());
    const auto* dt = gd.skills.get(it->second);
    REQ(dt != nullptr);

    auto run_case = [&](int skill_lvl, int fm_pct, int dealt_phys, int fire_res) {
        d2d::game::World w(&gd, -1, -1);
        auto& f = w.fight;
        f.psum[d2d::d2s::kPassiveFireMastery] = fm_pct;
        d2d::game::Monster m;
        m.id = 1;
        m.type = 0;
        m.boss = d2d::rules::Boss::none;
        m.stats.hit_points = 10000;
        m.hit_points = 10000;
        m.stats.level = 1;
        m.unit.x = 10.0f;
        m.unit.y = 10.0f;
        m.boss_res = { -gd.monsters.types[0].diff[0].res[0], 0, fire_res - gd.monsters.types[0].diff[0].res[2], 0, 0, 0 };
        f.monsters.push_back(m);
        f.dragon_tail(*dt, 0, dealt_phys, 1000, skill_lvl);
        return 10000 - f.monsters[0].hit_points;
    };

    const int lvl = 20;
    const int base_pct = d2d::rules::eval_calc(gd.skills, dt->calc[0], {}, dt->id, lvl);
    REQ(base_pct > 0);
    // Use target with 0% phys and 0% fire res.

    const int dmg_no_fm = run_case(lvl, 0, 100, 0);
    const int dmg_100_fm = run_case(lvl, 100, 100, 0);
    const int expected_base = 100 * base_pct / 100;
    const int expected_fm = expected_base * 200 / 100;
    std::cout << "  base_pct=" << base_pct << " dmg(fm=0)=" << dmg_no_fm
              << " dmg(fm=100)=" << dmg_100_fm << " (expected " << expected_fm << ")\n";
    REQ(dmg_no_fm == expected_base);
    REQ(dmg_100_fm == expected_fm);

    // Fire-immune target (100% fire res) takes 0 splash damage.
    REQ(run_case(lvl, 100, 100, 100) == 0);
    // Verify 200% Fire Mastery triples (not adds +200%) the base fire splash.
    REQ(run_case(lvl, 200, 100, 0) == expected_base * 3);

    std::cout << "PASS dragon_tail_fire_mastery\n";
    return 0;
}
