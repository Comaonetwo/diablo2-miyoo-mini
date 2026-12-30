// SPDX-License-Identifier: GPL-3.0-or-later
// Regression test for cube_match()/cube_recipe() expansion (version >= 100)
// and difficulty (min_diff, op 28 quest-item origin) gating, LoD 1.14d.
// Synthetic tables pin the exact boundaries; a real-MPQ audit (argv[1])
// only checks the loaded data actually contains such rows.
#include <cube.hpp>
#include <gamedata_load.hpp>
#include <cstdio>
#include <stdexcept>
#include <vector>
using namespace d2d::d2s;
namespace rule = d2d::rules;
#define CHECK(x) do { if (!(x)) throw std::runtime_error("cube_match_flags line " + std::to_string(__LINE__)); } while (false)

static rule::CubeRecipe simple_recipe() {
    rule::CubeRecipe recipe;
    recipe.enabled = true;
    recipe.numinputs = 1;
    recipe.inputs[0] = {rule::cube_in::kItem, "cap", 0, 0, 1};
    return recipe;
}

int main(int argc, char** argv) try {
    rule::Tables t;
    // cap -> xap (classic, version 0) -> yap (expansion-only, version 100).
    t.item_base["cap"].normcode = "cap"; t.item_base["cap"].ubercode = "xap"; t.item_base["cap"].ultracode = "yap";
    t.item_base["xap"].normcode = "cap"; t.item_base["xap"].ubercode = "xap"; t.item_base["xap"].ultracode = "yap";
    t.item_base["yap"].normcode = "cap"; t.item_base["yap"].ubercode = "xap"; t.item_base["yap"].ultracode = "yap";
    t.item_base["yap"].version = 100;
    t.item_base["cap"].quest_diff = true;

    Item cap; cap.code = "cap"; cap.ilvl = 10;
    std::vector<const Item*> cube{&cap};

    // --- cube_recipe(): expansion gate on recipe.version ---
    {
        auto recipes = std::vector{simple_recipe()};
        recipes[0].version = 100;
        rule::CubeMatch match;
        CHECK(rule::cube_recipe(t, recipes, cube, 0, false, 0, match) == -1);  // classic: rejected
        CHECK(rule::cube_recipe(t, recipes, cube, 0, true, 0, match) == 0);    // expansion: accepted
        recipes[0].version = 99;
        CHECK(rule::cube_recipe(t, recipes, cube, 0, false, 0, match) == 0);   // classic row passes both
        CHECK(rule::cube_recipe(t, recipes, cube, 0, true, 0, match) == 0);
    }
    // --- cube_recipe(): difficulty gate on recipe.min_diff (0 Normal, 1 NM, 2 Hell) ---
    {
        auto recipes = std::vector{simple_recipe()};
        recipes[0].min_diff = 1;
        rule::CubeMatch match;
        CHECK(rule::cube_recipe(t, recipes, cube, 0, true, 0, match) == -1);
        CHECK(rule::cube_recipe(t, recipes, cube, 1, true, 0, match) == 0);
        CHECK(rule::cube_recipe(t, recipes, cube, 2, true, 0, match) == 0);
        recipes[0].min_diff = 2;
        CHECK(rule::cube_recipe(t, recipes, cube, 1, true, 0, match) == -1);
        CHECK(rule::cube_recipe(t, recipes, cube, 2, true, 0, match) == 0);
        recipes[0].min_diff = 0;
        CHECK(rule::cube_recipe(t, recipes, cube, 0, false, 0, match) == 0);
    }
    // --- cube_recipe(): enabled / ladder / numinputs / class gates ---
    {
        auto recipes = std::vector{simple_recipe()};
        rule::CubeMatch match;
        recipes[0].enabled = false; CHECK(rule::cube_recipe(t, recipes, cube, 0, true, 0, match) == -1);
        recipes[0].enabled = true; recipes[0].ladder = true; CHECK(rule::cube_recipe(t, recipes, cube, 0, true, 0, match) == -1);
        recipes[0].ladder = false; recipes[0].numinputs = 2; CHECK(rule::cube_recipe(t, recipes, cube, 0, true, 0, match) == -1);
        recipes[0].numinputs = 1; recipes[0].cls = 1; CHECK(rule::cube_recipe(t, recipes, cube, 0, true, 0, match) == -1);
        CHECK(rule::cube_recipe(t, recipes, cube, 0, true, 1, match) == 0);
        CHECK(rule::cube_recipe(t, recipes, {}, 0, true, 0, match) == -1);  // empty cube
    }
    // --- cube_recipe(): first passing row wins; blocked rows are skipped ---
    {
        std::vector<rule::CubeRecipe> recipes{simple_recipe(), simple_recipe()};
        recipes[0].min_diff = 2;
        rule::CubeMatch match;
        CHECK(rule::cube_recipe(t, recipes, cube, 1, true, 0, match) == 1);
        CHECK(rule::cube_recipe(t, recipes, cube, 2, true, 0, match) == 0);
    }
    // --- cube_match(): op 28 quest items require origin difficulty >= current ---
    {
        auto recipe = simple_recipe(); recipe.op = 28;
        for (int origin = 0; origin <= 2; ++origin) {
            Item quest = cap; quest.props = {{kQuestItemDifficulty, 0, origin}};
            std::vector<const Item*> q{&quest};
            for (int diff = 0; diff <= 2; ++diff)
                CHECK(bool(rule::cube_match(t, recipe, q, diff, true)) == (origin >= diff));
        }
        // No origin prop defaults to 0 (Normal): rejected on NM/Hell, accepted on Normal.
        CHECK(rule::cube_match(t, recipe, cube, 0, true).has_value());
        CHECK(!rule::cube_match(t, recipe, cube, 1, true).has_value());
        CHECK(!rule::cube_match(t, recipe, cube, 2, true).has_value());
    }
    // --- cube_match(): expansion-only upgrade tier in a UseType output ---
    {
        auto recipe = simple_recipe();
        recipe.outputs[0].kind = rule::cube_out::kUseType;
        recipe.outputs[0].flags = rule::cube_out::kElite;  // target: ultracode "yap" (version 100)
        auto classic = rule::cube_match(t, recipe, cube, 0, false);
        CHECK(classic && classic->base[0] == "cap");       // classic game: stays on the input base
        auto expansion = rule::cube_match(t, recipe, cube, 0, true);
        CHECK(expansion && expansion->base[0] == "yap");   // expansion game: upgrades
        recipe.outputs[0].flags = rule::cube_out::kExceptional;  // target: ubercode "xap" (classic)
        CHECK(rule::cube_match(t, recipe, cube, 0, false)->base[0] == "xap");
        CHECK(rule::cube_match(t, recipe, cube, 0, true)->base[0] == "xap");
    }
    std::puts("PASS synthetic: expansion version gate, min_diff gate, enabled/ladder/numinputs/class gates, op28 quest origin, UseType expansion tier");
    if (argc > 1) {
        auto data = d2d::game::load_game_data(argv[1], std::filesystem::path(argv[1]) / "LODPatch_114d.exe", 3, false);
        CHECK(data);
        bool has_expansion_row = false, has_nm_row = false, has_hell_row = false;
        for (const auto& recipe : data->cube_recipes) {
            CHECK(recipe.min_diff >= 0 && recipe.min_diff <= 2);
            if (!recipe.enabled || recipe.ladder) continue;
            has_expansion_row |= recipe.version >= 100;
            has_nm_row |= recipe.min_diff == 1;
            has_hell_row |= recipe.min_diff == 2;
        }
        // Real cubemain.txt has expansion-only rows but no enabled, non-ladder
        // rows with min_diff 1/2: difficulty gating is pinned synthetically above.
        std::printf("AUDIT cube rows=%zu expansion_only=%d nightmare=%d hell=%d\n", data->cube_recipes.size(), int(has_expansion_row), int(has_nm_row), int(has_hell_row));
        CHECK(has_expansion_row);
        std::printf("PASS real 1.14d data: expansion-only cube rows present and min_diff in [0,2] (%zu recipes)\n", data->cube_recipes.size());
    }
    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL: %s\n", e.what());
    return 1;
}
