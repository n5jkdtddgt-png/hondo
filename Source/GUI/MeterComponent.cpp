#include "MeterComponent.h"

namespace hondo::gui
{

namespace { constexpr float kFallDbPerSecond = 26.0f; }

MeterComponent::MeterComponent (const juce::String& t, ScaleSide s) : title (t), side (s)
{
    setTooltip ("Nivel de pico en dBFS. Clic para borrar el valor retenido.");
}

void MeterComponent::setNumChannels (int n)
{
    if (numChannels != n)
    {
        numChannels = n;
        repaint();
    }
}

float MeterComponent::yFor (float db) const
{
    // The top 24 dB take three fifths of the height: that is where one works.
    const float d = juce::jlimit (bottomDb, topDb, db);
    const float t = d > -24.0f ? 0.6f * d / -24.0f : 0.6f + 0.4f * (d + 24.0f) / (bottomDb + 24.0f);
    return topY + t * ((float) getHeight() - footer - topY);
}

void MeterComponent::push (int channel, float peakDb, float seconds)
{
    const auto n = (size_t) channel;
    level[n] = juce::jmax (peakDb, level[n] - kFallDbPerSecond * seconds);
    held[n]  = juce::jmax (held[n], peakDb);

    if (std::abs (yFor (level[n]) - yFor (drawnLevel[n])) > 0.15f || std::abs (held[n] - drawnHeld[n]) > 0.04f)
    {
        drawnLevel[n] = level[n];
        drawnHeld[n]  = held[n];
        repaint();
    }
}

void MeterComponent::mouseDown (const juce::MouseEvent&)
{
    held.fill (-120.0f);
    drawnHeld.fill (-120.0f);
    repaint();
}

void MeterComponent::paint (juce::Graphics& g)
{
    const float width = (float) getWidth(), bottom = yFor (bottomDb);
    const float total = (float) numChannels * barWidth + (float) (numChannels - 1) * barGap;
    const float barsX = 0.5f * (width - total);

    g.setFont (font (15.0f, Weight::medium));
    g.setColour (Palette::ivoryDim);
    g.drawText (title, juce::Rectangle<float> (0.0f, 0.0f, width, 18.0f), juce::Justification::centred, false);

    g.setFont (font (12.0f, Weight::medium));
    for (const int db : { 0, -6, -12, -24, -48 })
    {
        const float y = yFor ((float) db);
        const auto box = side == ScaleSide::left ? juce::Rectangle<float> (0.0f, y - 7.0f, barsX - 7.0f, 14.0f)
                                                 : juce::Rectangle<float> (barsX + total + 7.0f, y - 7.0f, barsX - 7.0f, 14.0f);
        g.drawText (juce::String (-db), box, side == ScaleSide::left ? juce::Justification::centredRight : juce::Justification::centredLeft, false);
    }

    float highest = -120.0f;

    for (int ch = 0; ch < numChannels; ++ch)
    {
        const juce::Rectangle<float> bar (barsX + (float) ch * (barWidth + barGap), topY, barWidth, bottom - topY);
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        g.fillRoundedRectangle (bar.expanded (1.6f).translated (0.0f, 0.8f), 3.0f);
        g.setColour (Palette::glass);
        g.fillRoundedRectangle (bar.expanded (1.5f), 3.0f);

        const float now = level[(size_t) ch], peak = held[(size_t) ch];
        highest = juce::jmax (highest, peak);

        if (now > bottomDb)
        {
            g.setGradientFill (juce::ColourGradient::vertical (Palette::bone, topY, Palette::bone.withMultipliedBrightness (0.45f), bottom));
            g.fillRect (bar.withTop (yFor (now)));
        }

        g.setColour (Palette::glass.withAlpha (0.55f));
        for (const float db : { -6.0f, -12.0f, -24.0f, -48.0f })
            g.fillRect (bar.getX(), yFor (db) - 0.5f, barWidth, 1.0f);

        if (peak > bottomDb)
        {
            g.setColour (peak > 0.0f ? Palette::red : Palette::bone);
            g.fillRect (bar.getX(), yFor (peak) - 0.75f, barWidth, 1.5f);
        }
    }

    g.setFont (font (15.0f, Weight::medium));
    g.setColour (highest > 0.0f ? Palette::red : Palette::ivory);
    g.drawText (formatDb (highest, -119.0f), juce::Rectangle<float> (0.0f, (float) getHeight() - 20.0f, width, 18.0f), juce::Justification::centred, false);
}

} // namespace hondo::gui
