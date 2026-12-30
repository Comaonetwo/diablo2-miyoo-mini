// SPDX-License-Identifier: GPL-3.0-or-later
// -% Target Defense (stat 116, item_fractionaltargetac): defense reduced by
// the clamped % against normal targets, halved against bosses / player-like
// targets; Ignore Target's Defense (stat 115) zeroes it first.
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
    // make_fighter: only weapon_sum (the attacking weapon) grants stat 116.
    Tables tables;
    StatSum sum{}, weapon_sum{};
    Stats stats; stats.values[kLevel] = 80; stats.values[kStr] = 10; stats.values[kDex] = 10;
    weapon_sum[kFractionalTargetAc] = 50;
    CHECK(make_fighter(tables, nullptr, nullptr, sum, weapon_sum, stats, {}, 0, {}).minus_target_def == 50);
    weapon_sum[kFractionalTargetAc] = 0; sum[kFractionalTargetAc] = 50;   // e.g. shield / charm only
    CHECK(make_fighter(tables, nullptr, nullptr, sum, weapon_sum, stats, {}, 0, {}).minus_target_def == 0);

    Fighter f = simple_fighter(1, 2, 1000);
    f.ar_base = 1000; f.minus_target_def = 50;
    Target target; target.hit_points = 100000; target.armor_class = 1000; target.level = 80;

    // Exact effective defense.
    CHECK(effective_defense(f, target) == 500);
    Target boss = target; boss.boss = true;
    CHECK(effective_defense(f, boss) == 750);
    Target player = target; player.player_like = true;
    CHECK(effective_defense(f, player) == 750);

    // Clamp at 100%: over-100% zeroes defense, negative is no reduction.
    Fighter over = f; over.minus_target_def = 150;
    CHECK(effective_defense(over, target) == 0);
    Fighter under = f; under.minus_target_def = -10;
    CHECK(effective_defense(under, target) == 1000);
    Fighter none = f; none.minus_target_def = 0;
    CHECK(effective_defense(none, target) == 1000);

    // ITD (115) sets defense to 0 on non-boss/non-player first; boss still halved.
    Fighter both = f; both.ignore_target_ac = true;
    CHECK(effective_defense(both, target) == 0);
    CHECK(effective_defense(both, boss) == 750);

    // Integration: 50% reduction lifts hit chance from ~50% to ~67% (AR 1000,
    // clvl == dlvl); boss/player-like halved reduction gives ~57%.
    CHECK(hits(f, target, 80, 400) > 220);
    CHECK(hits(f, boss, 80, 400) < 280);
    CHECK(hits(none, target, 80, 400) < 280);
    std::puts("PASS: 50% -> 500 normal, 25% -> 750 boss/player-like, clamp at 100%, ITD first");
    return 0;
}
