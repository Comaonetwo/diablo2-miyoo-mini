// SPDX-License-Identifier: GPL-3.0-or-later
// SKILL-009: Weapon Block (stat 348) is active only with two claws (HT2).
// Sword/shield and a single claw must give 0. Uses the real Weapon Block
// skill's passive stat / itype from LoD 1.14d data, through
// Fight::player_fighter (the dual-claw gate) into Fighter::weapon_block.
#include <world.hpp>
#include <gamedata_load.hpp>
#include <cstdio>
#include <stdexcept>
#include <vector>
using namespace d2d::game; using namespace d2d::d2s; namespace rule = d2d::rules;
#define CHECK(x) do{if(!(x))throw std::runtime_error("weapon_block_dual_claw line "+std::to_string(__LINE__)+": " #x);}while(0)

static Item worn(const char* code, int slot) {
    Item i; i.code = code; i.slot = slot; i.location = item_location::kEquipped;
    i.identified = true; i.quality = 2; return i;
}

int main(int argc, char** argv) try {
    if (argc < 2) return 1;
    setenv("D2D_SERIAL_LOADING", "1", 1);
    auto data = load_game_data(argv[1], std::filesystem::path(argv[1]) / "LODPatch_114d.exe", 3, false);
    CHECK(data); auto& d = *data;
    World w(&d, -1, -1); auto& f = w.fight; auto& c = w.character;
    c.character_class = kAssassin;
    c.stats.values[kLevel] = 1; c.stats.values[kLife] = c.stats.values[kMaxLife] = 256000;
    c.stats.values[kMana] = c.stats.values[kMaxMana] = 256000;

    const auto* block = f.skill_named("Weapon Block");
    CHECK(block && block->passive_stat[0] == kPassiveWeaponBlock && !block->passive_itype.empty());
    // Guard the fixture codes against data drift: ktr is a claw, swd a sword, buc a shield.
    const auto info_of = [&](const char* code) -> const rule::ItemInfo* {
        const auto found = d.rules.item_info.find(code);
        return found == d.rules.item_info.end() ? nullptr : &found->second;
    };
    const auto* claw = info_of("ktr"); const auto* shield = info_of("buc");
    CHECK(claw && claw->kind == 2 && rule::type_is(d.rules, claw->type, "h2h"));
    CHECK(shield && shield->kind == 1 && rule::type_is(d.rules, shield->type, "shie"));
    // Pick a real sword from the tables (kind 2, type swor, not a claw) rather than assuming a code.
    std::string sword_code;
    for (const auto& [code, info] : d.rules.item_info)
        if (info.kind == 2 && rule::type_is(d.rules, info.type, "swor") && !rule::type_is(d.rules, info.type, "h2h")) { sword_code = code; break; }
    CHECK(!sword_code.empty());

    std::vector<rule::PassiveStat> passives{{kPassiveWeaponBlock, 37, block->passive_itype, block->id}};

    c.items = {worn("ktr", 4), worn("ktr", 5)};
    CHECK(f.player_fighter(nullptr, nullptr, &passives).weapon_block == 37);

    c.items = {worn(sword_code.c_str(), 4), worn("buc", 5)};
    CHECK(f.player_fighter(nullptr, nullptr, &passives).weapon_block == 0);

    c.items = {worn("ktr", 4)};
    CHECK(f.player_fighter(nullptr, nullptr, &passives).weapon_block == 0);

    c.items = {worn("ktr", 4), worn(sword_code.c_str(), 5)};
    CHECK(f.player_fighter(nullptr, nullptr, &passives).weapon_block == 0);

    std::puts("PASS: stat 348 Weapon Block only with dual claws; sword/shield, single claw, claw+sword give 0");
    return 0;
} catch (const std::exception& e) { std::fprintf(stderr, "FAIL: %s\n", e.what()); return 1; }
