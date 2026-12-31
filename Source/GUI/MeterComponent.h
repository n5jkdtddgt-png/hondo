#pragma once

#include "CustomLookAndFeel.h"

#include <array>

namespace hondo::gui
{

/** Vertical peak meter, one bar per channel, with a held peak and a figure
    below that a click clears. */
class MeterComponent final : public juce::Component, public juce::SettableTooltipClient
{
public:
    enum class ScaleSide { left, right };

    MeterComponent (const juce::String& title, ScaleSide);

    void setNumChannels (int);
    /** Feeds the peak seen since the last call and moves the bars in time. */
    void push (int channel, float peakDb, float seconds);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    static constexpr float topDb = 0.0f, bottomDb = -60.0f;
    static constexpr float barWidth = 9.0f, barGap = 4.0f, topY = 26.0f, footer = 26.0f;

    float yFor (float db) const;

    const juce::String title;
    const ScaleSide side;
    int numChannels = 2;
    std::array<float, 2> level { -120.0f, -120.0f }, held { -120.0f, -120.0f };
    std::array<float, 2> drawnLevel { -120.0f, -120.0f }, drawnHeld { -120.0f, -120.0f };
};

} // namespace hondo::gui
