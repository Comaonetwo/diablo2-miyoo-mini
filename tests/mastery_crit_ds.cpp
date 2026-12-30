// SPDX-License-Identifier: GPL-3.0-or-later
// Weapon mastery crit (stat 344) rolls independently of Deadly Strike
// (stat 141): either one doubles physical damage once, never 4x.
// LoD 1.14d: any of mastery crit / critical strike / deadly strike
// doubles (FUN_0057b7d0, combat.hpp player_blow).
#include <combat.hpp>
#include <d2s_items.hpp>

#include <cassert>
#include <cstdio>

using namespace d2d::rules;
using namespace d2d::d2s;

static Fighter base_fighter(int mastery_crit, int deadly) {
    Fighter f;
    f.phys_lo = f.phys_hi = 10 << 8;  // fixed 10 physical, before crit
    f.ar_base = 100000;               // hit chance clamps at 95
    f.mastery_crit = mastery_crit;
    f.deadly = deadly;
    return f;
}

// Every hit must deal exactly `expected` phys; misses are allowed (5%).
static void check_all_hits(int mastery_crit, int deadly, int expected) {
    Target target;  // armor 0, level 1, no resistances / block
    int hits = 0;
    for (std::uint32_t seed = 1; seed <= 200; ++seed) {
        Rng rng{seed};
        const auto blow = player_blow(base_fighter(mastery_crit, deadly), target, 30, rng);
        if (!blow.hit) continue;
        ++hits;
        assert(blow.phys == expected);  // 10 plain, 20 doubled, never 40
        assert(blow.phys <= 20);
        assert(blow.deadly == (expected == 20));
    }
    assert(hits >= 100);  // ~95% of 200; guard against a vacuous loop
}

int main(int argc, char**) {
    (void)argc;
    // make_fighter reads 344 and 141 independently.
    {
        Tables tables;
        StatSum sum{};
        sum[kPassiveMasteryMeleeCritical] = 25;  // 344
        sum[kDeadlyStrike] = 15;                 // 141
        Stats stats; stats.values[kLevel] = 30;
        const auto f = make_fighter(tables, nullptr, nullptr, sum, StatSum{}, stats, {}, 0, {});
        assert(f.mastery_crit == 25);
        assert(f.deadly == 15);
        assert(f.critical == 0);
    }
    check_all_hits(0, 0, 10);       // neither: plain damage
    check_all_hits(100, 0, 20);     // mastery crit alone doubles
    check_all_hits(0, 100, 20);     // Deadly Strike alone doubles
    check_all_hits(100, 100, 20);   // both: still 2x, never 4x (40)
    std::puts("PASS: mastery crit (344) independent of Deadly Strike; max 2x");
    return 0;
}
