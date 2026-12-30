// SPDX-License-Identifier: GPL-3.0-or-later
// Per-level flat absorb: ItemStatCost 234..237 (op=2, base=level) add
// sum * clvl / 8 to the flat absorb channels 149 (cold), 143 (fire),
// 145 (lightning), 147 (magic) — the MPQ op_stat1 mapping, not the
// numeric order of the ids.
#include <combat.hpp>
#include <cstdio>
#include <stdexcept>
using namespace d2d::d2s;
#define CHECK(x) do{if(!(x))throw std::runtime_error("perlevel_absorb line "+std::to_string(__LINE__)+": " #x);}while(0)

static d2d::rules::Fighter fighter_at(int level, const d2d::rules::StatSum& sum) {
    d2d::rules::Tables tables;
    Stats stats; stats.values[kLevel] = level; stats.values[kStr] = 20; stats.values[kDex] = 20;
    d2d::rules::ClassGains gains;
    return d2d::rules::make_fighter(tables, nullptr, nullptr, sum, {}, stats, gains, 0, {0, 0, 0, 0});
}

int main() try {
    d2d::rules::StatSum sum{};
    sum[234] = 5;  // cold /lvl  -> 149: 5 * 80 / 8 = 50 (Blackoak Shield example)
    sum[235] = 2;  // fire /lvl  -> 143: 2 * 80 / 8 = 20
    sum[236] = 3;  // ltng /lvl  -> 145: 3 * 80 / 8 = 30
    sum[237] = 4;  // magic /lvl -> 147: 4 * 80 / 8 = 40
    auto f = fighter_at(80, sum);
    // absorb_flat order: fire, lightning, cold, magic.
    CHECK(f.absorb_flat[0] == 20);
    CHECK(f.absorb_flat[1] == 30);
    CHECK(f.absorb_flat[2] == 50);
    CHECK(f.absorb_flat[3] == 40);
    // Flat and per-level stack; pct cap untouched.
    sum[143] = 1; sum[145] = 1; sum[149] = 1; sum[147] = 1;
    sum[142] = 99; sum[144] = 99; sum[148] = 99; sum[146] = 99;
    f = fighter_at(80, sum);
    CHECK(f.absorb_flat[0] == 21); CHECK(f.absorb_flat[1] == 31);
    CHECK(f.absorb_flat[2] == 51); CHECK(f.absorb_flat[3] == 41);
    CHECK(f.absorb_pct[0] == 40 && f.absorb_pct[1] == 40 && f.absorb_pct[2] == 40 && f.absorb_pct[3] == 40);
    // Eighths rounding: 5 * 1 / 8 == 0.
    CHECK(fighter_at(1, sum).absorb_flat[2] == 1);
    // Mitigation: 100 cold in 256ths against 50 flat cold absorb -> 50 taken.
    d2d::rules::StatSum cold{}; cold[234] = 5;
    auto defender = fighter_at(80, cold);
    auto taken = d2d::rules::incoming_damage(defender, {0, 0, 0, 100 * 256, 0});
    CHECK(taken.elemental == 50); CHECK(taken.damage == 50);
    puts("PASS per-level flat absorb 234..237 map to 149/143/145/147 and mitigate damage");
    return 0;
} catch (const std::exception& e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
