// SPDX-License-Identifier: GPL-3.0-or-later
// Verify LoD 1.14d Charged Strike bolt targeting by MonStats2 size tier:
// - size 1: struck target is skipped by all bolts (ignored in bolt.struck)
// - size 2: partial subset of bolts can hit struck target
// - size 3 (e.g. Diablo, Baal, Mephisto, Duriel, Andariel): ALL bolts can hit
//   the struck target and deal lightning damage on missile_tick().
#include <fight.hpp>
#include <gamedata.hpp>
#include <gamedata_load.hpp>
#include <world.hpp>

#include <algorithm>
#include <cstdlib>
#include <iostream>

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
    setenv("D2D_SERIAL_LOADING", "1", 1);
    auto gd_opt = d2d::game::load_game_data(argv[1], std::filesystem::path(argv[1]) / "LODPatch_114d.exe", 3, false);
    REQ(gd_opt.has_value());
    auto& gd = *gd_opt;

    const int cs_id = 24;
    const auto* cs = gd.skills.get(cs_id);
    REQ(cs != nullptr && cs->srvdofunc == d2d::rules::ServerDoFunction::kChargedStrike);

    const int baal_row = gd.monsters.row("baalcrab");
    const int zombie_row = gd.monsters.row("zombie1");
    REQ(baal_row >= 0 && gd.monsters.types[std::size_t(baal_row)].size == 3);
    REQ(zombie_row >= 0 && gd.monsters.types[std::size_t(zombie_row)].size == 2);

    int size1_row = -1;
    for (int i = 0; i < int(gd.monsters.types.size()); ++i) {
        if (gd.monsters.types[std::size_t(i)].size == 1) {
            size1_row = i;
            break;
        }
    }
    REQ(size1_row >= 0);

    auto run_case = [&](int mon_row, int& total_bolts, int& skipped_bolts, int& hp_lost) {
        d2d::game::World world(&gd, 0, 0);
        auto& ch = world.character;
        ch.character_class = d2d::d2s::kAmazon;
        ch.header.cls = d2d::d2s::kAmazon;
        ch.header.status |= 0x20u;
        ch.header.name = "CsTest";
        ch.stats.values[d2d::d2s::kLevel] = 80;
        ch.stats.values[d2d::d2s::kMaxLife] = 1500 << 8;
        ch.stats.values[d2d::d2s::kLife] = 1500 << 8;
        ch.stats.values[d2d::d2s::kMaxMana] = 500 << 8;
        ch.stats.values[d2d::d2s::kMana] = 500 << 8;
        world.new_game();

        d2d::game::Level area;
        area.id = 2; // Blood Moor (non-town)
        area.ds1 = d2d::ds1::Map(48, 48, 0, 1);
        area.walk.assign(240 * 240, 0);

        auto& fight = world.fight;
        world.level = &area;
        fight.player.x = 20.0f;
        fight.player.y = 20.0f;
        fight.skill_level = [cs_id](int id) { return id == cs_id ? 20 : 0; };
        fight.skill_base = fight.skill_level;

        auto m = d2d::game::make_monster(gd, mon_row, fight.player.x + 1.0f, fight.player.y, fight.rng, 0);
        m.id = 777;
        m.killable = true;
        m.buried = false;
        m.aloft = false;
        m.stats.level = 1;
        m.stats.hit_points = 50000;
        m.hit_points = 50000;
        m.mode = "NU";
        fight.monsters = { m };
        fight.pending.clear();
        fight.missiles.clear();

        fight.strike_bolts(*cs, 0, 1000);
        // Count bolts that stayed in pending (flying outward) vs consumed on
        // immediate contact with the struck target, and how many skipped it.
        total_bolts = int(fight.pending.size());
        skipped_bolts = 0;
        for (const auto& bolt : fight.pending) {
            if (std::ranges::contains(*bolt.struck, 0)) ++skipped_bolts;
        }
        d2d::game::Crowd empty_crowd;
        hp_lost = 50000 - fight.monsters[0].hit_points;
        // Also step the real loop to ensure flying bolts behave cleanly.
        for (int f = 0; f < 5; ++f) {
            fight.world(true, 1000 + std::uint32_t(f * 40), 0.04f, empty_crowd);
        }
    };

    int t1 = 0, s1 = 0, d1 = 0;
    int t2 = 0, s2 = 0, d2 = 0;
    int t3 = 0, s3 = 0, d3 = 0;
    run_case(size1_row, t1, s1, d1);
    run_case(zombie_row, t2, s2, d2);
    run_case(baal_row, t3, s3, d3);

    std::cout << "size1: flying=" << t1 << " skipped=" << s1 << " dmg=" << d1 << "\n";
    std::cout << "size2: flying=" << t2 << " skipped=" << s2 << " dmg=" << d2 << "\n";
    std::cout << "size3(baal): flying=" << t3 << " skipped=" << s3 << " dmg=" << d3 << "\n";

    // size1: all bolts fly outward skipping target (0 dmg)
    REQ(t1 >= 3 && s1 == t1 && d1 == 0);
    // size2: partial subset hit target immediately & were consumed; remainder skip target
    REQ(t2 > 0 && t2 < t1 && s2 == t2 && d2 > 0);
    // size3 (Baal): ALL bolts hit target immediately & were consumed (0 left flying)
    REQ(t3 == 0 && s3 == 0 && d3 > d2);
    std::cout << "ALL CHARGED STRIKE BOSS BOLTS CHECKS PASSED\n";
    return 0;
}
