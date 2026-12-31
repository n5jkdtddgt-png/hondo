// Objective tests for the DSP engine. No framework: every check prints the
// measured figure, so the log doubles as a measurement report.

#include "../Source/DSP/BassEngine.h"

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <limits>
#include <new>
#include <random>
#include <string>
#include <vector>

using namespace hondo::dsp;

//==============================================================================
static std::atomic<bool> trapAllocations { false };
static std::atomic<int> trappedAllocations { 0 };

void* operator new (std::size_t n)
{
    if (trapAllocations) ++trappedAllocations;
    if (void* p = std::malloc (n ? n : 1)) return p;
    throw std::bad_alloc();
}
void operator delete (void* p) noexcept { if (trapAllocations) ++trappedAllocations; std::free (p); }
void operator delete (void* p, std::size_t) noexcept { if (trapAllocations) ++trappedAllocations; std::free (p); }

//==============================================================================
static int failures = 0, checks = 0;

static void check (bool ok, const std::string& what, double measured = 0.0, const char* unit = "")
{
    ++checks;
    if (! ok) ++failures;
    std::printf ("  [%s] %-72s %10.3f %s\n", ok ? " ok " : "FAIL", what.c_str(), measured, unit);
}

using Channel  = std::vector<double>;
using Audio    = std::vector<Channel>;
using Settings = BassEngine::Settings;

static std::string num (double v) { char b[32]; std::snprintf (b, sizeof b, "%g", v); return b; }

static Channel sine (double sr, double hz, double db, double seconds, double phase = 0.0)
{
    Channel x ((size_t) (sr * seconds));
    const double a = std::pow (10.0, db / 20.0);
    for (size_t i = 0; i < x.size(); ++i) x[i] = a * std::sin (phase + 2.0 * kPi * hz * (double) i / sr);
    return x;
}

static Channel add (Channel a, const Channel& b) { for (size_t i = 0; i < a.size(); ++i) a[i] += b[i]; return a; }
static double peak (const Channel& x, size_t from = 0) { double p = 0; for (size_t i = from; i < x.size(); ++i) p = std::max (p, std::abs (x[i])); return p; }

struct Rig
{
    BassEngine engine;

    Rig (double sr, int channels, const Settings& s)
    {
        engine.setSettings (s);
        engine.prepare (sr, channels);
    }

    Audio run (Audio audio, int block = 256, const std::function<void (int)>& beforeBlock = {})
    {
        const int total = (int) audio[0].size();
        for (int pos = 0; pos < total; pos += block)
        {
            if (beforeBlock) beforeBlock (pos);
            double* p[kMaxChannels] {};
            for (size_t ch = 0; ch < audio.size(); ++ch) p[ch] = audio[ch].data() + pos;
            engine.process (p, (int) audio.size(), std::min (block, total - pos));
        }
        return audio;
    }
};

// Amplitude of one frequency (Blackman-Harris window over the last n samples).
static double tone (const Channel& x, double sr, double hz, double seconds = 1.0)
{
    const size_t n = (size_t) (sr * seconds), from = x.size() - n;
    double re = 0, im = 0, w = 0;
    for (size_t i = 0; i < n; ++i)
    {
        const double t = 2.0 * kPi * (double) i / (double) n;
        const double h = 0.35875 - 0.48829 * std::cos (t) + 0.14128 * std::cos (2 * t) - 0.01168 * std::cos (3 * t);
        const double p = 2.0 * kPi * hz * (double) i / sr;
        re += h * x[from + i] * std::cos (p); im += h * x[from + i] * std::sin (p); w += h;
    }
    return 2.0 * std::hypot (re, im) / w;
}
static double toneDb (const Channel& x, double sr, double hz, double s = 1.0) { return 20.0 * std::log10 (tone (x, sr, hz, s) + 1e-15); }

// What the plug-in adds: output minus the aligned input.
static Channel added (const Channel& out, const Channel& in, int latency)
{
    Channel d (out.size(), 0.0);
    for (size_t i = (size_t) latency; i < out.size(); ++i) d[i] = out[i] - in[i - (size_t) latency];
    return d;
}

