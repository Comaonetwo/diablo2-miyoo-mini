// SPDX-License-Identifier: GPL-3.0-or-later
// Ignore Target's Defense (stat 115, item_ignoretargetac): defense is 0
// against non-boss, non-player-like targets; bosses / players unaffected.
#include <combat.hpp>
#include <d2s_items.hpp>

#include <cstdio>
#include <cstdlib>

using namespace d2d::rules;
using namespace d2d::d2s;

#define CHECK(cond) do { if (!(cond)) { std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); return 1; } } while (0)

static int hits(Fighter fighter, Target target, int clvl, int trials) {
    Rng rng{1};
    int n = 0;
    for (int i = 0; i < trials; ++i) if (player_blow(fighter, target, clvl, rng).hit) ++n;
    return n;
}

int main() {
    // Direct hit-chance values from the spec example.
    CHECK(hit_chance(100, 0, 80, 80) == 95);
    CHECK(hit_chance(100, 5000, 80, 80) == 5);
    CHECK(hit_chance(100, 0, 1, 99) == 5);   // level factor clamps to 5

    // make_fighter: only weapon_sum (the attacking weapon) grants ITD.
    Tables tables;
    StatSum sum{}, weapon_sum{};
    Stats stats; stats.values[kLevel] = 80; stats.values[kStr] = 10; stats.values[kDex] = 10;
    weapon_sum[kIgnoreTargetAc] = 1;
    CHECK(make_fighter(tables, nullptr, nullptr, sum, weapon_sum, stats, {}, 0, {}).ignore_target_ac);
    weapon_sum[kIgnoreTargetAc] = 0; sum[kIgnoreTargetAc] = 1;   // e.g. shield / charm only
    CHECK(!make_fighter(tables, nullptr, nullptr, sum, weapon_sum, stats, {}, 0, {}).ignore_target_ac);

    Fighter itd = simple_fighter(1, 2, 100);
    itd.ar_base = 100; itd.ignore_target_ac = true;
    Fighter plain = itd; plain.ignore_target_ac = false;
    Target target; target.hit_points = 100000; target.armor_class = 5000; target.level = 80;

    CHECK(hits(itd, target, 80, 200) >= 150);      // ~95%
    CHECK(hits(plain, target, 80, 200) <= 30);     // ~5%
    Target boss = target; boss.boss = true;
    CHECK(hits(itd, boss, 80, 200) <= 30);         // bosses unaffected
    Target player = target; player.player_like = true;
    CHECK(hits(itd, player, 80, 200) <= 30);       // players / mercs unaffected
    Target low_level = target; low_level.level = 99;
    CHECK(hits(itd, low_level, 1, 200) <= 30);     // level clamp still applies
    std::puts("PASS: ITD zeroes defense vs normal targets only; boss/player_like and level clamp preserved");
    return 0;
}
