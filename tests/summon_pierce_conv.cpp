// SPDX-License-Identifier: GPL-3.0-or-later
// Verify two LoD 1.14d rules:
// 1. Poison Creeper (Druid summon) does NOT inherit the Druid's -Enemy Poison Resist (stat 336).
// 2. Monster Conviction (-Defense%, stat 171) floors defender defense at >= 0.
#include <combat.hpp>
#include <gamedata_load.hpp>
#include <world.hpp>

#include <cstdio>
#include <stdexcept>
#include <string>

using namespace d2d::game;
using namespace d2d::d2s;
namespace rules = d2d::rules;

#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("summon_pierce_conv line ") + std::to_string(__LINE__) + ": " #x); } while (0)

int main(int argc, char** argv) try {
    if (argc != 2) return 1;
    setenv("D2D_SERIAL_LOADING", "1", 1);
    auto gd = load_game_data(argv[1], std::filesystem::path(argv[1]) / "LODPatch_114d.exe", 3, false);
    CHECK(gd.has_value());

    rules::Rng rng{21};
    auto made = new_character(*gd, kDruid, "VineDruid", false, true, rng);
    World w(&*gd, -1, -1);
    w.character.header = made.header;
    w.character.stats = made.stats;
    w.character.character_class = kDruid;
    w.character.name = made.header.name;
    w.new_game();

    // Give Druid Death's Web-like -50% Enemy Poison Resist
    Item wand;
    wand.code = "wnd";
    wand.location = item_location::kEquipped;
    wand.slot = body_location::kRightArm;
    wand.quality = 2;
    wand.identified = true;
    wand.durability = 15;
    wand.max_durability = 15;
    wand.props = {{kPassivePoisonPierce, 0, 50}};
    w.character.items = {wand};
    w.fight.update_fighters(0);
    CHECK(w.fight.pierce()[3] == 50);

    // Spawn a monster right next to player with 50% poison res
    const int ztype = gd->monsters.row("zombie1");
    CHECK(ztype >= 0);
    Monster z = make_monster(*gd, ztype, w.player.x, w.player.y, rng, 0);
    z.boss_res = {0, 0, 0, 0, 0, 0};
    z.stats.hit_points = z.hit_points = 10000;
    w.fight.add_monster(z);

    // Test Poison Creeper tick via pet.aura_next == 0
    int pc_skill = -1;
    for (const auto& sk : gd->skills.rows) {
        if (sk.srvdofunc == d2d::rules::ServerDoFunction::kVine && sk.etype == 3) { pc_skill = sk.id; break; }
    }
    CHECK(pc_skill >= 0);
    Fight::Pet pet;
    pet.skill = pc_skill;
    pet.where = w.level;
    pet.aura_next = 0;
    pet.monster = make_monster(*gd, gd->monsters.row(gd->skills.get(pc_skill)->summon), w.player.x, w.player.y, rng, 0);
    pet.monster.stats.level = 10;
    pet.monster.stats.hit_points = pet.monster.hit_points = 100;
    pet.monster.unit.x = w.player.x;
    pet.monster.unit.y = w.player.y;

    // Compare expected damage with pierce=0 vs pierce=50 directly on the same skill/level
    const auto* skill_row = gd->skills.get(pc_skill);
    CHECK(skill_row != nullptr);
    const auto dmg = rules::missile_damage(gd->skills, *skill_row, w.fight.calc_env(), 10);
    const auto tgt = w.fight.target_of(0);
    rules::Rng r0{7}, r1{7};
    const int with_zero = rules::missile_blow(dmg, tgt, {}, r0).poison;
    const int with_50 = rules::missile_blow(dmg, tgt, {0, 0, 0, 50}, r1).poison;
    CHECK(tgt.res[5] < 100 && with_50 > with_zero);

    pet.cast = pc_skill;
    pet.target = 0;
    w.fight.pets.push_back(pet);
    w.fight.monsters[0].poison_rate = 0;
    w.fight.monsters[0].poison_until = 0;
    w.fight.pet_cast(w.fight.pets.back(), 1000, {});
    const double applied_rate = w.fight.monsters[0].poison_rate;
    CHECK(applied_rate > 0);
    // Expected poison rate corresponds to zero pierce, NOT 50 pierce!
    const double duration_s = double(w.fight.monsters[0].poison_until - 1000) / 1000.0;
    const double total_applied = applied_rate * duration_s;
    CHECK(w.fight.monsters[0].poison_until > 1000);
    // At 50% poison res, zero pierce deals half of res=0; 50% pierce deals DOUBLE that!
    CHECK(total_applied > 0 && total_applied <= double(with_zero) * 1.05 && total_applied < double(with_50) * 0.75);
    std::puts("  OK: Poison Creeper ignores Druid player's -50% Enemy Poison Resist");

    // 2. Monster Conviction (-Defense%) floors player defense at >= 0
    w.character.panel.defense = 100;
    w.fight.update_fighters(2000);
    auto conv_mon = make_monster(*gd, ztype, w.player.x, w.player.y, rng, 0);
    conv_mon.aura = gd->skills.by_name.contains("Conviction") ? gd->skills.by_name.at("Conviction") : throw std::runtime_error("no Conviction");
    conv_mon.aura_lvl = 25; // > -90% defense
    w.fight.monsters.clear();
    w.fight.add_monster(conv_mon);
    std::vector<Foe> foes;
    Foe foe;
    foe.x = w.player.x; foe.y = w.player.y; foe.alive = true;
    foe.fighter.defense = 100;
    foes.push_back(foe);
    w.fight.monster_auras(foes, 2000);
    CHECK(foes[0].fighter.defense >= 0);
    std::puts("  OK: monster Conviction floors defender defense at >= 0");

    std::puts("PASS: Poison Creeper pierce isolation and Conviction defense floor verified on real LoD 1.14d MPQs");
    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL: %s\n", e.what());
    return 1;
}
