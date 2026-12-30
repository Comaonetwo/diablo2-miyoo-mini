// SPDX-License-Identifier: GPL-3.0-or-later
// Stat 111 (item_normaldamage, e.g. Grief) is flat +Damage: it joins the
// weapon's min/max before off-weapon ED (stat 25) and before Deadly Strike
// / critical doubling in player_blow.
#include <combat.hpp>
#include <cstdio>
#include <stdexcept>
using namespace d2d::rules;
#define CHECK(x) do{if(!(x))throw std::runtime_error("normal_damage line "+std::to_string(__LINE__)+": " #x);}while(0)

int main() try {
    Tables tables;
    tables.item_base["w10"] = { .mindam = 10, .maxdam = 20 };
    d2d::d2s::Item weapon; weapon.code = "w10";
    d2d::d2s::Stats stats;
    stats.values[d2d::d2s::kStr] = 0; stats.values[d2d::d2s::kDex] = 100; stats.values[d2d::d2s::kLevel] = 1;
    // Baseline, no flat damage: +50% off-weapon ED only.
    StatSum base{}; base[25] = 50;
    auto f = make_fighter(tables, &weapon, nullptr, base, StatSum{}, stats, {}, 0, {});
    CHECK(f.min == 15 && f.max == 30);                    // 10-20 x 1.5
    CHECK(f.phys_lo == 10 << 8 && f.phys_hi == 20 << 8 && f.phys_pct == 50);
    // Flat +5 (stat 111) before the +50%: (10+5) x 1.5 = 22, (20+5) x 1.5 = 37.
    // Added after ED it would be 20 / 35.
    StatSum flat = base; flat[111] = 5;
    f = make_fighter(tables, &weapon, nullptr, flat, StatSum{}, stats, {}, 0, {});
    CHECK(f.min == 22 && f.max == 37);
    CHECK(f.phys_lo == 15 << 8 && f.phys_hi == 25 << 8 && f.phys_pct == 50);
    auto bounds = physical_damage_bounds(f, Swing{});
    CHECK(bounds.first == (15 << 8) + (15 << 8) * 50 / 100);
    CHECK(bounds.second == (25 << 8) + (25 << 8) * 50 / 100);
    // Flat damage also joins after weapon ED (stats 17/18 in weapon_sum).
    StatSum wsum{}; wsum[17] = wsum[18] = 50;
    StatSum only_flat{}; only_flat[111] = 5;
    f = make_fighter(tables, &weapon, nullptr, only_flat, wsum, stats, {}, 0, {});
    CHECK(f.min == 20 && f.max == 35);                    // 10 x 1.5 + 5, 20 x 1.5 + 5
    // Unarmed: flat damage on top of the 1-2 fist base, no ED.
    StatSum bare{}; bare[111] = 5;
    f = make_fighter(tables, nullptr, nullptr, bare, StatSum{}, stats, {}, 0, {});
    CHECK(f.min == 6 && f.max == 7);                      // (1+5), (2+5)
    // Deadly Strike (stat 141) at 100% doubles the ED-boosted, flat-joined roll.
    StatSum deadly = base; deadly[111] = 5; deadly[141] = 100;
    f = make_fighter(tables, &weapon, nullptr, deadly, StatSum{}, stats, {}, 0, {});
    CHECK(f.deadly == 100 && f.min == 22 && f.max == 37);
    bool seen = false;
    for (std::uint32_t seed = 1; seed <= 200 && !seen; ++seed) {
        Rng rng{seed};
        const Blow blow = player_blow(f, Target{}, 1, rng);
        if (!blow.hit) continue;
        seen = true;
        CHECK(blow.deadly);
        CHECK(blow.damage >= 44 && blow.damage <= 74);    // 2 x the 22..37 ED-boosted roll
    }
    CHECK(seen);
    printf("PASS stat 111 flat +Damage joins weapon min/max before ED and Deadly Strike doubling\n");
    return 0;
} catch (const std::exception& e) { fprintf(stderr, "%s\n", e.what()); return 1; }
