// SPDX-License-Identifier: GPL-3.0-or-later
#include <gamedata.hpp>
#include <gamedata_load.hpp>
#include <item_text.hpp>

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <vector>

namespace {
void require(bool cond, const char* expr, int line) {
    if (!cond) {
        std::cerr << "FAIL line " << line << ": " << expr << "\n";
        std::exit(1);
    }
}
#define REQ(x) require((x), #x, __LINE__)
}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) return 2;
    auto gd_opt = d2d::game::load_game_data(argv[1], {}, 3);
    REQ(gd_opt.has_value());
    const auto& gd = *gd_opt;

    // Find skeleton2 ("Returned") row in real MonStats.txt.
    int returned_id = -1;
    for (std::size_t i = 0; i < gd.monsters.types.size(); ++i) {
        if (gd.monsters.types[i].id == "skeleton2") { returned_id = int(i); break; }
    }
    REQ(returned_id >= 0);

    // Tomb Reaver / Faith style stat 155 (item_reanimate): param = MonStats row, value = chance %.
    const std::vector<d2d::d2s::ItemProp> props = { { 155, returned_id, 10 } };
    const auto lines = d2d::game::prop_lines(gd, props, 80);
    REQ(lines.size() == 1);
    std::cout << "  reanimate line: \"" << lines[0] << "\"\n";
    REQ(lines[0] == "10% Reanimate as: Returned");

    // Out-of-range monster param must not crash or emit garbage.
    const auto bad = d2d::game::prop_lines(gd, { { 155, 999999, 10 } }, 80);
    REQ(bad.empty());
    const auto neg = d2d::game::prop_lines(gd, { { 155, -1, 10 } }, 80);
    REQ(neg.empty());

    std::cout << "PASS item_reanimate_tooltip\n";
    return 0;
}
