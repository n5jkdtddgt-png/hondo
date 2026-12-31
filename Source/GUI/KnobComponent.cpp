#include "KnobComponent.h"

namespace hondo::gui
{

namespace
{
    constexpr double kFineFactor = 0.1, kTravelPixels = 220.0;
}

KnobComponent::KnobComponent (juce::RangedAudioParameter& p, juce::AudioProcessorEditor& e, float capDiameter, juce::Colour c, std::vector<Mark> m)
    : juce::Slider (juce::Slider::RotaryVerticalDrag, juce::Slider::NoTextBox),
      parameter (p), editor (e), diameter (capDiameter), colour (c), marks (std::move (m)), attachment (p, *this)
{
    setTitle (p.getName (64));
    setWantsKeyboardFocus (false); // the space bar belongs to the DAW transport
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
    setRepaintsOnMouseActivity (true);
}

float KnobComponent::angleFor (double value)
{
    return kSweep * (2.0f * (float) valueToProportionOfLength (value) - 1.0f);
}

/** The cap does not turn with the value: a turned metal face keeps its shine still. */
const juce::Image& KnobComponent::capImage()
{
    if (cap.isValid())
        return cap;

    constexpr float s = 3.0f; // drawn large once, then scaled down
    const float d = diameter * s, r = 0.5f * d;
    cap = juce::Image (juce::Image::ARGB, (int) d + 2, (int) d + 2, true);
    juce::Graphics g (cap);
    const juce::Point<float> c (r + 1.0f, r + 1.0f);
    const auto disc = [c] (float radius) { return juce::Rectangle<float> (2.0f * radius, 2.0f * radius).withCentre (c); };

    // Skirt, with a fine knurl
    g.setGradientFill (juce::ColourGradient::vertical (juce::Colour (0xff57555f), 0.0f, juce::Colour (0xff141317), d));
    g.fillEllipse (disc (r));

    const int teeth = juce::roundToInt (diameter * 1.1f);
    for (int i = 0; i < teeth; ++i)
    {
        const float a = juce::MathConstants<float>::twoPi * (float) i / (float) teeth;
        g.setColour (juce::Colours::black.withAlpha (0.42f));
        g.drawLine ({ c.getPointOnCircumference (r * 0.90f, a), c.getPointOnCircumference (r * 0.99f, a) }, 1.3f * s * 0.5f);
    }

    // Bevel
    const float face = r * 0.86f;
    g.setGradientFill (juce::ColourGradient::vertical (juce::Colour (0xffa29fac), c.y - face, juce::Colour (0xff1b1a1f), c.y + face));
    g.fillEllipse (disc (face + 1.1f * s));

    // Face turned on a lathe: the light opens in two opposite fans
    constexpr int wedges = 360;
    for (int i = 0; i < wedges; ++i)
    {
        const float a = juce::MathConstants<float>::twoPi * (float) i / (float) wedges;
        const float main = std::pow (std::abs (std::cos (a - 0.62f)), 7.0f), side = std::pow (std::abs (std::cos (a + 0.75f)), 22.0f);
        const float level = 0.205f + 0.25f * main + 0.10f * side;
        juce::Path wedge;
        wedge.addPieSegment (disc (face), a, a + 2.4f * juce::MathConstants<float>::twoPi / (float) wedges, 0.0f);
        g.setColour (juce::Colour::fromHSV (0.70f, 0.075f, level, 1.0f));
        g.fillPath (wedge);
    }

    juce::Random random (17);
    for (float ring = 3.0f * s; ring < face - s; ring += 0.75f * s)
    {
        g.setColour ((random.nextBool() ? juce::Colours::white : juce::Colours::black).withAlpha (0.02f + 0.05f * random.nextFloat()));
        g.drawEllipse (disc (ring), 0.8f);
    }

    // Shallow dish
    g.setGradientFill ({ juce::Colours::black.withAlpha (0.30f), c.x, c.y - face * 0.7f, juce::Colours::white.withAlpha (0.07f), c.x, c.y + face * 0.75f, false });
    g.fillEllipse (disc (face * 0.72f));
    return cap;
}

void KnobComponent::paint (juce::Graphics& g)
{
    const auto c = getLocalBounds().toFloat().getCentre();
    const float r = 0.5f * diameter, track = r + 8.0f;
    const bool active = isMouseOverOrDragging();
    const float angle = angleFor (getValue());

    // Scale
    g.setFont (font (13.0f, Weight::medium));
    for (const auto& mark : marks)
    {
        const float a = angleFor (mark.value);
        g.setColour (Palette::ivoryDim);
        g.drawLine ({ c.getPointOnCircumference (track + 5.0f, a), c.getPointOnCircumference (track + 10.0f, a) }, 1.2f);
        const auto at = c.getPointOnCircumference (track + 20.0f, a);
        g.drawText (juce::String::fromUTF8 (mark.text), juce::Rectangle<float> (40.0f, 16.0f).withCentre (at), juce::Justification::centred, false);
    }

    // Groove and lit arc
    juce::Path groove, lit;
    groove.addCentredArc (c.x, c.y, track, track, 0.0f, -kSweep, kSweep, true);
    g.setColour (juce::Colours::white.withAlpha (0.09f));
    g.strokePath (groove, juce::PathStrokeType (4.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), juce::AffineTransform::translation (0.0f, 0.8f));
    g.setColour (Palette::glass);
    g.strokePath (groove, juce::PathStrokeType (4.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    if (angle > -kSweep + 0.01f)
    {
        lit.addCentredArc (c.x, c.y, track, track, 0.0f, -kSweep, angle, true);
        g.setColour (active ? colour.brighter (0.2f) : colour);
        g.strokePath (lit, juce::PathStrokeType (2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // Shadow on the plate
    for (int i = 6; i > 0; --i)
    {
        g.setColour (juce::Colours::black.withAlpha (0.075f));
        g.fillEllipse (juce::Rectangle<float> (diameter, diameter).withCentre (c.translated (0.0f, r * 0.09f)).expanded ((float) i * r * 0.018f));
    }

    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.setOpacity (1.0f);
    g.drawImage (capImage(), juce::Rectangle<float> (diameter, diameter).withCentre (c));

    // Pointer: a milled slot with a coloured inlay
    const juce::Line<float> slot (c.getPointOnCircumference (r * 0.44f, angle), c.getPointOnCircumference (r * 0.77f, angle));
    juce::Path pointer;
    pointer.startNewSubPath (slot.getStart());
    pointer.lineTo (slot.getEnd());
    g.setColour (juce::Colours::black.withAlpha (0.7f));
    g.strokePath (pointer, juce::PathStrokeType (juce::jmax (4.6f, r * 0.085f), juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (active ? colour.brighter (0.2f) : colour);
    g.strokePath (pointer, juce::PathStrokeType (juce::jmax (2.6f, r * 0.048f), juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

//==============================================================================
void KnobComponent::moveTo (double normalised)
{
    setValue (proportionOfLengthToValue (juce::jlimit (0.0, 1.0, normalised)), juce::sendNotificationSync);
}

void KnobComponent::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
    {
        showMenu();
        return;
    }

    dragGesture  = std::make_unique<ScopedDragNotification> (*this);
    dragPosition = valueToProportionOfLength (getValue());
    lastMouse    = e.position;
    repaint();
}

void KnobComponent::mouseDrag (const juce::MouseEvent& e)
{
    if (dragGesture == nullptr)
        return;

    const bool fine = e.mods.isShiftDown() || e.mods.isCommandDown();
    const double movement = (lastMouse.y - e.position.y) + (e.position.x - lastMouse.x);
    lastMouse = e.position;
    dragPosition = juce::jlimit (0.0, 1.0, dragPosition + movement / kTravelPixels * (fine ? kFineFactor : 1.0));
    moveTo (dragPosition);
}

void KnobComponent::mouseUp (const juce::MouseEvent&)
{
    dragGesture.reset();
    repaint();
}

void KnobComponent::mouseDoubleClick (const juce::MouseEvent&) { resetToDefault(); }

void KnobComponent::resetToDefault()
{
    const ScopedDragNotification gesture (*this);
    setValue (parameter.convertFrom0to1 (parameter.getDefaultValue()), juce::sendNotificationSync);
}

void KnobComponent::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (dragGesture != nullptr)
        return;

    // Shift turns a vertical wheel into a horizontal one on macOS.
    const double movement = (std::abs (wheel.deltaY) > std::abs (wheel.deltaX) ? wheel.deltaY : -wheel.deltaX) * (wheel.isReversed ? -1.0 : 1.0);

    if (std::abs (movement) < 1.0e-6)
        return;

    const bool fine = e.mods.isShiftDown() || e.mods.isCommandDown();
    const double before = getValue();
    const ScopedDragNotification gesture (*this);
    moveTo (valueToProportionOfLength (before) + movement * 0.25 * (fine ? kFineFactor : 1.0));

    if (juce::exactlyEqual (before, getValue())) // smaller than one step: take one step
        setValue (before + (movement > 0.0 ? 0.1 : -0.1), juce::sendNotificationSync);
}

void KnobComponent::showMenu()
{
    juce::PopupMenu menu;

    if (auto* context = editor.getHostContext())
        if (const auto hostMenu = context->getContextMenuForParameter (&parameter))
            menu = hostMenu->getEquivalentPopupMenu();

    if (menu.containsAnyActiveItems())
        menu.addSeparator();

    juce::Component::SafePointer<KnobComponent> safe (this);
    menu.addItem ("Restablecer", [safe] { if (safe != nullptr) safe->resetToDefault(); });
    menu.setLookAndFeel (&getLookAndFeel());
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
}

} // namespace hondo::gui
