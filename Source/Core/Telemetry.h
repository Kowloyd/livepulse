#pragma once
#include <array>
#include <atomic>
#include <cstdint>

namespace lp
{
/** Lock-free, one-way data for the GUI. Written by the audio thread, read by the editor. */
struct Telemetry
{
    static constexpr int kScopeSize = 4096;
    struct Point { std::atomic<float> gainL { 1.0f }, gainR { 1.0f }, rate { 0.0f }, depth { 0.0f }; };

    std::array<Point, kScopeSize> scope;
    std::atomic<std::uint32_t> writeIndex { 0 };
    std::atomic<float> pointsPerSecond { 1000.0f };

    std::atomic<float> rate { 0.0f }, depth { 0.0f }, follower { 0.0f };
    std::atomic<float> peakL { 0.0f }, peakR { 0.0f }, peakHold { 0.0f };
    std::atomic<float> correlation { 1.0f }, appliedWidth { 1.0f }, pan { 0.0f };
    std::atomic<std::uint32_t> triggerCount { 0 };
    std::atomic<int> lastCcValue { -1 };
    std::array<std::atomic<float>, 8> matrixValues {};

    void pushPoint (double gl, double gr, double hz, double d) noexcept
    {
        const auto i = writeIndex.load (std::memory_order_relaxed);
        auto& p = scope[i % kScopeSize];
        p.gainL.store (float (gl), std::memory_order_relaxed);
        p.gainR.store (float (gr), std::memory_order_relaxed);
        p.rate.store (float (hz), std::memory_order_relaxed);
        p.depth.store (float (d), std::memory_order_relaxed);
        writeIndex.store (i + 1, std::memory_order_release);
    }
    static void raise (std::atomic<float>& a, float v) noexcept
    {
        if (v > a.load (std::memory_order_relaxed)) a.store (v, std::memory_order_relaxed);
    }
};
} // namespace lp
