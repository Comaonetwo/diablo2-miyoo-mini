// SPDX-License-Identifier: GPL-3.0-or-later
#include <gamedata_load.hpp>
#include <loot.hpp>
#include <cstdio>
#include <stdexcept>
using namespace d2d::game;
using namespace d2d::d2s;
#define CHECK(x) do { if (!(x)) throw std::runtime_error("merc MF/GF line " + std::to_string(__LINE__) + ": " #x); } while (0)

static Item equipped(const char* code, std::vector<ItemProp> props) {
    Item item;
    item.code = code;
    item.location = item_location::kEquipped;
    item.slot = body_location::kHead;
    item.props = std::move(props);
    return item;
}

int main(int argc, char** argv) try {
    if (argc < 2) return 1;
    setenv("D2D_SERIAL_LOADING", "1", 1);
    auto data = load_game_data(argv[1], std::filesystem::path(argv[1]) / "LODPatch_114d.exe", 3, false);
    CHECK(data);
    const GameData& d = *data;

    // Player: 50% MF, 30% GF. Merc: 100% MF, 40% GF, plus the MF rune
    // (code "r24", the only MF rune in gems.txt) socketed in its helm
    // (helm/armour bonus: 25% MF).
    std::vector<Item> player{ equipped("cap", { { kMagicFind, 0, 50 }, { kGoldFind, 0, 30 } }) };
    Item mf_rune;
    mf_rune.code = "r24";
    mf_rune.location = item_location::kSocketed;
    auto merc_helm = equipped("cap", { { kMagicFind, 0, 100 }, { kGoldFind, 0, 40 } });
    merc_helm.socketed_items = { mf_rune };
    std::vector<Item> merc{ merc_helm };

    const auto merc_only = gear_find(d, merc);
    CHECK(merc_only.first == 125);   // 100 base + 25 from the socketed MF rune
    CHECK(merc_only.second == 40);

    // Player kill (damage_actor == 0): player gear only, merc gear ignored.
    CHECK(kill_find(d, player, merc, false) == std::make_pair(50, 30));
    // Merc kill (damage_actor == 1): player + merc gear combined.
    CHECK(kill_find(d, player, merc, true) == std::make_pair(175, 70));

    // Per-level MF/GF (stats 240/239, value * level / 8) MUST apply in kill_find()
    // using player_level for player gear and merc_level for merc gear!
    std::vector<Item> player_pl{ equipped("cap", { { kMagicFind, 0, 50 }, { kGoldFind, 0, 30 }, { kMagicFindPerLevel, 0, 10 }, { kGoldFindPerLevel, 0, 20 } }) };
    std::vector<Item> merc_pl{ equipped("cap", { { kMagicFind, 0, 100 }, { kGoldFind, 0, 40 }, { kMagicFindPerLevel, 0, 8 }, { kGoldFindPerLevel, 0, 16 } }) };
    // Player clvl=80: +100 MF, +200 GF -> 150 MF, 230 GF.
    CHECK(kill_find(d, player_pl, merc_pl, false, 80, 60) == std::make_pair(150, 230));
    // Merc kill (clvl=80, merc_level=60): player 150/230 + merc (100+60=160 MF, 40+120=160 GF) -> 310/390.
    CHECK(kill_find(d, player_pl, merc_pl, true, 80, 60) == std::make_pair(310, 390));
    // Negative level clamps safely to 0.
    CHECK(gear_find(d, player_pl, -5) == std::make_pair(50, 30));

    puts("PASS merc kill combines player+merc MF/GF (incl. socketed MF rune & per-level stats 240/239); player kill uses player MF/GF only");
    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
