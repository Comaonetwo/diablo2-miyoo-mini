// SPDX-License-Identifier: GPL-3.0-or-later
#include <gamedata_load.hpp>
#include <world.hpp>
#include <cstdio>
#include <stdexcept>
using namespace d2d::game;
#define CHECK(x) do{if(!(x))throw std::runtime_error("monster_missiles line "+std::to_string(__LINE__)+": " #x);}while(0)
static d2d::rules::MissileDamage own_damage(const GameData& d,const Missile& shot){
 const auto& r=*shot.info;const d2d::rules::Skill* s=nullptr;
 if(!r.skill.empty())if(auto i=d.skills.by_name.find(r.skill);i!=d.skills.by_name.end())s=d.skills.get(i->second);
 return s?d2d::rules::row_damage(s->etype,s->emin,s->emax,s->emin_lev,s->emax_lev,s->hitshift,s->elen,s->elen_lev,shot.level):d2d::rules::row_damage(r.etype,r.emin,r.emax,r.emin_lev,r.emax_lev,r.hitshift,r.elen,r.elen_lev,shot.level);
}
static void check_poison(const GameData& d,const Missile& shot){
 const auto damage=own_damage(d,shot);CHECK(damage.etype==3&&damage.ehi>0);CHECK(shot.src.poison_min==damage.elo&&shot.src.poison_max==damage.ehi&&shot.src.poison_len==damage.elen);
 for(int resistance:{0,75,100}){d2d::rules::Fighter defender;defender.res[3]=resistance;defender.plr=resistance?50:0;d2d::rules::Rng rng{7};int hits=0;
  for(int n=0;n<100;++n){auto hit=d2d::rules::monster_blow(defender,15,d2d::rules::Motion::standing,shot.src,true,rng,true);if(!hit.hit)continue;++hits;CHECK(hit.poison>=d2d::rules::resisted(damage.elo,resistance)&&hit.poison<=d2d::rules::resisted(damage.ehi,resistance));CHECK(hit.poison_ticks==d2d::rules::resisted(damage.elen,defender.plr));}CHECK(hits>0);
 }
}
static void check_stationary_actors(const GameData& data, Level& level) {
    constexpr float origin_x = 20.f, origin_y = 20.f;
    d2d::rules::Rng rng{11};
    Crowd crowd;
    for (const char* name : {"sarcophagus", "firetower", "turret1", "turret2", "turret3"}) {
        const int type = data.monsters.row(name);
        CHECK(type >= 0);
        auto actor = make_monster(data, type, origin_x, origin_y, rng, 0);
        Foe player;
        player.x = origin_x + 2;
        player.y = origin_y;
        std::vector<Missile> shots;
        std::vector<Monster> born;
        for (unsigned tick = 1; tick <= 310 && shots.empty() && born.empty(); ++tick) {
            monster_update(data, level, actor, {&player, 1}, rng, tick * 40, .04f, crowd, shots, {}, &born);
            CHECK(actor.unit.x == origin_x && actor.unit.y == origin_y && !actor.unit.walking);
        }
        if (std::string_view(name) == "sarcophagus") {
            CHECK(shots.empty() && born.size() == 1);
            CHECK(born.front().type == data.monsters.row("mummy1"));
            CHECK(!level.unit_blocked(born.front().unit.x, born.front().unit.y));
        } else {
            CHECK(born.empty() && !shots.empty());
            const auto& expected = data.missiles.at("desertfireball");
            for (const auto& shot : shots) {
                CHECK(shot.info == &expected);
                CHECK(shot.velocity_x > 0);
            }
            CHECK(shots.size() == 3);
        }
        std::printf("PASS stationary actor %s: %zu spawns, %zu projectiles\n", name, born.size(), shots.size());
    }
}

static void check_other_stationary(const GameData& data, Level& level) {
    d2d::rules::Rng rng{11};
    Crowd crowd;
    for (const char* id : {"suckernest1", "suckernest2", "suckernest3", "suckernest4", "lightningspire"}) {
        auto actor = make_monster(data, data.monsters.row(id), 20, 20, rng, 0);
        actor.sighted = true;
        Foe player;
        player.x = 22;
        player.y = 20;
        std::vector<Missile> shots;
        std::vector<Monster> born;
        for (unsigned tick = 1; tick <= 310 && shots.empty() && born.empty(); ++tick) {
            monster_update(data, level, actor, {&player, 1}, rng, tick * 40, .04f, crowd, shots, {}, &born);
            CHECK(actor.unit.x == 20 && actor.unit.y == 20 && !actor.unit.walking);
        }
        if (std::string_view(id) == "lightningspire") {
            CHECK(!shots.empty() && born.empty());
            CHECK(shots[0].info == &data.missiles.at("lightningtowernova"));
        } else {
            CHECK(shots.empty() && born.size() == 1);
            CHECK(born.front().type == data.monsters.row(data.monsters.types[std::size_t(actor.type)].spawn));
            CHECK(!level.unit_blocked(born.front().unit.x, born.front().unit.y));
        }
        std::printf("PASS stationary actor %s: %zu spawns, %zu projectiles\n", id, born.size(), shots.size());
    }
}

