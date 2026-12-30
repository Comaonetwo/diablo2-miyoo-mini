// SPDX-License-Identifier: GPL-3.0-or-later
#include <gamedata_load.hpp>
#include <world.hpp>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <stdexcept>
using namespace d2d::game;
using namespace d2d::d2s;
#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("CHECK failed: ") + #x); } while (0)
int main(int argc, char** argv) try {
    if (argc < 2) return 1;
    setenv("D2D_SERIAL_LOADING", "1", 1);
    auto data = load_game_data(argv[1], std::filesystem::path(argv[1]) / "LODPatch_114d.exe", 3, false);
    CHECK(data);
    World w(data ? &*data : nullptr, -1, -1);
    Item cap; cap.code = "cap"; cap.slot = body_location::kHead;
    cap.location = item_location::kEquipped; cap.identified = true; cap.quality = 2;
    cap.props = {{kLightRadius, 0, 3}, {kReducedPrices, 0, 42}};
    w.character.items = {cap};
    // Store closed: sentinel reduced must survive view(); light still from gear.
    w.store.npc = -1; w.store.reduced = 77;
    const auto closed = w.view();
    CHECK(closed.light_bonus == 3);
    CHECK(!closed.store.has_value());
    CHECK(w.store.reduced == 77);
    CHECK(w.reduced_prices() == 42);
    // Store open: same single gear sum feeds both light and reduced.
    w.store.npc = 0; w.store.npc_id = "charsi";
    const auto open = w.view();
    CHECK(open.light_bonus == 3);
    CHECK(open.store.has_value());
    CHECK(open.store->reduced == 42);
    CHECK(open.store->npc == 0);
    std::puts("PASS: view light_bonus=3 and store reduced=42 from gear, closed store untouched");
    return 0;
} catch (const std::exception& e) { std::fprintf(stderr, "FAIL: %s\n", e.what()); return 1; }
