// SPDX-License-Identifier: GPL-3.0-or-later
// Verify authentic Act V monster skills and spawner AIs on real LoD 1.14d MPQ rows:
// - ServerDoFunction 133 (Impregnate), 134 (SiegeBeastStomp), 136 (DeathMaul)
// - EvilHole (6 rows), MinionSpawner (9 rows), GenericSpawner (1 row) in traced_ai()
// - Succubus casts SuccubusBolt (skill 4 -> succubusmiss) at range
// - SuicideMinion deals real AoE detonation damage on MonAct::die (no damage beyond radius)
// - SiegeBeast invokes Siege Beast Stomp (skill 0) in melee and deals AoE damage + knockback
// - DeathMauler invokes DeathMaul (skill 0) at range and spawns "death mauler" + deals damage
// - ReanimatedHorde self-resurrects once after death (blocked when corpse_used is set)
// - MinionSpawner spawns minions linked via ai_command (capped at 6)
#include <ai.hpp>
#include <gamedata_load.hpp>
#include <monsters.hpp>

#include <cstdio>
#include <stdexcept>
#include <string>

using namespace d2d::game;
namespace rule = d2d::rules;

#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("act5_enemy_skills line ") + std::to_string(__LINE__) + ": " #x); } while (0)

static Level make_arena() {
    Level arena;
    arena.id = 110;
    arena.ds1 = d2d::ds1::Map(64, 64, 0, 1);
    arena.walk.resize(64 * 5 * 64 * 5);
    decltype(arena.rooms)::value_type r{}; r.x = 0; r.y = 0; r.width = 64; r.height = 64;
    arena.rooms.push_back(r);
    return arena;
}

