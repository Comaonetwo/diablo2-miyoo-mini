// SPDX-License-Identifier: GPL-3.0-or-later
// LoD 1.14d incoming-damage order (components/rules/combat.hpp,
// incoming_damage): Energy Shield -> Bone Armor (physical only) /
// Cyclone Armor (fire, then cold, then lightning) -> flat DR/MDR ->
// % resistance -> % absorb (clamped to 40%) -> flat absorb.
// Channels: 0 physical, 1 fire, 2 lightning, 3 cold, 4 magic.
// Fighter res/absorb order: fire, lightning, cold (, magic).
#include <combat.hpp>
#include <cstdio>
#include <stdexcept>
using namespace d2d::rules;
#define CHECK(x) do{if(!(x))throw std::runtime_error("incoming_damage_order line "+std::to_string(__LINE__)+": " #x);}while(0)

static constexpr std::int64_t U = 256; // one whole point in 8.8 precision

int main() try {
    // % absorb clamps to 40% and runs after % resistance, flat absorb last:
    // 100 -> 50 (res 50) -> 20 absorbed -> 10 flat -> 20 taken, 30 healed.
    // (Flat-first would give 16 taken / 34 healed; no clamp would give 10.)
    for (int channel = 1; channel < 5; ++channel) {
        Fighter d; d.res = {50, 50, 50, 0}; d.magic_res = 50;
        d.absorb_pct[std::size_t(channel - 1)] = 50;
        d.absorb_flat[std::size_t(channel - 1)] = 10;
        IncomingChannels raw{}; raw[std::size_t(channel)] = 100 * U;
        const auto hit = incoming_damage(d, raw);
        CHECK(hit.life_damage == 20 * U && hit.life_heal == 30 * U);
        CHECK(hit.damage == 20);
    }

    // Flat DR/MDR runs before % resistance: 100 - 10 flat = 90, then 50%
    // resistance leaves 45 (resistance-first would leave 40).
    { Fighter d; d.dr_flat = 10; d.dr_pct = 50;
      CHECK(incoming_damage(d, {100 * U, 0, 0, 0, 0}).life_damage == 45 * U); }
    { Fighter d; d.mdr = 10; d.res[0] = 50;
      CHECK(incoming_damage(d, {0, 100 * U, 0, 0, 0}).life_damage == 45 * U); }

    // Magic uses magic_res + absorb[3], not res[3] (poison).
    { Fighter d; d.magic_res = 50; d.res[3] = 100;
      d.absorb_pct[3] = 50; d.absorb_flat[3] = 10;
      const auto hit = incoming_damage(d, {0, 0, 0, 0, 100 * U});
      CHECK(hit.life_damage == 20 * U && hit.life_heal == 30 * U);
      CHECK(hit.elemental == 0); // magic is not elemental
    }

    // Negative resistance clamps at -100 and increases damage; negative
    // absorb_flat is ignored.
    { Fighter d; d.res[0] = -50;
      CHECK(incoming_damage(d, {0, 100 * U, 0, 0, 0}).life_damage == 150 * U); }
    { Fighter d; d.absorb_flat[0] = -5;
      const auto hit = incoming_damage(d, {0, 100 * U, 0, 0, 0});
      CHECK(hit.life_damage == 100 * U && hit.life_heal == 0); }

    // Energy Shield caps at 95% and converts at energy_per16.
    { IncomingShield s; s.energy_pct = 100; s.energy_per16 = 16; s.mana = 1000 * U;
      const auto hit = incoming_damage(Fighter{}, {100 * U, 0, 0, 0, 0}, &s);
      CHECK(hit.life_damage == 5 * U && s.mana == 905 * U); }
    // Insufficient mana limits the redirect (existing fractional case).
    { IncomingShield s; s.energy_pct = 50; s.energy_per16 = 12; s.mana = U;
      const auto hit = incoming_damage(Fighter{}, {128, 0, 0, 0, 0}, &s);
      CHECK(hit.life_damage == 64 && s.mana == 208); }

    // Energy Shield runs before Bone/Cyclone and drains mana channel by
    // channel: physical's 50% redirect (cost 100 mana at per16 32)
    // exhausts the pool, so fire gets no redirect. Bone (60) then takes
    // all remaining physical, and fire is resisted (75% -> 25).
    { Fighter d; d.res[0] = 75;
      IncomingShield s; s.energy_pct = 50; s.energy_per16 = 32;
      s.mana = 100 * U; s.bone = 60 * U;
      const auto hit = incoming_damage(d, {100 * U, 100 * U, 0, 0, 0}, &s);
      CHECK(s.mana == 0 && s.bone == 10 * U);
      CHECK(hit.life_damage == 25 * U && hit.physical == 0 && hit.elemental == 25); }

    // Bone absorbs only physical, Cyclone only fire/lightning/cold:
    // physical 100 -> 40 (bone 60); fire 100, lightning 100, cold 100
    // -> fire 0, cold 80, lightning 100 (cyclone 120, fire first);
    // magic 100 untouched by both pools.
    { IncomingShield s; s.bone = 60 * U; s.cyclone = 120 * U;
      const auto hit = incoming_damage(Fighter{}, {100 * U, 100 * U, 100 * U, 100 * U, 100 * U}, &s);
      CHECK(s.bone == 0 && s.cyclone == 0);
      CHECK(hit.life_damage == 320 * U && hit.physical == 40 && hit.elemental == 180); }

    // Cyclone order is fire -> cold -> lightning, proven through
    // differing resistances: cyclone 150 leaves fire 0, cold 50,
    // lightning 100; cold 50% resist -> 25. Total 125 (lightning-first
    // would leave lightning 50 / cold 100 -> 100).
    { Fighter d; d.res = {0, 0, 50, 0};
      IncomingShield s; s.cyclone = 150 * U;
      const auto hit = incoming_damage(d, {0, 100 * U, 100 * U, 100 * U, 0}, &s);
      CHECK(s.cyclone == 0 && hit.life_damage == 125 * U); }

    // Full pipeline on every channel: 50% ES (per16 32, mana 500),
    // bone 20, cyclone 20, DR/MDR 10, dr_pct/res/magic_res 50,
    // absorb_pct 50 (clamped 40), absorb_flat 10.
    // After ES each channel is 50. Bone: physical 30. Cyclone: fire 30.
    //   physical: 30-10=20, 50% -> 10
    //   fire:     30-10=20, 50% -> 10, %abs 4, flat 6 -> 0, heal 10
    //   lightning/cold/magic: 50-10=40, 50% -> 20, %abs 8, flat 10 -> 2, heal 18
    { Fighter d; d.dr_flat = 10; d.dr_pct = 50; d.mdr = 10;
      d.res = {50, 50, 50, 0}; d.magic_res = 50;
      d.absorb_pct = {50, 50, 50, 50}; d.absorb_flat = {10, 10, 10, 10};
      IncomingShield s; s.energy_pct = 50; s.energy_per16 = 32;
      s.mana = 500 * U; s.bone = 20 * U; s.cyclone = 20 * U;
      const auto hit = incoming_damage(d, {100 * U, 100 * U, 100 * U, 100 * U, 100 * U}, &s);
      CHECK(s.mana == 0 && s.bone == 0 && s.cyclone == 0);
      CHECK(hit.life_damage == 16 * U && hit.life_heal == 64 * U);
      CHECK(hit.physical == 10 && hit.elemental == 4 && hit.damage == 16); }

    // Negative raw channels are clamped before any shield is touched.
    { IncomingShield s; s.bone = 10 * U; s.cyclone = 10 * U; s.mana = 10 * U;
      const auto hit = incoming_damage(Fighter{}, {-10 * U, 0, 0, 0, 0}, &s);
      CHECK(hit.life_damage == 0 && s.bone == 10 * U && s.cyclone == 10 * U && s.mana == 10 * U); }

    puts("PASS incoming_damage order: ES > Bone/Cyclone > flat DR/MDR > % resist > % absorb (cap 40) > flat absorb");
    return 0;
} catch (const std::exception& e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