static void check_battlefield_ally(const GameData& data, Level& level) {
    d2d::rules::Rng rng{11};
    Crowd crowd;
    auto ally = make_monster(data, data.monsters.row("act5barb1"), 20, 20, rng, 0);
    CHECK(ally.align == 2 && !View::MonsterView(ally).targetable());
    auto enemy = make_monster(data, data.monsters.row("imp1"), 20.7f, 20, rng, 0);
    std::array<Foe, 2> foes{};
    foes[0].x = 20; foes[0].y = 21;
    foes[1].x = enemy.unit.x; foes[1].y = enemy.unit.y; foes[1].of = &enemy;
    std::vector<Missile> shots;
    for (unsigned tick = 1; tick < 160 && foes[1].melee_by.empty(); ++tick) {
        monster_update(data, level, ally, foes, rng, tick * 40, .04f, crowd, shots);
        CHECK(!level.unit_blocked(ally.unit.x, ally.unit.y, ally.unit.shape));
        CHECK(foes[0].damage == 0 && foes[0].melee_by.empty());
    }
    CHECK(!foes[1].melee_by.empty());
    // If its enemy dies before the swing lands, the generic fallback
    // target must never turn the committed swing against the player.
    foes[1].alive = false;
    foes[0].x = ally.unit.x + 0.4f;
    foes[0].y = ally.unit.y;
    ally.stats.to_hit = 1 << 20;
    ally.stats.a1_min = ally.stats.a1_max = 100;
    ally.struck = false;
    set_mode(data, ally, "A1", 7000);
    for (unsigned tick = 176; tick < 210; ++tick)
        monster_update(data, level, ally, foes, rng, tick * 40, .04f, crowd, shots);
    CHECK(foes[0].damage == 0 && foes[0].melee_by.empty());
    std::puts("PASS Act V combatant targets enemies while remaining friendly to the player");
}


static void check_catapult(const GameData& data, Level& level) {
    d2d::rules::Rng rng{11};
    Crowd crowd;
    auto catapult = make_monster(data, data.monsters.row("catapult2"), 20.f, 20.f, rng, 0);
    Foe player;
    player.x = 23.f;
    player.y = 20.f;
    std::vector<Missile> shots;
    unsigned now = 40;
    const auto lob = [&] { return std::ranges::find(shots, &data.missiles.at("catapultchargedball"), &Missile::info); };
    while (now < 4000 && lob() == shots.end()) {
        monster_update(data, level, catapult, {&player, 1}, rng, now, .04f, crowd, shots);
        now += 40;
    }
    CHECK(lob() != shots.end() && lob()->to.has_value() && lob()->x == 20.f);
    const auto impact_at = lob()->dies;
    player.x = 26.f;
    const auto tick = [&](unsigned at) {
        missiles_update(level, shots, {&player, 1}, rng, at,
                        [](float,float){return std::vector<std::array<int,4>>{};},
                        [](Missile&){return false;}, [](int){return true;});
    };
    tick(impact_at - 40);
    CHECK(lob() != shots.end() && lob()->x > 20.f && lob()->x < 23.f);
    tick(impact_at);
    CHECK(lob() == shots.end());
    int bolts = 0;
    for (const auto& shot : shots) {
        if (shot.info != &data.missiles.at("catapultchargedballbolt")) continue;
        ++bolts;
        CHECK(shot.x == 23.f && shot.y == 20.f);
        CHECK(std::ranges::any_of(shot.src.elements, [](const auto& hit) { return hit.type == 1 && hit.max > 0; }));
    }
    CHECK(bolts == data.missiles.at("catapultchargedball").hit_par1);
    std::puts("PASS catapult launches, locks the impact point and emits damaging bolts");
}