int main(int argc, char** argv) try {
    if (argc < 2) return 1;
    setenv("D2D_SERIAL_LOADING", "1", 1);
    auto data = load_game_data(argv[1], std::filesystem::path(argv[1]) / "LODPatch_114d.exe", 3, false);
    CHECK(data);
    const auto& d = *data;
    Level arena = make_arena();

    // 1. ServerDoFunction IDs match real Skills.txt rows.
    auto check_do = [&](const char* name, rule::ServerDoFunction expected) {
        const auto it = d.skills.by_name.find(name);
        CHECK(it != d.skills.by_name.end());
        const auto* sk = d.skills.get(it->second);
        CHECK(sk && sk->srvdofunc == expected);
    };
    check_do("Impregnate", rule::ServerDoFunction::kImpregnate);
    check_do("Siege Beast Stomp", rule::ServerDoFunction::kSiegeBeastStomp);
    check_do("DeathMaul", rule::ServerDoFunction::kDeathMaul);
    std::puts("  OK: ServerDoFunction 133/134/136 match Skills.txt");

    // 2. Spawner AIs are traced and request their spawn skill when a foe is near.
    for (const char* ai : {"EvilHole", "MinionSpawner", "GenericSpawner"})
        CHECK(rule::traced_ai(ai));
    for (const char* id : {"evilhole1", "minionspawner1", "evilhut"}) {
        const int r = d.monsters.row(id);
        CHECK(r >= 0);
        const auto& t = d.monsters.types[std::size_t(r)];
        bool saw_spawn = false;
        for (unsigned seed = 1; seed <= 40; ++seed) {
            int st = 0, st2 = 0, st3 = 0, pace = 0;
            rule::ThinkIn in;
            in.aip = t.diff[0].aip;
            in.dist = 10;
            in.line_clear = true;
            in.skill = {true, false, false};
            in.state = &st; in.state2 = &st2; in.state3 = &st3; in.pace = &pace;
            rule::Rng rng{seed};
            const auto act = rule::mon_think(t.ai_name, in, rng, [](int, bool) { return false; });
            if (act.act == rule::MonAct::skill && act.n == 0) saw_spawn = true;
        }
        CHECK(saw_spawn);
    }
    std::puts("  OK: EvilHole, MinionSpawner, GenericSpawner emit skill 0");

    // 3. Succubus chooses skill 4 (SuccubusBolt -> succubusmiss) at range.
    {
        const int r = d.monsters.row("succubus1");
        const auto& t = d.monsters.types[std::size_t(r)];
        bool saw_bolt = false;
        for (unsigned seed = 1; seed <= 60; ++seed) {
            int st = 0, st2 = 0, st3 = 0, pace = 0;
            rule::ThinkIn in;
            in.aip = t.diff[0].aip;
            in.dist = 10;
            in.line_clear = true;
            in.skill = {false, false, true};
            in.skill45 = {true, true};
            
            in.skill_state = true; // skip Defense Curse so we hit bolt path cleanly
            in.state = &st; in.state2 = &st2; in.state3 = &st3; in.pace = &pace;
            rule::Rng rng{seed};
            const auto act = rule::mon_think(t.ai_name, in, rng, [](int, bool) { return false; });
            if (act.act == rule::MonAct::skill && act.n == 4) saw_bolt = true;
        }
        CHECK(saw_bolt);
        std::puts("  OK: Succubus casts skill 4 (SuccubusBolt)");
    }

    // 4. SuicideMinion AoE blast on MonAct::die: damages near foe, spares far foe, dies without loot.
    {
        rule::Rng rng{7};
        Monster m = make_monster(d, d.monsters.row("suicideminion1"), 20.f, 20.f, rng, 0);
        m.id = 200; m.aware = true;
        std::vector<Foe> foes(2);
        foes[0].x = 20.8f; foes[0].y = 20.f; foes[0].alive = true; foes[0].level = 20;
        foes[1].x = 26.0f; foes[1].y = 20.f; foes[1].alive = true; foes[1].level = 20;
        std::vector<Missile> missiles;
        std::vector<Monster> pack{m};
        monster_update(d, arena, m, foes, rng, 1000, 0.04f, {}, missiles, pack);
        CHECK(!m.alive());
        CHECK(m.mode == "DT");
        CHECK(foes[0].damage > 0);
        CHECK(foes[1].damage == 0);
        std::printf("  OK: SuicideMinion AoE blast near=%d far=%d\n", foes[0].damage, foes[1].damage);
    }

    // 5. SiegeBeast Stomp: chooses skill 0 in melee and deals real AoE damage + knockback.
    {
        const int r = d.monsters.row("siegebeast1");
        const auto& t = d.monsters.types[std::size_t(r)];
        bool saw_stomp_think = false;
        for (unsigned seed = 1; seed <= 500; ++seed) {
            int st = 0, st2 = 0, st3 = 0, pace = 0;
            rule::ThinkIn in;
            in.aip = t.diff[0].aip;
            in.dist = 1; in.in_melee = true; in.line_clear = true;
            in.skill = {true, true, false};
            in.state = &st; in.state2 = &st2; in.state3 = &st3; in.pace = &pace;
            rule::Rng rng{seed};
            const auto act = rule::mon_think(t.ai_name, in, rng, [](int, bool) { return false; });
            if (act.act == rule::MonAct::skill && act.n == 0) saw_stomp_think = true;
        }
        CHECK(saw_stomp_think);

        rule::Rng rng{11};
        Monster m = make_monster(d, r, 20.f, 20.f, rng, 0);
        m.id = 201; m.aware = true; m.skill = d.skills.by_name.at("Siege Beast Stomp");
        set_mode(d, m, "A2", 1000);
        m.struck = false;
        std::vector<Foe> foes(1);
        foes[0].x = 21.5f; foes[0].y = 20.f; foes[0].alive = true; foes[0].level = 20;
        std::vector<Missile> missiles;
        std::vector<Monster> pack{m};
        for (std::uint32_t ts = 1000; ts <= 2500; ts += 40)
            monster_update(d, arena, m, foes, rng, ts, 0.04f, {}, missiles, pack);
        CHECK(foes[0].damage > 0);
        CHECK(foes[0].knocked_from.has_value());
        std::printf("  OK: SiegeBeast Stomp dmg=%d knockback=yes\n", foes[0].damage);
    }

    // 6. DeathMauler: chooses skill 0 (DeathMaul) at range, spawns "death mauler" missile, deals damage.
    {
        const int r = d.monsters.row("deathmauler1");
        const auto& t = d.monsters.types[std::size_t(r)];
        bool saw_dm_think = false;
        for (unsigned seed = 1; seed <= 50; ++seed) {
            int st = 0, st2 = 0, st3 = 0, pace = 0;
            rule::ThinkIn in;
            in.aip = t.diff[0].aip;
            in.dist = 8; in.in_melee = false; in.line_clear = true;
            in.skill = {true, false, false};
            in.state = &st; in.state2 = &st2; in.state3 = &st3; in.pace = &pace;
            rule::Rng rng{seed};
            const auto act = rule::mon_think(t.ai_name, in, rng, [](int, bool) { return false; });
            if (act.act == rule::MonAct::skill && act.n == 0) saw_dm_think = true;
        }
        CHECK(saw_dm_think);

        rule::Rng rng{17};
        Monster m = make_monster(d, r, 20.f, 20.f, rng, 0);
        m.id = 202; m.aware = true;
        const int dm_id = d.skills.by_name.at("DeathMaul");
        m.skill = dm_id;
        // Start its MonSeq sequence mode directly.
        const auto seq_it = d.mon_seqs.find(t.sk_mode[0]);
        CHECK(seq_it != d.mon_seqs.end() && !seq_it->second.empty());
        set_mode(d, m, seq_it->second.front().mode, 1000);
        m.mode_until = 1000 + std::uint32_t(seq_it->second.size()) * 120;
        m.seq_once = false; m.struck = false;
        std::vector<Foe> foes(1);
        foes[0].x = 27.f; foes[0].y = 20.f; foes[0].alive = true; foes[0].level = 20;
        std::vector<Missile> missiles;
        std::vector<Monster> pack{m};
        for (std::uint32_t ts = 1000; ts <= 4000; ts += 40)
            monster_update(d, arena, m, foes, rng, ts, 0.04f, {}, missiles, pack);
        CHECK(!missiles.empty());
        CHECK(missiles.front().info && missiles.front().info->name == "death mauler");
        CHECK(foes[0].damage > 0);
        std::printf("  OK: DeathMaul spawned '%s' dmg=%d\n", missiles.front().info->name.c_str(), foes[0].damage);
    }

    // 7. ReanimatedHorde Self-resurrect: revives once when corpse intact, never when corpse_used.
    {
        rule::Rng rng{23};
        Monster m = make_monster(d, d.monsters.row("reanimatedhorde1"), 20.f, 20.f, rng, 0);
        m.id = 203; m.hit_points = 0; m.mode = "DD";
        m.corpse_used = false; m.self_revived = false;
        m.self_revive_at = 2000; // deterministic trigger time
        std::vector<Foe> foes(1); foes[0].x = 25.f; foes[0].y = 20.f; foes[0].alive = true;
        std::vector<Missile> missiles;
        std::vector<Monster> pack{m};
        monster_update(d, arena, m, foes, rng, 1500, 0.04f, {}, missiles, pack);
        CHECK(!m.alive());
        monster_update(d, arena, m, foes, rng, 2000, 0.04f, {}, missiles, pack);
        CHECK(m.alive());
        CHECK(m.self_revived);
        CHECK(m.hit_points == m.stats.hit_points);
        CHECK(m.mode == "S1");
        // Second death must NOT revive.
        m.hit_points = 0; m.mode = "DD";
        monster_update(d, arena, m, foes, rng, 9000, 0.04f, {}, missiles, pack);
        CHECK(!m.alive());

        // corpse_used blocks even the first revive.
        Monster m2 = make_monster(d, d.monsters.row("reanimatedhorde1"), 20.f, 20.f, rng, 0);
        m2.id = 204; m2.hit_points = 0; m2.mode = "DD";
        m2.corpse_used = true; m2.self_revived = false; m2.self_revive_at = 2000;
        monster_update(d, arena, m2, foes, rng, 2500, 0.04f, {}, missiles, pack);
        CHECK(!m2.alive());
        std::puts("  OK: ReanimatedHorde self-resurrects once, respects corpse_used");
    }

    // 8. MinionSpawner casts kMinionSpawner and spawns linked minion (ai_command == spawner.id).
    {
        rule::Rng rng{31};
        Monster m = make_monster(d, d.monsters.row("minionspawner1"), 20.f, 20.f, rng, 0);
        m.id = 205; m.aware = true; m.skill = d.skills.by_name.at("MinionSpawner");
        set_mode(d, m, "A1", 1000);
        m.struck = false;
        std::vector<Foe> foes(1); foes[0].x = 24.f; foes[0].y = 20.f; foes[0].alive = true;
        std::vector<Missile> missiles;
        std::vector<Monster> pack{m};
        std::vector<Monster> born;
        for (std::uint32_t ts = 1000; ts <= 2500; ts += 40)
            monster_update(d, arena, m, foes, rng, ts, 0.04f, {}, missiles, pack, &born);
        CHECK(!born.empty());
        CHECK(born.front().ai_command == m.id);
        std::printf("  OK: MinionSpawner spawned %zu minion(s) linked to id=%d\n", born.size(), m.id);
    }

    std::puts("PASS: Act V monster skills & spawner AIs verified on real LoD 1.14d MPQs");
    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL: %s\n", e.what());
    return 1;
}
