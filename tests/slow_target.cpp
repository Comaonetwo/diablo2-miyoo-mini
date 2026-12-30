// SPDX-License-Identifier: GPL-3.0-or-later
// Stat 150 (item_slow, Slows Target by X%): Fighter -> Blow propagation and
// the capped, stronger-only, 30-second application on a target.
#include <combat.hpp>

#include <cassert>
#include <cstdint>

using namespace d2d::rules;

int main(int /*argc*/, char** /*argv*/) {
    // A normal monster hit with 75% slow takes the full 75%.
    int slow_pct = 0;
    std::uint32_t slow_until = 0;
    assert(apply_slow_target(slow_pct, slow_until, 75, false, 1000));
    assert(slow_pct == 75);
    assert(slow_until == 1000u + kSlowTargetDurationMs);
    assert(slow_target_active(slow_pct, slow_until, slow_until - 1));
    assert(!slow_target_active(slow_pct, slow_until, slow_until));  // expires cleanly

    // A boss / player-like target caps at 50%.
    slow_pct = 0; slow_until = 0;
    assert(apply_slow_target(slow_pct, slow_until, 75, true, 0));
    assert(slow_pct == 50);

    // A normal target caps at 90%.
    slow_pct = 0; slow_until = 0;
    assert(apply_slow_target(slow_pct, slow_until, 100, false, 0));
    assert(slow_pct == 90);

    // A weaker hit does not overwrite (or shorten) a stronger active slow.
    slow_pct = 0; slow_until = 0;
    assert(apply_slow_target(slow_pct, slow_until, 75, false, 0));
    const std::uint32_t first_until = slow_until;
    assert(!apply_slow_target(slow_pct, slow_until, 20, false, 100));
    assert(slow_pct == 75 && slow_until == first_until);

    // A stronger hit replaces it and refreshes the duration.
    assert(apply_slow_target(slow_pct, slow_until, 90, false, 100));
    assert(slow_pct == 90 && slow_until == 100u + kSlowTargetDurationMs);

    // After expiry, a weaker slow applies again.
    assert(apply_slow_target(slow_pct, slow_until, 20, false, slow_until));
    assert(slow_pct == 20);

    // No slow in the blow: nothing changes.
    assert(!apply_slow_target(slow_pct, slow_until, 0, false, 0));
    assert(slow_pct == 20);

    // Fighter stat 150 flows into the Blow on a hit.
    Fighter fighter = simple_fighter(1, 2, 1000);
    fighter.slow_pct = 75;
    const Target target{};  // no defense / block: a hit is very likely
    Blow blow;
    for (std::uint32_t seed = 1; seed <= 100 && !blow.hit; ++seed) {
        Rng rng(seed);
        blow = player_blow(fighter, target, 1, rng);
    }
    assert(blow.hit);
    assert(blow.slow_pct == 75);
    return 0;
}
