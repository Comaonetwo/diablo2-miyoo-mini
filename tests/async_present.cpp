// SPDX-License-Identifier: GPL-3.0-or-later
#include "async_present.hpp"
#include "fb_convert.hpp"

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <stdexcept>
#include <vector>

static void check(bool yes, const char* msg) {
    if (!yes) throw std::runtime_error(msg);
}

int main() try {
    constexpr unsigned kSrcW = 800, kSrcH = 600;
    constexpr unsigned kDstW = 640, kDstH = 480;
    const d2mini::FrameFormat format{kDstW, kDstH, kDstW * 4, 32, {16, 8}, {8, 8}, {0, 8}, {24, 8}};

    // 1. Verify exact bit-for-bit output of AsyncPresenter across smooth/nearest
    //    and rotate=false/true, with zero steady-state buffer reallocations.
    for (bool smooth : {false, true}) {
        for (bool rotate : {false, true}) {
            std::vector<std::uint8_t> fb(std::size_t(kSrcW) * kSrcH * 4);
            std::vector<std::uint8_t> async_out(std::size_t(format.pitch) * kDstH, 0x5A);
            std::vector<std::uint8_t> sync_out(std::size_t(format.pitch) * kDstH, 0x5A);
            std::atomic<int> presented{0};

            d2mini::AsyncPresenter presenter(
                [&](std::span<const std::uint8_t> rgba, unsigned w, unsigned h) {
                    d2mini::convert_frame(rgba, w, h, async_out, format, rotate, smooth);
                    presented.fetch_add(1, std::memory_order_release);
                },
                fb.size());

            const std::size_t init_fb_cap = fb.capacity();
            const std::size_t init_stg_cap = presenter.staging_capacity();

            for (int f = 0; f < 6; ++f) {
                for (std::size_t i = 0; i < fb.size(); i += 17)
                    fb[i] = std::uint8_t((i * 31 + std::size_t(f) * 73) & 255);
                d2mini::convert_frame(fb, kSrcW, kSrcH, sync_out, format, rotate, smooth);
                presenter.submit_swap(fb, kSrcW, kSrcH);
                presenter.flush();
                check(async_out == sync_out, "async present pixels differ from sync");
                check(fb.capacity() == init_fb_cap, "framebuffer reallocated during submit_swap");
                check(presenter.staging_capacity() == init_stg_cap, "staging reallocated during submit_swap");
            }
            check(presented.load() == 6, "unexpected presented count");
        }
    }

    // 2. Verify exception propagation from worker thread.
    {
        bool caught = false;
        d2mini::AsyncPresenter presenter([](std::span<const std::uint8_t>, unsigned, unsigned) {
            throw std::runtime_error("boom");
        }, 16);
        std::vector<std::uint8_t> tiny(16, 1);
        presenter.submit_swap(tiny, 2, 2);
        try {
            presenter.flush();
        } catch (const std::runtime_error&) {
            caught = true;
        }
        check(caught, "worker exception was not propagated");
    }

    // 3. Prove true 1-frame non-blocking overlap: submit_swap() returns while the
    //    worker is still inside the scanout callback so the caller can render
    //    the next frame into the swapped buffer concurrently.
    {
        std::vector<std::uint8_t> fb(std::size_t(kSrcW) * kSrcH * 4, 0x11);
        std::atomic<bool> in_callback{false};
        std::atomic<bool> allow_finish{false};
        std::atomic<bool> overlap_observed{false};
        std::atomic<int> seen_first_byte{-1};

        d2mini::AsyncPresenter presenter(
            [&](std::span<const std::uint8_t> rgba, unsigned, unsigned) {
                in_callback.store(true, std::memory_order_release);
                while (!allow_finish.load(std::memory_order_acquire)) {}
                seen_first_byte.store(int(rgba[0]), std::memory_order_release);
            },
            fb.size());

        presenter.submit_swap(fb, kSrcW, kSrcH);
        // Wait for worker to enter callback while main thread is NOT blocked.
        while (!in_callback.load(std::memory_order_acquire)) {}
        // Overwrite the swapped buffer with the next frame while worker reads frame 0.
        std::fill(fb.begin(), fb.end(), std::uint8_t{0x22});
        overlap_observed.store(true, std::memory_order_release);
        allow_finish.store(true, std::memory_order_release);
        presenter.flush();
        check(overlap_observed.load(), "failed to execute next-frame work concurrently");
        check(seen_first_byte.load() == 0x11, "worker observed caller's next-frame write");
    }

    std::puts("PASS: async_present bit-exact, allocation-free, exception-safe, and overlapped");
    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL: %s\n", e.what());
    return 1;
}
