// SPDX-License-Identifier: GPL-3.0-or-later
// Verify LoD 1.14d FUN_0062d300 base weapon damage scaling in make_fighter():
//   - Low-quality (quality == 1) scales base damage by 3/4 (floored at 1 min / 2 max).
//   - Ethereal scales base damage by 3/2 (integer truncation), BEFORE on-weapon %ED.
//   - Applies to melee (1H/2H) and throwing weapons, and does not alter unarmed/broken.
#include <cassert>
#include <cstdio>

#include "components/rules/combat.hpp"

int main() {
    using namespace d2d::d2s;
    using namespace d2d::rules;

    Tables tables;
    ItemBase ba;
    ba.mindam = 24;
    ba.maxdam = 71;
    ba.throw_min = 10;
    ba.throw_max = 31;
    ba.str_bonus = 0;
    ba.dex_bonus = 0;
    tables.item_base["7wa"] = ba;

    ItemBase tiny;
    tiny.mindam = 1;
    tiny.maxdam = 2;
    tables.item_base["ssd"] = tiny;

    Stats stats;
    stats.values[kLevel] = 80;
    stats.values[kStr] = 100;
    stats.values[kDex] = 100;
    ClassGains gains;
    const std::array<int, 4> res{};

    auto build = [&](const Item* weapon, int on_wep_ed, bool throwing = false) {
        StatSum sum{}, wsum{};
        sum[kMinDamagePercent] = wsum[kMinDamagePercent] = on_wep_ed;
        sum[kMaxDamagePercent] = wsum[kMaxDamagePercent] = on_wep_ed;
        return make_fighter(tables, weapon, nullptr, sum, wsum, stats, gains, 0, res, nullptr, throwing);
    };

    // 1. Normal Berserker Axe: 24-71
    Item norm{};
    norm.code = "7wa";
    norm.quality = 2;
    const auto f_norm = build(&norm, 0);
    std::printf("norm: %d-%d\n", f_norm.min, f_norm.max);
    assert(f_norm.min == 24 && f_norm.max == 71);

    // 2. Ethereal Berserker Axe: int(24*3/2)=36, int(71*3/2)=106
    Item eth = norm;
    eth.ethereal = true;
    const auto f_eth = build(&eth, 0);
    std::printf("eth: %d-%d\n", f_eth.min, f_eth.max);
    assert(f_eth.min == 36 && f_eth.max == 106);

    // 3. Ethereal + 150% on-weapon ED (scales AFTER 3/2): 36*250/100=90, 106*250/100=265
    const auto f_eth_ed = build(&eth, 150);
    std::printf("eth+150ed: %d-%d\n", f_eth_ed.min, f_eth_ed.max);
    assert(f_eth_ed.min == 90 && f_eth_ed.max == 265);

    // 4. Ethereal throwing: int(10*3/2)=15, int(31*3/2)=46
    const auto f_eth_throw = build(&eth, 0, true);
    std::printf("eth throw: %d-%d\n", f_eth_throw.min, f_eth_throw.max);
    assert(f_eth_throw.min == 15 && f_eth_throw.max == 46);

    // 5. Low-quality Berserker Axe: int(24*3/4)=18, int(71*3/4)=53
    Item lowq = norm;
    lowq.quality = 1;
    const auto f_lowq = build(&lowq, 0);
    std::printf("lowq: %d-%d\n", f_lowq.min, f_lowq.max);
    assert(f_lowq.min == 18 && f_lowq.max == 53);

    // 6. Low-quality tiny weapon (1-2): floor stays 1-2, never 0-1
    Item low_tiny{};
    low_tiny.code = "ssd";
    low_tiny.quality = 1;
    const auto f_tiny = build(&low_tiny, 0);
    std::printf("low tiny: %d-%d\n", f_tiny.min, f_tiny.max);
    assert(f_tiny.min == 1 && f_tiny.max == 2);

    // 7. Broken ethereal weapon stays unarmed 1-2
    Item brk = eth;
    brk.flags |= 0x100;
    brk.max_durability = 20;
    brk.durability = 0;
    const auto f_brk = build(&brk, 150);
    std::printf("broken eth: %d-%d\n", f_brk.min, f_brk.max);
    assert(f_brk.min == 1 && f_brk.max == 2);

    std::puts("PASS: ethereal 3/2 and low-quality 3/4 weapon base damage verified");
    return 0;
}
