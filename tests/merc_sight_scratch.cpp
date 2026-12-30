// SPDX-License-Identifier: GPL-3.0-or-later
// PERF-037 regression: Fight::merc_turn() reuses static sight_foes /
// sight_index scratch vectors instead of allocating them on every merc
// target search. fight.cpp is a monolithic translation unit, so this
// guards the reuse idiom (static + clear() before refilling) and the
// retained-capacity semantics.
#include <cstddef>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
void check(bool ok, const char* what) {
    if (!ok) throw std::runtime_error(what);
}
std::string read_file(const char* path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) throw std::runtime_error("cannot open fight.cpp");
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}
// The line immediately after a scratch declaration must clear it, so stale
// foes from a previous search can never leak into the next pick.
void check_reused(const std::string& source, const std::string& declaration, const std::string& name) {
    const std::size_t at = source.find(declaration);
    check(at != std::string::npos, "missing static scratch declaration");
    const std::size_t line_end = source.find('\n', at);
    const std::size_t next_end = source.find('\n', line_end + 1);
    std::string next_line = source.substr(line_end + 1, next_end - line_end - 1);
    const std::size_t first = next_line.find_first_not_of(" \t");
    check(first != std::string::npos && next_line.substr(first) == name + ".clear();",
          "scratch vector must be cleared immediately after declaration");
    // No plain (heap-allocating) declaration of the same name may remain.
    const std::string plain = "\n        std::vector<" + declaration.substr(std::string("static std::vector<").size(),
                                                                            declaration.size() - std::string("static std::vector<").size() - 2) + "> " + name + ";";
    check(source.find(plain) == std::string::npos, "non-static scratch declaration remains");
}
}  // namespace

int main(int argc, char** argv) {
    check(argc == 2, "usage: merc-sight-scratch <path to fight.cpp>");
    const std::string source = read_file(argv[1]);
    check(source.find("auto Fight::merc_turn") != std::string::npos, "merc_turn missing");
    check_reused(source, "static std::vector<d2d::rules::SightFoe> sight_foes;", "sight_foes");
    check_reused(source, "static std::vector<int> sight_index;", "sight_index");
    // clear() retains capacity: the second fill reuses the first fill's buffer.
    std::vector<int> scratch;
    scratch.clear();
    scratch.assign(4, 1);
    const std::size_t capacity = scratch.capacity();
    scratch.clear();
    check(scratch.empty() && scratch.capacity() == capacity, "clear must retain capacity");
    scratch.assign(4, 2);
    check(scratch.size() == 4 && scratch.front() == 2, "refill after clear must be clean");
}
