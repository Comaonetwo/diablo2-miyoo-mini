// SPDX-License-Identifier: GPL-3.0-or-later
#include <gamedata_load.hpp>
#include <world.hpp>
#include <cstdio>
#include <stdexcept>
using namespace d2d::game; using namespace d2d::d2s;
#define CHECK(x) do{if(!(x))throw std::runtime_error("perlevel line "+std::to_string(__LINE__)+": " #x);}while(0)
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
    const std::int64_t base_life = 256000, base_mana = 256000;
    c.stats.values[kLevel] = 80;
    c.stats.values[kLife] = c.stats.values[kMaxLife] = base_life;
    c.stats.values[kMana] = c.stats.values[kMaxMana] = base_mana;
    // Harlequin-style: {216, 0, 12} -> 12 * 80 / 8 = +120 Life; {217, 0, 8} -> +80 Mana.
    c.items = { worn("cap", body_location::kHead, { { kLifePerLevel, 0, 12 }, { kManaPerLevel, 0, 8 } }) };
    f.update_fighters(1000);
    CHECK(c.panel.max_per_level[0] == 120 && c.panel.max_per_level[1] == 80);
    CHECK(c.stats.values[kMaxLife] == base_life + 120 * 256);
    CHECK(c.stats.values[kMaxMana] == base_mana + 80 * 256);
    // Idempotent: a second refresh must not double-count.
    f.update_fighters(1100);
    CHECK(c.stats.values[kMaxLife] == base_life + 120 * 256);
    CHECK(f.own_stats().values[kMaxLife] == base_life && f.own_stats().values[kMaxMana] == base_mana);
    // % Max Life (76) and a Battle Orders-style percent (boost) apply to the
    // raw base only: neither multiplies the per-level flat share.
    c.items[0].props.push_back({ kMaxLifePercent, 0, 50 });
    f.boost = { 0, { { kMaxLifePercent, 10 } }, 10000 };
    f.update_fighters(1200);
    CHECK(c.stats.values[kMaxLife] == base_life + 120 * 256 + base_life * 60 / 100);
    CHECK(f.own_stats().values[kMaxLife] == base_life);
    // Removing the item restores the exact base maxima.
    f.boost = {};
    c.items.clear();
    f.update_fighters(1300);
    CHECK(c.stats.values[kMaxLife] == base_life && c.stats.values[kMaxMana] == base_mana);
    CHECK(f.own_stats().values[kMaxLife] == base_life && f.own_stats().values[kMaxMana] == base_mana);
    std::puts("PASS per-level HP/Mana: level 80 {216,12}->{+120} and {217,8}->{+80} flat, %/BO excluded, idempotent, removal and own_stats restore base");
    return 0;
} catch (const std::exception& e) { std::fprintf(stderr, "FAIL %s\n", e.what()); return 1; }
