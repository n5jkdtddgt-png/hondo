#pragma once

#include "QuadratureNetwork.h"
#include "StateVariableFilter.h"

#include <array>

namespace hondo::dsp
{

/** Builds harmonics 2 to 6 of the bass band.

    The band becomes an analytic signal z = A·e^{jφ}. Its n-th power turns n times
    as fast, so Re(z^n) is the n-th harmonic and nothing else: no DC, no
    leftover fundamental, no difference tones. Dividing by a smooth envelope
    raised to n-1 keeps the harmonics proportional to the level of the note, so
    the timbre does not change between soft and loud notes.

    Being a product of band-limited signals, the result ends near six times the
    Frequency control (about 1.5 kHz at most): there is nothing to alias.
*/
class HarmonicGenerator
{
public:
    static constexpr int kFirst = 2, kCount = 5;
    static constexpr double kReferenceDb = -18.0;

    /** Relative amplitudes, normalised so that their powers add up to one. */
    static constexpr std::array<double, kCount> kWeights { 0.68044532, 0.57837852, 0.37424493, 0.21774250, 0.12248016 };

    struct Coefficients
    {
        QuadratureNetwork::Coefficients quadrature;
        SvfCoefficients highpass, lowpass;
        double attack = 1.0, release = 1.0, expansion = 0.0;

        void prepare (double sampleRate) noexcept;
        void setFrequency (double hz, double sampleRate) noexcept;
    };

    void reset() noexcept;

    /** Follows the envelope and returns the un-shaped harmonics. */
    double generate (const Coefficients&, double bass) noexcept;

    /** Applies the dynamics gain and limits the result to the useful band. */
    double shape (const Coefficients&, double harmonics, double gain) noexcept;

    /** Smoothed power of the analytic bass (amplitude squared). */
    double getEnvelopePower() const noexcept { return envelope; }

    /** The ear's loudness grows faster with level in the bass than higher up, so
        the harmonics are expanded slightly to keep the dynamics of the note. */
    static double dynamicsGain (double expansion, double envelopePower) noexcept;
    static double expansionFor (double frequencyControl) noexcept;

    QuadratureNetwork::Analytic getAnalytic() const noexcept { return z; }

    /** Level of one harmonic after shaping, relative to a fundamental at `hz`. */
    static double partialGain (int harmonic, double hz, double frequencyControl) noexcept;

private:
    static double topCutoff (double frequencyControl) noexcept { return 8.0 * frequencyControl; }

    QuadratureNetwork quadrature;
    StateVariableFilter highpass, lowpass;
    QuadratureNetwork::Analytic z { 0.0, 0.0 };
    double envelope = 0.0;
};

} // namespace hondo::dsp
