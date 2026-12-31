#pragma once

#include "StateVariableFilter.h"

namespace hondo::dsp
{

/** Splits the input at the Frequency control (Linkwitz-Riley, 24 dB/oct).

    `original` is the bass that feeds the harmonic generator, already free of
    DC and subsonic rumble. `above` is what remains when Original Bass is out.
*/
class FrequencyProcessor
{
public:
    static constexpr double kMinHz = 32.0, kMaxHz = 256.0;
    static constexpr double kSubsonicHz = 16.0;

    struct Bands { double original, above; };

    /** Cutoffs, shared by both channels. */
    struct Coefficients
    {
        SvfCoefficients split, subsonic;

        void prepare (double sampleRate) noexcept                    { subsonic.setCutoff (kSubsonicHz, sampleRate); }
        void setFrequency (double hz, double sampleRate) noexcept    { split.setCutoff (hz, sampleRate); }
    };

    void reset() noexcept
    {
        for (auto* f : { &lowA, &lowB, &highA, &highB, &subsonic })
            f->reset();
    }

    Bands process (const Coefficients& c, double x) noexcept
    {
        const double low  = lowB.lowpass (c.split, lowA.lowpass (c.split, x));
        const double high = highB.highpass (c.split, highA.highpass (c.split, x));
        return { subsonic.highpass (c.subsonic, low), high };
    }

private:
    StateVariableFilter lowA, lowB, highA, highB, subsonic;
};

} // namespace hondo::dsp
