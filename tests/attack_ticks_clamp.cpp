// SPDX-License-Identifier: GPL-3.0-or-later
#include <combat.hpp>

#include <cstdio>
#include <stdexcept>
#include <string>

using namespace d2d::rules;

#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("attack_ticks_clamp line ") + std::to_string(__LINE__) + ": " #x); } while (0)

int main() try {
    // effective_speed: diminishing returns 120*v/(120+v) for positive v,
    // identity for non-positive v (LoD 1.14d).
    CHECK(effective_speed(0) == 0);
    CHECK(effective_speed(-10) == -10);
    CHECK(effective_speed(20) == 17);       // 120*20/140
    CHECK(effective_speed(100) == 54);      // 120*100/220
    CHECK(effective_speed(1000) == 107);    // 120*1000/1120, below the 75 clamp pre-clamp
    CHECK(effective_speed(100000) == 119);  // saturates toward, never reaches, 120
    CHECK(effective_speed(100, 150) == 60); // FRW cap 150: 150*100/250
    std::puts("PASS 1: effective_speed diminishing returns");

    // Unclamped baseline / in-range values.
    CHECK(attack_ticks(16, 256, 0, 0) == 16);
    CHECK(attack_ticks(16, 256, 20, 0) == 14);   // eias 17
    CHECK(attack_ticks(16, 256, 0, 20) == 21);   // eias -20
    CHECK(attack_ticks(16, 256, 100, 0) == 11);  // eias 54
    CHECK(attack_ticks(16, 256, -50, 0) == 32);  // eias -50 (identity below 0)
    std::puts("PASS 2: attack_ticks in-range values");

    // Upper clamp: eias is capped at 75 regardless of how far the raw
    // combination overshoots (IAS, WSM, SIAS).
    CHECK(attack_ticks(16, 256, 200, 0) == 10);        // effective IAS exactly 75
    CHECK(attack_ticks(16, 256, 1000, 0) == 10);       // raw eias 107
    CHECK(attack_ticks(16, 256, 100000, 0) == 10);     // raw eias 119
    CHECK(attack_ticks(16, 256, 0, 0, 75) == 10);      // SIAS exactly at cap
    CHECK(attack_ticks(16, 256, 0, 0, 1000) == 10);    // SIAS far above cap
    CHECK(attack_ticks(16, 256, 0, -50) == 11);        // fast weapon: eias 50, in range
    CHECK(attack_ticks(16, 256, 0, -100) == 10);       // fast weapon: eias 100 -> 75
    CHECK(attack_ticks(16, 256, 1000, -1000) == 10);   // combined overshoot
    CHECK(attack_ticks(16, 256, 1000, 0) == attack_ticks(16, 256, 0, 0, 75));
    std::puts("PASS 3: attack_ticks eias upper clamp 75");

    // Lower clamp: eias is floored at -85 regardless of how far the raw
    // combination undershoots.
    CHECK(attack_ticks(16, 256, 0, 85) == 108);        // eias exactly -85
    CHECK(attack_ticks(16, 256, 0, 200) == 108);       // WSM far above floor
    CHECK(attack_ticks(16, 256, 0, 0, -100) == 108);   // SIAS below floor
    CHECK(attack_ticks(16, 256, 0, 0, -1000) == 108);  // SIAS far below floor
    CHECK(attack_ticks(16, 256, -200, 0) == 108);      // negative IAS below floor
    CHECK(attack_ticks(16, 256, 0, 1000, -1000) == 108); // combined undershoot
    CHECK(attack_ticks(16, 256, 0, 200) == attack_ticks(16, 256, 0, 85));
    std::puts("PASS 4: attack_ticks eias lower clamp -85");

    // Monotonicity across the clamp boundaries and >= 1 tick for extremes.
    CHECK(attack_ticks(16, 256, 100, 0) < attack_ticks(16, 256, 0, 0));
    CHECK(attack_ticks(16, 256, 0, 0) < attack_ticks(16, 256, 0, 20));
    for (int frames : {1, 16}) {
        for (int rate : {1, 256}) {
            for (int ias : {-100000, -200, 0, 100, 100000}) {
                for (int wsm : {-1000, -100, 0, 85, 1000}) {
                    for (int sias : {-1000, -85, 0, 75, 1000}) {
                        CHECK(attack_ticks(frames, rate, ias, wsm, sias) >= 1);
                    }
                }
            }
        }
    }
    std::puts("PASS 5: attack_ticks always >= 1 tick at extremes");

    // speed_frames shares effective_speed (breakpoint sweep from combat.hpp).
    CHECK(speed_frames(14, 0) == 14);
    CHECK(speed_frames(14, 200) == 8);
    std::puts("PASS 6: speed_frames effective_speed integration");
} catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL: %s\n", e.what());
    return 1;
}
