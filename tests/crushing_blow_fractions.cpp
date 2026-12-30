// SPDX-License-Identifier: GPL-3.0-or-later
// Crushing Blow current-life fractions, LoD 1.14d (components/rules/combat.hpp,
// crushing_damage): 1/4 melee normal, 1/8 melee boss or ranged normal,
// 1/16 ranged boss, 1/10 player-like melee, 1/20 player-like ranged.
// Negative physical resistance never increases the damage; positive
// physical resistance reduces it, capped at 100%.
#include <combat.hpp>

#include <cassert>
#include <cstdio>

using namespace d2d::rules;

namespace {

struct Case {
    bool boss;
    bool player_like;
    bool ranged;
    int base;  // expected damage at res 0 (and at res -50)
};

constexpr Case kCases[] = {
    {false, false, false, 250},  // melee normal: 1000 / 4
    {true,  false, false, 125},  // melee boss: 1000 / 8
    {false, false, true,  125},  // ranged normal: 1000 / 8
    {true,  false, true,  62},   // ranged boss: 1000 / 16 (truncated)
    {false, true,  false, 100},  // player-like melee: 1000 / 10
    {false, true,  true,  50},   // player-like ranged: 1000 / 20
};

}  // namespace

int main(int /*argc*/, char** /*argv*/) {
    int cases = 0;
    for (const Case& c : kCases) {
        for (int res : {-50, 0, 50, 100}) {
            Target target;
            target.hit_points = 1000;
            target.boss = c.boss;
            target.player_like = c.player_like;
            target.res[0] = res;
            const int expected = res >= 100 ? 0 : res <= 0 ? c.base : c.base * 50 / 100;
            const int got = crushing_damage(target, c.ranged);
            if (got != expected) {
                std::fprintf(stderr,
                             "FAIL boss=%d player_like=%d ranged=%d res=%d: got %d, expected %d\n",
                             int(c.boss), int(c.player_like), int(c.ranged), res, got, expected);
                return 1;
            }
            ++cases;
        }
    }
    std::printf("PASS crushing blow fractions: %d cases (6 target/range x res -50/0/50/100, 1000 HP)\n",
                cases);
    return 0;
}
