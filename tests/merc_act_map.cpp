// SPDX-License-Identifier: GPL-3.0-or-later
#include <gamedata_load.hpp>
#include <merc_inventory.hpp>

#include <cstdio>
#include <map>
#include <set>
#include <stdexcept>
#include <string>

using namespace d2d::game;
using namespace d2d::d2s;

#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("merc_act_map line ") + std::to_string(__LINE__) + ": " #x); } while (0)

int main(int argc, char** argv) try {
    if (argc < 2) return 1;
    setenv("D2D_SERIAL_LOADING", "1", 1);
    auto data = load_game_data(argv[1], std::filesystem::path(argv[1]) / "LODPatch_114d.exe", 3, false);
    CHECK(data);
    auto& d = *data;
    CHECK(!d.rules.hirelings.empty());

    // Expected acts are taken from the loaded hireling.txt rows themselves,
    // never invented: every LoD (Version 100) row must map through merc_act()
    // to its own Act, for every difficulty band.
    std::map<int, int> act_by_id;
    std::set<std::pair<int, int>> covered; // (act, difficulty)
    for (const auto& h : d.rules.hirelings) {
        if (h.version != 100) continue;
        CHECK(h.act == 1 || h.act == 2 || h.act == 3 || h.act == 5);
        CHECK(h.difficulty == 1 || h.difficulty == 2 || h.difficulty == 3);
        const auto [it, inserted] = act_by_id.emplace(h.id, h.act);
        CHECK(inserted || it->second == h.act); // one id, one act across difficulties
        covered.emplace(h.act, h.difficulty);

        Header header;
        header.merc_type = std::uint16_t(h.id);
        header.merc_seed = 1;
        CHECK(merc_act(d, header) == h.act);
    }
    CHECK(!act_by_id.empty());
    for (int act : {1, 2, 3, 5})
        for (int diff : {1, 2, 3})
            CHECK(covered.contains({act, diff}));
    std::printf("PASS 1: every Version-100 hireling row maps via merc_act() to its hireling.txt act (acts 1/2/3/5 x Normal/NM/Hell)\n");

    // Unhired / unknown headers resolve safely to 0 instead of a bogus act.
    Header unhired;
    CHECK(merc_act(d, unhired) == 0);
    Header unknown;
    unknown.merc_type = 0xFFFF;
    unknown.merc_seed = 1;
    CHECK(merc_act(d, unknown) == 0);
    std::puts("PASS 2: unhired and unknown merc_type headers return 0");
    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL: %s\n", e.what());
    return 1;
}
