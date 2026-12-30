// SPDX-License-Identifier: GPL-3.0-or-later
#include <combat.hpp>
#include <cstdio>
#include <stdexcept>
using namespace d2d::rules;
#define CHECK(x) do{if(!(x))throw std::runtime_error("pet_monster_blow line "+std::to_string(__LINE__)+": " #x);}while(0)

static MonStats attacker() {
    MonStats s; s.level = 15; s.to_hit = 10000;
    s.a1_min = s.a1_max = 100;                 // fixed physical roll
    s.attack_fire_min = s.attack_fire_max = 50; // fixed fire roll
    // Cold (type 2) then poison (type 3), both always rolled.
    s.elements[0] = {.type = 2, .pct = 100, .min = 20, .max = 20, .dur = 40, .mode = "A1"};
    s.elements[1] = {.type = 3, .pct = 100, .min = 10, .max = 10, .dur = 50, .mode = "A1"};
    return s;
}
static Fighter fighter_from(const Target& t) {
    Fighter d; d.defense = t.armor_class; d.block = t.block;
    d.dr_pct = t.res[0]; d.magic_res = t.res[1];
    d.res = {t.res[2], t.res[3], t.res[4], t.res[5]};
    d.dr_flat = t.dr_flat; d.mdr = t.mdr; d.plr = t.plr;
    d.half_freeze = t.half_freeze; d.cannot_freeze = t.cannot_freeze;
    return d;
}
// Same seed for both calls: pet_monster_blow must reproduce monster_blow
// exactly when given the equivalent Fighter.
static void check_equivalent(const Target& target) {
    const MonStats src = attacker();
    int hits = 0;
    for (int seed = 1; seed <= 200; ++seed) {
        Rng rng_pet{std::uint32_t(seed)};
        const Blow pet = pet_monster_blow(src, target, rng_pet);
        Rng rng_direct{std::uint32_t(seed)};
        const Taken direct = monster_blow(fighter_from(target), target.level, Motion::standing, src, false, rng_direct);
        CHECK(pet.hit == direct.hit && pet.blocked == direct.blocked);
        if (!direct.hit) continue;
        ++hits;
        CHECK(pet.damage == direct.damage);
        CHECK(pet.phys == direct.raw_physical);
        CHECK(pet.poison_ticks == direct.poison_ticks);
        CHECK(pet.poison == int(std::int64_t(direct.poison) * direct.poison_ticks / 256));
        CHECK(pet.chill_ticks == direct.chill_ticks);
    }
    CHECK(hits > 0);
}
int main() try {
    // Baseline: no optional defense.
    check_equivalent(Target{});
    // All optional fields set: flat DR, MDR, PLR, half-freeze.
    Target all; all.level = 15; all.res = {20, 10, 30, 25, 40, 50};
    all.dr_flat = 10; all.mdr = 5; all.plr = 50; all.half_freeze = true;
    check_equivalent(all);
    // cannot_freeze zeroes chill regardless of cold resist.
    Target frozen; frozen.level = 15; frozen.cannot_freeze = true;
    check_equivalent(frozen);
    // Targeted values on a hit (search seeds until one lands).
    {
        Target t; t.level = 15; t.res = {0, 0, 0, 0, 0, 0};
        t.dr_flat = 10; t.mdr = 5; t.plr = 50; t.half_freeze = true;
        bool landed = false;
        for (int seed = 1; seed <= 200 && !landed; ++seed) {
            Rng rng{std::uint32_t(seed)};
            const Blow b = pet_monster_blow(attacker(), t, rng);
            if (!b.hit) continue; landed = true;
            // Physical: 100 - 10 flat = 90; fire: 50 - 5 MDR = 45;
            // cold: 20 - 5 MDR = 15 (MDR applies to every non-physical channel).
            CHECK(b.damage == 90 + 45 + 15);
            CHECK(b.phys == 100);
            // Poison: per-tick 10*10 resisted 0 = 100; ticks 50*2 less 50% PLR = 50.
            CHECK(b.poison_ticks == 50);
            CHECK(b.poison == 100 * 50 / 256);
            // Chill: half-freeze halves 40 -> 20, no cold resist.
            CHECK(b.chill_ticks == 20);
        }
        CHECK(landed);
    }
    {
        Target t; t.level = 15; t.cannot_freeze = true;
        bool landed = false;
        for (int seed = 1; seed <= 200 && !landed; ++seed) {
            Rng rng{std::uint32_t(seed)};
            const Blow b = pet_monster_blow(attacker(), t, rng);
            if (!b.hit) continue; landed = true;
            CHECK(b.chill_ticks == 0);
            CHECK(b.damage == 100 + 50 + 20); // no DR/MDR
        }
        CHECK(landed);
    }
    printf("PASS pet_monster_blow forwards dr_flat/mdr/plr/half_freeze/cannot_freeze\n");
    return 0;
} catch (const std::exception& e) { fprintf(stderr, "%s\n", e.what()); return 1; }
