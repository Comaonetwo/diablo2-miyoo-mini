// SPDX-License-Identifier: GPL-3.0-or-later
// Verify authentic LoD 1.14d per-target Next-Hit-Delay (NextHit=1 / NextDelay):
// - Shared across distinct missiles and skills hitting the same monster (skill_missile_hits)
// - Enforced in Fight::area() for Tornado (srv_do=27, NextDelay=25)
// - Enforced in missiles_update() for hostile NextHit=1 missiles against Foe targets
// - Non-NextHit missiles bypass next_hit_until
// - Blocked missiles pass through (return false / continue) without spending themselves
#include <gamedata_load.hpp>
#include <world.hpp>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

using namespace d2d::game;
using namespace d2d::d2s;
namespace rule = d2d::rules;

#define CHECK(x) do { if (!(x)) throw std::runtime_error("next_hit_delay line " + std::to_string(__LINE__) + ": " #x); } while (0)

int main(int argc, char** argv) try {
    if (argc < 2) return 2;
    setenv("D2D_SERIAL_LOADING", "1", 1);
    auto data = load_game_data(argv[1], std::filesystem::path(argv[1]) / "LODPatch_114d.exe", 3, false);
    CHECK(data);
    auto& gd = *data;

    // 1. Authoritative 1.14d Missiles.txt rows
    const auto& wake = gd.missiles.at("wake of destruction");
    const auto& tornado = gd.missiles.at("tornado");
    const auto& chain = gd.missiles.at("chainlightning");
    const auto& multi = gd.missiles.at("multipleshotarrow");
    const auto& diabfire = gd.missiles.at("diabfire");
    const auto& fireball = gd.missiles.at("fireball");
    CHECK(wake.next_hit && wake.next_delay == 4);
    CHECK(tornado.next_hit && tornado.next_delay == 25);
    CHECK(chain.next_hit && chain.next_delay == 4);
    CHECK(multi.next_hit && multi.next_delay == 4);
    CHECK(diabfire.next_hit && diabfire.next_delay == 4);
    CHECK(!fireball.next_hit);

    World w(&gd, -1, -1);
    Level arena;
    arena.id = 1;
    arena.ds1 = d2d::ds1::Map(40, 40, 0, 1);
    arena.walk.resize(200 * 200);
    w.level = &arena;
    w.player.x = 10.f; w.player.y = 10.f;
    auto& fight = w.fight;
    auto& c = w.character;
    c.character_class = kAssassin;
    c.stats.values[kLevel] = 30;
    c.stats.values[kLife] = c.stats.values[kMaxLife] = 500 * 256;
    c.stats.values[kMana] = c.stats.values[kMaxMana] = 500 * 256;
    fight.game_difficulty = 0;

    rule::Rng rng{0x12345678u};
    const int zombie_row = gd.monsters.row("zombie1");
    CHECK(zombie_row >= 0);
    auto m = make_monster(gd, zombie_row, 12.f, 10.f, rng, 0);
    m.id = 1;
    m.stats.hit_points = m.hit_points = 100000;
    m.boss_res = {0, 0, 0, 0, 0, 0};
    fight.monsters = { std::move(m) };

    const int wake_skill_id = gd.skills.by_name.at("Wake of Fire Sentry");
    const int torn_skill_id = gd.skills.by_name.at("Tornado");
    auto make_player_missile = [&](const GameData::MissileInfo& info, int skill_id, int fixed_dmg) {
        Missile ms;
        ms.info = &info;
        ms.skill = skill_id;
        ms.level = 10;
        ms.friendly = true;
        ms.fixed = fixed_dmg;
        ms.x = 12.f; ms.y = 10.f;
        ms.born = 0; ms.dies = 10000;
        ms.struck = std::make_shared<std::vector<int>>();
        return ms;
    };

    // 2. Two distinct Wake of Fire missiles at now_ms = 0: only first hits!
    auto wake_a = make_player_missile(wake, wake_skill_id, 100 * 256);
    auto wake_b = make_player_missile(wake, wake_skill_id, 100 * 256);
    fight.skill_missile_hits(wake_a, 0, 0);
    const int hp_after_a = fight.monsters[0].hit_points;
    CHECK(hp_after_a < 100000);
    CHECK(fight.monsters[0].next_hit_until == 160u);

    const bool spent_b0 = fight.skill_missile_hits(wake_b, 0, 0);
    CHECK(!spent_b0);
    CHECK(fight.monsters[0].hit_points == hp_after_a);

    // Still blocked at frame 3 (120 ms < 160 ms)
    CHECK(!fight.skill_missile_hits(wake_b, 0, 120));
    CHECK(fight.monsters[0].hit_points == hp_after_a);

    // Cross-skill: a different NextHit=1 missile (multipleshotarrow) is blocked at 40 ms
    auto multi_m = make_player_missile(multi, wake_skill_id, 50 * 256);
    CHECK(!fight.skill_missile_hits(multi_m, 0, 40));
    CHECK(fight.monsters[0].hit_points == hp_after_a);

    // Non-NextHit missile (fireball) is NOT blocked even during NHD window
    auto fb_m = make_player_missile(fireball, wake_skill_id, 20 * 256);
    fight.skill_missile_hits(fb_m, 0, 40);
    CHECK(fight.monsters[0].hit_points < hp_after_a);
    const int hp_after_fb = fight.monsters[0].hit_points;

    // Once NextDelay expires (160 ms == 4 frames), Wake B hits again and resets to 320 ms
    fight.skill_missile_hits(wake_b, 0, 160);
    CHECK(fight.monsters[0].hit_points < hp_after_fb);
    CHECK(fight.monsters[0].next_hit_until == 320u);

    // 3. Tornado Fight::area() enforces shared per-target NHD (25 frames = 1000 ms)
    fight.monsters[0].next_hit_until = 0;
    const int hp_before_torn = fight.monsters[0].hit_points;
    auto torn_a = make_player_missile(tornado, torn_skill_id, 100 * 256);
    auto torn_b = make_player_missile(tornado, torn_skill_id, 100 * 256);
    fight.area(torn_a, 12.f, 10.f, 6, 0);
    const int hp_after_torn_a = fight.monsters[0].hit_points;
    CHECK(hp_after_torn_a < hp_before_torn);
    CHECK(fight.monsters[0].next_hit_until == 1000u);

    fight.area(torn_b, 12.f, 10.f, 6, 0);
    CHECK(fight.monsters[0].hit_points == hp_after_torn_a);
    fight.area(torn_b, 12.f, 10.f, 6, 600);
    CHECK(fight.monsters[0].hit_points == hp_after_torn_a);
    fight.area(torn_b, 12.f, 10.f, 6, 1000);
    CHECK(fight.monsters[0].hit_points < hp_after_torn_a);
    CHECK(fight.monsters[0].next_hit_until == 2000u);

    // 4. Hostile NextHit=1 missiles share per-target Foe::next_hit_until across separate casts
    std::vector<Foe> foes(1);
    foes[0].x = 10.f; foes[0].y = 10.f;
    foes[0].level = 50;
    foes[0].alive = true;
    foes[0].fighter.defense = 0;
    foes[0].fighter.res = {0, 0, 0, 0};

    auto make_hostile = [&](std::uint32_t born) {
        Missile ms;
        ms.info = &diabfire;
        ms.friendly = false;
        ms.x = 10.f; ms.y = 10.f;
        ms.born = born; ms.dies = born + 5000;
        ms.src.a1_min = 50; ms.src.a1_max = 50;
        ms.src.a2_min = 50; ms.src.a2_max = 50;
        ms.src.to_hit = 100000;
        ms.src.level = 90;
        ms.struck = std::make_shared<std::vector<int>>();
        return ms;
    };

    std::vector<Missile> hostiles;
    hostiles.push_back(make_hostile(0));
    hostiles.push_back(make_hostile(0));
    const auto always_reach = [](float, float) { return std::vector<std::array<int, 4>>{}; };
    const auto no_hit = [](Missile&) { return false; };
    const auto alive_owner = [](int) { return true; };

    rule::Rng h_rng{1u};
    missiles_update(arena, hostiles, foes, h_rng, 0, always_reach, no_hit, alive_owner);
    CHECK(foes[0].next_hit_until == 160u);
    CHECK(hostiles.size() == 1);
    const int dmg_after_first = foes[0].damage;
    CHECK(dmg_after_first > 0);

    missiles_update(arena, hostiles, foes, h_rng, 120, always_reach, no_hit, alive_owner);
    CHECK(hostiles.size() == 1);
    CHECK(foes[0].damage == dmg_after_first);

    missiles_update(arena, hostiles, foes, h_rng, 160, always_reach, no_hit, alive_owner);
    CHECK(hostiles.empty());
    CHECK(foes[0].damage > dmg_after_first);
    CHECK(foes[0].next_hit_until == 320u);

    std::printf("PASS: next-hit-delay (sizeof(Missile)=%zu, wake=4f, tornado=25f, diabfire=4f)\n",
                sizeof(Missile));
    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL: %s\n", e.what());
    return 1;
}
