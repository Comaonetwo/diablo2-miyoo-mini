// SPDX-License-Identifier: GPL-3.0-or-later
// 7 classes x 3 difficulties: fresh .d2s write -> parse roundtrip, plus
// truncated-prefix safety for parse_header / parse_stats / parse_items /
// parse_corpse / parse_merc_items. Synthetic ItemTables (no MPQ needed):
// widths are test fixtures only; the code under test is the real parser/writer.
#include <d2s_write.hpp>

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <vector>

namespace d2 = d2d::d2s;

static void check(bool ok, const char* what) {
    if (!ok) throw std::runtime_error(std::string("FAIL: ") + what);
}

static d2::ItemTables make_tables() {
    d2::ItemTables t;
    t.stats.resize(128);
    for (int id = 0; id <= 5; ++id) t.stats[std::size_t(id)] = {0, 0, 0, 10};
    for (int id = 6; id <= 11; ++id) t.stats[std::size_t(id)] = {0, 0, 0, 16};
    t.stats[12] = {0, 0, 0, 8};   // level
    t.stats[13] = {0, 0, 0, 32};  // exp
    t.stats[14] = {0, 0, 0, 32};  // gold
    t.stats[15] = {0, 0, 0, 32};  // gold bank
    // Item props used below: Save Bits 8, no Save Add / Param Bits.
    for (int id : {19, 39, 79, 127}) t.stats[std::size_t(id)] = {8, 0, 0, 0};
    t.weapons.insert("hax");
    t.armor.insert("cap");
    t.stackable.insert("hp1");
    t.compact.insert("j19");  // charm only: hp1 stays extended so quantity roundtrips
    return t;
}

static d2::Item equipped(const char* code, int slot, int uid) {
    d2::Item it;
    it.code = code; it.location = d2::item_location::kEquipped; it.slot = slot;
    it.quality = 2; it.ilvl = 20; it.uid = std::uint32_t(uid); it.identified = true;
    it.max_durability = it.durability = 28;
    if (std::string(code) == "cap") it.defense = 30;
    it.props = {{d2::kToHit, 0, 50}, {d2::kFireResist, 0, 20}};  // stat order, as write_props writes them
    return it;
}

static void check_item(const d2::Item& got, const d2::Item& want, const char* what) {
    check(got.code == want.code, what);
    check(got.location == want.location && got.slot == want.slot, what);
    check(got.column == want.column && got.row == want.row && got.panel == want.panel, what);
    // Simple (compact) items carry no ilvl/uid/quality on the wire.
    if (!want.simple) check(got.quality == want.quality && got.ilvl == want.ilvl && got.uid == want.uid, what);
    check(got.identified == want.identified && got.defense == want.defense, what);
    check(got.durability == want.durability && got.max_durability == want.max_durability, what);
    check(got.props.size() == want.props.size(), what);
    for (std::size_t i = 0; i < want.props.size(); ++i)
        check(got.props[i].stat == want.props[i].stat && got.props[i].value == want.props[i].value, what);
}

template <typename F>
static bool throws_runtime(F&& f) {
    try { f(); } catch (const std::runtime_error&) { return true; } catch (...) { return false; }
    return false;
}

