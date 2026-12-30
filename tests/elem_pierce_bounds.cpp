// SPDX-License-Identifier: GPL-3.0-or-later
// Elemental pierce bounds (stats 333-336): pierce lowers a non-immune
// resistance, floored at -100, and never breaks an immunity (res >= 100).
// Sweeps Fire / Lightning / Cold / Poison over res {-50, 0, 50, 99, 100,
// 110} x pierce {0, 30, 150} through missile_blow(). Mastery scaling
// (stats 329-332) is already covered by d2-skill-rules-test.
#include <combat.hpp>

#include <array>
#include <cassert>

using namespace d2d::rules;

namespace {

// Effective resistance after pierce: immunity (>= 100) untouched,
// otherwise res - pierce floored at -100.
int effective_res(int res, int pierce) {
    return res >= 100 ? res : std::max(res - pierce, -100);
}

void check_element(int etype, int res, int pierce) {
    Target target;
    target.res.fill(res);
    std::array<int, 4> pierce_by_element{};
    pierce_by_element[std::size_t(etype)] = pierce;

    MissileDamage damage;
    damage.etype = etype;
    if (etype == 3) {  // Poison: 256 base over 256 ticks.
        damage.elo = damage.ehi = 256;
        damage.elen = 256;
    } else {           // Fire / Lightning / Cold: fixed 100 (256ths).
        damage.elo = damage.ehi = 100 << 8;
        damage.elen = etype == 2 ? 10 : 0;  // Cold chill length.
    }
    Rng rng(1);
    const Blow blow = missile_blow(damage, target, pierce_by_element, rng);
    const int eff = effective_res(res, pierce);
    const auto expected = [&](int base) { return eff >= 100 ? 0 : base * (100 - eff) / 100; };
    if (etype == 3) {
        assert(blow.poison == expected(256));
        assert(blow.damage == 0);
    } else {
        assert(blow.damage == expected(100));
        if (etype == 2) assert(blow.chill_ticks == expected(10));
    }
}

}  // namespace

int main() {
    for (int etype = 0; etype < 4; ++etype)
        for (int res : {-50, 0, 50, 99, 100, 110})
            for (int pierce : {0, 30, 150}) check_element(etype, res, pierce);

    // The named LoD 1.14d boundary cases, explicitly:
    // res=99, pierce=30 -> 69 (damage 31); res=0, pierce=150 -> -100
    // (damage 200); res=100/110 stay immune (damage 0).
    {
        Target target;
        target.res.fill(99);
        MissileDamage damage{ .etype = 0, .elo = 100 << 8, .ehi = 100 << 8 };
        Rng rng(1);
        assert(missile_blow(damage, target, {30, 0, 0, 0}, rng).damage == 31);
    }
    // Boss / player-like flags do not change pierce handling.
    {
        Target target;
        target.res.fill(99);
        target.boss = true;
        target.player_like = true;
        MissileDamage damage{ .etype = 0, .elo = 100 << 8, .ehi = 100 << 8 };
        Rng rng(1);
        assert(missile_blow(damage, target, {30, 0, 0, 0}, rng).damage == 31);
    }
    // Magic (etype 4) has no pierce stat: resistance is used as-is.
    {
        Target target;
        target.res.fill(50);
        MissileDamage damage{ .etype = 4, .elo = 100 << 8, .ehi = 100 << 8 };
        Rng rng(1);
        assert(missile_blow(damage, target, {150, 150, 150, 150}, rng).damage == 50);
    }
    return 0;
}
