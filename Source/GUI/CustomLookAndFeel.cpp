#include "CustomLookAndFeel.h"

#include <BinaryData.h>

namespace hondo::gui
{

juce::Font font (float height, Weight weight)
{
    static const auto load = [] (const char* data, int size) { return juce::Typeface::createSystemTypefaceFor (data, (size_t) size); };
    static const juce::Typeface::Ptr faces[]
    {
        load (Assets::BarlowSemiCondensedRegular_ttf,  Assets::BarlowSemiCondensedRegular_ttfSize),
        load (Assets::BarlowSemiCondensedMedium_ttf,   Assets::BarlowSemiCondensedMedium_ttfSize),
        load (Assets::BarlowSemiCondensedSemiBold_ttf, Assets::BarlowSemiCondensedSemiBold_ttfSize)
    };

    return juce::Font (juce::FontOptions (faces[(int) weight]).withHeight (height)
                                                              .withFeatureEnabled (juce::FontFeatureTag ("tnum")));
}

juce::String formatDb (float db, float floorDb)
{
    if (db <= floorDb)
        return juce::String::fromUTF8 ("\xe2\x88\x92\xe2\x88\x9e");

    const auto rounded = std::round (db * 10.0f) / 10.0f;

    if (std::abs (rounded) < 0.05f)
        return "0.0";

    return (rounded < 0.0f ? juce::String::fromUTF8 ("\xe2\x88\x92") : juce::String()) + juce::String (std::abs (rounded), 1);
}

void drawLamp (juce::Graphics& g, juce::Rectangle<float> area, juce::Colour colour, float brightness)
{
    brightness = juce::jlimit (0.0f, 1.0f, brightness);

    if (brightness > 0.02f)
    {
        const auto halo = area.expanded (area.getWidth() * 0.8f);
        g.setGradientFill ({ colour.withAlpha (0.45f * brightness), halo.getCentre(),
                             colour.withAlpha (0.0f), { halo.getRight(), halo.getCentreY() }, true });
        g.fillEllipse (halo);
    }

    g.setColour (Palette::glass);
    g.fillEllipse (area.expanded (1.5f));
    g.setColour (colour.withMultipliedSaturation (0.7f).withMultipliedBrightness (0.28f).interpolatedWith (colour, brightness));
    g.fillEllipse (area);
}

//==============================================================================
CustomLookAndFeel::CustomLookAndFeel()
{
    using namespace juce;

    setColour (PopupMenu::backgroundColourId,            Palette::header);
    setColour (PopupMenu::textColourId,                  Palette::ivory);
    setColour (PopupMenu::headerTextColourId,            Palette::ivoryDim);
    setColour (PopupMenu::highlightedBackgroundColourId, Palette::plateTop);
    setColour (PopupMenu::highlightedTextColourId,       Palette::ivory);
    setColour (TextEditor::backgroundColourId,           Palette::glass);
    setColour (TextEditor::textColourId,                 Palette::ivory);
    setColour (TextEditor::highlightColourId,            Palette::plateTop);
    setColour (TextEditor::highlightedTextColourId,      Palette::ivory);
    setColour (TextEditor::outlineColourId,              Palette::glassLine);
    setColour (TextEditor::focusedOutlineColourId,       Palette::ivoryDim);
    setColour (CaretComponent::caretColourId,            Palette::amber);
    setColour (AlertWindow::backgroundColourId,          Palette::header);
    setColour (AlertWindow::textColourId,                Palette::ivory);
    setColour (AlertWindow::outlineColourId,             Palette::plateTop);
    setColour (TextButton::buttonColourId,               Palette::plateBottom);
    setColour (TextButton::textColourOffId,              Palette::ivory);
    setColour (Label::textColourId,                      Palette::ivory);
    setColour (Label::textWhenEditingColourId,           Palette::ivory);
}

juce::Font CustomLookAndFeel::getPopupMenuFont()                      { return font (15.0f * scale); }
juce::Font CustomLookAndFeel::getLabelFont (juce::Label& label)       { return label.getFont(); }
juce::Font CustomLookAndFeel::getAlertWindowTitleFont()               { return font (18.0f, Weight::semiBold); }
juce::Font CustomLookAndFeel::getAlertWindowMessageFont()             { return font (15.0f); }
juce::Font CustomLookAndFeel::getAlertWindowFont()                    { return font (15.0f); }
juce::Font CustomLookAndFeel::getTextButtonFont (juce::TextButton&, int) { return font (15.0f, Weight::medium); }

void CustomLookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int width, int height)
{
    g.fillAll (Palette::header);
    g.setColour (Palette::plateTop);
    g.drawRect (0, 0, width, height);
}

juce::TextLayout CustomLookAndFeel::tooltipLayout (const juce::String& text) const
{
    juce::AttributedString s;
    s.setLineSpacing (1.0f);
    s.append (text, font (14.0f * scale), Palette::ivory);

    juce::TextLayout layout;
    layout.createLayoutWithBalancedLineLengths (s, 250.0f * scale);
    return layout;
}

juce::Rectangle<int> CustomLookAndFeel::getTooltipBounds (const juce::String& text, juce::Point<int> mouse, juce::Rectangle<int> area)
{
    const auto layout = tooltipLayout (text);
    const int w = juce::roundToInt (layout.getWidth() + 20.0f * scale);
    const int h = juce::roundToInt (layout.getHeight() + 14.0f * scale);

    return juce::Rectangle<int> (mouse.x > area.getCentreX() ? mouse.x - w - 14 : mouse.x + 18,
                                 mouse.y > area.getCentreY() ? mouse.y - h - 8 : mouse.y + 14, w, h).constrainedWithin (area);
}

void CustomLookAndFeel::drawTooltip (juce::Graphics& g, const juce::String& text, int width, int height)
{
    const auto bounds = juce::Rectangle<int> (width, height).toFloat();
    g.setColour (Palette::header);
    g.fillRect (bounds);
    g.setColour (Palette::plateTop);
    g.drawRect (bounds);
    tooltipLayout (text).draw (g, bounds.reduced (10.0f * scale, 7.0f * scale));
}

void CustomLookAndFeel::drawCornerResizer (juce::Graphics& g, int w, int h, bool over, bool dragging)
{
    g.setColour (Palette::ivoryDim.withAlpha (over || dragging ? 0.9f : 0.45f));

    for (float inset : { 0.35f, 0.65f })
        g.drawLine ((float) w * inset, (float) h - 3.0f, (float) w - 3.0f, (float) h * inset, 1.2f);
}

} // namespace hondo::gui
