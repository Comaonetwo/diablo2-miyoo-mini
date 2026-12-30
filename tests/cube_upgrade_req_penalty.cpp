// SPDX-License-Identifier: GPL-3.0-or-later
// Verify authentic LoD 1.14d Horadric Cube upgrade Required Level penalties:
// Normal -> Exceptional: +5 to kLevelRequirement (stat 92)
// Exceptional -> Elite:  +7 to kLevelRequirement (stat 92)
// Double upgrade (Normal -> Exceptional -> Elite): +12 total.
#include <cube.hpp>
#include <gamedata.hpp>
#include <gamedata_load.hpp>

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

int level_req_prop(const d2d::d2s::Item& item) {
    int sum = 0;
    for (const auto& p : item.props) if (p.stat == d2d::d2s::kLevelRequirement) sum += int(p.value);
    return sum;
}
}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) return 2;
    auto gd_opt = d2d::game::load_game_data(argv[1], {}, 3);
    REQ(gd_opt.has_value());
    const auto& gd = *gd_opt;

    d2d::rules::Rng rng{ 0x55AA1234u };

    // Normal -> Exceptional: Crystal Sword (crs, qlvl 1, req 0) -> Dimensional Blade (9cr, req 25) -> 25 + 5 = 30
    d2d::d2s::Item cs;
    cs.code = "crs"; cs.quality = 6; cs.identified = true; cs.ilvl = 60;
    cs.max_durability = 20; cs.durability = 20;
    d2d::rules::CubeRecipe up_exc;
    up_exc.enabled = true; up_exc.numinputs = 1;
    up_exc.inputs[0].flags = d2d::rules::cube_in::kType;
    up_exc.inputs[0].code = "weap";
    up_exc.outputs[0].flags = d2d::rules::cube_out::kMod | d2d::rules::cube_out::kExceptional;
    up_exc.outputs[0].kind = d2d::rules::cube_out::kUseItem;

    std::vector<const d2d::d2s::Item*> in1{ &cs };
    auto m1 = d2d::rules::cube_match(gd.rules, up_exc, in1, 2, true);
    REQ(m1.has_value());
    auto r1 = d2d::rules::cube_make(gd.rules, up_exc, *m1, in1, 60, true, 2, rng, nullptr);
    REQ(r1.made && r1.items.size() == 1);
    auto db = r1.items[0];
    REQ(db.code == "9cr");
    const int base9_req = gd.rules.item_info.at("9cr").req_lvl;
    std::cout << "crs->9cr base_req=" << base9_req << " stat92=" << level_req_prop(db)
              << " total_req=" << d2d::rules::required_level(gd.rules, db) << "\n";
    REQ(level_req_prop(db) == 5);
    REQ(d2d::rules::required_level(gd.rules, db) == base9_req + 5);

    // Exceptional -> Elite: 9cr (stat92=5) -> Phase Blade (7cr, req 54) -> 54 + 12 = 66
    d2d::rules::CubeRecipe up_eli;
    up_eli.enabled = true; up_eli.numinputs = 1;
    up_eli.inputs[0].flags = d2d::rules::cube_in::kType;
    up_eli.inputs[0].code = "weap";
    up_eli.outputs[0].flags = d2d::rules::cube_out::kMod | d2d::rules::cube_out::kElite;
    up_eli.outputs[0].kind = d2d::rules::cube_out::kUseItem;

    std::vector<const d2d::d2s::Item*> in2{ &db };
    auto m2 = d2d::rules::cube_match(gd.rules, up_eli, in2, 2, true);
    REQ(m2.has_value());
    auto r2 = d2d::rules::cube_make(gd.rules, up_eli, *m2, in2, 85, true, 2, rng, nullptr);
    REQ(r2.made && r2.items.size() == 1);
    auto pb = r2.items[0];
    REQ(pb.code == "7cr");
    const int base7_req = gd.rules.item_info.at("7cr").req_lvl;
    std::cout << "9cr->7cr base_req=" << base7_req << " stat92=" << level_req_prop(pb)
              << " total_req=" << d2d::rules::required_level(gd.rules, pb) << "\n";
    REQ(level_req_prop(pb) == 12);
    REQ(d2d::rules::required_level(gd.rules, pb) == base7_req + 12);

    // Direct Normal -> Elite (modded/skip): +12 total
    auto m3 = d2d::rules::cube_match(gd.rules, up_eli, in1, 2, true);
    REQ(m3.has_value());
    auto r3 = d2d::rules::cube_make(gd.rules, up_eli, *m3, in1, 85, true, 2, rng, nullptr);
    REQ(r3.made && r3.items[0].code == "7cr");
    REQ(level_req_prop(r3.items[0]) == 12);

    // Single Exc -> Elite directly (no prior upgrade): +7 only
    d2d::d2s::Item fresh_9cr;
    fresh_9cr.code = "9cr"; fresh_9cr.quality = 6; fresh_9cr.identified = true; fresh_9cr.ilvl = 85;
    std::vector<const d2d::d2s::Item*> in4{ &fresh_9cr };
    auto m4 = d2d::rules::cube_match(gd.rules, up_eli, in4, 2, true);
    REQ(m4.has_value());
    auto r4 = d2d::rules::cube_make(gd.rules, up_eli, *m4, in4, 85, true, 2, rng, nullptr);
    REQ(r4.made && r4.items[0].code == "7cr");
    REQ(level_req_prop(r4.items[0]) == 7);
    REQ(d2d::rules::required_level(gd.rules, r4.items[0]) == base7_req + 7);

    // Also verify single stat 92 entry (not duplicated) after double upgrade
    int stat92_entries = 0;
    for (const auto& prop : pb.props) if (prop.stat == d2d::d2s::kLevelRequirement) ++stat92_entries;
    REQ(stat92_entries == 1);

    std::cout << "ALL CUBE REQ PENALTY CHECKS PASSED\n";
    return 0;
}
