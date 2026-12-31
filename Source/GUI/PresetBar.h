#pragma once

#include "CustomLookAndFeel.h"
#include "../Presets/PresetManager.h"

namespace hondo::gui
{

/** Header strip: bypass, name, presets, A/B and reset. */
class PresetBar final : public juce::Component
{
public:
    explicit PresetBar (PresetManager&);
    ~PresetBar() override;

    /** Asked for a new interface scale from the menu (1.0 = 100 %). */
    std::function<void (float)> onScaleChosen;
    std::function<float()> getScale;

    juce::Button& getPowerButton() { return power; }

    /** Refreshes the name and the "modified" mark. */
    void refresh();

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    class IconButton final : public juce::Button
    {
    public:
        enum class Icon { previous, next, reset };
        IconButton (Icon, const juce::String& title, const juce::String& tooltip);
        void paintButton (juce::Graphics&, bool over, bool down) override;
    private:
        Icon icon;
    };

    /** Shows A or B; a click swaps the two sets of controls. */
    class ABButton final : public juce::Button
    {
    public:
        ABButton();
        void paintButton (juce::Graphics&, bool over, bool down) override;
        bool showingB = false;
    };

    /** Lit while the processing is on. Its toggle state is the bypass. */
    class PowerButton final : public juce::Button
    {
    public:
        PowerButton();
        void paintButton (juce::Graphics&, bool over, bool down) override;
    };

    class NameButton final : public juce::Button
    {
    public:
        NameButton();
        void paintButton (juce::Graphics&, bool over, bool down) override;
        juce::String text;
    };

    void showMenu();
    void askForName();
    void save (const juce::String& presetName);
    void reportProblem (const juce::String&);

    PresetManager& presets;
    IconButton previous, next, reset;
    NameButton name;
    ABButton ab;
    PowerButton power;
    std::unique_ptr<juce::AlertWindow> dialog;
};

} // namespace hondo::gui
