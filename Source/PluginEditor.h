#pragma once

#include "GUI/CustomLookAndFeel.h"
#include "GUI/HarmonicDisplay.h"
#include "GUI/KnobComponent.h"
#include "GUI/MeterComponent.h"
#include "GUI/PresetBar.h"
#include "PluginProcessor.h"

namespace hondo
{

/** Everything visible, laid out once at 720 x 502 and scaled as a whole. */
class MainPanel final : public juce::Component
{
public:
    static constexpr int baseWidth = 720, baseHeight = 502;

    MainPanel (HondoProcessor&, juce::AudioProcessorEditor&);

    void paint (juce::Graphics&) override;
    void resized() override;

    /** Pulls new readings from the processor; called on every screen refresh. */
    void refresh (double secondsSinceLast);

    gui::PresetBar presetBar;

private:
    /** Figure under a knob; click to type a value. */
    class ValueLabel final : public juce::Label
    {
    public:
        ValueLabel (juce::RangedAudioParameter&, float textHeight);
        void refresh();
    private:
        void editorShown (juce::TextEditor*) override;
        void textWasEdited() override;
        juce::RangedAudioParameter& parameter;
    };

    /** Two-position slide switch: In / Out. */
    class BassSwitch final : public juce::ToggleButton
    {
    public:
        BassSwitch();
        void paintButton (juce::Graphics&, bool over, bool down) override;
    };

    class PeakLamp final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        PeakLamp();
        void push (float reductionDb, float seconds);
        void paint (juce::Graphics&) override;
    private:
        float brightness = 0.0f, shown = 0.0f;
    };

    HondoProcessor& processor;

    gui::HarmonicDisplay display;
    gui::KnobComponent frequencyKnob, intensityKnob, outputKnob;
    ValueLabel frequencyValue, intensityValue, outputValue;
    gui::MeterComponent inputMeter, outputMeter;
    BassSwitch bassSwitch;
    PeakLamp peakLamp;
    juce::ButtonParameterAttachment bassAttachment, bypassAttachment;
    juce::ParameterAttachment markerAttachment;
    juce::Image texture;

    unsigned lastBlock = 0;
    double secondsWithoutAudio = 0.0;
};

class HondoEditor final : public juce::AudioProcessorEditor
{
public:
    explicit HondoEditor (HondoProcessor&);
    ~HondoEditor() override;

    void resized() override;

    /** Moves the meters forward in time; driven by the screen refresh. */
    void advance (double seconds) { panel.refresh (seconds); }

private:
    static constexpr float minScale = 0.75f, maxScale = 2.0f;

    HondoProcessor& hondoProcessor;
    gui::CustomLookAndFeel lookAndFeel;
    MainPanel panel;
    juce::TooltipWindow tooltips { this, 700 };
    double lastFrame = 0.0;
    juce::VBlankAttachment vblank;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HondoEditor)
};

} // namespace hondo
