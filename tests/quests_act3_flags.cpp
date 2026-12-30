// SPDX-License-Identifier: GPL-3.0-or-later
// Regression test for Act III Khalim / Blackened Temple / Mephisto (Guardian)
// quest flags: completed flags stay set across a fresh join (save/reload
// simulation) and repeat triggers do not duplicate rewards.
// Rules-only: exercises d2d::rules::{KhalimQuest,BlackenedTempleQuest,
// GuardianQuest} directly against the QuestBits persisted in a save.
#include <span>
#include <quests.hpp>
#include <quests_act3.hpp>

#include <cstdio>
#include <filesystem>
#include <stdexcept>
#include <string>

using namespace d2d::rules;

#define CHECK(cond) do { if (!(cond)) throw std::runtime_error(std::string("CHECK failed: ") + #cond + " line " + std::to_string(__LINE__)); } while (0)

int main(int argc, char** argv) try {
    if (argc != 2) throw std::runtime_error("usage: d2-quests-act3-flags-test <game-data-dir>");
    CHECK(std::filesystem::exists(argv[1]));  // real LoD 1.14d MPQs present

    using K = KhalimQuest;
    using T = BlackenedTempleQuest;
    using G = GuardianQuest;

    // --- Khalim's Will: told, parts heard, lever, then completion via orb ---
    QuestBits bits{}; QuestBits game{};
    K khalim;
    khalim.join(bits, K::Parts{});
    CHECK(khalim.open && khalim.state == 0);
    khalim.enter(K::kGreatMarsh);
    CHECK(khalim.state == 1);
    khalim.said(bits, K::kCain, K::kTells);
    CHECK(khalim.state == 2 && quest::bit(bits, K::kQuest, 2));
    khalim.said(bits, K::kCain, K::kTells);  // repeat: no change
    CHECK(quest::bit(bits, K::kQuest, 2));
    for (int s : {K::kEye, K::kBrain, K::kHeart, K::kFlail, K::kWill}) khalim.said(bits, K::kCain, s);
    CHECK(quest::bit(bits, K::kQuest, 3) && quest::bit(bits, K::kQuest, 4));
    CHECK(quest::bit(bits, K::kQuest, 5) && quest::bit(bits, K::kQuest, 6));
    CHECK(quest::bit(bits, K::kQuest, 7));
    CHECK(khalim.pull_lever());
    CHECK(!khalim.pull_lever());  // repeat lever: no second opening

    // --- Blackened Temple: Council drops once each, last death sets bits ---
    T temple;
    temple.join(bits, game);
    const auto d1 = temple.council_died(bits, game, true, false, false, false);
    CHECK(d1.flail && !d1.cube && !d1.last);
    const auto d2 = temple.council_died(bits, game, true, false, false, false);
    CHECK(!d2.flail && d2.cube && !d2.last);
    const auto d3 = temple.council_died(bits, game, true, false, false, false);
    CHECK(!d3.flail && !d3.cube && d3.last);
    CHECK(quest::bit(bits, T::kQuest, 4) && quest::bit(bits, T::kQuest, 13));
    CHECK(quest::bit(game, T::kQuest, 13));
    const auto d4 = temple.council_died(bits, game, true, false, false, false);
    CHECK(!d4.flail && !d4.cube && !d4.last);  // repeat: no duplicate drops

    // --- Compelling orb: breaks on second hit only, once ---
    CHECK(!temple.hit_orb(bits));
    CHECK(temple.hit_orb(bits));
    CHECK(quest::bit(bits, K::kQuest, 0) && quest::bit(bits, K::kQuest, 13));
    CHECK(quest::bit(bits, T::kQuest, 0));  // Council dead (bit 4) -> done
    CHECK(temple.orb_broken);
    CHECK(!temple.hit_orb(bits));  // repeat hits do not re-break
    CHECK(!temple.hit_orb(bits));

    // --- Cain hears the Temple done: parts go, once (separate save) ---
    QuestBits sbits{}; QuestBits sgame{};
    quest::set(sbits, T::kQuest, 4);       // Council dead, Cain's due
    quest::set(sbits, K::kQuest, 0);       // Khalim's Will done
    T temple_s; temple_s.join(sbits, sgame);
    CHECK(temple_s.said(sbits, sgame, T::kCain, T::kDone, false));
    CHECK(quest::bit(sbits, T::kQuest, 0) && !quest::bit(sbits, T::kQuest, 4));
    CHECK(temple_s.rewarded);
    CHECK(!temple_s.said(sbits, sgame, T::kCain, T::kDone, false));  // repeat: no-op
    CHECK(quest::bit(bits, T::kQuest, 0));  // orb path also completed it

    // --- Save/reload: fresh records re-joined from persisted bits ---
    K khalim2; khalim2.join(bits, K::Parts{});
    CHECK(!khalim2.open && khalim2.stairs_open);  // Khalim done stays done
    T temple2; temple2.join(bits, game);
    CHECK(!temple2.open && temple2.orb_broken);
    CHECK(quest::bit(game, T::kQuest, 13));

    // --- Mephisto / Guardian: death bits stay, report clears 0xb once ---
    QuestBits mbits{}; QuestBits mgame{};
    for (int b : {0xd, 0, 0xb}) quest::set(mbits, G::kQuest, b);  // World::mephisto_died
    G guardian; guardian.join(mbits, mgame);
    CHECK(guardian.dead && quest::bit(mgame, G::kQuest, 13));
    guardian.killed();
    CHECK(guardian.dead && guardian.rewarded);
    guardian.killed();  // repeat death: still just dead
    CHECK(guardian.dead && guardian.rewarded);
    guardian.said(mbits, G::kOrmus, G::kReportFirst, false);
    CHECK(!quest::bit(mbits, G::kQuest, 0xb));
    guardian.said(mbits, G::kOrmus, G::kReportFirst, false);  // repeat report: no-op
    CHECK(!quest::bit(mbits, G::kQuest, 0xb) && quest::bit(mbits, G::kQuest, 0));

    std::puts("PASS: Act III Khalim/Mephisto quest flags persist and repeat triggers are idempotent");
    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL: %s\n", e.what());
    return 1;
}
