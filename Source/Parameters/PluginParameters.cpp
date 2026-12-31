#include "PluginParameters.h"

namespace hondo
{

namespace
{
    const dsp::BassEngine::Settings defaults;

    juce::String decibelText (float value, int)
    {
        return juce::String (std::abs (value) < 0.05f ? 0.0f : value, 1); // never "-0.0"
    }

    juce::String outputText (float value, int length)
    {
        return value <= ParamRange::outputMin + 0.05f ? juce::String ("-inf") : decibelText (value, length);
    }

    juce::String frequencyText (float value, int) { return juce::String (value, value < 99.95f ? 1 : 0); }

    /** Accepts a decimal comma, a typographic minus and trailing units. */
    float number (const juce::String& text)
    {
        return text.trim().replaceCharacter (',', '.').replaceCharacter (juce::juce_wchar (0x2212), '-').getFloatValue();
    }

    float outputFromText (const juce::String& text)
    {
        // The knob only attenuates, so "6" can only mean -6.
        return text.containsIgnoreCase ("inf") || text.containsChar (juce::juce_wchar (0x221e)) ? ParamRange::outputMin : -std::abs (number (text));
    }

    std::unique_ptr<juce::AudioParameterFloat> knob (const char* id, const char* name, const char* unit, juce::NormalisableRange<float> range,
                                                     double defaultValue, juce::String (*toText) (float, int), float (*fromText) (const juce::String&))
    {
        return std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name, std::move (range), (float) defaultValue,
                                                            juce::AudioParameterFloatAttributes().withLabel (unit)
                                                                                                 .withStringFromValueFunction (toText)
                                                                                                 .withValueFromStringFunction (fromText));
    }

    /** Equal travel per octave. */
    juce::NormalisableRange<float> octaves (float min, float max)
    {
        return { min, max,
                 [] (float a, float b, float t) { return a * std::pow (b / a, t); },
                 [] (float a, float b, float v) { return std::log (v / a) / std::log (b / a); },
                 [] (float a, float b, float v) { return juce::jlimit (a, b, std::round (v * 10.0f) / 10.0f); } };
    }

    juce::NormalisableRange<float> attenuation()
    {
        juce::NormalisableRange<float> range { ParamRange::outputMin, 0.0f, 0.1f };
        range.setSkewForCentre (-12.0f);
        return range;
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout PluginParameters::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (knob (ParamID::frequency, "Frequency", "Hz", octaves (ParamRange::frequencyMin, ParamRange::frequencyMax),
                      defaults.frequencyHz, frequencyText, number));
    layout.add (knob (ParamID::intensity, "Intensity", "dB", { -ParamRange::intensityMax, ParamRange::intensityMax, 0.1f },
                      defaults.intensityDb, decibelText, number));
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { ParamID::originalBass, 1 }, "Original Bass", defaults.originalBass,
                                                            juce::AudioParameterBoolAttributes()
                                                                .withStringFromValueFunction ([] (bool in, int) { return juce::String (in ? "In" : "Out"); })
                                                                .withValueFromStringFunction ([] (const juce::String& t) { return ! t.trim().equalsIgnoreCase ("out"); })));
    layout.add (knob (ParamID::output, "Output", "dB", attenuation(), defaults.outputDb, outputText, outputFromText));
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { ParamID::bypass, 1 }, "Bypass", false));

    return layout;
}

PluginParameters::PluginParameters (juce::AudioProcessor& processor)
    : state (processor, nullptr, "Hondo", createLayout()),
      frequency    (*state.getRawParameterValue (ParamID::frequency)),
      intensity    (*state.getRawParameterValue (ParamID::intensity)),
      originalBass (*state.getRawParameterValue (ParamID::originalBass)),
      output       (*state.getRawParameterValue (ParamID::output)),
      bypass       (*state.getRawParameterValue (ParamID::bypass))
{
}

juce::RangedAudioParameter& PluginParameters::get (const char* id) const
{
    auto* parameter = state.getParameter (id);
    jassert (parameter != nullptr);
    return *parameter;
}

dsp::BassEngine::Settings PluginParameters::getSettings() const noexcept
{
    dsp::BassEngine::Settings s;
    s.frequencyHz  = frequency.load (std::memory_order_relaxed);
    s.intensityDb  = intensity.load (std::memory_order_relaxed);
    s.outputDb     = output.load (std::memory_order_relaxed);
    s.originalBass = originalBass.load (std::memory_order_relaxed) > 0.5f;
    s.bypass       = bypass.load (std::memory_order_relaxed) > 0.5f;
    return s;
}

} // namespace hondo
