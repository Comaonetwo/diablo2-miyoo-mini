// SPDX-License-Identifier: GPL-3.0-or-later
// Verify LoD 1.14d Vengeance elemental damage scales strictly from ON-WEAPON physical damage:
// - Includes weapon base damage, on-weapon %ED, and on-weapon +min/+max.
// - Excludes Strength/Dex %ED, off-weapon %ED (Fortitude/Fanaticism/Might),
//   Demon/Undead %ED, off-weapon +min/+max (charms/rings), and kNormalDamage (111, Grief).
#include <combat.hpp>
#include <rules.hpp>

#include <array>
#include <cstdlib>
#include <iostream>

namespace {
void require(bool cond, const char* expr, int line) {
    if (!cond) {
        std::cerr << "FAIL line " << line << ": " << expr << "\n";
        std::exit(1);
    }
}
#define REQ(x) require((x), #x, __LINE__)
}  // namespace

int main() {
    using namespace d2d::d2s;
    using namespace d2d::rules;

    Tables tables;
    ItemBase wep_base{};
    wep_base.mindam = 50;
    wep_base.maxdam = 50;
    wep_base.str_bonus = 100;
    wep_base.dex_bonus = 0;
    tables.item_base["bsw"] = wep_base;

    Item weapon{};
    weapon.code = "bsw";
    weapon.durability = 20;
    weapon.max_durability = 20;

    ClassGains gains{};
    gains.to_hit = 20;

    Stats stats{};
    stats.values[kLevel] = 80;
    stats.values[kStr] = 150;
    stats.values[kDex] = 100;

    // 1. On-weapon +100% ED and +10 min/+10 max -> weapon dmg = 50*2 + 10 = 110 (min and max)
    // Off-weapon: +300% ED (Fortitude), +500% demon ED, +50 min/+50 max charms, +400 kNormalDamage (Grief)
    StatSum weapon_sum{};
    weapon_sum[kMinDamagePercent] = 100;
    weapon_sum[kMaxDamagePercent] = 100;
    weapon_sum[kMinDamage] = 10;
    weapon_sum[kMaxDamage] = 10;

    StatSum sum = weapon_sum;
    sum[kDamagePercent] = 300;
    sum[kDemonDamagePercent] = 500;
    sum[kMinDamage] += 50;
    sum[kMaxDamage] += 50;
    sum[kNormalDamage] = 400;

    const auto fighter = make_fighter(tables, &weapon, nullptr, sum, weapon_sum, stats, gains, 100, { 0, 0, 0, 0 });
    // vengeance bounds: 110..111 (in 256ths: 110<<8 .. 111<<8)
    std::cout << "vengeance_lo=" << (fighter.vengeance_lo >> 8) << " vengeance_hi=" << (fighter.vengeance_hi >> 8)
              << " phys_lo=" << (fighter.phys_lo >> 8) << " phys_pct=" << fighter.phys_pct << "\n";
    REQ((fighter.vengeance_lo >> 8) == 110);
    REQ((fighter.vengeance_hi >> 8) == 111);
    REQ((fighter.phys_lo >> 8) == 560);  // 110 + 50 charms + 400 Grief

    // Compare pure-physical (no Vengeance elem %) vs Vengeance (+100% fire/ltng/cold)
    Target demon{};
    demon.level = 1;
    demon.armor_class = 0;
    demon.demon = true;

    Swing base_swing{};
    base_swing.srcdam = 128;
    base_swing.ar_pct = 10000;

    Swing veng_swing = base_swing;
    veng_swing.fire_pct = 100;
    veng_swing.ltng_pct = 100;
    veng_swing.cold_pct = 100;
    veng_swing.cold_len = 50;

    Rng r1(12345u), r2(12345u);
    int phys_dmg = 0, veng_dmg = 0;
    // Pick a seed where hit lands without crit
    for (std::uint32_t s = 1; s < 50; ++s) {
        Rng a(s), b(s);
        auto bp = player_blow(fighter, demon, 80, a, base_swing);
        auto bv = player_blow(fighter, demon, 80, b, veng_swing);
        if (bp.hit && !bp.blocked && !bp.deadly && bv.hit && !bv.blocked && !bv.deadly) {
            phys_dmg = bp.damage;
            veng_dmg = bv.damage;
            break;
        }
    }
    REQ(phys_dmg > 0 && veng_dmg > 0);
    const int elem_added = veng_dmg - phys_dmg;
    // Authentic LoD 1.14d: 110 * (100% + 100% + 100%) = 330 total elemental damage.
    // (Old bug rolled ~560 * (1 + 1.5 str + 3.0 fort + 5.0 demon) = 5880 -> 17,640 elemental dmg = 53x!)
    std::cout << "phys_dmg=" << phys_dmg << " veng_dmg=" << veng_dmg << " elem_added=" << elem_added << " (expected 330)\n";
    REQ(elem_added == 330);

    // 2. Barehanded Vengeance: 1-2 base damage, NOT scaled by Str or off-weapon ED
    StatSum empty_wep{};
    const auto bare = make_fighter(tables, nullptr, nullptr, sum, empty_wep, stats, gains, 100, { 0, 0, 0, 0 });
    REQ((bare.vengeance_lo >> 8) == 1);
    REQ((bare.vengeance_hi >> 8) == 2);

    std::cout << "PASS vengeance_weapon_base_damage: on-weapon only, ignores Str/off-ED/demon-ED/charms/Grief\n";
    return 0;
}
