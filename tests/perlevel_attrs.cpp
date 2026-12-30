// SPDX-License-Identifier: GPL-3.0-or-later
#include <gamedata_load.hpp>
#include <world.hpp>
#include <cstdio>
#include <stdexcept>
using namespace d2d::game; using namespace d2d::d2s;
#define CHECK(x) do{if(!(x))throw std::runtime_error("perlevel_attrs line "+std::to_string(__LINE__)+": " #x);}while(0)
static Item worn(const char* code, int slot, std::vector<ItemProp> props) {
    Item i; i.code = code; i.slot = slot; i.location = item_location::kEquipped; i.identified = true; i.quality = 2; i.props = std::move(props); return i;
}
int main(int argc, char** argv) try {
    if (argc < 2) return 1;
    setenv("D2D_SERIAL_LOADING", "1", 1);
    auto data = load_game_data(argv[1], std::filesystem::path(argv[1]) / "LODPatch_114d.exe", 3, false);
    CHECK(data); auto& d = *data;
    World w(&d, -1, -1); auto& f = w.fight; auto& c = w.character;
    c.character_class = 4;
    c.header.name = "PerLevelAttrs"; c.header.level = 80;
    const std::int64_t base = 256000;
    c.stats.values[kLevel] = 80;
    c.stats.values[kStr] = c.stats.values[kDex] = c.stats.values[kEne] = c.stats.values[kVit] = 100;
    c.stats.values[kLife] = c.stats.values[kMaxLife] = base;
    c.stats.values[kMana] = c.stats.values[kMaxMana] = base;
    c.stats.values[kStamina] = c.stats.values[kMaxStamina] = base;
    // Baseline: weapon only, no per-level item.
    c.items = { worn("hax", 4, {}) };
    f.update_fighters(1000);
    const int ar_base = f.player_combat.ar_base, phys_pct = f.player_combat.phys_pct;
    CHECK(c.stats.values[kMaxLife] == base && c.stats.values[kMaxMana] == base && c.stats.values[kMaxStamina] == base);
    // Enigma-style: {220..223, 0, 6} each -> 6 * 80 / 8 = +60 to every attribute.
    c.items.push_back(worn("arm", 1, { { kStrPerLevel, 0, 6 }, { kDexPerLevel, 0, 6 }, { kEnePerLevel, 0, 6 }, { kVitPerLevel, 0, 6 } }));
    f.update_fighters(1100);
    CHECK((c.panel.attr_per_level == std::array<std::int64_t, 4>{ 60, 60, 60, 60 }));   // kStr, kEne, kDex, kVit
    CHECK(c.panel.bonus[kStr] == 60 && c.panel.bonus[kEne] == 60 && c.panel.bonus[kDex] == 60 && c.panel.bonus[kVit] == 60);
    CHECK(c.stats.values[kMaxLife] == base + c.panel.bonus[kMaxLife] * 256);
    CHECK(c.stats.values[kMaxMana] == base + c.panel.bonus[kMaxMana] * 256);
    CHECK(c.stats.values[kMaxStamina] == base + c.panel.bonus[kMaxStamina] * 256);
    CHECK(f.player_combat.ar_base == ar_base + 60 * 5);       // +Dex/lvl raises AR
    CHECK(f.player_combat.phys_pct > phys_pct);               // +Str/lvl raises weapon ED
    // Idempotent: a second refresh must not double-count, and the saved
    // stats keep the exact base attributes and maxima.
    f.update_fighters(1200);
    CHECK(c.stats.values[kMaxLife] == base + c.panel.bonus[kMaxLife] * 256);
    CHECK(f.player_combat.ar_base == ar_base + 60 * 5);
    CHECK(f.own_stats().values[kStr] == 100 && f.own_stats().values[kDex] == 100);
    CHECK(f.own_stats().values[kEne] == 100 && f.own_stats().values[kVit] == 100);
    CHECK(f.own_stats().values[kMaxLife] == base && f.own_stats().values[kMaxMana] == base && f.own_stats().values[kMaxStamina] == base);
    const auto saved = write_save({}, c.header, f.own_stats(), c.items, *d.item_tables);
    const auto reloaded = parse_stats(saved, *d.item_tables);
    CHECK(reloaded.values[kStr] == 100 && reloaded.values[kVit] == 100 && reloaded.values[kMaxLife] == base);
    // % Max Life / % Max Mana and Battle Orders apply to the raw base only:
    // the per-level Vit / Ene shares stay flat.
    c.items[1].props.push_back({ kMaxLifePercent, 0, 50 });
    c.items[1].props.push_back({ kMaxManaPercent, 0, 50 });
    f.boost = { 0, { { kMaxLifePercent, 10 }, { kMaxManaPercent, 10 } }, 10000 };
    f.update_fighters(1300);
    CHECK(c.stats.values[kMaxLife] == base + c.panel.bonus[kMaxLife] * 256 + base * 60 / 100);
    CHECK(c.stats.values[kMaxMana] == base + c.panel.bonus[kMaxMana] * 256 + base * 60 / 100);
    CHECK(f.own_stats().values[kMaxLife] == base && f.own_stats().values[kMaxMana] == base);
    // Removing the item restores the exact base maxima and combat stats.
    f.boost = {};
    c.items.pop_back();
    f.update_fighters(1400);
    CHECK(c.stats.values[kMaxLife] == base && c.stats.values[kMaxMana] == base && c.stats.values[kMaxStamina] == base);
    CHECK(f.player_combat.ar_base == ar_base && f.player_combat.phys_pct == phys_pct);
    std::puts("PASS per-level attrs: level 80 {220..223,6}->{+60} Str/Dex/Ene/Vit, derived maxima flat under %/BO, ED/AR raised, base stats intact");
    return 0;
} catch (const std::exception& e) { std::fprintf(stderr, "FAIL %s\n", e.what()); return 1; }