int main() {
    const auto tables = make_tables();
    const char* class_names[] = {"Amazon", "Sorceress", "Necromancer", "Paladin", "Barbarian", "Druid", "Assassin"};
    int roundtrips = 0;

    for (int cls = 0; cls < 7; ++cls) {
        for (int diff = 0; diff < 3; ++diff) {
            d2::Header h;
            h.name = std::string(class_names[cls]) + std::to_string(diff);
            h.status = 0x20; h.progression = std::uint8_t(4 + diff);
            h.cls = std::uint8_t(cls); h.level = std::uint8_t(10 + diff * 20);
            h.last_played = 1700000000u + std::uint32_t(cls * 3 + diff);
            h.weapon_set = std::uint32_t(diff);
            h.difficulty = {std::uint8_t(diff == 0 ? 0x80 | 1 : 1), std::uint8_t(diff == 1 ? 0x80 | 2 : 2),
                            std::uint8_t(diff == 2 ? 0x80 | 3 : 3)};
            h.map_id = 4242u + std::uint32_t(diff);
            h.appearance.fill(0xff); h.tints.fill(0xff);
            h.quests[std::size_t(diff)][0] = 0x01;          // quest 0, bit 0 done on active diff
            h.quests[std::size_t(diff)][2] = 0x02;          // quest 1, bit 1 (byte 17)
            h.waypoints[std::size_t(diff)][0] = 0x01;
            h.merc_dead = false; h.merc_seed = 12345u; h.merc_name = 2; h.merc_type = 1; h.merc_exp = 999u;

            d2::Stats s;
            s.values[d2::kStr] = 20 + cls; s.values[d2::kEne] = 15 + diff;
            s.values[d2::kDex] = 18 + cls; s.values[d2::kVit] = 22 + diff;
            s.values[d2::kStatPts] = 5; s.values[d2::kSkillPts] = 3;
            s.values[d2::kLife] = s.values[d2::kMaxLife] = std::int64_t(100 + diff * 10) << 8;
            s.values[d2::kMana] = s.values[d2::kMaxMana] = std::int64_t(50 + cls) << 8;
            s.values[d2::kStamina] = s.values[d2::kMaxStamina] = std::int64_t(80) << 8;
            s.values[d2::kLevel] = h.level;
            s.values[d2::kExp] = 100000 + cls * 1000 + diff * 100;
            s.values[d2::kGold] = 1000 + cls * 100 + diff * 1000;
            s.values[d2::kGoldBank] = 500 + diff;
            s.skills[0] = 1; s.skills[1] = 2; s.skills[2] = 3;

            std::vector<d2::Item> items;
            auto weapon = equipped("hax", d2::body_location::kRightArm, 100 + cls);
            auto helm = equipped("cap", d2::body_location::kHead, 200 + cls);
            d2::Item charm; charm.code = "j19"; charm.location = d2::item_location::kStored;
            charm.panel = d2::item_panel::kInventory; charm.column = 1; charm.row = 2;
            charm.quality = 2; charm.ilvl = 10; charm.simple = charm.identified = true;
            d2::Item potion; potion.code = "hp1"; potion.location = d2::item_location::kBelt;
            potion.column = 3; potion.quality = 2; potion.identified = true;
            potion.quantity = 5;
            items = {weapon, helm, charm, potion};

            std::vector<d2::Item> corpse = {equipped("hax", d2::body_location::kRightArm, 900 + cls)};
            std::vector<d2::Item> merc = {equipped("cap", d2::body_location::kHead, 300 + cls),
                                          equipped("hax", d2::body_location::kRightArm, 400 + cls)};

            const auto bytes = d2::write_save({}, h, s, items, tables, &corpse, &merc);
            check(!bytes.empty(), "write_save produced bytes");

            const auto back_h = d2::parse_header(bytes);
            check(back_h.name == h.name && back_h.cls == h.cls && back_h.level == h.level, "header roundtrip");
            check(back_h.status == h.status && back_h.progression == h.progression, "header flags roundtrip");
            check(back_h.active_difficulty() == diff, "active difficulty roundtrip");
            check(back_h.active_act() == diff + 1, "active act roundtrip");
            check(back_h.difficulty == h.difficulty && back_h.map_id == h.map_id, "difficulty/map roundtrip");
            check(back_h.merc_seed == h.merc_seed && back_h.merc_name == h.merc_name &&
                  back_h.merc_type == h.merc_type && back_h.merc_exp == h.merc_exp, "merc header roundtrip");
            check(back_h.quest_flag(diff, 0, 0) && back_h.quest_flag(diff, 1, 1), "quest bits roundtrip");
            check(back_h.waypoint(diff, 0), "waypoint roundtrip");

            const auto back_s = d2::parse_stats(bytes, tables);
            for (int id = 0; id < 16; ++id) check(back_s.values[std::size_t(id)] == s.values[std::size_t(id)], "stats roundtrip");
            check(back_s.skills == s.skills, "skills roundtrip");

            const auto back_items = d2::parse_items(bytes, tables);
            check(back_items.size() == items.size(), "player item count roundtrip");
            for (std::size_t i = 0; i < items.size(); ++i) check_item(back_items[i], items[i], "player item roundtrip");
            check(back_items[3].quantity == 5, "stackable quantity roundtrip");

            const auto back_corpse = d2::parse_corpse(bytes, tables);
            check(back_corpse.has && back_corpse.items.size() == 1, "corpse roundtrip");
            check_item(back_corpse.items[0], corpse[0], "corpse item roundtrip");

            const auto back_merc = d2::parse_merc_items(bytes, tables);
            check(back_merc.size() == merc.size(), "merc item count roundtrip");
            for (std::size_t i = 0; i < merc.size(); ++i) check_item(back_merc[i], merc[i], "merc item roundtrip");
            ++roundtrips;
        }
    }
    check(roundtrips == 21, "21 class x difficulty roundtrips");

    // Truncation: prefixes that end before the fixed header / stats section
    // must throw from every entry point, never crash.
    const auto tables2 = tables;
    d2::Header h; h.name = "Trunc"; h.status = 0x20; h.cls = 0; h.level = 1; h.difficulty = {0x80, 0, 0};
    d2::Stats s; s.values[d2::kStr] = 10; s.values[d2::kLevel] = 1;
    const std::vector<d2::Item> one = {equipped("hax", d2::body_location::kRightArm, 1)};
    const auto full = d2::write_save({}, h, s, one, tables2);
    constexpr std::size_t kHeaderEnd = 0xBF;
    for (std::size_t n : {std::size_t{0}, std::size_t{16}, kHeaderEnd - 1}) {
        const auto prefix = std::as_bytes(std::span(full).first(n));
        check(throws_runtime([&] { (void)d2::parse_header(prefix); }), "parse_header truncated");
        check(throws_runtime([&] { (void)d2::parse_stats(prefix, tables2); }), "parse_stats truncated");
        check(throws_runtime([&] { (void)d2::parse_items(prefix, tables2); }), "parse_items truncated");
    }
    // Truncated at / inside the stats section.
    check(throws_runtime([&] { (void)d2::parse_stats(std::as_bytes(std::span(full).first(0x2FD)), tables2); }), "parse_stats at gf");
    const auto stats = d2::parse_stats(full, tables2);
    check(throws_runtime([&] { (void)d2::parse_items(std::as_bytes(std::span(full).first(stats.items_at)), tables2); }), "parse_items at item list");

    // len-1 on a non-expansion save whose last bytes are a corpse item:
    // the corpse reader must throw, not read past the end.
    std::vector<d2::Item> corpse = {equipped("hax", d2::body_location::kRightArm, 2)};
    h.status = 0;  // non-expansion: no jf/kf tail, corpse item is last
    const auto with_corpse = d2::write_save({}, h, s, one, tables2, &corpse);
    check(throws_runtime([&] { (void)d2::parse_corpse(std::as_bytes(std::span(with_corpse).first(with_corpse.size() - 1)), tables2); }),
          "parse_corpse len-1");
    // Cutting into the merc list of an expansion save must throw from parse_merc_items.
    h.status = 0x20;
    h.merc_seed = 7; h.merc_type = 1; h.merc_name = 1;
    const std::vector<d2::Item> merc = {equipped("cap", d2::body_location::kHead, 3)};
    const auto with_merc = d2::write_save({}, h, s, one, tables2, &corpse, &merc);
    check(throws_runtime([&] { (void)d2::parse_merc_items(std::as_bytes(std::span(with_merc).first(with_merc.size() - 4)), tables2); }),
          "parse_merc_items truncated");

    std::printf("PASS d2s safety roundtrip: %d class x difficulty, truncation safe\n", roundtrips);
    return 0;
}
