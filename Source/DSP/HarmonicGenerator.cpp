#include "HarmonicGenerator.h"

namespace hondo::dsp
{

namespace
{
    constexpr double kAttackMs = 3.0, kReleaseMs = 30.0;

    // Keeps the division defined in silence; far below 24-bit noise.
    constexpr double kFloorPower = 1.0e-14;

    // Phases that make the sum of the five partials as flat as possible: its
    // peak is 1.02 times the peak of the bass, against 1.97 with aligned phases.
    constexpr std::array<double, HarmonicGenerator::kCount> kPhases { 3.19258946, 4.84997665, 3.18654318, 2.09594741, 0.17223449 };

    struct Rotations
    {
        std::array<double, HarmonicGenerator::kCount> re {}, im {};

        Rotations() noexcept
        {
            for (size_t n = 0; n < re.size(); ++n)
            {
                re[n] = HarmonicGenerator::kWeights[n] * std::cos (kPhases[n]);
                im[n] = HarmonicGenerator::kWeights[n] * std::sin (kPhases[n]);
            }
        }
    };

    const Rotations rotations;
}

void HarmonicGenerator::Coefficients::prepare (double sampleRate) noexcept
{
    quadrature.prepare (sampleRate);
    attack  = onePoleCoeff (kAttackMs, sampleRate);
    release = onePoleCoeff (kReleaseMs, sampleRate);
}

void HarmonicGenerator::Coefficients::setFrequency (double hz, double sampleRate) noexcept
{
    highpass.setCutoff (hz, sampleRate);
    lowpass.setCutoff (topCutoff (hz), sampleRate);
    expansion = expansionFor (hz);
}

double HarmonicGenerator::expansionFor (double hz) noexcept
{
    // From 1.25:1 at 32 Hz to 1.08:1 at 256 Hz, after the spacing of the
    // equal-loudness contours between the note and its harmonics.
    return 0.25 - 0.17 * std::log2 (hz / 32.0) / 3.0;
}

void HarmonicGenerator::reset() noexcept
{
    quadrature.reset();
    highpass.reset();
    lowpass.reset();
    z = { 0.0, 0.0 };
    envelope = 0.0;
}

double HarmonicGenerator::generate (const Coefficients& c, double bass) noexcept
{
    z = quadrature.process (c.quadrature, bass);
    const double power = z.i * z.i + z.q * z.q;
    envelope += (power > envelope ? c.attack : c.release) * (power - envelope);

    // A smooth maximum of the instant and the followed power. On an attack the
    // ratio below can never exceed 1.19, so the high powers cannot explode.
    const double level2 = std::sqrt (0.5 * (power * power + envelope * envelope)) + kFloorPower;
    const double scale = 1.0 / std::sqrt (level2);
    const double ui = z.i * scale, uq = z.q * scale;

    double re = z.i, im = z.q, sum = 0.0;

    for (size_t n = 0; n < (size_t) kCount; ++n)
    {
        const double nextRe = re * ui - im * uq;
        im = re * uq + im * ui;
        re = nextRe;
        sum += rotations.re[n] * re - rotations.im[n] * im;
    }

    return sum;
}

double HarmonicGenerator::shape (const Coefficients& c, double harmonics, double gain) noexcept
{
    return lowpass.lowpass (c.lowpass, highpass.highpass (c.highpass, harmonics * gain));
}

double HarmonicGenerator::dynamicsGain (double expansion, double envelopePower) noexcept
{
    constexpr double referencePower = 0.015848931924611134; // -18 dB
    constexpr double minRatio = 1.0e-6, maxRatio = 15.848931924611133; // -60 dB, +12 dB
    return std::pow (std::clamp (envelopePower / referencePower, minRatio, maxRatio), 0.5 * expansion);
}

double HarmonicGenerator::partialGain (int harmonic, double hz, double frequencyControl) noexcept
{
    if (harmonic < kFirst || harmonic >= kFirst + kCount)
        return 0.0;

    const auto fourth = [] (double r) { return r * r * r * r; };
    const double f = hz * harmonic;
    const double high = 1.0 / std::sqrt (1.0 + fourth (frequencyControl / f));
    const double low  = 1.0 / std::sqrt (1.0 + fourth (f / topCutoff (frequencyControl)));
    return kWeights[(size_t) (harmonic - kFirst)] * high * low;
}

} // namespace hondo::dsp
