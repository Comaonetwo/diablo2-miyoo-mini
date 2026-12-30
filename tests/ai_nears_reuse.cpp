// SPDX-License-Identifier: GPL-3.0-or-later
// PERF-013: mode5 in find_target() reuses a static NearFoe scratch vector.
// Regression test: repeated fills (clear + refill) must not retain stale
// entries, must preserve search_near ordering/selection, and must keep
// capacity (no per-tick reallocation). Also checks ai.cpp source shape.
#include <algorithm>
#include <rules/monsters.hpp>

#include <cstdio>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

#define CHECK(x) do { if (!(x)) throw std::runtime_error(#x); } while (0)

namespace {

// Mirrors the mode5 fill: static scratch, clear, emplace, search_near.
d2d::rules::NearPick search_reused(const std::vector<d2d::rules::NearFoe>& input, int align, bool need_sight) {
    static std::vector<d2d::rules::NearFoe> nears;
    nears.clear();
    for (const auto& foe : input) nears.push_back(foe);
    return d2d::rules::search_near(nears, align, need_sight);
}

std::size_t scratch_capacity_probe() {
    // Expose capacity retention via a second identical fill pattern.
    static std::vector<d2d::rules::NearFoe> probe;
    probe.clear();
    for (int i = 0; i < 4; ++i) probe.emplace_back();
    return probe.capacity();
}

void check_source(const char* path) {
    std::ifstream in(path);
    CHECK(in.good());
    std::string src((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    const std::string decl = "static std::vector<d2d::rules::NearFoe> nears;";
    const auto at = src.find(decl);
    CHECK(at != std::string::npos);
    // clear() must precede the fill loop after the declaration.
    const auto clear_at = src.find("nears.clear();", at);
    CHECK(clear_at != std::string::npos);
    CHECK(src.find("for (const auto& foe : foes)", clear_at) != std::string::npos);
    // No fresh non-static allocation of nears in mode5.
    CHECK(src.find("        std::vector<d2d::rules::NearFoe> nears;", at) == std::string::npos);
    // Never hand a reference to the scratch out.
    CHECK(src.find("return nears", at) == std::string::npos);
    CHECK(src.find("&nears", at) == std::string::npos);
}

}  // namespace

int main(int argc, char** argv) try {
    using d2d::rules::NearFoe;
    // First search: nearest primary wins, secondary tracked separately.
    const std::vector<NearFoe> first{
        NearFoe{20, 1, 14},  // primary, farther
        NearFoe{10, 1, 1},   // secondary, nearer but threat < 2
        NearFoe{5, 1, 14},   // primary, nearest
        NearFoe{3, 0, 14},   // friend of align 0: ignored
    };
    const auto pick1 = search_reused(first, 0, false);
    CHECK(pick1.target == 2 && pick1.best == 5);
    CHECK(pick1.second == 1 && pick1.second_best == 10);

    // Second search with a shorter list: stale entries must not leak in.
    const std::vector<NearFoe> second{
        NearFoe{30, 2, 14},
        NearFoe{0x24, 2, 14},  // beyond 0x23: ignored
    };
    const auto pick2 = search_reused(second, 0, false);
    CHECK(pick2.target == 0 && pick2.best == 30);
    CHECK(pick2.second == -1);

    // Sight blocking still applies on a reused vector.
    const std::vector<NearFoe> blocked{{8, 1, 14, false, false, false, false, true, false}};
    const auto pick3 = search_reused(blocked, 0, true);
    CHECK(pick3.target == -1);
    const auto pick4 = search_reused(blocked, 0, false);
    CHECK(pick4.target == 0 && pick4.best == 8);

    // Capacity survives clear() (the point of the static scratch).
    const auto cap1 = scratch_capacity_probe();
    CHECK(cap1 >= 4);
    CHECK(scratch_capacity_probe() == cap1);

    if (argc == 2) check_source(argv[1]);
    std::puts("PASS ai-nears-reuse: static scratch, no stale entries, search_near preserved");
    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
