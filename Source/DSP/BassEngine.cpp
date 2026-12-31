#include "BassEngine.h"

namespace hondo::dsp
{

namespace
{
    constexpr int kCoefficientInterval = 8; // samples between filter updates while Frequency moves
}

void BassEngine::prepare (double newSampleRate, int numChannels)
{
    sampleRate = newSampleRate;
    limiter.prepare (sampleRate, numChannels);

    for (int ch = 0; ch < kMaxChannels; ++ch)
        channel[(size_t) ch].dry.assign (ch < numChannels ? (size_t) limiter.getLatency() : 0, 0.0);

    splitCoefficients.prepare (sampleRate);
    generatorCoefficients.prepare (sampleRate);

    frequencyOctaves.prepare (sampleRate, 30.0);
    intensityDb.prepare (sampleRate, 15.0);
    outputGain.prepare (sampleRate, 15.0);
    originalBass.prepare (sampleRate, 15.0);
    bypass.prepare (sampleRate, 8.0);
    noteLeak = 1.0 - onePoleCoeff (40.0, sampleRate);

    snapSettings();
    reset();
}

void BassEngine::reset() noexcept
{
    for (auto& c : channel)
    {
        c.split.reset();
        c.generator.reset();
        std::fill (c.dry.begin(), c.dry.end(), 0.0);
        c.previous = { 0.0, 0.0 };
    }

    limiter.reset();
    noteRe = noteIm = 0.0;
    dryPos = 0;
}

void BassEngine::setSettings (const Settings& s) noexcept
{
    frequencyOctaves.setTarget (std::log2 (std::clamp (s.frequencyHz, FrequencyProcessor::kMinHz, FrequencyProcessor::kMaxHz)));
    intensityDb.setTarget (s.intensityDb);
    outputGain.setTarget (s.outputDb <= kOutputOffDb ? 0.0 : dbToGain (s.outputDb));
    originalBass.setTarget (s.originalBass ? 1.0 : 0.0);
    bypass.setTarget (s.bypass ? 1.0 : 0.0);
}

void BassEngine::snapSettings() noexcept
{
    for (auto* p : { &frequencyOctaves, &intensityDb, &outputGain, &originalBass, &bypass })
        p->snap();

    updateFrequency();
    harmonicGain = dbToGain (intensityDb.getCurrent());
}

void BassEngine::updateFrequency() noexcept
{
    const double hz = std::exp2 (frequencyOctaves.getCurrent());
    splitCoefficients.setFrequency (hz, sampleRate);
    generatorCoefficients.setFrequency (hz, sampleRate);
    coefficientCountdown = kCoefficientInterval;
}

template <typename Sample>
void BassEngine::process (Sample* const* channels, int numChannels, int numSamples) noexcept
{
    numChannels = std::min (numChannels, kMaxChannels);

    std::array<double, kMaxChannels> inputPeak {}, outputPeak {};
    double bassPeak = 0.0, harmonicPeak = 0.0, lowestGuardGain = 1.0;

    for (int i = 0; i < numSamples; ++i)
    {
        if (frequencyOctaves.isSmoothing())
        {
            frequencyOctaves.next();

            if (--coefficientCountdown <= 0 || ! frequencyOctaves.isSmoothing())
                updateFrequency();
        }

        if (intensityDb.isSmoothing())
            harmonicGain = dbToGain (intensityDb.next());

        const double keepBass = originalBass.next(), output = outputGain.next(), bypassed = bypass.next();

        std::array<double, kMaxChannels> frame {}, dry {}, harmonics {}, body {};
        double envelopePower = 0.0;

        for (int ch = 0; ch < numChannels; ++ch)
        {
            const auto n = (size_t) ch;
            auto& c = channel[n];
            double x = (double) channels[ch][i];

            if (! std::isfinite (x)) // a broken plug-in upstream must not lock ours up
                x = 0.0;

            inputPeak[n] = std::max (inputPeak[n], std::abs (x));
            dry[n] = std::exchange (c.dry[(size_t) dryPos], x);

            const auto bands = c.split.process (splitCoefficients, x);
            body[n] = keepBass >= 1.0 ? x : bands.above + keepBass * (x - bands.above);
            harmonics[n] = c.generator.generate (generatorCoefficients, bands.original);
            envelopePower = std::max (envelopePower, c.generator.getEnvelopePower());
            bassPeak = std::max (bassPeak, std::abs (bands.original));

            // Rotation from sample to sample, weighted by energy: the frequency of the note.
            const auto z = c.generator.getAnalytic();
            noteRe += z.i * c.previous.i + z.q * c.previous.q;
            noteIm += z.q * c.previous.i - z.i * c.previous.q;
            c.previous = z;
        }

        noteRe *= noteLeak;
        noteIm *= noteLeak;

        // One gain for both channels, so the stereo image cannot move.
        const double gain = harmonicGain * HarmonicGenerator::dynamicsGain (generatorCoefficients.expansion, envelopePower);

        for (int ch = 0; ch < numChannels; ++ch)
        {
            const auto n = (size_t) ch;
            const double h = channel[n].generator.shape (generatorCoefficients, harmonics[n], gain);
            harmonicPeak = std::max (harmonicPeak, std::abs (h));
            frame[n] = (body[n] + h) * output;
        }

        const double guardGain = limiter.process (frame.data(), numChannels);

        if (bypassed < 0.5)
            lowestGuardGain = std::min (lowestGuardGain, guardGain);

        for (int ch = 0; ch < numChannels; ++ch)
        {
            const auto n = (size_t) ch;
            const double y = bypassed >= 1.0 ? dry[n]
                           : bypassed <= 0.0 ? frame[n]
                                             : frame[n] + bypassed * (dry[n] - frame[n]);
            outputPeak[n] = std::max (outputPeak[n], std::abs (y));
            channels[ch][i] = (Sample) y;
        }

        if (++dryPos >= limiter.getLatency())
            dryPos = 0;
    }

    for (int ch = 0; ch < numChannels; ++ch)
    {
        meters.input[(size_t) ch].push ((float) gainToDb (inputPeak[(size_t) ch]));
        meters.output[(size_t) ch].push ((float) gainToDb (outputPeak[(size_t) ch]));
    }

    meters.originalBass.push ((float) gainToDb (bassPeak));
    meters.harmonics.push ((float) gainToDb (harmonicPeak));
    meters.limiterReduction.push ((float) -gainToDb (lowestGuardGain));

    double envelopePower = 0.0;
    for (int ch = 0; ch < numChannels; ++ch)
        envelopePower = std::max (envelopePower, channel[(size_t) ch].generator.getEnvelopePower());

    const double noteLevel = gainToDb (std::sqrt (envelopePower));
    meters.noteHz.store (noteLevel > -70.0 ? (float) (std::atan2 (noteIm, noteRe) * sampleRate / (2.0 * kPi)) : 0.0f, std::memory_order_relaxed);
    meters.noteDb.store ((float) noteLevel, std::memory_order_relaxed);
    meters.blockCounter.fetch_add (1, std::memory_order_release);
}

template void BassEngine::process<float>  (float* const*,  int, int) noexcept;
template void BassEngine::process<double> (double* const*, int, int) noexcept;

} // namespace hondo::dsp
