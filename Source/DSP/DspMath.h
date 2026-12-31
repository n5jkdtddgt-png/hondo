#pragma once

#include <algorithm>
#include <cmath>

namespace hondo::dsp
{

inline constexpr int kMaxChannels = 2;
inline constexpr double kPi = 3.14159265358979323846;

inline double gainToDb (double gain) noexcept
{
    constexpr double floorGain = 1.0e-6; // -120 dB
    return 20.0 * std::log10 (std::max (gain, floorGain));
}

inline double dbToGain (double db) noexcept
{
    return std::exp (db * 0.11512925464970228420); // ln(10) / 20
}

/** Coefficient of a one-pole filter that covers 63 % of a step in `ms`. */
inline double onePoleCoeff (double ms, double sampleRate) noexcept
{
    return ms <= 0.0 ? 1.0 : 1.0 - std::exp (-1000.0 / (ms * sampleRate));
}

/** Exact comparison, on purpose: used to detect "still at rest". */
inline bool differs (double a, double b) noexcept { return a < b || a > b; }

/** One-pole parameter smoother that lands exactly on its target. */
class SmoothedParameter
{
public:
    void prepare (double sampleRate, double timeMs) noexcept { coeff = onePoleCoeff (timeMs, sampleRate); }
    void setTarget (double newTarget) noexcept               { target = newTarget; }
    void snap() noexcept                                     { current = target; }
    bool isSmoothing() const noexcept                        { return differs (current, target); }
    double getCurrent() const noexcept                       { return current; }

    double next() noexcept
    {
        if (isSmoothing())
        {
            current += coeff * (target - current);

            if (std::abs (target - current) < 1.0e-5)
                current = target;
        }

        return current;
    }

private:
    double current = 0.0, target = 0.0, coeff = 1.0;
};

} // namespace hondo::dsp
