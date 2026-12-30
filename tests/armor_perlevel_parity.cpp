// SPDX-License-Identifier: GPL-3.0-or-later
// PERLVL-011: panel_stats() must apply 214 (item_armor_perlevel, flat /8 per
// level) and 215 (item_armorpercent_perlevel, % of the item's own defense /8
// per level). Fight::player_fighter() passes character.panel.defense through
// verbatim to make_fighter, so panel parity is combat parity.
#include <character.hpp>
#include <gamedata_load.hpp>
#include <cstdio>
#include <stdexcept>
using namespace d2d::game;
#define CHECK(x) do{if(!(x))throw std::runtime_error("armor_perlevel_parity line "+std::to_string(__LINE__)+": " #x);}while(0)

static d2d::d2s::Item armor(int defense, std::vector<d2d::d2s::ItemProp> props) {
    d2d::d2s::Item item;
    item.code = "arm"; item.location = d2d::d2s::item_location::kEquipped;
    item.slot = d2d::d2s::body_location::kTorso; item.defense = defense;
    item.props = std::move(props);
    return item;
}
static std::int64_t defense_at(const GameData& d, std::vector<d2d::d2s::Item> items, int lvl) {
    d2d::d2s::Header header; header.cls = 0;
    d2d::d2s::Stats stats; stats.values[d2d::d2s::kLevel] = lvl;  // dex 0
    return panel_stats(d, header, items, stats).defense;
}
int main(int argc, char** argv) try {
    CHECK(argc >= 2);
    auto d = load_game_data(argv[1], std::filesystem::path(argv[1]) / "LODPatch_114d.exe", 3, false);
    CHECK(d);
    using d2d::d2s::kArmorPerLevel, d2d::d2s::kArmorPercentPerLevel;
    for (int lvl : {1, 40, 80}) {
        const std::int64_t flat = 10LL * lvl / 8;          // {214, 0, 10}
        const std::int64_t pct = 10LL * lvl / 8;           // {215, 0, 10} on defense 100
        CHECK(defense_at(*d, {armor(100, {{kArmorPerLevel, 0, 10}})}, lvl) == 100 + flat);
        CHECK(defense_at(*d, {armor(100, {{kArmorPercentPerLevel, 0, 10}})}, lvl) == 100 * (100 + pct) / 100);
        CHECK(defense_at(*d, {armor(100, {{kArmorPerLevel, 0, 10}, {kArmorPercentPerLevel, 0, 10}})}, lvl)
              == 100 * (100 + pct) / 100 + flat);
        std::printf("PASS lvl=%d 214-only=%lld 215-only=%lld combined=%lld\n", lvl,
                    (long long)(100 + flat), (long long)(100 * (100 + pct) / 100),
                    (long long)(100 * (100 + pct) / 100 + flat));
    }
    return 0;
} catch (const std::exception& e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
