// SPDX-License-Identifier: GPL-3.0-or-later
#include <combat.hpp>
#include <gamedata_load.hpp>

#include <cstdlib>
#include <iostream>
#include <vector>

namespace {
void require(bool cond, const char* expr, int line) {
    if (!cond) {
        std::cerr << "FAIL line " << line << ": " << expr << "\n";
        std::exit(1);
    }
}
#define REQ(x) require((x), #x, __LINE__)

d2d::d2s::Item eq(const char* code, int slot, int flags = 0) {
    d2d::d2s::Item it;
    it.code = code;
    it.location = d2d::d2s::item_location::kEquipped;
    it.slot = slot;
    it.flags = flags;
    return it;
}
}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) return 2;
    auto gd_opt = d2d::game::load_game_data(argv[1], {}, 3);
    REQ(gd_opt.has_value());
    const auto& t = gd_opt->rules;
    namespace bl = d2d::d2s::body_location;

    // Verify Armor.txt speed weights directly from LoD 1.14d MPQs.
    const int p_qui = d2d::rules::equipped_weight_penalty(t, { eq("qui", bl::kTorso) }); // Quilted Armor (light)
    const int p_chn = d2d::rules::equipped_weight_penalty(t, { eq("chn", bl::kTorso) }); // Chain Mail (medium)
    const int p_plt = d2d::rules::equipped_weight_penalty(t, { eq("plt", bl::kTorso) }); // Plate Mail (heavy)
    const int p_tow = d2d::rules::equipped_weight_penalty(t, { eq("tow", bl::kLeftArm) }); // Tower Shield (heavy)
    const int p_both = d2d::rules::equipped_weight_penalty(t, { eq("plt", bl::kTorso), eq("tow", bl::kLeftArm) });
    std::cout << "  penalties: qui=" << p_qui << " chn=" << p_chn << " plt=" << p_plt
              << " tow=" << p_tow << " plt+tow=" << p_both << "\n";
    REQ(p_qui == 0);
    REQ(p_chn == 5);
    REQ(p_plt == 10);
    REQ(p_tow == 10);
    REQ(p_both == 20);

    // Non-shield weapon in hand slot does NOT count as a shield speed penalty.
    REQ(d2d::rules::equipped_weight_penalty(t, { eq("swd", bl::kRightArm) }) == 0);
    // Inventory/stash armor does NOT count.
    d2d::d2s::Item inv_plt = eq("plt", 0);
    inv_plt.location = d2d::d2s::item_location::kStored;
    inv_plt.panel = d2d::d2s::item_panel::kInventory;
    REQ(d2d::rules::equipped_weight_penalty(t, { inv_plt }) == 0);
    // Broken armor is disabled.
    REQ(d2d::rules::equipped_weight_penalty(t, { eq("plt", bl::kTorso, 0x100) }) == 0);

    // Verify move_speed_pct() flat subtraction & 25% minimum floor.
    REQ(d2d::rules::move_speed_pct(150, 0, 20, 0) == 130);
    REQ(d2d::rules::move_speed_pct(150, 40, 20, 0) == 161); // 150 + 31 - 20
    REQ(d2d::rules::move_speed_pct(100, 0, 20, -70) == 25); // floored at 25%

    std::cout << "PASS armor_speed_penalty\n";
    return 0;
}
