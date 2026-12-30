// SPDX-License-Identifier: GPL-3.0-or-later
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

// Regression for PERF-044: the Town grid cursor helper reuses one scratch
// buffer across grid iterations instead of allocating a vector<bool> per
// grid. Mirrors the occupancy marking in apps/d2d/town.cpp: assign() must
// reset every cell, mark exactly the item rectangles, and preserve capacity
// for a repeated grid of the same size.
int main() {
    auto check = [](bool ok) { if (!ok) throw std::runtime_error("town taken reuse"); };
    static std::vector<std::uint8_t> taken;
    auto free_cells = [&](int cols, int rows) {
        std::vector<std::size_t> free;
        for (int row = 0; row < rows; ++row)
            for (int col = 0; col < cols; ++col)
                if (!taken[std::size_t(row * cols + col)]) free.push_back(std::size_t(row * cols + col));
        return free;
    };
    auto mark = [&](int cols, int rows, int col, int row, int width, int height) {
        taken.assign(std::size_t(cols * rows), 0);
        for (int r = row; r < row + height && r < rows; ++r)
            for (int c = col; c < col + width && c < cols; ++c)
                taken[std::size_t(r * cols + c)] = true;
        return free_cells(cols, rows);
    };
    check(mark(4, 3, 1, 1, 2, 1) == std::vector<std::size_t>({0, 1, 2, 3, 4, 7, 8, 9, 10, 11}));
    const std::size_t capacity = taken.capacity();
    // Same-size second grid: no stale marks, and capacity is reused.
    check(mark(4, 3, 0, 0, 1, 1) == std::vector<std::size_t>({1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11}));
    check(taken.capacity() == capacity);
    // Smaller grid after a larger one: assign() resizes and clears.
    check(mark(2, 2, 0, 0, 2, 2).empty());
    check(taken.size() == 4);
}
