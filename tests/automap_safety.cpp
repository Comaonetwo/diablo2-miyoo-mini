// SPDX-License-Identifier: GPL-3.0-or-later
// Regression test for .map/.ma0..3 automap index handling (SAVE-001):
// corrupt/truncated headers, slot >= 4, ring wrap, and read_automap
// bounds/truncation. Runs without game-data MPQs.
#include <d2s_automap.hpp>

#include <algorithm>
#include <array>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <ios>
#include <vector>

namespace fs = std::filesystem;
using namespace d2d::d2s;

static void put32(std::vector<unsigned char>& bytes, std::size_t offset, std::uint32_t value) {
    for (int i = 0; i < 4; ++i) bytes[offset + i] = static_cast<unsigned char>(value >> (8 * i));
}
static std::uint32_t get32(const std::vector<unsigned char>& bytes, std::size_t offset) {
    std::uint32_t value = 0;
    for (int i = 3; i >= 0; --i) value = (value << 8) | bytes[offset + i];
    return value;
}
static std::vector<unsigned char> bytes_of(const fs::path& path) {
    std::ifstream stream(path, std::ios::binary);
    return { std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>() };
}
static void write_index(const fs::path& dir, const char* name, std::uint32_t version, std::uint32_t next,
                        const std::array<std::uint32_t, 4>& seeds) {
    std::vector<unsigned char> bytes(24, 0);
    put32(bytes, 0, version);
    put32(bytes, 4, next);
    for (std::size_t i = 0; i < seeds.size(); ++i) put32(bytes, 8 + 4 * i, seeds[i]);
    std::ofstream stream(dir / (std::string(name) + ".map"), std::ios::binary | std::ios::trunc);
    stream.write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
}
static void check_index(const fs::path& dir, const char* name, std::uint32_t next, std::uint32_t seed0) {
    const auto bytes = bytes_of(dir / (std::string(name) + ".map"));
    assert(bytes.size() == 24);
    assert(get32(bytes, 0) == kAutomapIndexVersion);
    assert(get32(bytes, 4) == next);
    assert(get32(bytes, 8) == seed0);
    assert(get32(bytes, 12) == 0 && get32(bytes, 16) == 0 && get32(bytes, 20) == 0);
}
static bool empty_layer(const AutomapLayer& layer) {
    return std::all_of(layer.lists.begin(), layer.lists.end(), [](const auto& list) { return list.empty(); });
}
static void touch(const fs::path& path) {
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    stream.put('x');
}

int main() {
    const auto dir = fs::temp_directory_path() / "d2d_test_automap_safety";
    fs::remove_all(dir);
    fs::create_directories(dir);

    // Truncated 5-byte .map: reset to version, slot 0, stale slots cleared.
    {
        std::ofstream stream(dir / "Hero.map", std::ios::binary | std::ios::trunc);
        stream.write("\x0c\x00\x00\x00\x01", 5);
        assert(automap_file(dir, "Hero", 111) == dir / "Hero.ma0");
        check_index(dir, "Hero", 1, 111);
    }

    // Wrong version with stale seeds: reset, all .ma files removed.
    {
        write_index(dir, "Hero", 999, 2, {111, 222, 333, 444});
        for (int i = 0; i < 4; ++i) touch(dir / ("Hero.ma" + std::to_string(i)));
        assert(automap_file(dir, "Hero", 555) == dir / "Hero.ma0");
        check_index(dir, "Hero", 1, 555);
        for (int i = 0; i < 4; ++i) assert(!fs::exists(dir / ("Hero.ma" + std::to_string(i))));
    }

    // slot = 4 and slot = 0xffffffff: reset, never index past slot 3.
    for (const std::uint32_t bad : {std::uint32_t{4}, std::uint32_t{0xffffffff}}) {
        write_index(dir, "Hero", kAutomapIndexVersion, bad, {111, 222, 333, 444});
        touch(dir / "Hero.ma3");
        assert(automap_file(dir, "Hero", 777) == dir / "Hero.ma0");
        check_index(dir, "Hero", 1, 777);
        assert(!fs::exists(dir / "Hero.ma3"));
    }

    // Four distinct seeds fill slots 0..3; a hit keeps its slot; the 5th wraps
    // to slot 0 and drops the stale .ma0.
    fs::remove_all(dir);
    fs::create_directories(dir);
    assert(automap_file(dir, "Hero", 1) == dir / "Hero.ma0");
    assert(automap_file(dir, "Hero", 2) == dir / "Hero.ma1");
    assert(automap_file(dir, "Hero", 3) == dir / "Hero.ma2");
    assert(automap_file(dir, "Hero", 4) == dir / "Hero.ma3");
    assert(automap_file(dir, "Hero", 2) == dir / "Hero.ma1");
    touch(dir / "Hero.ma0");
    assert(automap_file(dir, "Hero", 5) == dir / "Hero.ma0");
    assert(!fs::exists(dir / "Hero.ma0"));
    {
        const auto bytes = bytes_of(dir / "Hero.map");
        assert(get32(bytes, 4) == 1 && get32(bytes, 8) == 5 && get32(bytes, 12) == 2);
    }

    // read_automap: out-of-range layers and truncated .ma files yield an
    // empty layer without crashing or throwing.
    const auto file = dir / "Hero.ma0";
    assert(empty_layer(read_automap(file, -1, 0)));
    assert(empty_layer(read_automap(file, kAutomapLayers, 0)));
    {
        std::ofstream stream(file, std::ios::binary | std::ios::trunc);
        stream.write("\x01\x02\x03\x04\x05", 5);
        assert(empty_layer(read_automap(file, 0, 0)));
    }
    {
        AutomapLayer layer;
        layer.lists[0] = { {5, 10, 20} };
        layer.lists[1] = { {6, 0, 0} };
        assert(append_automap(file, 0, layer));
        assert(read_automap(file, 0, 0).lists[0].size() == 1);
        // Truncate mid-record-data: the second list is cut off, so the whole
        // read must come back empty rather than a partial layer.
        fs::resize_file(file, 400 + 32 + 6 + 3);
        assert(empty_layer(read_automap(file, 0, 0)));
    }

    fs::remove_all(dir);
    std::printf("OK\n");
    return 0;
}
