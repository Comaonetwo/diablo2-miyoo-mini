// SPDX-License-Identifier: GPL-3.0-or-later
// WORLD-001: every one of the 39 waypoints (indices 0..38) must persist
// independently per difficulty (Normal/Nightmare/Hell) through a .d2s
// write/parse roundtrip, with zero bit bleed across difficulties. The
// 5-byte field holds a 40th spare bit (index 39); it is not a waypoint
// and must never be reported as one.
#include <d2s_write.hpp>

#include <cstdio>
#include <stdexcept>
#include <string>

using namespace d2d::d2s;
#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("CHECK failed: ") + #x + " line " + std::to_string(__LINE__)); } while (0)

static void set_bit(Header& h, int diff, int index) {
    h.waypoints[std::size_t(diff)][std::size_t(index >> 3)] |= std::uint8_t(1 << (index & 7));
}

int main(int argc, char** argv) try {
    (void)argc; (void)argv;  // game-data arg accepted for harness uniformity; no MPQ data needed
    Header header;
    header.name = "WpIso";
    header.version = 96;
    header.cls = 0;
    header.level = 1;
    header.difficulty = {std::uint8_t(0x80), 0, 0};  // Normal active

    // Distinct, non-overlapping patterns per difficulty.
    for (int i = 0; i < 39; ++i) {
        set_bit(header, 0, i);          // Normal: all 39
        if (i % 2 == 0) set_bit(header, 1, i);  // Nightmare: even only
        else set_bit(header, 2, i);             // Hell: odd only
    }
    // Spare bit 39 set in the raw storage of every difficulty: still not a waypoint.
    for (int d = 0; d < 3; ++d) header.waypoints[std::size_t(d)][4] |= std::uint8_t(1 << 7);

    for (int d = 0; d < 3; ++d)
        for (int i = 0; i < 39; ++i) {
            const bool expected = d == 0 || (d == 1) == (i % 2 == 0);
            CHECK(header.waypoint(d, i) == expected);
            CHECK(!header.waypoint(d, 39));
            CHECK(!header.waypoint(d, -1));
            CHECK(!header.waypoint(d, 40));
        }
    CHECK(!header.waypoint(-1, 0));
    CHECK(!header.waypoint(3, 0));

    const auto bytes = write_save({}, header, Stats{}, {}, ItemTables{});
    const Header loaded = parse_header(bytes);
    for (int d = 0; d < 3; ++d)
        for (int i = 0; i < 39; ++i) {
            const bool expected = d == 0 || (d == 1) == (i % 2 == 0);
            CHECK(loaded.waypoint(d, i) == expected);
            CHECK(!loaded.waypoint(d, 39));
        }
    std::printf("PASS all 39 waypoints x 3 difficulties isolated across .d2s roundtrip; spare bit 39 ignored\n");
    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL: %s\n", e.what());
    return 1;
}
