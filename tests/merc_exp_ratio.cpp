// SPDX-License-Identifier: GPL-3.0-or-later
// Verify authentic LoD 1.14d experience.txt ExpRatio penalty applies to
// high-level mercenaries (levels 70-98) via Fight::kill_monster -> kill_exp().
#include <combat.hpp>
#include <gamedata.hpp>
#include <gamedata_load.hpp>

#include <cstdlib>
#include <iostream>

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

    // 1. Check real experience.txt ExpRatio values from LoD 1.14d data.
    REQ(gd.exp_ratio.size() > 98);
    std::cout << "ExpRatio[69]=" << gd.exp_ratio[69]
              << " [70]=" << gd.exp_ratio[70]
              << " [80]=" << gd.exp_ratio[80]
              << " [85]=" << gd.exp_ratio[85]
              << " [98]=" << gd.exp_ratio[98] << "\n";
    REQ(gd.exp_ratio[69] == 1024);
    REQ(gd.exp_ratio[70] == 976);
    REQ(gd.exp_ratio[85] == 256);
    REQ(gd.exp_ratio[98] == 6);

    // 2. Verify kill_exp scales accurately by ExpRatio at mlvl==merc_lvl (no diff penalty).
    const std::int64_t raw = 100000;
    const auto xp69 = d2d::rules::kill_exp(raw, 69, 69, gd.exp_ratio[69]);
    const auto xp70 = d2d::rules::kill_exp(raw, 70, 70, gd.exp_ratio[70]);
    const auto xp85 = d2d::rules::kill_exp(raw, 85, 85, gd.exp_ratio[85]);
    const auto xp98 = d2d::rules::kill_exp(raw, 98, 98, gd.exp_ratio[98]);
    const auto xp85_unpenalized = d2d::rules::kill_exp(raw, 85, 85);  // old bug (default 1024)
    std::cout << "xp69=" << xp69 << " xp70=" << xp70 << " xp85=" << xp85
              << " (old=" << xp85_unpenalized << ") xp98=" << xp98 << "\n";
    REQ(xp69 == 100000);
    REQ(xp70 == 100000LL * 976 / 1024);
    REQ(xp85 == 25000);
    REQ(xp85 * 4 == xp85_unpenalized);
    REQ(xp98 == 100000LL * 6 / 1024);
    REQ(xp98 > 0);
    return 0;
}
