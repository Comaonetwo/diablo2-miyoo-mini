// SPDX-License-Identifier: GPL-3.0-or-later
#include <gamedata_load.hpp>
#include <world.hpp>

#include <cstdio>
#include <stdexcept>
#include <string>

using namespace d2d::game;
using namespace d2d::d2s;

#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("exp_ratio line ") + std::to_string(__LINE__) + ": " #x); } while (0)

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

    // 1. Real 1.14d Experience.txt ExpRatio values loaded correctly.
    CHECK(d.exp_ratio.size() >= 100);
    CHECK(d.exp_ratio[1] == 1024);
    CHECK(d.exp_ratio[69] == 1024);
    CHECK(d.exp_ratio[70] == 976);
    CHECK(d.exp_ratio[80] == 496);
    CHECK(d.exp_ratio[85] == 256);
    CHECK(d.exp_ratio[90] == 61);
    CHECK(d.exp_ratio[95] == 15);
    CHECK(d.exp_ratio[98] == 6);
    std::puts("PASS 1: Real 1.14d Experience.txt ExpRatio loaded accurately");

    // 2. kill_exp() applies ExpRatio / 1024 cleanly and preserves default=1024.
    CHECK(d2d::rules::kill_exp(10240, 85, 85) == 10240);
    CHECK(d2d::rules::kill_exp(10240, 85, 85, d.exp_ratio[85]) == 2560);
    CHECK(d2d::rules::kill_exp(102400, 90, 90, d.exp_ratio[90]) == 6100);
    CHECK(d2d::rules::kill_exp(102400, 98, 98, d.exp_ratio[98]) == 600);
    std::puts("PASS 2: kill_exp() applies ExpRatio / 1024");

    // 3. End-to-end Fight::killed() applies ExpRatio on Hell kills.
    {
        d2d::rules::Rng rng{ 123 };
        auto made = new_character(d, kBarbarian, "ExpAudit", false, true, rng);
        Character c;
        c.name = made.header.name; c.header = made.header; c.character_class = kBarbarian;
        c.stats = made.stats; c.items = made.items;
        c.stats.values[kLevel] = 90;
        c.stats.values[kExp] = d.exp_next[89];

        Level area = make_open_level(2);
        World w(&d, -1, -1);
        w.character = c;
        w.arrive(&area, 20.f, 20.f, "exp-test");

        const int zombie_row = d.monsters.row("zombie1");
        CHECK(zombie_row >= 0);
        auto m = make_monster(d, zombie_row, 21.f, 20.f, rng, 2);
        m.stats.level = 90;
        m.stats.exp = 102400;
        w.fight.monsters = { m };
        const auto exp_before = w.character.stats.values[kExp];
        w.fight.killed(0, 1000, true);
        const auto gained = w.character.stats.values[kExp] - exp_before;
        CHECK(gained == 6100);
        std::puts("PASS 3: Fight::killed() at clvl 90 gains 6100 instead of 102400 (ExpRatio=61/1024)");
    }

    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL: %s\n", e.what());
    return 1;
}
