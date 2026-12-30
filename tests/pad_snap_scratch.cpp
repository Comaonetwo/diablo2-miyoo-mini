// SPDX-License-Identifier: GPL-3.0-or-later
// PERF-006: pad_snap_points() must reuse static scratch grids/taken and
// fill a caller-owned buffer without stale occupancy between calls.
// This mirrors the Town::pad_snap_points_into() scratch pattern: a
// thread_local grid list plus a thread_local uint8_t occupancy mask
// reset with assign(size, 0), and a destination whose capacity is kept.
#include <cstdint>
#include <cstdio>
#include <stdexcept>
#include <utility>
#include <vector>

namespace {
struct Layout { int cols; int rows; };
struct Occupied { int row; int col; int height; int width; };
using Grid = std::pair<const Layout*, int>;

// Scratch-reuse twin of the grid loop in pad_snap_points_into().
void free_cells_into(std::vector<int>& free_cells, const Layout& layout,
                     const std::vector<Occupied>& items, int panel) {
    free_cells.clear();
    static thread_local std::vector<Grid> grids;
    grids.clear();
    grids.emplace_back(&layout, panel);
    static thread_local std::vector<std::uint8_t> taken;
    for (const auto& [grid_layout, grid_panel] : grids) {
        taken.assign(std::size_t(grid_layout->cols * grid_layout->rows), 0);
        for (const auto& item : items) {
            if (item.row < 0) continue;
            for (int row = item.row; row < item.row + item.height && row < grid_layout->rows; ++row)
                for (int col = item.col; col < item.col + item.width && col < grid_layout->cols; ++col)
                    taken[std::size_t(row * grid_layout->cols + col)] = 1;
        }
        for (int row = 0; row < grid_layout->rows; ++row)
            for (int col = 0; col < grid_layout->cols; ++col)
                if (!taken[std::size_t(row * grid_layout->cols + col)])
                    free_cells.push_back(row * grid_layout->cols + col);
    }
}

void check(bool ok, const char* what) {
    if (!ok) throw std::runtime_error(what);
}
} // namespace

int main() {
    const Layout layout{4, 3};
    std::vector<int> cells;
    free_cells_into(cells, layout, {{0, 0, 1, 1}, {2, 3, 1, 1}}, 1);
    check(cells == std::vector<int>{1, 2, 3, 4, 5, 6, 7, 8, 9, 10}, "first pass free cells");
    const std::size_t capacity = cells.capacity();
    // Second call with different occupancy must not leak stale marks.
    free_cells_into(cells, layout, {{1, 1, 2, 2}}, 1);
    check(cells == std::vector<int>{0, 1, 2, 3, 4, 7, 8, 11}, "no stale taken cells");
    check(cells.capacity() >= capacity, "destination capacity retained");
    // Repeating the first layout reproduces the first result exactly.
    free_cells_into(cells, layout, {{0, 0, 1, 1}, {2, 3, 1, 1}}, 1);
    check(cells == std::vector<int>{1, 2, 3, 4, 5, 6, 7, 8, 9, 10}, "repeat is identical");
    std::puts("PASS: pad snap scratch reuse, no stale taken, capacity retained");
    return 0;
}
