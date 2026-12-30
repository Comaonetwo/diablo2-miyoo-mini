// SPDX-License-Identifier: GPL-3.0-or-later
// MEM-001: Fight::regen / missiles / pending / charges / self_states must
// stay bounded over long 25 Hz sessions and drain to empty once expired.
// Drives the real expiry paths: potion()+apply_regen, missiles_update
// (pending joined into missiles as Fight's turn does), and
// update_fighters for charge/self-state expiry.
#include <gamedata_load.hpp>
#include <world.hpp>

#include <cstdio>
#include <stdexcept>
#include <string>

using namespace d2d::game;
using namespace d2d::d2s;

#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("fight_lifetime_soak line ") + std::to_string(__LINE__) + ": " #x); } while (0)

int main(int argc, char** argv) try {
    if (argc < 2) return 1;
    setenv("D2D_SERIAL_LOADING", "1", 1);
    auto data = load_game_data(argv[1], std::filesystem::path(argv[1]) / "LODPatch_114d.exe", 3, false);
    CHECK(data);
    auto& d = *data;

    d2d::rules::Rng seed{97};
    auto made = new_character(d, kBarbarian, "SoakCheck", false, true, seed);
    Character c;
    c.name = made.header.name; c.header = made.header;
    c.character_class = kBarbarian; c.stats = made.stats; c.items = made.items;

    Level area;
    area.id = 37;
    area.ds1 = d2d::ds1::Map(64, 64, 0, 1);
    area.walk.resize(320 * 320);
    World w(&d, -1, -1);
    w.character = c;
    w.arrive(&area, 21, 20, "fight lifetime soak");
    auto& fight = w.fight;
    fight.prayer_no_mana_regen = true;
    fight.player_combat.life_regen = 0;
    // Full reserves so potions exercise the timed regen path, not the cap.
    w.character.stats.values[kLife] = w.character.stats.values[kMaxLife] = 256000;
    w.character.stats.values[kMana] = w.character.stats.values[kMaxMana] = 256000;

    const auto& arrow = d.missiles.at("arrow");
    d2d::rules::Rng rng{11};
    Foe foe; foe.x = 21; foe.y = 20; foe.alive = true;

    constexpr int kTicks = 5000;
    std::uint32_t now = 1000;
    for (int tick = 1; tick <= kTicks; ++tick) {
        const std::uint32_t prev = now;
        now += 40;
        // Healing / mana potions on a cycle: reuse the single life/mana entry.
        if (tick % 200 == 1) fight.potion(tick % 400 == 1 ? "hp1" : "mp1", now);
        // Monster poison: one short-lived entry, expired by apply_regen.
        if (tick % 100 == 1) fight.regen.push_back({-1.0, 0, now + 10 * 40, true});
        fight.apply_regen(now, prev);
        CHECK(fight.regen.size() <= 3);

        // A projectile per frame, joining pending -> missiles as in a turn.
        Missile shot{&arrow, 21, 20, 0, 0, 0, now, now + 3 * 40, {}};
        shot.friendly = false;
        fight.pending.push_back(std::move(shot));
        std::ranges::move(fight.pending, std::back_inserter(fight.missiles));
        fight.pending.clear();
        missiles_update(area, fight.missiles, {&foe, 1}, rng, now,
                        [](float, float) { return std::vector<std::array<int, 4>>{}; },
                        [](Missile&) { return false; }, [](int) { return true; });
        CHECK(fight.pending.empty());
        CHECK(fight.missiles.size() <= 3);

        // Deaths: killed() records one Kill; World drains kills each tick.
        if (tick % 100 == 0) {
            auto dead = make_monster(d, d.monsters.row("fallen1"), 21, 20, rng, 0);
            dead.no_drop = true;
            fight.monsters.push_back(dead);
            fight.killed(fight.monsters.size() - 1, now, false);
            CHECK(fight.kills.size() == 1);
            fight.kills.clear();
            fight.monsters.pop_back();
        }
        // Expired charge-up / self-state: pruned by the next fighter refresh.
        if (tick % 20 == 0) {
            fight.charges.push_back({1, 1, 1, now - 40});
            fight.self_states.push_back({1, 1, now - 40});
            fight.update_fighters(now);
            CHECK(fight.charges.empty());
            CHECK(fight.self_states.empty());
        }
    }

    // Drain: no new input, run well past every outstanding expiry.
    for (int tick = 0; tick < 20; ++tick) {
        const std::uint32_t prev = now;
        now += 40;
        fight.apply_regen(now, prev);
        missiles_update(area, fight.missiles, {&foe, 1}, rng, now,
                        [](float, float) { return std::vector<std::array<int, 4>>{}; },
                        [](Missile&) { return false; }, [](int) { return true; });
        fight.update_fighters(now);
    }
    CHECK(fight.regen.empty());
    CHECK(fight.missiles.empty());
    CHECK(fight.pending.empty());
    CHECK(fight.charges.empty());
    CHECK(fight.self_states.empty());
    CHECK(fight.kills.empty());
    CHECK(fight.monsters.empty());
    // Live entries are kept, expired ones dropped (not over-pruned).
    fight.charges.push_back({1, 1, 1, now + 40 * 10});
    fight.self_states.push_back({1, 1, now + 40 * 10});
    fight.update_fighters(now);
    CHECK(fight.charges.size() == 1 && fight.self_states.size() == 1);
    fight.update_fighters(now + 40 * 11);
    CHECK(fight.charges.empty() && fight.self_states.empty());

    // PERF-009: pending_born_monsters is per-Fight scratch reused across
    // ticks: drain in order via add_monster, then clear() keeps capacity
    // and leaves no stale (moved-from) Monster for the next tick.
    CHECK(fight.pending_born_monsters.empty());
    const auto drain_born = [&] {
        const std::size_t before = fight.monsters.size();
        const int first_id = fight.next_id;
        for (auto& young : fight.pending_born_monsters) fight.add_monster(std::move(young));
        fight.pending_born_monsters.clear();
        CHECK(fight.pending_born_monsters.empty());
        CHECK(fight.monsters.size() == before + 2);
        CHECK(fight.monsters[before].id == first_id);
        CHECK(fight.monsters[before + 1].id == first_id + 1);  // order / ids preserved
        fight.monsters.resize(before);
    };
    for (int round = 0; round < 2; ++round) {
        fight.pending_born_monsters.push_back(make_monster(d, d.monsters.row("fallen1"), 21, 20, rng, 0));
        fight.pending_born_monsters.push_back(make_monster(d, d.monsters.row("fallen1"), 21, 20, rng, 0));
        const auto cap = fight.pending_born_monsters.capacity();
        drain_born();
        CHECK(fight.pending_born_monsters.capacity() >= cap);  // capacity reused, not freed
    }

    std::printf("PASS %d ticks: regen/missiles/pending/charges/self_states bounded and empty after expiry; pending_born_monsters reused\n", kTicks);
    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
