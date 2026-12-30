// SPDX-License-Identifier: GPL-3.0-or-later
// Regression test for PERF-035: Town::pad_act() must reuse static scratch
// vectors (bodies/objects/people) instead of heap-allocating on every
// interact/loot press. pad_act() needs full Town/game state, so this guards
// the source pattern and verifies the clear()/capacity-reuse semantics.
#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); ++failures; } } while (0)

static std::string read_file(const char* path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

int main(int argc, char** argv) {
    if (argc < 2) { std::puts("usage: pad-scratch-reuse <path/to/town.cpp>"); return 1; }
    const std::string src = read_file(argv[1]);
    CHECK(!src.empty());
    // Reused scratch: static declaration followed by clear(), before any push.
    CHECK(src.find("static std::vector<pad::Candidate> bodies; bodies.clear();") != std::string::npos);
    CHECK(src.find("static std::vector<pad::Candidate> objects; objects.clear();") != std::string::npos);
    CHECK(src.find("static std::vector<pad::Candidate> people; people.clear();") != std::string::npos);
    // No per-press heap allocations remain for these three vectors.
    CHECK(src.find("\n            std::vector<pad::Candidate> bodies;") == std::string::npos);
    CHECK(src.find("std::vector<pad::Candidate> objects, people;") == std::string::npos);
    // Exact push logic preserved, including the object-priority handoff.
    CHECK(src.find("people.push_back(objects[std::size_t(object_pick)]);") != std::string::npos);
    CHECK(src.find("for(const auto& body:view.corpses)bodies.push_back({body.which,body.x,body.y});") != std::string::npos);

    // Semantics of the pattern: clear() drops stale entries but keeps capacity.
    std::vector<int> scratch;
    for (int i = 0; i < 64; ++i) scratch.push_back(i);
    const std::size_t cap = scratch.capacity();
    scratch.clear();
    CHECK(scratch.empty());
    CHECK(scratch.capacity() == cap);
    scratch.push_back(7);
    CHECK(scratch.size() == 1 && scratch[0] == 7);
    if (failures) return 1;
    std::puts("PASS: pad_act bodies/objects/people reuse static scratch vectors");
    return 0;
}
