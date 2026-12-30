// SPDX-License-Identifier: GPL-3.0-or-later
// PERF-010: Fight::merc_turn reuses static sight_foes / sight_index scratch
// vectors (cleared before filling). Reusing the scratch must give exactly
// the same sight_choice as fresh vectors, with no stale entries from a
// previous tick leaking into the next selection.
#include <combat.hpp>

#include <cstdio>
#include <stdexcept>
#include <vector>

using namespace d2d::rules;

#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("merc_sight_reuse line ") + std::to_string(__LINE__) + ": " #x); } while (0)

// Mirrors the merc_turn fill/pick: static scratch, clear, fill, pick.
static int pick_reused(const std::vector<SightFoe>& foes, const std::vector<int>& index, std::size_t& capacity) {
    static std::vector<SightFoe> sight_foes;
    static std::vector<int> sight_index;
    sight_foes.clear();
    sight_index.clear();
    for (std::size_t i = 0; i < foes.size(); ++i) {
        sight_foes.push_back(foes[i]);
        sight_index.push_back(int(index[i]));
    }
    capacity = sight_foes.capacity();
    int distance = 0x7fffffff;
    const int chosen = sight_choice(sight_foes, search_sight(sight_foes), [](int) { return true; }, distance);
    return chosen >= 0 ? sight_index[std::size_t(chosen)] : -1;
}

static int pick_fresh(const std::vector<SightFoe>& foes, const std::vector<int>& index) {
    int distance = 0x7fffffff;
    const int chosen = sight_choice(foes, search_sight(foes), [](int) { return true; }, distance);
    return chosen >= 0 ? index[std::size_t(chosen)] : -1;
}

int main() {
    try {
        // First tick: nearest high-threat foe wins.
        const std::vector<SightFoe> first{ { 10, 3, true, false }, { 20, 3, true, false }, { 5, 1, true, false } };
        const std::vector<int> first_index{ 7, 8, 9 };
        std::size_t capacity = 0;
        CHECK(pick_reused(first, first_index, capacity) == pick_fresh(first, first_index));
        CHECK(pick_reused(first, first_index, capacity) == 7);

        // Second tick: only a low-threat foe remains. A stale entry from the
        // first tick would wrongly resurrect foe 7; the cleared scratch must
        // pick the new foe only.
        const std::vector<SightFoe> second{ { 12, 1, true, false } };
        const std::vector<int> second_index{ 42 };
        CHECK(pick_reused(second, second_index, capacity) == 42);
        CHECK(pick_fresh(second, second_index) == 42);

        // Third tick: no foes at all.
        CHECK(pick_reused({}, {}, capacity) == -1);

        // Capacity survives clear() (the point of the reuse), and a later
        // larger fill still matches a fresh selection exactly.
        CHECK(capacity >= first.size());
        const std::vector<SightFoe> third{ { 30, 5, true, false }, { 4, 0, true, false }, { 15, 2, true, false } };
        const std::vector<int> third_index{ 1, 2, 3 };
        CHECK(pick_reused(third, third_index, capacity) == pick_fresh(third, third_index));
        std::puts("PASS: merc sight scratch reuse preserves selection, no stale entries");
        return 0;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "FAIL: %s\n", e.what());
        return 1;
    }
}
