// SPDX-License-Identifier: GPL-3.0-or-later
// Verify LoD 1.14d 1or2handed sword damage (Colossus Blade, Claymore, Bastard Sword, etc.):
//   - Wielded alone (no shield or second weapon), Fight::player_fighter() uses
//     Weapons.txt 2handmindam..2handmaxdam.
//   - Wielded with a shield or second weapon in the other hand slot, it uses
//     1H mindam..maxdam.
#include <cassert>
#include <cstdio>
#include <filesystem>
#include <iostream>

#include <fight.hpp>
#include <gamedata_load.hpp>
#include <world.hpp>

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "usage: d2-two-handed-sword-grip-test <game-data-dir>\n";
        return 2;
    }
    const std::filesystem::path data_dir(argv[1]);
    auto gd_opt = d2d::game::load_game_data(data_dir, data_dir / "LODPatch_114d.exe", 3, false);
    assert(gd_opt && "load_game_data failed");
    auto& gd = *gd_opt;

    const auto& cb_base = gd.rules.item_base.at("7gd");   // Colossus Blade
    const auto& cb_desc = gd.item_desc.at("7gd");
    const auto& cb_info = gd.rules.item_info.at("7gd");
    std::printf("7gd (Colossus Blade): 1H=%d-%d 2H=%d-%d two_handed=%d one_or_two=%d\n",
                cb_base.mindam, cb_base.maxdam, cb_base.min_2h, cb_base.max_2h,
                int(cb_info.two_handed), int(cb_info.one_or_two));
    assert(cb_info.two_handed && cb_info.one_or_two);
    assert(cb_base.mindam == cb_desc.dam[0] && cb_base.maxdam == cb_desc.dam[1]);
    assert(cb_base.min_2h == cb_desc.dam[2] && cb_base.max_2h == cb_desc.dam[3]);
    assert(cb_base.min_2h > cb_base.mindam && cb_base.max_2h > cb_base.maxdam);

    // 1. Direct make_fighter(): 2H grip vs 1H grip
    {
        d2d::d2s::Item cb{};
        cb.code = "7gd";
        cb.quality = 2;
        d2d::rules::StatSum sum{}, wsum{};
        d2d::d2s::Stats st{};
        st.values[d2d::d2s::kLevel] = 85;
        st.values[d2d::d2s::kStr] = 0;
        st.values[d2d::d2s::kDex] = 0;
        d2d::rules::ClassGains gains{};
        const auto f_1h = d2d::rules::make_fighter(gd.rules, &cb, nullptr, sum, wsum, st, gains, 0, {}, nullptr, false, false);
        const auto f_2h = d2d::rules::make_fighter(gd.rules, &cb, nullptr, sum, wsum, st, gains, 0, {}, nullptr, false, true);
        std::printf("make_fighter 7gd: 1H=%d-%d 2H=%d-%d\n", f_1h.min, f_1h.max, f_2h.min, f_2h.max);
        assert(f_1h.min == cb_base.mindam && f_1h.max == cb_base.maxdam);
        assert(f_2h.min == cb_base.min_2h && f_2h.max == cb_base.max_2h);
    }

    // 2. Real Fight::player_fighter(): Barbarian solo sword vs sword+shield vs dual-wield
    {
        d2d::game::World world(&gd, 10, 10);
        world.character.character_class = d2d::d2s::kBarbarian;
        world.character.stats.values[d2d::d2s::kLevel] = 85;
        world.character.stats.values[d2d::d2s::kStr] = 0;
        world.character.stats.values[d2d::d2s::kDex] = 0;
        world.character.items.clear();

        d2d::d2s::Item cb{};
        cb.code = "7gd";
        cb.quality = 2;
        cb.location = d2d::d2s::item_location::kEquipped;
        cb.slot = d2d::d2s::body_location::kRightArm;
        world.character.items.push_back(cb);

        const auto solo = world.fight.player_fighter(nullptr, nullptr, nullptr, nullptr, d2d::d2s::body_location::kRightArm, false);
        std::printf("player_fighter solo 7gd: %d-%d\n", solo.min, solo.max);
        assert(solo.min == cb_base.min_2h && solo.max == cb_base.max_2h);

        d2d::d2s::Item sh{};
        sh.code = "buc";   // Buckler
        sh.quality = 2;
        sh.location = d2d::d2s::item_location::kEquipped;
        sh.slot = d2d::d2s::body_location::kLeftArm;
        world.character.items.push_back(sh);

        const auto with_shield = world.fight.player_fighter(nullptr, nullptr, nullptr, nullptr, d2d::d2s::body_location::kRightArm, false);
        std::printf("player_fighter 7gd+shield: %d-%d\n", with_shield.min, with_shield.max);
        assert(with_shield.min == cb_base.mindam && with_shield.max == cb_base.maxdam);

        // Dual-wield two Colossus Blades: main hand MUST use 1H damage.
        world.character.items.back() = cb;
        world.character.items.back().slot = d2d::d2s::body_location::kLeftArm;
        const auto dual = world.fight.player_fighter(nullptr, nullptr, nullptr, nullptr, d2d::d2s::body_location::kRightArm, false);
        std::printf("player_fighter dual 7gd: %d-%d\n", dual.min, dual.max);
        assert(dual.min == cb_base.mindam && dual.max == cb_base.maxdam);
    }

    std::puts("PASS: 1or2handed sword 2H/1H grip damage verified on 1.14d MPQs");
    return 0;
}
