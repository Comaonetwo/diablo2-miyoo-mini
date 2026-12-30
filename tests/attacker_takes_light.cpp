// SPDX-License-Identifier: GPL-3.0-or-later
// COMBAT-018: stat 128 (item_attackertakeslightdamage) accumulates into
// Fighter::thorns_light and deals lightning damage on incoming melee hits,
// mitigated by the attacker's lightning resistance (Target res[3]).
#include <combat.hpp>
#include <d2s_items.hpp>

#include <cstdio>
#include <stdexcept>

using namespace d2d::rules;
#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("attacker_takes_light line ") + std::to_string(__LINE__)); } while (false)

int main(int /*argc*/, char** /*argv*/) {
    try {
        // make_fighter accumulates stat 128 (and 78 / 131 alongside it).
        {
            Tables tables; d2d::d2s::Stats stats; stats.values[d2d::d2s::kLevel] = 1;
            StatSum sum{};
            sum[d2d::d2s::kAttackerTakesLightningDamage] = 20;
            sum[d2d::d2s::kAttackerTakesDamage] = 5;
            sum[d2d::d2s::kThornsPercent] = 10;
            const auto f = make_fighter(tables, nullptr, nullptr, sum, {}, stats, {}, 0, {});
            CHECK(f.thorns_light == 20 && f.thorns == 5 && f.thorns_pct == 10);
            sum[d2d::d2s::kAttackerTakesLightningDamage] = 0;
            CHECK(make_fighter(tables, nullptr, nullptr, sum, {}, stats, {}, 0, {}).thorns_light == 0);
        }
        // No resistance: flat lightning plus physical thorns.
        {
            Fighter d; d.thorns_light = 20; d.thorns = 5; d.thorns_pct = 10;
            CHECK(melee_retaliation(d, 100, 0, 0) == 20 + 5 + 10);
            // Attacker reflect % joins the physical part only.
            CHECK(melee_retaliation(d, 100, 0, 0, 20) == 20 + 5 + 10 + 20);
        }
        // Lightning resistance mitigates only the lightning part.
        {
            Fighter d; d.thorns_light = 20; d.thorns = 5; d.thorns_pct = 10;
            CHECK(melee_retaliation(d, 100, 0, 50) == 10 + 15);
            CHECK(melee_retaliation(d, 100, 0, 100) == 15);
            CHECK(melee_retaliation(d, 100, 0, -100) == 40 + 15);
            // Physical resistance mitigates only the physical part.
            CHECK(melee_retaliation(d, 100, 50, 0) == 7 + 20);
            CHECK(melee_retaliation(d, 100, 100, 0) == 20);
        }
        // Zero thorns: no retaliation regardless of resistance.
        {
            Fighter d;
            CHECK(melee_retaliation(d, 100, 0, 0) == 0);
            CHECK(melee_retaliation(d, 100, 0, 0, 0) == 0);
        }
        std::puts("PASS: stat 128 thorns_light accumulates and is lightning-resisted on melee hits");
        return 0;
    } catch (const std::exception& e) { std::fprintf(stderr, "FAIL: %s\n", e.what()); return 1; }
}
