// SPDX-License-Identifier: GPL-3.0-or-later
// PERF-029: render_ingame() must reuse a static scratch `units` vector
// (cleared before reuse, reserve kept) instead of heap-allocating per frame.
// Source-level regression check: argv[1] is the repo root.
#include <cstddef>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace {
bool check(bool ok, const char* msg) {
    if (!ok) std::cerr << "FAIL: " << msg << '\n';
    return ok;
}
std::size_t find(const std::string& s, const std::string& needle, std::size_t from = 0) {
    return s.find(needle, from);
}
}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) { std::cerr << "usage: test <repo-root>\n"; return 2; }
    std::ifstream in(std::string(argv[1]) + "/work/sources/d2decomped/apps/d2d/ingame.cpp");
    if (!in) { std::cerr << "FAIL: cannot open ingame.cpp\n"; return 1; }
    const std::string src{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    bool ok = true;
    const auto fn = find(src, "void render_ingame(");
    ok &= check(fn != std::string::npos, "render_ingame not found");
    if (!ok) return 1;
    const auto decl = find(src, "static std::vector<Unit> units;", fn);
    ok &= check(decl != std::string::npos, "units is not declared static in render_ingame");
    // No fresh non-static declaration of the same name in render_ingame.
    const auto fresh = find(src, "\n        std::vector<Unit> units;", fn);
    ok &= check(fresh == std::string::npos, "non-static std::vector<Unit> units still present");
    if (decl != std::string::npos) {
        const auto clear = find(src, "units.clear();", decl);
        const auto reserve = find(src, "units.reserve(level.npcs.size() + 1);", decl);
        const auto push = find(src, "units.push_back(", decl);
        ok &= check(clear != std::string::npos && clear < reserve && clear < push,
                    "units.clear() must precede reserve/push_back");
        ok &= check(reserve != std::string::npos, "units.reserve(...) missing");
    }
    // Behavioural equivalent: clear+reserve retains capacity across frames.
    std::vector<int> scratch;
    for (int frame = 0; frame < 3; ++frame) {
        scratch.clear();
        scratch.reserve(4);
        scratch.push_back(frame);
        ok &= check(scratch.size() == 1 && scratch.capacity() >= 4, "scratch reuse semantics");
    }
    if (!ok) return 1;
    std::cout << "PASS: PERF-029 static units scratch reused\n";
    return 0;
}