static void check_vulture_and_death(const GameData& data, Level& level) {
    d2d::rules::Rng rng{11};
    Crowd crowd;
    Foe player;
    player.x = 23; player.y = 20;
    auto bird = make_monster(data, data.monsters.row("vulture2"), 20, 20, rng, 0);
    bird.sighted = true;
    bird.aware = true;
    bird.ai_state = 2;
    bird.ai_state2 = 82;
    bird.ai_state3 = 100;
    std::vector<Missile> shots;
    for (int tick = 1; tick <= 15; ++tick)
        monster_update(data, level, bird, {&player, 1}, rng, tick * 40, .04f, crowd, shots);
    CHECK(bird.aloft && bird.unit.x < 20 && bird.mode == "S1" && !bird.targetable());
    CHECK(data.npc_timing(bird.npc, "S1").directions > 0);
    bird.ai_state = 1;
    bird.steps.clear();
    monster_update(data, level, bird, {&player, 1}, rng, 650, .04f, crowd, shots);
    CHECK(!bird.aloft && bird.targetable() && bird.mode == "S2");
    CHECK(data.npc_timing(bird.npc, "S2").directions > 0);
    CHECK(!level.unit_blocked(bird.unit.x, bird.unit.y, bird.unit.shape));
    std::puts("PASS airborne scavenger displays S1, lands in S2 and becomes targetable");
    for (const char* id : {"frozenhorror1", "frozenhorror2", "frozenhorror3", "frozenhorror4", "frozenhorror5"}) {
        auto monster = make_monster(data, data.monsters.row(id), 20, 20, rng, 0);
        const auto timing = data.npc_timing(monster.npc, "DT");
        CHECK(timing.directions && timing.length_ms() > 0 && timing.length_ms() < 5000);
        CHECK(hurt(data, monster, monster.hit_points, 1000));
        CHECK(monster.mode == "DT" && monster.mode_until == 1000 + timing.length_ms());
        monster_update(data, level, monster, {&player, 1}, rng, monster.mode_until - 1, .04f, crowd, shots);
        CHECK(monster.mode == "DT");
        monster_update(data, level, monster, {&player, 1}, rng, monster.mode_until, .04f, crowd, shots);
        CHECK(monster.mode == "DD");
        std::printf("PASS death %s (%s) %u frames at %u/256 per tick, %u ms\n",
                    id, monster.npc.name.c_str(), timing.frames, timing.speed, timing.length_ms());
    }
    std::printf("PASS monster frame snapshot uses %zu vs %zu bytes per actor before nested allocations\n",
                sizeof(View::MonsterView), sizeof(Monster));
    CHECK(sizeof(View::MonsterView) < sizeof(Monster));
}


static void check_special_attacks(GameData& data, Level& level) {
    d2d::rules::Rng rng{11};
    Crowd crowd;
    Foe player;
    player.x = 20.6f;
    player.y = 20;
    player.level = 35;
    std::vector<Missile> shots;
    auto frost = make_monster(data, data.monsters.row("frozenhorror1"), 20, 20, rng, 0);
    const auto* expected = &data.missiles.at("frozenhorror arcticblast1");
    int frost_shots = 0;
    int first_frame = -1;
    bool animated = false;
    for (unsigned tick = 1; tick <= 310 && (frost_shots < 3 || !animated); ++tick) {
        monster_update(data, level, frost, {&player, 1}, rng, tick * 40, .04f, crowd, shots);
        if (frost.breath >= 0 && frost.seq_frame >= 0) {
            if (first_frame < 0) first_frame = frost.seq_frame;
            animated |= frost.seq_frame != first_frame;
        }
        for (const auto& shot : shots) {
            if (shot.info != expected) continue;
            CHECK(std::ranges::any_of(shot.src.elements, [](const auto& hit) { return hit.type == 2 && hit.max > 0; }));
            ++frost_shots;
        }
        shots.clear();
        player.melee_by.clear();
        player.damaged_by.clear();
    }
    CHECK(frost_shots >= 3 && animated);
    std::puts("PASS Frozen Creeper uses Arctic Blast, advances its animation, and fires damaging cold missiles");

    auto lord = make_monster(data, data.monsters.row("bloodlord1"), 20, 20, rng, 0);
    const int frenzy = data.skills.by_name.at("BloodLordFrenzy");
    lord.stats.to_hit2 = 1 << 20;
    for (unsigned tick = 1; tick <= 310 && lord.frenzy.level == 0; ++tick) {
        monster_update(data, level, lord, {&player, 1}, rng, tick * 40, .04f, crowd, shots);
        player.melee_by.clear();
        player.damaged_by.clear();
    }
    CHECK(lord.mode == "A2" && lord.frenzy.skill == frenzy && lord.frenzy.level == 1 && lord.frenzy.until > lord.unit.mode_ms);
    std::puts("PASS Blood Lord lands an A2 Frenzy hit and receives its timed buff");

    auto bat = make_monster(data, data.monsters.row("batdemon1"), 20, 20, rng, 0);
    bool rose = false, dropped = false, landed = false;
    for (unsigned tick = 1; tick <= 250 && !landed; ++tick) {
        monster_update(data, level, bat, {&player, 1}, rng, tick * 40, .04f, crowd, shots);
        rose |= bat.mode == "S3";
        dropped |= rose && bat.mode == "S4";
        landed |= dropped && bat.mode == "S2";
    }
    CHECK(landed);
    for (const auto mode : {"S3", "S4", "S2"}) CHECK(data.npc_timing(bat.npc, mode).directions);
    std::puts("PASS Act II bat demon uses take-off, dive and landing poses in order");

    World world(&data, -1, -1);
    world.fight.monsters.push_back(make_monster(data, data.monsters.row("scarab1"), 20, 20, rng, 0));
    auto& scarab = world.fight.monsters.front();
    set_mode(data, scarab, "GH", 1000);
    world.fight.boss_events({&player, 1}, 1000);
    world.fight.boss_events({&player, 1}, 1079);
    CHECK(world.fight.pending.empty());
    world.fight.boss_events({&player, 1}, 1080);
    CHECK(world.fight.pending.size() == 8);
    const auto* bolt = &data.missiles.at("buglightning");
    CHECK(bolt->travel_sound > 0 && std::ranges::all_of(world.fight.pending, [&](const auto& shot) { return shot.info == bolt; }));
    std::puts("PASS Scarab hit recovery emits eight lightning bolts with a sound mapping");
}


