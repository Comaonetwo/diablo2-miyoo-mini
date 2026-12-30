// SPDX-License-Identifier: GPL-3.0-or-later
// QUEST-003: all five town healers (Akara, Fara, Ormus, Jamella, Malah)
// restore full player/merc/pet vitals and clear poison and curses.
// Mirrors World::talk's healer path: rules::heal(character.stats) + fight.cure().
#include <gamedata_load.hpp>
#include <rules.hpp>
#include <world.hpp>
#include <cstdio>
#include <stdexcept>
using namespace d2d::game;
using namespace d2d::d2s;
#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("CHECK failed: ") + #x + " line " + std::to_string(__LINE__)); } while (0)

int main(int argc, char** argv) try {
    if (argc != 2) throw std::runtime_error("usage: d2-town-healers-test <game-data-dir>");
    auto gd = load_game_data(argv[1], {}, 3);
    CHECK(gd.has_value());
    using namespace d2d::rules::monster_ids;
    const int healers[] = {kAkara, kFara, kOrmus, kJamella, kMalah};
    for (int hc : healers) CHECK(d2d::rules::is_healer(hc));
    CHECK(!d2d::rules::is_healer(kCain));
    CHECK(!d2d::rules::is_healer(kCharsi));

    for (int hc : healers) {
        World w(&*gd, -1, -1);
        auto& s = w.character.stats.values;
        s[kLife] = 256; s[kMaxLife] = 500 << 8;
        s[kMana] = 0;   s[kMaxMana] = 200 << 8;
        s[kStamina] = 0; s[kMaxStamina] = 300 << 8;
        w.fight.regen.push_back({-1.0, 0.0, 9000, true});  // active poison
        w.fight.curses[0] = {1, 1, 9000};                  // player curse
        w.fight.curses[1] = {2, 1, 9000};                  // merc curse
        w.fight.marks[0] = {3, 1, 9000};
        w.fight.marks[1] = {3, 1, 9000};
        w.fight.merc_st.life = 1000;
        w.merc.emplace(); w.merc->hit_points = 1; w.merc->poison_until = 9000;
        Fight::Pet pet; pet.monster.hit_points = 1; pet.monster.stats.hit_points = 800;
        pet.monster.poison_until = 9000; pet.monster.curse = {1, 1, 9000}; pet.monster.cry = {2, 1, 9000};
        w.fight.pets.push_back(pet);

        // The healer path in World::talk.
        CHECK(d2d::rules::is_healer(hc));
        d2d::rules::heal(w.character.stats);
        CHECK(w.fight.cure(1000));

        CHECK(s[kLife] == s[kMaxLife] && s[kMana] == s[kMaxMana] && s[kStamina] == s[kMaxStamina]);
        CHECK(w.fight.regen.empty());
        CHECK(w.fight.curses[0].until == 0 && w.fight.curses[1].until == 0);
        CHECK(w.fight.marks[0].until == 0 && w.fight.marks[1].until == 0);
        CHECK(w.merc && w.merc->hit_points == w.fight.merc_max_life() && w.merc->poison_until == 0);
        CHECK(w.fight.pets[0].monster.hit_points == 800);
        CHECK(w.fight.pets[0].monster.poison_until == 0 && w.fight.pets[0].monster.curse.until == 0 && w.fight.pets[0].monster.cry.until == 0);
    }
    // A merc-only curse must still report a cure (regression: only curses[0] was checked).
    {
        World w(&*gd, -1, -1);
        w.fight.curses[1] = {2, 1, 9000};
        CHECK(w.fight.cure(1000));
        CHECK(w.fight.curses[1].until == 0);
        CHECK(!w.fight.cure(1000));  // nothing left to cure
    }
    std::printf("PASS all 5 healers (Akara/Fara/Ormus/Jamella/Malah) restore life/mana/stamina, merc and pet life, and clear poison/curses/marks\n");
    return 0;
} catch (const std::exception& e) { std::fprintf(stderr, "FAIL: %s\n", e.what()); return 1; }
