// SPDX-License-Identifier: GPL-3.0-or-later
// Verify authentic LoD 1.14d Open Wounds multipliers (The Amazon Basin):
// - Normal/minion monster: 1x (both melee and ranged)
// - Special unit (boss/unique/superunique/champion): 1/2x (both melee and ranged)
// - Player target (PvP): 1/4x melee, 1/8x ranged
#include <combat.hpp>
#include <cstdlib>
#include <iostream>

#define REQ(x) do { if (!(x)) { std::cerr << "FAIL line " << __LINE__ << ": " #x "\n"; std::exit(1); } } while (0)

int main() {
    using d2d::rules::open_wounds_per_sec;
    // clvl = 99 -> raw = (45*99 - 1319) * 25 = 78400
    REQ(open_wounds_per_sec(99, false, false, false) == 306);  // normal melee (1x)
    REQ(open_wounds_per_sec(99, false, true,  false) == 306);  // normal ranged (1x, NOT halved!)
    REQ(open_wounds_per_sec(99, true,  false, false) == 153);  // boss melee (1/2x)
    REQ(open_wounds_per_sec(99, true,  true,  false) == 153);  // boss ranged (1/2x, NOT 1/4x!)
    REQ(open_wounds_per_sec(99, false, false, true)  == 76);   // PvP melee (1/4x)
    REQ(open_wounds_per_sec(99, false, true,  true)  == 38);   // PvP ranged (1/8x)

    // clvl = 61 -> raw = (45*61 - 1319) * 25 = 35650
    REQ(open_wounds_per_sec(61, false, true,  false) == 139);
    REQ(open_wounds_per_sec(61, true,  true,  false) == 69);
    REQ(open_wounds_per_sec(61, false, false, true)  == 34);
    REQ(open_wounds_per_sec(61, false, true,  true)  == 17);

    // Negative / zero level safely clamps to 0
    REQ(open_wounds_per_sec(-10, true, true, true) == 0);

    std::cout << "PASS open_wounds_ranged: 1x normal (melee/ranged), 1/2x boss (melee/ranged), 1/4x PvP melee, 1/8x PvP ranged\n";
    return 0;
}
