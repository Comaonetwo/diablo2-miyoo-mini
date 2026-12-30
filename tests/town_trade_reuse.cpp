// SPDX-License-Identifier: GPL-3.0-or-later
#include <d2s_items.hpp>
#include <array>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
void check(bool ok, const char* what) {
    if (!ok) throw std::runtime_error(what);
}

std::string read_file(const char* path) {
    std::ifstream in(path);
    if (!in) throw std::runtime_error("cannot open town.cpp");
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

// Mirrors the trade-panel population in Town::draw_view(): copy each stocked
// item, then force the display location/panel overrides.
void populate(std::vector<d2d::d2s::Item>& theirs,
              const std::vector<d2d::d2s::Item>& stocked) {
    theirs.clear();
    for (const auto& item : stocked) {
        theirs.push_back(item);
        theirs.back().location = d2d::d2s::item_location::kStored;
        theirs.back().panel = 100;
    }
}
}  // namespace

int main(int argc, char** argv) {
    check(argc > 1, "town.cpp path required");
    const std::string src = read_file(argv[1]);

    // The fix itself: a reused static vector, cleared before repopulation,
    // not a fresh allocation on every frame the trade panel is open.
    const std::string decl = "static std::vector<d2d::d2s::Item> theirs;";
    check(src.find(decl) != std::string::npos, "theirs must be a static vector");
    check(src.find("std::vector<d2d::d2s::Item> theirs;") ==
              src.find(decl) + std::string("static ").size(),
          "non-static theirs declaration remains");
    const auto decl_pos = src.find(decl);
    check(src.find("theirs.clear();", decl_pos) != std::string::npos &&
              src.find("theirs.clear();", decl_pos) < src.find("for (const auto& [id, stocked] : net_game->store_items)", decl_pos),
          "theirs must be cleared before populating");

    // Reuse behaviour: capacity survives across frames and a shrinking
    // second frame leaves no stale items, with overrides still applied.
    static std::vector<d2d::d2s::Item> theirs;
    std::vector<d2d::d2s::Item> first;
    for (int i = 0; i < 4; ++i) {
        d2d::d2s::Item item;
        item.code = "hax";
        item.location = d2d::d2s::item_location::kEquipped;
        item.panel = 1;
        first.push_back(item);
    }
    populate(theirs, first);
    check(theirs.size() == 4, "first frame size");
    check(theirs.front().location == d2d::d2s::item_location::kStored, "kStored override");
    check(theirs.front().panel == 100, "panel 100 override");
    const auto capacity = theirs.capacity();
    check(capacity >= 4, "capacity after first frame");

    populate(theirs, std::vector<d2d::d2s::Item>{first.front()});
    check(theirs.size() == 1, "second frame must not retain stale items");
    check(theirs.capacity() == capacity, "capacity must be reused, not reallocated");
    check(theirs.front().location == d2d::d2s::item_location::kStored &&
              theirs.front().panel == 100,
          "overrides must be reapplied after clear");
    return 0;
}
