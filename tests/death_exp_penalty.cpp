// SPDX-License-Identifier: GPL-3.0-or-later
#include <combat.hpp>

#include <cstdio>
#include <stdexcept>
#include <string>
#include <vector>

using namespace d2d::rules;

#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("death_exp_penalty line ") + std::to_string(__LINE__) + ": " #x); } while (0)

int main() try {
    // Level 50 span: exp_next[49] (level start) .. exp_next[50] (next level).
    std::vector<std::int64_t> exp_next(51, 0);
    exp_next[49] = 1'000'000;
    exp_next[50] = 2'000'000;  // span 1'000'000
    constexpr std::int64_t kLow = 1'000'000;
    constexpr std::int64_t kMid = 1'500'000;

    // 1: Normal loses 0% of the span.
    CHECK(death_exp_penalty(50, 0, kMid, exp_next) == kMid);
    // 2: Nightmare loses 5% of the span.
    CHECK(death_exp_penalty(50, 1, kMid, exp_next) == kMid - 50'000);
    // 3: Hell loses 10% of the span.
    CHECK(death_exp_penalty(50, 2, kMid, exp_next) == kMid - 100'000);
    std::puts("PASS 1-3: mid-level level 50 loses {0, 5, 10}% of the span on Normal/NM/Hell");

    // 4-6: at the level floor (level start + 1) every difficulty loses 0.
    for (int difficulty = 0; difficulty < 3; ++difficulty)
        CHECK(death_exp_penalty(50, difficulty, kLow + 1, exp_next) == kLow + 1);
    std::puts("PASS 4-6: at the level floor (start + 1) all difficulties lose 0, no de-level");

    // At the exact level-start XP the floor (start + 1) still applies.
    CHECK(death_exp_penalty(50, 2, kLow, exp_next) == kLow + 1);
    // Level 1 and out-of-range levels are untouched; difficulty is clamped.
    CHECK(death_exp_penalty(1, 2, 123, exp_next) == 123);
    CHECK(death_exp_penalty(51, 2, 123, exp_next) == 123);
    CHECK(death_exp_penalty(50, 99, kMid, exp_next) == kMid - 100'000);
    CHECK(death_exp_penalty(50, -1, kMid, exp_next) == kMid);
    std::puts("PASS guards: level 1 / out-of-range untouched, difficulty clamped to {0,5,10}");
    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL: %s\n", e.what());
    return 1;
}
