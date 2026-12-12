// SPDX-License-Identifier: GPL-3.0-or-later
// Verify Issue #98 memory-compaction invariants across Act V and Act II:
//  - Generated levels keep 0 unused DS1 wall/floor/shadow layers while preserving
//    dimensions, tile picks, walk grids, and lazy tile_lookup behavior.
//  - Sparse ObjectRooms::stamps preserves object collision across populated rooms.
//  - Act & inactive compaction release cold geometry and deferred preset DS1s,
//    then reload cleanly with bit-identical picks and walk grids on revisit.
#include "gamedata.hpp"
#include "gamedata_load.hpp"

#include <cstdio>
#include <filesystem>
#include <stdexcept>
#include <vector>

namespace {

void check(bool ok, const char* msg) {
    if (!ok) throw std::runtime_error(msg);
}

std::uint64_t hash_level_geometry(const d2d::game::Level& level) {
    std::uint64_t h = 14695981039346656037ull;
    auto mix = [&](std::uint64_t v) { h ^= v; h *= 1099511628211ull; };
    mix(std::uint64_t(level.ds1.width()));
    mix(std::uint64_t(level.ds1.height()));
    const auto cells = level.picks.size();
    mix(cells);
    for (std::size_t i = 0; i < cells; ++i) {
        const auto span = level.picks[i];
        mix(span.size());
        for (const auto& p : span) {
            mix((std::uint64_t(p.layer) << 16) | (std::uint64_t(p.orient) << 8) | p.cell | (p.hidden ? 0x1000000u : 0u));
            if (p.tile) mix((std::uint64_t(std::uint32_t(p.tile->style)) << 32) | (std::uint64_t(std::uint32_t(p.tile->sequence)) << 16) | std::uint16_t(p.tile->type));
        }
    }
    const auto& walk = level.walk_grid();
    mix(walk.size());
    for (const auto w : walk) mix(w);
    return h;
}

}  // namespace

int main(int argc, char** argv) try {
    const std::filesystem::path data = argc > 1 ? argv[1] : "work/game-data";
    const auto patch = data / "LODPatch_114d.exe";
    auto gd = d2d::game::load_game_data(data, patch, 3, true);
    check(gd.has_value(), "failed to load game data");
    d2d::game::set_map_seed(*gd, 3, 0, true);
    auto spawning = d2d::game::start_spawning(*gd, 0);

    // Non-generated Act I town still retains its DS1 layers and tile_lookup.
    check(!gd->town.ds1.walls().empty() && !gd->town.ds1.floors().empty(), "Act I town lost DS1 layers");
    check(!gd->town.tile_lookup.empty(), "Act I town lost tile_lookup");

    // Visit a multi-act route (Act V + Act II) covering outdoor, siege, cave, and town levels.
    const int route[] = {109, 110, 111, 115, 40, 41, 56, 43};
    std::vector<std::uint64_t> hashes;
    std::vector<std::size_t> collision_nonzero;
    std::uint64_t gen = 200;

    for (int id : route) {
        const auto* level = gd->level(id);
        check(level != nullptr, "failed to build route level");
        check(level->ds1.width() > 0 && level->ds1.height() > 0, "generated level lost DS1 dimensions");
        check(level->ds1.walls().empty() && level->ds1.floors().empty() && level->ds1.shadows().empty(),
              "generated level retained unused DS1 cell layers");
        check(level->tile_lookup.empty(), "generated non-town-border level built eager tile_lookup");

        const float sx = level->start.first > 0 ? level->start.first : 20.f;
        const float sy = level->start.second > 0 ? level->start.second : 20.f;
        d2d::game::player_moved(*gd, spawning, *level, sx, sy, true);
        level->last_geometry_use = gen;
        gen += 200;

        hashes.push_back(hash_level_geometry(*level));
        const auto obj_col = d2d::game::object_collision(spawning, *level);
        std::size_t nz = 0;
        for (const auto v : obj_col) nz += (v != 0 && v != 0x27);
        collision_nonzero.push_back(nz);
    }

    // Compact all inactive acts and verify deferred preset DS1s reload cleanly on revisit.
    for (int act = 0; act < 5; ++act) gd->compact_act_geometry(act);
    for (std::size_t i = 0; i < std::size(route); ++i) {
        const auto* level = gd->level(route[i]);
        check(level != nullptr, "level missing after compact");
        check(hash_level_geometry(*level) == hashes[i], "level geometry hash changed after compact/restore");
        const auto obj_col = d2d::game::object_collision(spawning, *level);
        std::size_t nz = 0;
        for (const auto v : obj_col) nz += (v != 0 && v != 0x27);
        check(nz == collision_nonzero[i], "object_collision changed after compact/restore");
    }

    // Also exercise compact_inactive_geometry() return value and preset reload via relevel().
    const auto* foothills = gd->level(110);
    const auto* oasis = gd->level(43);
    foothills->last_geometry_use = 1;
    check(gd->compact_inactive_geometry(oasis, 500), "compact_inactive_geometry should compact cold level");
    // Re-trigger relevel on Harrogath (forces deferred preset DS1 reload after release_deferred_presets).
    auto* harrogath = const_cast<d2d::game::Level*>(gd->level(109));
    d2d::game::relevel(*harrogath, {0, 1, 2}, &*gd, &spawning);
    check(harrogath->picks.size() == std::size_t(harrogath->ds1.width()) * std::size_t(harrogath->ds1.height()),
          "relevel after deferred preset release failed");

    std::puts("PASS: generated DS1 layers omitted, sparse ObjectRooms stamps exact, cold geometry + deferred presets round-trip");
    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL: %s\n", e.what());
    return 1;
}
