#pragma once

#include "DspMath.h"

namespace hondo::dsp
{

/** Coefficients of a second-order Butterworth section, shared by both channels. */
struct SvfCoefficients
{
    double a1 = 1.0, a2 = 0.0, a3 = 0.0;
    static constexpr double k = 1.41421356237309504880; // 1 / Q

    void setCutoff (double hz, double sampleRate) noexcept
    {
        const double g = std::tan (kPi * std::min (hz, 0.45 * sampleRate) / sampleRate);
        a1 = 1.0 / (1.0 + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }
};

/** Trapezoidal state-variable filter. Its state is the energy of the analogue
    prototype, so the cutoff can move while audio runs without clicks. */
class StateVariableFilter
{
public:
    void reset() noexcept { ic1 = ic2 = 0.0; }

    double lowpass (const SvfCoefficients& c, double x) noexcept
    {
        advance (c, x);
        return v2;
    }

    double highpass (const SvfCoefficients& c, double x) noexcept
    {
        advance (c, x);
        return x - SvfCoefficients::k * v1 - v2;
    }

private:
    void advance (const SvfCoefficients& c, double x) noexcept
    {
        const double v3 = x - ic2;
        v1 = c.a1 * ic1 + c.a2 * v3;
        v2 = ic2 + c.a2 * ic1 + c.a3 * v3;
        ic1 = 2.0 * v1 - ic1;
        ic2 = 2.0 * v2 - ic2;
    }

    double ic1 = 0.0, ic2 = 0.0, v1 = 0.0, v2 = 0.0;
};

} // namespace hondo::dsp
