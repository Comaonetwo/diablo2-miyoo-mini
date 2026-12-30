// SPDX-License-Identifier: GPL-3.0-or-later
#include <gamedata_load.hpp>
#include <world.hpp>

#include <cstdio>
#include <stdexcept>
#include <string>

using namespace d2d::game;
using namespace d2d::d2s;
namespace rules = d2d::rules;

#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("merc_xp line ") + std::to_string(__LINE__) + ": " #x); } while (0)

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

    rules::Rng rng{ 321 };
    auto made = new_character(d, kPaladin, "MercOwner", false, true, rng);
    Character c;
    c.name = made.header.name; c.header = made.header; c.character_class = kPaladin;
    c.stats = made.stats; c.items = made.items;
    c.stats.values[kLevel] = 10;
    c.stats.values[kGold] = 100000;

    // Hire a real Act I Rogue mercenary via normal hire list.
    Level area = make_open_level(2);
    World w(&d, -1, -1);
    w.character = c;
    w.arrive(&area, 20.f, 20.f, "merc-xp");
    auto& entries = w.hire_list(0);
    CHECK(!entries.empty());
    const auto offers = w.hire_offers(0);
    CHECK(!offers.empty());
    CHECK(rules::hire(offers.front(), w.character.header, w.character.stats));
    w.spawn_merc();
    CHECK(w.fight.merc && w.fight.merc->alive());

    const int start_lvl = w.fight.merc_st.level;
    const std::uint32_t start_exp = w.character.header.merc_exp;
    const int zombie_row = d.monsters.row("zombie1");
    CHECK(zombie_row >= 0);

    // 1. Player kill gives merc 1/3 XP share.
    {
        auto m = make_monster(d, zombie_row, 21.f, 20.f, rng, 0);
        m.stats.level = start_lvl;
        m.stats.exp = 300;
        w.fight.monsters = { m };
        w.fight.damage_actor = 0;
        w.fight.killed(0, 1000, true);
        CHECK(w.character.header.merc_exp - start_exp == 100);
        std::puts("PASS 1: Player kill grants mercenary 1/3 XP share");
    }

    // 2. Merc kill gives merc 100% XP share.
    {
        const std::uint32_t before = w.character.header.merc_exp;
        auto m = make_monster(d, zombie_row, 21.f, 20.f, rng, 0);
        m.stats.level = start_lvl;
        m.stats.exp = 300;
        w.fight.monsters = { m };
        w.fight.damage_actor = 1;
        w.fight.killed(0, 1040, true);
        CHECK(w.character.header.merc_exp - before == 300);
        std::puts("PASS 2: Mercenary kill grants mercenary 100% XP");
    }

    // 3. Merc levels up, gains HP, refills HP, and caps strictly at player level.
    {
        w.fight.merc->hit_points = 1;
        auto m = make_monster(d, zombie_row, 21.f, 20.f, rng, 0);
        m.stats.level = start_lvl;
        m.stats.exp = 5000000; // levels player up to 30
        w.fight.monsters = { m };
        w.fight.damage_actor = 1;
        w.fight.killed(0, 1080, true);
        const int player_lvl = int(w.character.stats.get(kLevel));
        CHECK(player_lvl > 10);
        CHECK(w.fight.merc_st.level == player_lvl); // capped strictly at player level
        CHECK(w.fight.merc_st.level > start_lvl);
        CHECK(w.fight.merc->hit_points == w.fight.merc_max_life());
        const std::uint32_t capped_exp = w.character.header.merc_exp;

        // Additional kills while at player level (player doesn't level up) award 0 XP.
        auto m2 = make_monster(d, zombie_row, 21.f, 20.f, rng, 0);
        m2.stats.level = player_lvl;
        m2.stats.exp = 1000;
        w.fight.monsters = { m2 };
        w.fight.killed(0, 1120, true);
        CHECK(w.character.header.merc_exp == capped_exp);

        // Direct rule check: level 99 player still caps mercenary at level 98.
        Header h = w.character.header;
        rules::merc_gain_exp(d.rules, h, 99, 0x7fffffffLL);
        CHECK(rules::merc_stats(d.rules, h.merc_type, h.merc_exp).level == 98);
        std::puts("PASS 3: Mercenary levels up, refills HP, caps at player level and max 98");
    }

    // 4. Dead mercenary gains 0 XP.
    {
        const std::uint32_t before = w.character.header.merc_exp;
        w.character.stats.values[kLevel] = 20;
        w.character.header.merc_dead = true;
        auto m = make_monster(d, zombie_row, 21.f, 20.f, rng, 0);
        m.stats.level = 10;
        m.stats.exp = 1000;
        w.fight.monsters = { m };
        w.fight.killed(0, 1160, true);
        CHECK(w.character.header.merc_exp == before);
        std::puts("PASS 4: Dead mercenary gains 0 XP");
    }

    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL: %s\n", e.what());
    return 1;
}
