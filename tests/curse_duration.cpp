// SPDX-License-Identifier: GPL-3.0-or-later
#include <combat.hpp>

#include <climits>
#include <cstdio>
#include <stdexcept>
#include <string>

using namespace d2d::rules;

#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("curse_duration line ") + std::to_string(__LINE__) + ": " #x); } while (0)

int main() try {
    // Zero resistance leaves the duration unchanged.
    CHECK(curse_duration(100, 0) == 100);
    CHECK(curse_duration(25, 0) == 25);
    CHECK(curse_duration(1, 0) == 1);

    // Positive resistance scales linearly, keeping the existing
    // subtract-after-division (truncating) rounding.
    CHECK(curse_duration(100, 50) == 50);
    CHECK(curse_duration(101, 50) == 51);   // 101 - 50
    CHECK(curse_duration(200, 25) == 150);
    CHECK(curse_duration(100, 99) == 1);
    CHECK(curse_duration(25, 99) == 1);     // 25 - 24
    CHECK(curse_duration(1, 99) == 1);      // 1 - 0, never below the floor

    // 100% (and above) is immunity.
    CHECK(curse_duration(100, 100) == 0);
    CHECK(curse_duration(100, 101) == 0);
    CHECK(curse_duration(100, 150) == 0);
    CHECK(curse_duration(1, 100) == 0);

    // Negative resistance extends the duration linearly.
    CHECK(curse_duration(100, -50) == 150);
    CHECK(curse_duration(100, -100) == 200);
    CHECK(curse_duration(200, -25) == 250);
    CHECK(curse_duration(101, -50) == 151); // 101 - (-50)
    CHECK(curse_duration(25, -100) == 50);

    // Lower bound: degenerate inputs clamp to one frame, never underflow.
    CHECK(curse_duration(0, 0) == 1);
    CHECK(curse_duration(0, 50) == 1);
    CHECK(curse_duration(1, 50) == 1);
    CHECK(curse_duration(-100, 0) == 1);
    CHECK(curse_duration(-100, 50) == 1);
    CHECK(curse_duration(100, 10000) == 0); // far past 100 is still immunity

    // Upper bound: result * 40 must fit in int32, so clamp to INT32_MAX / 40.
    constexpr int kMax = INT32_MAX / 40;    // 53687091
    CHECK(curse_duration(INT32_MAX, 0) == kMax);
    CHECK(curse_duration(100000000, -100) == kMax);
    CHECK(curse_duration(INT32_MAX, -100) == kMax);

    // Monotonic in resistance for a non-degenerate duration, floored at 1
    // and immune only at >= 100.
    int previous = curse_duration(200, -100);
    for (int resistance = -99; resistance < 100; ++resistance) {
        const int current = curse_duration(200, resistance);
        CHECK(current >= 1 && current <= previous);
        previous = current;
    }
    std::puts("PASS curse_duration: linear positive/negative resistance, truncating rounding, immunity at >=100, floor 1, upper clamp INT32_MAX/40");
    return 0;
} catch (const std::exception& error) {
    std::fprintf(stderr, "FAIL: %s\n", error.what());
    return 1;
}
