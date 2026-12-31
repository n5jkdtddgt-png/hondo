#include "OutputLimiter.h"
#include "DspMath.h"

namespace hondo::dsp
{

namespace { constexpr double kReleaseMs = 60.0; }

//==============================================================================
void OutputLimiter::SlidingMinimum::prepare (int windowLength)
{
    window = windowLength;
    entries.assign ((size_t) windowLength, {});
    reset();
}

void OutputLimiter::SlidingMinimum::reset() noexcept
{
    head = count = 0;
    now = 0;
}

double OutputLimiter::SlidingMinimum::process (double value) noexcept
{
    const int capacity = (int) entries.size();
    const auto at = [&] (int i) -> Entry& { return entries[(size_t) ((head + i) % capacity)]; };

    if (count > 0 && at (0).index <= now - window)
    {
        head = (head + 1) % capacity;
        --count;
    }

    while (count > 0 && at (count - 1).value >= value)
        --count;

    at (count++) = { value, now++ };
    return at (0).value;
}

//==============================================================================
void OutputLimiter::MovingAverage::prepare (int length)
{
    ring.assign ((size_t) length, 1.0);
    reset();
}

void OutputLimiter::MovingAverage::reset() noexcept
{
    std::fill (ring.begin(), ring.end(), 1.0);
    sum = (double) ring.size();
    pos = 0;
}

double OutputLimiter::MovingAverage::process (double value) noexcept
{
    sum += value - ring[(size_t) pos];
    ring[(size_t) pos] = value;

    if (++pos == (int) ring.size())
    {
        pos = 0;
        sum = 0.0; // rebuild once per lap so rounding errors never accumulate

        for (const double v : ring)
            sum += v;
    }

    return sum / (double) ring.size();
}

//==============================================================================
int OutputLimiter::latencyForSampleRate (double sampleRate) noexcept
{
    // About 1.4 ms, as a power of two so that every host compensates it easily.
    if (sampleRate > 100000.0) return 256;
    if (sampleRate > 50000.0)  return 128;
    return 64;
}

void OutputLimiter::prepare (double sampleRate, int numChannels)
{
    latency      = latencyForSampleRate (sampleRate);
    ceiling      = dbToGain (kCeilingDb);
    releaseCoeff = onePoleCoeff (kReleaseMs, sampleRate);

    for (int ch = 0; ch < kMaxChannels; ++ch)
        delay[(size_t) ch].assign (ch < numChannels ? (size_t) latency : 0, 0.0);

    // Combined smoothing length = latency + 1 = window of the sliding minimum.
    minimum.prepare (latency + 1);
    smoothA.prepare (latency / 2 + 1);
    smoothB.prepare (latency / 2 + 1);
    reset();
}

void OutputLimiter::reset() noexcept
{
    for (auto& d : delay)
        std::fill (d.begin(), d.end(), 0.0);

    minimum.reset();
    smoothA.reset();
    smoothB.reset();
    delayPos = 0;
    held = 1.0;
}

double OutputLimiter::process (double* frame, int numChannels) noexcept
{
    double peak = 0.0;

    for (int ch = 0; ch < numChannels; ++ch)
        peak = std::max (peak, std::abs (frame[ch]));

    const double needed = minimum.process (peak > ceiling ? ceiling / peak : 1.0);
    held = std::min (needed, held + releaseCoeff * (1.0 - held));

    const double gain = std::min (1.0, smoothB.process (smoothA.process (held)));

    for (int ch = 0; ch < numChannels; ++ch)
    {
        auto& slot = delay[(size_t) ch][(size_t) delayPos];
        const double delayed = slot;
        slot = frame[ch];
        frame[ch] = gain < 1.0 ? std::clamp (delayed * gain, -ceiling, ceiling) : delayed;
    }

    delayPos = (delayPos + 1) % latency;
    return gain;
}

} // namespace hondo::dsp
