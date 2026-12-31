#pragma once

#include "CustomLookAndFeel.h"
#include "../DSP/BassEngine.h"

#include <array>

namespace hondo::gui
{

/** Shows the bass note that the engine follows and the harmonics it makes from
    it, each at its real frequency and level. The violet area is the region that
    Frequency hands over to the generator; its edge can be dragged. */
class HarmonicDisplay final : public juce::Component, public juce::SettableTooltipClient
{
public:
    struct Reading
    {
        float noteHz = 0.0f, noteDb = -120.0f;     // followed note
        float bassPeakDb = -120.0f, harmonicsPeakDb = -120.0f;
        dsp::BassEngine::Settings settings;
    };

    HarmonicDisplay();

    void push (const Reading&, float seconds);

    /** Frequency marker: gesture start, new value in Hz, gesture end. */
    std::function<void()> onDragStart, onDragEnd;
    std::function<void (float)> onFrequency;

    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    static constexpr float minHz = 20.0f, maxHz = 2000.0f, topDb = 0.0f, bottomDb = -60.0f;

    juce::Rectangle<float> plot() const;
    float xFor (float hz) const;
    float hzFor (float x) const;
    float yFor (float db) const;
    void drawBeam (juce::Graphics&, float hz, float db, float holdDb, juce::Colour, bool hollow) const;

    Reading now;
    float shownHz = 0.0f;
    std::array<float, dsp::HarmonicGenerator::kCount + 1> level {}, held {}; // note first, then harmonics
    float bassFigure = -120.0f, harmonicsFigure = -120.0f;
    bool dragging = false, hovering = false, resting = false;
};

} // namespace hondo::gui
