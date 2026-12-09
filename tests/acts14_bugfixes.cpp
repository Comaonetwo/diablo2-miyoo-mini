// SPDX-License-Identifier: GPL-3.0-or-later
// Regression coverage for Issue #81 Acts I-IV quest & timer bugs:
//  1. Act III Q3 (Blade of the Old Religion): Asheara grants a free Iron Wolf
//     even if Hire was never opened first, and never overwrites an existing merc.
//  2. Act III Q3 gidbinn_timer does not spawn the Fetish boss pack in town
//     (Kurast Docks) if the player leaves Flayer Jungle before it fires.
//  3. Act IV Q1 izual_ghost_at spawns Izual's ghost in Plains of Despair
//     rather than Pandemonium Fortress if the player leaves before it fires.
#include <gamedata_load.hpp>
#include <level_ids.hpp>
#include <quests_act3.hpp>
#include <quests_act4.hpp>
#include <world.hpp>
#include <algorithm>
#include <cstdio>
#include <stdexcept>
#include <string>

using namespace d2d::game;
namespace rules = d2d::rules;

#define CHECK(cond) do { if (!(cond)) throw std::runtime_error(std::string("CHECK failed: ") + #cond); } while (0)

int main(int argc, char** argv) try {
    if (argc != 2) throw std::runtime_error("usage: d2-acts14-bugfixes-test <game-data-dir>");
    auto gd = load_game_data(argv[1], {}, 3);
    CHECK(gd.has_value());

    World w(&*gd, -1, -1);
    w.character.header.cls = 0;
    w.character.header.status = 0x20;
    w.character.header.name = "ActsOneFour";
    w.character.stats.values[d2d::d2s::kLevel] = 25;
    w.character.stats.values[d2d::d2s::kMaxLife] = 400 << 8;
    w.character.stats.values[d2d::d2s::kLife] = 400 << 8;
    w.new_game();

    // 1a. Asheara free Iron Wolf works even when hire_lists[2] was never populated.
    const Level* docks = gd->level(rules::level_ids::kKurastDocks);
    CHECK(docks != nullptr && docks->start.first >= 0);
    w.arrive(docks, docks->start.first, docks->start.second, "docks");
    CHECK(w.hire_lists[2].empty());
    CHECK(w.character.header.merc_seed == 0);
    rules::quest::set(w.quests(), rules::BladeQuest::kQuest, 6);
    w.act3_said(rules::BladeQuest::kAsheara, rules::BladeQuest::kAshearaMerc);
    CHECK(w.character.header.merc_seed != 0);
    CHECK(w.merc.has_value());
    std::puts("PASS: Asheara grants free Iron Wolf without prior Hire menu visit");

    // 1b. Asheara does not overwrite an existing mercenary.
    const std::uint32_t existing_seed = 0x12345678u;
    const std::uint16_t existing_type = 7; // Act II Desert Mercenary
    w.character.header.merc_seed = existing_seed;
    w.character.header.merc_type = existing_type;
    rules::quest::set(w.quests(), rules::BladeQuest::kQuest, 7, false);
    w.act3_said(rules::BladeQuest::kAsheara, rules::BladeQuest::kAshearaMerc);
    CHECK(w.character.header.merc_seed == existing_seed);
    CHECK(w.character.header.merc_type == existing_type);
    std::puts("PASS: Asheara preserves existing mercenary instead of overwriting");

    // 2. gidbinn_timer must not fire in Kurast Docks after leaving Flayer Jungle.
    w.blade.spawned = false;
    w.gidbinn_altar = 0;
    w.gidbinn_timer = 1000;
    w.player.x = docks->npcs[0].x;
    w.player.y = docks->npcs[0].y;
    const std::size_t monsters_before = w.fight.monsters.size();
    w.act3_update(2000);
    CHECK(!w.blade.spawned);
    CHECK(w.fight.monsters.size() == monsters_before);
    std::puts("PASS: gidbinn_timer does not spawn Fetish pack in Kurast Docks");

    // 3. izual_ghost_at must spawn Izual's ghost in Plains of Despair, not Pandemonium Fortress.
    const Level* fortress = gd->level(rules::level_ids::kPandemoniumFortress);
    const Level* plains = gd->level(rules::level_ids::kPlainsOfDespair);
    CHECK(fortress != nullptr && plains != nullptr);
    w.arrive(fortress, fortress->start.first, fortress->start.second, "fortress");
    const std::size_t fortress_npcs_before = fortress->npcs.size();
    const std::size_t plains_npcs_before = plains->npcs.size();
    w.izual.killed(w.quests(), 20.f, 20.f);
    w.izual_ghost_at = 3000;
    w.act4_update(4000);
    CHECK(fortress->npcs.size() == fortress_npcs_before);
    CHECK(plains->npcs.size() == plains_npcs_before + 1);
    CHECK(plains->npcs.back().hc_idx == rules::IzualQuest::kGhost);
    std::puts("PASS: Izual's ghost spawns in Plains of Despair, not Pandemonium Fortress");

    std::puts("PASS: all Acts I-IV quest & timer bugfix invariants verified");
    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL: %s\n", e.what());
    return 1;
}
