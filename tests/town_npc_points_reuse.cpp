// SPDX-License-Identifier: GPL-3.0-or-later
// PERF-017: the town NPC think loop reuses one scratch NpcPoint vector
// (clear() per think) instead of allocating per NPC. Reusing it must not
// leak stale points from a previous NPC into the next think.
#include <town_npcs.hpp>

#include <cassert>
#include <cstdio>
#include <utility>
#include <vector>

namespace {

using d2d::rules::NpcAct;
using d2d::rules::NpcBrain;
using d2d::rules::NpcPoint;
using d2d::rules::Rng;  // d2d::rules::Rng

// Mirror ai.cpp npc_patrol's path -> points conversion.
std::vector<NpcPoint> build_points(const std::vector<int>& actions,
                                   const std::vector<std::pair<float, float>>& path) {
    std::vector<NpcPoint> points;
    for (std::size_t k = 0; k < path.size(); ++k)
        points.push_back({k < actions.size() ? actions[k] : 0, int(path[k].first * 5), int(path[k].second * 5)});
    return points;
}

bool same_act(const NpcAct& a, const NpcAct& b) {
    return a.kind == b.kind && a.frames == b.frames && a.x == b.x && a.y == b.y && a.fail == b.fail &&
           a.mode == b.mode && a.face == b.face && a.greet == b.greet;
}

}  // namespace

int main() {
    // First NPC: long path. Second NPC: short path, so a missing clear()
    // would leave stale points from the first in the reused vector.
    const std::vector<int> long_actions{4, 7, 10};
    const std::vector<std::pair<float, float>> long_path{{6, 6}, {12, 12}, {20, 4}};
    const std::vector<int> short_actions{4};
    const std::vector<std::pair<float, float>> short_path{{6, 6}};

    static std::vector<NpcPoint> points;  // as in npc_patrol: hoisted out of the loop
    std::vector<NpcPoint> fresh;

    // Long NPC through the reused vector, then the short NPC through it again.
    points.clear();
    for (std::size_t k = 0; k < long_path.size(); ++k)
        points.push_back({k < long_actions.size() ? long_actions[k] : 0, int(long_path[k].first * 5), int(long_path[k].second * 5)});
    const std::size_t capacity_after_long = points.capacity();
    NpcBrain brain_reused;
    Rng seed_reused{5};
    const auto act_long_reused = d2d::rules::npc_think(brain_reused, seed_reused, points, 10, 10, 0x9a, 1u << 8, 1);

    points.clear();
    for (std::size_t k = 0; k < short_path.size(); ++k)
        points.push_back({k < short_actions.size() ? short_actions[k] : 0, int(short_path[k].first * 5), int(short_path[k].second * 5)});
    assert(points.size() == 1 && points[0].action == 4 && points[0].x == 30 && points[0].y == 30);
    assert(points.capacity() >= capacity_after_long);  // clear() retains capacity: no reallocation
    NpcBrain brain_short_reused;
    Rng seed_short_reused{5};
    const auto act_short_reused = d2d::rules::npc_think(brain_short_reused, seed_short_reused, points, 10, 10, 0x9a, 1u << 8, 1);

    // Fresh vectors must give identical thinks.
    fresh = build_points(long_actions, long_path);
    NpcBrain brain_fresh;
    Rng seed_fresh{5};
    const auto act_long_fresh = d2d::rules::npc_think(brain_fresh, seed_fresh, fresh, 10, 10, 0x9a, 1u << 8, 1);
    fresh = build_points(short_actions, short_path);
    NpcBrain brain_short_fresh;
    Rng seed_short_fresh{5};
    const auto act_short_fresh = d2d::rules::npc_think(brain_short_fresh, seed_short_fresh, fresh, 10, 10, 0x9a, 1u << 8, 1);

    assert(same_act(act_long_reused, act_long_fresh));
    assert(same_act(act_short_reused, act_short_fresh));
    assert(brain_short_reused.homed == brain_short_fresh.homed);
    assert(seed_short_reused.low == seed_short_fresh.low);
    std::puts("ok");
}
