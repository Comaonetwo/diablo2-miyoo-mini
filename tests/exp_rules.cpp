// SPDX-License-Identifier: GPL-3.0-or-later
#include <combat.hpp>

#include <cstdio>
#include <stdexcept>
#include <string>

using namespace d2d::rules;

#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("exp_rules line ") + std::to_string(__LINE__) + ": " #x); } while (0)

int main() try {
    // clvl < 25, mlvl within [-5, +5]: full XP.
    CHECK(kill_exp(256, 10, 5) == 256);
    CHECK(kill_exp(256, 10, 10) == 256);
    CHECK(kill_exp(256, 10, 15) == 256);

    // clvl < 25, mlvl > clvl + 5: exact X/256 brackets {225, 174, 92, 38, 5}.
    CHECK(kill_exp(256, 10, 16) == 225);
    CHECK(kill_exp(256, 10, 17) == 174);
    CHECK(kill_exp(256, 10, 18) == 92);
    CHECK(kill_exp(256, 10, 19) == 38);
    CHECK(kill_exp(256, 10, 20) == 5);
    CHECK(kill_exp(256, 10, 50) == 5);
    std::puts("PASS 1: clvl < 25 higher-mlvl X/256 brackets");

    // clvl > mlvl + 5: exact X/256 brackets {207, 159, 110, 61, 13}.
    CHECK(kill_exp(256, 20, 14) == 207);
    CHECK(kill_exp(256, 20, 13) == 159);
    CHECK(kill_exp(256, 20, 12) == 110);
    CHECK(kill_exp(256, 20, 11) == 61);
    CHECK(kill_exp(256, 20, 10) == 13);
    CHECK(kill_exp(256, 50, 10) == 13);
    std::puts("PASS 2: lower-mlvl X/256 brackets (clvl < 25 and clvl >= 25)");

    // clvl >= 25, mlvl > clvl: clvl / mlvl starting at +1 (not +6!).
    CHECK(kill_exp(1000, 25, 25) == 1000);
    CHECK(kill_exp(1000, 25, 26) == 961);   // 1000 * 25 / 26
    CHECK(kill_exp(1000, 25, 50) == 500);   // 1000 * 25 / 50
    CHECK(kill_exp(1000, 70, 85) == 823);   // 1000 * 70 / 85
    CHECK(kill_exp(2000000, 40, 80) == 1000000); // > 1,048,576 safe in 64-bit
    std::puts("PASS 3: clvl >= 25 mlvl > clvl uses clvl/mlvl starting at +1 (64-bit safe)");

    // Zero XP stays zero.
    CHECK(kill_exp(0, 1, 10) == 0);
    CHECK(kill_exp(0, 80, 1) == 0);
    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL: %s\n", e.what());
    return 1;
}
