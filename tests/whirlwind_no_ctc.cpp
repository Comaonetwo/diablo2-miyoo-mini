// SPDX-License-Identifier: GPL-3.0-or-later
// Verify LoD 1.14d rule: Whirlwind (srvdofunc kWhirlwind) does not trigger
// Chance-to-Cast on Attack (stat 195 / OnAttack) or on Striking (stat 198 / OnHit),
// while normal Attack (srvdofunc kResolveHit) DOES trigger them.
#include <fight.hpp>
#include <gamedata.hpp>
#include <gamedata_load.hpp>
#include <world.hpp>

#include <cstdlib>
#include <iostream>

namespace {
void require(bool cond, const char* expr, int line) {
    if (!cond) {
        std::cerr << "FAIL line " << line << ": " << expr << "\n";
        std::exit(1);
    }
}
#define REQ(x) require((x), #x, __LINE__)
}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) return 2;
    auto gd_opt = d2d::game::load_game_data(argv[1], {}, 3);
    REQ(gd_opt.has_value());
    auto& gd = *gd_opt;

    int ww_id = -1;
    int atk_id = 0;
    for (int i = 0; i < int(gd.skills.rows.size()); ++i) {
        if (gd.skills.rows[std::size_t(i)].srvdofunc == d2d::rules::ServerDoFunction::kWhirlwind) {
            ww_id = i;
            break;
        }
    }
    REQ(ww_id > 0);
    std::cout << "ww_id=" << ww_id << " atk_id=" << atk_id << "\n";

    d2d::game::World world(&gd, 0, 0);
    auto& ch = world.character;
    ch.character_class = d2d::d2s::kBarbarian;
    ch.header.cls = d2d::d2s::kBarbarian;
    ch.header.status |= 0x20u; // expansion
    ch.header.name = "WwTest";
    ch.stats.values[d2d::d2s::kLevel] = 85;
    ch.stats.values[d2d::d2s::kStr] = 200;
    ch.stats.values[d2d::d2s::kDex] = 200;
    ch.stats.values[d2d::d2s::kMaxLife] = 2000 << 8;
    ch.stats.values[d2d::d2s::kLife] = 2000 << 8;
    ch.stats.values[d2d::d2s::kMaxMana] = 500 << 8;
    ch.stats.values[d2d::d2s::kMana] = 500 << 8;

    d2d::d2s::Item weapon;
    weapon.code = "7cr"; weapon.quality = 2; weapon.identified = true;
    weapon.location = d2d::d2s::item_location::kEquipped;
    weapon.slot = d2d::d2s::body_location::kRightArm;
    weapon.max_durability = 0; weapon.durability = 0;
    // 100% chance to cast level 1 Amplify Damage (skill 66) on Attack (195) AND on Striking (198).
    weapon.props.push_back({ 195, (66 << 6) | 1, 100 });
    weapon.props.push_back({ 198, (66 << 6) | 1, 100 });
    weapon.props.push_back({ d2d::d2s::kIgnoreTargetAc, 0, 1 });
    weapon.props.push_back({ d2d::d2s::kToHit, 0, 5000 });
    ch.items.push_back(weapon);

    world.new_game();
    world.level = &gd.town;
    world.fight.mon_level = &gd.town;

    d2d::game::Monster dummy;
    dummy.id = 9999;
    dummy.type = 1;
    dummy.unit.x = world.player.x + 1.0f;
    dummy.unit.y = world.player.y;
    dummy.stats.level = 1;
    dummy.stats.hit_points = 50000;
    dummy.hit_points = 50000;
    dummy.mode = "NU";
    world.fight.monsters.clear();
    world.fight.monsters.push_back(dummy);
    world.fight.update_fighters(1000);

    // 1. Whirlwind swing MUST NOT trigger OnAttack or OnHit CtC.
    world.fight.attack_mon = 0;
    world.fight.swing_skill = ww_id;
    world.fight.hit(1000, 5.f);
    std::cout << "after WW: hp=" << world.fight.monsters[0].hit_points
              << " curse_skill=" << world.fight.monsters[0].curse.skill
              << " item_casts=" << world.fight.item_casts.size() << "\n";
    REQ(world.fight.monsters[0].hit_points < 50000);
    REQ(world.fight.item_casts.empty());
    REQ(world.fight.monsters[0].curse.skill != 66);

    // 2. Normal Attack swing MUST trigger OnAttack/OnHit CtC.
    world.fight.attack_mon = 0;
    world.fight.swing_skill = atk_id;
    world.fight.hit(1200, 5.f);
    std::cout << "after Normal Attack: hp=" << world.fight.monsters[0].hit_points
              << " curse_skill=" << world.fight.monsters[0].curse.skill
              << " item_casts=" << world.fight.item_casts.size() << "\n";
    REQ(!world.fight.item_casts.empty() || world.fight.monsters[0].curse.skill == 66);

    std::cout << "ALL WHIRLWIND NO-CTC CHECKS PASSED\n";
    return 0;
}
