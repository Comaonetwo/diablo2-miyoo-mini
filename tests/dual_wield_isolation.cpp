// SPDX-License-Identifier: GPL-3.0-or-later
// Verify Barbarian/Assassin dual-wielding isolates weapon-local offensive stats
// from the off-hand weapon (112 Flee, 113 Blind, 115 ITD, 116 -%TD, 117 PMH,
// 121-124 Demon/Undead, 134 Freezes, 150 Slow, 243-248 per-level Demon/Undead/CB/OW).
#include <gamedata_load.hpp>
#include <world.hpp>

#include <cstdio>
#include <stdexcept>
#include <string>

using namespace d2d::game;
using namespace d2d::d2s;
namespace rules = d2d::rules;

#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("dual_wield_isolation line ") + std::to_string(__LINE__) + ": " #x); } while (0)

int main(int argc, char** argv) try {
    if (argc != 2) return 1;
    setenv("D2D_SERIAL_LOADING", "1", 1);
    auto gd = load_game_data(argv[1], std::filesystem::path(argv[1]) / "LODPatch_114d.exe", 3, false);
    CHECK(gd.has_value());

    rules::Rng rng{9};
    auto made = new_character(*gd, kBarbarian, "DualBarb", false, true, rng);
    World w(&*gd, -1, -1);
    w.character.header = made.header;
    w.character.stats = made.stats;
    w.character.character_class = kBarbarian;
    w.character.name = made.header.name;
    w.character.stats.values[kLevel] = 80;
    w.character.stats.values[kStr] = 100;
    w.character.stats.values[kDex] = 100;
    w.character.items.clear();

    // Main-hand plain sword (slot 4 = kRightArm)
    Item main_hand;
    main_hand.code = "ssd"; // short sword
    main_hand.location = item_location::kEquipped;
    main_hand.slot = body_location::kRightArm;
    main_hand.quality = 2;
    main_hand.identified = true;
    main_hand.durability = 24;
    main_hand.max_durability = 24;

    // Off-hand weapon packed with offensive weapon-local mods (slot 5 = kLeftArm)
    Item off_hand = main_hand;
    off_hand.slot = body_location::kLeftArm;
    off_hand.props = {
        {112, 0, 50},                      // Hit Causes Monster to Flee
        {113, 0, 4},                       // Hit Blinds Target
        {kIgnoreTargetAc, 0, 1},           // ITD
        {kFractionalTargetAc, 0, 50},      // -50% Target Defense
        {kPreventHeal, 0, 1},              // PMH
        {kFreezesTarget, 0, 3},            // Freezes Target +3
        {kSlowTarget, 0, 40},              // Slows Target 40%
        {kDemonDamagePercent, 0, 100},
        {kUndeadDamagePercent, 0, 100},
        {kDemonToHit, 0, 200},
        {kUndeadToHit, 0, 200},
        {kCrushingBlowPerLevel, 0, 8},
        {kOpenWoundsPerLevel, 0, 8},
        {kStr, 0, 15},                     // NON-weapon stat: MUST remain shared!
    };

    w.new_game();
    w.character.items = {main_hand, off_hand};

    // Check main-hand swing fighter: NONE of off-hand's weapon-local mods may bleed in,
    // while +15 STR remains shared!
    rules::StatSum sum{};
    const auto f = w.fight.player_fighter(nullptr, nullptr, nullptr, &sum, body_location::kRightArm);
    CHECK(sum[112] == 0);
    CHECK(sum[113] == 0);
    CHECK(sum[kIgnoreTargetAc] == 0);
    CHECK(sum[kFractionalTargetAc] == 0);
    CHECK(sum[kPreventHeal] == 0);
    CHECK(sum[kFreezesTarget] == 0);
    CHECK(sum[kSlowTarget] == 0);
    CHECK(sum[kDemonDamagePercent] == 0);
    CHECK(sum[kUndeadDamagePercent] == 0);
    CHECK(sum[kDemonToHit] == 0);
    CHECK(sum[kUndeadToHit] == 0);
    CHECK(sum[kCrushingBlowPerLevel] == 0);
    CHECK(sum[kOpenWoundsPerLevel] == 0);
    CHECK(!f.ignore_target_ac);
    CHECK(!f.prevent_heal);
    CHECK(f.slow_pct == 0);
    CHECK(f.freeze_bonus == 0);
    CHECK(f.blind == 0);
    CHECK(f.howl == 0);
    CHECK(f.minus_target_def == 0);
    CHECK(f.crushing == 0);
    CHECK(f.open_wounds == 0);
    CHECK(sum[kStr] == 15);
    std::puts("  OK: off-hand weapon-local offensive mods excluded from main-hand fighter; +15 STR shared");

    // Verify off-hand weapon's offensive stats DO apply when swinging the off-hand hand (kLeftArm)!
    rules::StatSum off_sum{};
    const auto f_off = w.fight.player_fighter(nullptr, nullptr, nullptr, &off_sum, body_location::kLeftArm);
    CHECK(f_off.ignore_target_ac);
    CHECK(f_off.prevent_heal);
    CHECK(f_off.slow_pct == 40);
    CHECK(f_off.freeze_bonus == 3);
    CHECK(f_off.blind == 4);
    CHECK(f_off.howl == 50);
    CHECK(f_off.minus_target_def == 50);
    CHECK(f_off.crushing == 80); // 8 * 80 / 8
    CHECK(f_off.open_wounds == 80);
    std::puts("  OK: off-hand weapon's offensive mods DO apply when swinging kLeftArm");



    // Verify off-hand stats DO apply when swinging the off-hand weapon itself (if fight.hand switches).
    // Also verify gloves/ring (non-weapon) still share these modifiers.
    Item gloves;
    gloves.code = "lgl"; // leather gloves
    gloves.location = item_location::kEquipped;
    gloves.slot = body_location::kGloves;
    gloves.quality = 2;
    gloves.identified = true;
    gloves.durability = 12;
    gloves.max_durability = 12;
    gloves.props = { {kSlowTarget, 0, 20}, {kPreventHeal, 0, 1} };
    w.character.items.push_back(gloves);
    rules::StatSum sum2{};
    const auto f2 = w.fight.player_fighter(nullptr, nullptr, nullptr, &sum2, body_location::kRightArm);
    CHECK(f2.slow_pct == 20);
    CHECK(f2.prevent_heal);
    std::puts("  OK: non-weapon gear (gloves) continues to share Slow & PMH");

    std::puts("PASS: dual-wield off-hand weapon isolation verified on real LoD 1.14d MPQs");
    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL: %s\n", e.what());
    return 1;
}
