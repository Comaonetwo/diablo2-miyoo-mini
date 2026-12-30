// SPDX-License-Identifier: GPL-3.0-or-later
// PERF-034: Town::pad_action() must reuse static scratch vectors for
// transition_objects and entrances instead of allocating them on every
// loot/interact button press. The clear() must immediately follow each
// static declaration so stale candidates from a previous press cannot
// leak into target selection.
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

#ifndef TOWN_CPP_PATH
#define TOWN_CPP_PATH "work/sources/d2decomped/apps/d2d/town.cpp"
#endif

namespace {
void check(bool ok, const char* what) {
    if (!ok) throw std::runtime_error(what);
}
bool contains(const std::string& haystack, const std::string& needle) {
    return haystack.find(needle) != std::string::npos;
}
} // namespace

int main() {
    std::ifstream in(TOWN_CPP_PATH);
    check(in.good(), "town.cpp not readable");
    std::string src((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());

    check(contains(src, "static std::vector<pad::Candidate> transition_objects; transition_objects.clear();"),
          "transition_objects must be a cleared static scratch vector");
    check(contains(src, "static std::vector<pad::Candidate> entrances; entrances.clear();"),
          "entrances must be a cleared static scratch vector");
    check(!contains(src, "\n                std::vector<pad::Candidate> transition_objects;"),
          "transition_objects must not allocate per press");
    check(!contains(src, "\n                    std::vector<pad::Candidate> entrances;"),
          "entrances must not allocate per press");

    // Reuse semantics: clear() empties the vector without shrinking its
    // capacity, so a second fill reuses the previous allocation.
    struct Candidate { int id = -1; float x = 0, y = 0; };
    static std::vector<Candidate> scratch;
    scratch.clear();
    scratch.push_back({1, 1.0f, 2.0f});
    scratch.push_back({2, 3.0f, 4.0f});
    const std::size_t capacity = scratch.capacity();
    check(scratch.size() == 2, "scratch fill");
    scratch.clear();
    check(scratch.empty() && scratch.capacity() == capacity, "clear must preserve capacity");
    scratch.push_back({3, 5.0f, 6.0f});
    check(scratch.size() == 1 && scratch.front().id == 3, "no stale candidates after clear");
}
