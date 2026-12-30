// SPDX-License-Identifier: GPL-3.0-or-later
// Verify authentic LoD 1.14d death status persistence (.d2s byte 0x24 bit 0x08):
// - Hardcore death sets header.status |= 0x08, persists across .d2s roundtrip,
//   leaves exp/gold untouched, and blocks World::respawn().
// - Softcore death also sets bit 0x08 while applying XP/gold penalty and allowing respawn.
#include <d2s.hpp>
#include <d2s_write.hpp>
#include <gamedata_load.hpp>
#include <world.hpp>

#include <cstdio>
#include <stdexcept>
#include <string>

using namespace d2d::game;
using namespace d2d::d2s;
namespace rules = d2d::rules;

#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("hardcore_death line ") + std::to_string(__LINE__) + ": " #x); } while (0)

int main(int argc, char** argv) try {
    if (argc != 2) return 1;
    setenv("D2D_SERIAL_LOADING", "1", 1);
    auto gd = load_game_data(argv[1], std::filesystem::path(argv[1]) / "LODPatch_114d.exe", 3, false);
    CHECK(gd.has_value());

    // 1. Hardcore character death
    {
        rules::Rng rng{31};
        auto made = new_character(*gd, kBarbarian, "IronBarb", true, true, rng);
        CHECK(made.header.hardcore() && !made.header.died());

        World w(&*gd, -1, -1);
        w.character.header = made.header;
        w.character.stats = made.stats;
        w.character.character_class = kBarbarian;
        w.character.name = made.header.name;
        w.new_game();
        w.character.stats.values[kLevel] = 10;
        w.character.stats.values[kExp] = 50000;
        w.character.stats.values[kGold] = 10000;
        w.character.stats.values[kLife] = 0;
        w.fight.pmode = kModeDT;

        w.death_penalty(1000);
        CHECK(w.character.header.hardcore());
        CHECK(w.character.header.died());
        CHECK((w.character.header.status & 0x08) != 0);
        CHECK(w.character.stats.values[kExp] == 50000);
        CHECK(w.character.stats.values[kGold] == 10000);
        CHECK(w.exp_lost == 0 && w.gold_lost == 0);

        // Respawn MUST be blocked for Hardcore
        w.respawn(2000);
        CHECK(w.character.stats.values[kLife] == 0);
        CHECK(w.fight.dead());

        // .d2s roundtrip MUST preserve hardcore + died bits (0x04 | 0x08 | 0x20)
        const auto bytes = write_save({}, w.character.header, w.character.stats, w.character.items, *gd->item_tables);
        const auto parsed = parse_header(bytes);
        CHECK(parsed.hardcore() && parsed.died() && parsed.expansion());
        CHECK((parsed.status & 0x0c) == 0x0c);
        std::puts("  OK: Hardcore death sets 0x08, preserves exp/gold, blocks respawn, persists in .d2s");
    }

    // 2. Softcore character death sets 0x08 and still allows respawn
    {
        rules::Rng rng{32};
        auto made = new_character(*gd, kSorceress, "SoftSorc", false, true, rng);
        CHECK(!made.header.hardcore() && !made.header.died());

        World w(&*gd, -1, -1);
        w.character.header = made.header;
        w.character.stats = made.stats;
        w.character.character_class = kSorceress;
        w.character.name = made.header.name;
        w.new_game();
        w.character.stats.values[kLevel] = 10;
        w.character.stats.values[kGold] = 10000;
        w.character.stats.values[kLife] = 0;
        w.fight.pmode = kModeDT;

        w.death_penalty(1000);
        CHECK(!w.character.header.hardcore());
        CHECK(w.character.header.died());
        CHECK(w.character.stats.values[kGold] == 0);

        w.respawn(2000);
        CHECK(!w.fight.dead() && w.character.stats.values[kLife] > 0);
        std::puts("  OK: Softcore death sets 0x08, applies penalty, and still allows respawn");
    }

    std::puts("PASS: Hardcore/softcore death status persistence verified on real LoD 1.14d MPQs");
    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL: %s\n", e.what());
    return 1;
}
