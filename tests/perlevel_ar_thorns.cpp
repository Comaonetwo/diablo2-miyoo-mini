// SPDX-License-Identifier: GPL-3.0-or-later
// Per-level AR% and thorns: ItemStatCost 225 (item_tohitpercent_perlevel,
// p=1, /2) adds sum * clvl / 2 to ar_pct; 238 (item_thorns_perlevel, p=3,
// /8) adds sum * clvl / 8 to thorns.
#include <combat.hpp>
#include <cstdio>
#include <stdexcept>
using namespace d2d::d2s;
#define CHECK(x) do{if(!(x))throw std::runtime_error("perlevel_ar_thorns line "+std::to_string(__LINE__)+": " #x);}while(0)

static d2d::rules::Fighter fighter_at(int level, const d2d::rules::StatSum& sum) {
    d2d::rules::Tables tables;
    Stats stats; stats.values[kLevel] = level; stats.values[kStr] = 20; stats.values[kDex] = 20;
    d2d::rules::ClassGains gains;
    return d2d::rules::make_fighter(tables, nullptr, nullptr, sum, {}, stats, gains, 0, {0, 0, 0, 0});
}

int main() try {
    // Spec examples at clvl 80: {225, 2} -> +80% AR, {238, 8} -> +80 thorns.
    d2d::rules::StatSum sum{};
    sum[225] = 2; sum[238] = 8;
    auto f = fighter_at(80, sum);
    CHECK(f.ar_pct == 80);
    CHECK(f.thorns == 80);
    // ar_base = 20*5 - 35 = 65; attack_rating = 65 * 180 / 100 = 117.
    CHECK(f.attack_rating == 117);
    // Half / eighth scaling at clvl 40.
    f = fighter_at(40, sum);
    CHECK(f.ar_pct == 40);
    CHECK(f.thorns == 40);
    // Stacks with the flat stats 119 and 78.
    sum[119] = 10; sum[78] = 5;
    f = fighter_at(80, sum);
    CHECK(f.ar_pct == 90);
    CHECK(f.thorns == 85);
    // Integer-division rounding: 1 * 1 / 2 == 0, 2 * 1 / 2 == 1, 7 * 1 / 8 == 0, 8 * 1 / 8 == 1.
    d2d::rules::StatSum low{}; low[225] = 1; low[238] = 7;
    f = fighter_at(1, low);
    CHECK(f.ar_pct == 0); CHECK(f.thorns == 0);
    low[225] = 2; low[238] = 8;
    f = fighter_at(1, low);
    CHECK(f.ar_pct == 1); CHECK(f.thorns == 1);
    puts("PASS per-level AR% 225 (/2) and thorns 238 (/8)");
    return 0;
} catch (const std::exception& e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
