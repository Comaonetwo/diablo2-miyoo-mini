// SPDX-License-Identifier: GPL-3.0-or-later
// Regression test for slow_target_cap(): Slows Target (stat 150) caps at
// 50% on bosses / player-like targets and 90% on normal monsters
// (LoD 1.14d). Negative and oversized incoming values clamp safely.
#include <combat.hpp>

#include <cassert>
#include <cstdint>
#include <limits>

using namespace d2d::rules;

int main(int /*argc*/, char** /*argv*/) {
    // Direct cap values.
    assert(slow_target_cap(true) == 50);
    assert(slow_target_cap(false) == 90);

    // Boss: at, just above, and far above the cap.
    int slow_pct = 0;
    std::uint32_t slow_until = 0;
    assert(apply_slow_target(slow_pct, slow_until, 50, true, 0));
    assert(slow_pct == 50);
    slow_pct = 0; slow_until = 0;
    assert(apply_slow_target(slow_pct, slow_until, 51, true, 0));
    assert(slow_pct == 50);
    slow_pct = 0; slow_until = 0;
    assert(apply_slow_target(slow_pct, slow_until, 100, true, 0));
    assert(slow_pct == 50);
    slow_pct = 0; slow_until = 0;
    assert(apply_slow_target(slow_pct, slow_until, std::numeric_limits<int>::max(), true, 0));
    assert(slow_pct == 50);

    // Normal monster: at, just above, and far above the cap.
    slow_pct = 0; slow_until = 0;
    assert(apply_slow_target(slow_pct, slow_until, 90, false, 0));
    assert(slow_pct == 90);
    slow_pct = 0; slow_until = 0;
    assert(apply_slow_target(slow_pct, slow_until, 91, false, 0));
    assert(slow_pct == 90);
    slow_pct = 0; slow_until = 0;
    assert(apply_slow_target(slow_pct, slow_until, std::numeric_limits<int>::max(), false, 0));
    assert(slow_pct == 90);

    // Below-cap values pass through unchanged for both target kinds.
    slow_pct = 0; slow_until = 0;
    assert(apply_slow_target(slow_pct, slow_until, 25, true, 0));
    assert(slow_pct == 25);
    slow_pct = 0; slow_until = 0;
    assert(apply_slow_target(slow_pct, slow_until, 25, false, 0));
    assert(slow_pct == 25);

    // Negative and zero incoming values are rejected without changing state.
    slow_pct = 30; slow_until = 1000;
    assert(!apply_slow_target(slow_pct, slow_until, -1, false, 0));
    assert(slow_pct == 30 && slow_until == 1000);
    assert(!apply_slow_target(slow_pct, slow_until, std::numeric_limits<int>::min(), true, 0));
    assert(slow_pct == 30 && slow_until == 1000);
    assert(!apply_slow_target(slow_pct, slow_until, 0, false, 0));
    assert(slow_pct == 30 && slow_until == 1000);

    // Negative on a fresh target also leaves it untouched.
    slow_pct = 0; slow_until = 0;
    assert(!apply_slow_target(slow_pct, slow_until, -75, true, 0));
    assert(slow_pct == 0 && slow_until == 0);
    return 0;
}
