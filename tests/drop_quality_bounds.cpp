// SPDX-License-Identifier: GPL-3.0-or-later
// LOOT-002: MF diminishing-return boundaries, class/uber ItemRatio row
// selection, made_quality unique/set fallbacks, and gold_amount edges
// for d2d::rules::roll_quality / made_quality / gold_amount
// (docs/research/re/drops.md: mf < -99 skips to superior; eff =
// FUN_00558610 with knees 250/500/600, undiminished below mf 11).
#include <drops.hpp>
#include <cstdio>
#include <stdexcept>
#include <string>

using namespace d2d::rules;

#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("drop_quality_bounds line ") + std::to_string(__LINE__)); } while (false)

// All rows base 1 / divisor 1: odds 128, so every `wins` check succeeds
// (rng(128) < 128 always) and superior always succeeds too.
static Tables always_win_tables() {
    Tables t;
    for (auto& row : t.quality_ratio)
        for (auto& r : row) r = QualityRatio{1, 1, 0};
    t.types["swor"].equiv[0] = "weap";
    t.item_info["swd"].type = "swor";
    t.item_base["swd"].level = 1;
    return t;
}

static void test_mf_floor() {
    auto t = always_win_tables();
    // Unique base 0: odds 0 wins outright at any mf inside the gate
    // (mf -99 gives eff 1, which would otherwise inflate odds), so only
    // the mf < -99 gate can keep the result out of 4..7.
    for (auto& row : t.quality_ratio) row[0] = QualityRatio{0, 1, 0};
    const std::array<int, 4> mod{};
    for (int mf : {-200, -101, -100}) {
        for (std::uint32_t seed = 1; seed <= 20; ++seed) {
            Rng rng{seed};
            const int q = roll_quality(t, "swd", 1, mod, rng, mf);
            CHECK(q >= 1 && q <= 3);  // superior / normal / low only, never 4..7
        }
    }
    // mf = -99 is inside the gate: unique row wins immediately.
    for (std::uint32_t seed = 1; seed <= 20; ++seed) {
        Rng rng{seed};
        CHECK(roll_quality(t, "swd", 1, mod, rng, -99) == 7);
    }
    // ilvl below the base's level (past < 0) must not divide by zero or
    // escape 1..7, at any MF boundary.
    for (int mf : {-100, -99, 0, 11, 250, 1000}) {
        Rng rng{42};
        const int q = roll_quality(t, "swd", 1, mod, rng, mf);
        CHECK(q >= 1 && q <= 7);
    }
    // Unknown code falls back to normal.
    Rng rng{1};
    CHECK(roll_quality(t, "nope", 99, mod, rng, 1000) == 2);
}

static void test_mf_diminishing() {
    // Unique row only: base 10 -> odds 1280 at mf 0 (P(win) = 10%).
    // mf 1000, knee 250: eff = 1000*250/1250 + 100 = 300, odds = 426
    // (P ~ 30%); mf 11: eff = 11*250/261 + 100 = 110, odds ~ 1163.
    // Diminishing must make mf 1000 strictly better than mf 0 on the
    // same seed sequence, and mf 11 only marginally better than mf 0.
    auto t = always_win_tables();
    for (auto& row : t.quality_ratio) for (auto& r : row) r = QualityRatio{1, 1, 0};
    for (auto& row : t.quality_ratio) row[0] = QualityRatio{10, 1, 0};
    const std::array<int, 4> mod{};
    auto count_unique = [&](int mf) {
        int n = 0;
        for (std::uint32_t seed = 1; seed <= 2000; ++seed) {
            Rng rng{seed};
            if (roll_quality(t, "swd", 1, mod, rng, mf) == 7) ++n;
        }
        return n;
    };
    const int at0 = count_unique(0), at11 = count_unique(11), at1000 = count_unique(1000);
    CHECK(at1000 > at0 + 100);        // diminished eff 300, not undiminished 1100
    CHECK(at11 <= at0 + 60);          // mf 11 barely differs from mf 0
    CHECK(at1000 <= 2000 && at0 >= 0);
    std::printf("mf unique counts: 0=%d 11=%d 1000=%d\n", at0, at11, at1000);
}

