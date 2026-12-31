#pragma once

#include "DspMath.h"

#include <array>

namespace hondo::dsp
{

/** Turns a bass signal into an analytic pair (in phase, quadrature).

    Two chains of four first-order allpass sections whose phases stay 90 degrees
    apart, within 0.1 degrees, from 16 to 640 Hz. The poles are fixed in hertz,
    so the result is the same at any sample rate.
*/
class QuadratureNetwork
{
public:
    struct Coefficients
    {
        std::array<double, 4> a {}, b {};

        void prepare (double sampleRate) noexcept
        {
            // Obtained by minimax optimisation: Tools/design_quadrature.py
            constexpr double polesA[] { 5.16880691, 37.50499092, 140.10996914, 579.91697656 };
            constexpr double polesB[] { 17.65770001, 73.08544886, 273.03032858, 1981.11482782 };

            for (size_t i = 0; i < 4; ++i)
            {
                a[i] = coefficient (polesA[i], sampleRate);
                b[i] = coefficient (polesB[i], sampleRate);
            }
        }

    private:
        static double coefficient (double hz, double sampleRate) noexcept
        {
            const double t = std::tan (kPi * hz / sampleRate);
            return (t - 1.0) / (t + 1.0);
        }
    };

    struct Analytic { double i, q; };

    void reset() noexcept { stateA.fill (0.0); stateB.fill (0.0); }

    Analytic process (const Coefficients& c, double x) noexcept
    {
        double i = x, q = x;

        for (size_t n = 0; n < 4; ++n)
        {
            i = allpass (c.a[n], stateA[n], i);
            q = allpass (c.b[n], stateB[n], q);
        }

        // Chain A lags chain B by 90 degrees, so A is the quadrature part.
        return { q, i };
    }

private:
    static double allpass (double c, double& state, double x) noexcept
    {
        const double y = c * x + state;
        state = x - c * y;
        return y;
    }

    std::array<double, 4> stateA {}, stateB {};
};

} // namespace hondo::dsp