static void check_act5_combat(const GameData& data) {
    Level arena;
    arena.id = d2d::rules::level_ids::kWorldstoneChamber;
    arena.ds1 = d2d::ds1::Map(64, 64, 0, 1);
    arena.walk.resize(320 * 320);
    arena.rooms.push_back({ .x = 0, .y = 0, .width = 64, .height = 64 });
    Crowd crowd;
    d2d::rules::Rng rng{185};
    Foe player;
    player.level = 85;
    player.running = true;
    std::vector<Missile> shots;
    std::vector<Monster> born;
    for (const int difficulty : {0, 1, 2}) {
        auto imp = make_monster(data, data.monsters.row("imp1"), 20, 20, rng, difficulty);
        bool teleported = false, fired = false;
        player.x = 20.7f;
        player.y = 20;
        imp.hit_points = std::max(imp.stats.hit_points / 10, 1);
        for (std::uint32_t tick = 1; tick <= 900 && !(teleported && fired); ++tick) {
            const float dx = imp.unit.x, dy = imp.unit.y;
            const int cast = imp.skill;
            monster_update(data, arena, imp, {&player, 1}, rng, tick * 40, .04f, crowd, shots);
            if (cast == data.skills.by_name.at("Imp Teleport") && std::hypot(imp.unit.x - dx, imp.unit.y - dy) > .3f) {
                CHECK(!arena.unit_blocked(imp.unit.x, imp.unit.y, imp.unit.shape));
                CHECK(std::hypot(imp.unit.x - player.x, imp.unit.y - player.y) >= .65f);
                teleported = true;
                imp.hit_points = imp.stats.hit_points;
            }
            if (teleported) {
                player.x = imp.unit.x + 2.2f;
                player.y = imp.unit.y;
            }
            fired |= std::ranges::any_of(shots, [](const auto& shot) { return shot.info->name == "impmiss21"; });
            shots.clear();
        }
        CHECK(teleported && fired);

        {
            std::array pack{make_monster(data, data.monsters.row("nihlathakboss"), 20, 20, rng, difficulty),
                            make_monster(data, data.monsters.row("zombie1"), 24, 20, rng, difficulty)};
            auto& [boss, corpse] = pack;
            boss.id = 500;
            corpse.hit_points = 0;
            corpse.mode = "DD";
            corpse.stats.hit_points = 1000;
            Foe near, outside, immune;
            near.x = immune.x = corpse.unit.x;
            near.y = immune.y = outside.y = corpse.unit.y;
            outside.x = 48;
            immune.fighter.dr_pct = 100;
            immune.fighter.res[0] = 100;
            std::array foes{near, outside, immune};
            bool blew_up = false;
            for (std::uint32_t frame = 1; frame <= 400 && !blew_up; ++frame) {
                monster_update(data, arena, boss, foes, rng, frame * 40, .04f, crowd, shots, pack);
                blew_up = corpse.corpse_used;
                shots.clear();
            }
            CHECK(blew_up && foes[0].physical > 0 && foes[0].elemental > 0);
            CHECK(foes[1].damage == 0 && foes[2].damage == 0);
            const int damage = foes[0].damage;
            for (std::uint32_t frame = 401; frame <= 500; ++frame) {
                monster_update(data, arena, boss, foes, rng, frame * 40, .04f, crowd, shots, pack);
                shots.clear();
            }
            CHECK(foes[0].damage == damage);
        }

        auto minion = make_monster(data, data.monsters.row("baalminion1"), 20, 20, rng, difficulty);
        minion.stats.to_hit2 = 1 << 20;
        player.x = 20.7f;
        player.y = 20;
        player.knocked_from.reset();
        for (std::uint32_t tick = 1; tick <= 360 && !player.knocked_from; ++tick) {
            monster_update(data, arena, minion, {&player, 1}, rng, tick * 40, .04f, crowd, shots);
            player.melee_by.clear();
            player.damaged_by.clear();
        }
        CHECK(minion.skill == data.skills.by_name.at("Smite") && player.knocked_from && player.stun_ticks > 0);

        auto witch = make_monster(data, data.monsters.row("succubuswitch1"), 20, 20, rng, difficulty);
        player.x = 22;
        player.cursed = {};
        bool bolt = false;
        for (std::uint32_t tick = 1; tick <= 360 && !(player.cursed.skill >= 0 && bolt); ++tick) {
            monster_update(data, arena, witch, {&player, 1}, rng, tick * 40, .04f, crowd, shots);
            if (const auto* curse = data.skills.get(player.cursed.skill); curse && player.states.empty())
                player.states.push_back(curse->auratarget);
            bolt |= std::ranges::any_of(shots, [](const auto& shot) { return shot.info->name == "succubusmiss"; });
            shots.clear();
        }
        CHECK(bolt && player.cursed.skill >= 0);
        player.states.clear();

        std::vector<Monster> pack;
        pack.reserve(16);
        pack.push_back(make_monster(data, data.monsters.row("baalcrab"), 20, 20, rng, difficulty));
        auto& baal = pack.front();
        baal.id = 1;
        baal.hit_points /= 2;
        bool nova = false, inferno = false, cold = false, clone = false, tentacles = false;
        for (std::uint32_t tick = 1; tick <= 1600 && !(nova && inferno && cold && clone && tentacles); ++tick) {
            player.x = baal.unit.x + 2;
            player.y = baal.unit.y;
            monster_update(data, arena, baal, {&player, 1}, rng, tick * 40, .04f, crowd, shots, pack, &born);
            for (const auto& shot : shots) {
                nova |= shot.info->name == "baal nova";
                inferno |= shot.info->name == "baal inferno";
                if (shot.info->name == "baal cold maker") {
                    CHECK(shot.sub && shot.sub->name == "baal cold trail");
                    cold = true;
                }
            }
            shots.clear();
            for (auto& actor : born) {
                CHECK(actor.stats.exp == 0 && actor.ai_command == baal.id);
                if (actor.type == data.monsters.row("baalclone")) clone = true;
                else tentacles = true;
                if (pack.size() < pack.capacity()) pack.push_back(std::move(actor));
            }
            born.clear();
        }
        CHECK(nova && inferno && cold && clone && tentacles);
        baal.hit_points = 0;
        for (std::size_t n = 1; n < pack.size(); ++n) {
            auto& child = pack[n];
            monster_update(data, arena, child, {&player, 1}, rng, 64040, .04f, crowd, shots, pack);
            CHECK(!child.alive() && child.mode == "DT");
        }
    }

    const auto reach = [&](float, float) { return std::vector<std::array<int, 4>>{{0, 0, 320, 320}}; };
    const auto no_friendly_hit = [](const Missile&) { return false; };
    const auto owner_alive = [](int) { return true; };
    player.x = 20;
    player.y = 20;
    const auto& beam = data.missiles.at("baal inferno");
    CHECK(beam.hit_func == 55 && beam.hit_par1 == 50);
    for (int attempt = 0; attempt < 20 && player.mana_drained == 0; ++attempt) {
        Missile shot{ .info = &beam, .x = player.x, .y = player.y, .born = 100, .dies = 500 };
        shot.src.level = 85;
        shot.src.to_hit = 1 << 20;
        player.mana_remaining = 100 << 8;
        shots = {std::move(shot)};
        missiles_update(arena, shots, {&player, 1}, rng, 340, reach, no_friendly_hit, owner_alive);
    }
    CHECK(player.mana_drained == (50 << 8) && player.mana_remaining == (50 << 8));

    player.x = 50;
    player.y = 50;
    const auto& maker = data.missiles.at("baal cold maker");
    const auto& trail = data.missiles.at(maker.sub);
    Missile wave{ .info = &maker, .x = 20, .y = 20, .velocity_x = missile_speed(maker, 1), .born = 100, .dies = 500 };
    wave.sub = &trail;
    shots = {std::move(wave)};
    for (std::uint32_t t = 140; t < 340 && shots.size() < 3; t += 40)
        missiles_update(arena, shots, {&player, 1}, rng, t, reach, no_friendly_hit, owner_alive);
    CHECK(shots.size() >= 3 && shots[1].info == &trail && shots[2].info == &trail);
    CHECK(shots[1].velocity_y * shots[2].velocity_y < 0 && shots[1].struck == shots[2].struck);
    std::puts("PASS Act V Imp teleport and bolts, Minion Smite, witch curse, Nihlathak corpse explosions and Baal spells and summons on all difficulties");
}

