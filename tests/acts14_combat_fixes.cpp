// SPDX-License-Identifier: GPL-3.0-or-later
#include <gamedata_load.hpp>
#include <world.hpp>

#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <string>

using namespace d2d::game;
using namespace d2d::d2s;

#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("acts14_combat_fixes line ") + std::to_string(__LINE__) + ": " #x); } while (0)

static void set_skill_level(const GameData& d, Character& c, int skill_id, std::uint8_t lvl) {
    const auto& ids = d.skills.class_ids[std::size_t(c.character_class)];
    for (std::size_t i = 0; i < ids.size() && i < c.stats.skills.size(); ++i)
        if (ids[i] == skill_id) c.stats.skills[i] = lvl;
}

static Level make_open_level(int id = 2) {
    Level area;
    area.id = id;
    area.ds1 = d2d::ds1::Map(48, 48, 0, 1);
    area.walk.assign(240 * 240, 0);
    return area;
}

int main(int argc, char** argv) try {
    if (argc < 2) return 1;
    setenv("D2D_SERIAL_LOADING", "1", 1);
    auto data = load_game_data(argv[1], std::filesystem::path(argv[1]) / "LODPatch_114d.exe", 3, false);
    CHECK(data);
    auto& d = *data;

    // 1. High-FCR kModeSC casts must scale their action frame by prate.
    {
        d2d::rules::Rng rng{ 101 };
        auto made = new_character(d, kSorceress, "FastCast", false, true, rng);
        Character c;
        c.name = made.header.name; c.header = made.header; c.character_class = kSorceress;
        c.stats = made.stats; c.items = made.items;
        c.stats.values[kLevel] = 30;
        c.stats.values[kMana] = c.stats.values[kMaxMana] = 500 * 256;
        // Equip 200% FCR ring so kModeSC finishes faster than unscaled action_ms().
        auto ring = d2d::rules::generate_item(d.rules, "rin", 30, 4, rng);
        ring.location = item_location::kEquipped;
        ring.slot = body_location::kRightRing;
        ring.props = { { kFasterCastRate, 0, 200 } };
        c.items.push_back(ring);

        const int fire_bolt = d.skills.by_name.at("Fire Bolt");
        set_skill_level(d, c, fire_bolt, 5);

        Level area = make_open_level(2);
        World w(&d, -1, -1);
        w.character = c;
        w.arrive(&area, 20.f, 20.f, "fcr");
        w.fight.update_fighters(1000);
        CHECK(w.fight.player_combat.fcr >= 200);

        // 1a. Scroll cast (Town Portal) at 200% FCR must set portal_due before pmode ends.
        const int tp_book = d.skills.by_name.at("Book of Townportal");
        CHECK(w.fight.cast_scroll(tp_book, 1000));
        CHECK(w.fight.prate > 1.5f);
        for (std::uint32_t t = 1040; t <= 1800; t += 40)
            w.fight.player_modes(false, t, 0.04f);
        CHECK(w.fight.portal_due);
        CHECK(w.fight.pmode < 0);

        // 1b. Missile cast (Fire Bolt) at 200% FCR must spawn a missile before pmode ends.
        w.fight.portal_due = false;
        w.fight.missiles.clear();
        w.fight.pending.clear();
        CHECK(w.fight.cast_missile(fire_bolt, 26.f, 20.f, 2000));
        bool saw_missile = false;
        for (std::uint32_t t = 2040; t <= 2800; t += 40) {
            w.fight.player_modes(false, t, 0.04f);
            if (!w.fight.pending.empty() || !w.fight.missiles.empty()) saw_missile = true;
        }
        CHECK(saw_missile);
        CHECK(w.fight.pmode < 0);
        std::puts("PASS 1: 200% FCR kModeSC scroll & missile casts execute on scaled action frame");
    }

    // 2. Whirlwind and Charge looping & termination safety.
    {
        d2d::rules::Rng rng{ 202 };
        // 2a. Whirlwind crosses >5 cells instead of stopping after one sequence cycle,
        // and terminates cleanly on reaching destination.
        auto made = new_character(d, kBarbarian, "Whirler", false, true, rng);
        Character c;
        c.name = made.header.name; c.header = made.header; c.character_class = kBarbarian;
        c.stats = made.stats; c.items = made.items;
        c.stats.values[kLevel] = 35;
        c.stats.values[kMana] = c.stats.values[kMaxMana] = 500 * 256;
        const int ww = d.skills.by_name.at("Whirlwind");
        set_skill_level(d, c, ww, 5);

        Level area = make_open_level(2);
        World w(&d, -1, -1);
        w.character = c;
        w.arrive(&area, 15.f, 20.f, "ww");
        w.fight.update_fighters(1000);
        w.fight.attack_skill = ww; w.fight.attack_mon = -1; w.fight.move_x = 25.f; w.fight.move_y = 20.f;
        CHECK(w.fight.start_swing(1000));
        CHECK(w.fight.seq_loop);
        CHECK(w.fight.pmode_until == ~0u);
        for (std::uint32_t t = 1040; t <= 8000; t += 40)
            w.fight.player_modes(false, t, 0.04f);
        CHECK(w.player.x > 24.5f);
        CHECK(w.fight.pmode < 0);

        // 2b. Charge sprints across 8 cells to a monster, hits it, and finishes cleanly.
        auto pmade = new_character(d, kPaladin, "Charger", false, true, rng);
        Character pc;
        pc.name = pmade.header.name; pc.header = pmade.header; pc.character_class = kPaladin;
        pc.stats = pmade.stats; pc.items = pmade.items;
        pc.stats.values[kLevel] = 35;
        pc.stats.values[kMana] = pc.stats.values[kMaxMana] = 500 * 256;
        const int charge = d.skills.by_name.at("Charge");
        set_skill_level(d, pc, charge, 5);

        World pw(&d, -1, -1);
        pw.character = pc;
        pw.arrive(&area, 15.f, 20.f, "charge");
        pw.fight.update_fighters(1000);
        auto foe = make_monster(d, d.monsters.row("zombie1"), 25.f, 20.f, rng, 0);
        foe.hit_points = 5000 * 256;
        foe.stats.armor_class = 0;
        pw.fight.monsters.push_back(foe);
        pw.fight.mon_level = &area;
        pw.fight.attack_skill = charge; pw.fight.attack_mon = 0; pw.fight.move_x = 25.f; pw.fight.move_y = 20.f;
        CHECK(pw.fight.start_swing(1000));
        CHECK(pw.fight.seq_loop);
        CHECK(pw.fight.pmode_until == ~0u);
        for (std::uint32_t t = 1040; t <= 4000; t += 40)
            pw.fight.player_modes(false, t, 0.04f);
        CHECK(pw.player.x > 22.f);
        CHECK(pw.fight.pmode < 0);

        // 2c. Charge blocked by a wall terminates cleanly (no infinite pmode_until == ~0u).
        Level walled = make_open_level(2);
        // Block a vertical wall at x = 18 in subtiles (5 subtiles per tile => subtile x = 90..94).
        for (int sy = 0; sy < 240; ++sy)
            for (int sx = 90; sx < 95; ++sx)
                walled.walk[std::size_t(sy) * 240 + std::size_t(sx)] = 1;
        pw.arrive(&walled, 15.f, 20.f, "charge-wall");
        pw.fight.update_fighters(5000);
        auto foe2 = make_monster(d, d.monsters.row("zombie1"), 25.f, 20.f, rng, 0);
        pw.fight.monsters = { foe2 };
        pw.fight.mon_level = &walled;
        pw.fight.attack_skill = charge; pw.fight.attack_mon = 0; pw.fight.move_x = 25.f; pw.fight.move_y = 20.f;
        CHECK(pw.fight.start_swing(5000));
        for (std::uint32_t t = 5040; t <= 8000; t += 40)
            pw.fight.player_modes(false, t, 0.04f);
        CHECK(pw.fight.pmode < 0);
        CHECK(!pw.fight.seq_loop);
        std::puts("PASS 2: Whirlwind & Charge loop across distance and terminate cleanly on arrival or wall");
    }

    // 3. Act I Search for Cain with scroll held on cursor (bks -> bkd -> Cairn Stones).
    {
        d2d::rules::Rng rng{ 303 };
        auto made = new_character(d, kAmazon, "CainTest", false, true, rng);
        Character c;
        c.name = made.header.name; c.header = made.header; c.character_class = kAmazon;
        c.stats = made.stats; c.items = made.items;

        Level stony = make_open_level(4); // Stony Field
        // Place the 5 Cairn Stones (object ids 17..21)
        for (int oid = 17; oid <= 21; ++oid) {
            Npc stone;
            stone.object_id = oid;
            stone.operate_fn = 9;
            stone.x = 20.f + float(oid - 17);
            stone.y = 20.f;
            stony.npcs.push_back(stone);
        }

        World w(&d, -1, -1);
        w.character = c;
        w.arrive(&stony, 20.f, 20.f, "cain");
        w.cain.ordered = true;
        w.cain.order = { 17, 18, 19, 20, 21 };

        // Put Scroll of Inifuss ("bks") on cursor (held), NOT in character.items.
        Item scroll;
        scroll.code = "bks";
        w.held = scroll;
        w.cain.state = 4; // has bark scroll, ready for Akara decipher
        d2d::rules::quest::set(w.quests(), d2d::rules::CainQuest::kQuest, 2);
        w.act1_said(d2d::rules::monster_ids::kAkara, 112);
        CHECK(w.held && w.held->code == "bkd");

        // Now touch all 5 Cairn Stones in order with "bkd" still held on cursor.
        for (std::size_t idx = 0; idx < 5; ++idx)
            w.cain_operate(int(idx), 1000 + std::uint32_t(idx) * 100);
        CHECK(!w.held.has_value());
        CHECK(w.portal[2].level == &stony);
        std::puts("PASS 3: Search for Cain deciphers and consumes cursor-held bks/bkd without crash");
    }

    // 4. Barbarian Sword Mastery (aura=1 in Skills.txt), Paladin Resist Fire & Blessed Aim passives + active cap.
    {
        d2d::rules::Rng rng{ 404 };
        // 4a. Barbarian Sword Mastery (id 127 has aura=1 in 1.14d Skills.txt!)
        auto bmade = new_character(d, kBarbarian, "MasteryBarb", false, true, rng);
        Character bc;
        bc.name = bmade.header.name; bc.header = bmade.header; bc.character_class = kBarbarian;
        bc.stats = bmade.stats; bc.items = bmade.items;
        bc.stats.values[kLevel] = 20;
        // Equip a Short Sword ("ssd")
        bc.items.clear();
        auto sword = d2d::rules::generate_item(d.rules, "ssd", 10, 2, rng);
        sword.location = item_location::kEquipped;
        sword.slot = body_location::kRightArm;
        bc.items.push_back(sword);

        Level area = make_open_level(2);
        World bw(&d, -1, -1);
        bw.character = bc;
        bw.arrive(&area, 20.f, 20.f, "mastery");
        bw.fight.update_fighters(1000);
        const int base_ar = bw.fight.player_combat.attack_rating;
        const int base_crit = bw.fight.player_combat.mastery_crit;
        CHECK(base_crit == 0);

        const int sword_mastery = d.skills.by_name.at("Sword Mastery");
        CHECK(d.skills.get(sword_mastery)->aura); // verify 1.14d really marks Sword Mastery aura=1
        set_skill_level(d, bw.character, sword_mastery, 10);
        bw.fight.update_fighters(1040);
        CHECK(bw.fight.player_combat.attack_rating > base_ar);
        CHECK(bw.fight.player_combat.mastery_crit > 0);

        // 4b. Paladin Resist Fire passive (+blvl/2) vs active (+blvl, capped at 95), Blessed Aim passive vs active,
        // and Fanaticism/Holy Fire NOT leaking when inactive.
        auto pmade = new_character(d, kPaladin, "AuraPala", false, true, rng);
        Character pc;
        pc.name = pmade.header.name; pc.header = pmade.header; pc.character_class = kPaladin;
        pc.stats = pmade.stats; pc.items = pmade.items;
        pc.stats.values[kLevel] = 30;
        auto res_ring = d2d::rules::generate_item(d.rules, "rin", 30, 4, rng);
        res_ring.location = item_location::kEquipped;
        res_ring.slot = body_location::kRightRing;
        res_ring.props = { { kFireResist, 0, 90 } };
        pc.items.push_back(res_ring);

        const int res_fire = d.skills.by_name.at("Resist Fire");
        const int blessed_aim = d.skills.by_name.at("Blessed Aim");
        const int holy_fire = d.skills.by_name.at("Holy Fire");
        const int fanaticism = d.skills.by_name.at("Fanaticism");

        World pw(&d, -1, -1);
        pw.character = pc;
        pw.arrive(&area, 20.f, 20.f, "auras");
        pw.character.header.right_skill = 0;
        pw.fight.update_fighters(1000);
        const int ar_before_ba = pw.fight.player_combat.ar_pct;
        CHECK(pw.character.panel.res_cap[0] == 75);
        CHECK(pw.fight.player_combat.res[0] == 75);

        // Invest 10 hard points into Resist Fire, Blessed Aim, Holy Fire, Fanaticism — none active yet.
        set_skill_level(d, pw.character, res_fire, 10);
        set_skill_level(d, pw.character, blessed_aim, 10);
        set_skill_level(d, pw.character, holy_fire, 10);
        set_skill_level(d, pw.character, fanaticism, 10);
        pw.fight.update_fighters(1040);
        // Resist Fire inactive passive: +10/2 = +5 max fire res => 80
        CHECK(pw.character.panel.res_cap[0] == 80);
        CHECK(pw.fight.player_combat.res[0] == 80);
        // Blessed Aim inactive passive: +10*5% = +50% AR
        CHECK(pw.fight.player_combat.ar_pct == ar_before_ba + 50);
        // Holy Fire inactive: MUST NOT leak weapon fire damage
        CHECK(pw.fight.player_combat.elem[0].second == 0);

        // Activate Resist Fire: active max fire res is +10 (85 total), NOT 80 and NOT double-stacked 90!
        pw.character.header.right_skill = std::uint32_t(res_fire);
        pw.fight.aura = res_fire;
        pw.fight.update_fighters(1080);
        CHECK(pw.character.panel.res_cap[0] == 85);
        CHECK(pw.fight.player_combat.res[0] == 85);

        // Activate Blessed Aim: active AR bonus is ln34 at lvl 10 (+210%), NOT replaced by +50% and NOT double-stacked!
        pw.character.header.right_skill = std::uint32_t(blessed_aim);
        pw.fight.aura = blessed_aim;
        pw.fight.update_fighters(1120);
        CHECK(pw.fight.player_combat.ar_pct == ar_before_ba + 210);
        CHECK(pw.character.panel.res_cap[0] == 80); // Resist Fire fell back to passive +5

        // Activate Holy Fire: caster now receives weapon fire damage.
        pw.character.header.right_skill = std::uint32_t(holy_fire);
        pw.fight.aura = holy_fire;
        pw.fight.update_fighters(1160);
        CHECK(pw.fight.player_combat.elem[0].second > 0);
        std::puts("PASS 4: Sword Mastery + Resist Fire / Blessed Aim / Holy Fire passive & active aura rules verified");
    }

    // 5. Enchant fire damage applied on summoned pets (pet_attack_fighter).
    {
        d2d::rules::Rng rng{ 505 };
        auto made = new_character(d, kSorceress, "Enchanter", false, true, rng);
        Character c;
        c.name = made.header.name; c.header = made.header; c.character_class = kSorceress;
        c.stats = made.stats; c.items = made.items;
        c.stats.values[kLevel] = 30;

        Level area = make_open_level(2);
        World w(&d, -1, -1);
        w.character = c;
        w.arrive(&area, 20.f, 20.f, "enchant");
        w.fight.update_fighters(1000);

        Fight::Pet pet;
        pet.where = &area;
        pet.monster = make_monster(d, d.monsters.row("necroskeleton"), 21.f, 20.f, rng, 0);
        pet.monster.id = 777;
        pet.monster.hit_points = 100 * 256;
        pet.monster.stats.to_hit = 1 << 20;
        w.fight.pets.push_back(pet);
        const int enchant_id = d.skills.by_name.at("Enchant");
        w.fight.enchant(*d.skills.get(enchant_id), 10, 2, 777, 1000);
        const auto fighter = w.fight.pet_attack_fighter(w.fight.pets[0]);
        CHECK(fighter.elem[0].first > 0 && fighter.elem[0].second >= fighter.elem[0].first);

        // Attack a 100% physical-immune, 0% fire-resist target: must deal fire damage!
        d2d::rules::Target phys_immune;
        phys_immune.level = 1;
        phys_immune.armor_class = 0;
        phys_immune.res[0] = 100; // physical immune
        phys_immune.res[2] = 0;   // 0% fire resist
        int hits = 0;
        for (int n = 0; n < 20; ++n) {
            const auto blow = d2d::rules::player_blow(fighter, phys_immune, 30, rng);
            if (!blow.hit) continue;
            ++hits;
            CHECK(blow.damage >= fighter.elem[0].first && blow.damage <= fighter.elem[0].second);
        }
        CHECK(hits > 0);
        std::puts("PASS 5: Enchanted summoned pet carries fire damage in pet_attack_fighter and hurts physical-immune targets");
    }


    // 6. Static Field enforces DifficultyLevels.txt StaticFieldMin (0% / 33% / 50%),
    //    never kills a monster, respects lightning immunity, and applies non-immune pierce.
    {
        CHECK(d.static_field_min[0] == 0 && d.static_field_min[1] == 33 && d.static_field_min[2] == 50);
        const int sf_id = d.skills.by_name.at("Static Field");
        const auto* sf = d.skills.get(sf_id);
        CHECK(sf != nullptr);
        Level area = make_open_level(2);
        auto run_casts = [&](int difficulty, int res_ltng, int pierce_ltng, int max_hp, int start_hp) {
            d2d::rules::Rng rng{ 606 };
            auto made = new_character(d, kSorceress, "StaticSorc", false, true, rng);
            Character c;
            c.name = made.header.name; c.header = made.header; c.character_class = kSorceress;
            c.stats = made.stats; c.items = made.items;
            c.stats.values[kLevel] = 60;
            c.header.difficulty[0] = std::uint8_t(difficulty == 0 ? 0x80 : 0);
            c.header.difficulty[1] = std::uint8_t(difficulty == 1 ? 0x80 : 0);
            c.header.difficulty[2] = std::uint8_t(difficulty == 2 ? 0x80 : 0);
            if (pierce_ltng > 0) {
                auto ring = d2d::rules::generate_item(d.rules, "rin", 30, 4, rng);
                ring.location = item_location::kEquipped;
                ring.slot = body_location::kRightRing;
                ring.props = { { kPassiveLightningPierce, 0, pierce_ltng } };
                c.items.push_back(ring);
            }
            World w(&d, -1, -1);
            w.character = c;
            w.arrive(&area, 20.f, 20.f, "static-field");
            w.fight.update_fighters(1000);
            auto target = make_monster(d, d.monsters.row("zombie1"), 21.f, 20.f, rng, difficulty);
            target.stats.hit_points = max_hp;
            target.hit_points = start_hp;
            target.boss_res[3] = res_ltng - d.monsters.types[std::size_t(target.type)].diff[std::size_t(difficulty)].res[3];
            w.fight.monsters = { target };
            w.fight.mon_level = &area;
            for (int n = 0; n < 30; ++n)
                w.fight.spot(*sf, 1100 + std::uint32_t(n) * 40, { 20.f, 20.f, 10, -1, 21.f, 20.f, false });
            return w.fight.monsters[0].hit_points;
        };
        const int max_hp = 10000;
        CHECK(run_casts(0, 0, 0, max_hp, max_hp) >= 1);
        CHECK(run_casts(1, 0, 0, max_hp, max_hp) == 3300);
        CHECK(run_casts(2, 0, 0, max_hp, max_hp) == 5000);
        // Lightning-immune target takes no damage even with pierce.
        CHECK(run_casts(2, 100, 50, max_hp, max_hp) == max_hp);
        // Non-immune lightning target benefits from pierce on a single hit (verify exact floor still holds).
        CHECK(run_casts(2, 50, 25, max_hp, max_hp) == 5000);
        // Already below floor: takes 0 additional damage.
        CHECK(run_casts(2, 0, 0, max_hp, 4000) == 4000);
        // Single hit with pierce vs without pierce.
        {
            d2d::rules::Rng rng{ 607 };
            auto single = [&](int pierce_ltng) {
                auto made = new_character(d, kSorceress, "StaticPierce", false, true, rng);
                Character c;
                c.name = made.header.name; c.header = made.header; c.character_class = kSorceress;
                c.stats = made.stats; c.items = made.items;
                c.stats.values[kLevel] = 60;
                c.header.difficulty[0] = 0x80;
                if (pierce_ltng > 0) {
                    auto ring = d2d::rules::generate_item(d.rules, "rin", 30, 4, rng);
                    ring.location = item_location::kEquipped;
                    ring.slot = body_location::kRightRing;
                    ring.props = { { kPassiveLightningPierce, 0, pierce_ltng } };
                    c.items.push_back(ring);
                }
                World w(&d, -1, -1);
                w.character = c;
                w.arrive(&area, 20.f, 20.f, "sf-pierce");
                w.fight.update_fighters(1000);
                auto target = make_monster(d, d.monsters.row("zombie1"), 21.f, 20.f, rng, 0);
                target.stats.hit_points = max_hp; target.hit_points = max_hp;
                target.boss_res[3] = 50 - d.monsters.types[std::size_t(target.type)].diff[0].res[3];
                w.fight.monsters = { target };
                w.fight.mon_level = &area;
                w.fight.spot(*sf, 1100, { 20.f, 20.f, 10, -1, 21.f, 20.f, false });
                return w.fight.monsters[0].hit_points;
            };
            CHECK(single(25) < single(0));
        }
        std::puts("PASS 6: Static Field respects DifficultyLevels.txt 0%/33%/50% HP floor, lightning immunity and non-immune pierce");
    }



    // Corpse Explosion applies passive fire pierce to non-immune targets without breaking fire immunity.
    {
        const int ce_id = d.skills.by_name.at("Corpse Explosion");
        const auto* ce = d.skills.get(ce_id);
        CHECK(ce != nullptr);
        Level area = make_open_level(2);
        auto run_ce = [&](int fire_res, int fire_pierce) {
            d2d::rules::Rng rng{ 777 };
            auto made = new_character(d, kNecromancer, "CeNecro", false, true, rng);
            Character c;
            c.name = made.header.name; c.header = made.header; c.character_class = kNecromancer;
            c.stats = made.stats; c.items = made.items;
            c.stats.values[kLevel] = 40;
            if (fire_pierce > 0) {
                auto ring = d2d::rules::generate_item(d.rules, "rin", 30, 4, rng);
                ring.location = item_location::kEquipped; ring.slot = body_location::kRightRing;
                ring.props = { { kPassiveFirePierce, 0, fire_pierce } };
                c.items.push_back(ring);
            }
            World w(&d, -1, -1);
            w.character = c;
            w.arrive(&area, 20.f, 20.f, "ce");
            w.fight.update_fighters(1000);
            w.fight.rng = d2d::rules::Rng{ 888 };
            auto body = make_monster(d, d.monsters.row("zombie1"), 20.f, 20.f, rng, 0);
            body.mode = "DD"; body.hit_points = 0; body.stats.hit_points = 1000; body.corpse_used = false;
            auto target = make_monster(d, d.monsters.row("zombie1"), 20.5f, 20.f, rng, 0);
            target.stats.hit_points = target.hit_points = 10000;
            target.boss_res[0] = 100 - d.monsters.types[std::size_t(target.type)].diff[0].res[0];
            target.boss_res[2] = fire_res - d.monsters.types[std::size_t(target.type)].diff[0].res[2];
            w.fight.monsters = { body, target };
            w.fight.mon_level = &area;
            w.fight.corpse_blast(*ce, 10, 0, 1100);
            return 10000 - w.fight.monsters[1].hit_points;
        };
        const int dmg0 = run_ce(50, 0), dmg50 = run_ce(50, 50), dmg_imm = run_ce(100, 50);
        CHECK(dmg0 > 0 && dmg50 == dmg0 * 2 && dmg_imm == 0);
        std::puts("PASS CE: Corpse Explosion applies fire pierce to non-immune targets and respects fire immunity");
    }

    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL: %s\n", e.what());
    return 1;
}
