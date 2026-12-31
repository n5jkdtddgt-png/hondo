#pragma once

#include <array>
#include <atomic>

namespace hondo::dsp
{

/** Lock-free mailbox from the audio thread to the interface. Levels in dB. */
struct MeterBus
{
    static constexpr float kFloorDb = -120.0f;

    /** A maximum that the reader takes and clears in one step. */
    class PeakCell
    {
    public:
        explicit PeakCell (float restValue) : rest (restValue), value (restValue) {}

        void push (float v) noexcept
        {
            auto current = value.load (std::memory_order_relaxed);
            while (v > current && ! value.compare_exchange_weak (current, v, std::memory_order_relaxed)) {}
        }

        float take() noexcept { return value.exchange (rest, std::memory_order_relaxed); }

    private:
        const float rest;
        std::atomic<float> value;
    };

    std::array<PeakCell, 2> input  { PeakCell { kFloorDb }, PeakCell { kFloorDb } };
    std::array<PeakCell, 2> output { PeakCell { kFloorDb }, PeakCell { kFloorDb } };
    PeakCell originalBass { kFloorDb }, harmonics { kFloorDb };
    PeakCell limiterReduction { 0.0f };

    // Followed bass note: its frequency (0 = none) and level.
    std::atomic<float> noteHz { 0.0f }, noteDb { kFloorDb };
    std::atomic<unsigned> blockCounter { 0 };
};

} // namespace hondo::dsp
