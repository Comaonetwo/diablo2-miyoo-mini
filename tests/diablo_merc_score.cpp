// SPDX-License-Identifier: GPL-3.0-or-later
#include <gamedata_load.hpp>
#include <world.hpp>

#include <cstdio>
#include <stdexcept>
#include <string>

using namespace d2d::game;
using namespace d2d::d2s;
namespace rules = d2d::rules;

#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("diablo_merc_score line ") + std::to_string(__LINE__) + ": " #x); } while (0)

static Item worn_weapon(const std::string& code, std::vector<ItemProp> props = {}) {
    Item it;
    it.code = code;
    it.location = item_location::kEquipped;
    it.slot = body_location::kRightArm;
    it.identified = true;
    it.durability = it.max_durability = 20;
    it.props = std::move(props);
    return it;
}

int main(int argc, char** argv) try {
    if (argc < 2) return 1;
    setenv("D2D_SERIAL_LOADING", "1", 1);
    auto data = load_game_data(argv[1], std::filesystem::path(argv[1]) / "LODPatch_114d.exe", 3, false);
    CHECK(data);
    auto& d = *data;

    // Find a real two-handed weapon (Act 2 merc polearms are two-handed)
    // and a real one-handed weapon from the loaded tables.
    std::string two_handed, one_handed;
    for (const auto& [code, info] : d.rules.item_info) {
        if (info.kind != 2 || !d.rules.item_base.contains(code)) continue;
        if (info.two_handed && two_handed.empty()) two_handed = code;
        if (!info.two_handed && !info.one_or_two && one_handed.empty()) one_handed = code;
    }
    CHECK(!two_handed.empty());
    CHECK(!one_handed.empty());
    std::printf("weapons: two-handed=%s one-handed=%s\n", two_handed.c_str(), one_handed.c_str());

    World w(&d, -1, -1);
    auto& f = w.fight;
    auto& c = w.character;
    c.expansion = true;
    c.header.status |= 0x20;
    c.header.difficulty = { 0x80, 0, 0 }; // Normal
    w.merc.emplace();
    w.merc->hit_points = 1000;
    w.merc->mode = "NU";
    f.merc_st.level = 20;
    f.merc_st.life = 1000;
    f.merc_st.dmg_min = 5;
    f.merc_st.dmg_max = 17; // hireling base max damage (merc_stats)

    // 1. Unarmed: no hireling base, no weapon max.
    c.merc_items.clear();
    CHECK(f.merc_pick_max_damage() == 0);
    std::puts("PASS 1: unarmed merc has no pick max damage");

    // 2. One-handed weapon: no hireling base is added (as merc_fighter()).
    c.merc_items = { worn_weapon(one_handed) };
    CHECK(f.merc_pick_max_damage() == 0);
    std::puts("PASS 2: one-handed weapon adds no hireling base");

    // 3. Two-handed weapon: hireling base max damage is counted.
    c.merc_items = { worn_weapon(two_handed) };
    CHECK(f.merc_pick_max_damage() == f.merc_st.dmg_max);
    std::puts("PASS 3: two-handed weapon includes merc_st.dmg_max");

    // 4. Two-handed weapon with its own 0x18 max and fire max (0x31).
    c.merc_items = { worn_weapon(two_handed, { { kSecondaryMaxDamage, 0, 5 }, { kFireMaxDamage, 0, 3 } }) };
    CHECK(f.merc_pick_max_damage() == f.merc_st.dmg_max + 5 + 3);
    std::puts("PASS 4: two-handed 0x18 and elemental maxes are included");

    // 5. merc_fighter() agrees the two-handed base raises its max.
    CHECK(f.merc_fighter().max >= f.merc_st.dmg_max);
    std::puts("PASS 5: merc_fighter().max includes the two-handed base");
    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL: %s\n", e.what());
    return 1;
}
