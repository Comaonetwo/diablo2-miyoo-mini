// SPDX-License-Identifier: GPL-3.0-or-later
// PERF-015: think() must reuse a static scratch vector for ThinkEffect
// instead of heap-allocating a fresh one on every monster think tick.
// Guards the declaration, the clear() before handing the vector out, and
// that no non-static local allocation remains in think().
#include <cstdio>
#include <fstream>
#include <string>

static std::string read_file(const char* path) {
    std::ifstream in(path);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

static std::size_t find_or_fail(const std::string& haystack, const char* needle, std::size_t from, const char* what) {
    const std::size_t at = haystack.find(needle, from);
    if (at == std::string::npos) {
        std::printf("FAIL: %s not found: %s\n", what, needle);
    }
    return at;
}

int main(int argc, char** argv) {
    if (argc < 2) {
        std::printf("usage: %s <path to components/game/ai.cpp>\n", argv[0]);
        return 1;
    }
    const std::string src = read_file(argv[1]);
    if (src.empty()) {
        std::printf("FAIL: could not read %s\n", argv[1]);
        return 1;
    }
    const std::size_t think = find_or_fail(src, "bool think(", 0, "think()");
    if (think == std::string::npos) return 1;

    // Scope the checks to think(): from its definition to the next function
    // at the same (column-0) level, approximated by the next "\nbool " /
    // "\nvoid " / "\nint " definition after it. The effects block sits well
    // inside think(), so a generous window is safe.
    const std::size_t window_end = src.find("\nbool ", think + 1);
    const std::string body = src.substr(think, window_end == std::string::npos ? std::string::npos : window_end - think);

    const std::size_t decl = find_or_fail(body, "static std::vector<d2d::rules::ThinkEffect> effects;", 0, "static scratch declaration");
    if (decl == std::string::npos) return 1;

    const std::size_t clear = find_or_fail(body, "effects.clear();", decl, "clear() after declaration");
    if (clear == std::string::npos) return 1;

    const std::size_t assign = find_or_fail(body, "input.effects = &effects;", clear, "input.effects assignment");
    if (assign == std::string::npos) return 1;

    // No fresh per-tick allocation: the only declaration in think() is static.
    if (body.find("\n    std::vector<d2d::rules::ThinkEffect> effects;") != std::string::npos) {
        std::printf("FAIL: non-static ThinkEffect vector still allocated in think()\n");
        return 1;
    }
    std::puts("PASS: think() reuses a cleared static ThinkEffect scratch vector");
    return 0;
}
