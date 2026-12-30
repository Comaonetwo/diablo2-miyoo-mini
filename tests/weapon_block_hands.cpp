// SPDX-License-Identifier: GPL-3.0-or-later
#include <gamedata_load.hpp>
#include <world.hpp>

#include <cstdio>
#include <stdexcept>
#include <string>
#include <vector>

using namespace d2d::game;
using namespace d2d::d2s;

#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("weapon_block_hands line ") + std::to_string(__LINE__) + ": " #x); } while (0)

static Item worn(const char* code, int slot) {
    Item i;
    i.code = code;
    i.slot = slot;
    i.location = item_location::kEquipped;
    i.identified = true;
    i.quality = 2;
    return i;
}

int main(int argc, char** argv) try {
    if (argc < 2) return 1;
    setenv("D2D_SERIAL_LOADING", "1", 1);
    auto data = load_game_data(argv[1], std::filesystem::path(argv[1]) / "LODPatch_114d.exe", 3, false);
    CHECK(data);
    const std::vector<d2d::rules::PassiveStat> passives{
        { kPassiveMasteryMeleeToHit, 11, "h2h", -1 }, // Claw Mastery to-hit
        { kPassiveWeaponBlock, 37, "h2h", -1 },       // Weapon Block
    };
    auto run = [&](std::vector<Item> items) {
        World w(&*data, -1, -1);
        auto& c = w.character;
        c.character_class = 6;
        c.stats.values[kLevel] = 60;
        c.stats.values[kLife] = c.stats.values[kMaxLife] = 256000;
        c.items = std::move(items);
        d2d::rules::StatSum sum{};
        const auto fighter = w.fight.player_fighter(nullptr, nullptr, &passives, &sum, 4);
        return std::pair{ fighter, sum };
    };
    // Two claws: Weapon Block (claws2) and claw mastery both apply.
    {
        const auto [fighter, sum] = run({ worn("ktr", 4), worn("ktr", 5) });
        CHECK(fighter.weapon_block == 37);
        CHECK(sum[std::size_t(kPassiveWeaponBlock)] == 37);
        CHECK(sum[std::size_t(kPassiveMasteryMeleeToHit)] == 11);
    }
    // One claw: mastery applies, Weapon Block does not.
    {
        const auto [fighter, sum] = run({ worn("ktr", 4) });
        CHECK(fighter.weapon_block == 0);
        CHECK(sum[std::size_t(kPassiveMasteryMeleeToHit)] == 11);
    }
    // Claw + non-claw: not two claws.
    {
        const auto [fighter, sum] = run({ worn("ktr", 4), worn("hax", 5) });
        CHECK(fighter.weapon_block == 0);
        CHECK(sum[std::size_t(kPassiveWeaponBlock)] == 0);
    }
    // Duplicate arm slots (corrupt save): capped at two hands, first two kept.
    {
        const auto [fighter, sum] = run({ worn("ktr", 4), worn("ktr", 4), worn("hax", 5) });
        CHECK(fighter.weapon_block == 37);
        CHECK(sum[std::size_t(kPassiveWeaponBlock)] == 37);
    }
    // Unknown item code: empty type view, no crash, no block.
    {
        const auto [fighter, sum] = run({ worn("zzz", 4), worn("ktr", 5) });
        CHECK(fighter.weapon_block == 0);
        CHECK(sum[std::size_t(kPassiveWeaponBlock)] == 0);
    }
    std::puts("PASS weapon-block/dual-wield/mastery: fixed stack hands preserve two-claw Weapon Block and mastery, single/mixed hands, duplicate-slot cap and unknown codes");
    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL: %s\n", e.what());
    return 1;
}