//==============================================================================
static void testBypassAndDry()
{
    std::puts ("Bypass and the untouched path");
    for (double sr : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 })
    {
        Settings s; s.bypass = true; s.intensityDb = 12.0; s.originalBass = false; s.outputDb = -9.0;
        const auto in = sine (sr, 61.0, 6.0, 0.4); // above full scale on purpose
        Rig rig (sr, 1, s);
        const auto out = rig.run ({ in });
        const double e = peak (added (out[0], in, rig.engine.getLatency()), (size_t) rig.engine.getLatency());
        check (e == 0.0, "bypass is bit exact at " + num (sr) + " Hz, latency " + std::to_string (rig.engine.getLatency()), e);
    }
    Settings s; s.intensityDb = 0.0;
    const auto in = sine (48000.0, 3000.0, -6.0, 1.0);
    Rig rig (48000.0, 1, s);
    const auto d = added (rig.run ({ in })[0], in, rig.engine.getLatency());
    check (gainToDb (peak (d, 24000)) < -100.0, "a 3 kHz tone passes untouched with Original Bass in", gainToDb (peak (d, 24000)), "dB");
}

static void testHarmonicSeries()
{
    std::puts ("Harmonic series (50 Hz at -18 dBFS, Frequency 80, Intensity 0)");
    const double sr = 48000.0;
    const auto in = sine (sr, 50.0, -18.0, 3.0);
    Settings s; s.intensityDb = 0.0;
    Rig rig (sr, 1, s);
    const auto d = added (rig.run ({ in })[0], in, rig.engine.getLatency());
    const double band = 1.0 / (1.0 + std::pow (50.0 / 80.0, 4)); // LR4 low-pass
    for (int n = 2; n <= 6; ++n)
    {
        const double expected = -18.0 + gainToDb (band) + gainToDb (HarmonicGenerator::partialGain (n, 50.0, 80.0));
        const double got = toneDb (d, sr, 50.0 * n);
        check (std::abs (got - expected) < 0.6, "harmonic " + std::to_string (n) + " (theory " + num (std::round (expected * 10) / 10) + " dB)", got, "dBFS");
    }
    check (toneDb (d, sr, 50.0) < -70.0, "fundamental left as it was", toneDb (d, sr, 50.0), "dBFS");
    double worst = -200.0;
    for (int n = 7; n <= 30; ++n) worst = std::max (worst, toneDb (d, sr, 50.0 * n));
    check (worst < -70.0, "nothing above the sixth harmonic", worst, "dBFS");
    double offset = 0; for (size_t i = d.size() - 48000; i < d.size(); ++i) offset += d[i] / 48000.0;
    check (gainToDb (std::abs (offset)) < -100.0, "no DC", gainToDb (std::abs (offset)), "dBFS");
}

static void testLevels()
{
    std::puts ("Level behaviour");
    const double sr = 48000.0;
    double h2ToH3[4]; int k = 0; double total[4];
    for (double level : { -42.0, -30.0, -18.0, -8.0 })
    {
        const auto in = sine (sr, 50.0, level, 3.0);
        Settings s; s.intensityDb = -6.0;
        Rig rig (sr, 1, s);
        const auto d = added (rig.run ({ in })[0], in, rig.engine.getLatency());
        h2ToH3[k] = toneDb (d, sr, 100.0) - toneDb (d, sr, 150.0);
        total[k++] = toneDb (d, sr, 100.0) - level;
    }
    check (std::abs (h2ToH3[0] - h2ToH3[3]) < 0.1, "timbre is the same at -42 and -8 dBFS (change of h2/h3)", h2ToH3[0] - h2ToH3[3], "dB");
    check (total[3] > total[0] && total[3] - total[0] < 9.0, "loud notes gain slightly more, following loudness growth", total[3] - total[0], "dB");

    for (double i : { -24.0, 0.0, 12.0 })
    {
        const auto in = sine (sr, 50.0, -40.0, 3.0);
        Settings a, b; a.intensityDb = -12.0; b.intensityDb = i;
        Rig ra (sr, 1, a), rb (sr, 1, b);
        const double got = toneDb (added (rb.run ({ in })[0], in, 64), sr, 100.0) - toneDb (added (ra.run ({ in })[0], in, 64), sr, 100.0);
        check (std::abs (got - (i + 12.0)) < 0.02, "Intensity is exact in dB (" + num (i) + " against -12)", got, "dB");
    }
    const auto in = sine (sr, 1000.0, -6.0, 1.5);
    for (double g : { -6.0, -24.0 })
    {
        Settings s; s.outputDb = g; Rig rig (sr, 1, s);
        const double got = toneDb (rig.run ({ in })[0], sr, 1000.0) + 6.0;
        check (std::abs (got - g) < 0.02, "Output " + num (g), got, "dB");
    }
    Settings s; s.outputDb = BassEngine::kOutputOffDb; Rig rig (sr, 1, s);
    check (peak (rig.run ({ in })[0]) == 0.0, "Output at the bottom stop is silence", 0.0);
}

