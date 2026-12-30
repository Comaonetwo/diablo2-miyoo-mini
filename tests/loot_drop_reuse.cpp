// SPDX-License-Identifier: GPL-3.0-or-later
// PERF-042: Loot::drop() reuses a static scratch vector instead of
// allocating a fresh std::vector<d2d::rules::Drop> on every kill.
// roll_drops appends to `out`, so the reuse must clear() first; this
// test mirrors that pattern and checks every reused roll is identical
// to a fresh-vector roll for the same seed, with no leftovers from
// the previous roll and capacity retained.
#include <drops.hpp>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <vector>

using namespace d2d::rules;

#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("loot_drop_reuse line ") + std::to_string(__LINE__) + ": " #x); } while (0)

static bool same_drops(const std::vector<Drop>& a, const std::vector<Drop>& b) {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i)
        if (a[i].code != b[i].code || a[i].quality != b[i].quality || a[i].gold != b[i].gold || a[i].mul != b[i].mul) return false;
    return true;
}

int main() try {
    Tables tables;
    TreasureClass tc;
    tc.picks = 2;
    tc.items = {{"gld", 1}, {"gld,mul=2", 1}};  // gold only: always produces a Drop
    tables.treasure["reuse"] = tc;

    static std::vector<Drop> reused;
    std::size_t capacity_after_first = 0;
    for (std::uint32_t seed = 1; seed <= 200; ++seed) {
        // The Loot::drop() pattern under test.
        reused.clear();
        Rng rng{seed};
        roll_drops(tables, "reuse", 10, rng, reused, 1, 0, 6, 0, false);
        if (seed == 1) capacity_after_first = reused.capacity();
        CHECK(reused.capacity() >= capacity_after_first);  // capacity survives clear()

        std::vector<Drop> fresh;
        Rng rng2{seed};
        roll_drops(tables, "reuse", 10, rng2, fresh, 1, 0, 6, 0, false);
        CHECK(same_drops(reused, fresh));  // no leftovers, same RNG draw order
        CHECK(!fresh.empty());
    }
    printf("PASS reused scratch vector matches fresh rolls for 200 seeds\n");
    return 0;
} catch (const std::exception& e) {
    fprintf(stderr, "%s\n", e.what());
    return 1;
}
