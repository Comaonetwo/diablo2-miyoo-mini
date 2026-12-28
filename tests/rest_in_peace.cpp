// SPDX-License-Identifier: GPL-3.0-or-later
#include <world.hpp>
#include <gamedata_load.hpp>
#include <cstdio>
#include <stdexcept>
using namespace d2d::game; using namespace d2d::d2s;
#define CHECK(x) do{if(!(x))throw std::runtime_error("rest in peace line "+std::to_string(__LINE__)+": " #x);}while(0)

int main(int argc, char** argv) try {
    if (argc < 2) return 1;
    setenv("D2D_SERIAL_LOADING", "1", 1);
    auto data = load_game_data(argv[1], std::filesystem::path(argv[1]) / "LODPatch_114d.exe", 3, false);
    CHECK(data); auto& d = *data;
    World w(&d, -1, -1);
    auto& f = w.fight; auto& c = w.character;
    c.character_class = kBarbarian;
    c.stats.values[kLevel] = 1;
    c.stats.values[kLife] = c.stats.values[kMaxLife] = 256000;
    c.stats.values[kMana] = c.stats.values[kMaxMana] = 256000;
    c.stats.values[kExp] = 0;
    // Ring with {108, 0, 1} (item_restinpeace).
    Item ring; ring.code = "rin"; ring.slot = body_location::kLeftRing;
    ring.location = item_location::kEquipped; ring.identified = true; ring.quality = 2;
    ring.props = {{kRestInPeace, 0, 1}};
    c.items = {ring};
    f.update_fighters(1000);
    CHECK(f.psum[kRestInPeace] > 0);

    auto make_fallen = [&]() {
        auto m = make_monster(d, d.monsters.row("fallen1"), 21, 20, f.rng, 0);
        m.id = 501; m.hit_points = 0; m.mode = "DD"; m.corpse_used = false;
        m.stats.exp = 100; m.stats.level = 1;
        return m;
    };
    auto dead_corpse = [&](const Monster& m) {
        CHECK(!m.alive() && m.mode == "DD");
        return consumable_corpse(d, m);
    };

    // Player kill (damage_actor == 0): corpse consumed, XP + kill still recorded.
    const auto exp_before = c.stats.values[kExp];
    const auto kills_before = f.kills.size();
    f.damage_actor = 0;
    f.monsters = {make_fallen()};
    f.killed(0, 2000, true);
    CHECK(f.monsters[0].corpse_used);
    CHECK(!dead_corpse(f.monsters[0]));
    CHECK(c.stats.values[kExp] > exp_before);
    CHECK(f.kills.size() == kills_before + 1);

    // Mercenary kill (damage_actor == 1): no inheritance.
    f.damage_actor = 1;
    f.monsters = {make_fallen()};
    f.killed(0, 3000, true);
    CHECK(!f.monsters[0].corpse_used);
    CHECK(dead_corpse(f.monsters[0]));

    // Pet kill (damage_actor == 2): no inheritance.
    f.damage_actor = 2;
    f.monsters = {make_fallen()};
    f.killed(0, 4000, true);
    CHECK(!f.monsters[0].corpse_used);
    CHECK(dead_corpse(f.monsters[0]));

    // Player kill without stat 108: corpse remains consumable.
    f.psum[kRestInPeace] = 0;
    f.damage_actor = 0;
    f.monsters = {make_fallen()};
    f.killed(0, 5000, true);
    CHECK(!f.monsters[0].corpse_used);
    CHECK(dead_corpse(f.monsters[0]));

    std::puts("PASS Rest in Peace (108): player kill consumes corpse but still awards XP/kill; merc/pet kills and no-stat player kill leave it consumable");
    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL: %s\n", e.what());
    return 1;
}
