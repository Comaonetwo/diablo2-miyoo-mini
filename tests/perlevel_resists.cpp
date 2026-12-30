// SPDX-License-Identifier: GPL-3.0-or-later
// PERLVL-005: per-level resists 230..233 (cold/fire/lightning/poison) add
// sum * clvl / 8 before the difficulty penalty and [-100, cap] clamping.
#include <character.hpp>
#include <gamedata_load.hpp>
#include <cstdio>
#include <stdexcept>
#include <vector>
using namespace d2d::game;
using namespace d2d::d2s;
#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("perlevel-resists line ") + std::to_string(__LINE__) + ": " #x); } while (false)

namespace {
Header header_for(int diff) {
    Header h; h.status = 0x20; h.cls = 0;
    h.difficulty = {0, 0, 0};
    h.difficulty[std::size_t(diff)] = 0x80;
    return h;
}
Stats stats_for(int lvl) {
    Stats s; s.values[std::size_t(kLevel)] = lvl; return s;
}
Item worn(std::vector<ItemProp> props) {
    Item it; it.code = "tst"; it.location = item_location::kEquipped; it.slot = body_location::kTorso;
    it.props = std::move(props); return it;
}
void check_all(const GameData& data, int diff, int lvl, std::vector<Item> items, std::array<std::int64_t, 4> want) {
    const auto panel = panel_stats(data, header_for(diff), items, stats_for(lvl));
    for (std::size_t i = 0; i < 4; ++i) CHECK(panel.res[i] == want[i]);
}

void run(const GameData& data) {
    // Panel order: fire, cold, lightning, poison -> per-level ids 231, 230, 232, 233.
    const std::vector<ItemProp> ten_each = {{231, 0, 10}, {230, 0, 10}, {232, 0, 10}, {233, 0, 10}};
    // Level 80: 10 * 80 / 8 = 100, clamped to cap 75 in Normal.
    check_all(data, 0, 80, {worn(ten_each)}, {75, 75, 75, 75});
    // Nightmare penalty -40, Hell -100 (expansion resist_penalty).
    check_all(data, 1, 80, {worn(ten_each)}, {60, 60, 60, 60});
    check_all(data, 2, 80, {worn(ten_each)}, {0, 0, 0, 0});
    // Level 1: 10 * 1 / 8 = 1 (integer division).
    check_all(data, 0, 1, {worn(ten_each)}, {1, 1, 1, 1});
    check_all(data, 1, 1, {worn(ten_each)}, {-39, -39, -39, -39});
    check_all(data, 2, 1, {worn(ten_each)}, {-99, -99, -99, -99});
    // Level 80, value 1: 10 raw, plus flat fire resist 5.
    check_all(data, 0, 80, {worn({{231, 0, 1}, {230, 0, 1}, {232, 0, 1}, {233, 0, 1}, {kFireResist, 0, 5}})}, {15, 10, 10, 10});
    check_all(data, 2, 80, {worn({{231, 0, 1}, {230, 0, 1}, {232, 0, 1}, {233, 0, 1}, {kFireResist, 0, 5}})}, {-85, -90, -90, -90});
    // Raised cap (fire max-resist 40): cap 85, not 75.
    check_all(data, 0, 80, {worn({{231, 0, 10}, {kFireResist + 1, 0, 10}})}, {85, 0, 0, 0});
    // Unequipped items contribute nothing.
    Item stash = worn(ten_each); stash.location = item_location::kStored; stash.panel = item_panel::kStash;
    check_all(data, 0, 80, {stash}, {0, 0, 0, 0});
    // Two worn items sum before the /8 scaling: 5 + 5 at level 80 -> 100 -> 75.
    check_all(data, 0, 80, {worn({{230, 0, 5}}), worn({{230, 0, 5}})}, {0, 75, 0, 0});
}
}  // namespace

int main(int argc, char** argv) try {
    GameData synthetic;  // resist_penalty defaults {0, -40, -100}
    run(synthetic);
    std::puts("PASS synthetic: all 4 per-level resists across Normal/NM/Hell");
    if (argc > 1) {
        auto data = load_game_data(argv[1], std::filesystem::path(argv[1]) / "LODPatch_114d.exe", 3, false);
        CHECK(data.has_value());
        CHECK((data->resist_penalty == std::array<std::int64_t, 3>{0, -40, -100}));
        run(*data);
        std::puts("PASS real game data: all 4 per-level resists across Normal/NM/Hell");
    }
    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL: %s\n", e.what());
    return 1;
}
