// SPDX-License-Identifier: GPL-3.0-or-later
#include <gamedata_load.hpp>
#include <world.hpp>
#include <combat.hpp>

#include <cstdio>
#include <stdexcept>
#include <string>

using namespace d2d::game;
using namespace d2d::d2s;
namespace rules = d2d::rules;

#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("merc_conditions line ") + std::to_string(__LINE__) + ": " #x); } while (0)

static Item worn_armor(const std::string& code, std::vector<ItemProp> props) {
    Item it;
    it.code = code;
    it.location = item_location::kEquipped;
    it.slot = body_location::kTorso;
    it.identified = true;
    it.durability = it.max_durability = 20;
    it.props = std::move(props);
    return it;
}

int main(int argc, char** argv) try {
    if (argc < 2) return 1;
    setenv("D2D_SERIAL_LOADING", "1", 1);
    auto data = load_game_data(argv[1], std::filesystem::path(argv[1]) / "LODPatch_114d.exe", 3, false);
    CHECK(data);
    auto& d = *data;

    World w(&d, -1, -1);
    auto& f = w.fight;
    auto& c = w.character;
    c.expansion = true;
    c.header.status |= 0x20; // expansion flag read by header.expansion()
    c.header.difficulty = { 0x80, 0, 0 }; // Normal (penalty 0)
    w.merc.emplace();
    w.merc->hit_points = 1000;
    w.merc->mode = "NU";
    f.merc_st.level = 50;
    f.merc_st.life = 1000;
    f.merc_st.resist = 0;

    // 1. Plain merc: chill/freeze active, plr 0.
    c.merc_items.clear();
    const auto base = f.merc_fighter();
    CHECK(!base.cannot_freeze && !base.half_freeze && base.plr == 0);
    CHECK(rules::chill_length(base, 100) == 100);
    std::puts("PASS 1: baseline merc has no CBF/HFD/PLR and takes full 100-tick chill");

    // 2. Half Freeze Duration halves chill length.
    c.merc_items = { worn_armor("ltp", { { kHalfFreezeDuration, 0, 1 } }) };
    const auto hfd = f.merc_fighter();
    CHECK(hfd.half_freeze && !hfd.cannot_freeze && rules::chill_length(hfd, 100) == 50);
    std::puts("PASS 2: Half Freeze Duration halves merc chill length (100 -> 50)");

    // 3. Cannot Be Frozen zeroes chill length (e.g. Duriel's Shell / Gladiator's Bane / Kira's).
    c.merc_items = { worn_armor("ltp", { { kCannotBeFrozen, 0, 1 } }) };
    const auto cbf = f.merc_fighter();
    CHECK(cbf.cannot_freeze && rules::chill_length(cbf, 100) == 0);
    std::puts("PASS 3: Cannot Be Frozen zeroes merc chill length");

    // 4. Poison Length Reduction applies (capped at 75) and respects Hell -100 penalty.
    c.merc_items = { worn_armor("ltp", { { kPoisonLengthReduction, 0, 90 } }) };
    const auto plr_norm = f.merc_fighter();
    CHECK(plr_norm.plr == 75);
    c.header.difficulty = { 0, 0, 0x80 }; // Hell (penalty -100)
    const auto plr_hell = f.merc_fighter();
    CHECK(plr_hell.plr == -10);
    std::puts("PASS 4: Poison Length Reduction clamps at 75 (Normal) and applies -100 penalty (Hell -> -10)");

    // 5. Hireling stun caps at 13 frames (520 ms), not 250 frames (10,000 ms).
    c.header.difficulty = { 0x80, 0, 0 };
    Foe stun_hit;
    stun_hit.stun_ticks = 200;
    f.merc_conditions(stun_hit, 1000, 0.04f);
    CHECK(w.merc->stun_until == 1000 + 13 * 40);
    // Shorter stun keeps its actual length.
    stun_hit.stun_ticks = 5;
    f.merc_conditions(stun_hit, 2000, 0.04f);
    CHECK(w.merc->stun_until == 2000 + 5 * 40);
    std::puts("PASS 5: Merc stun caps at 13 frames (520 ms) while preserving shorter stuns");
    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL: %s\n", e.what());
    return 1;
}
