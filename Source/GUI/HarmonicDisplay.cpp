#include "HarmonicDisplay.h"

namespace hondo::gui
{

using dsp::HarmonicGenerator;

HarmonicDisplay::HarmonicDisplay()
{
    level.fill (-120.0f);
    held.fill (-120.0f);
    setTooltip (juce::String::fromUTF8 ("Violeta: la nota grave que ya estaba. Amarillo: los arm\xc3\xb3nicos que crea Hondo. Arrastra la l\xc3\xadnea para mover Frequency."));
}

juce::Rectangle<float> HarmonicDisplay::plot() const { return getLocalBounds().toFloat().withTrimmedTop (30.0f).withTrimmedBottom (22.0f).reduced (14.0f, 0.0f); }

float HarmonicDisplay::xFor (float hz) const
{
    const auto p = plot();
    return p.getX() + p.getWidth() * std::log (juce::jlimit (minHz, maxHz, hz) / minHz) / std::log (maxHz / minHz);
}

float HarmonicDisplay::hzFor (float x) const
{
    const auto p = plot();
    return minHz * std::pow (maxHz / minHz, (x - p.getX()) / p.getWidth());
}

float HarmonicDisplay::yFor (float db) const
{
    const auto p = plot();
    return juce::jmap (juce::jlimit (bottomDb, topDb, db), topDb, bottomDb, p.getY(), p.getBottom());
}

void HarmonicDisplay::push (const Reading& r, float seconds)
{
    const bool controlsMoved = std::abs (r.settings.frequencyHz - now.settings.frequencyHz) > 0.01
                            || std::abs (r.settings.intensityDb - now.settings.intensityDb) > 0.01
                            || r.settings.originalBass != now.settings.originalBass || r.settings.bypass != now.settings.bypass;
    now = r;

    if (r.noteHz > 0.0f && r.noteDb > -70.0f)
    {
        // Glide over small movements, jump to a new note.
        const bool jump = shownHz <= 0.0f || std::abs (std::log2 (r.noteHz / shownHz)) > 0.35f;
        shownHz = jump ? r.noteHz : shownHz + (1.0f - std::exp (-seconds / 0.05f)) * (r.noteHz - shownHz);
    }

    const auto f = (float) r.settings.frequencyHz;
    const double power = std::pow (10.0, 0.1 * (double) r.noteDb);
    const double created = r.noteDb + r.settings.intensityDb + dsp::gainToDb (HarmonicGenerator::dynamicsGain (HarmonicGenerator::expansionFor (f), power));
    float loudest = -120.0f;

    for (size_t n = 0; n < level.size(); ++n)
    {
        const float target = n == 0 ? r.noteDb
                           : r.noteDb < -70.0f ? -120.0f
                                               : (float) (created + dsp::gainToDb (HarmonicGenerator::partialGain ((int) n + 1, shownHz, f)));
        level[n] = juce::jmax (target, level[n] - 90.0f * seconds);
        held[n]  = juce::jmax (level[n], held[n] - 14.0f * seconds);
        loudest  = juce::jmax (loudest, held[n]);
    }

    bassFigure      = juce::jmax (r.bassPeakDb,      bassFigure - 12.0f * seconds);
    harmonicsFigure = juce::jmax (r.harmonicsPeakDb, harmonicsFigure - 12.0f * seconds);

    const bool silent = loudest < bottomDb && bassFigure < -119.0f && harmonicsFigure < -119.0f;

    if (! silent || ! resting || controlsMoved)
        repaint();

    resting = silent;
}

void HarmonicDisplay::drawBeam (juce::Graphics& g, float hz, float db, float holdDb, juce::Colour colour, bool hollow) const
{
    const float x = xFor (hz), floor = yFor (bottomDb);

    if (holdDb > bottomDb)
    {
        g.setColour (colour.withAlpha (0.55f));
        g.fillRect (x - 5.0f, yFor (holdDb) - 0.75f, 10.0f, 1.5f);
    }

    if (db <= bottomDb)
        return;

    const float y = yFor (db);

    if (hollow)
    {
        g.setColour (colour.withAlpha (0.75f));
        g.drawRect (juce::Rectangle<float>::leftTopRightBottom (x - 4.5f, y, x + 4.5f, floor), 1.2f);
        return;
    }

    juce::ColourGradient halo = juce::ColourGradient::horizontal (colour.withAlpha (0.0f), x - 15.0f, colour.withAlpha (0.0f), x + 15.0f);
    halo.addColour (0.5, colour.withAlpha (0.22f));
    g.setGradientFill (halo);
    g.fillRect (juce::Rectangle<float>::leftTopRightBottom (x - 15.0f, y, x + 15.0f, floor));
    g.setGradientFill (juce::ColourGradient::vertical (colour, y, colour.withMultipliedBrightness (0.38f), floor));
    g.fillRect (juce::Rectangle<float>::leftTopRightBottom (x - 4.5f, y, x + 4.5f, floor));
}

void HarmonicDisplay::paint (juce::Graphics& g)
{
    const auto area = getLocalBounds().toFloat();
    const auto p = plot();

    // Window sunk into the plate
    g.setGradientFill (juce::ColourGradient::vertical (juce::Colours::black.withAlpha (0.55f), 0.0f, juce::Colours::white.withAlpha (0.16f), area.getBottom()));
    g.fillRoundedRectangle (area, 7.0f);
    const auto glass = area.reduced (1.5f);
    g.setColour (Palette::glass);
    g.fillRoundedRectangle (glass, 6.0f);

    juce::Path clip;
    clip.addRoundedRectangle (glass, 6.0f);
    const float splitX = xFor ((float) now.settings.frequencyHz);

    {
        const juce::Graphics::ScopedSaveState saved (g);
        g.reduceClipRegion (clip);

        // Region handed to the generator, following the real 24 dB/oct slope
        juce::Path region;
        const float base = yFor (bottomDb);
        region.startNewSubPath (glass.getX(), base);
        region.lineTo (glass.getX(), p.getY() + 4.0f);
        for (float x = p.getX(); x <= p.getRight(); x += 3.0f)
        {
            const float ratio = hzFor (x) / (float) now.settings.frequencyHz;
            region.lineTo (x, yFor ((float) dsp::gainToDb (1.0 / (1.0 + std::pow ((double) ratio, 4.0)))) + 4.0f);
        }
        region.lineTo (p.getRight(), base);
        region.closeSubPath();
        g.setGradientFill (juce::ColourGradient::vertical (Palette::violet.withAlpha (now.settings.originalBass ? 0.20f : 0.10f), p.getY(),
                                                           Palette::violet.withAlpha (0.03f), base));
        g.fillPath (region);
    }

    g.setFont (font (12.0f, Weight::medium));
    for (const int hz : { 20, 50, 100, 200, 500, 1000, 2000 })
    {
        const float x = xFor ((float) hz);
        g.setColour (Palette::glassLine);
        g.fillRect (x - 0.5f, p.getY(), 1.0f, p.getHeight());
        g.setColour (Palette::ivoryDim);
        g.drawText (hz >= 1000 ? juce::String (hz / 1000) + "k" : juce::String (hz), juce::Rectangle<float> (36.0f, 16.0f).withCentre ({ x, p.getBottom() + 11.0f }), juce::Justification::centred, false);
    }
    for (const float db : { -12.0f, -24.0f, -36.0f, -48.0f, -60.0f })
    {
        g.setColour (Palette::glassLine.withMultipliedAlpha (db > -59.0f ? 0.7f : 1.0f));
        g.fillRect (p.getX(), yFor (db) - 0.5f, p.getWidth(), 1.0f);
    }

    // Frequency marker
    const bool lit = dragging || hovering;
    g.setColour (Palette::violet.withAlpha (lit ? 1.0f : 0.8f));
    g.fillRect (splitX - 0.75f, p.getY() - 4.0f, 1.5f, p.getHeight() + 4.0f);
    juce::Path grip;
    grip.addTriangle (splitX - 6.0f, p.getY() - 11.0f, splitX + 6.0f, p.getY() - 11.0f, splitX, p.getY() - 3.0f);
    g.fillPath (grip);

    if (shownHz > 0.0f && ! now.settings.bypass)
        for (size_t n = level.size(); --n > 0;)
            drawBeam (g, shownHz * (float) (n + 1), level[n], held[n], Palette::citron, false);

    if (shownHz > 0.0f)
        drawBeam (g, shownHz, level[0], held[0], Palette::violet, ! now.settings.originalBass && ! now.settings.bypass);

    // Figures
    const auto figure = [&g] (juce::Rectangle<float> box, const char* name, float db, juce::Colour colour)
    {
        g.setColour (colour);
        g.fillRect (box.getX(), box.getCentreY() - 4.0f, 8.0f, 8.0f);
        g.setColour (Palette::ivoryDim);
        g.setFont (font (14.0f, Weight::medium));
        g.drawText (name, box.withTrimmedLeft (14.0f), juce::Justification::centredLeft, false);
        g.setColour (Palette::ivory);
        g.drawText (formatDb (db, -99.0f), box, juce::Justification::centredRight, false);
    };
    figure ({ area.getRight() - 290.0f, 6.0f, 136.0f, 18.0f }, "Original bass", bassFigure, Palette::violet);
    figure ({ area.getRight() - 134.0f, 6.0f, 120.0f, 18.0f }, "Harmonics", now.settings.bypass ? -120.0f : harmonicsFigure, Palette::citron);

    if (level[0] > bottomDb && shownHz > 0.0f)
    {
        g.setColour (Palette::ivory);
        g.setFont (font (14.0f, Weight::medium));
        g.drawText (juce::String (shownHz, 1) + " Hz", juce::Rectangle<float> (14.0f, 6.0f, 80.0f, 18.0f), juce::Justification::centredLeft, false);
    }
}

//==============================================================================
void HarmonicDisplay::mouseMove (const juce::MouseEvent& e)
{
    const bool over = std::abs (e.position.x - xFor ((float) now.settings.frequencyHz)) < 9.0f;

    if (over != hovering)
    {
        hovering = over;
        setMouseCursor (over ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
        repaint();
    }
}

void HarmonicDisplay::mouseExit (const juce::MouseEvent&) { hovering = false; repaint(); }

void HarmonicDisplay::mouseDown (const juce::MouseEvent& e)
{
    mouseMove (e);

    if (! hovering || e.mods.isPopupMenu())
        return;

    dragging = true;
    if (onDragStart) onDragStart();
}

void HarmonicDisplay::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging && onFrequency)
        onFrequency (hzFor (e.position.x));
}

void HarmonicDisplay::mouseUp (const juce::MouseEvent&)
{
    if (std::exchange (dragging, false) && onDragEnd)
        onDragEnd();
}

} // namespace hondo::gui
