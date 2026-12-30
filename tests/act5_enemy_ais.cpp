// SPDX-License-Identifier: GPL-3.0-or-later
// Verify the 9 newly traced Act V / Act II monster AIs (55+ MonStats rows)
// are recognized by traced_ai() and emit valid MonAct actions on real MPQ rows.
#include <ai.hpp>
#include <gamedata_load.hpp>
#include <monsters.hpp>

#include <cstdio>
#include <stdexcept>
#include <string>

using namespace d2d::game;
namespace rule = d2d::rules;

#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("act5_enemy_ais line ") + std::to_string(__LINE__) + ": " #x); } while (0)

int main(int argc, char** argv) try {
    if (argc < 2) return 1;
    setenv("D2D_SERIAL_LOADING", "1", 1);
    auto data = load_game_data(argv[1], std::filesystem::path(argv[1]) / "LODPatch_114d.exe", 3, false);
    CHECK(data);
    const auto& d = *data;

    // 1. All 9 AIs must be registered in traced_ai().
    for (const char* ai : {"Succubus", "ClawViperEx", "SiegeBeast", "DeathMauler", "ReanimatedHorde",
                           "SuicideMinion", "Minion", "QuillMother", "FlyingScimitar"}) {
        CHECK(rule::traced_ai(ai));
    }

    // 2. Drive real MPQ monsters through monster_think() across melee and ranged distances.
    const char* rows[] = {"succubus1", "clawviper6", "siegebeast1", "deathmauler1",
                          "reanimatedhorde1", "suicideminion1", "minion1", "quillbear1", "flyingscimitar"};
    for (const char* id : rows) {
        const int r = d.monsters.row(id);
        CHECK(r >= 0);
        const auto& t = d.monsters.types[std::size_t(r)];
        const auto& df = t.diff[0];
        bool saw_action = false;
        for (int dist : {1, 6, 12}) {
            for (unsigned seed = 1; seed <= 25; ++seed) {
                int st = 0, st2 = 0, st3 = 0, pace = 0;
                rule::ThinkIn in;
                in.aip = df.aip;
                in.dist = dist;
                in.in_melee = (dist <= 1);
                in.line_clear = true;
                in.usable = true;
                in.life_pct = 100;
                in.state = &st; in.state2 = &st2; in.state3 = &st3; in.pace = &pace;
                for (std::size_t k = 0; k < 4; ++k) in.skill[k] = !t.skill[k].empty();
                rule::Rng rng{seed};
                const auto act = rule::mon_think(t.ai_name, in, rng, [](int, bool) { return true; });
                CHECK(act.act != rule::MonAct::untraced);
                if (act.act != rule::MonAct::none && act.act != rule::MonAct::idle) saw_action = true;
                // SuicideMinion detonates (die) in melee and approaches at range.
                if (t.ai_name == "SuicideMinion" && dist == 1) CHECK(act.act == rule::MonAct::die);
            }
        }
        CHECK(saw_action);
        std::printf("  AI OK: %-18s (%s)\n", id, t.ai_name.c_str());
    }

    // 3. Drive live monster_update() on Succubus + SiegeBeast + ReanimatedHorde in an open arena.
    Level arena;
    arena.id = 110;
    arena.ds1 = d2d::ds1::Map(64, 64, 0, 1);
    arena.walk.resize(64 * 5 * 64 * 5);
    for (const char* id : {"succubus1", "siegebeast1", "reanimatedhorde1", "minion1"}) {
        rule::Rng rng{99};
        Monster m = make_monster(d, d.monsters.row(id), 20.f, 20.f, rng, 0);
        m.id = 100; m.aware = true;
        std::vector<Foe> foes(1);
        foes[0].x = 26.f; foes[0].y = 20.f; foes[0].alive = true;
        std::vector<Missile> missiles;
        std::vector<Monster> pack{m};
        const float x0 = m.unit.x;
        for (std::uint32_t ts = 1000; ts <= 2600; ts += 40)
            monster_update(d, arena, m, foes, rng, ts, 0.04f, {}, missiles, pack);
        // Active behavior: either moved toward/away from target, entered a skill/attack mode, or fired a missile.
        CHECK(m.unit.x != x0 || m.mode != "NU" || !missiles.empty());
    }

    std::puts("PASS: 9 Act V/II monster AIs (55+ rows) active in think() and monster_update()");
    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL: %s\n", e.what());
    return 1;
}
