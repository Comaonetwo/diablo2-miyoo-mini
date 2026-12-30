// SPDX-License-Identifier: GPL-3.0-or-later
// PERF-033: Town::pad_act() must reuse a static scratch vector for monster
// candidates instead of heap-allocating one on every gamepad action, while
// preserving the filtering and pad::pick_target call.
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

#ifndef TOWN_CPP_PATH
#error "TOWN_CPP_PATH must be defined"
#endif

namespace {
void check(bool ok, const char* what) {
    if (!ok) throw std::runtime_error(what);
}
std::string read_all(const char* path) {
    std::ifstream in(path);
    if (!in) throw std::runtime_error("cannot open town.cpp");
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}
} // namespace

int main() {
    const std::string src = read_all(TOWN_CPP_PATH);
    const std::string reused = "static std::vector<pad::Candidate> monsters;\n        monsters.clear();";
    const std::size_t at = src.find(reused);
    check(at != std::string::npos, "monsters scratch vector must be static and cleared");
    // The non-static allocation must not remain in pad_act.
    check(src.find("        std::vector<pad::Candidate> monsters;", at) == std::string::npos,
          "non-static monsters allocation remains");
    // Filtering and target selection after the declaration must be unchanged.
    const std::string after = src.substr(at);
    check(after.find("for (const auto& monster : view.monsters)") != std::string::npos, "monster filtering removed");
    check(after.find("pad::pick_target(hero_x,hero_y,pad_face_x,pad_face_y,monsters,pad_target,aim)") != std::string::npos,
          "pick_target call changed");

    // The reuse pattern itself: clear() drops stale entries without
    // deallocating capacity, so repeated actions reuse the buffer.
    struct Candidate { int id; float x; float y; };
    static std::vector<Candidate> monsters;
    monsters.clear();
    monsters.push_back({1, 1.f, 2.f});
    monsters.push_back({2, 3.f, 4.f});
    const std::size_t capacity = monsters.capacity();
    monsters.clear();
    check(monsters.empty() && monsters.capacity() == capacity, "clear() must retain capacity");
    monsters.push_back({3, 5.f, 6.f});
    check(monsters.size() == 1 && monsters.front().id == 3, "stale candidates leaked into next action");
}