static void check_siege_and_overseer(const GameData& data, Level& level) {
    d2d::rules::Rng rng{38};
    Crowd crowd;
    Foe player;
    player.x = 20;
    player.y = 22;
    std::vector<Missile> shots;

    for (const char* engine : {"barricadetower", "siegebeast1"}) {
        std::array pack{make_monster(data, data.monsters.row("imp1"), 20, 20, rng, 0),
                        make_monster(data, data.monsters.row(engine), 22, 20, rng, 0)};
        auto& [imp, mount] = pack;
        imp.id = 1;
        mount.id = 2;
        std::uint32_t now = 40;
        for (; now < 3200 && imp.siege_link < 0; now += 40)
            monster_update(data, level, imp, {&player, 1}, rng, now, .04f, crowd, shots, pack);
        CHECK(imp.siege_link == mount.id && mount.siege_link == imp.id && !imp.targetable());
        CHECK(imp.unit.x == mount.unit.x && imp.unit.y == mount.unit.y);
        mount.unit.x += .4f;
        bool fireball = false, inferno = false;
        for (; now < 50000 && !(fireball && inferno); now += 40) {
            monster_update(data, level, imp, {&player, 1}, rng, now, .04f, crowd, shots, pack);
            for (const auto& shot : shots) {
                fireball |= shot.info->name == "impfireball";
                inferno |= shot.info->name == "impinfernoflame1";
            }
            shots.clear();
        }
        CHECK(imp.unit.x == mount.unit.x && fireball && inferno);
        mount.hit_points = 0;
        monster_update(data, level, imp, {&player, 1}, rng, now, .04f, crowd, shots, pack);
        CHECK(imp.siege_link == -1 && mount.siege_link == -1 && imp.targetable());
        CHECK(!level.unit_blocked(imp.unit.x, imp.unit.y, imp.unit.shape));
    }

    World world(&data, -1, -1);
    auto& pack = world.fight.monsters;
    pack.push_back(make_monster(data, data.monsters.row("overseer1"), 20, 20, rng, 0));
    pack.push_back(make_monster(data, data.monsters.row("minion1"), 22, 20, rng, 0));
    auto& overseer = pack[0];
    auto& ally = pack[1];
    ally.id = 2;
    ally.hit_points = std::max(ally.stats.hit_points / 4, 1);
    player.x = 23;
    player.y = 21;
    std::optional<Missile> heal;
    bool whip = false;
    std::uint32_t now = 40;
    for (; now < 22000 && !(heal && whip); now += 40) {
        monster_update(data, level, overseer, {&player, 1}, rng, now, .04f, crowd, shots, pack);
        for (const auto& shot : shots) {
            if (shot.info->name != "healing vortex") continue;
            CHECK(shot.info->hit_func == 43 && shot.friendly && shot.target_id == ally.id);
            heal = shot;
        }
        shots.clear();
        whip |= ally.frenzy.skill == data.skills.by_name.at("Overseer Whip");
    }
    CHECK(heal && whip);
    world.fight.monster_states(now);
    CHECK(ally.speed_pct > 0 && ally.anim_pct > 0);
    world.fight.monster_states(ally.frenzy.until);
    CHECK(ally.speed_pct == 0 && ally.anim_pct == 0);

    auto& fight = world.fight;
    world.level = fight.mon_level = &level;
    world.player.x = world.player.y = 25;
    using namespace d2d::d2s;
    world.character.stats.values[kLife] = world.character.stats.values[kMaxLife] = 1000 << 8;
    const int ally_life = ally.hit_points;
    ally.next_act = overseer.next_act = now + 2000;
    heal->x = ally.unit.x;
    heal->y = ally.unit.y;
    heal->velocity_x = heal->velocity_y = 0;
    heal->dies = now + 100;
    fight.missiles = {std::move(*heal)};
    fight.world(true, now, .04f, crowd);
    CHECK(ally.hit_points > ally_life && ally.hit_points <= ally.stats.hit_points && fight.missiles.empty());
    CHECK(world.character.stats.values[kLife] == (1000 << 8));
    std::puts("PASS Imps mount both siege actors, fire, and dismount; Overseer heals allies and applies timed bloodlust");
}

