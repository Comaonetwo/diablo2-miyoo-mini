// SPDX-License-Identifier: GPL-3.0-or-later
// COMBAT-004: stat 122 (+% Damage to Undead) applies off-weapon ED against
// undead only, and never on Smite. Demons (stat 121) are unaffected.
#include <combat.hpp>
#include <d2s_items.hpp>

#include <cstdio>
#include <stdexcept>

using namespace d2d::rules;
#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("undead_damage line ") + std::to_string(__LINE__)); } while (false)

static Target target(bool demon, bool undead) {
    Target t; t.hit_points = t.max_hp = 10000; t.armor_class = 0; t.level = 1; t.demon = demon; t.undead = undead; return t;
}
static Blow hit(Fighter fighter, Target t, Swing swing = {}) {
    Rng rng{1}; // 10/10 damage, huge AR: always hits, deterministic bounds
    Blow b = player_blow(fighter, t, 30, rng, swing);
    CHECK(b.hit && !b.blocked);
    return b;
}
int main(int /*argc*/, char** /*argv*/) {
    try {
        // make_fighter reads stat 122 into Fighter::undead_ed.
        {
            Tables tables; d2d::d2s::Stats stats; stats.values[d2d::d2s::kLevel] = 1;
            StatSum sum{}; sum[d2d::d2s::kUndeadDamagePercent] = 150;
            CHECK(make_fighter(tables, nullptr, nullptr, sum, {}, stats, {}, 0, {}).undead_ed == 150);
            sum[d2d::d2s::kUndeadDamagePercent] = 0;
            CHECK(make_fighter(tables, nullptr, nullptr, sum, {}, stats, {}, 0, {}).undead_ed == 0);
        }
        Fighter base = simple_fighter(10, 10, 100000);
        CHECK(hit(base, target(false, true)).phys == 10);   // no bonus without the stat
        CHECK(hit(base, target(false, false)).phys == 10);
        Fighter bonus = base; bonus.undead_ed = 150;
        CHECK(hit(bonus, target(false, true)).phys == 25);  // +150% off-weapon ED vs undead (zombie1 / skeleton1)
        CHECK(hit(bonus, target(true, false)).phys == 10);  // demon (fallen1) unaffected
        CHECK(hit(bonus, target(false, false)).phys == 10); // normal beast unaffected
        // Smite never gets the undead bonus: 1 damage, not 3.
        Fighter smite = base; smite.smite_lo = smite.smite_hi = 1; smite.undead_ed = 150; // 1 damage in 256ths base, not 3
        Swing s; s.smite = true;
        CHECK(hit(smite, target(false, true), s).phys == 1);
        std::puts("PASS: stat 122 +150% vs undead only, off-weapon ED, not Smite");
        return 0;
    } catch (const std::exception& e) { std::fprintf(stderr, "FAIL: %s\n", e.what()); return 1; }
}
