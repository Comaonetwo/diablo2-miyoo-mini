// SPDX-License-Identifier: GPL-3.0-or-later
#include <combat.hpp>

#include <array>
#include <cstdio>
#include <utility>
#include <stdexcept>
#include <string>

using namespace d2d::rules;

#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("open_wounds_curve line ") + std::to_string(__LINE__) + ": " #x); } while (0)

int main() try {
    // Piecewise breakpoints of the 5-segment LoD 1.14d formula in
    // open_wounds_per_sec(): segments start at clvl 1, 15, 31, 46, 61.
    // Expected values are raw * 25 / (256 * mult), where mult is:
    //   1 (normal monster, melee or ranged)
    //   2 (boss/unique/champ monster, melee or ranged)
    //   4 (player_like melee)
    //   8 (player_like ranged)
    //   clvl < 15:  9*clvl + 31
    //   clvl < 31: 18*clvl - 104
    //   clvl < 46: 27*clvl - 374
    //   clvl < 61: 36*clvl - 779
    //   else:       45*clvl - 1319
    const std::array<std::pair<int, std::array<int, 4>>, 10> expected{{
        {1,  {3,   1,   0,  0}},
        {15, {16,  8,   4,  2}},
        {16, {17,  8,   4,  2}},
        {30, {42,  21,  10, 5}},
        {31, {45,  22,  11, 5}},
        {45, {82,  41,  20, 10}},
        {46, {85,  42,  21, 10}},
        {60, {134, 67,  33, 16}},
        {61, {139, 69,  34, 17}},
        {99, {306, 153, 76, 38}},
    }};
    for (const auto& [clvl, values] : expected) {
        CHECK(open_wounds_per_sec(clvl) == values[0]);
        CHECK(open_wounds_per_sec(clvl, false, false) == values[0]);
        CHECK(open_wounds_per_sec(clvl, true, false) == values[1]);
        CHECK(open_wounds_per_sec(clvl, false, true) == values[0]);
        CHECK(open_wounds_per_sec(clvl, true, true) == values[1]);
        CHECK(open_wounds_per_sec(clvl, false, false, true) == values[2]);
        CHECK(open_wounds_per_sec(clvl, false, true, true) == values[3]);
        // Against monsters, ranged and melee share the same divisor.
        CHECK(open_wounds_per_sec(clvl, false, false) == open_wounds_per_sec(clvl, false, true));
        CHECK(open_wounds_per_sec(clvl, true, false) == open_wounds_per_sec(clvl, true, true));
    }
    std::puts("PASS: open_wounds_per_sec matches 5-segment curve at all breakpoints (1, 15, 16, 30, 31, 45, 46, 60, 61, 99)");

    // No drops across every level 1..99 for any boss/ranged combination;
    // integer truncation may plateau (e.g. clvl 8 -> 9) but never decrease.
    for (const bool boss : {false, true}) {
        for (const bool ranged : {false, true}) {
            int previous = -1;
            for (int clvl = 1; clvl <= 99; ++clvl) {
                const int value = open_wounds_per_sec(clvl, boss, ranged);
                CHECK(value >= previous);
                previous = value;
            }
        }
    }
    std::puts("PASS: open_wounds_per_sec is non-decreasing over clvl 1..99 for all boss/ranged combinations");

    // Levels whose raw segment value goes negative clamp to zero
    // (e.g. 9 * -10 + 31 < 0) rather than underflowing.
    CHECK(open_wounds_per_sec(-10) == 0);
    CHECK(open_wounds_per_sec(-10, true, true) == 0);
    std::puts("PASS: open_wounds_per_sec clamps negative raw values to 0");
    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL: %s\n", e.what());
    return 1;
}
