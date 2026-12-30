// SPDX-License-Identifier: GPL-3.0-or-later
// QUEST-002: Tools of the Trade malus stand. clvl 7 refuses without
// marking the stand used; clvl 8 drops exactly one hdm; a save/reload
// while holding the malus must not drop a second one.
#include <span>
#include <quests.hpp>
#include <cstdio>
#include <stdexcept>
#include <string>

using namespace d2d::rules;

#define CHECK(cond) do { if (!(cond)) throw std::runtime_error(std::string("CHECK failed: ") + #cond); } while (0)

int main(int argc, char** argv) try {
    (void)argc; (void)argv;  // game-data path accepted for parity with other game-data tests
    // Drive the quest to "out of town" (state 3, bit 3), as act1_join + enter do.
    QuestBits bits{};
    ToolsQuest tools;
    tools.join(bits);
    CHECK(tools.open() == false && tools.state == 1);
    CHECK(!tools.said(bits, ToolsQuest::kCharsi, 146, false) && tools.state == 2);
    tools.talk_closed(bits, ToolsQuest::kCharsi);
    tools.enter(bits, 1);
    CHECK(tools.state == 3 && quest::bit(bits, ToolsQuest::kQuest, 3));

    // clvl 7: refuse, stand stays usable (no dropped flag, state unchanged).
    CHECK(tools.operate(bits, 7) == ToolsQuest::Stand::refuse);
    CHECK(!tools.dropped && tools.state == 3);

    // clvl 8: exactly one drop, stand used.
    CHECK(tools.operate(bits, 8) == ToolsQuest::Stand::drop);
    CHECK(tools.dropped && tools.state == 4);
    CHECK(tools.operate(bits, 8) == ToolsQuest::Stand::none);
    std::puts("PASS: clvl 7 refuses, clvl 8 drops exactly one hdm");

    // Save/reload while holding the malus: bit 3 + holding proves the drop
    // already happened, so the reloaded stand must not drop again.
    ToolsQuest reloaded;
    reloaded.join(bits, /*holding=*/true);
    CHECK(reloaded.state == 4 && reloaded.dropped);
    CHECK(reloaded.operate(bits, 8) == ToolsQuest::Stand::none);
    std::puts("PASS: save/reload holding malus does not drop a second hdm");

    // Reload without holding (still only out of town): stand remains usable.
    QuestBits town_bits{};
    quest::set(town_bits, ToolsQuest::kQuest, 3);
    ToolsQuest fresh;
    fresh.join(town_bits, /*holding=*/false);
    CHECK(fresh.state == 3 && !fresh.dropped);
    CHECK(fresh.operate(town_bits, 8) == ToolsQuest::Stand::drop);
    std::puts("PASS: reload without malus keeps stand usable at clvl 8");
    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL: %s\n", e.what());
    return 1;
}
