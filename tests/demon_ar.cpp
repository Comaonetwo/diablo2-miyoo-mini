// SPDX-License-Identifier: GPL-3.0-or-later
// COMBAT-005: stat 123 (+AR vs Demons) adds to ar_base before % AR scaling,
// against demons only.
#include <combat.hpp>
#include <d2s_items.hpp>

#include <cstdio>
#include <stdexcept>

using namespace d2d::rules;
#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("demon_ar line ") + std::to_string(__LINE__)); } while (false)

static Target target(bool demon) {
    Target t; t.hit_points = t.max_hp = 10000; t.armor_class = 500; t.level = 1; t.demon = demon; return t;
}
static int hits(Fighter fighter, Target t, int trials = 500) {
    Rng rng{1};
    int count = 0;
    for (int i = 0; i < trials; ++i) if (player_blow(fighter, t, 1, rng).hit) ++count;
    return count;
}
int main(int /*argc*/, char** /*argv*/) {
    try {
        // make_fighter reads stat 123 into Fighter::demon_ar.
        {
            Tables tables; d2d::d2s::Stats stats; stats.values[d2d::d2s::kLevel] = 1;
            StatSum sum{}; sum[d2d::d2s::kDemonToHit] = 1000;
            CHECK(make_fighter(tables, nullptr, nullptr, sum, {}, stats, {}, 0, {}).demon_ar == 1000);
            sum[d2d::d2s::kDemonToHit] = 0;
            CHECK(make_fighter(tables, nullptr, nullptr, sum, {}, stats, {}, 0, {}).demon_ar == 0);
        }
        // Formula: (50 + 1000) vs 500 def -> 67%; base 50 -> 9%; +100% AR -> 80%.
        CHECK(hit_chance(50, 500, 1, 1) == 9);
        CHECK(hit_chance(1050, 500, 1, 1) == 67);
        CHECK(hit_chance(2100, 500, 1, 1) == 80);
        Fighter base = simple_fighter(10, 10, 50);
        Fighter bonus = base; bonus.demon_ar = 1000;
        const int plain = hits(base, target(true));
        const int demon = hits(bonus, target(true));
        const int non_demon = hits(bonus, target(false));
        CHECK(demon > plain + 100);      // ~67% vs ~9%
        CHECK(non_demon <= plain + 20);  // bonus does not apply to non-demons
        Fighter scaled = bonus; scaled.ar_pct = 100;
        CHECK(hits(scaled, target(true)) > demon); // % AR scales the demon bonus too
        std::puts("PASS: stat 123 +1000 AR vs demons only, before % AR scaling");
        return 0;
    } catch (const std::exception& e) { std::fprintf(stderr, "FAIL: %s\n", e.what()); return 1; }
}
