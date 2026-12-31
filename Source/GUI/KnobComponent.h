#pragma once

#include "CustomLookAndFeel.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace hondo::gui
{

/** Machined rotary control with its engraved scale.

    Drag up or down (or sideways), Shift or Cmd/Ctrl for fine steps, wheel,
    double-click to reset, right-click for the host's automation menu.
*/
class KnobComponent final : public juce::Slider
{
public:
    struct Mark { float value; const char* text; };

    KnobComponent (juce::RangedAudioParameter&, juce::AudioProcessorEditor&, float capDiameter, juce::Colour, std::vector<Mark>);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { repaint(); }

private:
    static constexpr float kSweep = 2.42f; // radians to each side of the top

    float angleFor (double value);
    void moveTo (double normalised);
    void showMenu();
    void resetToDefault();
    const juce::Image& capImage();

    juce::RangedAudioParameter& parameter;
    juce::AudioProcessorEditor& editor;
    const float diameter;
    const juce::Colour colour;
    const std::vector<Mark> marks;

    juce::Image cap;
    std::unique_ptr<ScopedDragNotification> dragGesture;
    double dragPosition = 0.0;
    juce::Point<float> lastMouse;

    juce::SliderParameterAttachment attachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KnobComponent)
};

} // namespace hondo::gui
