// SPDX-License-Identifier: GPL-3.0-or-later
#include <gamedata_load.hpp>
#include <world.hpp>
#include <uniques.hpp>

#include <cstdio>
#include <stdexcept>
#include <string>

using namespace d2d::game;
namespace rules = d2d::rules;

#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("unique_minion line ") + std::to_string(__LINE__) + ": " #x); } while (0)

int main(int argc, char** argv) try {
    if (argc < 2) return 1;
    setenv("D2D_SERIAL_LOADING", "1", 1);
    auto data = load_game_data(argv[1], std::filesystem::path(argv[1]) / "LODPatch_114d.exe", 3, false);
    CHECK(data);
    auto& d = *data;

    const int ztype = d.monsters.row("zombie1");
    CHECK(ztype >= 0);
    const auto& type = d.monsters.types[std::size_t(ztype)];

    for (int diff = 0; diff < 3; ++diff) {
        const auto mstats = rules::boss_stats(d.umods, type, rules::Boss::minion, {}, diff);
        const auto ustats = rules::boss_stats(d.umods, type, rules::Boss::unique, {}, diff);
        CHECK(mstats.level_add == 3);
        CHECK(mstats.exp_mult == 5);
        CHECK(mstats.level_add == ustats.level_add);
        CHECK(mstats.exp_mult == ustats.exp_mult);
    }
    std::puts("PASS 1: boss_stats(Boss::minion) applies +3 mlvl and 5x XP on Normal/NM/Hell");

    rules::Rng rng1{77}, rng2{77};
    auto normal = make_monster(d, ztype, 20.f, 20.f, rng1, 0);
    auto minion = make_monster(d, ztype, 20.f, 20.f, rng2, 0);
    make_boss(d, minion, rules::Boss::minion, {}, -1, 0, 0, rng2);
    CHECK(minion.stats.level == normal.stats.level + 3);
    CHECK(minion.stats.exp > normal.stats.exp * 4);
    CHECK(minion.stats.hit_points > normal.stats.hit_points);
    // Minions are NOT treated as boss/special targets for CB/OW/stun penalties.
    CHECK(!minion.target(d).boss);
    std::printf("PASS 2: make_boss(Boss::minion) zombie1 Normal lvl %d->%d hp %d->%d exp %d->%d (boss_flag=false)\n",
                normal.stats.level, minion.stats.level, normal.stats.hit_points, minion.stats.hit_points,
                normal.stats.exp, minion.stats.exp);

    // Champion stays +2 mlvl, 3x XP (unchanged).
    const auto champ = rules::boss_stats(d.umods, type, rules::Boss::champion, { 16 }, 0);
    CHECK(champ.level_add == 2 && champ.exp_mult == 3);
    std::puts("PASS 3: champion remains +2 mlvl and 3x XP");

    // Verify Hell XP ratio vs plain monster using same RNG seed.
    rules::Rng hr1{99}, hr2{99};
    auto hnorm = make_monster(d, ztype, 20.f, 20.f, hr1, 2);
    auto hmin = make_monster(d, ztype, 20.f, 20.f, hr2, 2);
    make_boss(d, hmin, rules::Boss::minion, {}, -1, 0, 2, hr2);
    CHECK(hmin.stats.level == hnorm.stats.level + 3);
    CHECK(hmin.stats.exp > hnorm.stats.exp * 4);
    std::printf("PASS 4: Hell zombie1 minion lvl %d->%d exp %d->%d\n",
                hnorm.stats.level, hmin.stats.level, hnorm.stats.exp, hmin.stats.exp);
    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL: %s\n", e.what());
    return 1;
}
