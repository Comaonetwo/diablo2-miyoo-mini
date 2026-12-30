// SPDX-License-Identifier: GPL-3.0-or-later
// COMBAT-006: stat 124 (+AR vs Undead) adds to ar_base before % AR scaling,
// against undead targets only.
#include <combat.hpp>
#include <d2s_items.hpp>

#include <cstdio>
#include <stdexcept>

using namespace d2d::rules;
#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("undead_ar line ") + std::to_string(__LINE__)); } while (false)

static Target target(bool undead, bool demon = false) {
    Target t; t.hit_points = t.max_hp = 10000; t.armor_class = 500; t.level = 1; t.undead = undead; t.demon = demon; return t;
}
// Deterministic hit count over fixed seeds (clvl 30 vs level 1).
static int hits(Fighter fighter, Target t) {
    int n = 0;
    for (std::uint32_t seed = 0; seed < 2000; ++seed) {
        Rng rng{seed};
        if (player_blow(fighter, t, 30, rng).hit) ++n;
    }
    return n;
}
int main(int /*argc*/, char** /*argv*/) {
    try {
        // make_fighter reads stat 124 into Fighter::undead_ar.
        {
            Tables tables; d2d::d2s::Stats stats; stats.values[d2d::d2s::kLevel] = 1;
            StatSum sum{}; sum[d2d::d2s::kUndeadToHit] = 1000;
            CHECK(make_fighter(tables, nullptr, nullptr, sum, {}, stats, {}, 0, {}).undead_ar == 1000);
            sum[d2d::d2s::kUndeadToHit] = 0;
            CHECK(make_fighter(tables, nullptr, nullptr, sum, {}, stats, {}, 0, {}).undead_ar == 0);
        }
        // Spec repro: ar_base=50, armor 500, {124, 0, 1000}: ~17% -> ~95% (clamped).
        Fighter base = simple_fighter(10, 10, 50);
        Fighter bonus = base; bonus.undead_ar = 1000;
        CHECK(hits(bonus, target(true)) > 1500);
        CHECK(hits(base, target(true)) < 500);
        // Non-undead (and demons) unaffected: identical deterministic counts.
        CHECK(hits(bonus, target(false)) == hits(base, target(false)));
        CHECK(hits(bonus, target(false, true)) == hits(base, target(false, true)));
        // Scales with ar_pct: undead_ar 50 on ar_base 50 -> effective 100, or 200 at +100%.
        Fighter pct_base = base; pct_base.undead_ar = 50;
        Fighter pct = pct_base; pct.ar_pct = 100;
        const int plain = hits(pct_base, target(true));
        const int scaled = hits(pct, target(true));
        CHECK(plain < 800);            // ~31% of 2000
        CHECK(scaled > 800);           // ~55% of 2000
        CHECK(scaled > plain + 200);
        std::puts("PASS: stat 124 +AR vs undead only, added before % AR scaling");
        return 0;
    } catch (const std::exception& e) { std::fprintf(stderr, "FAIL: %s\n", e.what()); return 1; }
}
