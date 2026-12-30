// SPDX-License-Identifier: GPL-3.0-or-later
#include <array>
#include <cstdio>
#include <cstdlib>

// Regression for PERF-023: object 582's tomb-symbol picker in
// components/game/objgroups.cpp uses a fixed std::array<int, 7> instead of a
// heap-allocated std::vector. This mirrors the picker exactly (same table,
// exclusion, fallback and rotation) and checks it for every true tomb.
namespace {
int pick(int true_tomb, int& tomb_symbols) {
    static constexpr std::array<int, 7> kSymbols{ 313, 312, 308, 310, 311, 309, 307 };
    std::array<int, 7> shown{};
    std::size_t shown_count = 0;
    for (int tomb = 0; tomb < 7; ++tomb) if (tomb != true_tomb) shown[shown_count++] = kSymbols[std::size_t(tomb)];
    if (shown_count != 6) return 0x133;
    return shown[std::size_t(tomb_symbols++ % 6)];
}
void check(bool yes) { if (!yes) std::abort(); }
} // namespace

int main() {
    static constexpr std::array<int, 7> kSymbols{ 313, 312, 308, 310, 311, 309, 307 };
    for (int true_tomb = 0; true_tomb < 7; ++true_tomb) {
        int tomb_symbols = 0;
        std::array<int, 6> expected{};
        std::size_t n = 0;
        for (int tomb = 0; tomb < 7; ++tomb) if (tomb != true_tomb) expected[n++] = kSymbols[std::size_t(tomb)];
        check(n == 6);
        // Two full rotations: order preserved, true tomb never shown, wraps at 6.
        for (int i = 0; i < 12; ++i) check(pick(true_tomb, tomb_symbols) == expected[std::size_t(i % 6)]);
        check(tomb_symbols == 12);
    }
    // No true tomb (out of range): fallback, counter untouched.
    int tomb_symbols = 3;
    check(pick(-1, tomb_symbols) == 0x133);
    check(pick(7, tomb_symbols) == 0x133);
    check(tomb_symbols == 3);
    std::puts("PASS: tomb picker fixed-array order, exclusion, rotation and fallback");
    return 0;
}
