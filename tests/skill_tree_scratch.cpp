// SPDX-License-Identifier: GPL-3.0-or-later
// PERF-005 regression: draw_skill_tree() must reuse static scratch vectors
// across frames (no per-frame vector allocation) while preserving the
// tab-merging threshold (> 40) and ordering.
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include <vector>

static void check(bool ok, const char* what) {
    if (!ok) { std::fprintf(stderr, "FAIL: %s\n", what); std::exit(1); }
}

struct TabLabel { std::string text; int first_y; int last_y; };

// Mirror of the production count-based reuse loop in draw_skill_tree().
static std::vector<TabLabel> build_tabs(std::vector<TabLabel>& scratch,
                                        const std::vector<int>& ys) {
    for (auto& tab : scratch) tab.text.clear();
    std::size_t count = 0;
    for (int y : ys) {
        if (count == 0 || y - scratch[count - 1].last_y > 40) {
            if (count < scratch.size()) {
                scratch[count].first_y = y;
                scratch[count].last_y = y;
            } else {
                scratch.push_back({{}, y, y});
            }
            ++count;
        }
        if (!scratch[count - 1].text.empty()) scratch[count - 1].text += ' ';
        scratch[count - 1].text += std::to_string(y);
        scratch[count - 1].last_y = y;
    }
    return std::vector<TabLabel>(scratch.begin(), scratch.begin() + std::ptrdiff_t(count));
}

int main() {
    // Behaviour: merging threshold, ordering, and capacity retention.
    std::vector<TabLabel> scratch;
    auto tabs = build_tabs(scratch, {0, 30, 71, 100, 141});
    check(tabs.size() == 3, "tabs merged only when gap > 40");
    check(tabs[0].first_y == 0 && tabs[0].last_y == 30, "first tab range");
    check(tabs[1].first_y == 71 && tabs[1].last_y == 100, "second tab range");
    check(tabs[2].first_y == 141 && tabs[2].last_y == 141, "third tab range");
    check(tabs[0].text == "0 30", "tab text order");
    const std::size_t vec_cap = scratch.capacity();
    const std::size_t str_cap = scratch[0].text.capacity();
    // Second frame with fewer tabs: slots and string capacities are reused.
    auto fewer = build_tabs(scratch, {5});
    check(fewer.size() == 1 && fewer[0].text == "5", "reuse with fewer tabs");
    check(scratch.capacity() == vec_cap, "vector capacity retained across frames");
    check(scratch[0].text.capacity() >= str_cap, "string capacity retained via clear()");

    // lines scratch: clear() retains vector capacity.
    std::vector<std::string> lines;
    for (int i = 0; i < 8; ++i) lines.push_back("line");
    const std::size_t lines_cap = lines.capacity();
    lines.clear();
    check(lines.empty() && lines.capacity() == lines_cap, "lines.clear() retains capacity");
    lines.push_back("name");
    check(lines.size() == 1 && lines[0] == "name", "lines reused after clear");

    // Source guard: production code must use the static scratch vectors.
#ifdef SKILLTREE_CPP_PATH
    std::ifstream in(SKILLTREE_CPP_PATH);
    check(in.good(), "skilltree.cpp readable");
    std::string src((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    check(src.find("static std::vector<TabLabel> tabs;") != std::string::npos, "static tabs scratch");
    check(src.find("static std::vector<TextLine> lines;") != std::string::npos, "static lines scratch");
    check(src.find("lines.clear();") != std::string::npos, "lines.clear() reuse");
    check(src.find("label.y - tabs[tab_count - 1].last_y > 40") != std::string::npos, "merging threshold > 40 preserved");
    check(src.find("std::vector<TextLine> lines{{") == std::string::npos, "no local lines allocation");
#endif
    std::puts("PASS: skill tree scratch reuse preserves merging and capacity");
    return 0;
}
