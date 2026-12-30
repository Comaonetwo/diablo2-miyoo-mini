// SPDX-License-Identifier: GPL-3.0-or-later
// PERLVL-010: per-level elemental max damage 226..229 (op=2, p=3, base=level)
// add stat * clvl / 8 to the respective elemental max before mastery
// scaling: 226 cold, 227 fire, 228 lightning, 229 poison. Max >= min.
#include <combat.hpp>
#include <cstdio>
#include <stdexcept>
using namespace d2d::d2s;
#define CHECK(x) do{if(!(x))throw std::runtime_error("perlevel_elem_dmg line "+std::to_string(__LINE__)+": " #x);}while(0)

static d2d::rules::Fighter fighter_at(int level, const d2d::rules::StatSum& sum) {
    d2d::rules::Tables tables;
    Stats stats; stats.values[kLevel] = level; stats.values[kStr] = 20; stats.values[kDex] = 20;
    d2d::rules::ClassGains gains;
    return d2d::rules::make_fighter(tables, nullptr, nullptr, sum, {}, stats, gains, 0, {0, 0, 0, 0});
}

int main() try {
    // Spec example: clvl 80, {227, 0, 8} -> +80 fire max (elem[0]).
    d2d::rules::StatSum sum{};
    sum[227] = 8;
    auto f = fighter_at(80, sum);
    CHECK(f.elem[0].first == 0);
    CHECK(f.elem[0].second == 80);
    // All four at clvl 80, value 8 -> 80 each. elem order: fire, lightning, cold, poison.
    sum = {}; sum[226] = 8; sum[227] = 8; sum[228] = 8; sum[229] = 8;
    f = fighter_at(80, sum);
    CHECK(f.elem[0].second == 80);  // fire
    CHECK(f.elem[1].second == 80);  // lightning
    CHECK(f.elem[2].second == 80);  // cold
    CHECK(f.poison.high == 80);     // poison rate (elem[3] needs poison length)
    // Flat max stacks with per-level: fire max 10 + 8*80/8 = 90.
    sum = {}; sum[kFireMaxDamage] = 10; sum[227] = 8;
    CHECK(fighter_at(80, sum).elem[0].second == 90);
    // Eighths rounding: 8 * 1 / 8 == 1 at clvl 1.
    CHECK(fighter_at(1, sum).elem[0].second == 11);
    // Mastery scales after per-level addition: fire mastery +25% -> 80*125/100 = 100.
    sum = {}; sum[227] = 8; sum[kPassiveFireMastery] = 25; sum[kFireMinDamage] = 10;
    f = fighter_at(80, sum);
    CHECK(f.elem[0].first == 12);   // 10 * 125 / 100
    CHECK(f.elem[0].second == 100);
    // Other masteries independent: lightning +50% -> 80*150/100 = 120, cold +0 -> 80.
    sum = {}; sum[228] = 8; sum[226] = 8; sum[kPassiveLightningMastery] = 50;
    f = fighter_at(80, sum);
    CHECK(f.elem[1].second == 120);
    CHECK(f.elem[2].second == 80);
    // Poison mastery scales the per-level max: +25% -> 100.
    sum = {}; sum[229] = 8; sum[kPassivePoisonMastery] = 25;
    CHECK(fighter_at(80, sum).poison.high == 100);
    // max >= min: min 50 with no max -> hi clamped up to lo.
    sum = {}; sum[kFireMinDamage] = 50;
    f = fighter_at(80, sum);
    CHECK(f.elem[0].first == 50 && f.elem[0].second == 50);
    sum = {}; sum[kPoisonMinDamage] = 30;
    f = fighter_at(80, sum);
    CHECK(f.poison.low == 30 && f.poison.high == 30);
    // No per-level stats: unchanged.
    sum = {}; sum[kColdMaxDamage] = 7; sum[kColdMinDamage] = 3;
    f = fighter_at(80, sum);
    CHECK(f.elem[2].first == 3 && f.elem[2].second == 7);
    puts("PASS per-level elemental max damage 226..229 scale by clvl/8 before mastery, max >= min");
    return 0;
} catch (const std::exception& e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