static void testFrequencyControl()
{
    std::puts ("Frequency control and Original Bass");
    const double sr = 48000.0;
    for (double f : { 32.0, 80.0, 256.0 })
    {
        Settings s; s.frequencyHz = f; s.originalBass = false; s.intensityDb = -24.0;
        for (double ratio : { 0.5, 1.0, 4.0 })
        {
            const auto in = sine (sr, f * ratio, -20.0, 3.0);
            Rig rig (sr, 1, s);
            const double got = toneDb (rig.run ({ in })[0], sr, f * ratio) + 20.0;
            const double r4 = std::pow (ratio, 4), expected = gainToDb (r4 / (1.0 + r4));
            check (std::abs (got - expected) < 0.3, "Out, Frequency " + num (f) + ", tone at " + num (f * ratio) + " Hz (theory " + num (std::round (expected * 10) / 10) + ")", got, "dB");
        }
    }
    // The higher a note lies above Frequency, the less it is processed.
    const auto in = sine (sr, 400.0, -12.0, 2.0);
    Settings s; s.intensityDb = 0.0; Rig rig (sr, 1, s);
    const double got = toneDb (added (rig.run ({ in })[0], in, 64), sr, 800.0) + 12.0;
    check (got < -50.0, "a 400 Hz note makes no harmonics with Frequency at 80", got, "dB");
}

static void testPurity()
{
    std::puts ("Two notes at once (45 and 62 Hz, Frequency 100)");
    const double sr = 48000.0;
    const auto in = add (sine (sr, 45.0, -20.0, 5.0), sine (sr, 62.0, -20.0, 5.0));
    Settings s; s.frequencyHz = 100.0; s.intensityDb = 0.0;
    Rig rig (sr, 1, s);
    const auto d = added (rig.run ({ in })[0], in, 64);
    const double wanted = std::max (toneDb (d, sr, 90.0, 2.0), std::max (toneDb (d, sr, 107.0, 2.0), toneDb (d, sr, 124.0, 2.0)));
    const double beat = toneDb (d, sr, 17.0, 2.0);
    check (beat < wanted - 40.0, "difference tone (17 Hz mud) against the harmonics", beat - wanted, "dB");
}

static void testAliasing()
{
    std::puts ("Aliasing");
    // Same music at 44.1 kHz and 192 kHz: energy between 5 and 20 kHz can only
    // come from the generator, folded or not.
    for (double sr : { 44100.0, 192000.0 })
    {
        const auto in = add (sine (sr, 230.0, -9.0, 2.0), sine (sr, 171.0, -9.0, 2.0));
        Settings s; s.frequencyHz = 256.0; s.intensityDb = 0.0; s.outputDb = -12.0;
        Rig rig (sr, 1, s);
        const auto out = rig.run ({ in })[0];
        double worst = -200.0;
        for (double hz = 5000.0; hz < 20000.0; hz += 7.0) worst = std::max (worst, toneDb (out, sr, hz, 0.25));
        check (worst < -100.0, "worst line from 5 to 20 kHz, Frequency 256, at " + num (sr) + " Hz", worst, "dBFS");
    }
    const double sr = 44100.0;
    const auto in = sine (sr, 15000.0, -3.0, 2.0);
    Settings s; s.frequencyHz = 256.0; s.intensityDb = 24.0; Rig rig (sr, 1, s);
    const double got = gainToDb (peak (added (rig.run ({ in })[0], in, 64), 22050));
    check (got < -90.0, "a 15 kHz tone with Intensity at +24 adds nothing", got, "dBFS");
}

