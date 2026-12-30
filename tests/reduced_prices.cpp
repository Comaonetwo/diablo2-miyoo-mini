// SPDX-License-Identifier: GPL-3.0-or-later
#include <world.hpp>
#include <cstdio>
#include <stdexcept>
using namespace d2d::d2s; namespace rule = d2d::rules;
#define CHECK(x) do{if(!(x))throw std::runtime_error("reduced prices line "+std::to_string(__LINE__));}while(false)

int main() try {
    // Direct: discount capped at 99%, negative/over-100% discounts behave
    // as the cap, negative discounts give no discount, non-zero prices
    // never fall below 1, and a zero/negative base stays 0.
    CHECK(rule::price_reduced(10000, 0) == 10000);
    CHECK(rule::price_reduced(10000, 15) == 8500);
    CHECK(rule::price_reduced(10000, 30) == 7000);
    CHECK(rule::price_reduced(10000, 100) == 100);
    CHECK(rule::price_reduced(10000, 150) == 100);
    CHECK(rule::price_reduced(10000, -10) == 10000);
    CHECK(rule::price_reduced(1, 99) == 1);
    CHECK(rule::price_reduced(0, 30) == 0);
    CHECK(rule::price_reduced(-5, 30) == 0);
    for (int reduced : {0, 15, 30, 100, 150, -10})
        CHECK(rule::price_reduced(10000, reduced) >= 1);

    rule::Tables t;
    // Gamble: rings use gamble_cost directly.
    t.item_base["rin"].gamble_cost = 10000;
    t.item_base["amu"].gamble_cost = 10000;
    CHECK(rule::gamble_price(t, "rin", 10, 0) == 10000);
    CHECK(rule::gamble_price(t, "rin", 10, 15) == 8500);
    CHECK(rule::gamble_price(t, "rin", 10, 30) == 7000);
    CHECK(rule::gamble_price(t, "rin", 10, 100) == 100);
    CHECK(rule::gamble_price(t, "rin", 10, 150) == 100);
    CHECK(rule::gamble_price(t, "rin", 10, -10) == 10000);
    CHECK(rule::gamble_price(t, "amu", 10, 30) == 7000);
    CHECK(rule::gamble_price(t, "nope", 10, 30) == 0);
    t.item_base["rin"].gamble_cost = 0;
    CHECK(rule::gamble_price(t, "rin", 10, 30) == 0);

    // Repair: damaged armor, base repair 150 at reduced 0.
    t.item_base["arm"].cost = 1000; t.item_base["arm"].minac = 2; t.item_base["arm"].maxac = 10;
    t.item_base["gem"].cost = 200; t.item_info["arm"].kind = 1;
    Item armor; armor.code = "arm"; armor.quality = 2; armor.identified = true;
    armor.defense = 5; armor.max_durability = 20; armor.durability = 10;
    Item gem; gem.code = "gem"; gem.quality = 2; gem.identified = true; armor.socketed_items = {gem};
    Header h; t.npc_prices["vendor"].rep = 512;  // repair at half the buy base
    CHECK(rule::repair_cost(t, armor, "vendor", h, 0) == 150);
    CHECK(rule::repair_cost(t, armor, "vendor", h, 15) == 128);  // 150 - 150*15/100
    CHECK(rule::repair_cost(t, armor, "vendor", h, 30) == 105);
    CHECK(rule::repair_cost(t, armor, "vendor", h, 100) == 2);   // capped at 99%
    CHECK(rule::repair_cost(t, armor, "vendor", h, 150) == 2);
    CHECK(rule::repair_cost(t, armor, "vendor", h, -10) == 150);
    for (int reduced : {0, 15, 30, 100, 150, -10})
        CHECK(rule::repair_cost(t, armor, "vendor", h, reduced) >= 1);
    armor.durability = 20;  // nothing to repair: still 0
    CHECK(rule::repair_cost(t, armor, "vendor", h, 30) == 0);
    std::puts("PASS reduced prices: stat 87 capped at 99%, >=1 for non-zero bases, 0 base stays 0, exact 85%/70% at 15/30");
    return 0;
} catch (const std::exception& e) { std::fprintf(stderr, "FAIL: %s\n", e.what()); return 1; }
