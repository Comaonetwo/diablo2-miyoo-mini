// SPDX-License-Identifier: GPL-3.0-or-later
#include <gamedata.hpp>
#include <gamedata_load.hpp>
#include <item_text.hpp>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <vector>

namespace {

void require(bool cond, const char* expr, int line) {
    if (!cond) {
        std::cerr << "FAIL line " << line << ": " << expr << "\n";
        std::exit(1);
    }
}
#define REQ(x) require((x), #x, __LINE__)

bool has_color_eq(const std::array<std::uint8_t, 3>& a, const std::array<std::uint8_t, 3>& b) {
    return a[0] == b[0] && a[1] == b[1] && a[2] == b[2];
}

std::size_t count_color(const std::vector<d2d::game::TextLine>& lines, const std::array<std::uint8_t, 3>& c) {
    return std::size_t(std::ranges::count_if(lines, [&](const auto& l) { return has_color_eq(l.rgb, c); }));
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "usage: d2-set-item-tooltip-test <game-data-dir>\n";
        return 2;
    }
    auto gd_opt = d2d::game::load_game_data(argv[1], {}, 3);
    REQ(gd_opt.has_value());
    auto& gd = *gd_opt;

    // Find Sigon's Complete Steel (6-piece set) from real LoD 1.14d tables.
    int sigon_set = -1;
    for (std::size_t i = 0; i < gd.item_names.set_title.size(); ++i) {
        const auto found = d2d::game::lookup_string(gd, gd.item_names.set_title[i]);
        const std::string name = found ? d2d::game::u16_to_latin1(*found) : gd.item_names.set_title[i];
        if (name.find("Sigon") != std::string::npos) {
            sigon_set = int(i);
            break;
        }
    }
    REQ(sigon_set >= 0);

    std::vector<int> sigon_ids;
    for (std::size_t id = 0; id < gd.rules.sets.size(); ++id) {
        if (gd.rules.sets[id].set == sigon_set) sigon_ids.push_back(int(id));
    }
    REQ(sigon_ids.size() == 6);
    REQ(gd.rules.set_bonuses[std::size_t(sigon_set)].pieces == 6);

    auto make_piece = [&](int set_id, int slot, int loc = d2d::d2s::item_location::kEquipped) {
        d2d::d2s::Item it;
        it.code = gd.rules.sets[std::size_t(set_id)].code;
        it.quality = 5;
        it.set_id = set_id;
        it.identified = true;
        it.location = loc;
        it.slot = slot;
        it.durability = 10;
        it.max_durability = 10;
        return it;
    };

    const d2d::d2s::Item first = make_piece(sigon_ids[0], d2d::d2s::body_location::kHead);

    // 0 worn (ground/shop tooltip, nullptr): set title (gold) + 6 red pieces, no gold bonus lines.
    {
        const auto lines = d2d::game::item_lines(gd, first, 20, nullptr, nullptr);
        REQ(count_color(lines, d2d::game::kTxtGold) == 1);   // title only
        REQ(count_color(lines, d2d::game::kTxtRed) >= 6);    // all 6 pieces missing (red)
    }

    // 1 piece worn: title (gold) + 1 green piece name + 5 red pieces (plus 2 green header lines).
    {
        std::vector<d2d::d2s::Item> worn = { first };
        const auto lines = d2d::game::item_lines(gd, first, 20, nullptr, &worn);
        REQ(count_color(lines, d2d::game::kTxtGold) == 1);
        REQ(count_color(lines, d2d::game::kTxtRed) >= 5);
        // Header (name + base) + 1 worn piece in checklist = 3 green lines.
        REQ(count_color(lines, d2d::game::kTxtGreen) == 3);
    }

    // 2 pieces worn: partial bonus line(s) appear in gold, 2 pieces green in checklist.
    {
        std::vector<d2d::d2s::Item> worn = {
            first,
            make_piece(sigon_ids[1], d2d::d2s::body_location::kTorso),
        };
        const auto lines = d2d::game::item_lines(gd, first, 20, nullptr, &worn);
        REQ(count_color(lines, d2d::game::kTxtGold) >= 2);   // partial bonus + title
        REQ(count_color(lines, d2d::game::kTxtGreen) >= 4);  // header (2) + 2 worn pieces
    }

