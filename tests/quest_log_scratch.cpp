// SPDX-License-Identifier: GPL-3.0-or-later
// PERF-030: quest_log_select() reuses a static scratch vector instead of
// allocating on every call. This checks the reuse pattern (clear() drops
// stale entries from the previous tab, capacity is retained) against
// quest_log_pick(), and guards the panels.cpp change itself.
#include <algorithm>
#include <span>
#include <quests.hpp>

#include <cstdio>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace d2d::rules;

#define CHECK(cond) do { if (!(cond)) throw std::runtime_error(std::string("CHECK failed: ") + #cond); } while (0)

static std::vector<QuestLogPick> collect(std::vector<QuestLogPick>& entries, const std::vector<QuestLogPick>& shown) {
    entries.clear();
    entries.insert(entries.end(), shown.begin(), shown.end());
    return entries;
}

int main(int argc, char** argv) try {
    // The exact pattern quest_log_select() now uses: a static scratch
    // vector, cleared before each fill.
    static std::vector<QuestLogPick> entries;
    const std::size_t first_capacity = [&] {
        entries.clear();
        entries.push_back({0, 1, false});
        entries.push_back({1, 3, false});
        entries.push_back({4, 3, true});
        CHECK(quest_log_pick(entries, -1, -1) == 4);  // news first
        return entries.capacity();
    }();
    // A shorter, different tab must not see stale entries from the last one.
    collect(entries, {{2, 0, false}});
    CHECK(entries.size() == 1);
    CHECK(quest_log_pick(entries, -1, -1) == 2);     // done animation, not stale fresh 4
    CHECK(entries.capacity() >= first_capacity);      // capacity retained: no reallocation
    collect(entries, {});
    CHECK(quest_log_pick(entries, -1, 2) == -1);      // empty tab, as before
    CHECK(entries.capacity() >= first_capacity);

    if (argc > 1) {
        std::ifstream in(argv[1]);
        CHECK(in.good());
        const std::string source{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
        const std::string reused = "static std::vector<d2d::rules::QuestLogPick> entries;\n    entries.clear();";
        CHECK(source.find(reused) != std::string::npos);
        CHECK(source.find("\n    std::vector<d2d::rules::QuestLogPick> entries;") == std::string::npos);
    }
    std::puts("PASS: quest log scratch vector reused, cleared, picks unchanged");
    return 0;
} catch (const std::exception& e) { std::fprintf(stderr, "FAIL: %s\n", e.what()); return 1; }
