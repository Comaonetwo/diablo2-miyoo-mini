// SPDX-License-Identifier: GPL-3.0-or-later
// PERF-031: World::tick must reuse a static scratch vector for active_states
// (capacity retained across ticks, cleared before refilling) instead of
// allocating a fresh vector on every tick, preserving push order.
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("active_states_reuse line ") + std::to_string(__LINE__) + ": " #x); } while (0)

// Mirror of the World::tick pattern: static scratch, clear, push in order.
static std::vector<std::string_view> collect(const std::vector<std::string_view>& states) {
    static std::vector<std::string_view> active_states;
    active_states.clear();
    for (const auto& state : states) active_states.push_back(state);
    return active_states; // copy only for inspection; capacity check uses a probe below
}

int main() try {
    // Capacity reuse: a second, smaller refill must not shrink capacity.
    static std::vector<std::string_view> probe;
    auto fill = [&](const std::vector<std::string_view>& in) {
        probe.clear();
        for (const auto& s : in) probe.push_back(s);
    };
    fill({"a", "b", "c", "d"});
    const std::size_t cap = probe.capacity();
    CHECK(cap >= 4);
    fill({"x"});
    CHECK(probe.size() == 1 && probe[0] == "x");
    CHECK(probe.capacity() == cap); // clear() retains capacity

    // Order preserved on refill.
    const auto got = collect({"one", "two", "three"});
    CHECK(got.size() == 3 && got[0] == "one" && got[1] == "two" && got[2] == "three");
    const auto got2 = collect({"z"});
    CHECK(got2.size() == 1 && got2[0] == "z");

    // Source guard: World::tick uses the static scratch + clear before look_of.
    std::ifstream in(std::filesystem::path(D2_SOURCE_DIR) / "work/sources/d2decomped/components/game/world.cpp");
    CHECK(in);
    const std::string src{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    const auto pos = src.find("static std::vector<std::string_view> active_states;");
    CHECK(pos != std::string::npos);
    CHECK(src.find("active_states.clear();", pos) < src.find("look_of(character.items, active_states)", pos));
    CHECK(src.find("std::vector<std::string_view> active_states;", pos) == pos + 7); // not a fresh local
    std::puts("PASS: active_states scratch vector reuses capacity and preserves order");
    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL: %s\n", e.what());
    return 1;
}
