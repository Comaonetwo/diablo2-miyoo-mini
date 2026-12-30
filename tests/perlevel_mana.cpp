// SPDX-License-Identifier: GPL-3.0-or-later
#include <gamedata_load.hpp>
#include <world.hpp>
#include <cstdio>
#include <stdexcept>
using namespace d2d::game; using namespace d2d::d2s;
#define CHECK(x) do{if(!(x))throw std::runtime_error("perlevel_mana line "+std::to_string(__LINE__)+": " #x);}while(0)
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
    c.header.name = "PerLevelMana"; c.header.level = 80;
    const std::int64_t base_life = 256000, base_mana = 256000;
    c.stats.values[kLevel] = 80;
    c.stats.values[kLife] = c.stats.values[kMaxLife] = base_life;
    c.stats.values[kMana] = c.stats.values[kMaxMana] = base_mana;
    // Harlequin-style: {217, 0, 12} -> 12 * 80 / 8 = +120 Mana (<<8 fixed point).
    c.items = { worn("cap", body_location::kHead, { { kManaPerLevel, 0, 12 } }) };
    f.update_fighters(1000);
    CHECK(c.panel.max_per_level[1] == 120);
    CHECK(c.stats.values[kMaxMana] == base_mana + 120 * 256);
    CHECK(c.stats.values[kMaxLife] == base_life);
    // Idempotent: a second refresh must not double-count.
    f.update_fighters(1100);
    CHECK(c.stats.values[kMaxMana] == base_mana + 120 * 256);
    CHECK(f.own_stats().values[kMaxMana] == base_mana);
    // % Max Mana (77) and a Battle Orders-style percent must apply to the raw
    // base only: neither multiplies the per-level flat share.
    c.items[0].props.push_back({ kMaxManaPercent, 0, 50 });
    f.boost = { 0, { { kMaxManaPercent, 10 } }, 10000 };
    f.update_fighters(1200);
    CHECK(c.stats.values[kMaxMana] == base_mana + 120 * 256 + base_mana * 60 / 100);
    CHECK(f.own_stats().values[kMaxMana] == base_mana);
    // Save/reload while still equipped: the saved own stats keep the exact
    // base maximum, and re-applying the gear restores the +120 share.
    const auto saved = write_save({}, c.header, f.own_stats(), c.items, *d.item_tables);
    const auto reloaded = parse_stats(saved, *d.item_tables);
    CHECK(reloaded.values[kMaxMana] == base_mana);
    CHECK(parse_items(saved, *d.item_tables).size() == 1);
    c.stats = reloaded;
    f.bo_life = f.bo_mana = 0; f.item_max = {};  // a reload starts with a fresh Fight
    f.update_fighters(1300);
    CHECK(c.stats.values[kMaxMana] == base_mana + 120 * 256 + base_mana * 60 / 100);
    CHECK(f.own_stats().values[kMaxMana] == base_mana);
    // Removing the item restores the exact base maxima.
    f.boost = {};
    c.items.clear();
    f.update_fighters(1400);
    CHECK(c.stats.values[kMaxLife] == base_life && c.stats.values[kMaxMana] == base_mana);
    CHECK(f.own_stats().values[kMaxLife] == base_life && f.own_stats().values[kMaxMana] == base_mana);
    std::puts("PASS per-level mana: level 80 {217,12}->{+120} flat, %/BO excluded, idempotent, save/reload and removal keep base");
    return 0;
} catch (const std::exception& e) { std::fprintf(stderr, "FAIL %s\n", e.what()); return 1; }
