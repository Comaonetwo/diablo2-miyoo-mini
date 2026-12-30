// SPDX-License-Identifier: GPL-3.0-or-later
// Verify LoD 1.14d Howl (hit_func == 17) monster-level threshold and alignment guard:
// - Condition is strictly mlvl < clvl + slvl + 1 (Skills.txt calc1 = par1*(lvl-1) is
//   NOT added to the level threshold; previously produced clvl + 3*slvl - 2).
// - Only hostile monsters (align == 0) are terrified; converted (2) / confused (1) allies are skipped.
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

constexpr int kTerror = 77;

bool fire_howl_at(d2d::game::GameData& gd, int howl_id, const d2d::game::GameData::MissileInfo& mi,
                  int clvl, int slvl, int mlvl, int align, d2d::rules::Boss boss = d2d::rules::Boss::none) {
    d2d::game::World world(&gd, 10, 10);
    world.fight.game_data = &gd;
    world.character.stats.values[d2d::d2s::kLevel] = clvl;
    world.fight.character.stats.values[d2d::d2s::kLevel] = clvl;

    const int row = gd.monsters.row("fallen1");
    REQ(row >= 0);
    d2d::rules::Rng rng(42u);
    auto m = d2d::game::make_monster(gd, row, 10.f, 10.f, rng, 0, true);
    m.stats.level = mlvl;
    m.align = align;
    m.boss = boss;
    m.hit_points = std::max(m.stats.hit_points, 100);
    world.fight.monsters.push_back(std::move(m));

    d2d::game::Missile shot{};
    shot.info = &mi;
    shot.friendly = true;
    shot.skill = howl_id;
    shot.level = slvl;
    shot.x = 10.f;
    shot.y = 10.f;
    shot.born = 1000;
    shot.dies = 2000;
    shot.struck = std::make_shared<std::vector<int>>();

    (void)world.fight.skill_missile_hits(shot, 0, 1000);
    return world.fight.monsters[0].curse.skill == kTerror;
}
}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) return 2;
    setenv("D2D_SERIAL_LOADING", "1", 1);
    auto gd_opt = d2d::game::load_game_data(argv[1], std::filesystem::path(argv[1]) / "LODPatch_114d.exe", 3, false);
    REQ(gd_opt.has_value());
    auto& gd = *gd_opt;

    const auto it = gd.skills.by_name.find("Howl");
    REQ(it != gd.skills.by_name.end());
    const int howl_id = it->second;
    const auto* howl = gd.skills.get(howl_id);
    REQ(howl != nullptr);

    const d2d::game::GameData::MissileInfo* howl_mi = nullptr;
    for (const auto& [name, info] : gd.missiles) {
        if (info.hit_func == 17) {
            howl_mi = &info;
            break;
        }
    }
    REQ(howl_mi != nullptr);

    // clvl=1, slvl=10 -> threshold is clvl + slvl + 1 = 12 (old bug gave 1 + 18 + 10 = 29!)
    REQ(fire_howl_at(gd, howl_id, *howl_mi, 1, 10, 11, 0) == true);
    REQ(fire_howl_at(gd, howl_id, *howl_mi, 1, 10, 12, 0) == false);
    REQ(fire_howl_at(gd, howl_id, *howl_mi, 1, 10, 25, 0) == false);

    // clvl=20, slvl=1 -> threshold is 22
    REQ(fire_howl_at(gd, howl_id, *howl_mi, 20, 1, 21, 0) == true);
    REQ(fire_howl_at(gd, howl_id, *howl_mi, 20, 1, 22, 0) == false);

    // clvl=50, slvl=20 -> threshold is 71 (old bug gave 50 + 38 + 20 = 108!)
    REQ(fire_howl_at(gd, howl_id, *howl_mi, 50, 20, 70, 0) == true);
    REQ(fire_howl_at(gd, howl_id, *howl_mi, 50, 20, 71, 0) == false);
    REQ(fire_howl_at(gd, howl_id, *howl_mi, 50, 20, 85, 0) == false);

    // Alignment guards: confused/attracted (1) and converted (2) allies must NOT be terrified
    REQ(fire_howl_at(gd, howl_id, *howl_mi, 50, 20, 1, 1) == false);
    REQ(fire_howl_at(gd, howl_id, *howl_mi, 50, 20, 1, 2) == false);

    // Unique boss must NOT be terrified (swaps_ai)
    REQ(fire_howl_at(gd, howl_id, *howl_mi, 50, 20, 1, 0, d2d::rules::Boss::unique) == false);

    std::cout << "PASS howl_level_and_align: threshold=clvl+slvl+1, align==0 guard, unique immune\n";
    return 0;
}
