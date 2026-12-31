#pragma once

#include "../Parameters/PluginParameters.h"

namespace hondo
{

struct PresetValues
{
    float frequency = 80.0f, intensity = -10.0f, output = 0.0f;
    bool originalBass = true;
};

/** Factory presets, user presets stored as small XML files, and the A/B pair.
    Message thread only. */
class PresetManager
{
public:
    struct FactoryPreset
    {
        const char* name;
        PresetValues values;
    };

    explicit PresetManager (PluginParameters&);

    static const std::vector<FactoryPreset>& getFactoryPresets();
    juce::StringArray getUserPresetNames() const;

    void loadDefault();
    void loadFactory (int index);
    bool loadUser (const juce::String& name);
    void step (int direction);

    juce::Result saveUser (const juce::String& name);
    bool deleteUser (const juce::String& name);
    juce::File getUserFolder() const;

    juce::String getCurrentName() const;
    bool isCurrentUserPreset() const;
    bool isModified() const;

    /** Two sets of controls to compare; both are saved with the project. */
    void toggleAB();
    void copyToOther();
    bool isShowingB() const;

    static constexpr const char* defaultName = "Default";

private:
    void apply (const PresetValues&, const juce::String& name, bool isUser);
    void writeParameters (const PresetValues&);
    PresetValues readParameters() const;
    juce::ValueTree snapshot() const;
    juce::File fileFor (const juce::String& name) const;

    PluginParameters& parameters;
};

} // namespace hondo
