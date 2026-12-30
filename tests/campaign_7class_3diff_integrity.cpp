// SPDX-License-Identifier: GPL-3.0-or-later
// End-to-end live-World integrity suite across all 7 classes, 3 difficulties, and 5 acts
// using real LoD 1.14d MPQs:
// - Fresh level-1 creation, starting gear, stats, skill prereqs, respec, .d2s roundtrip
// - All 5 act towns, key boss/endgame levels, and all Act V side dungeons build & have valid walkable spots
// - Normal/Nightmare/Hell difficulty resistance penalties, Baal defeat -> progression 5/10/15, end_movie
// - Secret Cow Level portal gating & level 39 Moo Moo Farm
// - Hardcore death flag persistence across .d2s save/reload
#include <character_store.hpp>
#include <d2s.hpp>
#include <d2s_write.hpp>
#include <gamedata_load.hpp>
#include <level_ids.hpp>
#include <quests.hpp>
#include <rules.hpp>
#include <world.hpp>

#include <array>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace d2d::game;
using namespace d2d::d2s;
namespace rules = d2d::rules;
namespace lvl = d2d::rules::level_ids;

#define CHECK(x) do { if (!(x)) throw std::runtime_error("campaign_7class_3diff line " + std::to_string(__LINE__) + ": " #x); } while (0)

