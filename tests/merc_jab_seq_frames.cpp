// SPDX-License-Identifier: GPL-3.0-or-later
// Verify Act II mercenary Jab (seq_act2guardjab, 14 frames) uses merc_seq->size() * ms_per_frame
// scaled by 100 / merc_animation_rate() for mode_until, instead of being overwritten with GUA1HTH's
// 16-frame length_ms() every tick (which wasted 2 dead frames per Jab cycle and ignored IAS on start).
#include <ai.hpp>
#include <fight.hpp>
#include <gamedata.hpp>
#include <gamedata_load.hpp>
#include <world.hpp>

#include <cstdlib>
#include <filesystem>
#include <iostream>

namespace {
void require(bool cond, const char* expr, int line) {
    if (!cond) {
        std::cerr << "FAIL line " << line << ": " << expr << "\n";
        std::exit(1);
    }
}
#define REQ(x) require((x), #x, __LINE__)
}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) return 2;
    setenv("D2D_SERIAL_LOADING", "1", 1);
    auto gd_opt = d2d::game::load_game_data(argv[1], std::filesystem::path(argv[1]) / "LODPatch_114d.exe", 3, false);
    REQ(gd_opt.has_value());
    auto& gd = *gd_opt;

    const auto seq_it = gd.mon_seqs.find("seq_act2guardjab");
    REQ(seq_it != gd.mon_seqs.end());
    REQ(seq_it->second.size() == 14);
    const int jab_id = gd.skills.by_name.at("Jab");

    const auto run_case = [&](int ias_bonus, int chill_ms, const char* label) {
        d2d::game::World world(&gd, 10, 10);
        auto& f = world.fight;
        world.character.header.merc_type = 7;  // Act II Desert Mercenary
        world.character.header.merc_seed = 4242;
        world.character.header.merc_dead = false;
        world.character.merc_items.clear();
        if (ias_bonus > 0) {
            d2d::d2s::Item wep{};
            wep.code = "spe";
            wep.location = d2d::d2s::item_location::kEquipped;
            wep.slot = d2d::d2s::body_location::kRightArm;
            wep.durability = 20;
            wep.max_durability = 20;
            wep.props.push_back({ d2d::d2s::kFasterAttackRate, 0, ias_bonus });
            world.character.merc_items.push_back(std::move(wep));
        }

        world.spawn_merc();
        REQ(world.merc.has_value());
        REQ(world.merc_npc != nullptr);
        world.merc->unit.x = 10.f;
        world.merc->unit.y = 10.f;
        world.merc->mode = "A1";
        world.merc->unit.mode_ms = 1000;
        world.merc->hit_points = 500;
        if (chill_ms > 0) world.merc->chill_until = 1000 + std::uint32_t(chill_ms);
        f.merc_skill = jab_id;
        f.merc_skill_level = 1;
        f.merc_seq = &seq_it->second;
        f.merc_seq_done = 0;

        // Place a tanky monster in melee reach
        d2d::rules::Rng rng(7u);
        auto foe = d2d::game::make_monster(gd, gd.monsters.row("fallen1"), 10.8f, 10.f, rng, 0, true);
        foe.hit_points = 10000;
        foe.stats.hit_points = 10000;
        f.monsters.clear();
        f.monsters.push_back(std::move(foe));
        f.merc_target = 0;

        const auto timing = gd.npc_timing(*world.merc_npc, "A1");
        const int rate = f.merc_animation_rate();
        const std::uint32_t expected_seq_len = std::uint32_t(seq_it->second.size()) * timing.ms_per_frame() * 100 / std::max(rate, 1);
        const std::uint32_t wrong_a1_len = timing.length_ms() * 100 / std::max(rate, 1);
        REQ(expected_seq_len < wrong_a1_len);

        d2d::game::Crowd crowd;
        f.merc_turn(1000, 0.04f, crowd, false);
        std::cout << label << ": rate=" << rate << " expected_seq_len=" << expected_seq_len
                  << " wrong_a1_len=" << wrong_a1_len
                  << " got_len=" << (world.merc->mode_until - 1000) << "\n";
        REQ(world.merc->mode_until == 1000 + expected_seq_len);
    };

    run_case(0, 0, "bare");
    run_case(45, 0, "ias45");
    run_case(0, 5000, "chilled");

    std::cout << "PASS merc_jab_seq_frames: 14-frame seq preserved & scaled by merc_animation_rate()\n";
    return 0;
}
