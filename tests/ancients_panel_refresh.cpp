// SPDX-License-Identifier: GPL-3.0-or-later
// Regression coverage for QUEST-001: defeating the Ancients (kRiteOfPassageQuest)
// and gaining a level must refresh character.panel, matching Fight::killed().
// Before the fix, World::act5_kill() cued kCursorLevelUp but left the panel
// stale (old level / defense / resists / maxima projections).
#include <gamedata_load.hpp>
#include <level_ids.hpp>
#include <quests.hpp>
#include <world.hpp>
#include <algorithm>
#include <cstdio>
#include <stdexcept>
#include <string>

using namespace d2d::game;
namespace rules = d2d::rules;

#define CHECK(cond) do { if (!(cond)) throw std::runtime_error(std::string("CHECK failed: ") + #cond); } while (0)

namespace {
void check_panel_equal(const PanelStats& got, const PanelStats& want) {
    CHECK(got.next == want.next);
    CHECK(got.defense == want.defense);
    CHECK(got.res == want.res);
    CHECK(got.res_cap == want.res_cap);
    CHECK(got.bonus == want.bonus);
    CHECK(got.max_percent == want.max_percent);
    CHECK(got.max_flat == want.max_flat);
    for (std::size_t i = 0; i < got.attack.size(); ++i) {
        CHECK(got.attack[i].skill == want.attack[i].skill);
        CHECK(got.attack[i].damage == want.attack[i].damage);
        CHECK(got.attack[i].min == want.attack[i].min);
        CHECK(got.attack[i].max == want.attack[i].max);
        CHECK(got.attack[i].damage_colour == want.attack[i].damage_colour);
        CHECK(got.attack[i].attack_rating == want.attack[i].attack_rating);
        CHECK(got.attack[i].ar_colour == want.attack[i].ar_colour);
        CHECK(got.attack[i].dual == want.attack[i].dual);
        CHECK(got.attack[i].per_second == want.attack[i].per_second);
        CHECK(got.attack[i].off_min == want.attack[i].off_min);
        CHECK(got.attack[i].off_max == want.attack[i].off_max);
        CHECK(got.attack[i].off_rating == want.attack[i].off_rating);
    }
}
} // namespace

int main(int argc, char** argv) try {
    if (argc != 2) throw std::runtime_error("usage: d2-ancients-panel-refresh-test <game-data-dir>");
    auto gd = load_game_data(argv[1], {}, 3);
    CHECK(gd.has_value());
    CHECK(gd->exp_next.size() > 21);

    World w(&*gd, -1, -1);
    w.character.header.cls = 0;
    w.character.header.status = 0x20; // Expansion
    w.character.header.name = "AncientsPanelTest";
    w.character.stats.values[d2d::d2s::kLevel] = 20;
    // One XP short of level 21, so the Ancients reward (clamped to the
    // level gap, at least 1) necessarily levels the hero up.
    w.character.stats.values[d2d::d2s::kExp] = gd->exp_next[20] - 1;
    w.character.stats.values[d2d::d2s::kMaxLife] = 500 << 8;
    w.character.stats.values[d2d::d2s::kLife] = 500 << 8;
    w.character.stats.values[d2d::d2s::kMaxMana] = 200 << 8;
    w.character.stats.values[d2d::d2s::kMana] = 200 << 8;
    w.new_game();

    const Level* summit = gd->level(rules::level_ids::kArreatSummit);
    CHECK(summit != nullptr);
    w.arrive(summit, 9.7f, 15.7f, "summit");
    w.character.panel = panel_stats(*gd, w.character.header, w.character.items, w.character.stats);
    const auto baseline = w.character.panel;
    CHECK(baseline.next == gd->exp_next[20]);

    const auto altar = std::ranges::find(summit->npcs, rules::operate_fn::kAncientsAltar, &Npc::operate_fn);
    CHECK(altar != summit->npcs.end());
    w.start_ancients(int(altar - summit->npcs.begin()), 1000);
    CHECK(w.ancients_alive == 7);

    for (std::size_t i = 0; i < w.ancient_ids.size(); ++i) {
        CHECK(w.ancient_ids[i] >= 0);
        Fight::Kill kill{};
        kill.id = w.ancient_ids[i];
        w.act5_kill(kill, 1100 + std::uint32_t(i));
    }
    CHECK(w.ancients_alive == 0);
    CHECK(w.character.stats.get(d2d::d2s::kLevel) == 21);
    CHECK(rules::quest::bit(w.quests(), rules::kRiteOfPassageQuest, 0));
    CHECK(rules::quest::bit(w.quests(), rules::kRiteOfPassageQuest, 13));

    const auto fresh = panel_stats(*gd, w.character.header, w.character.items, w.character.stats);
    CHECK(fresh.next == gd->exp_next[21]);
    CHECK(fresh.next != baseline.next);
    check_panel_equal(w.character.panel, fresh);
    std::puts("PASS: Ancients level-up refreshes character.panel (level 20 -> 21)");
    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL: %s\n", e.what());
    return 1;
}
