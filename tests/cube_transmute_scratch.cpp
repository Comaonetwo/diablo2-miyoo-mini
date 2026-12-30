// SPDX-License-Identifier: GPL-3.0-or-later
// PERF-020 regression: World::transmute reuses static cube/placed scratch
// vectors. Repeated transmute attempts must not see stale Item* pointers
// from a previous attempt (cube cleared on entry / before erase_if, placed
// cleared on each placement iteration).
#include <world.hpp>
#include <gamedata_load.hpp>
#include <cube.hpp>
#include <cstdio>
#include <stdexcept>
using namespace d2d::game; using namespace d2d::d2s; namespace rule = d2d::rules;
#define CHECK(x) do { if (!(x)) throw std::runtime_error("cube-transmute-scratch line " + std::to_string(__LINE__)); } while (false)
int main(int argc, char** argv) try {
    if (argc < 2) throw std::runtime_error("game data path required");
    auto data = load_game_data(argv[1], std::filesystem::path(argv[1]) / "LODPatch_114d.exe", 3, false);
    CHECK(data);
    rule::Rng rng;
    for (int attempt = 0; attempt < 3; ++attempt) {
        // Fresh World per attempt: the static scratch vectors are shared
        // across instances, so stale pointers would surface here.
        World world(&*data, -1, -1);
        world.character.expansion = true;
        world.character.header.status = 0x20;
        world.player.x = 20; world.player.y = 20;
        world.character.header.quests[0][80] |= 1; // quest flag the leg+tbk recipe needs
        auto belt = rule::generate_item(data->rules, "bel", 1, 1, rng);
        belt.location = item_location::kBelt; belt.panel = item_panel::kInventory;
        world.character.items.push_back(belt);
        for (const auto* code : {"leg", "tbk"}) {
            auto part = rule::generate_item(data->rules, code, 30, 2, rng);
            part.location = item_location::kStored; part.panel = item_panel::kCube;
            world.character.items.push_back(part);
        }
        CHECK(world.character.items.size() == 3);
        world.transmute(0);
        // Recipe consumes both cube items; only the belt remains.
        CHECK(world.character.items.size() == 1);
        CHECK(world.character.items[0].location == item_location::kBelt);
        // A no-match attempt (empty cube) must not resurrect stale cube entries.
        world.transmute(1);
        CHECK(world.character.items.size() == 1);
    }
    std::puts("PASS: repeated transmute with reused scratch vectors leaves no stale cube items");
    return 0;
} catch (const std::exception& e) { std::fprintf(stderr, "FAIL: %s\n", e.what()); return 1; }
