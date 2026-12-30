// SPDX-License-Identifier: GPL-3.0-or-later
// Regression coverage for Act IV quest flags (LoD 1.14d, a4q0-a4q3):
// Izual (0x19), Hellforge (0x1b) and Terror's End (0x1a) transitions must
// be deterministic, chain in order, and never corrupt neighbouring quest
// bits. Header-only rules: no MPQ data is required, but the binary is
// wired through add_game_data_test like the other quest tests so ctest
// passes the real game-data directory.
#include <span>

#include <quests_act4.hpp>

#include <cstdio>
#include <stdexcept>
#include <string>

using namespace d2d::rules;

#define CHECK(cond) do { if (!(cond)) throw std::runtime_error(std::string("CHECK failed: ") + #cond + " (line " + std::to_string(__LINE__) + ")"); } while (0)

namespace {
bool bit(const QuestBits& b, int quest, int bit) { return quest::bit(b, quest, bit); }
void set(QuestBits& b, int quest, int bit, bool value = true) { quest::set(b, quest, bit, value); }
}  // namespace

int main(int argc, char** argv) try {
    if (argc > 2) throw std::runtime_error("usage: d2-quests-act4-flags-test [game-data-dir]");

    // a4q0: Tyrael's welcome sets bit 0 and ends the alert.
    {
        QuestBits bits{};
        CHECK(Act4Opening::alert(bits, Act4Opening::kTyrael));
        CHECK(Act4Opening::talk(bits, Act4Opening::kTyrael).size() == 1);
        Act4Opening::said(bits, Act4Opening::kTyrael, Act4Opening::kWelcome);
        CHECK(bit(bits, Act4Opening::kQuest, 0));
        CHECK(!Act4Opening::alert(bits, Act4Opening::kTyrael));
        CHECK(Act4Opening::talk(bits, Act4Opening::kTyrael).empty());
    }
    std::puts("PASS: Act4Opening welcome flag");

    // a4q1 -> a4q3 chain: Izual told, fortress, killed, ghost, rewarded.
    QuestBits bits{};
    IzualQuest izual;
    izual.join(bits);
    CHECK(izual.open && izual.state == 1);
    auto heard = izual.said(bits, IzualQuest::kTyrael, IzualQuest::kTold);
    CHECK(izual.state == 2 && bit(bits, IzualQuest::kQuest, 2) && !heard.chain);
    izual.enter(bits, 103);  // Pandemonium Fortress
    CHECK(izual.state == 3 && bit(bits, IzualQuest::kQuest, 3));
    izual.killed(bits, 12.5f, 34.5f);
    CHECK(izual.state == 4 && izual.ghost_due && izual.spot_x == 12.5f && izual.spot_y == 34.5f);
    CHECK(bit(bits, IzualQuest::kQuest, 13) && bit(bits, IzualQuest::kQuest, 1));
    CHECK(!bit(bits, IzualQuest::kQuest, 2) && !bit(bits, IzualQuest::kQuest, 3));  // steps cleared
    izual.ghost_timer();
    CHECK(izual.log == 3 && izual.news);
    izual.said(bits, IzualQuest::kGhost, IzualQuest::kGhostSpeech);
    CHECK(bit(bits, IzualQuest::kQuest, 5) && izual.log == 4);
    // A duplicate kill must not reset the reward-due state.
    izual.killed(bits, 0.f, 0.f);
    CHECK(bit(bits, IzualQuest::kQuest, 1) && bit(bits, IzualQuest::kQuest, 13));
    heard = izual.said(bits, IzualQuest::kTyrael, IzualQuest::kReward);
    CHECK(izual.state == 5 && izual.log == 13 && heard.chain && heard.skill_points == IzualQuest::kSkillPoints);
    CHECK(bit(bits, IzualQuest::kQuest, 0) && !bit(bits, IzualQuest::kQuest, 1) && izual.rewarded);
    // The chain opens the Hellforge (0 -> 1) exactly once.
    HellforgeQuest forge;
    forge.join(bits, false);
    CHECK(forge.open && forge.state == 1);
    forge.opened();
    CHECK(forge.state == 1);
    std::puts("PASS: Izual flow chains into Hellforge");

    // a4q3: Cain, soulstone, three hammer blows, reward -> Terror's End.
    forge.said(bits, HellforgeQuest::kCain, HellforgeQuest::kTold);
    CHECK(forge.state == 2);
    auto gives = forge.said(bits, HellforgeQuest::kCain, HellforgeQuest::kGivesStone);
    CHECK(gives.gives_stone && forge.stone_given);
    auto struck = forge.operate(bits, true, false);
    CHECK(struck.takes_stone && forge.forge_mode == 2 && forge.log == 3);
    CHECK(!forge.operate(bits, false, true).done);   // blow 1
    CHECK(!forge.operate(bits, false, true).done);   // blow 2
    struck = forge.operate(bits, false, true);       // blow 3
    CHECK(struck.done && struck.takes_hammer && forge.state == 4 && forge.forge_mode == 3);
    CHECK(bit(bits, HellforgeQuest::kQuest, 13) && bit(bits, HellforgeQuest::kQuest, 1));
    CHECK(!forge.operate(bits, false, true).done);   // already due: no-op
    auto reward = forge.said(bits, HellforgeQuest::kCain, HellforgeQuest::kReward);
    CHECK(forge.state == 5 && forge.log == 13 && reward.chain && forge.rewarded);
    CHECK(bit(bits, HellforgeQuest::kQuest, 0) && !bit(bits, HellforgeQuest::kQuest, 1));

    TerrorQuest terror;
    terror.join(bits);
    CHECK(terror.open && terror.state == 0);
    terror.opened();
    CHECK(terror.state == 1);
    terror.opened();
    CHECK(terror.state == 1);  // idempotent
    terror.said(bits, TerrorQuest::kTyrael, TerrorQuest::kTold, true);
    CHECK(terror.state == 2 && bit(bits, TerrorQuest::kQuest, 2));
    terror.enter(bits, 108);  // Chaos Sanctuary
    CHECK(terror.state == 3 && terror.log == 1 && bit(bits, TerrorQuest::kQuest, 3));
    std::puts("PASS: Hellforge flow chains into Terror's End");

    // a4q2 seals: 392..396 only, idempotent; release needs 5 seals + 3 bosses.
    CHECK(!terror.seal(391) && !terror.seal(397));   // out of range ignored
    for (int id = 392; id <= 396; ++id) CHECK(!terror.seal(id) || id == 396);  // bosses still missing
    CHECK(!terror.ready());
    CHECK(!terror.boss_died());
    CHECK(!terror.boss_died());
    CHECK(terror.boss_died());                        // 5 seals + 3 bosses
    CHECK(terror.ready());
    CHECK(terror.seal(392));                          // duplicate seal: still ready, no corruption
    terror.released = true;                           // World releases Diablo once
    CHECK(!terror.ready());
    std::puts("PASS: five seals + three bosses release Diablo exactly once");

    // Diablo's death: classic sets bits 6/7, LoD does not; steps cleared,
    // other quests' bits untouched.
    const QuestBits before = bits;
    terror.diablo_died(bits, false);
    CHECK(terror.dead && terror.rewarded);
    CHECK(bit(bits, TerrorQuest::kQuest, 13) && bit(bits, TerrorQuest::kQuest, 0));
    CHECK(bit(bits, TerrorQuest::kQuest, 6) && bit(bits, TerrorQuest::kQuest, 7));
    CHECK(!bit(bits, TerrorQuest::kQuest, 2) && !bit(bits, TerrorQuest::kQuest, 3) && !bit(bits, TerrorQuest::kQuest, 4));
    CHECK(bit(bits, IzualQuest::kQuest, 0) && bit(bits, HellforgeQuest::kQuest, 0));
    for (int q = 0; q < 48; ++q) {
        if (q == TerrorQuest::kQuest) continue;
        for (int b = 0; b < 16; ++b) CHECK(bit(bits, q, b) == bit(before, q, b));
    }
    // Re-death is a no-op for flags.
    terror.diablo_died(bits, false);
    CHECK(bit(bits, TerrorQuest::kQuest, 0) && bit(bits, TerrorQuest::kQuest, 6));

    // LoD (expansion) death: no classic bits 6/7, Tyrael/Cain last words clear them.
    QuestBits lod{};
    TerrorQuest lod_terror;
    lod_terror.join(lod);
    lod_terror.diablo_died(lod, true);
    CHECK(bit(lod, TerrorQuest::kQuest, 0) && !bit(lod, TerrorQuest::kQuest, 6) && !bit(lod, TerrorQuest::kQuest, 7));
    set(lod, TerrorQuest::kQuest, 6);
    set(lod, TerrorQuest::kQuest, 7);
    lod_terror.said(lod, TerrorQuest::kTyrael, TerrorQuest::kTyraelLast, true);
    lod_terror.said(lod, TerrorQuest::kCain, TerrorQuest::kCainLast, true);
    CHECK(!bit(lod, TerrorQuest::kQuest, 6) && !bit(lod, TerrorQuest::kQuest, 7));
    std::puts("PASS: Diablo death flags (classic vs LoD)");

    // Join restoration: saved bits rebuild state without reopening done quests.
    QuestBits saved{};
    set(saved, IzualQuest::kQuest, 4);
    IzualQuest restored_izual; restored_izual.join(saved);
    CHECK(restored_izual.open && restored_izual.state == 3 && restored_izual.ghost_told && restored_izual.log == 2);
    set(saved, HellforgeQuest::kQuest, 5);
    HellforgeQuest restored_forge; restored_forge.join(saved, true);
    CHECK(restored_forge.state == 2 && restored_forge.stone_given && restored_forge.log == 4);
    set(saved, TerrorQuest::kQuest, 4);
    TerrorQuest restored_terror; restored_terror.join(saved);
    CHECK(restored_terror.state == 3 && restored_terror.log == 2);
    set(saved, IzualQuest::kQuest, 0);
    IzualQuest done_izual; done_izual.join(saved);
    CHECK(!done_izual.open);
    std::puts("PASS: join restores saved Act IV quest state");

    std::puts("PASS: quests_act4_flags");
    return 0;
} catch (const std::exception& error) {
    std::fprintf(stderr, "%s\n", error.what());
    return 1;
}
