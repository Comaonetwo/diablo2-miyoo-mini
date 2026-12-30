// SPDX-License-Identifier: GPL-3.0-or-later
// PERF-021 regression guard: Town::net_overlay() must reuse scratch buffers
// instead of allocating fresh vectors per unit. net_overlay() drives a live
// Scene/NetGame, so this guards the source invariant directly: both scratch
// buffers are static, cleared before filling, and no aliasing can escape --
// host_states() returns by value (callers copy into their own vector whose
// string_views point into Scene::state_names) and look_of() consumes `worn`
// immediately.
#include <fstream>
#include <stdexcept>
#include <string>

namespace {
void check(bool ok, const char* msg) { if (!ok) throw std::runtime_error(msg); }

std::string read_file(const std::string& path) {
    std::ifstream in(path);
    check(in.good(), "cannot open town.cpp");
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

// Slice from the definition to the next function definition.
std::string slice(const std::string& src, const std::string& begin, const std::string& end) {
    const auto b = src.find(begin);
    check(b != std::string::npos, "net_overlay definition not found");
    const auto e = src.find(end, b + begin.size());
    check(e != std::string::npos, "net_overlay end marker not found");
    return src.substr(b, e - b);
}

bool before(const std::string& s, const std::string& first, const std::string& second) {
    const auto a = s.find(first), b = s.find(second);
    return a != std::string::npos && b != std::string::npos && a < b;
}
}  // namespace

int main(int argc, char** argv) {
    check(argc > 1, "usage: town-net-overlay-scratch <repo-root>");
    const std::string src = read_file(std::string(argv[1]) +
        "/work/sources/d2decomped/apps/d2d/town.cpp");
    const std::string fn = slice(src, "auto Town::net_overlay() -> void {", "\nauto Town::");

    // Reused scratch buffers, cleared before filling.
    check(fn.find("static std::vector<std::string_view> names;") != std::string::npos,
          "names must be a static scratch vector");
    check(before(fn, "static std::vector<std::string_view> names;", "names.clear();"),
          "names must be cleared before filling");
    check(fn.find("static std::vector<d2d::d2s::Item> worn;") != std::string::npos,
          "worn must be a static scratch vector");
    check(before(fn, "static std::vector<d2d::d2s::Item> worn;", "worn.clear();"),
          "worn must be cleared before filling");

    // No fresh per-unit allocations remain in net_overlay().
    check(fn.find("\n            std::vector<std::string_view> names;") == std::string::npos,
          "host_states must not allocate a fresh names vector");
    check(fn.find("\n                std::vector<d2d::d2s::Item> worn;") == std::string::npos,
          "net_overlay must not allocate a fresh worn vector");

    // Safety: host_states returns by value and both call sites copy into
    // caller-owned vectors; worn is consumed immediately by look_of().
    check(fn.find("return names;") != std::string::npos, "host_states must return names by value");
    check(fn.find("other.states = host_states(unit.states);") != std::string::npos,
          "other.states must be assigned a copy from host_states()");
    check(fn.find("monster.host_states = host_states(unit.states);") != std::string::npos,
          "monster.host_states must be assigned a copy from host_states()");
    check(before(fn, "worn.clear();", "other.gfx = scene->look_of(worn);"),
          "look_of(worn) must run after worn is filled, while it is still valid");
}
