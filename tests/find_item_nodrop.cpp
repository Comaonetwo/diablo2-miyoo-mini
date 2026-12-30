// SPDX-License-Identifier: GPL-3.0-or-later
// SKILL-001: a successful Barbarian Find Item rolls its TreasureClass with
// no_no_drop = true (FUN_005a8000 -> FUN_005a6600, noNoDrop 1), so the
// NoDrop weight never empties a hork; normal kill drops keep it enabled.
#include <gamedata_load.hpp>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <vector>

using namespace d2d::game;
namespace rules = d2d::rules;

#define CHECK(x) do { if (!(x)) throw std::runtime_error("find_item_nodrop line " + std::to_string(__LINE__) + ": " #x); } while (0)

int main(int argc, char** argv) try {
    if (argc != 2) throw std::runtime_error("usage: d2-find-item-nodrop-test <game-data-dir>");
    setenv("D2D_SERIAL_LOADING", "1", 1);
    auto data = load_game_data(argv[1], std::filesystem::path(argv[1]) / "LODPatch_114d.exe", 3, false);
    CHECK(data.has_value());
    const auto& tables = data->rules;

    // Pick a real TC with one pick and a high NoDrop weight whose whole
    // sub-class tree resolves to items/gold with picks >= 1 everywhere, so
    // with NoDrop suppressed at every level every roll must yield an item.
    auto resolves = [&](auto&& self, const std::string& name, std::vector<std::string>& seen) -> bool {
        const auto it = tables.treasure.find(name);
        if (it == tables.treasure.end() || it->second.picks < 1 || it->second.items.empty()) return false;
        if (std::find(seen.begin(), seen.end(), name) != seen.end()) return false;
        seen.push_back(name);
        for (const auto& [entry, chance] : it->second.items) {
            if (chance <= 0) return false;
            if (entry.starts_with("gld") || tables.item_info.contains(entry)) continue;
            if (!self(self, entry, seen)) return false;
        }
        return true;
    };
    std::string tc_name;
    double best_ratio = 0.0;
    for (const auto& [name, tc] : tables.treasure) {
        if (tc.picks != 1 || tc.nodrop <= 0 || tc.items.empty()) continue;
        int total = 0;
        for (const auto& [entry, chance] : tc.items) total += chance;
        if (total <= 0) continue;
        std::vector<std::string> seen;
        if (!resolves(resolves, name, seen)) continue;
        const double ratio = double(tc.nodrop) / double(tc.nodrop + total);
        if (ratio > best_ratio) { best_ratio = ratio; tc_name = name; }
    }
    CHECK(!tc_name.empty());
    CHECK(best_ratio >= 0.4);
    const auto& tc = tables.treasure.at(tc_name);
    printf("TC %s picks=%d nodrop=%d NoDrop%%=%.1f\n", tc_name.c_str(), tc.picks, tc.nodrop, best_ratio * 100);

    int empty_default = 0;
    for (int seed = 1; seed <= 200; ++seed) {
        rules::Rng rng{std::uint32_t(seed)};
        std::vector<rules::Drop> drops;
        rules::roll_drops(tables, tc_name, 10, rng, drops, 1, 0, 6, 0, true);
        CHECK(!drops.empty());
        rules::Rng rng2{std::uint32_t(seed)};
        std::vector<rules::Drop> plain;
        rules::roll_drops(tables, tc_name, 10, rng2, plain, 1, 0, 6, 0, false);
        if (plain.empty()) ++empty_default;
    }
    CHECK(empty_default > 0);
    printf("PASS no_no_drop=true: 200/200 seeds dropped from %s; default: %d/200 empty\n", tc_name.c_str(), empty_default);
    return 0;
} catch (const std::exception& e) {
    fprintf(stderr, "%s\n", e.what());
    return 1;
}
