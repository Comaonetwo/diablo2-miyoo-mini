// SPDX-License-Identifier: GPL-3.0-or-later
// Per-level CB/OW/DS/Kick (stats 247/248/249/250) scale as val * clvl / 8.
#include <combat.hpp>
#include <d2s_items.hpp>

#include <cassert>
#include <cstdio>

using namespace d2d::rules;
using namespace d2d::d2s;

int main(int argc, char**) {
    (void)argc;
    Tables tables;
    // clvl 40: per-level value 8 -> +40; clvl 80: -> +80. Base values kept.
    for (int clvl : {40, 80}) {
        StatSum sum{};
        sum[kCrushingBlow] = 5; sum[kCrushingBlowPerLevel] = 8;
        sum[kOpenWounds] = 3; sum[kOpenWoundsPerLevel] = 8;
        sum[kKickDamage] = 10; sum[kKickDamagePerLevel] = 8;
        sum[kDeadlyStrike] = 2; sum[kDeadlyStrikePerLevel] = 8;
        Stats stats; stats.values[kLevel] = clvl;
        auto f = make_fighter(tables, nullptr, nullptr, sum, StatSum{}, stats, {}, 0, {});
        const int expected = clvl; // 8 * clvl / 8
        assert(f.crushing == 5 + expected);
        assert(f.open_wounds == 3 + expected);
        assert(f.kick_lo == 10 + expected);
        assert(f.kick_hi == 10 + expected);
        assert(f.deadly == 2 + expected); // 250 unchanged
    }
    // No per-level stats: base values only.
    {
        StatSum sum{}; sum[kCrushingBlow] = 5; sum[kOpenWounds] = 3; sum[kKickDamage] = 10;
        Stats stats; stats.values[kLevel] = 80;
        auto f = make_fighter(tables, nullptr, nullptr, sum, StatSum{}, stats, {}, 0, {});
        assert(f.crushing == 5 && f.open_wounds == 3 && f.kick_lo == 10 && f.kick_hi == 10);
    }
    std::puts("PASS: per-level CB/OW/Kick/DS scale as val*clvl/8 at clvl 40 and 80");
    return 0;
}
