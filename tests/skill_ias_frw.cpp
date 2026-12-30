// SPDX-License-Identifier: GPL-3.0-or-later
#include <combat.hpp>
#include <fight.hpp>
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

    // 1. Pure LoD 1.14d formula verification:
    //    item IAS=40 (EIAS=120*40/160=30) + skill IAS=40 => EIAS=70 (NOT 120*80/200=48!)
    const int sep_ticks = d2d::rules::attack_ticks(16, 256, 40, 0, 40);
    const int merged_ticks = d2d::rules::attack_ticks(16, 256, 80, 0, 0);
    std::cout << "  attack_ticks(ias=40,sias=40)=" << sep_ticks
              << " vs merged(ias=80,sias=0)=" << merged_ticks << "\n";
    REQ(sep_ticks == 10);      // ceil(16*256 / (256*170/100)) = 10
    REQ(merged_ticks == 11);   // ceil(16*256 / (256*148/100)) = 11
    REQ(sep_ticks < merged_ticks);

    //    item FRW=40 (eff=150*40/190=31) + skill FRW=40 => 71 (NOT 150*80/230=52!)
    const int sep_frw = d2d::rules::effective_speed(40, 150) + 40;
    const int merged_frw = d2d::rules::effective_speed(80, 150);
    std::cout << "  frw(item=40,skill=40)=" << sep_frw
              << " vs merged(80)=" << merged_frw << "\n";
    REQ(sep_frw == 71);
    REQ(merged_frw == 52);

    // 2. Real World::fight::update_fighters() check with Increased Speed / Burst of Speed!
    auto gd_opt = d2d::game::load_game_data(argv[1], {}, 3);
    REQ(gd_opt.has_value());
    auto& gd = *gd_opt;

    const auto bos_it = gd.skills.by_name.find("Quickness"); // Burst of Speed internal Skills.txt name
    REQ(bos_it != gd.skills.by_name.end());
    const int bos_id = bos_it->second;

    d2d::game::World w(&gd, -1, -1);
    // Add boots with +40% item FRW and gloves with +40% item IAS
    d2d::d2s::Item boots;
    boots.code = "lbt";
    boots.location = d2d::d2s::item_location::kEquipped;
    boots.slot = d2d::d2s::body_location::kFeet;
    boots.durability = 12; boots.max_durability = 12;
    boots.props = { { d2d::d2s::kFasterMoveVelocity, 0, 40 } };
    d2d::d2s::Item gloves;
    gloves.code = "lgl";
    gloves.location = d2d::d2s::item_location::kEquipped;
    gloves.slot = d2d::d2s::body_location::kGloves;
    gloves.durability = 12; gloves.max_durability = 12;
    gloves.props = { { d2d::d2s::kFasterAttackRate, 0, 40 } };
    w.character.items.push_back(boots);
    w.character.items.push_back(gloves);

    // Apply Burst of Speed lvl 10 self-state
    w.fight.self_states.clear();
    w.fight.self_states.push_back({ bos_id, 10, 60000 });
    w.fight.update_fighters(1000);

    std::cout << "  fight: item_ias=" << w.fight.player_combat.ias
              << " sias=" << w.fight.player_combat.sias
              << " item_frw=" << w.fight.player_combat.frw
              << " skill_frw=" << w.fight.player_combat.skill_frw << "\n";
    REQ(w.fight.player_combat.ias == 40);
    REQ(w.fight.player_combat.sias > 0);
    REQ(w.fight.player_combat.frw == 40);
    REQ(w.fight.player_combat.skill_frw > 0);

    std::cout << "PASS skill_ias_frw\n";
    return 0;
}
