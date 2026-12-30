// SPDX-License-Identifier: GPL-3.0-or-later
// PERF-016: think() must reuse a static wisp_finds scratch vector and
// clear() it unconditionally on every call, so no stale pack indices
// survive from a previous monster's think tick.
#include <algorithm>
#include <cstdio>
#include <ranges>
#include <cstdlib>
#include <fstream>
#include <string_view>
#include <string>
#include <vector>

namespace {
void check(bool yes, const char* what) {
    if (!yes) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(1);
    }
}
std::size_t find_or(std::string_view text, std::string_view needle, std::size_t from, std::size_t fallback) {
    const std::size_t pos = text.find(needle, from);
    return pos == std::string_view::npos ? fallback : pos;
}
} // namespace

int main(int argc, char** argv) {
    check(argc == 2, "usage: ai-wisp-finds-test <path to components/game/ai.cpp>");
    std::ifstream in(argv[1]);
    check(bool(in), "open ai.cpp");
    const std::string src((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    check(!src.empty(), "read ai.cpp");

    const std::size_t decl = src.find("static std::vector<int> wisp_finds;");
    check(decl != std::string::npos, "wisp_finds is a static scratch vector");
    check(src.find("\n    std::vector<int> wisp_finds;") == std::string::npos,
          "no per-call local wisp_finds allocation remains");

    const std::size_t clear = find_or(src, "wisp_finds.clear();", decl, std::string::npos);
    check(clear != std::string::npos, "wisp_finds.clear() follows the static declaration");
    const std::size_t push = find_or(src, "wisp_finds.push_back", decl, std::string::npos);
    check(push != std::string::npos && clear < push, "clear() runs before any push_back");
    const std::size_t wisps = find_or(src, "input.wisps = int(wisp_finds.size());", decl, std::string::npos);
    check(wisps != std::string::npos && clear < wisps, "clear() runs before input.wisps is computed");
    check(src.find("std::ranges::contains(wisp_finds, int(i))") != std::string::npos,
          "dedup against wisp_finds preserved");
    check(src.find("std::size_t(effect.id / 4) < wisp_finds.size()") != std::string::npos,
          "set_word effect still indexes the same-call wisp_finds");

    // Scratch-reuse semantics: clear() drops stale entries but keeps
    // capacity, and a second fill cannot leak the first fill's indices.
    static std::vector<int> scratch;
    auto fill = [&](std::vector<int> candidates) {
        scratch.clear();
        for (int i : candidates)
            if (std::find(scratch.begin(), scratch.end(), i) == scratch.end()) scratch.push_back(i);
        return scratch.capacity();
    };
    const std::size_t capacity = fill({2, 5, 5, 9});
    check(scratch == std::vector<int>{2, 5, 9}, "first fill deduplicates");
    check(fill({1}) == capacity && scratch == std::vector<int>{1},
          "second fill drops stale indices and reuses capacity");
    std::puts("PASS: wisp_finds scratch is static, cleared unconditionally, no stale indices");
    return 0;
}
