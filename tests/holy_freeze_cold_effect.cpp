// SPDX-License-Identifier: GPL-3.0-or-later
// Verify LoD 1.14d Holy Freeze immunity for monsters with MonStats coldeffect == 0:
// - Death Lords (bloodlord5) have coldeffect=0 in all difficulties -> immune to slow & pulse.
// - Hell Andariel & Hell Bone Fetish have coldeffect=0 -> immune in Hell, slowed in Normal.
// - Normal Fallen / Baal have negative coldeffect -> slowed & damaged by Holy Freeze.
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
    setenv("D2D_SERIAL_LOADING", "1", 1);
    auto gd_opt = d2d::game::load_game_data(argv[1], std::filesystem::path(argv[1]) / "LODPatch_114d.exe", 3, false);
    REQ(gd_opt.has_value());
    auto& gd = *gd_opt;

    int hf_id = -1;
    for (int i = 0; i < int(gd.skills.rows.size()); ++i) {
        if (gd.skills.rows[std::size_t(i)].srvdofunc == d2d::rules::ServerDoFunction::kHolyFreeze) {
            hf_id = i;
            break;
        }
    }
    REQ(hf_id > 0);

    const int bl5 = gd.monsters.row("bloodlord5");
    const int andy = gd.monsters.row("andariel");
    const int fallen = gd.monsters.row("fallen1");
    REQ(bl5 >= 0 && andy >= 0 && fallen >= 0);
    REQ(gd.monsters.types[std::size_t(bl5)].diff[0].cold_effect == 0);
    REQ(gd.monsters.types[std::size_t(andy)].diff[0].cold_effect < 0);
    REQ(gd.monsters.types[std::size_t(andy)].diff[2].cold_effect == 0);
    REQ(gd.monsters.types[std::size_t(fallen)].diff[0].cold_effect < 0);

    auto test_mon = [&](int row, int diff, int& out_speed_pct, int& out_anim_pct, int& out_hp_lost) {
        d2d::game::World world(&gd, 0, 0);
        auto& ch = world.character;
        ch.character_class = d2d::d2s::kPaladin;
        ch.header.cls = d2d::d2s::kPaladin;
        ch.header.status |= 0x20u;
        ch.header.name = "HfTest";
        ch.stats.values[d2d::d2s::kLevel] = 80;
        ch.stats.values[d2d::d2s::kMaxLife] = 2000 << 8;
        ch.stats.values[d2d::d2s::kLife] = 2000 << 8;
        world.new_game();

        d2d::game::Level area;
        area.id = 2;
        area.ds1 = d2d::ds1::Map(48, 48, 0, 1);
        area.walk.assign(240 * 240, 0);
        world.level = &area;

        auto& fight = world.fight;
        fight.player.x = 20.f;
        fight.player.y = 20.f;
        fight.aura = hf_id;
        fight.skill_level = [hf_id](int id) { return id == hf_id ? 20 : 0; };
        fight.skill_base = fight.skill_level;

        auto m = d2d::game::make_monster(gd, row, 21.f, 20.f, fight.rng, diff);
        m.id = 555;
        m.killable = true;
        m.buried = false;
        m.aloft = false;
        m.stats.hit_points = 50000;
        m.hit_points = 50000;
        m.mode = "NU";
        fight.monsters = { m };

        fight.update_fighters(1000);
        for (auto& src : fight.aura_sources) src.next = 0;
        fight.aura_pulse(1000);
        d2d::game::Crowd crowd;
        fight.world(true, 1040, 0.04f, crowd);

        out_speed_pct = fight.monsters[0].speed_pct;
        out_anim_pct = fight.monsters[0].anim_pct;
        out_hp_lost = 50000 - fight.monsters[0].hit_points;
    };

    int sp = 0, an = 0, dm = 0;
    test_mon(bl5, 0, sp, an, dm);
    std::cout << "bloodlord5(norm): speed=" << sp << " anim=" << an << " pulse_dmg=" << dm << "\n";
    REQ(sp == 0 && an == 0 && dm == 0);

    test_mon(andy, 2, sp, an, dm);
    std::cout << "andariel(hell): speed=" << sp << " anim=" << an << " pulse_dmg=" << dm << "\n";
    REQ(sp == 0 && an == 0 && dm == 0);

    test_mon(andy, 0, sp, an, dm);
    std::cout << "andariel(norm): speed=" << sp << " anim=" << an << " pulse_dmg=" << dm << "\n";
    REQ(sp < 0 && an < 0 && dm > 0);

    test_mon(fallen, 0, sp, an, dm);
    std::cout << "fallen1(norm): speed=" << sp << " anim=" << an << " pulse_dmg=" << dm << "\n";
    REQ(sp < 0 && an < 0 && dm > 0);

    std::cout << "ALL HOLY FREEZE COLD-EFFECT CHECKS PASSED\n";
    return 0;
}
