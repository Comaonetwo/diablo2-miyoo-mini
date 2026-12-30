// SPDX-License-Identifier: GPL-3.0-or-later
// End-to-end scripted verification on real LoD 1.14d MPQs:
// 1. Held cursor item on death is saved as kStored with slot=0 and returned to inventory.
// 2. Throne of Destruction spawns all 5 Baal waves (61..65 + wave 2 cold mages),
//    then opens the Worldstone Chamber portal (kThronePortal).
// 3. Defeating Baal in Worldstone Chamber completes Eve of Destruction, advances
//    progression across Normal -> Nightmare -> Hell, spawns Tyrael, and opens
//    the Victory Portal after Tyrael's farewell message (with .d2s roundtrip).
#include <d2s_write.hpp>
#include <gamedata_load.hpp>
#include <level_ids.hpp>
#include <monsters.hpp>
#include <quests.hpp>
#include <world.hpp>

#include <algorithm>
#include <cstdio>
#include <stdexcept>
#include <string>

using namespace d2d::game;
namespace rules = d2d::rules;

#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("baal_waves_finale line ") + std::to_string(__LINE__) + ": " #x); } while (0)

static void init_hero(World& w, int difficulty) {
    w.character.header.cls = 0; // Amazon
    w.character.header.status = 0x20; // Expansion
    w.character.header.name = "BaalTester";
    w.character.header.progression = std::uint8_t(difficulty * 5);
    w.character.header.difficulty.fill(0);
    w.character.header.difficulty[std::size_t(difficulty)] = 0x84; // active in Act V
    w.character.stats.values[d2d::d2s::kLevel] = 60;
    w.character.stats.values[d2d::d2s::kMaxLife] = 1000 << 8;
    w.character.stats.values[d2d::d2s::kLife] = 1000 << 8;
    w.new_game();
}

int main(int argc, char** argv) try {
    if (argc != 2) return 1;
    setenv("D2D_SERIAL_LOADING", "1", 1);
    auto gd = load_game_data(argv[1], std::filesystem::path(argv[1]) / "LODPatch_114d.exe", 3, false);
    CHECK(gd.has_value());

    // 1. Held cursor item on death: kStored, slot=0, safely recovered into inventory.
    {
        World w(&*gd, -1, -1);
        init_hero(w, 0);
        const Level* town = gd->level(rules::level_ids::kHarrogath);
        CHECK(town && town->start.first >= 0);
        w.arrive(town, town->start.first, town->start.second, "test");
        d2d::d2s::Item ring;
        ring.code = "rin";
        ring.location = d2d::d2s::item_location::kEquipped;
        ring.slot = d2d::d2s::body_location::kRightRing; // stale slot before picked up
        w.held = ring;
        w.make_corpse();
        CHECK(!w.held.has_value());
        CHECK(!w.corpses.empty());
        CHECK(w.corpses.back().items.size() == 1);
        CHECK(w.corpses.back().items[0].location == d2d::d2s::item_location::kStored);
        CHECK(w.corpses.back().items[0].slot == 0);
        w.take_corpse_items(w.corpses.size() - 1, 1000);
        CHECK(std::ranges::any_of(w.character.items, [](const d2d::d2s::Item& it) {
            return it.code == "rin" && it.location == d2d::d2s::item_location::kStored
                && it.panel == d2d::d2s::item_panel::kInventory;
        }));
        std::puts("  OK: held cursor item on death -> kStored slot=0 -> restored to inventory");
    }

    // 2. Throne of Destruction: trigger and clear all 5 Baal waves -> kThronePortal opens.
    {
        World w(&*gd, -1, -1);
        init_hero(w, 0);
        const Level* throne = gd->level(rules::level_ids::kThroneOfDestruction);
        CHECK(throne != nullptr);
        const auto chair = std::ranges::find_if(throne->units, [](const auto& u) { return u.type == 1 && u.id == 543; });
        CHECK(chair != throne->units.end());
        const float wave_x = (float(chair->x) + .5f) / 5.f;
        const float wave_y = (float(chair->y + 13) + .5f) / 5.f;
        w.arrive(throne, wave_x, wave_y, "test");
        std::uint32_t ts = 1000;
        const int cold_mage_row = gd->monsters.row("skmage_cold3");
        bool saw_cold_mages = false;
        int waves_seen = 0;
        for (int step = 0; step < 60 && !w.portal[World::kThronePortal].level; ++step) {
            ts += 2000;
            w.tick({}, ts, 500);
            if (int(w.throne.next_wave) > waves_seen) {
                waves_seen = int(w.throne.next_wave);
                if (waves_seen == 2 && std::ranges::any_of(w.fight.monsters, [&](const Monster& m) {
                        return m.alive() && m.type == cold_mage_row;
                    }))
                    saw_cold_mages = true;
                ts += 2000;
                w.tick({}, ts, 500);
            }
            for (auto& m : w.fight.monsters)
                if (m.alive() && m.killable && !m.act5_ally && m.npc.hc_idx != 543)
                    m.hit_points = 0;
        }
        CHECK(waves_seen == 5);
        CHECK(saw_cold_mages);
        CHECK(w.portal[World::kThronePortal].level == throne);
        std::puts("  OK: Throne spawned all 5 waves (incl. wave 2 skmage_cold3) and opened Worldstone portal");
    }

    // 3. Worldstone Chamber: defeat Baal across Normal (0), Nightmare (1), Hell (2) + Tyrael portal + .d2s roundtrip.
    for (int diff = 0; diff < 3; ++diff) {
        World w(&*gd, -1, -1);
        init_hero(w, diff);
        const Level* chamber = gd->level(rules::level_ids::kWorldstoneChamber);
        CHECK(chamber != nullptr && chamber->start.first >= 0);
        w.arrive(chamber, chamber->start.first, chamber->start.second, "test");
        const int baal_row = gd->monsters.row("baalcrab");
        CHECK(baal_row >= 0);
        Fight::Kill k;
        k.type = baal_row;
        k.x = chamber->start.first;
        k.y = chamber->start.second;
        w.act5_kill(k, 5000);
        CHECK(w.throne.defeated);
        CHECK(rules::quest::bit(w.quests(), rules::kEveOfDestructionQuest, 0));
        const int expected_prog = (diff + 1) * 5;
        CHECK(w.character.header.progression == expected_prog);
        const auto tyrael = std::ranges::find(w.level->npcs, rules::monster_ids::kTyraelWorldstone, &Npc::hc_idx);
        CHECK(tyrael != w.level->npcs.end());
        w.act5_said(rules::monster_ids::kTyraelWorldstone, 20175, tyrael->x, tyrael->y);
        CHECK(w.portal[World::kVictoryPortal].level == chamber);

        // Save/reload roundtrip via d2s bytes preserves progression and Eve of Destruction completion.
        const auto bytes = d2d::d2s::write_save({}, w.character.header, w.character.stats, w.character.items, *gd->item_tables);
        const auto parsed = d2d::d2s::parse_header(bytes);
        CHECK(parsed.progression == expected_prog);
        CHECK(rules::quest::bit(parsed.quests[std::size_t(diff)], rules::kEveOfDestructionQuest, 0));
        std::printf("  OK: diff=%d Baal defeated -> progression=%d, Tyrael Victory Portal, .d2s roundtrip intact\n",
                    diff, expected_prog);
    }

    std::puts("PASS: held cursor corpse safety + full Baal 5-wave finale & difficulty progression");
    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL: %s\n", e.what());
    return 1;
}