int main(int argc,char**argv)try{
 if(argc<2)return 0;setenv("D2D_SERIAL_LOADING","1",1);auto data=load_game_data(argv[1],std::filesystem::path(argv[1])/"LODPatch_114d.exe",3,false);CHECK(data);auto& d=*data;d2d::rules::Rng rng{3};
 Level a;a.id=37;a.ds1=d2d::ds1::Map(64,64,0,1);a.walk.resize(320*320);Crowd crowd;int poison_shots=0,other_shots=0;
 check_stationary_actors(d,a);
 check_other_stationary(d,a);
 check_battlefield_ally(d,a);
 check_catapult(d,a);
 check_vulture_and_death(d,a);
 check_special_attacks(d,a);
 check_act5_combat(d);
 check_siege_and_overseer(d,a);
 for(std::size_t type=0;type<d.monsters.types.size();++type){const auto& info=d.monsters.types[type];if(d.mon_npc[type].hc_idx>=410)continue;
  for(int diff=0;diff<3;++diff)for(auto pair:{std::pair{info.miss_a1,"A1"},std::pair{info.miss_a2,"A2"},std::pair{info.miss_c,"SC"},std::pair{info.miss_s1,"S1"}}){
   const auto it=d.missiles.find(pair.first);if(it==d.missiles.end()||!it->second.skill.empty())continue;
   auto m=make_monster(d,int(type),20,20,rng,diff);m.mode=pair.second;auto shot=monster_attack_missile(it->second,m,1,0,1000,pair.second==std::string_view("S1"));
   if(it->second.etype==3){check_poison(d,shot);++poison_shots;}
   else if(it->second.etype>=0){const auto damage=own_damage(d,shot);CHECK(std::ranges::any_of(shot.src.elements,[&](const auto& e){return e.type==damage.etype&&e.mode=="A2"&&e.min>=(damage.elo>>8)&&e.max>=(damage.ehi>>8);}));++other_shots;}
  }
 }
 for(const char* name:{"andariel","radament","unraveler1"})for(int diff=0;diff<3;++diff){
  auto m=make_monster(d,d.monsters.row(name),20,20,rng,diff);auto stats=m.stats;stats.to_hit=1<<20;
  auto e=std::ranges::find_if(stats.elements,[](const auto&e){return e.type==3;});CHECK(e!=stats.elements.end());e->pct=100;e->mode="A1";
  d2d::rules::Fighter defender;bool hit=false;for(int n=0;n<64&&!hit;++n){const auto taken=d2d::rules::monster_blow(defender,15,d2d::rules::Motion::standing,stats,false,rng);if(!taken.hit)continue;hit=true;CHECK(taken.poison>=e->min*10&&taken.poison<=e->max*10&&taken.poison_ticks==e->dur*2);}CHECK(hit);
 }
 puts("PASS original MonStats melee poison x10 rate / x2 duration preserved for Andariel, Radament and mummies on3 difficulties");
 CHECK(poison_shots>20&&other_shots>10);printf("PASS classic monster attack missile rows: %d poison / %d other element cases across3 difficulties\n",poison_shots,other_shots);
 for(const auto& name:{"radament","sandmaggot1","tentaclehead1"}){const auto type=d.monsters.row(name);CHECK(type>=0);auto m=make_monster(d,type,20,20,rng,0);auto& info=d.monsters.types[std::size_t(type)];const auto& row=d.missiles.at(info.miss_a2.empty()?info.miss_a1:info.miss_a2);m.mode=info.miss_a2.empty()?"A1":"A2";
  // A no-SrcDamage shot must not acquire an unrelated owner's poison/fire.
  m.stats.poison_min=9000;m.stats.poison_max=10000;m.stats.poison_len=9999;m.stats.attack_fire_min=m.stats.attack_fire_max=999;
  auto shot=monster_attack_missile(row,m,1,0,1000);check_poison(d,shot);CHECK(shot.src.attack_fire_min==0&&shot.src.attack_fire_max==0);printf("PASS %s own poison, no inherited SrcDamage=0 attack bonus\n",name);
 }
 const auto cast=[&](const char* name,const char* skillname,const char* mode,int diff){
  auto m=make_monster(d,d.monsters.row(name),20,20,rng,diff);const auto id=d.skills.by_name.at(skillname);m.mode=mode;m.unit.mode_ms=1000;m.mode_until=10000;m.skill=id;m.skill_frame=3;m.skill_x=110;m.skill_y=100;
  Foe foe;foe.x=22;foe.y=20;foe.level=15;std::vector<Missile> shots;
  for(unsigned now=2000;shots.empty()&&now<2400;now+=40)monster_update(d,a,m,{&foe,1},rng,now,.04f,crowd,shots);
  CHECK(!shots.empty());return shots;
 };
 for(int diff=0;diff<3;++diff){
  auto shots=cast("mephisto","PrimePoisonNova","A2",diff);for(const auto& shot:shots)check_poison(d,shot);printf("PASS Mephisto poison nova difficulty=%d level=%d count=%zu\n",diff,shots[0].level,shots.size());
  auto orbs=cast("mephisto","MephistoMissile","A2",diff);CHECK(orbs[0].src.a2_min>0&&orbs[0].src.a2_max>=orbs[0].src.a2_min);if(diff==0)CHECK(orbs[0].src.a2_min==44&&orbs[0].src.a2_max==48);printf("PASS Mephisto orb difficulty=%d physical=%d..%d\n",diff,orbs[0].src.a2_min,orbs[0].src.a2_max);
  auto bolts=cast("mephisto","PrimeBolt","A2",diff);CHECK(std::ranges::any_of(bolts[0].src.elements,[](const auto&e){return e.type==1&&e.max>0;}));printf("PASS Mephisto charged bolt uses listed Charged Strike damage difficulty=%d\n",diff);
  auto beams=cast("diablo","DiabLight","SC",diff);CHECK(beams[0].src.a2_min>0&&std::ranges::any_of(beams[0].src.elements,[](const auto&e){return e.type==1&&e.max>0;}));printf("PASS Diablo lightning difficulty=%d physical=%d..%d plus lightning\n",diff,beams[0].src.a2_min,beams[0].src.a2_max);
 }
 World w(&d,-1,-1);w.character.character_class=0;w.character.stats.values[d2d::d2s::kLife]=w.character.stats.values[d2d::d2s::kMaxLife]=256000;w.arrive(&a,21,20,"poison routing test");
 Monster mummy;mummy.stats.level=30;mummy.unit.x=21;mummy.unit.y=20;w.fight.boss_missile(mummy,"corpsepoisoncloud",0,0,std::make_shared<std::vector<int>>(),1000,30);CHECK(w.fight.pending.size()==1);check_poison(d,w.fight.pending[0]);CHECK(w.fight.pending[0].row);
 puts("PASS corpse cloud keeps exact poison payload and existing continuous-cloud handler");
 // A real hostile missile reaches the same Foe poison fields used by player,
 // mercenary and summons, with no second duration/rate conversion.
 auto shots=cast("andariel","AndyPoisonBolt","A1",0);auto shot=shots[0];const auto expected=own_damage(d,shot);shot.x=21;shot.y=20;shot.velocity_x=shot.velocity_y=0;shot.born=1000;shot.dies=5000;
 for(int victim=0;victim<3;++victim){Foe foe;foe.x=21;foe.y=20;foe.level=15;foe.fighter.res[3]=victim*25;bool landed=false;for(int trial=0;trial<64&&!landed;++trial){std::vector<Missile> ms{shot};ms[0].struck=std::make_shared<std::vector<int>>();missiles_update(a,ms,{&foe,1},rng,2000,[](float,float){return std::vector<std::array<int,4>>{};},[](Missile&){return false;},[](int){return true;});landed=foe.poison>0;}CHECK(landed&&foe.poison>=d2d::rules::resisted(expected.elo,foe.fighter.res[3])&&foe.poison<=d2d::rules::resisted(expected.ehi,foe.fighter.res[3])&&foe.poison_ticks==expected.elen);}
 puts("PASS actual hostile missile collision delivers original poison rate/length with0/25/50 resistance");
 w.fight.pending.clear();w.fight.monsters.clear();w.fight.regen.clear();w.fight.missiles.clear();bool poisoned=false;unsigned start=0;
 for(int n=0;n<16&&!poisoned;++n){start=2000+n*40;auto s=shot;s.born=start;s.dies=start+2000;s.struck=std::make_shared<std::vector<int>>();w.fight.missiles={s};w.tick({},start,start-40);poisoned=std::ranges::any_of(w.fight.regen,[](const auto& r){return r.poison;});}
 CHECK(poisoned);w.fight.missiles.clear();const auto before=w.character.stats.get(d2d::d2s::kLife);
 for(unsigned n=1;n<=25;++n)w.tick({},start+n*40,start+(n-1)*40);
 const auto loss=before-w.character.stats.get(d2d::d2s::kLife);CHECK(loss>=2*256&&loss<=8*256);printf("PASS actual player poison tick: %.3f HP lost in1 second, no instant kill\n",loss/256.0);
 return 0;
}catch(const std::exception&e){fprintf(stderr,"%s\n",e.what());return 1;}
