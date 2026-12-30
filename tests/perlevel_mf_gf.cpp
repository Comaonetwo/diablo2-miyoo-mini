// SPDX-License-Identifier: GPL-3.0-or-later
#include <gamedata_load.hpp>
#include <loot.hpp>
#include <cstdio>
#include <stdexcept>
using namespace d2d::game;
using namespace d2d::d2s;
#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("perlevel MF/GF line ") + std::to_string(__LINE__) + ": " #x); } while (0)

static Character hero_with(int level, std::vector<ItemProp> props, bool equipped = true) {
    Character c;
    c.stats.values[std::size_t(kLevel)] = level;
    Item armor;
    armor.code = "cap";
    armor.location = equipped ? item_location::kEquipped : item_location::kStored;
    armor.slot = body_location::kHead;
    armor.props = std::move(props);
    c.items.push_back(std::move(armor));
    return c;
}

int main(int argc, char** argv) try {
    if (argc < 2) return 1;
    setenv("D2D_SERIAL_LOADING", "1", 1);
    auto data = load_game_data(argv[1], std::filesystem::path(argv[1]) / "LODPatch_114d.exe", 3, false);
    CHECK(data);
    const GameData& d = *data;
    // Level 80: {240,0,10} -> 10*80/8 = +100 MF, {239,0,20} -> 20*80/8 = +200 GF.
    auto hero = hero_with(80, {{kMagicFindPerLevel, 0, 10}, {kGoldFindPerLevel, 0, 20}});
    auto [mf, gf] = gear_find(d, hero);
    CHECK(mf == 100);
    CHECK(gf == 200);
    // Flat stats still add on top.
    const std::vector<ItemProp> per_level_props = {{kMagicFindPerLevel, 0, 10}, {kGoldFindPerLevel, 0, 20}};
    auto flat = hero_with(80, {{kMagicFind, 0, 5}, {kGoldFind, 0, 7}, {kMagicFindPerLevel, 0, 10}, {kGoldFindPerLevel, 0, 20}});
    auto flat_find = gear_find(d, flat);
    CHECK(flat_find.first == 105 && flat_find.second == 207);
    // Half level, half the per-level yield; level 0 yields nothing.
    auto half = gear_find(d, hero_with(40, per_level_props));
    CHECK(half.first == 50 && half.second == 100);
    auto zero = gear_find(d, hero_with(0, per_level_props));
    CHECK(zero.first == 0 && zero.second == 0);
    // Unequipped gear does not count.
    auto stored = gear_find(d, hero_with(80, per_level_props, false));
    CHECK(stored.first == 0 && stored.second == 0);
    // The +100 MF shifts roll_quality() across fixed seeds (same seed, MF vs no MF).
    bool shifted = false;
    for (std::uint32_t seed = 1; seed <= 200 && !shifted; ++seed) {
        d2d::rules::Rng with_mf{seed}, no_mf{seed};
        const int a = d2d::rules::roll_quality(d.rules, "cap", 10, {}, with_mf, 100);
        const int b = d2d::rules::roll_quality(d.rules, "cap", 10, {}, no_mf, 0);
        shifted = a != b;
    }
    CHECK(shifted);
    puts("PASS level 80: {240,0,10}=+100 MF, {239,0,20}=+200 GF (value*clvl/8), flat adds, level scaling, unequipped ignored, roll_quality shifts");
    return 0;
} catch (const std::exception& e) {
    fprintf(stderr, "FAIL: %s\n", e.what());
    return 1;
}
