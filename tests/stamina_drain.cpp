// SPDX-License-Identifier: GPL-3.0-or-later
#include <combat.hpp>

#include <algorithm>
#include <cstdio>
#include <stdexcept>
#include <string>

using namespace d2d::rules;

#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("stamina_drain line ") + std::to_string(__LINE__) + ": " #x); } while (0)

// LoD 1.14d (FUN_0057f240, docs/research/re/char-panel.md): RunDrain x 2,
// x (armor.txt speed / 10 + 1), less stat 154 percent; at least 1.
static int expected(int run_drain, int armor_speed, int slower_pct) {
    int drain = run_drain * 2 * (armor_speed / 10 + 1) * (100 - slower_pct) / 100;
    return std::max(drain, 1);
}

int main() try {
    // CharStats RunDrain is 20 for every class (gamedata.hpp).
    for (int armor_speed : {0, 5, 10})
        for (int slower_pct : {0, 50, 100, 150})
            CHECK(stamina_drain(20, armor_speed, slower_pct) == expected(20, armor_speed, slower_pct));
    std::puts("PASS stamina_drain matches max(1, RunDrain*2*(armor/10+1)*(100-pct)/100) over armor 0/5/10 x pct 0/50/100/150");

    // Heavy armor (speed 10) doubles the drain; speed 5 stays in the /10 bucket.
    CHECK(stamina_drain(20, 10, 0) == 80);
    CHECK(stamina_drain(20, 5, 0) == 40);
    CHECK(stamina_drain(20, 10, 50) == 40);
    std::puts("PASS heavy armor doubles stamina drain, armor speed 5 does not");

    // stat 154 >= 100 clamps to 1, never 0 or negative.
    CHECK(stamina_drain(20, 0, 100) == 1);
    CHECK(stamina_drain(20, 10, 100) == 1);
    CHECK(stamina_drain(20, 10, 150) == 1);
    CHECK(stamina_drain(0, 0, 0) == 1);
    std::puts("PASS stat 154 >= 100 clamps stamina drain to 1");
    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL %s\n", e.what());
    return 1;
}
