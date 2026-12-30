// SPDX-License-Identifier: GPL-3.0-or-later
// Regression coverage for Issue #83 Act V quest softlocks and rewards:
//  1. Tyrael's Harrogath portal (kLastPortal) respawns in Pandemonium Fortress
//     after save/reload when Expansion Terror's End bit 9 is already set.
//  2. Q2 (Rescue on Mount Arreat): destroying a prisondoor from >14 cells away
//     before prison.spawned turns true still opens the pen and spawns barbarians.
//  3. Q3 (Prison of Ice): Malah replaces a lost/dropped Scroll of Resistance
//     ("tr2") whenever Anya is rescued and the scroll has not yet been read.
//  4. Act V NPC quest alert (!) indicators match quest state without heap churn.
#include <gamedata_load.hpp>
#include <level_ids.hpp>
#include <object_ids.hpp>
#include <quests.hpp>
#include <quests_act4.hpp>
#include <world.hpp>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <vector>

using namespace d2d::game;
namespace rules = d2d::rules;

#define CHECK(cond) do { if (!(cond)) throw std::runtime_error(std::string("CHECK failed: ") + #cond); } while (0)

int main(int argc, char** argv) try {
    if (argc != 2) throw std::runtime_error("usage: d2-act5-quest-fixes-test <game-data-dir>");
    auto gd = load_game_data(argv[1], {}, 3);
    CHECK(gd.has_value());

    World w(&*gd, -1, -1);
    w.character.header.cls = 0;
    w.character.header.status = 0x20; // Expansion
    w.character.header.name = "ActFiveTest";
    w.character.stats.values[d2d::d2s::kLevel] = 40;
    w.character.stats.values[d2d::d2s::kMaxLife] = 500 << 8;
    w.character.stats.values[d2d::d2s::kLife] = 500 << 8;
    w.new_game();

    // 1. Pandemonium Fortress save/reload after talking to Tyrael (bit 9 set):
    //    kLastPortal must respawn and transition to Harrogath.
    const Level* fortress = gd->level(rules::level_ids::kPandemoniumFortress);
    CHECK(fortress != nullptr && fortress->start.first >= 0);
    rules::quest::set(w.quests(), rules::TerrorQuest::kQuest, 0);
    rules::quest::set(w.quests(), rules::TerrorQuest::kQuest, 9);
    w.arrive(fortress, fortress->start.first, fortress->start.second, "reload");
    // Simulate new_game() truncating dynamic npcs (deleting kLastPortal).
    w.new_game();
    w.arrive(fortress, fortress->start.first, fortress->start.second, "reload");
    w.tick({}, 100, 60);
    const auto portal_it = std::ranges::find(w.level->npcs, rules::object_ids::kLastPortal, &Npc::object_id);
    CHECK(portal_it != w.level->npcs.end());
    const int portal_idx = int(portal_it - w.level->npcs.begin());
    CHECK(w.act4_operate(portal_idx, 200));
    CHECK(w.level->id == rules::level_ids::kHarrogath);
    std::puts("PASS: Tyrael kLastPortal respawns on reload and opens Harrogath");

    // 2. Act V NPC alert (!) checks in Harrogath.
    CHECK(w.act5_alert(rules::monster_ids::kLarzuk));
    CHECK(w.act5_alert(rules::monster_ids::kQualKehk));
    CHECK(!w.act5_alert(rules::monster_ids::kMalah));
    CHECK(!w.act5_alert(rules::monster_ids::kAnya));

    // 3. Q3 (Prison of Ice): Malah replaces lost Scroll of Resistance ("tr2")
    //    even after kResistanceScrollGiven and quest bit 0 were set, until read.
    rules::quest::set(w.quests(), rules::kPrisonOfIceQuest, 1);
    rules::quest::set(w.quests(), rules::kPrisonOfIceQuest, 13);
    rules::quest::set(w.quests(), rules::kPrisonOfIceQuest, rules::kAnyaItemGiven);
    CHECK(w.act5_alert(rules::monster_ids::kMalah));
    w.act5_said(rules::monster_ids::kMalah, 20132 /* kMalahScroll */, 0, 0);
    CHECK(rules::quest::bit(w.quests(), rules::kPrisonOfIceQuest, rules::kResistanceScrollGiven));
    CHECK(rules::quest::bit(w.quests(), rules::kPrisonOfIceQuest, 0));
    // Simulate scroll dropped/lost before reading (remove any "tr2" from inventory).
    std::erase_if(w.character.items, [](const d2d::d2s::Item& it) { return it.code == "tr2"; });
    CHECK(!w.carries("tr2"));
    std::vector<rules::QuestMsg> msgs;
    w.act5_talk(msgs, rules::monster_ids::kMalah);
    CHECK(!msgs.empty());
    CHECK(w.act5_alert(rules::monster_ids::kMalah));
    // Re-issue "tr2" and read it; Malah must then stop offering it.
    w.act5_said(rules::monster_ids::kMalah, 20132, 0, 0);
    auto tr2 = std::ranges::find(w.character.items, std::string{"tr2"}, &d2d::d2s::Item::code);
    CHECK(tr2 != w.character.items.end());
    w.tick({cmd::UseItem{tr2->id}}, 300, 260);
    CHECK(rules::quest::bit(w.quests(), rules::kPrisonOfIceQuest, rules::kResistanceScrollRead));
    msgs.clear();
    w.act5_talk(msgs, rules::monster_ids::kMalah);
    CHECK(msgs.empty());
    CHECK(!w.act5_alert(rules::monster_ids::kMalah));
    std::puts("PASS: Malah replaces lost Scroll of Resistance until read");

    // 4. Q2 (Rescue on Mount Arreat): ranged prisondoor kill from >14 cells away
    //    before prison.spawned turns true must still open the pen and spawn allies.
    const Level* frigid = gd->level(rules::level_ids::kFrigidHighlands);
    CHECK(frigid != nullptr);
    const auto [fx, fy] = frigid->nearest_free(10.f, 10.f);
    w.arrive(frigid, fx, fy, "frigid");
    CHECK(w.locate_barbarian_prisons());
    const auto far_it = std::ranges::find_if(w.barbarian_prisons, [&](const World::BarbarianPrison& p) {
        return !p.spawned && std::hypot(p.x - w.player.x, p.y - w.player.y) > 14.f;
    });
    CHECK(far_it != w.barbarian_prisons.end());
    const std::size_t idx = std::size_t(far_it - w.barbarian_prisons.begin());
    const int door_type = gd->monsters.row("prisondoor");
    CHECK(door_type >= 0);
    Fight::Kill kill{};
    kill.type = door_type;
    kill.x = w.barbarian_prisons[idx].x + 1.5f;
    kill.y = w.barbarian_prisons[idx].y;
    w.act5_kill(kill, 1000);
    CHECK(w.barbarian_prisons[idx].opened_at == 1000);
    w.rescue_barbarians(1100);
    CHECK(w.barbarian_prisons[idx].spawned);
    CHECK(rules::quest::bit(w.quests(), rules::kRescueBarbariansQuest, 2));
    std::puts("PASS: Q2 ranged prisondoor kill (>14 cells) opens pen and spawns barbarians");

    // 5. Act V Q35-Q40 completed quest log strings distinguish this game (3726)
    //    from a previous game (3728), matching Acts I-IV.
    for (int q = rules::kFirstAct5Quest; q <= rules::kEveOfDestructionQuest; ++q) {
        d2d::rules::QuestBits bits{};
        rules::quest::set(bits, q, 0);
        const auto prev = rules::quest_text(bits, q, {});
        CHECK(prev.string == 3728 && prev.shown == 0 && !prev.marks);
        rules::quest::set(bits, q, 13);
        const auto current = rules::quest_text(bits, q, {});
        CHECK(current.string == 3726 && current.shown == 0 && !current.marks);
    }
    std::puts("PASS: Act V Q35-Q40 completion text distinguishes current game (3726) vs previous game (3728)");

    // 6. Q38 (Betrayal of Harrogath): after Nihlathak is defeated (bit 1),
    //    Anya offers her personalize reward speech (20148) once and sets bit 4.
    const Level* harrogath = gd->level(rules::level_ids::kHarrogath);
    CHECK(harrogath != nullptr);
    w.arrive(harrogath, harrogath->start.first, harrogath->start.second, "harrogath-q38");
    rules::quest::set(w.quests(), rules::kBetrayalOfHarrogathQuest, 0, false);
    rules::quest::set(w.quests(), rules::kBetrayalOfHarrogathQuest, 1, true);
    rules::quest::set(w.quests(), rules::kBetrayalOfHarrogathQuest, 4, false);
    rules::quest::set(w.quests(), rules::kBetrayalOfHarrogathQuest, 13, true);
    CHECK(w.act5_alert(rules::monster_ids::kAnya));
    msgs.clear();
    w.act5_talk(msgs, rules::monster_ids::kAnya);
    CHECK(std::ranges::any_of(msgs, [](const rules::QuestMsg& m) { return m.string == 20148 && m.greet; }));
    w.act5_said(rules::monster_ids::kAnya, 20148, harrogath->start.first, harrogath->start.second);
    CHECK(rules::quest::bit(w.quests(), rules::kBetrayalOfHarrogathQuest, 4));
    CHECK(!rules::quest::bit(w.quests(), rules::kBetrayalOfHarrogathQuest, 0));
    msgs.clear();
    w.act5_talk(msgs, rules::monster_ids::kAnya);
    CHECK(!std::ranges::any_of(msgs, [](const rules::QuestMsg& m) { return m.string == 20148; }));
    std::puts("PASS: Anya offers Q38 reward speech (20148) once and marks bit 4");

    std::puts("PASS: all Act V quest softlock & reward invariants verified");
    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL: %s\n", e.what());
    return 1;
}
