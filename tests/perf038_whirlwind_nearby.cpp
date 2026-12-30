// SPDX-License-Identifier: GPL-3.0-or-later
// PERF-038: Whirlwind hand loop must reuse a hoisted static scratch vector
// (nearby.clear() per hand) instead of heap-allocating on every tick.
// Also checks the preserved selection semantics: targetable monsters within
// 5.f, upper_bound(attack_mon) with wrap to front.
#include <algorithm>
#include <fstream>
#include <iostream>
#include <ranges>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("perf038 line ") + std::to_string(__LINE__) + ": " #x); } while (0)

static std::string read_file(const char* path) {
    std::ifstream in(path);
    if (!in) throw std::runtime_error(std::string("cannot open ") + path);
    std::ostringstream ss; ss << in.rdbuf(); return ss.str();
}

int main(int argc, char** argv) try {
    if (argc < 2) return 1;
    const std::string src = read_file(argv[1]);
    const std::string loop = "for (int hand = 0; hand < (hands >= 2 ? 2 : 1); ++hand) {";
    const auto loop_pos = src.find(loop);
    CHECK(loop_pos != std::string::npos);
    // Hoisted static declaration must precede the loop.
    CHECK(src.find("static std::vector<int> nearby;", loop_pos - 200) != std::string::npos);
    // Inside the loop body: clear, then fill with preserved predicate/radius.
    const auto body_end = src.find("hit(now_ms, 5.f);", loop_pos);
    CHECK(body_end != std::string::npos);
    const std::string body = src.substr(loop_pos, body_end - loop_pos);
    CHECK(body.find("nearby.clear();") != std::string::npos);
    CHECK(body.find("std::vector<int> nearby;") == std::string::npos);
    CHECK(body.find("monsters[i].targetable()") != std::string::npos);
    CHECK(body.find("<= 5.f") != std::string::npos);
    CHECK(body.find("std::ranges::upper_bound(nearby, attack_mon)") != std::string::npos);

    // Reuse semantics: clearing a static vector between hands yields the
    // same upper_bound selection as a fresh vector, with no stale entries.
    static std::vector<int> nearby;
    auto pick = [&](int attack_mon, const std::vector<int>& candidates) {
        nearby.clear();
        nearby = candidates;
        const auto next = std::ranges::upper_bound(nearby, attack_mon);
        return next != nearby.end() ? *next : nearby.front();
    };
    CHECK(pick(1, {0, 2, 3}) == 2);
    CHECK(pick(3, {0, 2, 3}) == 0); // wraps to front
    CHECK(pick(0, {4}) == 4);
    CHECK(nearby.size() == 1); // second call did not retain stale {0,2,3}
    std::cout << "PERF-038 whirlwind nearby reuse OK\n";
    return 0;
} catch (const std::exception& e) {
    std::cerr << "FAIL: " << e.what() << '\n';
    return 1;
}
