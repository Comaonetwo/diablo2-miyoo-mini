// SPDX-License-Identifier: GPL-3.0-or-later
#include <rules.hpp>
#include <cstdio>
#include <stdexcept>
using namespace d2d::d2s;
namespace rule = d2d::rules;
#define CHECK(x) do{if(!(x))throw std::runtime_error("replenish-quantity line "+std::to_string(__LINE__)+": " #x);}while(0)

static rule::Tables tables() {
    rule::Tables t;
    t.item_base["jav"].stackable = true;
    t.item_base["jav"].max_stack = 80;
    t.item_info["jav"].kind = 2;
    t.item_info["jav"].type = "thro";
    t.types["thro"].throwable = true;
    t.types["thro"].repairable = true;
    return t;
}
static Item jav(int id, int quantity) {
    Item i; i.id = id; i.code = "jav"; i.quantity = quantity;
    return i;
}
int main() try {
    auto t = tables();
    // Pure stat 253: first tick (2500/100+1)*40 ms, then max(...,125)*40 ms,
    // +1 per tick, capped by total_max_stack (80 base + 60 via stat 254).
    rule::ItemRecovery recovery;
    auto step = [&](rule::ItemRecovery& r, Item& item, std::uint32_t now) {
        r.begin(); const bool fired = r.update(t, item, now); r.end(); return fired;
    };
    Item stack = jav(1, 0);
    stack.props = {{253, 0, 100}, {254, 0, 60}};
    CHECK(rule::total_max_stack(t, stack) == 140);
    CHECK(!step(recovery, stack, 0) && stack.quantity == 0);
    CHECK(!step(recovery, stack, 1039) && stack.quantity == 0);
    CHECK(step(recovery, stack, 1040) && stack.quantity == 1);
    CHECK(!step(recovery, stack, 6039) && stack.quantity == 1);
    CHECK(step(recovery, stack, 6040) && stack.quantity == 2);
    // No catch-up burst on a long gap, and never above the cap.
    CHECK(step(recovery, stack, 100000) && stack.quantity == 3);
    stack.quantity = 139;
    CHECK(step(recovery, stack, 105000) && stack.quantity == 140);
    CHECK(!step(recovery, stack, 110000) && stack.quantity == 140);
    CHECK(recovery.clocks.empty());
    // Dual stat 252 + 253 with durability already full: quantity must still
    // replenish (previously the durability branch shadowed it).
    Item dual = jav(2, 0);
    dual.max_durability = 20; dual.durability = 20;
    dual.props = {{252, 0, 100}, {253, 0, 100}};
    rule::ItemRecovery dual_recovery;
    CHECK(!step(dual_recovery, dual, 0));
    CHECK(step(dual_recovery, dual, 1040) && dual.quantity == 1 && dual.durability == 20);
    // Non-stackable items and zero rates never replenish.
    Item nonstack = jav(3, 0); nonstack.code = "cap"; nonstack.props = {{253, 0, 100}};
    rule::ItemRecovery idle;
    CHECK(!step(idle, nonstack, 0) && !step(idle, nonstack, 100000) && nonstack.quantity == 0);
    Item zero = jav(4, 0); zero.props = {{253, 0, 0}};
    CHECK(!step(idle, zero, 0) && !step(idle, zero, 100000) && zero.quantity == 0);
    CHECK(idle.clocks.empty());
    std::puts("PASS replenish quantity (stat 253): first/repeat timer, +1 per tick, total_max_stack cap, full-durability dual-stat fall-through, non-stackable/zero-rate no-op");
    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL: %s\n", e.what());
    return 1;
}
