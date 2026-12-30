// SPDX-License-Identifier: GPL-3.0-or-later
#include <inventory.hpp>
#include <cstdio>
#include <stdexcept>
using namespace d2d::game; using namespace d2d::d2s; namespace rule = d2d::rules;
#define CHECK(x) do{if(!(x))throw std::runtime_error("item_req_percent line "+std::to_string(__LINE__));}while(false)
static Item item(int pct, bool ethereal = false) {
    Item i; i.code = "swd"; i.quality = 2; i.identified = true; i.uid = 1;
    i.location = item_location::kEquipped; i.slot = 4; i.ethereal = ethereal;
    if (pct) i.props = {{kRequirementPercent, 0, pct}};
    return i;
}
int main() {
    GameData d; auto& t = d.rules;
    // No modifier.
    CHECK(rule::required_attribute(t, item(0), 100) == 100);
    CHECK(rule::required_attribute(t, item(0), 33) == 33);
    // -20%: single-division rounding (33*80/100=26, not 33-6=27).
    CHECK(rule::required_attribute(t, item(-20), 100) == 80);
    CHECK(rule::required_attribute(t, item(-20), 50) == 40);
    CHECK(rule::required_attribute(t, item(-20), 33) == 26);
    CHECK(rule::required_attribute(t, item(-20), 1) == 0);
    // -10%: 33*90/100=29, not 33-3=30.
    CHECK(rule::required_attribute(t, item(-10), 33) == 29);
    CHECK(rule::required_attribute(t, item(-10), 100) == 90);
    // Positive percentage raises the requirement.
    CHECK(rule::required_attribute(t, item(20), 33) == 39);
    CHECK(rule::required_attribute(t, item(20), 100) == 120);
    // Clamp at zero for extreme reductions.
    CHECK(rule::required_attribute(t, item(-100), 50) == 0);
    CHECK(rule::required_attribute(t, item(-150), 50) == 0);
    // Ethereal flat -10 applied after the percentage, still clamped.
    CHECK(rule::required_attribute(t, item(-20, true), 100) == 70);
    CHECK(rule::required_attribute(t, item(-20, true), 50) == 30);
    CHECK(rule::required_attribute(t, item(0, true), 15) == 5);
    CHECK(rule::required_attribute(t, item(-20, true), 10) == 0);
    // Stacked item_req_percent props sum before scaling.
    auto stacked = item(-10); stacked.props.push_back({kRequirementPercent, 0, -10});
    CHECK(rule::required_attribute(t, stacked, 33) == 26);
    std::puts("PASS: item_req_percent (stat 91) scaling, rounding, stacking, ethereal, clamp");
    return 0;
}
