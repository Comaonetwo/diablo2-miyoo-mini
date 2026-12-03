// SPDX-License-Identifier: GPL-3.0-or-later
#include <gamedata_load.hpp>
#include <world.hpp>

#include <array>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

using namespace d2d::game;
#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("CHECK failed: ") + #x); } while (0)

static void open_doors(World& w) {
    for (std::size_t i = 0; i < w.level->npcs.size(); ++i)
        if (World::is_door(w.level->npcs[i].operate_fn)) {
            const auto found = w.doors.find({w.level, int(i)});
            if (found == w.doors.end() || found->second.mode == 0) w.operate_door(int(i), 1000);
        }
    w.reopen_doors();
}

static bool has_crossing(World& source, World& target) {
    const auto& from = *source.level;
    const auto& to = *target.level;
    const float dx = float(to.world_x - from.world_x), dy = float(to.world_y - from.world_y);
    Crowd empty;
    auto candidate = [&](float x, float y, float gx, float gy) {
        if (from.inside(gx, gy) || !to.inside(gx - dx, gy - dy)) return false;
        source.fight.rooms_up(from, x, y, true);
        target.fight.rooms_up(to, gx - dx, gy - dy, true);
        open_doors(source);
        open_doors(target);
        if (from.unit_blocked(x, y) || from.unit_blocked(gx, gy)) return false;
        const auto path = player_walk(from, x, y, gx, gy, false, empty, nullptr);
        return !path.empty() && !from.inside(path.back().first, path.back().second);
    };
    for (int axis = 0; axis < 2; ++axis)
        for (int sign : {-1, 1}) {
            const int span = axis ? from.ds1.width() : from.ds1.height();
            const float edge = sign < 0 ? 0.f : float(axis ? from.ds1.height() : from.ds1.width());
            for (int step = 0; step < span * 5; ++step) {
                const float along = (float(step) + 0.5f) / 5;
                const float a = edge - sign * 0.9f, b = edge + sign * 0.9f;
                const float x = axis ? along : a, y = axis ? a : along;
                const float gx = axis ? along : b, gy = axis ? b : along;
                if (candidate(x, y, gx, gy)) return true;
            }
        }
    return false;
}

static bool has_warp_to(const Level& level, int dest) {
    for (const auto& warp : level.warps)
        if (warp.destination == dest) return true;
    return false;
}

static void check_side_portals(GameData& data) {
    using namespace d2d::rules::level_ids;
    constexpr std::array routes{std::pair{kFrigidHighlands, kAbaddon},
                                std::pair{kArreatPlateau, kPitOfAcheron},
                                std::pair{kFrozenTundra, kInfernalPit}};
    for (const auto [outdoors, dungeon] : routes) {
        World w(&data, -1, -1);
        w.character.header.status = 0x20;
        w.character.stats.values[d2d::d2s::kLife] = w.character.stats.values[d2d::d2s::kMaxLife] = 256000;
        const auto* source = data.level(outdoors);
        CHECK(source && source->side_portal_spot.first >= 0);
        w.arrive(source, source->side_portal_spot.first, source->side_portal_spot.second, "side portal test");
        w.fight.monsters.clear();
        w.tick({}, 1000, 960);
        CHECK(!data.levels.contains(dungeon));
        const auto view = w.view();
        const auto gate = std::ranges::find(view.portals, dungeon, &View::Portal::destination);
        CHECK(gate != view.portals.end());
        CHECK(source->inside(gate->x, gate->y) && !source->unit_blocked(gate->x, gate->y));
        CHECK(std::hypot(w.player.x - gate->x, w.player.y - gate->y) < 2.f);
        w.tick({cmd::Interact{-2000 - gate->which}}, 1040, 1000);
        CHECK(w.level->id == dungeon);
        CHECK(w.level->inside(w.player.x, w.player.y) && !w.level->unit_blocked(w.player.x, w.player.y));
        w.tick({cmd::Interact{-2000 - (gate->which ^ 1)}}, 1080, 1040);
        CHECK(w.level == source);
    }
    std::puts("PASS Abaddon, Pit of Acheron and Infernal Pit portal round trips");
}

