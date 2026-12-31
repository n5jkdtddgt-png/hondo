// Drives the real editor with synthetic mouse and keyboard input and checks what
// reaches the parameters and the host, plus presets and state recall.

#include "../Source/PluginEditor.h"

#include <cstdio>
#include <cstdlib>

using namespace juce;
using hondo::gui::KnobComponent;

static int failures = 0, checks = 0;

static void check (bool ok, const String& what, double measured = 0.0)
{
    ++checks;
    if (! ok) ++failures;
    std::printf ("  [%s] %-66s %8.3f\n", ok ? " ok " : "FAIL", what.toRawUTF8(), measured);
}

static bool closeTo (double a, double b, double tolerance = 0.051) { return std::abs (a - b) <= tolerance; }

/** Counts what a host would record as automation. */
struct HostEar final : AudioProcessorListener
{
    void audioProcessorParameterChanged (AudioProcessor*, int, float) override { ++changes; }
    void audioProcessorChanged (AudioProcessor*, const ChangeDetails&) override {}
    void audioProcessorParameterChangeGestureBegin (AudioProcessor*, int) override { ++begins; ++open; }
    void audioProcessorParameterChangeGestureEnd (AudioProcessor*, int) override   { ++ends; --open; }
    void clear() { changes = begins = ends = open = 0; }
    int changes = 0, begins = 0, ends = 0, open = 0;
};

static MouseEvent event (Component& c, Point<float> position, ModifierKeys mods, int clicks = 1)
{
    const auto now = Time::getCurrentTime();
    return { Desktop::getInstance().getMainMouseSource(), position, mods, MouseInputSource::defaultPressure,
             MouseInputSource::defaultOrientation, MouseInputSource::defaultRotation,
             MouseInputSource::defaultTiltX, MouseInputSource::defaultTiltY,
             &c, &c, now, position, now, clicks, false };
}

static void drag (KnobComponent& f, float pixels, int extraMods = 0)
{
    const ModifierKeys mods (ModifierKeys::leftButtonModifier | extraMods);
    const auto start = f.getLocalBounds().getCentre().toFloat();
    f.mouseDown (event (f, start, mods));
    for (int i = 1; i <= 10; ++i)
        f.mouseDrag (event (f, start.translated (0.0f, pixels * (float) i / 10.0f), mods));
    f.mouseUp (event (f, start.translated (0.0f, pixels), mods));
}

template <typename Type>
static void collect (Component& parent, std::vector<Type*>& found)
{
    for (auto* child : parent.getChildren())
    {
        if (auto* match = dynamic_cast<Type*> (child)) found.push_back (match);
        collect (*child, found);
    }
}

