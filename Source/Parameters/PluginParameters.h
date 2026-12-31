#pragma once

#include "../DSP/BassEngine.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace hondo
{

namespace ParamID
{
    inline constexpr const char* frequency    = "frequency";
    inline constexpr const char* intensity    = "intensity";
    inline constexpr const char* originalBass = "originalBass";
    inline constexpr const char* output       = "output";
    inline constexpr const char* bypass       = "bypass";
}

/** Knob travel; the interface and the DSP share these limits. */
namespace ParamRange
{
    inline constexpr float frequencyMin = (float) dsp::FrequencyProcessor::kMinHz;
    inline constexpr float frequencyMax = (float) dsp::FrequencyProcessor::kMaxHz;
    inline constexpr float intensityMax = 24.0f; // and -24 at the other end
    inline constexpr float outputMin    = (float) dsp::BassEngine::kOutputOffDb; // this stop means -infinity
}

/** Owns the parameter layout and gives the audio thread lock-free access to it. */
class PluginParameters
{
public:
    explicit PluginParameters (juce::AudioProcessor&);

    dsp::BassEngine::Settings getSettings() const noexcept;

    juce::AudioProcessorValueTreeState state;
    juce::RangedAudioParameter& get (const char* id) const;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    std::atomic<float>& frequency;
    std::atomic<float>& intensity;
    std::atomic<float>& originalBass;
    std::atomic<float>& output;
    std::atomic<float>& bypass;
};

} // namespace hondo
