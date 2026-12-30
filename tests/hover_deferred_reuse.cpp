// SPDX-License-Identifier: GPL-3.0-or-later
// Regression test for PERF-008: deferred hover storage must reuse existing
// vector and string capacities (element-wise assign, clear without shrink)
// instead of replacing pending_hover.lines storage on every deferred frame.
// Mirrors the store/clear logic in apps/d2d/items.cpp (draw_hover_text /
// draw_pending_hover_text / begin_hover_frame) with the same TextLine shape.
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

struct TextLine {
    std::string text;
    std::array<std::uint8_t, 3> rgb{};
    std::size_t split = std::string::npos;
    std::array<std::uint8_t, 3> tail{};
};

static void store_deferred(std::vector<TextLine>& dst, const std::vector<TextLine>& lines) {
    if (dst.size() < lines.size()) dst.resize(lines.size());
    for (std::size_t i = 0; i < lines.size(); ++i) {
        dst[i].text.assign(lines[i].text);
        dst[i].rgb = lines[i].rgb;
        dst[i].split = lines[i].split;
        dst[i].tail = lines[i].tail;
    }
    if (dst.size() > lines.size()) dst.resize(lines.size());
}

static void check(bool yes, const char* msg) {
    if (!yes) { std::fprintf(stderr, "FAIL: %s\n", msg); std::abort(); }
}

int main() {
    std::vector<TextLine> pending;
    std::vector<TextLine> first = {
        {"Long item name with plenty of text to exceed SSO", {255, 255, 255}, std::string::npos, {}},
        {"Second line also long enough to exceed SSO storage", {0, 255, 0}, 5, {255, 0, 0}},
    };
    store_deferred(pending, first);
    check(pending.size() == 2 && pending[0].text == first[0].text && pending[1].rgb == first[1].rgb &&
          pending[1].split == 5 && pending[1].tail == first[1].tail, "initial store preserves content");
    const std::size_t vec_cap = pending.capacity();
    const std::size_t str_cap = pending[0].text.capacity();
    check(vec_cap >= 2 && str_cap > 15, "preconditions: heap-allocated vector and string");

    // Steady state: repeated stores of same shape must not grow capacities.
    for (int iter = 0; iter < 200; ++iter) {
        std::vector<TextLine> next = {
            {"Long item name with plenty of text to exceed SSO", {255, 255, 255}, std::string::npos, {}},
            {"Second line also long enough to exceed SSO storage", {0, 255, 0}, 5, {255, 0, 0}},
        };
        store_deferred(pending, next);
        check(pending.capacity() == vec_cap, "vector capacity stable in steady state");
        check(pending[0].text.capacity() == str_cap, "string capacity reused in steady state");
    }
    check(pending[0].text == first[0].text && pending[1].split == 5, "steady-state content correct");

    // Grow then shrink: size tracks input, capacity is retained.
    std::vector<TextLine> three = {first[0], first[1], {"Third long line to exceed SSO storage too", {1, 2, 3}, 0, {4, 5, 6}}};
    store_deferred(pending, three);
    check(pending.size() == 3 && pending[2].text == three[2].text, "grow to three lines");
    const std::size_t grown_cap = pending.capacity();
    check(grown_cap >= 3, "grown capacity");
    store_deferred(pending, first);
    check(pending.size() == 2 && pending.capacity() == grown_cap, "shrink keeps capacity");
    check(pending[1].text == first[1].text, "content after shrink correct");

    // Clear (as in begin_hover_frame / draw_pending_hover_text) keeps capacity.
    pending.clear();
    check(pending.empty() && pending.capacity() == grown_cap, "clear without shrinking");
    store_deferred(pending, first);
    check(pending.size() == 2 && pending[0].text == first[0].text, "reuse after clear");

    std::puts("PASS: deferred hover reuses vector/string capacities, clear preserves capacity");
    return 0;
}
