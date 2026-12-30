// SPDX-License-Identifier: GPL-3.0-or-later
// PERLVL-008: per-level demon/undead ED and AR (stats 243..246).
// 243/244 (p=3) scale by clvl/8; 245/246 (p=1) scale by clvl/2.
#include <combat.hpp>
#include <d2s_items.hpp>

#include <cstdio>
#include <stdexcept>

using namespace d2d::rules;
#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("perlevel_demon_undead line ") + std::to_string(__LINE__) + ": " #x); } while (false)

static Fighter fighter_at(int level, const StatSum& sum) {
    Tables tables; d2d::d2s::Stats stats; stats.values[d2d::d2s::kLevel] = level;
    return make_fighter(tables, nullptr, nullptr, sum, {}, stats, {}, 0, {});
}
int main(int /*argc*/, char** /*argv*/) {
    try {
        // Level 80: {243,12} -> 12*80/8 = 120 demon ED; {245,4} -> 4*80/2 = 160 demon AR.
        {
            StatSum sum{}; sum[d2d::d2s::kDemonDamagePercentPerLevel] = 12;
            sum[d2d::d2s::kUndeadDamagePercentPerLevel] = 12;
            sum[d2d::d2s::kDemonToHitPerLevel] = 4;
            sum[d2d::d2s::kUndeadToHitPerLevel] = 4;
            Fighter f = fighter_at(80, sum);
            CHECK(f.demon_ed == 120);
            CHECK(f.undead_ed == 120);
            CHECK(f.demon_ar == 160);
            CHECK(f.undead_ar == 160);
        }
        // Per-level adds to the flat stats, and truncates like integer division.
        {
            StatSum sum{}; sum[d2d::d2s::kDemonDamagePercent] = 10;
            sum[d2d::d2s::kDemonDamagePercentPerLevel] = 12;
            sum[d2d::d2s::kUndeadToHit] = 5;
            sum[d2d::d2s::kUndeadToHitPerLevel] = 4;
            Fighter f = fighter_at(7, sum);
            CHECK(f.demon_ed == 10 + 12 * 7 / 8);   // 20
            CHECK(f.undead_ar == 5 + 4 * 7 / 2);    // 19
        }
        // Level 1: minimal scaling, no per-level contribution at zero value.
        {
            StatSum sum{}; sum[d2d::d2s::kDemonDamagePercentPerLevel] = 12;
            sum[d2d::d2s::kDemonToHitPerLevel] = 4;
            Fighter f = fighter_at(1, sum);
            CHECK(f.demon_ed == 12 / 8);   // 1
            CHECK(f.demon_ar == 4 / 2);    // 2
            CHECK(f.undead_ed == 0 && f.undead_ar == 0);
        }
        std::puts("PASS: stats 243/244 scale clvl/8, 245/246 scale clvl/2");
        return 0;
    } catch (const std::exception& e) { std::fprintf(stderr, "FAIL: %s\n", e.what()); return 1; }
}
