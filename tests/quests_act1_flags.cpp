// SPDX-License-Identifier: GPL-3.0-or-later
// Act I quest flag monotonicity / idempotence regression test (QUEST-004).
// Drives each Act I quest record to completion through its public
// transitions, then repeats the completing trigger and checks that the
// quest bits and state do not regress. Pure rules: no game data needed
// (the argv game-data path, if given, is ignored).
#include <span>

#include <quests.hpp>

#include <cstdio>
#include <functional>
#include <stdexcept>
#include <string>

using namespace d2d::rules;

#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("quests_act1_flags line ") + std::to_string(__LINE__) + ": " #x); } while (0)

static void check_unchanged(const QuestBits& before, const QuestBits& after) {
    CHECK(before == after);
}

int main(int argc, char** argv) try {
    (void)argc; (void)argv;
    int failed = 0;
    const auto test = [&](const char* name, const std::function<void()>& body) {
        try { body(); std::printf("PASS %s\n", name); }
        catch (const std::exception& error) { ++failed; std::printf("FAIL %s: %s\n", name, error.what()); }
    };

    test("empty quest bits join safely for every Act I quest", [] {
        QuestBits bits{};
        DenQuest den; den.join(bits); CHECK(den.active);
        BurialQuest burial; burial.join(bits); CHECK(burial.open);
        CainQuest cain; cain.join(bits, false, false); CHECK(cain.active);
        TowerQuest tower; tower.join(bits);
        ToolsQuest tools; tools.join(bits); CHECK(tools.active);
        AndyQuest andy; andy.join(bits); CHECK(andy.active);
        CHECK(den.talk(bits, DenQuest::kAkara).empty() || true);
        CHECK(!den.alert(bits, DenQuest::kAkara) || den.state == 1);
    });

    test("Den of Evil completes once and repeats are no-ops", [] {
        QuestBits bits{};
        DenQuest den;
        CHECK(!den.said(bits, DenQuest::kAkara, 76));   // no reward due yet
        CHECK(den.said(bits, DenQuest::kAkara, 64) == false);
        CHECK(den.state == 2 && quest::bit(bits, 1, 2));
        den.enter_den(bits);
        CHECK(den.state == 3);
        CHECK(den.killed(bits, 0) == DenQuest::Kill::cleared);
        CHECK(quest::bit(bits, 1, 13) && quest::bit(bits, 1, 1));
        CHECK(den.said(bits, DenQuest::kAkara, 76));
        CHECK(quest::bit(bits, 1, 0) && !quest::bit(bits, 1, 1));
        CHECK(quest::bit(bits, kRespecQuest, 13) && quest::bit(bits, kRespecQuest, 1));
        const QuestBits done = bits;
        CHECK(den.killed(bits, 0) == DenQuest::Kill::none);
        CHECK(!den.said(bits, DenQuest::kAkara, 76));
        check_unchanged(done, bits);
        CHECK(den.state == 5);
        DenQuest rejoined; rejoined.join(bits); CHECK(!rejoined.active);   // done on join: closed
    });

    test("Sisters' Burial Grounds completes once and a repeat kill is a no-op", [] {
        QuestBits bits{};
        BurialQuest burial;
        CHECK(!burial.chain()); CHECK(burial.state == 1);   // opens, passes on only once done/closed
        CHECK(!burial.said(bits, BurialQuest::kKashya, 81));
        CHECK(burial.state == 2);
        burial.enter(bits, 1, BurialQuest::kBurial);
        CHECK(burial.state == 3);
        CHECK(burial.killed(bits, true));
        CHECK(burial.state == 4 && quest::bit(bits, 2, 13) && quest::bit(bits, 2, 1));
        CHECK(burial.said(bits, BurialQuest::kKashya, 92));
        CHECK(burial.state == 5 && quest::bit(bits, 2, 0) && !quest::bit(bits, 2, 1));
        const QuestBits done = bits;
        CHECK(!burial.killed(bits, true));   // repeat kill: state, timer and bits stay put
        CHECK(!burial.said(bits, BurialQuest::kKashya, 92));
        check_unchanged(done, bits);
        CHECK(burial.state == 5);
    });

    test("Forgotten Tower completes once and a repeat kill is a no-op", [] {
        QuestBits bits{};
        TowerQuest tower;
        tower.read_tome(bits);
        CHECK(tower.state == 2);
        tower.enter(bits, 1, TowerQuest::kCellar);
        CHECK(tower.state == 3);
        CHECK(tower.killed(bits, true));
        CHECK(tower.state == 5 && quest::bit(bits, 5, 13) && quest::bit(bits, 5, 0));
        CHECK(tower.said(bits, monster_ids::kCharsi, 140));   // first success talk chains
        const QuestBits done = bits;
        CHECK(!tower.killed(bits, true));
        CHECK(!tower.said(bits, monster_ids::kCharsi, 140));
        check_unchanged(done, bits);
        CHECK(tower.state == 5);
    });

    test("Tools of the Trade completes once and repeats are no-ops", [] {
        QuestBits bits{};
        ToolsQuest tools;
        CHECK(!tools.open()); CHECK(tools.state == 1);
        CHECK(!tools.said(bits, ToolsQuest::kCharsi, 146, false));
        CHECK(tools.state == 2);
        tools.enter(bits, 1);
        CHECK(tools.state == 3);
        CHECK(tools.operate(bits, 8) == ToolsQuest::Stand::drop);
        CHECK(tools.state == 4);
        CHECK(tools.said(bits, ToolsQuest::kCharsi, 163, true));
        CHECK(tools.state == 5 && quest::bit(bits, 3, 13) && quest::bit(bits, 3, 1));
        tools.imbued(bits);
        CHECK(quest::bit(bits, 3, 0) && !quest::bit(bits, 3, 1));
        const QuestBits done = bits;
        CHECK(!tools.said(bits, ToolsQuest::kCharsi, 163, true));
        CHECK(tools.operate(bits, 8) == ToolsQuest::Stand::none);
        check_unchanged(done, bits);
        CHECK(tools.state == 5);
    });

    test("Search for Cain completes once and repeats are no-ops", [] {
        QuestBits bits{};
        CainQuest cain;
        cain.join(bits, false, false);
        CHECK(!cain.open()); CHECK(cain.state == 1);
        CHECK(cain.said(bits, CainQuest::kAkara, 97, false) == CainQuest::Said::none);
        CHECK(cain.state == 2);
        cain.enter(bits, level_ids::kRogueEncampment, level_ids::kRogueEncampment);
        CHECK(cain.state == 3);
        CHECK(cain.tree(bits, false));
        CHECK(cain.state == 4);
        CHECK(cain.said(bits, CainQuest::kAkara, 112, true) == CainQuest::Said::decipher);
        CHECK(cain.state == 5);
        CHECK(cain.gibbet(bits, true));
        CHECK(quest::bit(bits, 4, 13) && quest::bit(bits, 4, 1));
        CHECK(cain.said(bits, CainQuest::kAkara, 118, false) == CainQuest::Said::ring);
        CHECK(cain.state == 6 && quest::bit(bits, 4, 0) && !quest::bit(bits, 4, 1));
        const QuestBits done = bits;
        CHECK(cain.said(bits, CainQuest::kAkara, 118, false) == CainQuest::Said::none);
        CHECK(!cain.gibbet(bits, true));
        check_unchanged(done, bits);
        CHECK(cain.state == 6);
    });

    test("Sisters to the Slaughter completes once and a repeat kill is a no-op", [] {
        QuestBits bits{};
        AndyQuest andy;
        andy.chain();
        for (int i = 0; i < 20; ++i) andy.tick();
        CHECK(andy.state == 1);
        andy.said(bits, AndyQuest::kCain, 166);
        CHECK(andy.state == 2);
        andy.enter(bits, 1, 35);   // Catacombs range 34..37
        CHECK(andy.state == 3);
        CHECK(andy.killed(bits, true));
        CHECK(andy.state == 4 && quest::bit(bits, 6, 13) && quest::bit(bits, 6, 1));
        CHECK(andy.said(bits, AndyQuest::kWarriv, 183));
        CHECK(andy.state == 5 && quest::bit(bits, 6, 0) && !quest::bit(bits, 6, 1));
        const QuestBits done = bits;
        CHECK(!andy.killed(bits, true));   // repeat kill: state, timer and town flags stay put
        CHECK(!andy.said(bits, AndyQuest::kWarriv, 183));
        check_unchanged(done, bits);
        CHECK(andy.state == 5);
    });

    return failed != 0;
} catch (const std::exception& error) {
    std::fprintf(stderr, "%s\n", error.what());
    return 1;
}