static void testSampleRates()
{
    std::puts ("Same sound at every sample rate (55 Hz)");
    double ref[5] {};
    for (double sr : { 48000.0, 44100.0, 88200.0, 96000.0, 192000.0 })
    {
        const auto in = sine (sr, 55.0, -18.0, 2.0);
        Settings s; s.intensityDb = 0.0; Rig rig (sr, 1, s);
        const auto d = added (rig.run ({ in })[0], in, rig.engine.getLatency());
        double worst = 0;
        for (int n = 2; n <= 6; ++n)
        {
            const double v = toneDb (d, sr, 55.0 * n);
            if (sr == 48000.0) ref[n - 2] = v; else worst = std::max (worst, std::abs (v - ref[n - 2]));
        }
        if (sr != 48000.0) check (worst < 0.1, "largest difference in any harmonic, " + num (sr) + " against 48000", worst, "dB");
    }
}

static void testStereo()
{
    std::puts ("Stereo");
    const double sr = 48000.0;
    const auto l = sine (sr, 50.0, -12.0, 2.0), r = sine (sr, 50.0, -24.0, 2.0);
    Settings s; s.intensityDb = 0.0;
    { Rig a (sr, 2, s), b (sr, 1, s); const auto x = a.run ({ l, l }); const auto y = b.run ({ l });
      double e = 0; for (size_t i = 0; i < l.size(); ++i) e = std::max ({ e, std::abs (x[0][i] - x[1][i]), std::abs (x[0][i] - y[0][i]) });
      check (e == 0.0, "identical channels stay identical, and equal to mono", e); }
    { Rig a (sr, 2, s); const auto x = a.run ({ l, r });
      const double image = toneDb (added (x[0], l, 64), sr, 100.0) - toneDb (added (x[1], r, 64), sr, 100.0);
      check (std::abs (image - 12.0) < 0.05, "a 12 dB pan is still 12 dB in the harmonics", image, "dB"); }
    { Rig a (sr, 2, s); const auto x = a.run ({ l, Channel (l.size(), 0.0) }); check (peak (x[1]) == 0.0, "a silent channel stays silent", peak (x[1])); }
}

static void testPeaks()
{
    std::puts ("Peak guard");
    std::mt19937 gen (7); std::normal_distribution<double> noise (0.0, 0.7);
    for (double sr : { 44100.0, 192000.0 })
    {
        auto in = sine (sr, 47.0, 0.0, 2.0);
        for (auto& v : in) v += noise (gen);
        Settings s; s.intensityDb = 24.0; Rig rig (sr, 1, s);
        const double p = gainToDb (peak (rig.run ({ in })[0]));
        check (p <= -0.1 + 1e-9, "Intensity +24 on hot noise never passes the ceiling, " + num (sr) + " Hz", p, "dBFS");
    }
    Settings s; s.intensityDb = -10.0;
    const auto in = sine (48000.0, 50.0, -6.0, 2.0);
    Rig rig (48000.0, 1, s); rig.run ({ in });
    const double gr = rig.engine.getMeters().limiterReduction.take();
    check (gr == 0.0f, "asleep at normal levels (-6 dBFS note, Intensity -10)", gr, "dB");
}

// Largest second difference: a click shows up as a jump in the curvature.
static double roughness (const Channel& x, size_t from) { double m = 0; for (size_t i = from + 2; i < x.size(); ++i) m = std::max (m, std::abs (x[i] - 2 * x[i-1] + x[i-2])); return gainToDb (m); }

