#include "PluginEditor.h"

namespace hondo
{

using namespace gui;

namespace
{
    constexpr int frequencyX = 178, intensityX = 360, outputX = 542, knobY = 340;
    const juce::Identifier scaleProperty { "uiScale" };

    juce::String utf8 (const char* text) { return juce::String::fromUTF8 (text); }

    /** Bead-blasted metal: short horizontal grain, barely there. */
    juce::Image createPlateTexture()
    {
        juce::Image image (juce::Image::ARGB, 512, 256, true);
        juce::Random random (4096);
        juce::Graphics g (image);

        for (int i = 0; i < 9000; ++i)
        {
            const float length = 3.0f + 22.0f * random.nextFloat();
            g.setColour ((random.nextBool() ? juce::Colours::white : juce::Colours::black).withAlpha (0.012f + 0.02f * random.nextFloat()));
            g.fillRect (random.nextFloat() * 512.0f, std::floor (random.nextFloat() * 512.0f) * 0.5f, length, 0.5f);
        }
        return image;
    }
}

//==============================================================================
MainPanel::ValueLabel::ValueLabel (juce::RangedAudioParameter& p, float textHeight) : parameter (p)
{
    setFont (gui::font (textHeight, Weight::semiBold));
    setJustificationType (juce::Justification::centred);
    setEditable (true, true, false);
    setMouseCursor (juce::MouseCursor::IBeamCursor);
    setTooltip ("Clic para escribir un valor");
    setTitle (p.getName (64) + " valor");
}

void MainPanel::ValueLabel::refresh()
{
    if (isBeingEdited())
        return;

    const auto text = parameter.getCurrentValueAsText();
    const auto unit = parameter.getLabel();
    setText (text == "-inf" ? formatDb (-200.0f, -199.0f)
                            : (unit == "dB" ? formatDb (text.getFloatValue(), -199.0f) : text) + " " + unit, juce::dontSendNotification);
}

void MainPanel::ValueLabel::editorShown (juce::TextEditor* box)
{
    box->setJustification (juce::Justification::centred);
    box->setText (parameter.getCurrentValueAsText(), false);
    box->selectAll();
}

void MainPanel::ValueLabel::textWasEdited()
{
    if (getText().containsAnyOf ("0123456789") || getText().containsIgnoreCase ("inf"))
    {
        parameter.beginChangeGesture();
        parameter.setValueNotifyingHost (parameter.getValueForText (getText()));
        parameter.endChangeGesture();
    }
}

//==============================================================================
MainPanel::BassSwitch::BassSwitch() : juce::ToggleButton ("Original Bass")
{
    setWantsKeyboardFocus (false);
    setTooltip (utf8 ("In: el grave original se queda y los arm\xc3\xb3nicos se suman. Out: se quita lo que hay por debajo de Frequency y solo quedan los arm\xc3\xb3nicos."));
}

void MainPanel::BassSwitch::paintButton (juce::Graphics& g, bool over, bool)
{
    const bool in = getToggleState();
    const auto area = getLocalBounds().toFloat();

    g.setFont (font (15.0f, Weight::medium));
    g.setColour (Palette::ivoryDim);
    g.drawText ("Original bass", area.withWidth (84.0f), juce::Justification::centredLeft, false);

    const auto slot = area.withTrimmedLeft (90.0f).withSizeKeepingCentre (area.getWidth() - 92.0f, 22.0f);
    g.setColour (juce::Colours::white.withAlpha (0.10f));
    g.fillRoundedRectangle (slot.translated (0.0f, 1.0f), 4.0f);
    g.setColour (Palette::glass);
    g.fillRoundedRectangle (slot, 4.0f);

    const auto half = slot.withWidth (0.5f * slot.getWidth());
    const auto thumb = (in ? half : half.translated (half.getWidth(), 0.0f)).reduced (2.0f);
    const auto metal = Palette::plateTop.brighter (over ? 0.45f : 0.28f);
    g.setGradientFill (juce::ColourGradient::vertical (metal, thumb.getY(), metal.darker (0.5f), thumb.getBottom()));
    g.fillRoundedRectangle (thumb, 3.0f);

    g.setFont (font (14.0f, Weight::semiBold));
    g.setColour (in ? Palette::violet.brighter (0.35f) : Palette::ivoryDim);
    g.drawText ("In", half, juce::Justification::centred, false);
    g.setColour (in ? Palette::ivoryDim : Palette::ivory);
    g.drawText ("Out", half.translated (half.getWidth(), 0.0f), juce::Justification::centred, false);
}

MainPanel::PeakLamp::PeakLamp()
{
    setTooltip (utf8 ("Se enciende cuando el protector frena un pico para que la salida no pase de \xe2\x88\x92""0.1 dBFS. Baja Output si se queda encendido."));
}

void MainPanel::PeakLamp::push (float reductionDb, float seconds)
{
    const float target = reductionDb > 0.05f ? 0.45f + 0.55f * juce::jmin (1.0f, reductionDb / 3.0f) : 0.0f;
    brightness = juce::jmax (target, brightness * std::exp (-seconds / 0.25f) - 0.002f);

    if (std::abs (brightness - shown) > 0.01f)
    {
        shown = brightness;
        repaint();
    }
}

void MainPanel::PeakLamp::paint (juce::Graphics& g)
{
    const auto f = font (15.0f, Weight::medium);
    const float text = juce::GlyphArrangement::getStringWidth (f, "Peak guard");
    const auto area = getLocalBounds().toFloat().withSizeKeepingCentre (text + 18.0f, (float) getHeight());
    drawLamp (g, juce::Rectangle<float> (8.0f, 8.0f).withCentre ({ area.getX() + 4.0f, area.getCentreY() }), Palette::red, shown);
    g.setColour (Palette::ivoryDim.interpolatedWith (Palette::ivory, shown));
    g.setFont (f);
    g.drawText ("Peak guard", area.withTrimmedLeft (16.0f).withWidth (text + 4.0f), juce::Justification::centredLeft, false);
}

//==============================================================================
MainPanel::MainPanel (HondoProcessor& p, juce::AudioProcessorEditor& editor)
    : presetBar (p.getPresets()),
      processor (p),
      frequencyKnob (p.getParameterSet().get (ParamID::frequency), editor, 92.0f, Palette::violet,
                     { { 32.0f, "32" }, { 64.0f, "64" }, { 128.0f, "128" }, { 256.0f, "256" } }),
      intensityKnob (p.getParameterSet().get (ParamID::intensity), editor, 128.0f, Palette::citron,
                     { { -24.0f, "\xe2\x88\x92""24" }, { -12.0f, "\xe2\x88\x92""12" }, { 0.0f, "0" }, { 12.0f, "+12" }, { 24.0f, "+24" } }),
      outputKnob    (p.getParameterSet().get (ParamID::output), editor, 92.0f, Palette::bone,
                     { { ParamRange::outputMin, "\xe2\x88\x92\xe2\x88\x9e" }, { -24.0f, "\xe2\x88\x92""24" }, { -12.0f, "\xe2\x88\x92""12" }, { -6.0f, "\xe2\x88\x92""6" }, { 0.0f, "0" } }),
      frequencyValue (p.getParameterSet().get (ParamID::frequency), 21.0f),
      intensityValue (p.getParameterSet().get (ParamID::intensity), 25.0f),
      outputValue    (p.getParameterSet().get (ParamID::output), 21.0f),
      inputMeter  ("Input",  MeterComponent::ScaleSide::left),
      outputMeter ("Output", MeterComponent::ScaleSide::right),
      bassAttachment   (p.getParameterSet().get (ParamID::originalBass), bassSwitch),
      bypassAttachment (p.getParameterSet().get (ParamID::bypass), presetBar.getPowerButton()),
      markerAttachment (p.getParameterSet().get (ParamID::frequency), [] (float) {}),
      texture (createPlateTexture())
{
    for (auto* c : std::initializer_list<juce::Component*> { &presetBar, &display, &frequencyKnob, &intensityKnob, &outputKnob, &frequencyValue, &intensityValue,
                                                             &outputValue, &inputMeter, &outputMeter, &bassSwitch, &peakLamp })
        addAndMakeVisible (c);

    display.onDragStart = [this] { markerAttachment.beginGesture(); };
    display.onDragEnd   = [this] { markerAttachment.endGesture(); };
    display.onFrequency = [this] (float hz) { markerAttachment.setValueAsPartOfGesture (juce::jlimit (ParamRange::frequencyMin, ParamRange::frequencyMax, hz)); };

    frequencyKnob.setTooltip (utf8 ("Hasta d\xc3\xb3nde llega el grave que se convierte en arm\xc3\xb3nicos. Ponlo cerca de la fundamental del instrumento. May\xc3\xbas para ajuste fino, doble clic para restablecer."));
    intensityKnob.setTooltip (utf8 ("Nivel de los arm\xc3\xb3nicos creados. A 0 dB suenan con la misma energ\xc3\xad""a que el grave del que salen. Empieza por debajo."));
    outputKnob.setTooltip    (utf8 ("Nivel de salida. \xc3\x9asalo para igualar el volumen y comparar con el bot\xc3\xb3n de encendido."));
}

void MainPanel::resized()
{
    const auto centred = [] (int x, int y, int w, int h) { return juce::Rectangle<int> (x - w / 2, y - h / 2, w, h); };

    presetBar.setBounds (0, 0, baseWidth, 42);
    display.setBounds (18, 56, baseWidth - 36, 160);

    frequencyKnob.setBounds (centred (frequencyX, knobY, 160, 156));
    intensityKnob.setBounds (centred (intensityX, knobY, 196, 196));
    outputKnob.setBounds    (centred (outputX,    knobY, 160, 156));

    frequencyValue.setBounds (centred (frequencyX, 421, 96, 26));
    intensityValue.setBounds (centred (intensityX, 437, 110, 30));
    outputValue.setBounds    (centred (outputX,    421, 96, 26));

    bassSwitch.setBounds (centred (frequencyX, 468, 180, 26));
    peakLamp.setBounds   (centred (outputX,    468, 110, 26));

    inputMeter.setBounds  (18, 232, 68, 252);
    outputMeter.setBounds (baseWidth - 18 - 68, 232, 68, 252);
}

void MainPanel::paint (juce::Graphics& g)
{
    const auto area = getLocalBounds().toFloat();
    g.setGradientFill (juce::ColourGradient::vertical (Palette::plateTop, 42.0f, Palette::plateBottom, area.getBottom()));
    g.fillRect (area);
    g.setTiledImageFill (texture, 0, 0, 1.0f);
    g.fillRect (area);
    g.setColour (juce::Colours::white.withAlpha (0.10f));
    g.fillRect (0.0f, 42.0f, area.getWidth(), 1.0f);

    const auto engraved = [&g] (const char* s, int x, float y, float height)
    {
        const auto box = juce::Rectangle<float> ((float) x - 70.0f, y, 140.0f, height + 4.0f);
        g.setFont (font (height, Weight::medium));
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.drawText (s, box.translated (0.0f, -0.8f), juce::Justification::centred, false);
        g.setColour (Palette::ivory);
        g.drawText (s, box, juce::Justification::centred, false);
    };
    engraved ("Frequency", frequencyX, 236.0f, 17.0f);
    engraved ("Intensity", intensityX, 222.0f, 19.0f);
    engraved ("Output",    outputX,    236.0f, 17.0f);
}

void MainPanel::refresh (double seconds)
{
    auto& bus = processor.getMeters();
    const auto dt = (float) juce::jlimit (0.0, 0.25, seconds);

    const auto block = bus.blockCounter.load (std::memory_order_acquire);
    secondsWithoutAudio = std::exchange (lastBlock, block) != block ? 0.0 : secondsWithoutAudio + dt;
    const bool running = secondsWithoutAudio < 0.25;

    HarmonicDisplay::Reading reading;
    reading.settings        = processor.getParameterSet().getSettings();
    reading.noteHz          = running ? bus.noteHz.load (std::memory_order_relaxed) : 0.0f;
    reading.noteDb          = running ? bus.noteDb.load (std::memory_order_relaxed) : dsp::MeterBus::kFloorDb;
    reading.bassPeakDb      = bus.originalBass.take();
    reading.harmonicsPeakDb = bus.harmonics.take();
    display.push (reading, dt);

    const int inputs = juce::jlimit (1, 2, processor.getTotalNumInputChannels()), outputs = juce::jlimit (1, 2, processor.getTotalNumOutputChannels());
    inputMeter.setNumChannels (inputs);
    outputMeter.setNumChannels (outputs);
    for (int ch = 0; ch < 2; ++ch)
    {
        const float in = bus.input[(size_t) ch].take(), out = bus.output[(size_t) ch].take();
        if (ch < inputs)  inputMeter.push (ch, in, dt);
        if (ch < outputs) outputMeter.push (ch, out, dt);
    }

    peakLamp.push (bus.limiterReduction.take(), dt);

    for (auto* v : { &frequencyValue, &intensityValue, &outputValue })
        v->refresh();
    presetBar.refresh();

    for (auto* c : std::initializer_list<juce::Component*> { &display, &frequencyKnob, &intensityKnob, &outputKnob, &frequencyValue, &intensityValue, &outputValue, &bassSwitch, &peakLamp })
        c->setAlpha (reading.settings.bypass ? 0.5f : 1.0f);
}

//==============================================================================
HondoEditor::HondoEditor (HondoProcessor& p)
    : AudioProcessorEditor (p), hondoProcessor (p), panel (p, *this)
{
    setLookAndFeel (&lookAndFeel);
    tooltips.setLookAndFeel (&lookAndFeel);
    addAndMakeVisible (panel);
    panel.setBounds (0, 0, MainPanel::baseWidth, MainPanel::baseHeight);

    panel.presetBar.getScale      = [this] { return (float) getWidth() / (float) MainPanel::baseWidth; };
    panel.presetBar.onScaleChosen = [this] (float scale) { setSize (juce::roundToInt (MainPanel::baseWidth * scale), juce::roundToInt (MainPanel::baseHeight * scale)); };

    const auto savedScale = juce::jlimit (minScale, maxScale, (float) hondoProcessor.getParameterSet().state.state.getProperty (scaleProperty, 1.0f));

    setResizable (true, true);
    getConstrainer()->setFixedAspectRatio ((double) MainPanel::baseWidth / MainPanel::baseHeight);
    setResizeLimits (juce::roundToInt (MainPanel::baseWidth * minScale), juce::roundToInt (MainPanel::baseHeight * minScale),
                     juce::roundToInt (MainPanel::baseWidth * maxScale), juce::roundToInt (MainPanel::baseHeight * maxScale));
    setSize (juce::roundToInt (MainPanel::baseWidth * savedScale), juce::roundToInt (MainPanel::baseHeight * savedScale));

    panel.refresh (0.0);
    vblank = { this, [this] (double now)
    {
        advance (lastFrame > 0.0 ? now - lastFrame : 0.0);
        lastFrame = now;
    } };
}

HondoEditor::~HondoEditor()
{
    vblank = {};
    tooltips.setLookAndFeel (nullptr);
    setLookAndFeel (nullptr);
}

void HondoEditor::resized()
{
    const float scale = (float) getWidth() / (float) MainPanel::baseWidth;
    panel.setTransform (juce::AffineTransform::scale (scale));
    lookAndFeel.setInterfaceScale (scale);
    hondoProcessor.getParameterSet().state.state.setProperty (scaleProperty, scale, nullptr);
}

} // namespace hondo
