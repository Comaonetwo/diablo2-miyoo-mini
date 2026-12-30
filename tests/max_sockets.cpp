// SPDX-License-Identifier: GPL-3.0-or-later
// max_sockets(tables, item): FUN_0062bc20 — the type's MaxSock by ilvl
// bracket (1..25, 26..40, 41+), capped by the base's gemsockets.
#include <cube.hpp>
#include <gamedata_load.hpp>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>
using namespace d2d::d2s;
using namespace d2d::rules;
#define CHECK(x) do{if(!(x))throw std::runtime_error("max_sockets line "+std::to_string(__LINE__)+": " #x);}while(0)

static int at_ilvl(const Tables& tables, const std::string& code, int ilvl) {
    Item item; item.code = code; item.ilvl = ilvl;
    return max_sockets(tables, item);
}

int main(int argc, char** argv) try {
    Tables t;
    t.types["armo"].max_sock = {1, 2, 4};
    t.item_info["cap"].type = "armo";
    t.item_base["cap"].gem_sockets = 6;
    // Bracket edges: <=25 -> MaxSock1, <=40 -> MaxSock25, else MaxSock40.
    for (int ilvl : {0, 1, 25}) CHECK(at_ilvl(t, "cap", ilvl) == 1);
    for (int ilvl : {26, 40}) CHECK(at_ilvl(t, "cap", ilvl) == 2);
    for (int ilvl : {41, 99}) CHECK(at_ilvl(t, "cap", ilvl) == 4);
    // gemsockets caps the type bracket, from above and at zero.
    t.item_base["cap"].gem_sockets = 3;
    CHECK(at_ilvl(t, "cap", 41) == 3);
    CHECK(at_ilvl(t, "cap", 25) == 1);
    t.item_base["cap"].gem_sockets = 0;
    CHECK(at_ilvl(t, "cap", 41) == 0);
    // A descending bracket proves the bracket is selected, not maximised.
    t.types["weap"].max_sock = {6, 3, 2};
    t.item_info["sw1"].type = "weap";
    t.item_base["sw1"].gem_sockets = 6;
    CHECK(at_ilvl(t, "sw1", 25) == 6);
    CHECK(at_ilvl(t, "sw1", 26) == 3);
    CHECK(at_ilvl(t, "sw1", 41) == 2);
    // Unknown code, missing type, and missing base all yield no sockets.
    CHECK(at_ilvl(t, "zzz", 41) == 0);
    t.item_info["orph"].type = "missing";
    t.item_base["orph"].gem_sockets = 6;
    CHECK(at_ilvl(t, "orph", 41) == 0);
    t.item_info["nobase"].type = "armo";
    CHECK(at_ilvl(t, "nobase", 41) == 0);

    if (argc >= 2) {
        // Real LoD 1.14d tables: every resolvable item must equal the
        // bracketed min, recomputed here from the loaded tables.
        auto data = d2d::game::load_game_data(argv[1], std::filesystem::path(argv[1]) / "LODPatch_114d.exe", 3, false);
        CHECK(data);
        const Tables& real = data->rules;
        int checked = 0;
        for (const auto& [code, info] : real.item_info) {
            const auto base = real.item_base.find(code);
            const auto type = real.types.find(info.type);
            if (base == real.item_base.end() || type == real.types.end()) continue;
            ++checked;
            for (int ilvl : {1, 25, 26, 40, 41, 99}) {
                const int bracket = ilvl <= 25 ? 0 : ilvl <= 40 ? 1 : 2;
                CHECK(at_ilvl(real, code, ilvl) == std::min(base->second.gem_sockets, type->second.max_sock[std::size_t(bracket)]));
            }
        }
        CHECK(checked > 100);
    }
    puts("PASS: max_sockets brackets 1-25/26-40/41+, gemsockets cap, missing rows");
} catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL: %s\n", e.what());
    return 1;
}