int main()
{
    // User presets go to a throw-away home folder, never to the real one.
    const auto home = File::createTempFile ("hondo-ui-test");
    home.createDirectory();
   #if JUCE_MAC || JUCE_LINUX
    setenv ("HOME", home.getFullPathName().toRawUTF8(), 1);
    setenv ("CFFIXED_USER_HOME", home.getFullPathName().toRawUTF8(), 1);
   #endif

    ScopedJuceInitialiser_GUI gui;
    hondo::HondoProcessor processor;
    processor.prepareToPlay (48000.0, 512);
    HostEar host;
    processor.addListener (&host);

    std::vector<RangedAudioParameter*> params;
    for (auto* p : processor.getParameters())
        params.push_back (dynamic_cast<RangedAudioParameter*> (p));
    const auto param = [&] (const String& name) -> RangedAudioParameter&
    {
        for (auto* p : params) if (p->getName (64) == name) return *p;
        std::printf ("parameter %s missing\n", name.toRawUTF8());
        std::exit (2);
    };
    const auto value = [] (RangedAudioParameter& p) { return (double) p.convertFrom0to1 (p.getValue()); };

    std::unique_ptr<AudioProcessorEditor> editor (processor.createEditorAndMakeActive());
    auto& presets = processor.getPresets();

    std::vector<KnobComponent*> knobs;
    collect (*editor, knobs);
    check (knobs.size() == 3, "The editor has exactly three knobs", (double) knobs.size());
    std::sort (knobs.begin(), knobs.end(), [] (auto* a, auto* b) { return a->getX() < b->getX(); });

    struct Case { const char* name; KnobComponent* knob; double start; };
    for (const auto& c : { Case { "Frequency", knobs[0], 90.0 }, Case { "Intensity", knobs[1], 2.0 }, Case { "Output", knobs[2], -12.0 } })
    {
        std::printf ("%s\n", c.name);
        auto& p = param (c.name);
        auto& f = *c.knob;
        const auto rest = [&] { p.setValueNotifyingHost (p.convertTo0to1 ((float) c.start)); f.setValue (c.start, dontSendNotification); host.clear(); };
        const double origin = p.convertTo0to1 ((float) c.start);

        rest();
        drag (f, 44.0f);
        const double coarse = p.getValue() - origin;
        check (closeTo (coarse, -0.2, 0.01), "Dragging 44 px down turns it a fifth of its travel", coarse);
        check (host.begins == 1 && host.ends == 1 && host.changes > 1, "The host sees one automation gesture with changes", host.changes);

        rest();
        drag (f, 44.0f, ModifierKeys::shiftModifier);
        check (closeTo (p.getValue() - origin, -0.02, 0.005), "With Shift the same drag turns a tenth", p.getValue() - origin);

        rest();
        drag (f, -2000.0f);
        check (closeTo (value (p), p.getNormalisableRange().end), "Dragging past the end stops at the maximum", value (p));
        drag (f, 2000.0f);
        check (closeTo (value (p), p.getNormalisableRange().start), "Dragging past the start stops at the minimum", value (p));

        rest();
        f.mouseDoubleClick (event (f, f.getLocalBounds().getCentre().toFloat(), ModifierKeys::leftButtonModifier, 2));
        check (closeTo (value (p), p.convertFrom0to1 (p.getDefaultValue())), "Double-click restores the default", value (p));
        check (host.open == 0 && host.begins == 1, "The reset is one closed gesture", host.begins);

        rest();
        f.mouseWheelMove (event (f, {}, ModifierKeys()), { 0.0f, 0.25f, false, false, false });
        check (p.getValue() > origin && p.getValue() < origin + 0.1, "The wheel raises it by a small step", p.getValue() - origin);
        rest();
        f.mouseWheelMove (event (f, {}, ModifierKeys()), { 0.0f, 0.001f, false, false, false });
        check (value (p) > c.start && value (p) < c.start + 0.25, "The slightest wheel movement still does something", value (p) - c.start);
        check (host.open == 0, "The wheel leaves no gesture open", host.open);
    }

    std::printf ("Typed values\n");
    std::vector<Label*> labels;
    collect (*editor, labels);
    const auto type = [&] (const String& name, const String& text)
    {
        for (auto* l : labels)
            if (l->getTitle() == name + " valor")
            {
                l->showEditor();
                l->getCurrentTextEditor()->setText (text, false);
                l->hideEditor (false);
            }
        return value (param (name));
    };
    check (closeTo (type ("Frequency", "63,5 Hz"), 63.5), "Frequency accepts 63,5 Hz", value (param ("Frequency")));
    check (closeTo (type ("Frequency", "9000"), 256.0), "Frequency limits 9000", value (param ("Frequency")));
    check (closeTo (type ("Intensity", "+4.5"), 4.5), "Intensity accepts +4.5", value (param ("Intensity")));
    check (closeTo (type ("Intensity", "abc"), 4.5), "Letters change nothing", value (param ("Intensity")));
    check (closeTo (type ("Output", "6"), -6.0), "Output understands 6 as -6", value (param ("Output")));
    check (closeTo (type ("Output", "-inf"), -60.0), "Output accepts -inf", value (param ("Output")));

    std::printf ("Switches and marker\n");
    std::vector<ToggleButton*> toggles;
    collect (*editor, toggles);
    check (toggles.size() == 1, "There is one In / Out switch", (double) toggles.size());
    toggles[0]->setToggleState (false, sendNotificationSync);
    check (param ("Original Bass").getValue() < 0.5f, "It takes the original bass out", param ("Original Bass").getValue());
    std::vector<hondo::gui::PresetBar*> bars;
    collect (*editor, bars);
    bars[0]->getPowerButton().setToggleState (true, sendNotificationSync);
    check (param ("Bypass").getValue() > 0.5f, "The power button bypasses", param ("Bypass").getValue());
    bars[0]->getPowerButton().setToggleState (false, sendNotificationSync);

    std::vector<hondo::gui::HarmonicDisplay*> displays;
    collect (*editor, displays);
    auto& display = *displays[0];
    param ("Frequency").setValueNotifyingHost (param ("Frequency").convertTo0to1 (100.0f));
    dynamic_cast<hondo::HondoEditor&> (*editor).advance (0.02);
    const auto plotX = [&] (float hz) { return 14.0f + ((float) display.getWidth() - 28.0f) * std::log (hz / 20.0f) / std::log (100.0f); };
    host.clear();
    display.mouseDown (event (display, { plotX (100.0f), 80.0f }, ModifierKeys::leftButtonModifier));
    display.mouseDrag (event (display, { plotX (160.0f), 80.0f }, ModifierKeys::leftButtonModifier));
    display.mouseUp   (event (display, { plotX (160.0f), 80.0f }, ModifierKeys::leftButtonModifier));
    check (closeTo (value (param ("Frequency")), 160.0, 0.2) && host.begins == 1 && host.open == 0, "Dragging the marker in the display moves Frequency", value (param ("Frequency")));

    std::printf ("Presets\n");
    const auto& factory = hondo::PresetManager::getFactoryPresets();
    for (int i = 0; i < (int) factory.size(); ++i)
    {
        presets.loadFactory (i);
        const auto& v = factory[(size_t) i].values;
        check (closeTo (value (param ("Frequency")), v.frequency) && closeTo (value (param ("Intensity")), v.intensity) && closeTo (value (param ("Output")), v.output)
                 && (param ("Original Bass").getValue() > 0.5f) == v.originalBass && ! presets.isModified() && presets.getCurrentName() == factory[(size_t) i].name,
               String ("Factory preset loads exactly: ") + factory[(size_t) i].name, v.intensity);
    }
    drag (*knobs[1], 12.0f);
    check (presets.isModified(), "Moving a control marks the preset as modified");

    const double saved = value (param ("Intensity"));
    const bool sandboxed = presets.getUserFolder().isAChildOf (home);
    if (sandboxed)
    {
        check (presets.saveUser ("Mi bajo / prueba").wasOk(), "A user preset is saved, even with a slash in its name");
        check (presets.getUserPresetNames().size() == 1, "It is listed", presets.getUserPresetNames().size());
        const auto listed = presets.getUserPresetNames()[0];
        presets.loadDefault();
        check (closeTo (value (param ("Intensity")), -10.0), "The reset button's action returns to the default (dB)", value (param ("Intensity")));
        check (presets.loadUser (listed) && closeTo (value (param ("Intensity")), saved), "The user preset comes back unchanged (dB)", value (param ("Intensity")));
    }
    else
        std::printf ("  [skip] user presets: the preset folder could not be redirected\n");

    std::printf ("A/B\n");
    presets.loadFactory (0);
    const auto nameA = presets.getCurrentName();
    presets.toggleAB();
    check (presets.isShowingB() && ! presets.isModified() && closeTo (value (param ("Frequency")), 75.0), "B starts as a copy of A", value (param ("Frequency")));
    presets.loadFactory (8);
    presets.toggleAB();
    check (! presets.isShowingB() && presets.getCurrentName() == nameA && closeTo (value (param ("Frequency")), 75.0), "A comes back as it was", value (param ("Frequency")));
    presets.toggleAB();
    check (closeTo (value (param ("Frequency")), 150.0), "B too", value (param ("Frequency")));
    {
        MemoryBlock both;
        processor.getStateInformation (both);
        hondo::HondoProcessor other;
        other.setStateInformation (both.getData(), (int) both.getSize());
        other.getPresets().toggleAB();
        check (! other.getPresets().isShowingB() && closeTo (other.getParameterSet().getSettings().frequencyHz, 75.0), "Both survive in the saved project", other.getParameterSet().getSettings().frequencyHz);
    }
    presets.copyToOther();
    presets.toggleAB();
    check (closeTo (value (param ("Frequency")), 150.0), "Copying B over A", value (param ("Frequency")));

    std::printf ("Session recall with the editor open\n");
    presets.loadFactory (3);
    drag (*knobs[1], 40.0f);
    const double intensity = value (param ("Intensity")), frequency = value (param ("Frequency")), output = value (param ("Output"));
    MemoryBlock state;
    processor.getStateInformation (state);
    hondo::HondoProcessor reopened;
    reopened.setStateInformation (state.getData(), (int) state.getSize());
    bool same = true;
    for (size_t i = 0; i < params.size(); ++i)
        same = same && closeTo (reopened.getParameters()[(int) i]->getValue(), params[i]->getValue(), 1.0e-6);
    check (same, "A new instance gets every parameter back (Intensity dB)", intensity);
    check (reopened.getPresets().getCurrentName() == presets.getCurrentName() && reopened.getPresets().isModified(), "It also recalls the preset name and its modified mark");
    presets.loadDefault();
    processor.setStateInformation (state.getData(), (int) state.getSize());
    check (closeTo (value (param ("Intensity")), intensity) && closeTo (value (param ("Frequency")), frequency) && closeTo (value (param ("Output")), output), "Recall into an open editor restores the controls (dB)", value (param ("Intensity")));

    processor.removeListener (&host);
    processor.editorBeingDeleted (editor.get());
    editor.reset();
    home.deleteRecursively();

    std::printf ("\n%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
