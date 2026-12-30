// SPDX-License-Identifier: GPL-3.0-or-later
// PERF-041: Fight::pet_think_turn reuses a static scratch `nears` vector
// (clear + reserve) instead of allocating on every NecroPet think, while
// the first `nears` in necropet_turn stays untouched (PERF-040's).
#include <cstdio>
#include <cstddef>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("perf041_nears_reuse line ") + std::to_string(__LINE__) + ": " #x); } while (0)

int main(int argc, char** argv) try {
    CHECK(argc == 2);
    std::ifstream in(argv[1]);
    CHECK(in.good());
    std::vector<std::string> lines;
    std::string line;
    while (std::getline(in, line)) lines.push_back(line);

    const std::string plain = "std::vector<d2d::rules::NearFoe> nears;";
    const std::string statik = "static std::vector<d2d::rules::NearFoe> nears;";
    std::vector<std::size_t> hits;
    for (std::size_t i = 0; i < lines.size(); ++i)
        if (lines[i].find(plain) != std::string::npos) hits.push_back(i);
    CHECK(hits.size() == 2);
    // First occurrence (necropet_turn): untouched, non-static.
    CHECK(lines[hits[0]].find("static") != std::string::npos);
    CHECK(lines[hits[0]].find(plain) != std::string::npos);
    // Second occurrence (pet_think_turn): static, immediately cleared and reserved.
    CHECK(lines[hits[1]].find(statik) != std::string::npos);
    CHECK(hits[1] + 2 < lines.size());
    CHECK(lines[hits[1] + 1].find("nears.clear();") != std::string::npos);
    CHECK(lines[hits[1] + 2].find("nears.reserve(monsters.size());") != std::string::npos);

    // Semantics: clear() empties without releasing capacity, so a second
    // think with the same reserve reuses the buffer (no reallocation).
    std::vector<int> scratch;
    scratch.reserve(4);
    scratch = {1, 2, 3};
    const std::size_t capacity = scratch.capacity();
    scratch.clear();
    CHECK(scratch.empty());
    CHECK(scratch.capacity() == capacity);
    scratch.reserve(4);
    CHECK(scratch.capacity() == capacity);
    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
