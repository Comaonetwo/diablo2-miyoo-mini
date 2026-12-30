// SPDX-License-Identifier: GPL-3.0-or-later
// Verify Horadric Cube upgrade of an ethereal item with durability (e.g.
// Dimensional Blade -> Phase Blade) clears max_durability/durability/broken
// when the target base has nodurability / 0 base durability, and preserves
// the exact >0 ethereal half+1 durability rule for durable targets.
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
}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) return 2;
    auto gd_opt = d2d::game::load_game_data(argv[1], {}, 3);
    REQ(gd_opt.has_value());
    const auto& gd = *gd_opt;

    // 1. Ethereal Rare Dimensional Blade (9cr) + Fal (r19) + Um (r22) + PSapphire (gpb) -> Phase Blade (7cr, nodurability)
    d2d::d2s::Item dim_blade;
    dim_blade.code = "9cr";  // Dimensional Blade (ultracode "7cr" Phase Blade)
    dim_blade.quality = 6;   // Rare
    dim_blade.identified = true;
    dim_blade.ethereal = true;
    dim_blade.ilvl = 85;
    dim_blade.max_durability = 11;
    dim_blade.durability = 0;
    dim_blade.flags |= 0x100u;  // broken

    const auto& base9 = gd.rules.item_base.at("9cr");
    const auto& base7 = gd.rules.item_base.at("7cr");
    std::cout << "9cr norm=" << base9.normcode << " uber=" << base9.ubercode << " ultra=" << base9.ultracode
              << " dur=" << base9.durability << " nodur=" << base9.no_durability << "\n";
    std::cout << "7cr dur=" << base7.durability << " nodur=" << base7.no_durability << "\n";
    REQ(base9.ultracode == "7cr");
    REQ(base7.no_durability || base7.durability == 0);

    d2d::d2s::Item fal; fal.code = "r19"; fal.quality = 2; fal.identified = true;
    d2d::d2s::Item um;  um.code  = "r22"; um.quality  = 2; um.identified  = true;
    d2d::d2s::Item ps;  ps.code  = "gpb"; ps.quality  = 2; ps.identified  = true;

    std::vector<const d2d::d2s::Item*> cube_in{ &dim_blade, &fal, &um, &ps };
    d2d::rules::CubeMatch match;
    const int row = d2d::rules::cube_recipe(gd.rules, gd.cube_recipes, cube_in, 2, true, 0, match);
    REQ(row >= 0);
    std::cout << "matched row=" << row << " desc=[" << gd.cube_recipes[std::size_t(row)].description
              << "] out0.kind=" << gd.cube_recipes[std::size_t(row)].outputs[0].kind
              << " out0.flags=" << gd.cube_recipes[std::size_t(row)].outputs[0].flags
              << " match.base[0]=" << match.base[0] << "\n";

    d2d::rules::Rng rng{ 0x12345678u };
    const auto made = d2d::rules::cube_make(gd.rules, gd.cube_recipes[std::size_t(row)], match, cube_in, 85, true, 2, rng, nullptr);
    REQ(made.made && made.items.size() == 1);
    const auto& pb = made.items[0];
    std::cout << "upgraded code=" << pb.code << " eth=" << pb.ethereal
              << " max_dur=" << pb.max_durability << " dur=" << pb.durability
              << " broken=" << bool(pb.flags & 0x100u) << "\n";
    REQ(pb.code == "7cr");
    REQ(pb.ethereal);
    REQ(pb.max_durability == 0);
    REQ(pb.durability == 0);
    REQ((pb.flags & 0x100u) == 0);

    // 2. Durable target: Ethereal Rare Crystal Sword (crs) -> Dimensional Blade (9cr, dur 20 -> 11)
    d2d::d2s::Item cs;
    cs.code = "crs"; cs.quality = 6; cs.identified = true; cs.ethereal = true;
    cs.ilvl = 60; cs.max_durability = 11; cs.durability = 5;
    d2d::rules::CubeRecipe rec;
    rec.enabled = true; rec.numinputs = 1;
    rec.inputs[0].flags = d2d::rules::cube_in::kType;
    rec.inputs[0].code = "weap";
    rec.outputs[0].flags = d2d::rules::cube_out::kMod | d2d::rules::cube_out::kExceptional;
    rec.outputs[0].kind = d2d::rules::cube_out::kUseType;
    std::vector<const d2d::d2s::Item*> one{ &cs };
    auto m2opt = d2d::rules::cube_match(gd.rules, rec, one, 2, true);
    REQ(m2opt.has_value());
    const auto made2 = d2d::rules::cube_make(gd.rules, rec, *m2opt, one, 60, true, 2, rng, nullptr);
    REQ(made2.made && made2.items.size() == 1);
    const auto& db = made2.items[0];
    REQ(db.code == "9cr");
    REQ(db.ethereal);
    const int base_dur = gd.rules.item_base.at("9cr").durability;
    std::cout << "durable code=" << db.code << " base_dur=" << base_dur << " max_dur=" << db.max_durability << " dur=" << db.durability << "\n";
    REQ(base_dur > 0);
    REQ(db.max_durability == base_dur / 2 + 1);
    REQ(db.durability == db.max_durability);

    // 3. Chance off-by-one: 50% across 2000 deterministic rolls.
    d2d::rules::CubeRecipe chance_rec;
    chance_rec.enabled = true; chance_rec.numinputs = 1;
    chance_rec.outputs[0].kind = d2d::rules::cube_out::kUseItem;
    d2d::rules::CubeMod cmod; cmod.mod.code = "str"; cmod.mod.min = 1; cmod.mod.max = 1; cmod.chance = 50;
    chance_rec.outputs[0].mods.push_back(cmod);
    d2d::rules::CubeMatch m3; m3.source[0] = 0; m3.ilvl[0] = 50;
    d2d::rules::Rng rng3{ 0x99887766u };
    int hits = 0;
    for (int i = 0; i < 2000; ++i) {
        auto r = d2d::rules::cube_make(gd.rules, chance_rec, m3, one, 50, true, 0, rng3, nullptr);
        if (!r.items.empty() && !r.items[0].props.empty()) ++hits;
    }
    std::cout << "chance=50 hits=" << hits << "/2000\n";
    REQ(hits > 920 && hits < 1080);

    return 0;
}
