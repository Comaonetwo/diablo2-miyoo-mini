// SPDX-License-Identifier: GPL-3.0-or-later
// Regression coverage for Act II Horadric Staff (quest 10) and Seven Tombs /
// Duriel (quest 14) quest flags: repeated triggers and reopening / reloading
// midway must not clear valid flags or reopen completed quests.
// Pure quest-rule logic (components/rules/quests.hpp); no MPQ data needed.
#include <span>

#include <quests.hpp>

#include <cstdio>
#include <stdexcept>
#include <string>

namespace rules = d2d::rules;

#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("quests_act2_flags line ") + std::to_string(__LINE__) + ": " #x); } while (0)

using rules::QuestBits;
using rules::quest::bit;
using rules::quest::set;

static QuestBits fresh() { return QuestBits{}; }

int main() try {
    using Staff = rules::HoradricStaffQuest;
    using Tombs = rules::SevenTombsQuest;
    using Items = Staff::Items;

    // --- Horadric Staff: chest parts are granted only while eligible. ---
    {
        auto bits = fresh();
        Staff staff;
        CHECK(staff.chest(Staff::kScrollChest, bits, Items{}) == "tr1");
        set(bits, Staff::kQuest, 3);  // Cain read the scroll
        CHECK(staff.chest(Staff::kScrollChest, bits, Items{}).empty());
        CHECK(staff.chest(Staff::kShaftChest, bits, Items{}) == "msf");
        CHECK(staff.shaft_dropped);
        CHECK(staff.chest(Staff::kShaftChest, bits, Items{.shaft = true}).empty());
        CHECK(staff.chest(Staff::kCubeChest, bits, Items{}) == "box");
        CHECK(staff.cube_dropped);
        CHECK(staff.chest(Staff::kCubeChest, bits, Items{.cube = true}).empty());
        // A completed quest (bit 0) yields no shaft, and the flag stays set.
        set(bits, Staff::kQuest, 0);
        CHECK(staff.chest(Staff::kShaftChest, bits, Items{}).empty());
        CHECK(bit(bits, Staff::kQuest, 0));
        std::puts("PASS 1: staff chests respect shown / carried / done flags");
    }

    // --- Horadric Staff: Cain's lines set the shown bits; repeats are stable. ---
    {
        auto bits = fresh();
        Staff staff;
        CHECK(staff.said(bits, Staff::kCain, 335));  // scroll read, consumed
        CHECK(bit(bits, Staff::kQuest, 3));
        CHECK(!staff.said(bits, Staff::kCain, 336));
        CHECK(bit(bits, Staff::kQuest, 4));
        staff.said(bits, Staff::kCain, 337);
        staff.said(bits, Staff::kCain, 338);
        CHECK(bit(bits, Staff::kQuest, 5) && bit(bits, Staff::kQuest, 6));
        // Wrong NPC changes nothing.
        const auto before = bits;
        CHECK(!staff.said(bits, Staff::kCain + 1, 339));
        CHECK(bits == before);
        // The staff shown (339): reward bit clears, part bits set, idempotent.
        set(bits, Staff::kQuest, 1);
        staff.said(bits, Staff::kCain, 339);
        CHECK(!bit(bits, Staff::kQuest, 1) && staff.rewarded);
        CHECK(bit(bits, Staff::kQuest, 10) && bit(bits, Staff::kQuest, 4) && bit(bits, Staff::kQuest, 6) && bit(bits, Staff::kQuest, 5));
        staff.said(bits, Staff::kCain, 339);
        CHECK(staff.rewarded && bit(bits, Staff::kQuest, 10));
        std::puts("PASS 2: Cain said() is idempotent and NPC-guarded");
    }

    // --- Horadric Staff: join() clears only shown bits for parts not carried. ---
    {
        auto bits = fresh();
        for (const int b : { 4, 5, 6 }) set(bits, Staff::kQuest, b);
        Staff staff;
        staff.join(bits, Items{.shaft = true}, false);
        CHECK(bit(bits, Staff::kQuest, 5));          // shaft carried: kept
        CHECK(!bit(bits, Staff::kQuest, 4));         // amulet lost: cleared
        CHECK(!bit(bits, Staff::kQuest, 6));         // Cube lost: cleared
        // Carrying all three parts clears nothing on rejoin.
        for (const int b : { 4, 5, 6 }) set(bits, Staff::kQuest, b);
        staff.join(bits, Items{.shaft = true, .cube = true, .amulet = true}, false);
        CHECK(bit(bits, Staff::kQuest, 4) && bit(bits, Staff::kQuest, 5) && bit(bits, Staff::kQuest, 6));
        // Closed (bit 15) closes the quest on join, flags untouched.
        set(bits, Staff::kQuest, 15);
        staff.join(bits, Items{}, false);
        CHECK(!staff.open);
        std::puts("PASS 3: staff join() only clears uncarried shown parts");
    }

    // --- Seven Tombs: placing the staff is once-only, lair opens once. ---
    {
        auto bits = fresh();
        Tombs tombs;
        CHECK(tombs.chain());  // state 0 -> 1
        CHECK(tombs.state == 1);
        CHECK(tombs.chain());  // repeat: no advance
        CHECK(tombs.state == 1);
        tombs.staff_in(bits);
        CHECK(bit(bits, Staff::kQuest, 0) && bit(bits, Staff::kQuest, 13));
        CHECK(tombs.staff_placed && tombs.timer_started && tombs.open_in == 1);
        tombs.staff_in(bits);  // repeat: timer not restarted
        CHECK(tombs.open_in == 1 && tombs.staff_placed);
        CHECK(!tombs.tick());  // first tick counts down
        CHECK(tombs.tick());   // way down opens exactly once
        CHECK(tombs.lair_open && !tombs.staff_placed && !tombs.timer_started);
        CHECK(!tombs.tick());  // and never again
        CHECK(tombs.lair_open);
        std::puts("PASS 4: staff_in / tick open the lair exactly once");
    }

    // --- Seven Tombs: join() reloads midway state without clearing progress. ---
    {
        auto bits = fresh();
        set(bits, Staff::kQuest, 0);  // staff placed in an earlier game
        Tombs tombs;
        tombs.join(bits);
        CHECK(tombs.later && tombs.staff_placed);
        CHECK(!bit(bits, Staff::kQuest, 9));  // join always clears quest 10 bit 9
        // Duriel-progress bits restore state on reload.
        auto mid = fresh();
        set(mid, Tombs::kQuest, 2);
        Tombs reloaded;
        reloaded.join(mid);
        CHECK(reloaded.state == 2 && reloaded.log == 1 && reloaded.open);
        reloaded.join(mid);  // repeated reload: same state
        CHECK(reloaded.state == 2 && reloaded.log == 1);
        // Completed / closed quests do not reopen.
        set(mid, Tombs::kQuest, 0);
        Tombs done;
        done.join(mid);
        CHECK(!done.open);
        std::puts("PASS 5: tombs join() restores midway state, never reopens done");
    }

    // --- Seven Tombs: Duriel's death is once-only in effect. ---
    {
        auto bits = fresh();
        Tombs tombs;
        tombs.duriel_died(bits, true);
        CHECK(tombs.state == 3 && tombs.duriel_dead && tombs.tyrael_talks);
        CHECK(bit(bits, Tombs::kQuest, 5) && tombs.log_in == 8);
        tombs.duriel_died(bits, true);  // repeat: no flag churn
        CHECK(tombs.state == 3 && tombs.log_in == 8 && bit(bits, Tombs::kQuest, 5));
        // A kill not by the player grants no bit 5.
        auto other = fresh();
        Tombs by_other;
        by_other.duriel_died(other, false);
        CHECK(!bit(other, Tombs::kQuest, 5) && by_other.duriel_dead);
        // Already progressed (bit 3) grants no bit 5 either.
        auto seen = fresh();
        set(seen, Tombs::kQuest, 3);
        Tombs after_tyrael;
        after_tyrael.duriel_died(seen, true);
        CHECK(!bit(seen, Tombs::kQuest, 5));
        std::puts("PASS 6: duriel_died() sets bit 5 once, only for the killer");
    }

    // --- Seven Tombs: Tyrael / Jerhyn / Meshif talk chain is stable. ---
    {
        auto bits = fresh();
        auto game = fresh();
        Tombs tombs;
        tombs.duriel_died(bits, true);
        auto heard = tombs.said(bits, game, Tombs::kTyrael, Tombs::kTyraelLine, true);
        CHECK(heard.town_portal && heard.act3);
        CHECK(bit(bits, Tombs::kQuest, 13) && bit(bits, Tombs::kQuest, 3));
        const auto before = bits;
        CHECK(!tombs.said(bits, game, Tombs::kTyrael, Tombs::kTyraelLine, true).town_portal);
        CHECK(bits == before);  // second Tyrael line: no flag churn
        // Jerhyn's reward needs bit 3, moves it to bit 4.
        tombs.said(bits, game, Tombs::kJerhyn, Tombs::kReward, false);
        CHECK(bit(bits, Tombs::kQuest, 4) && !bit(bits, Tombs::kQuest, 3));
        // Meshif finishes it; staff presence is reported, bit 0 set once.
        set(bits, Staff::kQuest, 0);
        CHECK(tombs.said(bits, game, Tombs::kMeshif, Tombs::kMeshifLine, false).take_staff);
        CHECK(bit(bits, Tombs::kQuest, 0) && !bit(bits, Tombs::kQuest, 4) && tombs.rewarded);
        CHECK(bit(game, Tombs::kQuest, 13));  // bit 13 set: game flag recorded
        std::puts("PASS 7: Tyrael/Jerhyn/Meshif chain completes once");
    }

    std::puts("PASS: Act II Horadric Staff & Duriel quest flags");
    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL: %s\n", e.what());
    return 1;
}