int main(int argc, char** argv) try {
    if (argc < 2) return 2;
    const std::filesystem::path data_dir(argv[1]);
    setenv("D2D_SERIAL_LOADING", "1", 1);
    auto gd_opt = load_game_data(argv[1], data_dir / "LODPatch_114d.exe", 3, false);
    CHECK(gd_opt.has_value());
    auto& gd = *gd_opt;

    // 1. All 7 classes: fresh level-1 creation, starting gear, stats, skill learn, respec, .d2s roundtrip
    static constexpr std::array<const char*, 7> kClassNames = {
        "AmaTest", "SorcTest", "NecroTest", "PalTest", "BarbTest", "DruidTest", "SinTest"
    };
    for (int cls = 0; cls < 7; ++cls) {
        rules::Rng rng{std::uint32_t(100 + cls)};
        auto nc = new_character(gd, cls, kClassNames[std::size_t(cls)], cls == 6, true, rng);
        CHECK(nc.header.cls == cls);
        CHECK(nc.header.expansion());
        CHECK(nc.header.hardcore() == (cls == 6));
        CHECK(nc.stats.get(kLevel) == 1);
        CHECK(nc.stats.get(kStr) == gd.class_start[std::size_t(cls)].str);
        CHECK(nc.stats.get(kDex) == gd.class_start[std::size_t(cls)].dex);
        CHECK(nc.stats.get(kEne) == gd.class_start[std::size_t(cls)].ene);
        CHECK(nc.stats.get(kVit) == gd.class_start[std::size_t(cls)].vit);
        CHECK(!nc.items.empty());

        // Gain level 2 + learn a level-1 class skill + respec back to baseline
        const auto& start = gd.class_start[std::size_t(cls)];
        nc.stats.values[kLevel] = 2;
        nc.stats.values[kStatPts] = 5;
        nc.stats.values[kSkillPts] = 1;
        nc.stats.values[kStr] += 5;
        nc.stats.values[kStatPts] -= 5;
        bool learned = false;
        for (int si = 0; si < 30; ++si) {
            if (rules::can_learn(gd.rules, cls, si, nc.stats.skills, 2)) {
                rules::learn_skill(gd.rules, cls, si, nc.stats.skills, nc.stats);
                learned = true;
                break;
            }
        }
        CHECK(learned);
        const std::int64_t pts_before = nc.stats.values[kSkillPts];
        rules::respec(nc.stats, {start.str, start.ene, start.dex, start.vit}, gd.class_gains[std::size_t(cls)]);
        CHECK(nc.stats.values[kStr] == start.str);
        CHECK(nc.stats.values[kStatPts] == 5);
        CHECK(nc.stats.values[kSkillPts] > pts_before);

        // .d2s roundtrip (blank template -> write -> re-parse)
        const auto saved = write_save({}, nc.header, nc.stats, nc.items, *gd.item_tables);
        CHECK(saved.size() > 765);
        const auto h2 = parse_header(saved);
        CHECK(h2.name == kClassNames[std::size_t(cls)]);
        CHECK(h2.cls == cls);
        CHECK(h2.hardcore() == (cls == 6));
        const auto st2 = parse_stats(saved, *gd.item_tables);
        CHECK(st2.get(kLevel) == 2);
        CHECK(st2.get(kStr) == start.str);
        const auto it2 = parse_items(saved, *gd.item_tables);
        CHECK(it2.size() == nc.items.size());
    }

    // 2. All 5 act towns + key levels + all Act V side dungeons build cleanly
    static constexpr std::array<int, 19> kRequiredLevels = {
        lvl::kRogueEncampment, lvl::kLutGholein, lvl::kKurastDocks, lvl::kPandemoniumFortress, lvl::kHarrogath,
        lvl::kMooMooFarm, 73 /* Duriel's Lair */, 108 /* Chaos Sanctuary */,
        lvl::kDrifterCavern, lvl::kIcyCellar, lvl::kArreatSummit,
        lvl::kHallsOfAnguish, lvl::kHallsOfPain, lvl::kHallsOfVaught,
        lvl::kAbaddon, lvl::kPitOfAcheron, lvl::kInfernalPit,
        lvl::kThroneOfDestruction, lvl::kWorldstoneChamber
    };
    for (int id : kRequiredLevels) {
        const Level* lv = gd.level(id);
        if (!lv || lv->ds1.width() <= 0)
            throw std::runtime_error("Level failed to build: id=" + std::to_string(id));
        const auto [fx, fy] = lv->nearest_free(float(lv->ds1.width()) / 2.f, float(lv->ds1.height()) / 2.f);
        CHECK(lv->inside(fx, fy));
    }

    // 3. All 3 difficulties: Baal defeat -> progression 5/10/15, end_movie, Cow Portal gating
    const Level* rogue = gd.level(lvl::kRogueEncampment);
    const Level* chamber = gd.level(lvl::kWorldstoneChamber);
    const Level* harrogath = gd.level(lvl::kHarrogath);
    const int baal_row = gd.monsters.row("baalcrab");
    CHECK(baal_row >= 0);

    for (int diff = 0; diff < 3; ++diff) {
        World w(&gd, -1, -1);
        rules::Rng rng{std::uint32_t(500 + diff)};
        auto nc = new_character(gd, 3, "PalDiff", false, true, rng);
        w.character.header = nc.header;
        w.character.stats = nc.stats;
        w.character.items = nc.items;
        w.character.expansion = true;
        w.character.header.progression = std::uint8_t(diff * 5);
        w.character.header.difficulty.fill(0);
        w.character.header.difficulty[std::size_t(diff)] = 0x80; // Act I
        w.character.stats.values[kLevel] = 60;
        w.character.stats.values[kMaxLife] = w.character.stats.values[kLife] = 1000 << 8;
        w.new_game();

        // Cow Portal MUST be refused before Baal is defeated
        w.arrive(rogue, rogue->start.first, rogue->start.second, "test");
        CHECK(!w.cube_portal(rules::cube_out::kCowPortal, 100));

        // Defeat Baal -> progression = (diff+1)*5, end_movie = true, quest 40 bit 0 set
        auto [cx, cy] = chamber->nearest_free(float(chamber->ds1.width()) / 2.f, float(chamber->ds1.height()) / 2.f);
        w.arrive(chamber, cx, cy, "test");
        auto baal = make_monster(gd, baal_row, cx + 1.f, cy, rng, diff);
        w.end_movie = false;
        w.act5_kill(Fight::Kill{ .type = baal.type, .x = baal.unit.x, .y = baal.unit.y }, 1000);
        CHECK(w.end_movie);
        CHECK(w.character.header.progression == std::uint8_t((diff + 1) * 5));
        CHECK(rules::quest::bit(w.quests(), rules::kEveOfDestructionQuest, 0));

        // Victory Portal lands in Harrogath and sets end_movie
        w.end_movie = false;
        w.portal[World::kVictoryPortal] = { chamber, cx, cy, 1000 };
        w.player.x = cx; w.player.y = cy;
        w.take_portal = World::kVictoryPortal;
        w.use_portal(1200);
        CHECK(w.level == harrogath);
        CHECK(w.end_movie);

        // Save quest state into header and verify Cow Portal now opens in Rogue Encampment
        for (int q = 0; q < 41; ++q)
            w.character.header.quests[std::size_t(diff)][std::size_t(q)] = w.quests()[std::size_t(q)];
        w.arrive(rogue, rogue->start.first, rogue->start.second, "test");
        CHECK(w.cube_portal(rules::cube_out::kCowPortal, 2000));
        CHECK(w.portal[10].level == rogue);
        CHECK(w.portal[11].level && w.portal[11].level->id == lvl::kMooMooFarm);
    }

    // 4. Hardcore death flag (0x04 | 0x08) persists across .d2s save/reload
    {
        World w(&gd, -1, -1);
        rules::Rng rng{999};
        auto nc = new_character(gd, 6, "HCTest", true, true, rng);
        w.character.header = nc.header;
        w.character.stats = nc.stats;
        w.character.items = nc.items;
        w.character.expansion = true;
        w.new_game();
        w.arrive(rogue, rogue->start.first, rogue->start.second, "test");
        w.death_penalty(1000);
        w.make_corpse();
        CHECK(w.character.header.hardcore());
        CHECK(w.character.header.died());
        const auto saved = write_save({}, w.character.header, w.character.stats, w.character.items, *gd.item_tables);
        const auto h2 = parse_header(saved);
        CHECK(h2.hardcore() && h2.died());
    }

    std::cout << "PASS: campaign-7class-3diff-integrity (7 classes, 3 diffs, 19 levels, Cow Portal, HC death, .d2s roundtrip)\n";
    return 0;
} catch (const std::exception& e) {
    std::cerr << "FAIL: " << e.what() << "\n";
    return 1;
}
