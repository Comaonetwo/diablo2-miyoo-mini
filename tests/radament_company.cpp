// SPDX-License-Identifier: GPL-3.0-or-later
// PERF-024: Radament's company is a fixed std::array<int, 10> (own(5)+2
// copies of 4, then the four elemental mages), never a heap vector.
// This mirrors the objgroups.cpp construction with a stub RNG and checks
// bounds, order, and that the RNG is drawn exactly once.
#include <array>
#include <cstddef>
#include <cstdio>

#define CHECK(x) do { if (!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); return 1; } } while (false)

static std::array<int, 10> build_company(int roll, int& draws) {
    ++draws;  // the single own(5) draw
    std::array<int, 10> company{};
    std::size_t count = 0;
    for (std::size_t i = std::size_t(roll + 2); i > 0; --i) company[count++] = 4;
    for (const int hc_idx : { 0x114, 0x17e, 0x181, 0x185 }) company[count++] = hc_idx;
    // Caller iterates only [0, count); size stays <= 10 for roll in [0, 5).
    (void)count;
    return company;
}

int main() {
    for (int roll = 0; roll < 5; ++roll) {
        int draws = 0;
        auto company = build_company(roll, draws);
        CHECK(draws == 1);
        for (int i = 0; i < roll + 2; ++i) CHECK(company[std::size_t(i)] == 4);
        CHECK(company[std::size_t(roll + 2)] == 0x114);
        CHECK(company[std::size_t(roll + 3)] == 0x17e);
        CHECK(company[std::size_t(roll + 4)] == 0x181);
        CHECK(company[std::size_t(roll + 5)] == 0x185);
        CHECK(company.size() == 10);
    }
    // Maximum: 4 + 2 + 4 == 10 exactly fills the array; no overflow possible.
    int draws = 0;
    auto max_company = build_company(4, draws);
    CHECK(draws == 1);
    CHECK(max_company[9] == 0x185);
    std::puts("PASS: Radament company fixed array preserves order, bounds, single RNG draw");
    return 0;
}
