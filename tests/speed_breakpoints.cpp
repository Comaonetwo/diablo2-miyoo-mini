// SPDX-License-Identifier: GPL-3.0-or-later
// Regression test for LoD 1.14d action-speed breakpoints (MON-003).
// Pure rules: no game data needed; extra argv (game-data dir) is ignored.
#include <combat.hpp>

#include <cstdio>
#include <stdexcept>

using namespace d2d::rules;

#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("speed_breakpoints line ") + std::to_string(__LINE__) + ": " #x); } while (0)

int main() try {
    // Sorceress FCR: base 14 frames -> 14/13/12/11/10/9/8 at 0/9/20/37/63/105/200.
    CHECK(speed_frames(14, 0) == 14);
    CHECK(speed_frames(14, 9) == 13);
    CHECK(speed_frames(14, 20) == 12);
    CHECK(speed_frames(14, 37) == 11);
    CHECK(speed_frames(14, 63) == 10);
    CHECK(speed_frames(14, 105) == 9);
    CHECK(speed_frames(14, 200) == 8);
    // The first stat reaching each frame is exactly the breakpoint (no early/late step).
    for (int stat = 0; stat < 200; ++stat) {
        CHECK(speed_frames(14, stat) >= speed_frames(14, stat + 1));
    }
    CHECK(speed_frames(14, 8) == 14 && speed_frames(14, 19) == 13 && speed_frames(14, 36) == 12);
    CHECK(speed_frames(14, 62) == 11 && speed_frames(14, 104) == 10 && speed_frames(14, 199) == 9);
    // Degenerate animations never shorten.
    CHECK(speed_frames(0, 100) == 0);
    CHECK(speed_frames(0, 200) == 0);
    CHECK(speed_frames(-3, 100) == 0);
    CHECK(speed_frames(14, 0) == 14 && speed_frames(14, -10) == 14);

    // Same pinned formula for the other speed stats: FBR (block, base 12)
    // and FHR (get-hit, base 10) first reach a shorter frame at the
    // thresholds implied by 120*v/(120+v); asserted here so a change to
    // speed_frames cannot silently shift FCR/FHR/FBR together.
    CHECK(speed_frames(12, 0) == 12 && speed_frames(12, 11) == 11 && speed_frames(12, 26) == 10);
    CHECK(speed_frames(12, 48) == 9 && speed_frames(12, 86) == 8 && speed_frames(12, 180) == 7);
    CHECK(speed_frames(12, 10) == 12 && speed_frames(12, 25) == 11 && speed_frames(12, 47) == 10);
    CHECK(speed_frames(12, 85) == 9 && speed_frames(12, 179) == 8);
    CHECK(speed_frames(10, 0) == 10 && speed_frames(10, 14) == 9 && speed_frames(10, 32) == 8);
    CHECK(speed_frames(10, 68) == 7 && speed_frames(10, 152) == 6);
    CHECK(speed_frames(10, 13) == 10 && speed_frames(10, 31) == 9 && speed_frames(10, 67) == 8);
    CHECK(speed_frames(10, 151) == 7);

    // Diminishing returns: 120*v/(120+v) for v>0, identity otherwise.
    CHECK(effective_speed(0) == 0);
    CHECK(effective_speed(120) == 60);
    CHECK(effective_speed(100) == 54);
    CHECK(effective_speed(-25) == -25);
    CHECK(effective_speed(60, 150) == 150 * 60 / 210);

    // Attack ticks with no speed bonus, and the -85..75 EIAS clamp at extremes.
    CHECK(attack_ticks(16, 256, 0, 0) == 16);
    CHECK(attack_ticks(16, 256, 20, 0) == 14);   // EIAS 17
    CHECK(attack_ticks(16, 256, 0, 20) == 21);   // slow weapon
    // Huge IAS / negative WSM / SIAS all clamp to EIAS 75: ceil(4096/448)=10.
    CHECK(attack_ticks(16, 256, 1000, 0) == 10);
    CHECK(attack_ticks(16, 256, 0, -200) == 10);
    CHECK(attack_ticks(16, 256, 0, 0, 200) == 10);
    CHECK(attack_ticks(16, 256, 75, 0) == 11);   // EIAS 46, below the 75 cap
    // Huge negative IAS / slow WSM all clamp to EIAS -85: ceil(4096/38)=108.
    CHECK(attack_ticks(16, 256, -1000, 0) == 108);
    CHECK(attack_ticks(16, 256, 0, 200) == 108);
    CHECK(attack_ticks(16, 256, 0, 0, -200) == 108);
    // Clamp equivalence: beyond the cap, more IAS cannot help.
    CHECK(attack_ticks(16, 256, 1000, 0) == attack_ticks(16, 256, 9999, 0));
    CHECK(attack_ticks(16, 256, -1000, 0) == attack_ticks(16, 256, -9999, 0));
    std::puts("PASS speed breakpoints: FCR 0/9/20/37/63/105/200 -> 14/13/12/11/10/9/8, FBR/FHR sweeps, EIAS clamp [-85,75]");
    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL %s\n", e.what());
    return 1;
}
