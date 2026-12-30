// SPDX-License-Identifier: GPL-3.0-or-later
#include <gamedata_load.hpp>
#include <world.hpp>

#include <cstdio>
#include <stdexcept>
#include <string>

using namespace d2d::game;
using namespace d2d::d2s;

#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("add_experience line ") + std::to_string(__LINE__) + ": " #x); } while (0)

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
    CHECK(kAddExperience == 85);

    // 1. No bonus preserves post-penalty / ExpRatio result.
    CHECK(d2d::rules::kill_exp(10240, 85, 85) == 10240);
    CHECK(d2d::rules::kill_exp(10240, 85, 85, d.exp_ratio[85]) == 2560);
    // 2. Bonus applies after penalties and ExpRatio: xp * (100+pct) / 100.
    CHECK(d2d::rules::kill_exp(1000, 10, 10, 1024, 25) == 1250);
    CHECK(d2d::rules::kill_exp(1000, 10, 10, 1024, 10) == 1100);
    CHECK(d2d::rules::kill_exp(10240, 85, 85, d.exp_ratio[85], 100) == 5120);
    // Outlevelled (clvl 20 vs mlvl 10 -> 13/256 = 260), then +25% -> 325.
    CHECK(d2d::rules::kill_exp(5120, 20, 10, 1024, 25) == 325);
    std::puts("PASS 1-2: kill_exp() stat-85 scaling after penalties/ExpRatio");

    // 3. Large Hell-boss value: 64-bit intermediate, no 32-bit overflow.
    // 2,000,000,000 * 150 / 100 = 3,000,000,000 (exceeds INT32_MAX).
    CHECK(d2d::rules::kill_exp(2000000000, 90, 90, 1024, 50) == 3000000000LL);
    std::puts("PASS 3: 64-bit intermediate avoids 32-bit overflow");

    // 4. End-to-end: Fight::killed() uses psum[kAddExperience].
    {
        d2d::rules::Rng rng{ 123 };
        auto made = new_character(d, kBarbarian, "AddExp", false, true, rng);
        Character c;
        c.name = made.header.name; c.header = made.header; c.character_class = kBarbarian;
        c.stats = made.stats; c.items = made.items;
        c.stats.values[kLevel] = 90;
        c.stats.values[kExp] = d.exp_next[89];
        Level area = make_open_level(2);
        World w(&d, -1, -1);
        w.character = c;
        w.arrive(&area, 20.f, 20.f, "add-exp-test");
        const int zombie_row = d.monsters.row("zombie1");
        CHECK(zombie_row >= 0);
        auto m = make_monster(d, zombie_row, 21.f, 20.f, rng, 2);
        m.stats.level = 90;
        m.stats.exp = 102400;
        w.fight.monsters = { m };
        w.fight.psum[d2d::d2s::kAddExperience] = 25;
        const auto exp_before = w.character.stats.values[kExp];
        w.fight.killed(0, 1000, true);
        // ExpRatio 61/1024 -> 6100, then +25% -> 7625.
        CHECK(w.character.stats.values[kExp] - exp_before == 7625);
        std::puts("PASS 4: Fight::killed() applies stat 85 after ExpRatio");
    }
    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL: %s\n", e.what());
    return 1;
}
