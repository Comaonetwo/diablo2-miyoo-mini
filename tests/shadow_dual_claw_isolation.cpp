// SPDX-License-Identifier: GPL-3.0-or-later
// Verify Assassin Shadow Warrior / Shadow Master dual-clawing isolates
// weapon-local offensive stats from the off-hand claw (112 Flee, 113 Blind,
// 115 ITD, 116 -%TD, 117 PMH, 121-124 Demon/Undead, 134 Freezes, 150 Slow,
// 93 IAS, 243-248/250 per-level mods) while keeping non-weapon gear shared.
#include <gamedata_load.hpp>
#include <world.hpp>

#include <cstdio>
#include <memory>
#include <stdexcept>
#include <string>

using namespace d2d::game;
using namespace d2d::d2s;
namespace rules = d2d::rules;

#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("shadow_dual_claw_isolation line ") + std::to_string(__LINE__) + ": " #x); } while (0)

int main(int argc, char** argv) try {
    if (argc != 2) return 1;
    setenv("D2D_SERIAL_LOADING", "1", 1);
    auto gd = load_game_data(argv[1], std::filesystem::path(argv[1]) / "LODPatch_114d.exe", 3, false);
    CHECK(gd.has_value());

    rules::Rng rng{11};
    auto made = new_character(*gd, kAssassin, "ShadowAssn", false, true, rng);
    World w(&*gd, -1, -1);
    w.character.header = made.header;
    w.character.stats = made.stats;
    w.character.character_class = kAssassin;
    w.character.name = made.header.name;
    w.new_game();

    Fight::Pet pet;
    pet.monster.stats.level = 80;
    pet.shadow_gear = std::make_shared<Fight::Pet::ShadowGear>();

    Item main_claw;
    main_claw.code = "ktr"; // katar
    main_claw.location = item_location::kEquipped;
    main_claw.slot = body_location::kRightArm;
    main_claw.quality = 2;
    main_claw.identified = true;
    main_claw.durability = 48;
    main_claw.max_durability = 48;

    Item off_claw = main_claw;
    off_claw.slot = body_location::kLeftArm;
    off_claw.props = {
        {kFasterAttackRate, 0, 30},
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
        {kDeadlyStrikePerLevel, 0, 8},
        {kOpenWoundsPerLevel, 0, 8},
        {kStr, 0, 15},                     // NON-weapon stat: MUST remain shared
    };

    pet.shadow_gear->items = {main_claw, off_claw};
    w.fight.rebuild_shadow_hands(pet);

    const auto f_main = w.fight.shadow_fighter(pet, false, false);
    const auto f_kick = w.fight.shadow_fighter(pet, true, false);
    const auto f_off = w.fight.shadow_fighter(pet, false, true);

    for (const auto* label_f : {&f_main, &f_kick}) {
        CHECK(label_f->ias == 0);
        CHECK(label_f->howl == 0);
        CHECK(label_f->blind == 0);
        CHECK(!label_f->ignore_target_ac);
        CHECK(label_f->minus_target_def == 0);
        CHECK(!label_f->prevent_heal);
        CHECK(label_f->freeze_bonus == 0);
        CHECK(label_f->slow_pct == 0);
        CHECK(label_f->demon_ed == 0);
        CHECK(label_f->undead_ed == 0);
        CHECK(label_f->demon_ar == 0);
        CHECK(label_f->undead_ar == 0);
        CHECK(label_f->crushing == 0);
        CHECK(label_f->deadly == 0);
        CHECK(label_f->open_wounds == 0);
    }
    CHECK(pet.shadow_gear->sum[kStr] == 15);
    std::puts("  OK: off-hand claw weapon-local offensive mods excluded from Shadow main-hand and kick; +15 STR shared");

    CHECK(f_off.ias == 30);
    CHECK(f_off.howl == 50);
    CHECK(f_off.blind == 4);
    CHECK(f_off.ignore_target_ac);
    CHECK(f_off.minus_target_def == 50);
    CHECK(f_off.prevent_heal);
    CHECK(f_off.freeze_bonus == 3);
    CHECK(f_off.slow_pct == 40);
    CHECK(f_off.demon_ed == 100);
    CHECK(f_off.undead_ed == 100);
    CHECK(f_off.demon_ar == 200);
    CHECK(f_off.undead_ar == 200);
    CHECK(f_off.crushing == 80);    // 8 * 80 / 8
    CHECK(f_off.deadly == 80);      // 8 * 80 / 8
    CHECK(f_off.open_wounds == 80); // 8 * 80 / 8
    std::puts("  OK: off-hand claw offensive mods DO apply when Shadow swings off-hand");

    // Non-weapon gear (gloves) and non-weapon slot 5 (shield) MUST remain shared.
    Item gloves;
    gloves.code = "lgl";
    gloves.location = item_location::kEquipped;
    gloves.slot = body_location::kGloves;
    gloves.quality = 2;
    gloves.identified = true;
    gloves.durability = 12;
    gloves.max_durability = 12;
    gloves.props = { {kSlowTarget, 0, 20}, {kPreventHeal, 0, 1} };
    pet.shadow_gear->items.push_back(gloves);
    w.fight.rebuild_shadow_hands(pet);
    const auto f_main2 = w.fight.shadow_fighter(pet, false, false);
    const auto f_kick2 = w.fight.shadow_fighter(pet, true, false);
    CHECK(f_main2.slow_pct == 20 && f_main2.prevent_heal);
    CHECK(f_kick2.slow_pct == 20 && f_kick2.prevent_heal);
    std::puts("  OK: Shadow gloves continue to share Slow & PMH with main-hand and kick");

    Item shield;
    shield.code = "buc";
    shield.location = item_location::kEquipped;
    shield.slot = body_location::kLeftArm;
    shield.quality = 2;
    shield.identified = true;
    shield.durability = 12;
    shield.max_durability = 12;
    shield.props = { {kSlowTarget, 0, 15} };
    pet.shadow_gear->items = {main_claw, shield, gloves};
    w.fight.rebuild_shadow_hands(pet);
    const auto f_shield = w.fight.shadow_fighter(pet, false, false);
    CHECK(f_shield.slow_pct == 35);
    std::puts("  OK: non-weapon shield in slot 5 is NOT stripped (kind==2 guard)");

    std::puts("PASS: Shadow dual-claw off-hand weapon isolation verified on real LoD 1.14d MPQs");
    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL: %s\n", e.what());
    return 1;
}
