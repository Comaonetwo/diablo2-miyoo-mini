// SPDX-License-Identifier: GPL-3.0-or-later
// Regression test for VampireFirewall (srvdofunc 24), VampireMeteor (srvdofunc 28),
// and SpiderLay root (laid_until velocity 0 instead of 10% creep).
#include <ai.hpp>
#include <gamedata_load.hpp>
#include <world.hpp>

#include <cstdio>
#include <stdexcept>
#include <string>

using namespace d2d::game;
namespace rule = d2d::rules;

#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("vampire_spiderlay_ai line ") + std::to_string(__LINE__) + ": " #x); } while (0)

int main(int argc, char** argv) try {
    if (argc < 2) return 1;
    setenv("D2D_SERIAL_LOADING", "1", 1);
    auto data = load_game_data(argv[1], std::filesystem::path(argv[1]) / "LODPatch_114d.exe", 3, false);
    CHECK(data);
    const auto& d = *data;

    Level arena;
    arena.id = 74;
    arena.ds1 = d2d::ds1::Map(64, 64, 0, 1);
    arena.walk.resize(64 * 5 * 64 * 5);

    const int fw_id = d.skills.by_name.at("VampireFirewall");
    const int mt_id = d.skills.by_name.at("VampireMeteor");
    const int vamp_row = d.monsters.row("vampire1");
    CHECK(fw_id >= 0 && mt_id >= 0 && vamp_row >= 0);

    // 1. VampireFirewall casts vampirefirewallmaker + vampirefirewall burner at skill_x/skill_y.
    {
        rule::Rng rng{11};
        Monster m = make_monster(d, vamp_row, 20.f, 20.f, rng, 0);
        m.id = 42; m.aware = true; m.skill = fw_id;
        m.skill_x = 24 * 5; m.skill_y = 20 * 5;
        m.mode = "SC"; m.unit.mode_ms = 1000; m.mode_until = 2000; m.struck = false;
        std::vector<Foe> foes(1);
        foes[0].x = 24.f; foes[0].y = 20.f; foes[0].alive = true;
        foes[0].fighter.res.fill(0);
        std::vector<Missile> missiles;
        std::vector<Monster> pack{m};
        monster_update(d, arena, m, foes, rng, 1800, 0.04f, {}, missiles, pack);
        bool saw_maker = false, saw_fire = false;
        for (const auto& ms : missiles) {
            if (ms.info && ms.info->name == "vampirefirewallmaker") saw_maker = true;
            if (ms.info && ms.info->name == "vampirefirewall") saw_fire = true;
        }
        CHECK(saw_maker && saw_fire);
    }

    // 2. VampireMeteor spawns vampiremeteorcenter, then explodes on expiry into vampiremeteorfire + deals fire damage.
    {
        rule::Rng rng{22};
        Monster m = make_monster(d, vamp_row, 20.f, 20.f, rng, 0);
        m.id = 43; m.aware = true; m.skill = mt_id;
        m.skill_x = 24 * 5; m.skill_y = 20 * 5;
        m.mode = "SC"; m.unit.mode_ms = 1000; m.mode_until = 2000; m.struck = false;
        std::vector<Foe> foes(1);
        foes[0].x = 24.1f; foes[0].y = 20.1f; foes[0].alive = true;
        foes[0].fighter.res.fill(0);
        std::vector<Missile> missiles;
        std::vector<Monster> pack{m};
        monster_update(d, arena, m, foes, rng, 1800, 0.04f, {}, missiles, pack);
        CHECK(missiles.size() == 1 && missiles[0].info && missiles[0].info->name == "vampiremeteorcenter");
        CHECK(missiles[0].min > 0 && missiles[0].row.has_value());
        const std::uint32_t impact_ms = missiles[0].dies;
        missiles_update(arena, missiles, foes, rng, impact_ms,
                        [](float, float) { return std::vector<std::array<int, 4>>{}; },
                        [](Missile&) { return false; }, [](int) { return true; });
        CHECK(foes[0].damage > 0);
        CHECK(!missiles.empty());
        bool saw_burn = false;
        for (const auto& ms : missiles) if (ms.info && ms.info->name == "vampiremeteorfire") saw_burn = true;
        CHECK(saw_burn);
    }

    // 3. SpiderLay roots monster (zero movement while laid_until > now_ms).
    {
        const int sp_row = d.monsters.row("arach1");
        CHECK(sp_row >= 0);
        rule::Rng rng{33};
        Monster m = make_monster(d, sp_row, 20.f, 20.f, rng, 0);
        m.id = 44; m.aware = true; m.laid_until = 5000;
        m.unit.walking = true; m.unit.path = {{25.f, 20.f}};
        m.mode = "WL"; m.mode_until = 0; m.next_act = 0;
        std::vector<Foe> foes(1);
        foes[0].x = 28.f; foes[0].y = 20.f; foes[0].alive = true;
        std::vector<Missile> missiles;
        std::vector<Monster> pack{m};
        const float x0 = m.unit.x, y0 = m.unit.y;
        for (std::uint32_t t = 1000; t <= 1400; t += 40)
            monster_update(d, arena, m, foes, rng, t, 0.04f, {}, missiles, pack);
        if (m.unit.x != x0 || m.unit.y != y0) std::fprintf(stderr, "DEBUG moved (%.3f,%.3f) -> (%.3f,%.3f) mode=%.*s\n", x0, y0, m.unit.x, m.unit.y, int(m.mode.size()), m.mode.data()); CHECK(m.unit.x == x0 && m.unit.y == y0);
    }

    std::puts("PASS: VampireFirewall, VampireMeteor (impact+burn ring), and SpiderLay root verified");
    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL: %s\n", e.what());
    return 1;
}
