// SPDX-License-Identifier: GPL-3.0-or-later
#include <merc_inventory.hpp>
#include <cstdio>
#include <stdexcept>
using namespace d2d::game;
using namespace d2d::d2s;
#define CHECK(x) do{if(!(x))throw std::runtime_error("merc_item_move test line "+std::to_string(__LINE__));}while(false)

namespace {
// Full identity snapshot: a rejected move must not change either owner,
// item identity, or any field of either item.
bool same_item(const Item& a, const Item& b) {
    if (a.code != b.code || a.id != b.id || a.uid != b.uid || a.quality != b.quality
        || a.identified != b.identified || a.location != b.location || a.slot != b.slot
        || a.panel != b.panel || a.column != b.column || a.row != b.row) return false;
    if (a.props.size() != b.props.size()) return false;
    for (std::size_t i = 0; i < a.props.size(); ++i)
        if (a.props[i].stat != b.props[i].stat || a.props[i].param != b.props[i].param
            || a.props[i].value != b.props[i].value) return false;
    return true;
}
bool same_state(const std::vector<Item>& items, const std::optional<Item>& held,
                const std::vector<Item>& before_items, const std::optional<Item>& before_held) {
    if (items.size() != before_items.size() || held.has_value() != before_held.has_value()) return false;
    for (std::size_t i = 0; i < items.size(); ++i) if (!same_item(items[i], before_items[i])) return false;
    return !held || same_item(*held, *before_held);
}
} // namespace

int main() {
    GameData data;
    d2d::rules::Hireling h1; h1.id = 1; h1.act = 1; h1.version = 100; h1.level = 1;
    h1.exp_per_level = 1; h1.str = h1.dex = 60; data.rules.hirelings.push_back(h1);
    auto add = [&](const char* code, const char* type, int kind, int slot) {
        auto& t = data.rules.types[type]; t.body = {slot, 0};
        auto& i = data.rules.item_info[code]; i.type = type; i.kind = kind; i.req_lvl = 1;
    };
    add("cap", "helm", 1, body_location::kHead);
    add("qui", "tors", 1, body_location::kTorso);
    const auto item = [](const char* code, int id, std::uint32_t uid) {
        Item x; x.code = code; x.id = id; x.uid = uid; x.quality = 2; x.identified = true; return x;
    };
    Header h; h.status = 0x20; h.merc_seed = 123; h.merc_type = 1;

    // Worn helmet + a distinct helmet on the cursor.
    Item worn_cap = item("cap", 11, 0x11); worn_cap.location = item_location::kEquipped; worn_cap.slot = 1;
    worn_cap.props.push_back({kStr, 0, 7});
    std::vector<Item> worn{worn_cap};
    std::optional<Item> held = item("cap", 12, 0x12);
    held->props.push_back({kDex, 0, 3});

    // Rejected: invalid slot, dead merc, and no merc leave both sides untouched.
    auto before_items = worn; auto before_held = held;
    CHECK(merc_item_move(data, h, worn, held, 5) == MercItemResult::Slot);
    CHECK(same_state(worn, held, before_items, before_held));
    h.merc_dead = true;
    CHECK(merc_item_move(data, h, worn, held, 1) == MercItemResult::Dead);
    CHECK(same_state(worn, held, before_items, before_held));
    h.merc_dead = false; h.merc_seed = 0;
    CHECK(merc_item_move(data, h, worn, held, 1) == MercItemResult::NoMerc);
    CHECK(same_state(worn, held, before_items, before_held));
    h.merc_seed = 123;

    // Rejected: wrong item type for the slot (torso armor into head).
    before_held = item("qui", 13, 0x13);
    held = before_held;
    CHECK(merc_item_move(data, h, worn, held, 1) == MercItemResult::Type);
    CHECK(same_state(worn, held, before_items, before_held));

    // Rejected: strength requirement, evaluated with the worn item excluded.
    data.rules.item_info["cap"].req_str = 999;
    before_held = item("cap", 14, 0x14);
    held = before_held;
    CHECK(merc_item_move(data, h, worn, held, 1) == MercItemResult::Strength);
    CHECK(same_state(worn, held, before_items, before_held));
    data.rules.item_info["cap"].req_str = 0;

    // Accepted swap: cursor and worn items exchange atomically, identities
    // and props travel with each item, and nothing is lost or duplicated.
    held = item("cap", 12, 0x12); held->props.push_back({kDex, 0, 3});
    CHECK(merc_item_move(data, h, worn, held, 1) == MercItemResult::Ok);
    CHECK(worn.size() == 1 && worn[0].id == 12 && worn[0].uid == 0x12
          && worn[0].location == item_location::kEquipped && worn[0].slot == 1
          && worn[0].props.size() == 1 && worn[0].props[0].stat == kDex);
    CHECK(held && held->id == 11 && held->uid == 0x11
          && held->location == item_location::kCursor && held->slot == 0
          && held->props.size() == 1 && held->props[0].stat == kStr);

    // Swap back: the two items return to their original owners.
    CHECK(merc_item_move(data, h, worn, held, 1) == MercItemResult::Ok);
    CHECK(worn.size() == 1 && worn[0].id == 11 && worn[0].uid == 0x11);
    CHECK(held && held->id == 12 && held->uid == 0x12);

    // Unequip with an empty cursor takes the worn item onto the cursor.
    held.reset();
    CHECK(merc_item_move(data, h, worn, held, 1) == MercItemResult::Ok);
    CHECK(worn.empty() && held && held->id == 11 && held->uid == 0x11);

    // A helmet is the wrong type for the weapon slot: rejected, unchanged.
    before_items = worn; before_held = held;
    CHECK(merc_item_move(data, h, worn, held, 3) == MercItemResult::Type);
    CHECK(same_state(worn, held, before_items, before_held));
    // Empty slot + empty cursor is a no-op success.
    held.reset();
    CHECK(merc_item_move(data, h, worn, held, 3) == MercItemResult::Ok);
    CHECK(worn.empty() && !held);

    // Equip onto an empty slot consumes the cursor item.
    held = item("cap", 11, 0x11);
    CHECK(merc_item_move(data, h, worn, held, 1) == MercItemResult::Ok);
    CHECK(worn.size() == 1 && worn[0].id == 11 && worn[0].slot == 1 && !held);
    std::puts("PASS: merc_item_move atomic swap, rejection leaves both items unchanged");
    return 0;
}
