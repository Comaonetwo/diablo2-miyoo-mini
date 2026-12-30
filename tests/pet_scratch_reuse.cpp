// SPDX-License-Identifier: GPL-3.0-or-later
#include <monsters.hpp>
#include <cstdio>
#include <stdexcept>
#include <vector>
using namespace d2d::rules;
#define CHECK(x) do{if(!(x))throw std::runtime_error("pet_scratch_reuse line "+std::to_string(__LINE__)+": " #x);}while(0)

// Mirrors Fight's reused pet scratch: `nears` is clear()+reserve()d and
// `monster_of` is assign({-1,-1})d before each use. Reuse must not leak
// stale entries from a previous, larger tick into the next pick.
int main() try {
    std::vector<NearFoe> nears;
    std::vector<int> monster_of;

    // First tick: three foes, nearest threat>=2 wins.
    nears.clear(); nears.reserve(3);
    nears.push_back(NearFoe{ .distance = 30, .align = 0, .threat = 5 });
    nears.push_back(NearFoe{ .distance = 10, .align = 0, .threat = 5 });
    nears.push_back(NearFoe{ .distance = 5, .align = 0, .threat = 1 });
    NearPick first = search_near(nears, 2, false);
    CHECK(first.target == 1 && first.best == 10);
    CHECK(first.second == 2 && first.second_best == 5);
    monster_of.assign({ -1, -1 });
    monster_of.push_back(7); monster_of.push_back(-2);
    CHECK((monster_of == std::vector<int>{ -1, -1, 7, -2 }));

    // Second tick: only one foe. Stale entries must not be seen.
    nears.clear(); nears.reserve(1);
    nears.push_back(NearFoe{ .distance = 20, .align = 0, .threat = 1 });
    CHECK(nears.size() == 1);
    NearPick second = search_near(nears, 2, false);
    CHECK(second.target == -1 && second.second == 0 && second.second_best == 20);
    monster_of.assign({ -1, -1 });
    CHECK((monster_of == std::vector<int>{ -1, -1 }));
    monster_of.push_back(3);
    CHECK((monster_of == std::vector<int>{ -1, -1, 3 }));

    printf("PASS pet scratch reuse: no stale nears/monster_of across ticks\n");
    return 0;
} catch (const std::exception& e) { fprintf(stderr, "%s\n", e.what()); return 1; }
