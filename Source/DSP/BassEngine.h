#pragma once

#include "FrequencyProcessor.h"
#include "HarmonicGenerator.h"
#include "MeterBus.h"
#include "OutputLimiter.h"

#include <utility>
#include <vector>

namespace hondo::dsp
{

/** The whole signal path. Plain C++, no framework.

      input -> split -> bass -> harmonic generator -> Intensity --+
                 |                                                +-> Output -> peak guard
                 +-> full signal, or only what is above Frequency +

    With Original Bass in, the input reaches the sum untouched: no filter, no
    phase shift. Everything is computed in double precision.
*/
class BassEngine
{
public:
    static constexpr double kOutputOffDb = -60.0;

    struct Settings
    {
        double frequencyHz = 80.0, intensityDb = -10.0, outputDb = 0.0;
        bool originalBass = true, bypass = false;
    };

    /** Allocates; call from prepareToPlay only. */
    void prepare (double sampleRate, int numChannels);
    void reset() noexcept;

    void setSettings (const Settings&) noexcept;
    /** Jumps to the current settings, for the first block after a start. */
    void snapSettings() noexcept;

    template <typename Sample>
    void process (Sample* const* channels, int numChannels, int numSamples) noexcept;

    int getLatency() const noexcept     { return limiter.getLatency(); }
    MeterBus& getMeters() noexcept      { return meters; }

private:
    struct Channel
    {
        FrequencyProcessor split;
        HarmonicGenerator generator;
        std::vector<double> dry; // aligned with the peak guard, for bypass
        QuadratureNetwork::Analytic previous { 0.0, 0.0 };
    };

    void updateFrequency() noexcept;

    std::array<Channel, kMaxChannels> channel;
    FrequencyProcessor::Coefficients splitCoefficients;
    HarmonicGenerator::Coefficients generatorCoefficients;
    OutputLimiter limiter;
    MeterBus meters;

    SmoothedParameter frequencyOctaves, intensityDb, outputGain, originalBass, bypass;
    double sampleRate = 48000.0, harmonicGain = 0.0;
    double noteRe = 0.0, noteIm = 0.0, noteLeak = 1.0;
    int dryPos = 0, coefficientCountdown = 0;
};

} // namespace hondo::dsp
