// SPDX-License-Identifier: GPL-3.0-or-later
// Stat 81 (item_knockback): proc chance by MonStats2 size class
// (small 100%, medium 50%, large 25%), never bosses / player-like /
// stationary targets. Skill knockback (Swing::knockback) is not rolled.
#include <combat.hpp>

#include <cassert>
#include <cstdint>

using namespace d2d::rules;

namespace {
Target sized(bool small, bool large) {
    Target target;
    target.small = small;
    target.large = large;
    return target;
}
bool any_hit_knockback(const Target& target, bool fighter_kb, bool swing_kb, int& hits, int& knocks) {
    hits = knocks = 0;
    Fighter fighter = simple_fighter(1, 2, 1000);
    fighter.knockback = fighter_kb;
    Swing swing;
    swing.knockback = swing_kb;
    for (std::uint32_t seed = 1; seed <= 500; ++seed) {
        Rng rng(seed);
        const Blow blow = player_blow(fighter, target, 1, rng, swing);
        if (!blow.hit) continue;
        ++hits;
        if (blow.knockback) ++knocks;
    }
    return hits > 0;
}
}  // namespace

int main() {
    // Size tiers.
    assert(knockback_chance(sized(true, false)) == 100);
    assert(knockback_chance(sized(false, false)) == 50);
    assert(knockback_chance(sized(false, true)) == 25);
    // Immunities override size.
    for (const bool small : {true, false}) {
        Target boss = sized(small, false);
        boss.boss = true;
        assert(knockback_chance(boss) == 0);
        Target player_like = sized(small, false);
        player_like.player_like = true;
        assert(knockback_chance(player_like) == 0);
        Target stationary = sized(small, false);
        stationary.stationary = true;
        assert(knockback_chance(stationary) == 0);
    }
    // Roll: small always, immune never, medium/large both outcomes.
    for (std::uint32_t seed = 1; seed <= 20; ++seed) {
        Rng rng(seed);
        assert(roll_knockback(sized(true, false), rng));
        Rng immune(seed);
        Target boss = sized(true, false);
        boss.boss = true;
        assert(!roll_knockback(boss, immune));
    }
    int hits = 0, knocks = 0;
    assert(any_hit_knockback(sized(true, false), true, false, hits, knocks));
    assert(knocks == hits);  // 100%
    assert(any_hit_knockback(sized(true, false), true, false, hits, knocks));
    Target boss = sized(true, false);
    boss.boss = true;
    assert(any_hit_knockback(boss, true, false, hits, knocks));
    assert(knocks == 0);
    assert(any_hit_knockback(sized(false, false), true, false, hits, knocks));
    assert(knocks > 0 && knocks < hits);  // 50%
    assert(any_hit_knockback(sized(false, true), true, false, hits, knocks));
    assert(knocks > 0 && knocks < hits);  // 25%
    // No stat 81: no knockback. Skill knockback bypasses the size roll.
    assert(any_hit_knockback(sized(true, false), false, false, hits, knocks));
    assert(knocks == 0);
    assert(any_hit_knockback(boss, false, true, hits, knocks));
    assert(knocks == hits);
    return 0;
}