static void test_class_and_uber_rows() {
    auto t = always_win_tables();
    // Row 0 (non-class, non-uber): base 100 -> odds 12800, ~1% unique.
    // Row 1 (non-class, uber): base 1 -> always unique.
    // Row 2 (class, non-uber): base 1 -> always unique.
    for (auto& row : t.quality_ratio) for (auto& r : row) r = QualityRatio{1, 1, 0};
    for (auto& row : t.quality_ratio) row[0] = QualityRatio{100, 1, 0};
    t.quality_ratio[1][0] = QualityRatio{1, 1, 0};
    t.quality_ratio[2][0] = QualityRatio{1, 1, 0};
    const std::array<int, 4> mod{};
    // Plain non-class base: rarely unique.
    int plain_unique = 0;
    for (std::uint32_t seed = 1; seed <= 200; ++seed) {
        Rng rng{seed};
        if (roll_quality(t, "swd", 1, mod, rng, 0) == 7) ++plain_unique;
    }
    CHECK(plain_unique < 20);
    // Uber base (ubercode == code): row 1, always unique.
    t.item_base["swd"].ubercode = "swd";
    for (std::uint32_t seed = 1; seed <= 50; ++seed) {
        Rng rng{seed};
        CHECK(roll_quality(t, "swd", 1, mod, rng, 0) == 7);
    }
    // Class-specific type: row 2, always unique even for a normal base.
    t.item_base["swd"].ubercode.clear();
    t.types["swor"].cls = "ama";
    for (std::uint32_t seed = 1; seed <= 50; ++seed) {
        Rng rng{seed};
        CHECK(roll_quality(t, "swd", 1, mod, rng, 0) == 7);
    }
}

static void test_made_quality() {
    Tables t;
    t.types["swor"].equiv[0] = "weap";
    t.item_info["swd"].type = "swor";
    t.item_info["potion"].type = "potion";
    t.types["potion"].always_magic = true;
    t.item_info["key"].type = "key";
    t.types["key"].always_normal = true;
    t.item_info["shield"].type = "tors";
    t.types["tors"].can_rare = false;
    t.item_base["swd"]; t.item_base["potion"]; t.item_base["key"]; t.item_base["shield"];
    CHECK(made_quality(t, "swd", 7) == 7);        // unique preserved
    CHECK(made_quality(t, "swd", 5) == 5);        // set preserved
    CHECK(made_quality(t, "swd", 6) == 6);        // rare-capable type
    CHECK(made_quality(t, "shield", 6) == 4);     // rare -> magic when !can_rare
    CHECK(made_quality(t, "shield", 7) == 7);     // unique still preserved
    CHECK(made_quality(t, "potion", 2) == 4);     // always-magic floors at magic
    CHECK(made_quality(t, "potion", 7) == 7);     // ...but keeps unique
    CHECK(made_quality(t, "key", 7) == 2);        // always-normal
    t.item_base["potion"].quest = true;
    CHECK(made_quality(t, "potion", 4) == 7);     // always-magic quest base is unique
    t.item_base["swd"].only_unique = true;
    CHECK(made_quality(t, "swd", 4) == 7);        // only-unique base
    CHECK(made_quality(t, "unknown", 6) == 6);    // no info: asked quality passes through
    t.item_info["orphan"].type = "missing"; t.item_base["orphan"];
    CHECK(made_quality(t, "orphan", 6) == 2);     // no type: normal
}

static void test_gold_amount() {
    // ilvl floors at 1: gold = 1 + rng(5) in [1, 5].
    for (std::uint32_t seed = 1; seed <= 50; ++seed) {
        Rng rng{seed};
        const int g = gold_amount(0, 0, rng);
        CHECK(g >= 1 && g <= 5);
    }
    // mul scales by mul/256 on the same draw: mul 256 is identity.
    for (std::uint32_t seed = 1; seed <= 20; ++seed) {
        Rng a{seed}, b{seed};
        CHECK(gold_amount(0, 256, a) == gold_amount(0, 0, b));
        Rng c{seed};
        CHECK(gold_amount(3, 128, c) >= 1);  // halved, still at least 1
    }
    // Negative ilvl floors the same way.
    Rng rng{7};
    CHECK(gold_amount(-50, 0, rng) >= 1);
}

int main() {
    test_mf_floor();
    test_mf_diminishing();
    test_class_and_uber_rows();
    test_made_quality();
    test_gold_amount();
    std::printf("drop quality bounds OK\n");
    return 0;
}
