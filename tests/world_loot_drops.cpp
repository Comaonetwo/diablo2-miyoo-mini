// SPDX-License-Identifier: GPL-3.0-or-later
// PERF-043: World::operate's open lambda reuses a static drops vector
// (cleared on entry) instead of allocating one per container open.
// chest_round indexes its first drop by out.size(), so a stale vector
// would corrupt the returned quality and leak the previous container's
// drops into the next open. This test pins the invariant the reuse
// relies on: a cleared reused vector must produce exactly the same
// drops (and RNG draw order) as a fresh vector, with capacity kept.
#include <drops.hpp>
#include <shrines.hpp>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <vector>

using namespace d2d::rules;

#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("world_loot_drops line ") + std::to_string(__LINE__)); } while (false)

static Tables single_item_tables() {
    Tables t;
    for (auto& row : t.quality_ratio)
        for (auto& r : row) r = QualityRatio{1, 1, 0};
    t.types["swor"].equiv[0] = "weap";
    t.item_info["swd"].type = "swor";
    t.item_base["swd"].level = 1;
    TreasureClass tc;
    tc.picks = 1;
    tc.items.emplace_back("swd", 1);
    t.treasure["TestA"] = tc;
    return t;
}

static bool same_drops(const std::vector<Drop>& a, const std::vector<Drop>& b) {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i)
        if (a[i].code != b[i].code || a[i].quality != b[i].quality || a[i].gold != b[i].gold || a[i].mul != b[i].mul) return false;
    return true;
}

int main() {
    const auto tables = single_item_tables();
    // Two opens on the same seeds: fresh vector vs static reused vector
    // (the world.cpp pattern). Results must be identical, and the reused
    // vector must keep its capacity across the clear.
    std::vector<Drop> fresh;
    Rng fresh_seed{1234};
    const int fresh_q = chest_round(tables, "TestA", fresh_seed, fresh, 0);
    CHECK(fresh.size() == 1 && fresh[0].code == "swd");
    const std::size_t grown_capacity = fresh.capacity();

    static std::vector<Drop> reused;
    reused.clear();
    Rng reused_seed{1234};
    const int reused_q = chest_round(tables, "TestA", reused_seed, reused, 0);
    CHECK(reused_q == fresh_q);
    CHECK(same_drops(reused, fresh));
    CHECK(reused.capacity() >= grown_capacity);

    // A second open on the reused vector must not see the first open's
    // drops: clear() restores the empty state chest_round expects.
    reused.clear();
    CHECK(reused.empty());
    Rng second_seed{5678};
    std::vector<Drop> second_fresh;
    Rng second_fresh_seed{5678};
    const int second_fresh_q = chest_round(tables, "TestA", second_fresh_seed, second_fresh, 0);
    const int second_q = chest_round(tables, "TestA", second_seed, reused, 0);
    CHECK(second_q == second_fresh_q);
    CHECK(same_drops(reused, second_fresh));
    CHECK(reused.size() == 1);

    // open_container drives chest_round through the same shared vector:
    // a locked chest takes two rounds, so both rounds land in one open
    // and the next open starts empty again.
    auto open_locked = [&](std::vector<Drop>& drops, std::uint32_t objects_seed) {
        Rng objects{objects_seed};
        Rng unit{99};
        const auto opened = open_container(operate_fn::kChest, 0, true, false, objects,
            [&](int forced) { return chest_round(tables, "TestA", unit, drops, forced); });
        for (const auto& code : opened.extra) drops.push_back({ .code = code });
        return drops.size();
    };
    std::vector<Drop> locked_fresh;
    const std::size_t locked_fresh_n = open_locked(locked_fresh, 42);
    reused.clear();
    const std::size_t locked_reused_n = open_locked(reused, 42);
    CHECK(locked_reused_n == locked_fresh_n);
    CHECK(same_drops(reused, locked_fresh));
    std::printf("world loot drops OK\n");
    return 0;
}
