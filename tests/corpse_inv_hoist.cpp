// SPDX-License-Identifier: GPL-3.0-or-later
// PERF-026: World::take_corpse_items() must reuse one scratch inv vector
// across corpse items instead of allocating it inside the per-item loop.
#include <cstdio>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>

namespace {
void check(bool yes, const char* message) {
    if (!yes) throw std::runtime_error(message);
}
std::size_t count(const std::string& text, const std::string& needle) {
    std::size_t found = 0, at = 0;
    while ((at = text.find(needle, at)) != std::string::npos) { ++found; at += needle.size(); }
    return found;
}
}  // namespace

int main(int argc, char** argv) try {
    check(argc == 2, "usage: d2-corpse-inv-hoist-test <world.cpp>");
    std::ifstream input(argv[1]);
    check(bool(input), "cannot open world.cpp");
    std::ostringstream buffer; buffer << input.rdbuf();
    const std::string source = buffer.str();

    const std::size_t fn = source.find("auto World::take_corpse_items(");
    check(fn != std::string::npos, "take_corpse_items not found");
    const std::size_t end = source.find("\nauto World::", fn + 1);
    check(end != std::string::npos, "take_corpse_items end not found");
    const std::string body = source.substr(fn, end - fn);

    check(count(body, "std::vector<const Item*> inv;") == 1, "inv must be declared exactly once");
    const std::size_t decl = body.find("std::vector<const Item*> inv;");
    const std::size_t loop = body.find("for (auto item_it = corpse.items.begin()");
    check(decl < loop, "inv must be hoisted before the corpse-item loop");
    const std::size_t clear = body.find("inv.clear();");
    check(clear != std::string::npos && clear > loop, "inv.clear() must run inside the loop");
    check(body.find("inv.push_back(&x)", clear) != std::string::npos, "inv must be refilled after clear");
    std::puts("PASS: take_corpse_items hoists inv scratch vector");
    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL: %s\n", e.what());
    return 1;
}
