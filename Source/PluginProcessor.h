#pragma once

#include "DSP/BassEngine.h"
#include "Parameters/PluginParameters.h"
#include "Presets/PresetManager.h"

namespace hondo
{

class HondoProcessor final : public juce::AudioProcessor
{
public:
    HondoProcessor();

    void prepareToPlay (double sampleRate, int maximumBlockSize) override;
    void releaseResources() override {}
    void reset() override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;

    void processBlock (juce::AudioBuffer<float>&,  juce::MidiBuffer&) override;
    void processBlock (juce::AudioBuffer<double>&, juce::MidiBuffer&) override;
    bool supportsDoublePrecisionProcessing() const override { return true; }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override           { return false; }
    bool producesMidi() const override          { return false; }
    double getTailLengthSeconds() const override { return 0.1; }

    // Presets live in the plug-in window: some hosts re-select program 0 after
    // loading a project, which would overwrite the saved settings.
    int getNumPrograms() override                             { return 1; }
    int getCurrentProgram() override                          { return 0; }
    void setCurrentProgram (int) override                     {}
    const juce::String getProgramName (int) override          { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorParameter* getBypassParameter() const override { return &parameters.get (ParamID::bypass); }

    PluginParameters& getParameterSet() noexcept { return parameters; }
    PresetManager& getPresets() noexcept         { return presets; }
    dsp::MeterBus& getMeters() noexcept          { return engine.getMeters(); }

private:
    template <typename Sample>
    void processInternal (juce::AudioBuffer<Sample>&) noexcept;

    PluginParameters parameters { *this };
    PresetManager presets { parameters };
    dsp::BassEngine engine;
    bool snapOnNextBlock = true;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HondoProcessor)
};

} // namespace hondo
