// SPDX-License-Identifier: GPL-3.0-or-later
// SKILL-008: Smite damage comes from the shield's base damage only
// (FUN_005ce9f0 -> FUN_0057b420 on the shield), never from the weapon's
// base damage or from off-weapon demon/undead ED (stats 121/122).
#include <combat.hpp>
#include <d2s_items.hpp>

#include <cstdio>
#include <stdexcept>

using namespace d2d::rules;
#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("smite_shield_dmg line ") + std::to_string(__LINE__)); } while (false)

static d2d::d2s::Item item_with_code(const char* code) {
    d2d::d2s::Item item; item.code = code; return item;
}

int main(int /*argc*/, char** /*argv*/) {
    try {
        // Distinct, synthetic base damage: weapon 40-50, shield 3-7.
        Tables tables;
        ItemBase weapon; weapon.mindam = 40; weapon.maxdam = 50;
        ItemBase shield; shield.mindam = 3; shield.maxdam = 7; shield.block = 20;
        tables.item_base["tst"] = weapon;
        tables.item_base["tsh"] = shield;

        d2d::d2s::Stats stats; stats.values[d2d::d2s::kLevel] = 1; // str/dex 0: no bonus terms
        StatSum sum{};
        sum[d2d::d2s::kDemonDamagePercent] = 200;   // off-weapon ED vs demons
        sum[d2d::d2s::kUndeadDamagePercent] = 150;  // off-weapon ED vs undead

        auto weapon_item = item_with_code("tst");
        auto shield_item = item_with_code("tsh");
        const Fighter f = make_fighter(tables, &weapon_item, &shield_item, sum, {}, stats, {}, 0, {});
        // Smite bounds are the shield's, not the weapon's 40-50.
        CHECK(f.smite_lo == 3 && f.smite_hi == 7);
        CHECK(f.demon_ed == 200 && f.undead_ed == 150); // recorded, but not Smite's
        CHECK(f.smite_pct == 0); // demon/undead ED never enters smite_pct

        // No shield: no Smite base at all, however large the weapon is.
        const Fighter bare = make_fighter(tables, &weapon_item, nullptr, sum, {}, stats, {}, 0, {});
        CHECK(bare.smite_lo == 0 && bare.smite_hi == 0 && bare.smite_pct == 0);

        // Smite bounds (256ths) are exactly shield * (100 + smite_pct), with
        // no demon/undead ED and no weapon damage, for every target kind.
        Swing smite; smite.smite = true;
        const auto bounds = physical_damage_bounds(f, smite);
        CHECK(bounds.first == 3 << 8 && bounds.second == 7 << 8);

        auto target = [](bool demon, bool undead) {
            Target t; t.hit_points = t.max_hp = 10000; t.level = 1; t.demon = demon; t.undead = undead; return t;
        };
        for (const bool demon : {false, true})
            for (const bool undead : {false, true}) {
                Rng rng{1};
                const Blow b = player_blow(f, target(demon, undead), 1, rng, smite);
                CHECK(b.hit);
                // Shield-only 3-7 (roll < 7), never scaled by 200%/150% ED.
                CHECK(b.phys >= 3 && b.phys <= 6);
            }
        std::puts("PASS: Smite uses shield 3-7 only, ignoring weapon damage and demon/undead ED");
        return 0;
    } catch (const std::exception& e) { std::fprintf(stderr, "FAIL: %s\n", e.what()); return 1; }
}
