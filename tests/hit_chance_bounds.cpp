// SPDX-License-Identifier: GPL-3.0-or-later
// SKILL-013: hit_chance(ar, def, alvl, dlvl) must stay clamped to [5, 95]
// (LoD 1.14d: c = AR*100/(AR+DEF), then c*2*alvl/(alvl+dlvl), clamped),
// including def=0, ar=0, alvl=dlvl=1, zero denominators and large inputs.
#include <combat.hpp>

#include <climits>
#include <cstdio>

using namespace d2d::rules;

#define CHECK(cond) do { if (!(cond)) { std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); return 1; } } while (0)

static bool in_bounds(int v) { return v >= 5 && v <= 95; }

int main() {
    // Equal AR/DEF at equal levels is the unclamped midpoint.
    CHECK(hit_chance(100, 100, 1, 1) == 50);
    // def=0 saturates high; ar=0 saturates low (both at equal levels).
    CHECK(hit_chance(100, 0, 1, 1) == 95);
    CHECK(hit_chance(0, 100, 1, 1) == 5);
    // Level factor alone can clamp either way.
    CHECK(hit_chance(100, 0, 80, 80) == 95);
    CHECK(hit_chance(100, 5000, 80, 80) == 5);
    CHECK(hit_chance(100, 0, 1, 99) == 5);    // far lower level
    CHECK(hit_chance(100, 0, 99, 1) == 95);   // far higher level
    // Negative AR/DEF transfer to the other side before clamping.
    CHECK(hit_chance(100, -50, 1, 1) == 95);
    CHECK(hit_chance(-50, 100, 1, 1) == 5);
    CHECK(hit_chance(0, -100, 1, 1) == 95);
    CHECK(hit_chance(-100, 0, 1, 1) == 5);
    // Zero denominators: no division by zero, result still in bounds.
    CHECK(in_bounds(hit_chance(0, 0, 1, 1)));
    CHECK(in_bounds(hit_chance(100, 100, 0, 0)));
    CHECK(in_bounds(hit_chance(100, 0, 0, 0)));
    CHECK(in_bounds(hit_chance(0, 0, 0, 0)));
    // Large inputs: 64-bit intermediates, no overflow, still clamped.
    CHECK(hit_chance(1, INT_MAX, 1, 1) == 5);
    CHECK(hit_chance(INT_MAX, 1, 1, 1) == 95);
    CHECK(hit_chance(INT_MAX, INT_MAX, INT_MAX, INT_MAX) == 50);
    // Property sweep over a grid of edge and ordinary values.
    const int ars[] = {-1000, -1, 0, 1, 50, 100, 1000, INT_MAX};
    const int defs[] = {-1000, -1, 0, 1, 50, 100, 1000, INT_MAX};
    const int lvls[] = {0, 1, 2, 80, 99, INT_MAX};
    for (int ar : ars) for (int def : defs) for (int alvl : lvls) for (int dlvl : lvls)
        CHECK(in_bounds(hit_chance(ar, def, alvl, dlvl)));
    std::puts("PASS: hit_chance stays in [5, 95] for zero, negative and INT_MAX inputs");
    return 0;
}
