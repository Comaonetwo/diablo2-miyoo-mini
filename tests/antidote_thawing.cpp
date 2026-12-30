// SPDX-License-Identifier: GPL-3.0-or-later
#include <gamedata_load.hpp>
#include <world.hpp>

#include <cstdio>
#include <cstdlib>
#include <stdexcept>
#include <string>

using namespace d2d::game;
using namespace d2d::d2s;

#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("antidote_thawing line ") + std::to_string(__LINE__) + ": " #x); } while (0)

int main(int argc, char** argv) try {
    if (argc < 2) return 1;
    setenv("D2D_SERIAL_LOADING", "1", 1);
    auto data = load_game_data(argv[1], std::filesystem::path(argv[1]) / "LODPatch_114d.exe", 3, false);
    CHECK(data);
    auto& d = *data;

    // Locate the antidote / thawing rows from real MPQ data, never by invented codes.
    std::string antidote, thawing;
    for (const auto& [code, potion] : d.rules.potions) {
        if (potion.antidote) antidote = code;
        if (potion.thawing) thawing = code;
    }
    CHECK(!antidote.empty() && !thawing.empty());
    CHECK(d.rules.potions.at(antidote).ticks == 750);
    CHECK(d.rules.potions.at(thawing).ticks == 750);
    printf("potions: antidote=%s thawing=%s ticks=750 (30s)\n", antidote.c_str(), thawing.c_str());

    Level area;
    area.id = 2;
    area.ds1 = d2d::ds1::Map(48, 48, 0, 1);
    area.walk.assign(240 * 240, 0);
    World w(&d, -1, -1);
    w.character.character_class = kBarbarian;
    auto& s = w.character.stats.values;
    s[kLevel] = 1;
    s[kLife] = s[kMaxLife] = 256000;
    w.arrive(&area, 20.f, 20.f, "antidote-thawing");

    constexpr std::uint32_t now = 1000;
    // Poisoned and chilled before drinking.
    w.fight.regen.push_back(Fight::Regen{0.0, 0.0, now + 60000, true});
    w.fight.chilled = now + 60000;
    w.fight.update_fighters(now);
    CHECK(w.character.panel.res[1] == 0 && w.character.panel.res[3] == 0);
    CHECK(w.character.panel.res_cap[1] == 75 && w.character.panel.res_cap[3] == 75);

    // Two of each back-to-back: duration stacks to 60s, bonus does not.
    w.fight.potion(antidote, now);
    w.fight.potion(antidote, now);
    w.fight.potion(thawing, now);
    w.fight.potion(thawing, now);
    CHECK(w.fight.antidote_until == now + 2u * 750u * 40u);
    CHECK(w.fight.thawing_until == now + 2u * 750u * 40u);
    CHECK(w.fight.regen.empty());          // poison cleared immediately
    CHECK(w.fight.chilled == 0);           // chill cleared immediately

    w.fight.update_fighters(now);
    CHECK(w.character.panel.res[1] == 50 && w.character.panel.res[3] == 50);
    CHECK(w.character.panel.res_cap[1] == 85 && w.character.panel.res_cap[3] == 85);

    // Still active at +30s (first dose's expiry).
    w.fight.update_fighters(now + 30000);
    CHECK(w.character.panel.res[1] == 50 && w.character.panel.res[3] == 50);
    CHECK(w.character.panel.res_cap[1] == 85 && w.character.panel.res_cap[3] == 85);

    // Expired at +60s: clean return to baseline.
    w.fight.update_fighters(now + 60000);
    CHECK(w.character.panel.res[1] == 0 && w.character.panel.res[3] == 0);
    CHECK(w.character.panel.res_cap[1] == 75 && w.character.panel.res_cap[3] == 75);

    // Single dose: active just before 750 ticks, expired at exactly 750 ticks.
    w.fight.potion(antidote, 200000);
    CHECK(w.fight.antidote_until == 200000 + 750u * 40u);
    w.fight.update_fighters(200000 + 750u * 40u - 1);
    CHECK(w.character.panel.res[3] == 50);
    w.fight.update_fighters(200000 + 750u * 40u);
    CHECK(w.character.panel.res[3] == 0);

    puts("PASS antidote/thawing: poison+chill cleared, 30s+30s stacking, +50 res / +10 cap (85), clean expiry");
    return 0;
} catch (const std::exception& e) {
    fprintf(stderr, "FAIL: %s\n", e.what());
    return 1;
}