    // Full 6-piece set worn: all 6 pieces green, no red piece names, more gold bonus lines than 2-piece.
    {
        const int slots[6] = {
            d2d::d2s::body_location::kHead,
            d2d::d2s::body_location::kTorso,
            d2d::d2s::body_location::kLeftArm,
            d2d::d2s::body_location::kGloves,
            d2d::d2s::body_location::kBelt,
            d2d::d2s::body_location::kFeet,
        };
        std::vector<d2d::d2s::Item> worn2 = {
            make_piece(sigon_ids[0], slots[0]),
            make_piece(sigon_ids[1], slots[1]),
        };
        std::vector<d2d::d2s::Item> worn6;
        for (int k = 0; k < 6; ++k) worn6.push_back(make_piece(sigon_ids[k], slots[k]));
        const auto lines2 = d2d::game::item_lines(gd, worn6[0], 20, nullptr, &worn2);
        const auto lines6 = d2d::game::item_lines(gd, worn6[0], 20, nullptr, &worn6);
        REQ(count_color(lines6, d2d::game::kTxtGold) > count_color(lines2, d2d::game::kTxtGold));
        for (const auto& l : lines6) std::cout << "  [" << int(l.rgb[0]) << "," << int(l.rgb[1]) << "," << int(l.rgb[2]) << "] " << l.text << "\n";
        REQ(count_color(lines6, d2d::game::kTxtGreen) >= 8); // header (2) + 6 worn pieces
    }

    // Broken piece does not count as active.
    {
        auto broken_second = make_piece(sigon_ids[1], d2d::d2s::body_location::kTorso);
        broken_second.flags |= 0x100;
        broken_second.durability = 0;
        broken_second.max_durability = 10;
        std::vector<d2d::d2s::Item> worn = { first, broken_second };
        const auto lines = d2d::game::item_lines(gd, first, 20, nullptr, &worn);
        REQ(count_color(lines, d2d::game::kTxtGold) == 1);   // no partial bonus unlocked
    }

    // Verify item-specific green partial bonus (item.set_props) unlocks at 2 pieces.
    {
        d2d::d2s::Item gage = first;
        gage.set_lists = 1;           // bit 0 => 2-piece list
        gage.set_list_sizes = { 1 };
        gage.set_props = { { d2d::d2s::kFasterAttackRate, 0, 30 } };
        std::vector<d2d::d2s::Item> worn1 = { gage };
        std::vector<d2d::d2s::Item> worn2 = { gage, make_piece(sigon_ids[1], d2d::d2s::body_location::kTorso) };
        const auto l1 = d2d::game::item_lines(gd, gage, 20, nullptr, &worn1);
        const auto l2 = d2d::game::item_lines(gd, gage, 20, nullptr, &worn2);
        auto has_ias = [](const std::vector<d2d::game::TextLine>& ls) {
            return std::ranges::any_of(ls, [](const auto& l) {
                return has_color_eq(l.rgb, d2d::game::kTxtGreen) && l.text.find("30%") != std::string::npos;
            });
        };
        REQ(!has_ias(l1));
        REQ(has_ias(l2));
    }

    // Unidentified set item: no set title, piece list, or bonuses leaked.
    {
        auto unid = first;
        unid.identified = false;
        const auto lines = d2d::game::item_lines(gd, unid, 20, nullptr, nullptr);
        REQ(count_color(lines, d2d::game::kTxtGold) == 0);
        REQ(std::ranges::any_of(lines, [](const auto& l) { return l.text == "Unidentified"; }));
        REQ(std::ranges::none_of(lines, [](const auto& l) { return l.text.find("Sigon") != std::string::npos; }));
    }

    std::cout << "PASS set_item_tooltip (Sigon 0/1/2/6/broken/unid)\n";
    return 0;
}
