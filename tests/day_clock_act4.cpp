// SPDX-License-Identifier: GPL-3.0-or-later
#include <light.hpp>
#include <cstdio>
#include <stdexcept>

namespace {
void check(int got, int want, const char* what) {
    if (got != want)
        throw std::runtime_error(std::string(what) + ": got " + std::to_string(got) + ", want " + std::to_string(want));
}
// Phase 2 is day (type 0, start 0°); phase 5 is night (type 2, start 200°).
// Start well inside each phase so the next-phase snap does not mask the step.
void step_day(int act, int want) {
    d2d::rules::Day d; d.phase = 2; d.time = 1000; d.step(act);
    check(d.time - 1000, want, "day step");
}
void step_night(int act, int want) {
    d2d::rules::Day d; d.phase = 5; d.time = 200 * 128 + 100; d.step(act);
    check(d.time - (200 * 128 + 100), want, "night step");
}
}  // namespace

int main() try {
    step_day(0, 1);    // Act I day
    step_night(0, 2);  // Act I night
    step_day(2, 1);    // Act III day
    step_night(2, 10); // Act III night
    step_day(3, 16);   // Act IV day: +1 +15
    step_night(3, 17); // Act IV night: +2 +15

    // Eclipse: +1 regardless of act, dimmed falls by 8 to a floor of 32.
    d2d::rules::Day e; e.eclipse = true; e.phase = 2; e.time = 1000; e.dimmed = 255;
    e.step(3);
    check(e.time - 1000, 1, "eclipse step");
    check(e.dimmed, 247, "eclipse dim");
    for (int i = 0; i < 40; ++i) e.step(3);
    check(e.dimmed, 32, "eclipse dim floor");
    std::puts("PASS: day clock Act I +1/+2, Act III night +10, Act IV +16/+17, eclipse +1 dimming to 32");
} catch (const std::exception& err) {
    std::fprintf(stderr, "%s\n", err.what());
    return 1;
}
