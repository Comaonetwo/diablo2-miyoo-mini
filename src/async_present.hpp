// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>
#include <mutex>
#include <span>
#include <thread>
#include <utility>
#include <vector>

namespace d2mini {

// Single-stage double-buffered presenter for dual-core handheld scanout.
// Pre-allocates one staging buffer so steady-state submit_swap() performs an
// O(1) vector swap (zero per-frame heap allocations, zero 1.92 MiB memcpy)
// and overlaps Core 2's NEON scanout with Core 1's next frame render.
class AsyncPresenter {
public:
    using Callback = std::function<void(std::span<const std::uint8_t>, unsigned, unsigned)>;

    AsyncPresenter(Callback callback, std::size_t reserve_bytes = 800u * 600u * 4u)
        : callback_(std::move(callback)), staging_(reserve_bytes) {
        worker_ = std::thread([this] { run(); });
    }
    ~AsyncPresenter() {
        stop_and_join();
    }
    AsyncPresenter(const AsyncPresenter&) = delete;
    AsyncPresenter& operator=(const AsyncPresenter&) = delete;

    void submit_swap(std::vector<std::uint8_t>& frame, unsigned width, unsigned height) {
        std::unique_lock lock(mutex_);
        cv_.wait(lock, [this] { return !busy_; });
        rethrow_locked();
        if (staging_.size() == frame.size()) {
            staging_.swap(frame);
        } else {
            staging_.assign(frame.begin(), frame.end());
        }
        width_ = width;
        height_ = height;
        busy_ = true;
        lock.unlock();
        cv_.notify_one();
    }

    void submit_copy(std::span<const std::uint8_t> frame, unsigned width, unsigned height) {
        std::unique_lock lock(mutex_);
        cv_.wait(lock, [this] { return !busy_; });
        rethrow_locked();
        staging_.assign(frame.begin(), frame.end());
        width_ = width;
        height_ = height;
        busy_ = true;
        lock.unlock();
        cv_.notify_one();
    }

    void flush() {
        std::unique_lock lock(mutex_);
        cv_.wait(lock, [this] { return !busy_; });
        rethrow_locked();
    }

    std::size_t staging_capacity() const {
        std::lock_guard lock(mutex_);
        return staging_.capacity();
    }

private:
    void rethrow_locked() {
        if (error_) {
            auto err = error_;
            error_ = nullptr;
            std::rethrow_exception(err);
        }
    }
    void stop_and_join() {
        {
            std::lock_guard lock(mutex_);
            stop_ = true;
        }
        cv_.notify_one();
        if (worker_.joinable()) worker_.join();
    }
    void run() {
        std::unique_lock lock(mutex_);
        for (;;) {
            cv_.wait(lock, [this] { return busy_ || stop_; });
            if (!busy_ && stop_) break;
            const unsigned w = width_, h = height_;
            const std::span<const std::uint8_t> view(staging_.data(), staging_.size());
            lock.unlock();
            std::exception_ptr err;
            try {
                callback_(view, w, h);
            } catch (...) {
                err = std::current_exception();
            }
            lock.lock();
            if (err && !error_) error_ = err;
            busy_ = false;
            cv_.notify_one();
        }
    }

    Callback callback_;
    mutable std::mutex mutex_;
    std::condition_variable cv_;
    std::vector<std::uint8_t> staging_;
    unsigned width_ = 0, height_ = 0;
    bool busy_ = false;
    bool stop_ = false;
    std::exception_ptr error_;
    std::thread worker_;
};

}  // namespace d2mini
