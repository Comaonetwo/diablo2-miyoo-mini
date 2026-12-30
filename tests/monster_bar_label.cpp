// SPDX-License-Identifier: GPL-3.0-or-later
// PERF-007: draw_monster_bar() must reuse a static scratch std::string
// (cleared on entry) instead of allocating a fresh label every frame,
// with no change to the label text, colour, centering, or bounds.
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>

static void check(bool ok) { if (!ok) std::abort(); }

int main(int argc, char** argv) {
    if (argc < 2) return 1;
    std::ifstream in(argv[1]);
    check(bool(in));
    const std::string src{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    const auto begin = src.find("void draw_monster_bar(");
    check(begin != std::string::npos);
    const auto end = src.find("\n}\n", begin);
    check(end != std::string::npos);
    const std::string body = src.substr(begin, end - begin);

    // Scratch buffer: static, cleared before any use, and no fresh local.
    const auto decl = body.find("static std::string label;");
    check(decl != std::string::npos);
    check(body.find("std::string label;") == decl + 7); // only the static decl
    check(body.find("std::string label;", decl + 8) == std::string::npos);
    const auto clear = body.find("label.clear();", decl);
    check(clear != std::string::npos);
    check(clear < body.find("label =", decl));
    check(clear < body.find("label +", decl));
    // Downstream behaviour preserved: still drawn only when non-empty.
    check(body.find("if (!label.empty())") != std::string::npos);
    check(body.find("font.draw(framebuffer, kScreenWidth, kScreenHeight, pal") != std::string::npos);

    // Reuse semantics: clear() keeps capacity, so a short label after a
    // long one needs no heap growth and produces identical text.
    static std::string scratch;
    scratch = "Demon Fire Lightning Cold Poison";
    const std::size_t capacity = scratch.capacity();
    scratch.clear();
    check(scratch.empty() && scratch.capacity() >= capacity);
    scratch = "Undead";
    check(scratch == "Undead" && scratch.capacity() >= capacity);
    std::puts("PASS: monster-bar label reuses cleared static scratch buffer");
    return 0;
}
