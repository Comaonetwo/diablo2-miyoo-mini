// SPDX-License-Identifier: GPL-3.0-or-later
#include <rules.hpp>
#include <cstdint>
#include <cstdio>
#include <stdexcept>
#include <tuple>
#include <vector>
using namespace d2d::d2s;
namespace rule = d2d::rules;
#define CHECK(x) do{if(!(x))throw std::runtime_error(std::string("replenish durability line ")+std::to_string(__LINE__));}while(false)

static Item make_item(int id, int max_durability, int durability, std::vector<ItemProp> props){
    Item item; item.id=id; item.code="cap"; item.max_durability=max_durability;
    item.durability=durability; item.props=std::move(props); return item;
}
struct Harness {
    rule::Tables tables; rule::ItemRecovery recovery; Item item;
    bool step(std::uint32_t now){
        recovery.begin(); const bool repaired = recovery.update(tables, item, now); recovery.end(); return repaired;
    }
};
int main(){
    // Cap is the modified maximum (flat 73, percent 75), not the base max.
    {
        Harness h; h.item = make_item(1, 10, 21, {{252,0,20},{kMaxDurability,0,5},{kMaxDurabilityPercent,0,50}});
        CHECK(rule::max_durability(h.tables, h.item)==22);
        CHECK(!h.step(0) && !h.step(5039) && h.item.durability==21);
        CHECK(h.step(5040) && h.item.durability==22);
        CHECK(!h.step(10080) && !h.step(100000) && h.item.durability==22 && h.recovery.clocks.empty());
    }
    // Repeat interval crosses the unsigned tick wrap without firing early or late.
    {
        Harness h; h.item = make_item(2, 10, 5, {{252,0,100}});
        const std::uint32_t start = std::uint32_t(0u - 4999u); // repeat due wraps past UINT32_MAX
        const std::uint32_t first_due = start + 1040u, repeat_due = first_due + 5000u;
        CHECK(repeat_due < first_due); // the repeat interval really wraps
        CHECK(!h.step(start) && !h.step(first_due - 1u) && h.item.durability==5);
        CHECK(h.step(first_due) && h.item.durability==6);
        CHECK(!h.step(repeat_due - 1u) && h.step(repeat_due) && h.item.durability==7);
    }
    // Changing the 252 rate restarts the clock from the change.
    {
        Harness h; h.item = make_item(3, 10, 5, {{252,0,100}});
        CHECK(!h.step(0)); h.item.props[0].value=20;
        CHECK(!h.step(500) && !h.step(5539) && h.item.durability==5);
        CHECK(h.step(5540) && h.item.durability==6);
    }
    // Slow rate uses the full first interval; no catch-up burst after a long gap.
    {
        Harness h; h.item = make_item(4, 10, 5, {{252,0,1}});
        CHECK(!h.step(0) && !h.step(100039) && h.item.durability==5);
        CHECK(h.step(100040) && h.item.durability==6);
        CHECK(!h.step(200000) && h.item.durability==6); // next due is 100040+100040
    }
    // Guards: indestructible, no durability, broken, full, and zero rate never repair.
    for (auto [id, max_d, dur, props] : std::vector<std::tuple<int,int,int,std::vector<ItemProp>>>{
        {5, 10, 5, {{252,0,100},{kIndestructible,0,1}}},
        {6, 0, 0, {{252,0,100}}},
        {7, 10, 10, {{252,0,100}}},
        {8, 10, 5, {{252,0,0}}},
    }){
        Harness h; h.item = make_item(id, max_d, dur, props);
        CHECK(!h.step(0) && !h.step(1000000) && h.item.durability==dur && h.recovery.clocks.empty());
    }
    {
        Harness h; h.item = make_item(9, 10, 5, {{252,0,100}}); h.item.flags |= 0x100u;
        CHECK(!h.step(0) && !h.step(1000000) && h.item.durability==5 && h.recovery.clocks.empty());
    }
    // Durability already above a shrunken modified maximum is left alone, never overshot.
    {
        Harness h; h.item = make_item(10, 10, 10, {{252,0,100},{kMaxDurabilityPercent,0,-50}});
        CHECK(rule::max_durability(h.tables, h.item)==5);
        CHECK(!h.step(0) && !h.step(1000000) && h.item.durability==10 && h.recovery.clocks.empty());
    }
    std::puts("PASS replenish durability (stat 252): first/repeat timers, unsigned wrap, rate restart, modified-max cap, guards, no burst");
    return 0;
}
