// SPDX-License-Identifier: GPL-3.0-or-later
#include <gamedata_load.hpp>

#include <cstdio>
#include <stdexcept>
#include <string>

using namespace d2d::game;
using namespace d2d::d2s;

#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("item_pierce_cap line ") + std::to_string(__LINE__) + ": " #x); } while (0)

int main(int argc, char** argv) try {
    if (argc < 2) return 1;
    setenv("D2D_SERIAL_LOADING", "1", 1);
    auto data = load_game_data(argv[1], std::filesystem::path(argv[1]) / "LODPatch_114d.exe", 3, false);
    CHECK(data);
    auto& d = *data;
    // Data authority: ItemStatCost really calls id 156 item_pierce and id
    // 166 skill_pierce, and the Amazon Pierce passive really grants
    // skill_pierce (166), not pierce_idx (328).
    CHECK(d.skills.names.stats.at("item_pierce") == 156);
    CHECK(d.skills.names.stats.at("item_pierce") == kItemPierce);
    CHECK(d.skills.names.stats.at("skill_pierce") == 166);
    CHECK(d.skills.names.stats.at("skill_pierce") == kSkillPierce);
    const auto* pierce = d.skills.get(d.skills.by_name.at("Pierce"));
    CHECK(pierce);
    CHECK(pierce->passive_stat[0] == kSkillPierce);
    // Additive, clamped to [0, 100].
    CHECK(d2d::rules::pierce_chance(0, 0) == 0);
    CHECK(d2d::rules::pierce_chance(30, 25) == 55);
    CHECK(d2d::rules::pierce_chance(60, 50) == 100);
    CHECK(d2d::rules::pierce_chance(101, 0) == 100);
    CHECK(d2d::rules::pierce_chance(0, -5) == 0);
    CHECK(d2d::rules::pierce_chance(-10, 5) == 0);
    // As summed into a StatSum by player_fighter (item props by id, passive
    // by stat id): gear 156 + passive 166, capped.
    d2d::rules::StatSum sum{};
    sum[kItemPierce] = 60;
    sum[kSkillPierce] = 50;
    CHECK(d2d::rules::pierce_chance(sum[kItemPierce], sum[kSkillPierce]) == 100);
    puts("PASS item_pierce (156) + Pierce passive skill_pierce (166) sums and clamps to [0, 100]");
    return 0;
} catch (const std::exception& e) {
    fprintf(stderr, "FAIL %s\n", e.what());
    return 1;
}
