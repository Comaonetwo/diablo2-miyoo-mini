// SPDX-License-Identifier: GPL-3.0-or-later
#include <d2s_items.hpp>
#include <rules.hpp>

#include <cstdlib>
#include <iostream>
#include <vector>

namespace {

using d2d::d2s::Item;
namespace loc = d2d::d2s::item_location;
namespace pan = d2d::d2s::item_panel;

void require(bool cond, const char* expr, int line) {
    if (!cond) {
        std::cerr << "FAIL line " << line << ": " << expr << "\n";
        std::exit(1);
    }
}
#define REQ(x) require((x), #x, __LINE__)

Item make_item(const char* code, int location, int panel = 0, bool identified = false) {
    Item it;
    it.code = code;
    it.location = location;
    it.panel = panel;
    it.identified = identified;
    return it;
}

}  // namespace

int main() {
    // 1. Cube in inventory: Cain identifies equipped, belt, inventory, and cube items,
    //    but NOT stash, cursor, or already-identified items.
    {
        std::vector<Item> items = {
            make_item("box", loc::kStored, pan::kInventory, true),
            make_item("rin", loc::kStored, pan::kInventory, false),
            make_item("amu", loc::kStored, pan::kCube, false),
            make_item("swd", loc::kEquipped, 0, false),
            make_item("hp1", loc::kBelt, 0, false),
            make_item("shl", loc::kStored, pan::kStash, false),
            make_item("cap", loc::kStored, pan::kInventory, true),
            make_item("hlm", loc::kCursor, 0, false),
        };
        REQ(d2d::rules::unidentified(items) == 4);
        REQ(d2d::rules::identify_all(items) == 4);
        REQ(items[1].identified);   // inventory
        REQ(items[2].identified);   // cube (cube in inventory)
        REQ(items[3].identified);   // equipped
        REQ(items[4].identified);   // belt
        REQ(!items[5].identified);  // stash untouched
        REQ(items[6].identified);   // already identified
        REQ(!items[7].identified);  // cursor untouched
        REQ(d2d::rules::unidentified(items) == 0);
    }

    // 2. Cube in stash: items inside cube are NOT identified by Cain.
    {
        std::vector<Item> items = {
            make_item("box", loc::kStored, pan::kStash, true),
            make_item("rin", loc::kStored, pan::kCube, false),
            make_item("amu", loc::kStored, pan::kInventory, false),
            make_item("swd", loc::kStored, pan::kStash, false),
        };
        REQ(d2d::rules::unidentified(items) == 1);
        REQ(d2d::rules::identify_all(items) == 1);
        REQ(!items[1].identified);  // cube is in stash
        REQ(items[2].identified);   // inventory identified
        REQ(!items[3].identified);  // stash untouched
        REQ(d2d::rules::unidentified(items) == 0);
    }

    // 3. Cube on cursor or ground (not in inventory): cube panel items untouched.
    {
        std::vector<Item> items = {
            make_item("box", loc::kCursor, 0, true),
            make_item("rin", loc::kStored, pan::kCube, false),
        };
        REQ(d2d::rules::unidentified(items) == 0);
        REQ(d2d::rules::identify_all(items) == 0);
        REQ(!items[1].identified);
    }
    {
        std::vector<Item> items = {
            make_item("box", loc::kGround, 0, true),
            make_item("rin", loc::kStored, pan::kCube, false),
        };
        REQ(d2d::rules::unidentified(items) == 0);
        REQ(d2d::rules::identify_all(items) == 0);
        REQ(!items[1].identified);
    }

    std::cout << "PASS cain_identify_cube (all 4 cases)\n";
    return 0;
}
