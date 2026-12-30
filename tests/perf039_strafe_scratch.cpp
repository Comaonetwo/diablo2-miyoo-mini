// SPDX-License-Identifier: GPL-3.0-or-later
// PERF-039: Fight kStrafe must reuse a static scratch vector (clear() per
// cast) instead of heap-allocating std::vector<int> nearby on every cast.
// Ordering must stay primary target first, then in-radius targetable
// monsters. Source-level check: the cast path is only reachable through a
// full game-data Fight session, and this change is allocation-only.
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

int main(int argc, char** argv) {
    if (argc != 2) return 1;
    std::ifstream in(argv[1]);
    assert(in && "fight.cpp readable");
    std::vector<std::string> lines;
    std::string line;
    while (std::getline(in, line)) lines.push_back(line);

    const std::string marker = "skill.srvdofunc == ServerDoFunction::kStrafe";
    auto it = std::find_if(lines.begin(), lines.end(),
        [&](const std::string& l) { return l.find(marker) != std::string::npos; });
    assert(it != lines.end() && "kStrafe branch present");
    std::size_t i = static_cast<std::size_t>(it - lines.begin());

    // Within the next few lines: static scratch + clear, no bare allocation.
    std::string head;
    for (std::size_t k = i + 1; k <= i + 4 && k < lines.size(); ++k) head += lines[k] + "\n";
    assert(head.find("static std::vector<int> nearby;") != std::string::npos && "static scratch vector");
    assert(head.find("nearby.clear();") != std::string::npos && "cleared per cast");
    assert(head.find("\n            std::vector<int> nearby;") == std::string::npos && "no per-cast allocation");

    // Primary target pushed before the radius scan, preserving ordering.
    auto push = std::find_if(lines.begin() + i, lines.end(),
        [](const std::string& l) { return l.find("if (target >= 0) nearby.push_back(target);") != std::string::npos; });
    auto scan = std::find_if(lines.begin() + i, lines.end(),
        [](const std::string& l) { return l.find("monsters[i].targetable()") != std::string::npos; });
    assert(push != lines.end() && scan != lines.end() && push < scan && "target first, then radius scan");
    std::puts("PASS: PERF-039 kStrafe reuses static nearby scratch, ordering preserved");
    return 0;
}
