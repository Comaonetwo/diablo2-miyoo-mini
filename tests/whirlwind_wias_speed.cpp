// SPDX-License-Identifier: GPL-3.0-or-later
// Verify LoD 1.14d Whirlwind attack speed rules:
// 1. Off-weapon IAS (gloves/amulet) does not speed up WW hit checks.
// 2. Chill does not slow down WW hit checks.
// 3. On-weapon IAS (WIAS) does speed up WW hit checks.
// 4. Dual-wielding advances each weapon on its own independent WIAS - WSM timer.
#include <combat.hpp>
#include <d2s_items.hpp>
#include <fight.hpp>
#include <gamedata.hpp>
#include <gamedata_load.hpp>
#include <skills.hpp>
#include <world.hpp>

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

d2d::d2s::Item make_item(const char* code, std::uint8_t slot, std::vector<d2d::d2s::ItemProp> props = {}) {
    d2d::d2s::Item item;
    item.code = code;
    item.quality = 2;
    item.location = d2d::d2s::item_location::kEquipped;
    item.slot = slot;
    item.identified = true;
    item.durability = 50;
    item.max_durability = 50;
    item.props = std::move(props);
    return item;
}
}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) return 2;
    setenv("D2D_SERIAL_LOADING", "1", 1);
    auto gd_opt = d2d::game::load_game_data(argv[1], std::filesystem::path(argv[1]) / "LODPatch_114d.exe", 3, false);
    REQ(gd_opt.has_value());
    auto& gd = *gd_opt;

    int ww_id = -1;
    for (int i = 0; i < int(gd.skills.rows.size()); ++i) {
        if (gd.skills.rows[std::size_t(i)].srvdofunc == d2d::rules::ServerDoFunction::kWhirlwind) {
            ww_id = i;
            break;
        }
    }
    REQ(ww_id > 0);
    const auto* ww = gd.skills.get(ww_id);
    REQ(ww != nullptr);

    struct Result {
        std::uint32_t main_gap_ms = 0;
        std::uint32_t off_gap_ms = 0;
        int wias_main = 0;
        int wias_off = 0;
        int total_ias = 0;
    };

    auto run_case = [&](const std::vector<d2d::d2s::Item>& items, bool is_chilled) -> Result {
        d2d::game::World world(&gd, 0, 0);
        auto& ch = world.character;
        ch.character_class = d2d::d2s::kBarbarian;
        ch.header.cls = d2d::d2s::kBarbarian;
        ch.header.status |= 0x20u; // expansion
        ch.header.name = "WwSpeed";
        ch.stats.values[d2d::d2s::kLevel] = 80;
        ch.stats.values[d2d::d2s::kStr] = 150;
        ch.stats.values[d2d::d2s::kDex] = 150;
        ch.stats.values[d2d::d2s::kMaxLife] = 2000 << 8;
        ch.stats.values[d2d::d2s::kLife] = 2000 << 8;
        ch.stats.values[d2d::d2s::kMaxMana] = 500 << 8;
        ch.stats.values[d2d::d2s::kMana] = 500 << 8;
        ch.items = items;
        world.new_game();

        auto& fight = world.fight;
        fight.update_fighters(1000);
        if (is_chilled) {
            fight.chilled = 10000;
        }
        fight.swing_skill = ww_id;
        fight.start_move(*ww, 1000);
        fight.move_event(*ww, 1000);
        Result r;
        r.main_gap_ms = fight.whirl_next - 1000;
        r.off_gap_ms = fight.whirl_next_off - 1000;
        r.wias_main = fight.player_combat.weapon_ias;
        r.wias_off = fight.player_offhand.weapon_ias;
        r.total_ias = fight.player_combat.ias;
        return r;
    };

    // 1. Off-weapon IAS (gloves +40, amulet +40) must NOT change WW gap.
    const auto bare = run_case({ make_item("2ax", d2d::d2s::body_location::kRightArm) }, false);
    const auto offgear = run_case({
        make_item("2ax", d2d::d2s::body_location::kRightArm),
        make_item("tgl", d2d::d2s::body_location::kGloves, { { d2d::d2s::kFasterAttackRate, 0, 40 } }),
        make_item("amu", d2d::d2s::body_location::kNeck, { { d2d::d2s::kFasterAttackRate, 0, 40 } }),
    }, false);
    REQ(bare.wias_main == 0);
    REQ(offgear.wias_main == 0);
    REQ(offgear.total_ias == 80);
    REQ(offgear.main_gap_ms == bare.main_gap_ms);

    // 2. Chill must NOT slow WW gap.
    const auto chilled = run_case({ make_item("2ax", d2d::d2s::body_location::kRightArm) }, true);
    REQ(chilled.main_gap_ms == bare.main_gap_ms);

    // 3. On-weapon IAS (+60% WIAS) MUST speed up WW gap.
    const auto wias60 = run_case({
        make_item("2ax", d2d::d2s::body_location::kRightArm, { { d2d::d2s::kFasterAttackRate, 0, 60 } }),
    }, false);
    REQ(wias60.wias_main == 60);
    REQ(wias60.main_gap_ms < bare.main_gap_ms);

    // 4. Dual-wielding fast main hand (7cr Phase Blade +40 WIAS) and slow off-hand (2ax, 0 WIAS):
    // each weapon advances on its own independent timer.
    const auto dw = run_case({
        make_item("7cr", d2d::d2s::body_location::kRightArm, { { d2d::d2s::kFasterAttackRate, 0, 40 } }),
        make_item("2ax", d2d::d2s::body_location::kLeftArm),
    }, false);
    REQ(dw.wias_main == 40);
    REQ(dw.wias_off == 0);
    REQ(dw.main_gap_ms > 0 && dw.off_gap_ms > 0);
    REQ(dw.main_gap_ms < dw.off_gap_ms);

    std::cout << "ww_id=" << ww_id
              << " bare=" << bare.main_gap_ms << "ms"
              << " offgear=" << offgear.main_gap_ms << "ms"
              << " chill=" << chilled.main_gap_ms << "ms"
              << " wias60=" << wias60.main_gap_ms << "ms"
              << " dw_main=" << dw.main_gap_ms << "ms"
              << " dw_off=" << dw.off_gap_ms << "ms\n";
    return 0;
}
