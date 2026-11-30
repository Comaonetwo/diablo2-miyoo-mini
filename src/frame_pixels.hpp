// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <span>
#include "frame_filter_neon.hpp"

namespace d2mini {
#if D2MINI_NEON_FILTER_AVAILABLE
namespace detail {
[[gnu::noinline]] inline std::size_t restore_opaque_alpha_neon(std::span<std::uint8_t> rgba) {
    const auto opacity = vreinterpretq_u8_u32(vdupq_n_u32(0xff000000u));
    const auto limit = rgba.size() & ~std::size_t{15};
    for (std::size_t offset = 0; offset < limit; offset += 16) {
        auto* pixels = rgba.data() + offset;
        vst1q_u8(pixels, vorrq_u8(vld1q_u8(pixels), opacity));
    }
    return limit;
}
[[gnu::noinline]] inline std::size_t clear_opaque_black_neon(std::span<std::uint8_t> rgba) {
    const auto black = vreinterpretq_u8_u32(vdupq_n_u32(0xff000000u));
    const auto limit64 = rgba.size() & ~std::size_t{63};
    std::size_t offset = 0;
    for (; offset < limit64; offset += 64) {
        auto* pixels = rgba.data() + offset;
        vst1q_u8(pixels, black);
        vst1q_u8(pixels + 16, black);
        vst1q_u8(pixels + 32, black);
        vst1q_u8(pixels + 48, black);
    }
    const auto limit16 = rgba.size() & ~std::size_t{15};
    for (; offset < limit16; offset += 16) vst1q_u8(rgba.data() + offset, black);
    return offset;
}
}
#endif

inline void clear_opaque_black(std::span<std::uint8_t> rgba) {
    std::size_t offset = 0;
#if D2MINI_NEON_FILTER_AVAILABLE
    if (frame_filter_detail::available()) offset = detail::clear_opaque_black_neon(rgba);
#endif
    const std::uint8_t black[4]{0, 0, 0, 255};
    for (; offset + 4 <= rgba.size(); offset += 4) std::memcpy(rgba.data() + offset, black, 4);
}

inline void clear_opaque_black_rect(std::span<std::uint8_t> rgba, int stride_px, int x, int y, int w, int h) {
    if (stride_px <= 0 || w <= 0 || h <= 0) return;
    const int height_px = int(rgba.size() / (std::size_t(stride_px) * 4));
    const int x0 = std::max(0, x), x1 = std::min(stride_px, x + w);
    const int y0 = std::max(0, y), y1 = std::min(height_px, y + h);
    if (x0 >= x1 || y0 >= y1) return;
    if (x0 == 0 && x1 == stride_px) {
        clear_opaque_black(rgba.subspan(std::size_t(y0) * std::size_t(stride_px) * 4,
                                        std::size_t(y1 - y0) * std::size_t(stride_px) * 4));
        return;
    }
    const std::size_t row_bytes = std::size_t(x1 - x0) * 4;
#if D2MINI_NEON_FILTER_AVAILABLE
    const bool use_neon = frame_filter_detail::available();
#endif
    const std::uint8_t black[4]{0, 0, 0, 255};
    for (int row = y0; row < y1; ++row) {
        auto span = rgba.subspan((std::size_t(row) * std::size_t(stride_px) + std::size_t(x0)) * 4, row_bytes);
        std::size_t offset = 0;
#if D2MINI_NEON_FILTER_AVAILABLE
        if (use_neon) offset = detail::clear_opaque_black_neon(span);
#endif
        for (; offset + 4 <= span.size(); offset += 4) std::memcpy(span.data() + offset, black, 4);
    }
}

inline void restore_opaque_alpha(std::span<std::uint8_t> rgba) {
    std::size_t offset = 0;
#if D2MINI_NEON_FILTER_AVAILABLE
    if (frame_filter_detail::available()) offset = detail::restore_opaque_alpha_neon(rgba);
#endif
    for (; offset + 4 <= rgba.size(); offset += 4) rgba[offset + 3] = 255;
}

inline void restore_opaque_alpha_rect(std::span<std::uint8_t> rgba, int stride_px, int x, int y, int w, int h) {
    if (stride_px <= 0 || w <= 0 || h <= 0) return;
    const int height_px = int(rgba.size() / (std::size_t(stride_px) * 4));
    const int x0 = std::max(0, x), x1 = std::min(stride_px, x + w);
    const int y0 = std::max(0, y), y1 = std::min(height_px, y + h);
    if (x0 >= x1 || y0 >= y1) return;
    if (x0 == 0 && x1 == stride_px) {
        restore_opaque_alpha(rgba.subspan(std::size_t(y0) * std::size_t(stride_px) * 4,
                                          std::size_t(y1 - y0) * std::size_t(stride_px) * 4));
        return;
    }
    const std::size_t row_bytes = std::size_t(x1 - x0) * 4;
#if D2MINI_NEON_FILTER_AVAILABLE
    const bool use_neon = frame_filter_detail::available();
#endif
    for (int row = y0; row < y1; ++row) {
        auto span = rgba.subspan((std::size_t(row) * std::size_t(stride_px) + std::size_t(x0)) * 4, row_bytes);
        std::size_t offset = 0;
#if D2MINI_NEON_FILTER_AVAILABLE
        if (use_neon) offset = detail::restore_opaque_alpha_neon(span);
#endif
        for (; offset + 4 <= span.size(); offset += 4) span[offset + 3] = 255;
    }
}
}
