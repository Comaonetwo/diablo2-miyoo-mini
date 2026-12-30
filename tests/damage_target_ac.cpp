// SPDX-License-Identifier: GPL-3.0-or-later
// Stat 120 (item_damagetargetac, -Monster Defense Per Hit): weapon-only,
// accumulates flat defense loss on successful hits, effective defense
// never below 0.
#include <combat.hpp>
#include <d2s_items.hpp>

#include <cstdio>

using namespace d2d::rules;
using namespace d2d::d2s;

#define CHECK(cond) do { if (!(cond)) { std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); return 1; } } while (0)

int main() {
    // make_fighter: only weapon_sum grants stat 120.
    Tables tables;
    StatSum sum{}, weapon_sum{};
    Stats stats; stats.values[kLevel] = 80; stats.values[kStr] = 10; stats.values[kDex] = 10;
    weapon_sum[kDamageTargetAc] = 25;
    CHECK(make_fighter(tables, nullptr, nullptr, sum, weapon_sum, stats, {}, 0, {}).def_per_hit == 25);
    weapon_sum[kDamageTargetAc] = 0; sum[kDamageTargetAc] = 25;   // e.g. shield / charm only
    CHECK(make_fighter(tables, nullptr, nullptr, sum, weapon_sum, stats, {}, 0, {}).def_per_hit == 0);
    weapon_sum[kDamageTargetAc] = -5;
    CHECK(make_fighter(tables, nullptr, nullptr, sum, weapon_sum, stats, {}, 0, {}).def_per_hit == 0);

    Fighter f = simple_fighter(1, 2, 1000);
    f.ar_base = 1000; f.def_per_hit = 250;
    Target target; target.hit_points = 100000; target.armor_class = 1000; target.level = 80;

    CHECK(effective_defense(f, target) == 1000);
    apply_defense_per_hit(target, 250);
    CHECK(target.def_per_hit_reduction == 250);
    CHECK(effective_defense(f, target) == 750);
    apply_defense_per_hit(target, 250);
    CHECK(effective_defense(f, target) == 500);
    // Non-positive hits do not accumulate.
    apply_defense_per_hit(target, 0);
    apply_defense_per_hit(target, -10);
    CHECK(target.def_per_hit_reduction == 500);
    // Accumulation caps at armor class: effective defense never below 0.
    apply_defense_per_hit(target, 10000);
    CHECK(target.def_per_hit_reduction == 1000);
    CHECK(effective_defense(f, target) == 0);
    // Zero-defense target: no accumulation, still 0.
    Target bare; bare.armor_class = 0;
    apply_defense_per_hit(bare, 10);
    CHECK(bare.def_per_hit_reduction == 0);
    CHECK(effective_defense(f, bare) == 0);

    // Combined with stat 116 (LoD 1.14d): flat loss (stat 120) BEFORE -% Target Defense (stat 116).
    Fighter pct = f; pct.minus_target_def = 50;
    Target t2; t2.armor_class = 1000;
    apply_defense_per_hit(t2, 400);
    CHECK(effective_defense(pct, t2) == 300); // (1000 - 400) * 50%
    apply_defense_per_hit(t2, 400);
    CHECK(effective_defense(pct, t2) == 100); // (1000 - 800) * 50%
    apply_defense_per_hit(t2, 400);
    CHECK(effective_defense(pct, t2) == 0);   // (1000 - 1000) * 50%

    // player_blow reports the per-hit amount only on a hit.
    Rng rng{1};
    Fighter sure = f; sure.ar_base = 100000;
    Target dummy; dummy.hit_points = 100000; dummy.armor_class = 0; dummy.level = 1;
    Blow blow = player_blow(sure, dummy, 80, rng);
    CHECK(blow.hit && blow.def_per_hit == 250);
    std::puts("PASS: stat 120 accumulates per hit, weapon-only, effective defense >= 0");
    return 0;
}
