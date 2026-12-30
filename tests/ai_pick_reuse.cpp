// SPDX-License-Identifier: GPL-3.0-or-later
// PERF-014: hostile-monster target search in find_target() must reuse
// static picks/pick_foes scratch vectors (cleared at the start of the
// align == 0 branch) instead of allocating fresh vectors on every think.
// Non-reentrant single-threaded AI path only. Guards the source invariant
// and the clear-then-reuse semantics that keep stale foes out of a search.
#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

#define CHECK(x) do { if (!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); return 1; } } while (false)

static std::string slurp(const char* path) {
    std::ifstream in(path);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}
static std::size_t count_of(const std::string& s, const std::string& needle) {
    std::size_t n = 0, pos = 0;
    while ((pos = s.find(needle, pos)) != std::string::npos) { ++n; pos += needle.size(); }
    return n;
}

int main(int argc, char** argv) {
    // Reuse semantics: clear() empties without shrinking capacity, so the
    // next search starts empty and reuses the previous allocation.
    std::vector<int> scratch;
    scratch.insert(scratch.end(), {1, 2, 3});
    const std::size_t cap = scratch.capacity();
    scratch.clear();
    CHECK(scratch.empty() && scratch.capacity() == cap);
    scratch.push_back(4);
    CHECK(scratch.size() == 1 && scratch.front() == 4);

    const char* path = argc > 1 ? argv[1] : "work/sources/d2decomped/components/game/ai.cpp";
    const std::string src = slurp(path);
    CHECK(!src.empty());
    const std::size_t branch = src.find("if (!found.target && monster.align == 0) {");
    CHECK(branch != std::string::npos);
    const std::string block = src.substr(branch, src.find("\n    } else if", branch) - branch);
    CHECK(block.find("static std::vector<d2d::rules::SearchFoe> picks;") != std::string::npos);
    CHECK(block.find("static std::vector<Foe*> pick_foes;") != std::string::npos);
    CHECK(block.find("picks.clear();") != std::string::npos);
    CHECK(block.find("pick_foes.clear();") != std::string::npos);
    // Clears must precede the foe loop, and no fresh (non-static) vectors.
    CHECK(block.find("picks.clear();") < block.find("for (auto& foe : foes)"));
    CHECK(block.find("pick_foes.clear();") < block.find("for (auto& foe : foes)"));
    CHECK(block.find("std::vector<d2d::rules::SearchFoe> picks;") == std::string::npos ||
          block.find("static std::vector<d2d::rules::SearchFoe> picks;") < block.find("std::vector<d2d::rules::SearchFoe> picks;") + 8);
    CHECK(count_of(block, "static std::vector<d2d::rules::SearchFoe> picks;") == 1);
    CHECK(count_of(block, "static std::vector<Foe*> pick_foes;") == 1);
    // Selection logic itself is untouched: same search_pick call on picks.
    CHECK(block.find("d2d::rules::search_pick(picks, best, need_sight)") != std::string::npos);
    std::puts("PASS: PERF-014 static picks/pick_foes reuse with clear() before hostile search");
    return 0;
}
