// SPDX-License-Identifier: GPL-3.0-or-later
// PERF-025 regression: forced shrine placement must reuse a static scratch
// vector (cleared before filling) instead of allocating a fresh
// std::vector<int> on every placement. shrine() has a single call site
// (groups(), case 2) and returns immediately after the refill branch, so
// the static is not re-entered while in use; clear() preserves the exact
// selection order and RNG draws.
#include <cstdio>
#include <fstream>
#include <stdexcept>
#include <string>

namespace {
void check(bool ok, const char* msg) {
    if (!ok) throw std::runtime_error(msg);
}
std::size_t count_of(const std::string& haystack, const std::string& needle) {
    std::size_t n = 0, pos = 0;
    while ((pos = haystack.find(needle, pos)) != std::string::npos) {
        ++n;
        pos += needle.size();
    }
    return n;
}
}  // namespace

int main(int argc, char** argv) try {
    check(argc == 2, "usage: d2-objgroups-refill-test <objgroups.cpp>");
    std::ifstream in(argv[1]);
    check(in.good(), "cannot open objgroups.cpp");
    const std::string src((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());

    check(count_of(src, "static std::vector<int> refill;") == 1, "expected exactly one static refill scratch vector");
    check(count_of(src, "std::vector<int> refill;") == 1, "non-static refill allocation must be gone");
    const std::size_t decl = src.find("static std::vector<int> refill;");
    const std::size_t clear = src.find("refill.clear();", decl);
    const std::size_t fill = src.find("refill.push_back", decl);
    check(clear != std::string::npos && clear < fill, "refill must be cleared before it is filled");
    std::puts("PASS PERF-025: forced shrine refill reuses static scratch vector, cleared before fill");
    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL: %s\n", e.what());
    return 1;
}
