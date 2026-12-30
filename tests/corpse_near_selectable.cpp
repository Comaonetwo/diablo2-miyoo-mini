// SPDX-License-Identifier: GPL-3.0-or-later
// Verify Fight::corpse_near() enforces consumable_corpse() (MonStats2 corpseSel && velocity != 0)
// so Find Item / Corpse Explosion / Poison Explosion / Raise Skeleton / Redemption cannot target
// Act Bosses, quest bosses, Ancients, or immobile structures (catapults, barricades, etc.).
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
    d2d::rules::Rng rng(12345u);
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

    d2d::game::World world(&gd, 10, 10);
    world.fight.game_data = &gd;

    // 1. Unselectable Act Bosses, quest bosses, and immobile structures must NEVER be returned.
    const char* rejected[] = {
        "andariel", "duriel", "mephisto", "diablo", "baalcrab",
        "bloodraven", "radament", "summoner", "izual", "nihlathakboss",
        "smith", "griswold", "hephasto", "ancientbarb1",
        "catapult1", "barricadedoor1", "evilhole1"
    };
    for (const char* id : rejected) {
        world.fight.monsters.clear();
        world.fight.monsters.push_back(make_dead_corpse(gd, id, 10.f, 10.f));
        const int idx = world.fight.corpse_near(10.f, 10.f, false);
        const int ridx = world.fight.corpse_near(10.f, 10.f, true);
        if (idx != -1 || ridx != -1) {
            std::cerr << "FAIL: " << id << " wrongly accepted (idx=" << idx << " ridx=" << ridx << ")\n";
            return 1;
        }
    }

    // 2. Normal selectable corpses must be returned; closer selectable beats closer unselectable.
    const char* accepted[] = { "fallen1", "skeleton1", "councilmember1", "bloodlord1" };
    for (const char* id : accepted) {
        world.fight.monsters.clear();
        world.fight.monsters.push_back(make_dead_corpse(gd, "baalcrab", 10.0f, 10.0f));  // distance 0, unselectable
        world.fight.monsters.push_back(make_dead_corpse(gd, id, 10.8f, 10.0f));        // distance 0.8, selectable
        const int idx = world.fight.corpse_near(10.f, 10.f, false);
        REQ(idx == 1);
    }

    // 3. Used corpse is still rejected.
    world.fight.monsters.clear();
    auto used = make_dead_corpse(gd, "fallen1", 10.f, 10.f);
    used.corpse_used = true;
    world.fight.monsters.push_back(std::move(used));
    REQ(world.fight.corpse_near(10.f, 10.f, false) == -1);

    // 4. Revive-only still rejects non-revivable selectable monsters (e.g. putriddefiler1 is boss_column=1).
    world.fight.monsters.clear();
    world.fight.monsters.push_back(make_dead_corpse(gd, "putriddefiler1", 10.f, 10.f));
    REQ(world.fight.corpse_near(10.f, 10.f, false) == 0);
    REQ(world.fight.corpse_near(10.f, 10.f, true) == -1);

    // 5. Revive-only accepts revivable Fallen corpse.
    world.fight.monsters.clear();
    world.fight.monsters.push_back(make_dead_corpse(gd, "fallen1", 10.f, 10.f));
    REQ(world.fight.corpse_near(10.f, 10.f, true) == 0);

    std::cout << "PASS corpse_near_selectable: 17 unselectable rejected, 4 selectable accepted, used & revive_only intact\n";
    return 0;
}
