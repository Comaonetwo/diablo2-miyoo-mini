// SPDX-License-Identifier: GPL-3.0-or-later
// COMBAT-023: player chill/freeze flags from worn stats 118 (Half Freeze
// Duration) and 153 (Cannot Be Frozen), via make_fighter + chill_length.
// Holy Freeze aura slowdown is a separate aurastat (68) path and is not
// affected by these flags.
#include <combat.hpp>
#include <d2s_items.hpp>

#include <array>
#include <cstdio>
#include <stdexcept>

using namespace d2d::rules;
#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("player_freeze_flags line ") + std::to_string(__LINE__) + ": " #x); } while (0)

static Fighter fighter_with(StatSum sum, StatSum weapon_sum = {}, std::array<int, 4> res = {}) {
    Tables tables;
    d2d::d2s::Stats stats;
    stats.values[d2d::d2s::kLevel] = 1;
    return make_fighter(tables, nullptr, nullptr, sum, weapon_sum, stats, {}, 0, res);
}

int main() {
    try {
        // Baseline: no flags, full chill length (cold res 0).
        {
            const auto f = fighter_with({});
            CHECK(!f.half_freeze && !f.cannot_freeze);
            CHECK(chill_length(f, 100) == 100);
            std::puts("PASS 1: baseline fighter takes full 100-tick chill");
        }
        // Stat 118 halves chill before cold resist is applied.
        {
            StatSum sum{};
            sum[d2d::d2s::kHalfFreezeDuration] = 1;
            const auto f = fighter_with(sum);
            CHECK(f.half_freeze && !f.cannot_freeze);
            CHECK(chill_length(f, 100) == 50);
            CHECK(chill_length(f, 101) == 50); // integer halving, as in chill_length
            std::array<int, 4> res{};
            res[2] = 50; // cold resist
            const auto fr = fighter_with(sum, {}, res);
            CHECK(chill_length(fr, 100) == 25); // resisted(100/2, 50)
            std::puts("PASS 2: stat 118 halves chill (100->50, then cold resist)");
        }
        // Stat 153 zeroes chill regardless of cold resist / half freeze.
        {
            StatSum sum{};
            sum[d2d::d2s::kCannotBeFrozen] = 1;
            std::array<int, 4> res{};
            res[2] = 0;
            const auto f = fighter_with(sum, {}, res);
            CHECK(f.cannot_freeze && !f.half_freeze);
            CHECK(chill_length(f, 100) == 0);
            sum[d2d::d2s::kHalfFreezeDuration] = 1;
            CHECK(chill_length(fighter_with(sum), 100) == 0);
            std::puts("PASS 3: stat 153 zeroes chill, takes precedence over 118");
        }
        // Flags come from the worn sum, not from the weapon-only sum.
        {
            StatSum weapon_sum{};
            weapon_sum[d2d::d2s::kHalfFreezeDuration] = 1;
            weapon_sum[d2d::d2s::kCannotBeFrozen] = 1;
            const auto f = fighter_with({}, weapon_sum);
            CHECK(!f.half_freeze && !f.cannot_freeze);
            std::puts("PASS 4: weapon-only sum does not set freeze flags");
        }
        std::puts("PASS: player freeze flags 118/153 via make_fighter/chill_length");
        return 0;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "FAIL: %s\n", e.what());
        return 1;
    }
}
