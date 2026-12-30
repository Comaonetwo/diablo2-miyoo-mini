// SPDX-License-Identifier: GPL-3.0-or-later
// PERF-045: npc_patrol() must reuse one scratch vector across patrol thinks
// instead of allocating a fresh std::vector<d2d::rules::NpcPoint> per NPC.
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "usage: npc-patrol-points-test <ai.cpp>\n";
        return 2;
    }
    std::ifstream input(argv[1]);
    if (!input) {
        std::cerr << "cannot open " << argv[1] << '\n';
        return 2;
    }
    std::stringstream buffer;
    buffer << input.rdbuf();
    const std::string source = buffer.str();

    const std::string decl = "static std::vector<d2d::rules::NpcPoint> points;";
    const std::size_t at = source.find(decl);
    if (at == std::string::npos) {
        std::cerr << "npc_patrol does not reuse a static points vector\n";
        return 1;
    }
    // points.clear() must be immediately on the next line, so stale points
    // from a previous NPC's think cannot leak into the next one.
    if (source.compare(at + decl.size(), 1, "\n") != 0 ||
        source.compare(at + decl.size() + 1, std::string("        points.clear();").size(),
                       "        points.clear();") != 0) {
        std::cerr << "points.clear() is not immediately after the static declaration\n";
        return 1;
    }
    if (source.find("\n        std::vector<d2d::rules::NpcPoint> points;") != std::string::npos) {
        std::cerr << "a fresh per-think points vector still exists\n";
        return 1;
    }
    // The rebuilt points must still feed npc_think unchanged.
    if (source.find("points.push_back({ k < npc.actions.size()") == std::string::npos ||
        source.find("d2d::rules::npc_think(state.brain, npc.seed, points,") == std::string::npos) {
        std::cerr << "patrol points no longer built/passed to npc_think as before\n";
        return 1;
    }
    return 0;
}
