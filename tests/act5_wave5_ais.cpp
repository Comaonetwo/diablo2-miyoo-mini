// SPDX-License-Identifier: GPL-3.0-or-later
// Verify PutridDefiler (5 rows, Impregnate -> painworm1 capped at 4),
// ElementalBeast (4 rows), and BaalTaunt (1 row) on real LoD 1.14d MPQs.
#include <ai.hpp>
#include <gamedata_load.hpp>
#include <monsters.hpp>

#include <cstdio>
#include <stdexcept>
#include <string>

using namespace d2d::game;
namespace rule = d2d::rules;

#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("act5_wave5_ais line ") + std::to_string(__LINE__) + ": " #x); } while (0)

int main(int argc, char** argv) try {
    if (argc != 2) return 1;
    setenv("D2D_SERIAL_LOADING", "1", 1);
    auto data = load_game_data(argv[1], std::filesystem::path(argv[1]) / "LODPatch_114d.exe", 3, false);
    CHECK(data);
    const auto& d = *data;

    for (const char* ai : {"PutridDefiler", "ElementalBeast", "BaalTaunt"})
        CHECK(rule::traced_ai(ai));

    for (const char* id : {"putriddefiler1", "putriddefiler5", "firebeast", "iceglobe", "lightningbeast", "poisonorb", "baaltaunt"}) {
        const int r = d.monsters.row(id);
        CHECK(r >= 0);
        const auto& t = d.monsters.types[std::size_t(r)];
        bool saw_act = false;
        for (int dist : {1, 8, 16}) {
            for (unsigned seed = 1; seed <= 200; ++seed) {
                int st = 0, st2 = 0, st3 = 0, pace = 0;
                rule::ThinkIn in;
                in.aip = t.diff[0].aip;
                in.dist = dist;
                in.in_melee = (dist <= 1);
                in.line_clear = true;
                in.skill = {true, false, false};
                in.state = &st; in.state2 = &st2; in.state3 = &st3; in.pace = &pace;
                rule::Rng rng{seed};
                const auto act = rule::mon_think(t.ai_name, in, rng, [](int, bool) { return false; });
                if (act.act != rule::MonAct::none && act.act != rule::MonAct::idle) saw_act = true;
            }
        }
        CHECK(saw_act);
        std::printf("  AI OK: %-16s (%s)\n", id, t.ai_name.c_str());
    }

    // Impregnate spawns painworm1 linked via ai_command and stops at cap 4.
    Level arena;
    arena.id = 128;
    arena.ds1 = d2d::ds1::Map(64, 64, 0, 1);
    arena.walk.resize(64 * 5 * 64 * 5);
    decltype(arena.rooms)::value_type rm{}; rm.x = 0; rm.y = 0; rm.width = 64; rm.height = 64;
    arena.rooms.push_back(rm);

    rule::Rng rng{42};
    const int defiler_row = d.monsters.row("putriddefiler1");
    const int worm_row = d.monsters.row("painworm1");
    CHECK(defiler_row >= 0 && worm_row >= 0);
    Monster m = make_monster(d, defiler_row, 20.f, 20.f, rng, 0);
    m.id = 300; m.aware = true;
    m.skill = d.skills.by_name.at("Impregnate");
    set_mode(d, m, "S1", 1000);
    m.struck = false;
    std::vector<Foe> foes(1); foes[0].x = 24.f; foes[0].y = 20.f; foes[0].alive = true;
    std::vector<Missile> missiles;
    std::vector<Monster> pack{m};
    std::vector<Monster> born;
    for (std::uint32_t ts = 1000; ts <= 4000; ts += 40)
        monster_update(d, arena, m, foes, rng, ts, 0.04f, {}, missiles, pack, &born);
    CHECK(!born.empty());
    CHECK(born.front().type == worm_row);
    CHECK(born.front().ai_command == m.id);
    std::printf("  OK: PutridDefiler Impregnate spawned painworm1 linked to id=%d\n", m.id);

    // Cap check: with 4 living linked worms, Impregnate must NOT spawn a 5th.
    for (int i = 0; i < 4; ++i) {
        Monster w = make_monster(d, worm_row, 21.f + float(i), 20.f, rng, 0);
        w.id = 310 + i; w.ai_command = m.id;
        pack.push_back(w);
    }
    born.clear();
    m.skill = d.skills.by_name.at("Impregnate");
    set_mode(d, m, "S1", 5000);
    m.struck = false;
    for (std::uint32_t ts = 5000; ts <= 8000; ts += 40)
        monster_update(d, arena, m, foes, rng, ts, 0.04f, {}, missiles, pack, &born);
    CHECK(born.empty());
    std::puts("  OK: PutridDefiler Impregnate respects 4-worm cap");

    std::puts("PASS: PutridDefiler, ElementalBeast, and BaalTaunt verified on real LoD 1.14d MPQs");
    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL: %s\n", e.what());
    return 1;
}