static void testAutomation()
{
    std::puts ("Automation and switches (curvature against the static signal, 60 Hz tone)");
    const double sr = 48000.0;
    const auto in = sine (sr, 60.0, -12.0, 3.0);
    Settings base; base.intensityDb = 0.0;
    const double still = [&] { Rig r (sr, 1, base); return roughness (r.run ({ in })[0], 24000); }();

    const auto trial = [&] (const char* name, double limit, const std::function<void (Settings&, int)>& change)
    {
        Rig r (sr, 1, base); Settings s = base;
        const auto out = r.run ({ in }, 480, [&] (int pos) { change (s, pos / 480); r.engine.setSettings (s); });
        const double extra = roughness (out[0], 24000) - still;
        check (extra < limit, name, extra, "dB");
    };
    trial ("Frequency sweeps 32-256-32 Hz",    12.0, [] (Settings& s, int b) { s.frequencyHz = 32.0 * std::exp2 (1.5 - 1.5 * std::cos (b * 0.05)); });
    trial ("Frequency jumps 40 <-> 250 Hz",    18.0, [] (Settings& s, int b) { s.frequencyHz = (b / 20) % 2 ? 40.0 : 250.0; });
    trial ("Intensity jumps -24 <-> +6",       12.0, [] (Settings& s, int b) { s.intensityDb = (b / 20) % 2 ? -24.0 : 6.0; });
    trial ("Output jumps 0 <-> -20",            6.0, [] (Settings& s, int b) { s.outputDb = (b / 20) % 2 ? -20.0 : 0.0; });
    trial ("Original Bass toggles",            12.0, [] (Settings& s, int b) { s.originalBass = (b / 20) % 2 == 0; });
    trial ("Bypass toggles",                   12.0, [] (Settings& s, int b) { s.bypass = (b / 20) % 2 == 0; });
}

static void testNoteTracking()
{
    std::puts ("Note tracking");
    for (double hz : { 31.0, 41.2, 55.0, 82.4, 110.0 })
    {
        const auto in = add (sine (48000.0, hz, -18.0, 1.0), sine (48000.0, 2500.0, -12.0, 1.0));
        Settings s; s.frequencyHz = 120.0; Rig rig (48000.0, 1, s); rig.run ({ in });
        const double got = rig.engine.getMeters().noteHz.load();
        check (std::abs (got / hz - 1.0) < 0.01, "finds a " + num (hz) + " Hz note under a loud 2.5 kHz tone", got, "Hz");
    }
}

static void testRobustness()
{
    std::puts ("Robustness");
    Settings s; s.intensityDb = 24.0; s.frequencyHz = 256.0;
    Rig rig (48000.0, 2, s);
    auto bad = sine (48000.0, 50.0, 0.0, 0.5);
    bad[1000] = std::numeric_limits<double>::quiet_NaN(); bad[2000] = std::numeric_limits<double>::infinity(); bad[3000] = 1.0e20;
    rig.run ({ bad, bad });
    const auto after = rig.run ({ sine (48000.0, 50.0, -12.0, 4.0), sine (48000.0, 50.0, -12.0, 4.0) });
    bool finite = true; for (double v : after[0]) finite = finite && std::isfinite (v);
    check (finite && peak (after[0], 144000) > 0.1, "recovers from NaN, infinity and 1e20", peak (after[0], 144000));

    const auto tail = rig.run ({ Channel (96000, 0.0), Channel (96000, 0.0) });
    check (gainToDb (peak (tail[0], 72000)) < -110.0, "silence after the music", gainToDb (peak (tail[0], 72000)), "dBFS");

    // The result cannot depend on how the host cuts the audio.
    const auto in = sine (48000.0, 50.0, -12.0, 1.0);
    Rig a (48000.0, 1, s), b (48000.0, 1, s);
    const auto x = a.run ({ in }, 4096), y = b.run ({ in }, 1);
    double e = 0; for (size_t i = 0; i < in.size(); ++i) e = std::max (e, std::abs (x[0][i] - y[0][i]));
    check (e == 0.0, "blocks of 1 and of 4096 samples give the same audio", e);

    auto audio = Audio { in, in }; double* p[] { audio[0].data(), audio[1].data() };
    trappedAllocations = 0; trapAllocations = true;
    for (int i = 0; i < 80; ++i) { s.frequencyHz = 40.0 + i; s.bypass = i % 9 == 0; rig.engine.setSettings (s); rig.engine.process (p, 2, 600); }
    trapAllocations = false;
    check (trappedAllocations == 0, "no memory allocation while processing", trappedAllocations.load());
}

int main()
{
    testBypassAndDry(); testHarmonicSeries(); testLevels(); testFrequencyControl(); testPurity(); testAliasing();
    testSampleRates(); testStereo(); testPeaks(); testAutomation(); testNoteTracking(); testRobustness();
    std::printf ("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
