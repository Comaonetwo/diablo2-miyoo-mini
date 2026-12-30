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
    const std::int64_t base_stamina = 256000;
    c.stats.values[kLevel] = 80;
    c.stats.values[kStamina] = c.stats.values[kMaxStamina] = base_stamina;
    // Boots: {242, 0, 12} -> 12 * 80 / 8 = +120 max stamina; {241, 0, 8} -> +80% stamina recovery.
    c.items = { worn("btb", body_location::kFeet, { { kStaminaPerLevel, 0, 12 }, { kRegenStaminaPerLevel, 0, 8 } }) };
    f.update_fighters(1000);
    CHECK(c.panel.max_per_level[2] == 120);
    CHECK(c.panel.stamina_recovery_per_level == 80);
    CHECK(c.stats.values[kMaxStamina] == base_stamina + 120 * 256);
    CHECK(f.psum[kStaminaRecoveryBonus] == 80);
    // Idempotent: a second refresh must not double-count.
    f.update_fighters(1100);
    CHECK(c.stats.values[kMaxStamina] == base_stamina + 120 * 256);
    CHECK(f.psum[kStaminaRecoveryBonus] == 80);
    CHECK(f.own_stats().values[kMaxStamina] == base_stamina);
    // Removing the item restores the exact base maximum and zero regen bonus.
    c.items.clear();
    f.update_fighters(1200);
    CHECK(c.stats.values[kMaxStamina] == base_stamina);
    CHECK(f.psum[kStaminaRecoveryBonus] == 0);
    CHECK(f.own_stats().values[kMaxStamina] == base_stamina);
    std::puts("PASS per-level stamina: level 80 {242,12}->{+120} max stamina and {241,8}->{+80} regen, idempotent, removal and own_stats restore base");
    return 0;
} catch (const std::exception& e) { std::fprintf(stderr, "FAIL %s\n", e.what()); return 1; }
