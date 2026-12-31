#pragma once

#include "DspMath.h"

#include <array>
#include <vector>

namespace hondo::dsp
{

/** Look-ahead brickwall limiter for the output stage.

    A sliding minimum finds the gain every upcoming peak needs, a release stage
    lets it recover, and two cascaded moving averages turn it into a smooth ramp
    that is fully down exactly when the peak leaves the delay line.
*/
class OutputLimiter
{
public:
    static constexpr double kCeilingDb = -0.1;

    /** Allocates; call from prepareToPlay only. */
    void prepare (double sampleRate, int numChannels);
    void reset() noexcept;

    /** Processes one frame in place (delayed by the latency); returns the gain applied. */
    double process (double* frame, int numChannels) noexcept;

    static int latencyForSampleRate (double sampleRate) noexcept;
    int getLatency() const noexcept { return latency; }

private:
    class SlidingMinimum
    {
    public:
        void prepare (int windowLength);
        void reset() noexcept;
        double process (double value) noexcept;

    private:
        struct Entry { double value; long long index; };
        std::vector<Entry> entries;
        int head = 0, count = 0, window = 1;
        long long now = 0;
    };

    class MovingAverage
    {
    public:
        void prepare (int length);
        void reset() noexcept;
        double process (double value) noexcept;

    private:
        std::vector<double> ring;
        double sum = 0.0;
        int pos = 0;
    };

    std::array<std::vector<double>, kMaxChannels> delay;
    int delayPos = 0, latency = 0;
    SlidingMinimum minimum;
    MovingAverage smoothA, smoothB;
    double ceiling = 1.0, held = 1.0, releaseCoeff = 1.0;
};

} // namespace hondo::dsp
