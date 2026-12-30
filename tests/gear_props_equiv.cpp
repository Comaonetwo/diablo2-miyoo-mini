// SPDX-License-Identifier: GPL-3.0-or-later
// PERF-001: gear_props() appends socket/set-bonus props into one reserved
// output vector instead of allocating a temporary vector per socket /
// set piece. Exact ItemProp order preserved; allocation count checked.
#include <character.hpp>
#include <gamedata_load.hpp>
#include <cstddef>
#include <cstdlib>
#include <cstdio>
#include <stdexcept>
#include <vector>
using namespace d2d::game;
using namespace d2d::d2s;

namespace {
bool counting_allocs = false;
long alloc_count = 0;
}  // namespace

void* operator new(std::size_t n) {
    if (counting_allocs) ++alloc_count;
    void* p = std::malloc(n ? n : 1);
    if (!p) throw std::bad_alloc{};
    return p;
}
void* operator new[](std::size_t n) { return ::operator new(n); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete[](void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
void operator delete[](void* p, std::size_t) noexcept { std::free(p); }

#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("gear-props line ") + std::to_string(__LINE__) + ": " #x); } while (false)

namespace {

Item worn(const char* code, int slot, std::vector<ItemProp> props) {
    Item it; it.code = code; it.location = item_location::kEquipped; it.slot = slot; it.props = std::move(props); return it;
}
Item socketed(const char* code, std::vector<ItemProp> props) {
    Item it; it.code = code; it.props = std::move(props); return it;
}
bool same(const std::vector<ItemProp>& a, const std::vector<ItemProp>& b) {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i)
        if (a[i].stat != b[i].stat || a[i].param != b[i].param || a[i].value != b[i].value) return false;
    return true;
}

GameData synthetic() {
    GameData data;
    data.rules.item_info["wpn"].kind = 2; data.rules.item_info["wpn"].type = "swor";
    data.rules.item_info["arm"].kind = 1; data.rules.item_info["arm"].type = "armr";
    data.rules.gem_props["gem"] = std::array<std::vector<ItemProp>, 3>{ std::vector<ItemProp>{{100, 0, 1}},
                                                                          std::vector<ItemProp>{{101, 0, 2}},
                                                                          std::vector<ItemProp>{{102, 0, 3}} };
    d2d::rules::Special s; s.set = 0; data.rules.sets.push_back(s); data.rules.sets.push_back(s);  // set_ids 0 and 1, same set
    return data;
}

std::vector<Item> items() {
    Item weapon = worn("wpn", body_location::kRightArm, {{1, 0, 10}});
    weapon.socketed_items = { socketed("gem", {{2, 0, 5}}), socketed("zzz", {{3, 0, 7}}) };
    Item armor = worn("arm", body_location::kTorso, {{4, 0, 11}});
    armor.socketed_items = { socketed("gem", {{5, 0, 6}}) };
    auto set_piece = [](const char* code, int slot, int value, int set_id) {
        Item it = worn(code, slot, {{6, 0, value}});
        it.quality = 5; it.set_id = set_id; it.set_lists = 0b11; it.set_list_sizes = {1, 1};
        it.set_props = {{200, 0, 10}, {201, 0, 20}};
        return it;
    };
    Item charm; charm.code = "cm1"; charm.location = item_location::kStored; charm.panel = item_panel::kInventory; charm.props = {{8, 0, 14}};
    Item stash = worn("arm", body_location::kTorso, {{9, 0, 99}}); stash.location = item_location::kStored; stash.panel = item_panel::kStash;
    Item broken = worn("arm", body_location::kTorso, {{10, 0, 99}}); broken.flags = 0x100;
    return { weapon, armor, set_piece("set", body_location::kHead, 12, 0), set_piece("set", body_location::kNeck, 13, 1), charm, stash, broken };
}

void run(const GameData& data) {
    auto its = items();
    // Append helper matches the returning helper exactly.
    CHECK(same(socket_props(data, its[0], its[0].socketed_items[0]),
               [&]{ std::vector<ItemProp> out; append_socket_props(data, its[0], its[0].socketed_items[0], out); return out; }()));
    CHECK(same(set_bonus_props(data, its, its[2]),
               [&]{ std::vector<ItemProp> out; append_set_bonus_props(data, its, its[2], out); return out; }()));
    const std::vector<ItemProp> want = {
        {1, 0, 10}, {2, 0, 5}, {100, 0, 1}, {3, 0, 7},          // weapon + sockets (weapon gem slot 0)
        {4, 0, 11}, {5, 0, 6}, {101, 0, 2},                    // armour + socket (non-shield slot 1)
        {6, 0, 12}, {200, 0, 10},                              // set piece 1 + 2-piece list only
        {6, 0, 13}, {200, 0, 10},                              // set piece 2 + 2-piece list only
        {8, 0, 14},                                            // charm; stash & broken excluded
    };
    counting_allocs = true; alloc_count = 0;
    const auto got = gear_props(data, its);
    counting_allocs = false;
    CHECK(same(got, want));
    // One reserve plus at most one growth for gem/set extras (13 props vs
    // reserve of 10); the old per-socket/per-set temporaries made >= 5.
    CHECK(alloc_count <= 3);
    std::printf("PASS gear_props exact order, %ld allocations\n", alloc_count);
}

}  // namespace

int main(int argc, char** argv) try {
    run(synthetic());
    if (argc > 1) {
        auto data = load_game_data(argv[1], std::filesystem::path(argv[1]) / "LODPatch_114d.exe", 3, false);
        CHECK(data.has_value());
        CHECK(gear_props(*data, {}).empty());
        std::puts("PASS real game data loads; gear_props(empty) is empty");
    }
    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL: %s\n", e.what());
    return 1;
}
