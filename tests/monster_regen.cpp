// SPDX-License-Identifier: GPL-3.0-or-later
#include <gamedata_load.hpp>
#include <world.hpp>

#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <string>

using namespace d2d::game;
using namespace d2d::d2s;
namespace rules = d2d::rules;

#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("monster_regen line ") + std::to_string(__LINE__) + ": " #x); } while (0)

static Level make_open_level(int id = 2) {
    Level area;
    area.id = id;
    area.ds1 = d2d::ds1::Map(48, 48, 0, 1);
    area.walk.assign(240 * 240, 0);
    return area;
}

int main(int argc, char** argv) try {
    if (argc < 2) return 1;
    setenv("D2D_SERIAL_LOADING", "1", 1);
    auto data = load_game_data(argv[1], std::filesystem::path(argv[1]) / "LODPatch_114d.exe", 3, false);
    CHECK(data);
    auto& d = *data;

    // 1. Real 1.14d MonStats.txt DamageRegen loaded accurately.
    const int zombie_row = d.monsters.row("zombie1");
    const int baal_row = d.monsters.row("baalcrab");
    CHECK(zombie_row >= 0 && baal_row >= 0);
    CHECK(d.monsters.types[std::size_t(zombie_row)].damage_regen == 2);
    CHECK(d.monsters.types[std::size_t(baal_row)].damage_regen == 0);
    std::puts("PASS 1: MonStats.txt DamageRegen loaded (zombie1=2, baalcrab=0)");

    rules::Rng rng{ 404 };
    auto made = new_character(d, kBarbarian, "PmhHero", false, true, rng);
    Character c;
    c.name = made.header.name; c.header = made.header; c.character_class = kBarbarian;
    c.stats = made.stats; c.items = made.items;
    c.stats.values[kLevel] = 50;

    Level area = make_open_level(2);
    World w(&d, -1, -1);
    w.character = c;
    w.arrive(&area, 20.f, 20.f, "regen-test");

    // 2. Injured zombie regenerates at 2/4096 max HP per 40ms frame (~1.22%/sec).
    {
        auto z = make_monster(d, zombie_row, 21.f, 20.f, rng, 0);
        z.stats.hit_points = 4096;
        z.hit_points = 2000;
        w.fight.monsters = { z };
        for (std::uint32_t t = 1040; t <= 5000; t += 40) // 100 frames (4s) -> +200 HP
            w.fight.monster_dots(t, 0.04f);
        CHECK(w.fight.monsters[0].hit_points >= 2199 && w.fight.monsters[0].hit_points <= 2200);
        std::puts("PASS 2: Monster regenerates at DamageRegen/4096 max HP per 25Hz frame");
    }

    // 3. Active Poison halts natural regeneration until it expires.
    {
        auto z = make_monster(d, zombie_row, 21.f, 20.f, rng, 0);
        z.stats.hit_points = 4096;
        z.hit_points = 2000;
        z.poison_rate = 0.001; // 1 HP/sec
        z.poison_until = 5000; // active 4s
        w.fight.monsters = { z };
        for (std::uint32_t t = 1040; t <= 5000; t += 40)
            w.fight.monster_dots(t, 0.04f);
        CHECK(w.fight.monsters[0].hit_points <= 2000);
        // Once poison expires, natural regeneration resumes!
        const int after_poison = w.fight.monsters[0].hit_points;
        for (std::uint32_t t = 5040; t <= 9000; t += 40)
            w.fight.monster_dots(t, 0.04f);
        CHECK(w.fight.monsters[0].hit_points > after_poison);
        std::puts("PASS 3: Poison blocks natural regeneration and regen resumes after expiry");
    }

    // 4. Active Open Wounds halts natural regeneration.
    {
        auto z = make_monster(d, zombie_row, 21.f, 20.f, rng, 0);
        z.stats.hit_points = 4096;
        z.hit_points = 2000;
        z.bleed_rate = 0.001;
        z.bleed_until = 5000;
        w.fight.monsters = { z };
        for (std::uint32_t t = 1040; t <= 5000; t += 40)
            w.fight.monster_dots(t, 0.04f);
        CHECK(w.fight.monsters[0].hit_points <= 2000);
        std::puts("PASS 4: Open Wounds blocks natural regeneration");
    }

    // 5. Prevent Monster Heal applies ONLY from player hits (not merc/pet) and lasts 80 min.
    {
        auto z = make_monster(d, zombie_row, 21.f, 20.f, rng, 0);
        z.stats.hit_points = 4096;
        z.hit_points = 2000;
        w.fight.monsters = { z };

        rules::Blow pmh_blow;
        pmh_blow.hit = true;
        pmh_blow.phys = 1;
        pmh_blow.damage = 1;
        pmh_blow.prevent_heal = true;

        // Mercenary hit must NOT apply PMH.
        w.fight.damage_actor = 1;
        w.fight.land(0, pmh_blow, false, 1000);
        CHECK(!w.fight.monsters[0].prevent_heal);
        for (std::uint32_t t = 1040; t <= 3000; t += 40)
            w.fight.monster_dots(t, 0.04f);
        CHECK(w.fight.monsters[0].hit_points > 2000);

        // Player hit applies PMH for 120,000 frames (4,800,000 ms).
        const int before_pmh = w.fight.monsters[0].hit_points;
        w.fight.damage_actor = 0;
        w.fight.land(0, pmh_blow, true, 3000);
        CHECK(w.fight.monsters[0].prevent_heal);
        CHECK(w.fight.monsters[0].prevent_heal_until == 3000u + 120000u * 40u);
        for (std::uint32_t t = 3040; t <= 7000; t += 40)
            w.fight.monster_dots(t, 0.04f);
        CHECK(w.fight.monsters[0].hit_points == before_pmh - 1);

        // Verify item stat 117 maps into Fighter::prevent_heal and Blow::prevent_heal.
        rules::StatSum sum{};
        sum[kPreventHeal] = 1;
        d2d::d2s::Stats st; st.values[kLevel] = 50;
        const auto fighter = rules::make_fighter(d.rules, nullptr, nullptr, sum, {}, st, d.class_gains[0], 0, {});
        CHECK(fighter.prevent_heal);
        rules::Target t; t.level = 1; t.armor_class = 0;
        const auto b = rules::player_blow(fighter, t, 50, rng);
        CHECK(b.hit ? b.prevent_heal : !b.prevent_heal);
        std::puts("PASS 5: Prevent Monster Heal works on player hits only, blocks regen, maps stat 117");
    }

    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL: %s\n", e.what());
    return 1;
}
