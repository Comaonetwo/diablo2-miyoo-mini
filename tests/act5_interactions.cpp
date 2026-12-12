// SPDX-License-Identifier: GPL-3.0-or-later
// Regression coverage for Issue #83 Act V interaction & Talk fixes:
//  1. d2d::rules::quest_name() maps Acts II-V quest Talk messages (not just Act I).
//  2. Arreat Summit Ancients Altar emits ev::Speech when under-leveled, but does
//     NOT emit a movement-locking ev::Speech when spawning the 3 hostile Ancients.
//  3. Evil Urn (OperateFn = 68) is operable and opens cleanly.
//  4. Larzuk sockets identified low-quality (quality==1) items and rejects
//     unidentified items; Anya rejects unidentified items for personalization.
#include <gamedata_load.hpp>
#include <level_ids.hpp>
#include <object_ids.hpp>
#include <quests.hpp>
#include <world.hpp>
#include <algorithm>
#include <cstdio>
#include <stdexcept>
#include <string>

using namespace d2d::game;
namespace rules = d2d::rules;

#define CHECK(cond) do { if (!(cond)) throw std::runtime_error(std::string("CHECK failed: ") + #cond); } while (0)

int main(int argc, char** argv) try {
    if (argc != 2) throw std::runtime_error("usage: d2-act5-interactions-test <game-data-dir>");

    // 1. quest_name() covers Acts I-V non-greet Talk topics.
    CHECK(rules::quest_name(64) == 3714);    // Act I Den of Evil
    CHECK(rules::quest_name(373) == 926);    // Act II Arcane Sanctuary
    CHECK(rules::quest_name(589) == 932);    // Act III Blade of the Old Religion
    CHECK(rules::quest_name(20000) == 938);  // Act IV Terror's End (Tyrael portal)
    CHECK(rules::quest_name(20077) == 22618);// Act V Siege on Harrogath
    CHECK(rules::quest_name(20137) == 22633);// Act V Betrayal of Harrogath (Anya temple)
    CHECK(rules::quest_name(20175) == 22641);// Act V Eve of Destruction
    CHECK(World::operable(rules::operate_fn::kEvilUrn));
    std::puts("PASS: quest_name covers Acts I-V and Evil Urn is operable");

    auto gd = load_game_data(argv[1], {}, 3);
    CHECK(gd.has_value());

    World w(&*gd, -1, -1);
    w.character.header.cls = 0;
    w.character.header.status = 0x20;
    w.character.header.name = "ActFiveHero";
    w.character.stats.values[d2d::d2s::kLevel] = 10;
    w.character.stats.values[d2d::d2s::kMaxLife] = 500 << 8;
    w.character.stats.values[d2d::d2s::kLife] = 500 << 8;
    w.new_game();

    // 2. Ancients Altar: under-leveled emits ev::Speech; eligible spawns Ancients
    //    WITHOUT emitting a movement-locking ev::Speech popup.
    const Level* summit = gd->level(rules::level_ids::kArreatSummit);
    CHECK(summit != nullptr);
    w.arrive(summit, 9.7f, 15.7f, "summit");
    const auto altar = std::ranges::find(summit->npcs, rules::operate_fn::kAncientsAltar, &Npc::operate_fn);
    CHECK(altar != summit->npcs.end());
    const int altar_id = int(altar - summit->npcs.begin());
    auto has_speech = [&] {
        return std::ranges::any_of(w.events, [](const Event& ev) { return std::holds_alternative<ev::Speech>(ev); });
    };
    w.events.clear();
    w.start_ancients(altar_id, 1000);
    CHECK(w.ancients_alive == 0 && has_speech());

    w.character.stats.values[d2d::d2s::kLevel] = 30;
    w.events.clear();
    w.start_ancients(altar_id, 1100);
    CHECK(w.ancients_alive == 7 && !has_speech());
    std::puts("PASS: Ancients Altar emits no gamepad-locking Speech when spawning Ancients");

    // 3. Larzuk socketing & Anya personalization: reject unidentified items,
    //    and allow Larzuk to socket identified low-quality (quality == 1) items.
    const Level* harrogath = gd->level(rules::level_ids::kHarrogath);
    CHECK(harrogath != nullptr && harrogath->start.first >= 0);
    rules::quest::set(w.quests(), rules::kSiegeOnHarrogathQuest, 1);
    rules::quest::set(w.quests(), rules::kPrisonOfIceQuest, 1);
    rules::quest::set(w.quests(), rules::kBetrayalOfHarrogathQuest, 1);
    const auto town_marker = std::ranges::find_if(harrogath->units, [](const auto& unit) {
        return unit.type == rules::unit_type::kObject && unit.id == rules::object_ids::kAnyaTownMarker;
    });
    CHECK(town_marker != harrogath->units.end());
    w.arrive(harrogath, harrogath->start.first, harrogath->start.second, "harrogath-start");
    w.arrive(harrogath, (float(town_marker->x) + .5f) / 5, (float(town_marker->y) + .5f) / 5, "harrogath-anya");
    w.tick({}, 1160, 1120);
    const auto larzuk = std::ranges::find(harrogath->npcs, rules::monster_ids::kLarzuk, &Npc::hc_idx);
    const auto anya = std::ranges::find(harrogath->npcs, rules::monster_ids::kAnya, &Npc::hc_idx);
    CHECK(larzuk != harrogath->npcs.end() && anya != harrogath->npcs.end());
    const int larzuk_idx = int(larzuk - harrogath->npcs.begin());
    const int anya_idx = int(anya - harrogath->npcs.begin());

    d2d::d2s::Item unid_rare{};
    unid_rare.code = "lsd"; // Long Sword
    unid_rare.ilvl = 30;
    unid_rare.quality = 6; // Rare, unidentified
    unid_rare.identified = false;
    w.held = unid_rare;
    w.apply(cmd::Imbue{larzuk_idx}, 1200);
    CHECK(!w.held->socketed && !rules::quest::bit(w.quests(), rules::kSiegeOnHarrogathQuest, 0));
    w.apply(cmd::Imbue{anya_idx}, 1220);
    CHECK(!w.held->personalized && !rules::quest::bit(w.quests(), rules::kBetrayalOfHarrogathQuest, 0));

    d2d::d2s::Item low_sword{};
    low_sword.code = "lsd";
    low_sword.ilvl = 30;
    low_sword.quality = 1; // Low quality (cracked)
    low_sword.identified = true;
    w.held = low_sword;
    w.apply(cmd::Imbue{larzuk_idx}, 1240);
    CHECK(w.held->socketed && w.held->sockets > 0 && rules::quest::bit(w.quests(), rules::kSiegeOnHarrogathQuest, 0));
    w.apply(cmd::Imbue{anya_idx}, 1260);
    CHECK(w.held->personalized && rules::quest::bit(w.quests(), rules::kBetrayalOfHarrogathQuest, 0));
    std::puts("PASS: Larzuk & Anya enforce identified and allow low-quality socketing");

    std::puts("PASS: all Act V interaction & Talk invariants verified");
    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL: %s\n", e.what());
    return 1;
}
