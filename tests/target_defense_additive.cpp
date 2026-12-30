// SPDX-License-Identifier: GPL-3.0-or-later
// Verify LoD 1.14d target defense modifier stacking in Fight::target_of():
// - Flat defense reductions (Inner Sight, stat 31) apply FIRST (floored at 0).
// - All % defense modifiers (Battle Cry / Cloak of Shadows / Conviction, stat 171)
//   sum ADDITIVELY rather than multiplying sequentially, then floor at 0.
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

    const int bc_id = gd.skills.by_name.at("Battle Cry");
    const int conv_id = gd.skills.by_name.at("Conviction");
    const int is_id = gd.skills.by_name.at("Inner Sight");

    d2d::game::World world(&gd, 10, 10);
    world.character.stats.values[d2d::d2s::kLife] = world.character.stats.values[d2d::d2s::kMaxLife] = 256000;
    auto& f = world.fight;
    f.world_now = 1000;

    d2d::rules::Rng rng(99u);
    auto m = d2d::game::make_monster(gd, gd.monsters.row("fallen1"), world.player.x, world.player.y, rng, 0, true);
    m.stats.armor_class = 1000;
    f.monsters.push_back(std::move(m));

    // 1. Battle Cry (lvl 1 -> -50% def) + Conviction (lvl 10 -> -80% def)
    // Additive: 1000 * (100 - 50 - 80) / 100 = 0 (old sequential bug gave 1000 * 0.5 * 0.2 = 100!)
    f.monsters[0].curse = { bc_id, 1, 5000 };
    f.aura_sources = { { conv_id, 10, false, 0, 100.f } };
    const auto t_bc_conv = f.target_of(0);
    std::cout << "bc1+conv10: def=" << t_bc_conv.armor_class << " (expected 0)\n";
    REQ(t_bc_conv.armor_class == 0);

    // 2. Battle Cry (lvl 1) + Conviction (lvl 1): additive sum of % reductions
    f.monsters[0].curse = { -1, 0, 0 };
    f.aura_sources = { { conv_id, 1, false, 0, 100.f } };
    const int only_conv1 = f.target_of(0).armor_class;
    const int conv1_pct = (only_conv1 - 1000) / 10;
    f.monsters[0].curse = { bc_id, 1, 5000 };
    f.aura_sources.clear();
    const int only_bc1 = f.target_of(0).armor_class;
    const int bc1_pct = (only_bc1 - 1000) / 10;
    f.aura_sources = { { conv_id, 1, false, 0, 100.f } };
    const int expected_add = std::max(1000 * (100 + bc1_pct + conv1_pct) / 100, 0);
    const int got_add = f.target_of(0).armor_class;
    std::cout << "bc1(" << bc1_pct << "%)+conv1(" << conv1_pct << "%): got=" << got_add << " expected=" << expected_add << "\n";
    REQ(got_add == expected_add);

    // 3. Inner Sight (flat) in cry slot + Conviction (%) in aura slot: flat applies FIRST, then %
    f.monsters[0].curse = { -1, 0, 0 };
    f.monsters[0].cry = { is_id, 1, 5000 };
    f.aura_sources.clear();
    const int after_is = f.target_of(0).armor_class;
    REQ(after_is < 1000 && after_is > 0);
    f.aura_sources = { { conv_id, 1, false, 0, 100.f } };
    const int expected_is_conv = std::max(after_is * (100 + conv1_pct) / 100, 0);
    const int got_is_conv = f.target_of(0).armor_class;
    std::cout << "is1(after=" << after_is << ")+conv1(" << conv1_pct << "%): got=" << got_is_conv << " expected=" << expected_is_conv << "\n";
    REQ(got_is_conv == expected_is_conv);

    // 4. Inner Sight exceeding base defense floors at 0
    f.monsters[0].stats.armor_class = 10;
    REQ(f.target_of(0).armor_class == 0);

    std::cout << "PASS target_defense_additive: flat-first, additive %, floored at 0\n";
    return 0;
}
