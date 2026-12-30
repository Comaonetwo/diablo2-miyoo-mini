// SPDX-License-Identifier: GPL-3.0-or-later
// Verify:
// 1. Potion of Life (xyz) immediately updates character.panel.max_life (+20).
// 2. Scroll of Resistance (tr2) immediately updates character.panel resistances (+10 all).
// 3. cube_portal(kCowPortal) reads character.header.expansion() (quest 40 for LoD, 26 for Classic),
//    not a potentially stale character.expansion mirror bool.
#include <character_store.hpp>
#include <gamedata_load.hpp>
#include <level_ids.hpp>
#include <quests.hpp>
#include <quests_act3.hpp>
#include <world.hpp>

#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>

using namespace d2d::game;
using namespace d2d::d2s;
namespace rules = d2d::rules;

#define CHECK(x) do { if (!(x)) throw std::runtime_error("quest_reward_panel_refresh line " + std::to_string(__LINE__) + ": " #x); } while (0)

int main(int argc, char** argv) try {
    if (argc < 2) return 2;
    const std::filesystem::path data_dir(argv[1]);
    setenv("D2D_SERIAL_LOADING", "1", 1);
    auto gd_opt = load_game_data(argv[1], data_dir / "LODPatch_114d.exe", 3, false);
    CHECK(gd_opt.has_value());
    auto& gd = *gd_opt;

    const Level* rogue = gd.level(rules::level_ids::kRogueEncampment);
    CHECK(rogue && rogue->start.first >= 0);

    World w(&gd, -1, -1);
    rules::Rng rng{77};
    auto nc = new_character(gd, 0, "PanelTest", false, true, rng);
    w.character.header = nc.header;
    w.character.stats = nc.stats;
    w.character.items = nc.items;
    w.character.expansion = false; // intentionally stale vs header.expansion() == true
    w.character.panel = panel_stats(gd, w.character.header, w.character.items, w.character.stats);
    w.new_game();
    w.arrive(rogue, rogue->start.first, rogue->start.second, "test");

    // 1. Potion of Life (xyz) updates panel max_life immediately
    const std::int64_t life_before = w.character.stats.values[kMaxLife];
    Item xyz; xyz.id = 9001; xyz.code = rules::GoldenBirdQuest::kPotion; xyz.location = item_location::kStored;
    w.character.items.push_back(xyz);
    rules::quest::set(w.quests(), rules::GoldenBirdQuest::kQuest, 0);
    rules::quest::set(w.quests(), rules::GoldenBirdQuest::kQuest, 5);
    w.apply(cmd::UseItem{9001}, 100);
    CHECK(w.character.stats.values[kMaxLife] == life_before + (std::int64_t(rules::GoldenBirdQuest::kLifeBonus) << 8));

    // 2. Scroll of Resistance (tr2) updates all 4 panel resistances immediately (+10)
    const auto res_before = w.character.panel.res;
    Item tr2; tr2.id = 9002; tr2.code = "tr2"; tr2.location = item_location::kStored;
    w.character.items.push_back(tr2);
    rules::quest::set(w.quests(), rules::kPrisonOfIceQuest, rules::kPrisonOfIceFound);
    rules::quest::set(w.quests(), rules::kPrisonOfIceQuest, rules::kResistanceScrollGiven);
    w.apply(cmd::UseItem{9002}, 200);
    for (int i = 0; i < 4; ++i)
        CHECK(w.character.panel.res[std::size_t(i)] == res_before[std::size_t(i)] + 10);

    // 3. cube_portal uses header.expansion() (quest 40 for LoD, NOT classic quest 26)
    w.character.header.quests[0][26 * 2] = 1; // Diablo defeated (classic final quest)
    w.character.header.quests[0][40 * 2] = 0; // Baal NOT defeated (LoD final quest)
    CHECK(!w.cube_portal(rules::cube_out::kCowPortal, 300));
    w.character.header.quests[0][40 * 2] = 1; // Baal defeated
    CHECK(w.cube_portal(rules::cube_out::kCowPortal, 400));

    std::cout << "PASS: quest-reward-panel-refresh (xyz +20 max_life, tr2 +10 all res, cube_portal header.expansion())\n";
    return 0;
} catch (const std::exception& e) {
    std::cerr << "FAIL: " << e.what() << "\n";
    return 1;
}
