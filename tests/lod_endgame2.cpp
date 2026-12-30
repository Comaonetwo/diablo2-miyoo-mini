// SPDX-License-Identifier: GPL-3.0-or-later
// Verify LoD endgame2.dc6 (800x600 4x3 grid) and Baal victory progression / end_movie trigger.
#include <dc6.hpp>
#include <gamedata_load.hpp>
#include <level_ids.hpp>
#include <mpq.hpp>
#include <quests.hpp>
#include <world.hpp>

#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>

using namespace d2d::game;
namespace rules = d2d::rules;

#define CHECK(x) do { if (!(x)) throw std::runtime_error("lod_endgame2 line " + std::to_string(__LINE__) + ": " #x); } while (0)

int main(int argc, char** argv) try {
    if (argc < 2) return 2;
    const std::filesystem::path data_dir(argv[1]);

    // 1. Verify authentic LoD endgame2.dc6 (4x3 grid = 800x600) and palette in MPQs
    d2d::mpq::Stack mpqs;
    mpqs.push(data_dir / "d2exp.mpq");
    mpqs.push(data_dir / "d2data.mpq");
    CHECK(mpqs.contains(R"(data\global\ui\menu\endgame2.dc6)"));
    CHECK(mpqs.contains(R"(data\global\palette\endgame2\pal.dat)"));
    const auto lod_bytes = mpqs.read(R"(data\global\ui\menu\endgame2.dc6)");
    const auto lod_pal = mpqs.read(R"(data\global\palette\endgame2\pal.dat)");
    CHECK(!lod_bytes.empty());
    CHECK(lod_pal.size() == 768);
    d2d::dc6::Sprite lod_bg(lod_bytes);
    CHECK(lod_bg.directions() == 1 && lod_bg.frames_per_direction() == 12);
    unsigned w_row0 = 0, w_row1 = 0, w_row2 = 0, h_col0 = 0;
    for (unsigned col = 0; col < 4; ++col) {
        w_row0 += lod_bg.frame(0, col).width;
        w_row1 += lod_bg.frame(0, 4 + col).width;
        w_row2 += lod_bg.frame(0, 8 + col).width;
    }
    for (unsigned row = 0; row < 3; ++row) h_col0 += lod_bg.frame(0, row * 4).height;
    CHECK(w_row0 == 800 && w_row1 == 800 && w_row2 == 800 && h_col0 == 600);

    // Classic endgame.dc6 remains intact (8 frames, 640x480)
    d2d::dc6::Sprite cls_bg(mpqs.read(R"(data\global\ui\menu\endgame.dc6)"));
    CHECK(cls_bg.frames_per_direction() == 8);

    // 2. Verify Baal kill sets end_movie=true & progression=5/10/15, and kVictoryPortal sets end_movie=true
    setenv("D2D_SERIAL_LOADING", "1", 1);
    auto gd_opt = load_game_data(argv[1], data_dir / "LODPatch_114d.exe", 3, false);
    CHECK(gd_opt.has_value());
    auto& gd = *gd_opt;

    const Level* chamber = gd.level(rules::level_ids::kWorldstoneChamber);
    const Level* harrogath = gd.level(rules::level_ids::kHarrogath);
    CHECK(chamber && chamber->ds1.width() > 0);
    CHECK(harrogath && harrogath->start.first >= 0);

    for (int diff = 0; diff < 3; ++diff) {
        World w(&gd, -1, -1);
        w.character.header.cls = 0;
        w.character.header.status = 0x20; // Expansion
        w.character.header.name = "EndgameTest";
        w.character.header.progression = std::uint8_t(diff * 5);
        w.character.header.difficulty.fill(0);
        w.character.header.difficulty[std::size_t(diff)] = 0x84;
        w.character.stats.values[d2d::d2s::kLevel] = 60;
        w.character.stats.values[d2d::d2s::kMaxLife] = 1000 << 8;
        w.character.stats.values[d2d::d2s::kLife] = 1000 << 8;
        w.new_game();

        auto [cx, cy] = chamber->nearest_free(float(chamber->ds1.width()) / 2, float(chamber->ds1.height()) / 2);
        w.arrive(chamber, cx, cy, "test");
        w.end_movie = false;

        const int baal_row = gd.monsters.row("baalcrab");
        CHECK(baal_row >= 0);
        d2d::rules::Rng rng{42};
        auto baal = make_monster(gd, baal_row, cx + 1.f, cy, rng, diff);
        w.act5_kill(Fight::Kill{ .type = baal.type, .x = baal.unit.x, .y = baal.unit.y }, 1000);
        CHECK(w.end_movie);
        CHECK(w.character.header.progression == std::uint8_t((diff + 1) * 5));
        CHECK(rules::quest::bit(w.quests(), rules::kEveOfDestructionQuest, 0));

        // Even after clearing end_movie, taking kVictoryPortal sets end_movie=true and lands in Harrogath
        w.end_movie = false;
        w.portal[World::kVictoryPortal] = { chamber, cx, cy, 1000 };
        w.player.x = cx; w.player.y = cy;
        w.take_portal = World::kVictoryPortal;
        w.use_portal(1200);
        CHECK(w.end_movie);
        CHECK(w.level == harrogath);
    }

    std::cout << "PASS: lod-endgame2 (endgame2.dc6 12f 800x600, pal=768B, Baal diff 0/1/2 prog=5/10/15, kVictoryPortal end_movie)\n";
    return 0;
} catch (const std::exception& e) {
    std::cerr << "FAIL: " << e.what() << "\n";
    return 1;
}
