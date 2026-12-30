// SPDX-License-Identifier: GPL-3.0-or-later
// ITEM-003: stat 89 (item_lightradius) sums across equipped items, charms
// and sockets via player_fighter, and the player's light radius is
// 13 + bonus clamped to 0..18 (FUN_00460930).
#include <world.hpp>
#include <gamedata_load.hpp>
#include <cstdio>
#include <stdexcept>
using namespace d2d::game; using namespace d2d::d2s;
#define CHECK(x) do{if(!(x))throw std::runtime_error("item-lightradius line "+std::to_string(__LINE__)+": " #x);}while(0)

namespace {
Item worn(const char* code, int slot, std::vector<ItemProp> props) {
    Item it; it.code = code; it.slot = slot; it.location = item_location::kEquipped;
    it.identified = true; it.props = std::move(props); return it;
}
Item charm(std::vector<ItemProp> props) {
    Item it; it.code = "cm1"; it.location = item_location::kStored; it.panel = item_panel::kInventory;
    it.identified = true; it.props = std::move(props); return it;
}
d2d::rules::StatSum sum_for(World& w, std::vector<Item> items) {
    w.character.items = std::move(items);
    d2d::rules::StatSum sum{};
    (void)w.fight.player_fighter(nullptr, nullptr, nullptr, &sum);
    return sum;
}
}  // namespace

int main(int argc, char** argv) try {
    // Clamping: no bonus is the base 13; positive sums cap at 18 and
    // negative sums floor at 0.
    CHECK(d2d::rules::light_radius(0) == 13);
    CHECK(d2d::rules::light_radius(5) == 18);
    CHECK(d2d::rules::light_radius(100) == 18);
    CHECK(d2d::rules::light_radius(-3) == 10);
    CHECK(d2d::rules::light_radius(-13) == 0);
    CHECK(d2d::rules::light_radius(-100) == 0);
    puts("PASS light_radius clamps 13 + stat 89 sum to 0..18");

    if (argc < 2) return 1;
    setenv("D2D_SERIAL_LOADING", "1", 1);
    auto data = load_game_data(argv[1], std::filesystem::path(argv[1]) / "LODPatch_114d.exe", 3, false);
    CHECK(data); auto& d = *data;
    World w(&d, -1, -1);
    w.character.character_class = kBarbarian;
    w.character.stats.values[kLevel] = 1;

    // Equipped items sum, positives and negatives together.
    auto sum = sum_for(w, {worn("rin", body_location::kLeftRing, {{kLightRadius, 0, 2}}),
                           worn("amu", body_location::kNeck, {{kLightRadius, 0, -1}}),
                           worn("boots", body_location::kFeet, {{kLightRadius, 0, 3}})});
    CHECK(sum[d2d::d2s::kLightRadius] == 4);
    CHECK(d2d::rules::light_radius(int(sum[d2d::d2s::kLightRadius])) == 17);
    puts("PASS stat 89 sums across equipped items (+2, -1, +3 = 4)");

    // Charms in the inventory panel count; stash items do not.
    auto charm_sum = sum_for(w, {charm({{kLightRadius, 0, 2}}),
                                 worn("rin", body_location::kLeftRing, {{kLightRadius, 0, 1}})});
    CHECK(charm_sum[d2d::d2s::kLightRadius] == 3);
    Item stash = worn("rin", body_location::kLeftRing, {{kLightRadius, 0, 9}});
    stash.location = item_location::kStored; stash.panel = item_panel::kStash;
    CHECK(sum_for(w, {stash})[d2d::d2s::kLightRadius] == 0);
    puts("PASS charms count toward stat 89, stash items do not");

    // A large negative sum floors the radius at 0.
    auto dark = sum_for(w, {worn("amu", body_location::kNeck, {{kLightRadius, 0, -20}})});
    CHECK(dark[d2d::d2s::kLightRadius] == -20);
    CHECK(d2d::rules::light_radius(int(dark[d2d::d2s::kLightRadius])) == 0);
    puts("PASS negative stat 89 sum floors the light radius at 0");
    puts("PASS item_lightradius (stat 89)");
    return 0;
} catch (const std::exception& e) { fprintf(stderr, "FAIL %s\n", e.what()); return 1; }
