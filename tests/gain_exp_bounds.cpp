// SPDX-License-Identifier: GPL-3.0-or-later
#include <combat.hpp>

#include <cstdio>
#include <stdexcept>
#include <string>
#include <vector>

using namespace d2d::rules;
using namespace d2d::d2s;

#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("gain_exp_bounds line ") + std::to_string(__LINE__) + ": " #x); } while (0)

// Synthetic thresholds: exp_next[lvl] = lvl * 10000 (XP needed to leave lvl).
static std::vector<std::int64_t> thresholds() {
    std::vector<std::int64_t> t(100, 0);
    for (std::size_t i = 1; i < t.size(); ++i) t[i] = std::int64_t(i) * 10000;
    return t;
}

static ClassGains gains() {  // quarter points per level
    ClassGains g;
    g.life_per_level = 10;
    g.stamina_per_level = 8;
    g.mana_per_level = 6;
    g.stat_per_level = 5;
    return g;
}

static Stats make_stats(int level, std::int64_t exp, std::int64_t life, std::int64_t max_life,
                        std::int64_t mana, std::int64_t max_mana,
                        std::int64_t stamina, std::int64_t max_stamina) {
    Stats s;
    s.values[kLevel] = level;
    s.values[kExp] = exp;
    s.values[kLife] = life;
    s.values[kMaxLife] = max_life;
    s.values[kMana] = mana;
    s.values[kMaxMana] = max_mana;
    s.values[kStamina] = stamina;
    s.values[kMaxStamina] = max_stamina;
    return s;
}

int main() try {
    const auto t = thresholds();
    const auto g = gains();

    // (1) Level 1 + 100,000 XP: multi-level jump to level 11 (10 levels).
    {
        auto s = make_stats(1, 0, 1280, 2560, 1280, 2560, 1280, 2560);
        CHECK(gain_exp(s, 100000, t, g) == 10);
        CHECK(s.values[kLevel] == 11);
        CHECK(s.values[kExp] == 100000);
        CHECK(s.values[kStatPts] == 50);
        CHECK(s.values[kSkillPts] == 10);
        CHECK(s.values[kMaxLife] == 2560 + 10 * 10 * 64);    // 8960
        CHECK(s.values[kMaxMana] == 2560 + 10 * 6 * 64);     // 6400
        CHECK(s.values[kMaxStamina] == 2560 + 10 * 8 * 64);  // 7680
        CHECK(s.values[kLife] == s.values[kMaxLife]);
        CHECK(s.values[kMana] == s.values[kMaxMana]);
        CHECK(s.values[kStamina] == s.values[kMaxStamina]);
        std::puts("PASS 1: level 1 + 100000 XP -> level 11, exact gains, full refill");
    }

    // (2) Level 98 + huge XP: stops strictly at 99, one level only.
    {
        auto s = make_stats(98, 0, 1280, 2560, 1280, 2560, 1280, 2560);
        CHECK(gain_exp(s, 10000000, t, g) == 1);
        CHECK(s.values[kLevel] == 99);
        CHECK(s.values[kStatPts] == 5);
        CHECK(s.values[kSkillPts] == 1);
        CHECK(s.values[kMaxLife] == 2560 + 10 * 64);
        CHECK(s.values[kLife] == s.values[kMaxLife]);
        CHECK(s.values[kMana] == s.values[kMaxMana]);
        CHECK(s.values[kStamina] == s.values[kMaxStamina]);
        std::puts("PASS 2: level 98 + huge XP stops at 99");
    }

    // (2b) Already 99: no levels, no points, no refill.
    {
        auto s = make_stats(99, 0, 1280, 2560, 1280, 2560, 1280, 2560);
        CHECK(gain_exp(s, 10000000, t, g) == 0);
        CHECK(s.values[kLevel] == 99);
        CHECK(s.values[kStatPts] == 0);
        CHECK(s.values[kLife] == 1280);
        CHECK(s.values[kMana] == 1280);
        std::puts("PASS 2b: level 99 gains nothing");
    }

    // (3) Dead hero (kLife == 0) leveling up: life stays 0, max grows,
    // mana/stamina refill, points granted.
    {
        auto s = make_stats(1, 0, 0, 2560, 1280, 2560, 1280, 2560);
        CHECK(gain_exp(s, 10000, t, g) == 1);
        CHECK(s.values[kLevel] == 2);
        CHECK(s.values[kStatPts] == 5);
        CHECK(s.values[kSkillPts] == 1);
        CHECK(s.values[kMaxLife] == 2560 + 10 * 64);
        CHECK(s.values[kLife] == 0);
        CHECK(s.values[kMana] == s.values[kMaxMana]);
        CHECK(s.values[kStamina] == s.values[kMaxStamina]);
        std::puts("PASS 3: dead hero stays at 0 life, mana/stamina refill");
    }

    // (4) XP below threshold: nothing changes except exp.
    {
        auto s = make_stats(1, 0, 1280, 2560, 1280, 2560, 1280, 2560);
        CHECK(gain_exp(s, 9999, t, g) == 0);
        CHECK(s.values[kLevel] == 1);
        CHECK(s.values[kLife] == 1280);
        CHECK(s.values[kMaxLife] == 2560);
        std::puts("PASS 4: below threshold no level / no refill");
    }
    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL: %s\n", e.what());
    return 1;
}
