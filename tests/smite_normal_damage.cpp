// SPDX-License-Identifier: GPL-3.0-or-later
// Verify authentic LoD 1.14d item_normaldamage (stat 111: Grief, The Redeemer,
// Astreon's Iron Ward) applies to Smite base damage BEFORE %ED, and does NOT
// apply to Assassin Kick damage.
#include <combat.hpp>
#include <gamedata.hpp>
#include <gamedata_load.hpp>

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

int main(int argc, char** argv) {
    if (argc < 2) return 2;
    auto gd_opt = d2d::game::load_game_data(argv[1], {}, 3);
    REQ(gd_opt.has_value());
    const auto& gd = *gd_opt;

    d2d::d2s::Item shield;
    shield.code = "pab"; // Sacred Targe: 22-70 Smite
    shield.quality = 2; shield.identified = true;
    d2d::d2s::Item boots;
    boots.code = "uhb";  // Myrmidon Greaves: 83-149 Kick
    boots.quality = 2; boots.identified = true;
    d2d::d2s::Item weapon;
    weapon.code = "7cr"; // Phase Blade
    weapon.quality = 2; weapon.identified = true;

    const auto& sbase = gd.rules.item_base.at("pab");
    const auto& bbase = gd.rules.item_base.at("uhb");
    std::cout << "Sacred Targe smite=" << sbase.mindam << "-" << sbase.maxdam
              << " Myrmidon kick=" << bbase.mindam << "-" << bbase.maxdam << "\n";

    d2d::d2s::Stats stats;
    stats.values[d2d::d2s::kLevel] = 85;
    stats.values[d2d::d2s::kStr] = 100;
    stats.values[d2d::d2s::kDex] = 136;

    d2d::rules::StatSum sum{};
    sum[d2d::d2s::kNormalDamage] = 400; // Grief +400
    d2d::rules::StatSum wsum{};
    wsum[d2d::d2s::kNormalDamage] = 400;

    const auto f = d2d::rules::make_fighter(gd.rules, &weapon, &shield, sum, wsum, stats, gd.class_gains[3], 1000, {}, &boots, false);
    std::cout << "with +400 Grief: smite=" << f.smite_lo << "-" << f.smite_hi
              << " kick=" << f.kick_lo << "-" << f.kick_hi << "\n";
    REQ(f.smite_lo == sbase.mindam + 400);
    REQ(f.smite_hi == sbase.maxdam + 400);
    REQ(f.kick_lo == bbase.mindam);
    REQ(f.kick_hi == bbase.maxdam);

    // Check physical_damage_bounds scales (base + 400) by ED% (e.g. +900% total)
    d2d::rules::Swing sm;
    sm.smite = true;
    sm.ed_pct = 900 - f.smite_pct;
    const auto [lo, hi] = d2d::rules::physical_damage_bounds(f, sm);
    std::cout << "scaled smite=" << (lo >> 8) << "-" << (hi >> 8) << "\n";
    REQ((lo >> 8) == (sbase.mindam + 400) * 10);
    REQ((hi >> 8) == (sbase.maxdam + 400) * 10);

    // Check without Grief (stat 111 = 0)
    d2d::rules::StatSum zero{};
    const auto f0 = d2d::rules::make_fighter(gd.rules, &weapon, &shield, zero, zero, stats, gd.class_gains[3], 1000, {}, &boots, false);
    REQ(f0.smite_lo == sbase.mindam);
    REQ(f0.smite_hi == sbase.maxdam);

    // Check negative stat 111 clamps at 0
    d2d::rules::StatSum neg{};
    neg[d2d::d2s::kNormalDamage] = -999;
    const auto fn = d2d::rules::make_fighter(gd.rules, &weapon, &shield, neg, neg, stats, gd.class_gains[3], 1000, {}, &boots, false);
    REQ(fn.smite_lo == 0);
    REQ(fn.smite_hi == 0);

    std::cout << "ALL SMITE NORMAL DAMAGE CHECKS PASSED\n";
    return 0;
}
