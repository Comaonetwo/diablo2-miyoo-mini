// SPDX-License-Identifier: GPL-3.0-or-later
// PERF-019: container / quest-chest handlers in world.cpp must reuse a
// static scratch vector (drops.clear() before each use) instead of
// allocating a fresh std::vector<d2d::rules::Drop> on every open.
// Each handler drains drops into loot.put(...) before returning and
// none re-enter another handler, so reuse preserves drop order/counts.
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <fstream>
#include <string>
#include <string_view>

int main(int argc, char** argv) {
    assert(argc == 2);
    std::ifstream in(std::string(argv[1]) + "/work/sources/d2decomped/components/game/world.cpp");
    assert(in);
    std::string src((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());

    constexpr std::string_view reused = "static std::vector<d2d::rules::Drop> drops; drops.clear();";
    constexpr std::string_view fresh = "std::vector<d2d::rules::Drop> drops;";
    std::size_t reused_count = 0, pos = 0;
    while ((pos = src.find(reused, pos)) != std::string::npos) { ++reused_count; ++pos; }
    // open lambda, Horadric Staff, Tainted Sun altar, Khalim, tower chest.
    assert(reused_count == 5);

    // No non-static declaration may remain: every occurrence of the
    // declaration text must be part of the static, cleared form above.
    std::size_t fresh_count = 0;
    pos = 0;
    while ((pos = src.find(fresh, pos)) != std::string::npos) { ++fresh_count; ++pos; }
    assert(fresh_count == reused_count);
    return 0;
}
