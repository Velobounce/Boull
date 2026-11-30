#pragma once
#include "click_timing.hpp"
#include <atomic>
#include <cstdint>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <thread>

// Platform input only. The worker must never call JNI or graphics.
class ClickWorker {
public:
    using Clock = std::chrono::steady_clock;
    struct Snapshot {
        bool enabled = false;
        bool onlyWhileHolding = true;
        int minCps = 10;
        int maxCps = 14;
        std::uintptr_t window = 0;
        unsigned long processId = 0;
        Clock::time_point published{};
    };
    ~ClickWorker() { Stop(); }
    void Start(std::function<bool(const Snapshot&)> dispatch) {
        Stop();
        thread_ = std::jthread([this, dispatch = std::move(dispatch)](std::stop_token stop) {
            std::mt19937 rng(std::random_device{}());
            double smooth = 0, target = 0;
            int remaining = 0;
            bool initialized = false, armed = false;
            Clock::time_point deadline{};
            std::stop_callback wake(stop, [this] { wake_.notify_all(); });
            while (!stop.stop_requested()) {
                std::unique_lock lock(mutex_);
                const Snapshot state = state_;
                const auto now = Clock::now();
                if (!state.enabled || now - state.published > std::chrono::milliseconds(250)) {
                    armed = initialized = false;
                    wake_.wait_for(lock, std::chrono::milliseconds(4));
                    continue;
                }
                const auto interval = [&] {
                    return ClickTiming::Next<Clock>(state.minCps, state.maxCps, rng,
                        smooth, target, remaining, initialized);
                };
                if (!armed) { deadline = now + interval(); armed = true; }
                if (now < deadline) { wake_.wait_until(lock, deadline); continue; }
                lock.unlock();
                if (stop.stop_requested()) break;
                const auto started = Clock::now();
                if (dispatch(state)) ++sent_;
                // The press/release duration is part of the click interval.
                // Never compress an overdue interval into a catch-up burst.
                deadline = (std::max)(started + interval(),
                    Clock::now() + std::chrono::milliseconds(1));
            }
        });
    }
    void Publish(Snapshot state) {
        state.minCps = (std::clamp)(state.minCps, 1, 50);
        state.maxCps = (std::clamp)(state.maxCps, state.minCps, 50);
        state.published = Clock::now();
        bool changed;
        {
            std::lock_guard lock(mutex_);
            changed = state.enabled != state_.enabled ||
                state.onlyWhileHolding != state_.onlyWhileHolding ||
                state.minCps != state_.minCps || state.maxCps != state_.maxCps ||
                state.window != state_.window || state.processId != state_.processId;
            state_ = state;
        }
        if (changed) wake_.notify_one();
    }
    bool EnabledFor(std::uintptr_t window) {
        std::lock_guard lock(mutex_);
        return state_.enabled && state_.window == window &&
            Clock::now() - state_.published <= std::chrono::milliseconds(250);
    }
    void Stop() {
        if (!thread_.joinable()) return;
        thread_.request_stop(); wake_.notify_all(); thread_.join();
    }
    bool Running() const { return thread_.joinable(); }
    unsigned long Sent() const { return sent_.load(std::memory_order_relaxed); }
private:
    std::mutex mutex_;
    std::condition_variable wake_;
    Snapshot state_;
    std::jthread thread_;
    std::atomic<unsigned long> sent_{0};
};
