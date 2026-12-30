// SPDX-License-Identifier: GPL-3.0-or-later
// PERF-040: Fight::necropet_turn reuses a static `nears` scratch vector
// (cleared before refill) instead of allocating on every pet think.
// In this integrated branch PERF-041 also converts the second `nears`.
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("perf040_nears_reuse line ") + std::to_string(__LINE__) + ": " #x); } while (0)

namespace {
std::vector<std::string> lines_of(const char* path) {
    std::ifstream in(path);
    if (!in) throw std::runtime_error(std::string("cannot open ") + path);
    std::vector<std::string> lines;
    std::string line;
    while (std::getline(in, line)) lines.push_back(line);
    return lines;
}
}  // namespace

int main(int argc, char** argv) try {
    if (argc < 2) return 1;
    const auto lines = lines_of(argv[1]);
    std::vector<std::size_t> hits;
    for (std::size_t i = 0; i < lines.size(); ++i)
        if (lines[i].find("std::vector<d2d::rules::NearFoe> nears;") != std::string::npos)
            hits.push_back(i);
    CHECK(hits.size() == 2);
    // First occurrence (necropet_turn): static scratch, cleared, then reserved.
    CHECK(lines[hits[0]].find("static std::vector<d2d::rules::NearFoe> nears;") != std::string::npos);
    CHECK(lines[hits[0] + 1].find("nears.clear();") != std::string::npos);
    CHECK(lines[hits[0] + 2].find("nears.reserve(monsters.size());") != std::string::npos);
    // Second occurrence (PERF-041): static scratch, cleared before refill.
    CHECK(lines[hits[1]].find("static") != std::string::npos);
    CHECK(lines[hits[1] + 1].find("nears.clear();") != std::string::npos);

    // Scratch semantics: clear() drops stale entries but keeps capacity,
    // so the reused vector does not reallocate on the next refill.
    static std::vector<std::uint32_t> scratch;
    scratch.clear();
    scratch.reserve(4);
    scratch.push_back(1);
    scratch.push_back(2);
    const std::size_t capacity = scratch.capacity();
    scratch.clear();
    CHECK(scratch.empty());
    CHECK(scratch.capacity() == capacity);
    scratch.push_back(3);
    CHECK(scratch.size() == 1 && scratch.front() == 3);
    std::puts("PERF-040: nears scratch vectors are static and cleared");
    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL: %s\n", e.what());
    return 1;
}
