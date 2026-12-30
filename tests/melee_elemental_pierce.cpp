// SPDX-License-Identifier: GPL-3.0-or-later
// Verify LoD 1.14d -Enemy Elemental Resist (stats 333..336) on melee/weapon hits
// (player_blow) and -100% resistance floor in Fight::target_of().
#include <combat.hpp>
#include <gamedata_load.hpp>
#include <world.hpp>

#include <array>
#include <cstdio>
#include <stdexcept>
#include <string>

using namespace d2d::game;
using namespace d2d::d2s;
namespace rules = d2d::rules;

#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("melee_elemental_pierce line ") + std::to_string(__LINE__) + ": " #x); } while (0)

int main(int argc, char** argv) try {
    if (argc != 2) return 1;

    // 1. Direct player_blow() elemental pierce tests (Fire, Lightning, Cold, Poison)
    {
        rules::Fighter f = rules::simple_fighter(10, 10, 100000);
        f.elem[0] = {100, 100}; // fire
        f.elem[1] = {100, 100}; // lightning
        f.elem[2] = {100, 100}; // cold
        f.elem[3] = {100, 100}; // poison
        f.cold_len = 50;
        f.poison_len = 25;

        rules::Target t;
        t.level = 1;
        t.armor_class = 0;
        t.res = {100, 0, 50, 50, 50, 50}; // phys immune so damage == elem only

        rules::Rng r0{1}, r1{1};
        const auto no_pierce = rules::player_blow(f, t, 80, r0);
        const auto with_pierce = rules::player_blow(f, t, 80, r1, {}, {35, 35, 35, 35});
        CHECK(no_pierce.hit && with_pierce.hit);
        // Without pierce: 3 * (100 * 50 / 100) = 150 elem, 50 poison, 25 chill ticks
        CHECK(no_pierce.damage == 150);
        CHECK(no_pierce.poison == 50);
        CHECK(no_pierce.chill_ticks == 25);
        // With 35 pierce: res becomes 15 -> 3 * 85 = 255 elem, 85 poison, 42 chill ticks
        CHECK(with_pierce.damage == 255);
        CHECK(with_pierce.poison == 85);
        CHECK(with_pierce.chill_ticks == 42);
        std::puts("  OK: player_blow applies -Enemy Resist (fire/ltng/cold/poison) and cold chill length");

        // Immunity MUST NOT be broken by gear pierce (>= 100 res stays 0 damage)
        rules::Target imm = t;
        imm.res = {100, 0, 100, 110, 100, 100};
        rules::Rng ri{2};
        const auto b_imm = rules::player_blow(f, imm, 80, ri, {}, {60, 60, 60, 60});
        CHECK(b_imm.hit && b_imm.damage == 0 && b_imm.poison == 0 && b_imm.chill_ticks == 0);
        std::puts("  OK: gear pierce does NOT break elemental immunities (>= 100)");

        // -100% resistance floor (res 0, pierce 150 -> eff res -100 -> 2x damage)
        rules::Target zero = t;
        zero.res = {100, 0, 0, 0, 0, 0};
        rules::Rng rz{3};
        const auto b_cap = rules::player_blow(f, zero, 80, rz, {}, {150, 150, 150, 150});
        CHECK(b_cap.hit && b_cap.damage == 600 && b_cap.poison == 200);
        std::puts("  OK: gear pierce floors effective resistance at -100% (2x cap)");
    }

    // 2. Vengeance (fire_pct/ltng_pct/cold_pct) and conversion (conv_type) pierce
    {
        rules::Fighter f = rules::simple_fighter(100, 100, 100000);
        rules::Swing v;
        v.fire_pct = 100;
        rules::Target t;
        t.level = 1;
        t.res = {100, 0, 50, 0, 0, 0};
        rules::Rng r0{4}, r1{4};
        const auto a = rules::player_blow(f, t, 80, r0, v, {});
        const auto b = rules::player_blow(f, t, 80, r1, v, {50, 0, 0, 0});
        CHECK(a.damage == 50 && b.damage == 100);

        rules::Swing c;
        c.conv_type = 1; // lightning conversion
        c.conv_pct = 100;
        t.res = {0, 0, 0, 50, 0, 0};
        rules::Rng r2{1}, r3{1};
        const auto c0 = rules::player_blow(f, t, 80, r2, c, {});
        const auto c1 = rules::player_blow(f, t, 80, r3, c, {0, 50, 0, 0});
        CHECK(c0.hit && c1.hit && c0.damage == 50 && c1.damage == 100);
        std::puts("  OK: Vengeance elemental % and conversion skills respect pierce");
    }

    // 3. End-to-end World: Fight::target_of() floors stacked Lower Resist + Conviction at -100%,
    //    and Fight::pierce() carries player stats 333..336.
    setenv("D2D_SERIAL_LOADING", "1", 1);
    auto gd = load_game_data(argv[1], std::filesystem::path(argv[1]) / "LODPatch_114d.exe", 3, false);
    CHECK(gd.has_value());

    rules::Rng rng{13};
    auto made = new_character(*gd, kPaladin, "PiercePal", false, true, rng);
    World w(&*gd, -1, -1);
    w.character.header = made.header;
    w.character.stats = made.stats;
    w.character.character_class = kPaladin;
    w.character.name = made.header.name;
    w.new_game();

    Item sword;
    sword.code = "ssd";
    sword.location = item_location::kEquipped;
    sword.slot = body_location::kRightArm;
    sword.quality = 2;
    sword.identified = true;
    sword.durability = 24;
    sword.max_durability = 24;
    sword.props = {
        {kPassiveFirePierce, 0, 28},
        {kPassiveLightningPierce, 0, 35},
        {kPassiveColdPierce, 0, 40},
        {kPassivePoisonPierce, 0, 50},
    };
    w.character.items = {sword};
    w.fight.update_fighters(0);
    const auto p = w.fight.pierce();
    CHECK(p[0] == 28 && p[1] == 35 && p[2] == 40 && p[3] == 50);

    // Spawn a zombie and apply heavy Lower Resist + Conviction; target.res must floor at -100!
    const int ztype = gd->monsters.row("zombie1");
    CHECK(ztype >= 0);
    Monster z = make_monster(*gd, ztype, w.player.x + 1.f, w.player.y, rng, 0);
    const int lr = gd->skills.by_name.at("Lower Resist");
    const int conv = gd->skills.by_name.at("Conviction");
    z.curse = {lr, 20, 100000};
    z.boss_res = {0, 0, 0, 0, 0, 0};
    w.fight.add_monster(z);
    w.fight.aura_sources.push_back({conv, 25, false, 0, 50.f});
    const auto tgt = w.fight.target_of(w.fight.monsters.size() - 1);
    CHECK(tgt.res[2] == -100 && tgt.res[3] == -100 && tgt.res[4] == -100);

    // Unbreakable immune monster stays >= 100 even under stacked LR + Conviction (1/5 penalty)
    Monster imm_z = z;
    imm_z.boss_res = {0, 0, 200, 200, 200, 0};
    w.fight.add_monster(imm_z);
    const auto imm_tgt = w.fight.target_of(w.fight.monsters.size() - 1);
    CHECK(imm_tgt.res[2] >= 100 && imm_tgt.res[3] >= 100 && imm_tgt.res[4] >= 100);
    std::puts("  OK: World Fight::target_of() floors stacked Lower Resist + Conviction at -100%");

    std::puts("PASS: melee elemental pierce and target resistance -100% floor verified on real LoD 1.14d MPQs");
    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL: %s\n", e.what());
    return 1;
}
