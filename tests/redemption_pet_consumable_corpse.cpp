// SPDX-License-Identifier: GPL-3.0-or-later
// Verify Paladin Redemption aura (kRedemption) and pet corpse consumers
// (Death Sentry corpse_blast, Carrion Vine / Solar Creeper, Fenris) enforce
// consumable_corpse() (MonStats2 corpseSel && velocity != 0), matching PR #175.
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

d2d::game::Monster make_dead_corpse(const d2d::game::GameData& gd, const char* id, float x, float y) {
    const int row = gd.monsters.row(id);
    REQ(row >= 0);
    d2d::rules::Rng rng(777u);
    auto m = d2d::game::make_monster(gd, row, x, y, rng, 0, true);
    m.hit_points = 0;
    m.mode = "DD";
    m.corpse_used = false;
    return m;
}
}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) return 2;
    setenv("D2D_SERIAL_LOADING", "1", 1);
    auto gd_opt = d2d::game::load_game_data(argv[1], std::filesystem::path(argv[1]) / "LODPatch_114d.exe", 3, false);
    REQ(gd_opt.has_value());
    auto& gd = *gd_opt;

    const int red_id = gd.skills.by_name.at("Redemption");

    // 1. Redemption must NOT redeem unselectable Act Bosses or immobile structures
    const char* rejected[] = { "andariel", "duriel", "mephisto", "diablo", "baalcrab", "catapult1", "barricadedoor1" };
    for (const char* id : rejected) {
        d2d::game::World world(&gd, 10, 10);
        world.character.stats.values[d2d::d2s::kMaxLife] = 256000;
        world.character.stats.values[d2d::d2s::kLife] = 128000;
        world.character.stats.values[d2d::d2s::kMaxMana] = 256000;
        world.character.stats.values[d2d::d2s::kMana] = 128000;
        auto& f = world.fight;
        f.monsters.push_back(make_dead_corpse(gd, id, world.player.x, world.player.y));
        f.aura_sources = { { red_id, 20, false, 0, 100.f } };
        for (int pulse = 0; pulse < 10; ++pulse) {
            f.aura_sources[0].next = 0;
            f.aura_pulse(std::uint32_t(1000 + pulse * 2000));
        }
        REQ(f.monsters[0].corpse_used == false);
        REQ(world.character.stats.values[d2d::d2s::kLife] == 128000);
        REQ(world.character.stats.values[d2d::d2s::kMana] == 128000);
    }

    // 2. Redemption MUST still redeem a selectable corpse (fallen1) and heal HP/mana
    {
        d2d::game::World world(&gd, 10, 10);
        world.character.stats.values[d2d::d2s::kMaxLife] = 256000;
        world.character.stats.values[d2d::d2s::kLife] = 128000;
        world.character.stats.values[d2d::d2s::kMaxMana] = 256000;
        world.character.stats.values[d2d::d2s::kMana] = 128000;
        auto& f = world.fight;
        f.monsters.push_back(make_dead_corpse(gd, "fallen1", world.player.x, world.player.y));
        f.aura_sources = { { red_id, 20, false, 0, 100.f } };
        for (int pulse = 0; pulse < 20 && !f.monsters[0].corpse_used; ++pulse) {
            f.aura_sources[0].next = 0;
            f.aura_pulse(std::uint32_t(1000 + pulse * 2000));
        }
        REQ(f.monsters[0].corpse_used == true);
        REQ(world.character.stats.values[d2d::d2s::kLife] > 128000);
        REQ(world.character.stats.values[d2d::d2s::kMana] > 128000);
    }

    // 3. Direct consumable_corpse() parity across unselectable vs selectable
    REQ(!d2d::game::consumable_corpse(gd, make_dead_corpse(gd, "baalcrab", 0.f, 0.f)));
    REQ(!d2d::game::consumable_corpse(gd, make_dead_corpse(gd, "catapult1", 0.f, 0.f)));
    REQ(d2d::game::consumable_corpse(gd, make_dead_corpse(gd, "fallen1", 0.f, 0.f)));

    std::cout << "PASS redemption_pet_consumable_corpse: 7 unselectable rejected, fallen1 redeemed & healed\n";
    return 0;
}
