// SPDX-License-Identifier: GPL-3.0-or-later
// COMBAT-024: Fighter::plr combines stat 110 (item_poisonlengthresist) with
// the difficulty's resistance penalty (expansion 0 / -40 / -100) and clamps
// to [-100, 75]; no max-resist stat raises the +75 cap.
#include <combat.hpp>
#include <gamedata_load.hpp>
#include <cstdio>
#include <stdexcept>
using namespace d2d::rules;
#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("player-plr-cap line ") + std::to_string(__LINE__) + ": " #x); } while (false)

namespace {
void check(std::int64_t stat, std::int64_t penalty, int want) {
    CHECK(poison_length_reduced(stat, penalty) == want);
}
void run(const std::array<std::int64_t, 3>& penalty) {
    // Normal: no penalty, +75 cap, -100 floor.
    check(0, penalty[0], 0);
    check(75, penalty[0], 75);
    check(100, penalty[0], 75);
    check(200, penalty[0], 75);
    check(-10, penalty[0], -10);
    check(-150, penalty[0], -100);
    // Nightmare (-40 expansion): penalty applies before the cap.
    check(75, penalty[1], 35);
    check(115, penalty[1], 75);
    check(40, penalty[1], 0);
    check(0, penalty[1], -40);
    // Hell (-100 expansion).
    check(75, penalty[2], -25);
    check(175, penalty[2], 75);
    check(100, penalty[2], 0);
    check(0, penalty[2], -100);
    check(-1, penalty[2], -100);
    // Non-expansion fallback penalties used by the callers.
    check(75, -20, 55);
    check(75, -50, 25);
    check(125, -50, 75);
}
}  // namespace

int main(int argc, char** argv) try {
    run({0, -40, -100});
    std::puts("PASS synthetic: stat 110 + difficulty penalty, capped at 75");
    if (argc > 1) {
        auto data = d2d::game::load_game_data(argv[1], std::filesystem::path(argv[1]) / "LODPatch_114d.exe", 3, false);
        CHECK(data.has_value());
        CHECK((data->resist_penalty == std::array<std::int64_t, 3>{0, -40, -100}));
        run(data->resist_penalty);
        std::puts("PASS real game data: DifficultyLevels ResistPenalty 0/-40/-100, +75 cap");
    }
    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL: %s\n", e.what());
    return 1;
}
