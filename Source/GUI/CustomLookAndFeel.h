#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace hondo::gui
{

/** Graphite plate, machined knobs. Two colours carry the meaning everywhere:
    violet is the bass that was already there, citron is what Hondo creates. */
namespace Palette
{
    inline const juce::Colour plateTop    { 0xff3b3a41 };
    inline const juce::Colour plateBottom { 0xff28272d };
    inline const juce::Colour header      { 0xff17161a };
    inline const juce::Colour glass       { 0xff0c0b10 };
    inline const juce::Colour glassLine   { 0xff2b2933 };
    inline const juce::Colour ivory       { 0xffefedf2 }; // text
    inline const juce::Colour ivoryDim    { 0xffb3afbd }; // secondary text
    inline const juce::Colour violet      { 0xff9d86ff }; // original bass
    inline const juce::Colour citron      { 0xffd9ef4f }; // created harmonics
    inline const juce::Colour bone        { 0xffdcd8e4 }; // levels
    inline const juce::Colour red         { 0xffff5a52 }; // peak guard
    inline const juce::Colour amber       { 0xffd9ef4f }; // hover and caret
}

enum class Weight { regular, medium, semiBold };

/** Embedded typeface with tabular figures, so changing readouts do not jitter. */
juce::Font font (float height, Weight = Weight::regular);

/** "-12.3", "0.0" or "-inf" with a proper minus sign. */
juce::String formatDb (float db, float floorDb);

void drawLamp (juce::Graphics&, juce::Rectangle<float> area, juce::Colour, float brightness);

class CustomLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    CustomLookAndFeel();

    juce::Font getPopupMenuFont() override;
    juce::Font getLabelFont (juce::Label&) override;
    juce::Font getAlertWindowTitleFont() override;
    juce::Font getAlertWindowMessageFont() override;
    juce::Font getAlertWindowFont() override;
    juce::Font getTextButtonFont (juce::TextButton&, int) override;

    void drawPopupMenuBackground (juce::Graphics&, int width, int height) override;
    juce::Rectangle<int> getTooltipBounds (const juce::String&, juce::Point<int>, juce::Rectangle<int>) override;
    void drawTooltip (juce::Graphics&, const juce::String&, int width, int height) override;
    void drawCornerResizer (juce::Graphics&, int w, int h, bool isMouseOver, bool isMouseDragging) override;

    /** The tooltip lives outside the scaled content, so it is told the scale. */
    void setInterfaceScale (float newScale) noexcept { scale = newScale; }

private:
    juce::TextLayout tooltipLayout (const juce::String&) const;
    float scale = 1.0f;
};

} // namespace hondo::gui