int main(int argc, char** argv) try {
    if (argc < 2) { std::puts("SKIP: owner archives required"); return 0; }
    setenv("D2D_SERIAL_LOADING", "1", 1);
    unsetenv("D2D_PREFETCH");
    auto d = load_game_data(argv[1], std::filesystem::path(argv[1]) / "LODPatch_114d.exe", 3, false);
    CHECK(d);

    for (unsigned seed : {3u, 7u, 12345u}) {
        if (argc > 2 && seed != 3u) continue;
        set_map_seed(*d, seed, 0, true);
        check_side_portals(*d);

        // 1. Every Act V level (109..132) builds cleanly with tiles, rooms,
        //    walkable cells, and the palette from Levels.txt (Pal).
        for (int id = 109; id <= 132; ++id) {
            const Level* lvl = d->level(id);
            CHECK(lvl);
            CHECK(!lvl->dt1s.empty());
            CHECK(!lvl->rooms.empty());
            lvl->picks.restore();
            CHECK(!lvl->picks.values.empty());
            const int expected_pal = (id >= 125 && id <= 127) ? 3 : 4;
            CHECK(lvl->pal == expected_pal);

            int open_cells = 0;
            const int w = lvl->ds1.width(), h = lvl->ds1.height();
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x)
                    if (!lvl->unit_blocked(float(x) + 0.5f, float(y) + 0.5f)) ++open_cells;
            CHECK(open_cells > 50);

            // Barricade outdoor levels (111, 112, 117) must cover every 8x8 cell
            // with picked tiles (no black holes from empty barricade rule cells).
            if (id == 111 || id == 112 || id == 117) {
                for (int cy = 0; cy < h; cy += 8)
                    for (int cx = 0; cx < w; cx += 8) {
                        int cell_picks = 0;
                        for (int dy = 0; dy < 8; ++dy)
                            for (int dx = 0; dx < 8; ++dx)
                                cell_picks += int(lvl->picks[std::size_t((cy + dy) * w + (cx + dx))].size());
                        CHECK(cell_picks > 0);
                    }
            }
        }
        std::printf("PASS seed=%u all 24 Act V levels (109..132) built with valid tiles, open cells, and palettes\n", seed);

        // 2. Traversable walking seams along the Act V outdoor chain:
        //    Harrogath (109) <-> Bloody Foothills (110) <-> Frigid Highlands (111) <-> Arreat Plateau (112).
        for (auto [from_id, to_id] : {std::pair{109, 110}, {110, 111}, {111, 112}}) {
            const Level* a = d->level(from_id);
            const Level* b = d->level(to_id);
            CHECK(a && b);
            World wa(&*d, -1, -1), wb(&*d, -1, -1);
            wa.arrive(a, float(a->ds1.width()) * 0.5f, float(a->ds1.height()) * 0.5f, "seam-a");
            wb.arrive(b, float(b->ds1.width()) * 0.5f, float(b->ds1.height()) * 0.5f, "seam-b");
            CHECK(has_crossing(wa, wb));
        }
        std::printf("PASS seed=%u Act V outdoor seams 109<->110<->111<->112 traversable\n", seed);

        // 3. Complete bidirectional Act V warp graph + portal-entry spawn points.
        static constexpr std::array<std::pair<int, int>, 14> kWarpEdges{{
            {112, 113}, {113, 114}, {113, 115}, {115, 116}, {115, 117},
            {117, 118}, {118, 119}, {118, 120}, {120, 128}, {128, 129},
            {129, 130}, {130, 131}, {121, 122}, {122, 123},
        }};
        for (auto [a, b] : kWarpEdges) {
            CHECK(has_warp_to(*d->level(a), b));
            CHECK(has_warp_to(*d->level(b), a));
        }
        CHECK(has_warp_to(*d->level(123), 124));
        CHECK(has_warp_to(*d->level(124), 123));
        for (int portal_id : {121, 125, 126, 127, 132}) {
            const Level* lvl = d->level(portal_id);
            CHECK(lvl->start.first >= 0.f && lvl->start.second >= 0.f);
        }
        std::printf("PASS seed=%u Act V bidirectional warp graph & portal entry starts verified\n", seed);

        // 4. All 9 Act V waypoints are placed in their respective levels.
        auto spawning = start_spawning(*d, 0);
        for (int wp_id : {109, 111, 112, 113, 115, 117, 118, 123, 129}) {
            const Level* lvl = d->level(wp_id);
            CHECK(lvl);
            populate_level(*d, spawning, *lvl);
            bool found_wp = false;
            for (const auto& npc : lvl->npcs)
                if (npc.operate_fn == d2d::rules::operate_fn::kWaypoint) { found_wp = true; break; }
            CHECK(found_wp);
        }
        std::printf("PASS seed=%u all 9 Act V waypoints placed\n", seed);

        // Cold geometry must expand to the same tiles, and collision, with
        // live object storage untouched while the level is away from view.
        const auto& foothills = *d->level(110);
        const auto expected_offsets = foothills.picks.offsets;
        const auto expected_picks = foothills.picks.values;
        const auto expected_collision = foothills.base_collision();
        const auto live_collision = foothills.walk_grid();
        const auto* live_objects = foothills.npcs.data();
        foothills.compact_geometry();
        CHECK(foothills.picks.offsets.empty() && foothills.picks.values.empty());
        CHECK(foothills.tile_walk.empty());
        CHECK(foothills.picks.size() + 1 == expected_offsets.size());
        CHECK(foothills.walk.empty() && foothills.npcs.data() == live_objects);
        CHECK(foothills.walk_grid() == live_collision);
        CHECK(foothills.picks[0].size() == expected_offsets[1]);
        CHECK(foothills.picks.offsets == expected_offsets);
        CHECK(foothills.picks.values.size() == expected_picks.size());
        for (std::size_t i = 0; i < expected_picks.size(); ++i) {
            const auto& a = foothills.picks.values[i];
            const auto& b = expected_picks[i];
            CHECK(a.tile == b.tile && a.stamp == b.stamp && a.layer == b.layer &&
                  a.orient == b.orient && a.cell == b.cell && a.hidden == b.hidden);
        }
        CHECK(foothills.base_collision() == expected_collision);
        std::printf("PASS seed=%u cold Foothills geometry round trip\n", seed);

    }

    std::puts("OK act5_worldgen");
    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL: %s\n", e.what());
    return 1;
}
