// SPDX-License-Identifier: GPL-3.0-or-later
// PERF-003: rows_into() must return exactly rows() and reuse the
// caller-provided buffer's capacity across calls (no per-frame
// reallocation of the outer row vector).
#include "skillbar.hpp"

#include <cstdio>
#include <vector>

static void check(bool ok) { if (!ok) std::abort(); }

int main() {
    d2d::client::Scene scene;
    d2d::client::CharCreateUI character;
    d2d::client::SkillBar bar{&scene, character};

    std::vector<std::vector<d2d::client::SkillBar::Entry>> out;
    bar.rows_into(true, out);
    check(out.empty()); // no skills loaded: every row erased, as rows() does
    const std::size_t outer_cap = out.capacity();
    check(outer_cap > 0);

    for (int i = 0; i < 10; ++i) {
        bar.rows_into(false, out);
        check(out.empty());
        check(out.capacity() == outer_cap); // capacity reused, not reallocated
    }
    check(bar.rows(true) == out);
    check(bar.rows(false) == out);
    puts("PASS: rows_into matches rows() and reuses caller buffer capacity");
}
