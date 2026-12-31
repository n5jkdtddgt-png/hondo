#include "PresetManager.h"

namespace hondo
{

namespace
{
    // Kept in the plug-in state so that a reopened project shows the same name.
    const juce::Identifier nameProperty   { "presetName" };
    const juce::Identifier isUserProperty { "presetIsUser" };
    const juce::Identifier loadedType     { "LoadedPreset" };
    const juce::Identifier otherType      { "OtherSlot" };
    const juce::Identifier slotBProperty  { "showingB" };

    constexpr const char* fileExtension = ".hondopreset";
    constexpr const char* fileTag       = "HondoPreset";

    bool same (const PresetValues& a, const PresetValues& b)
    {
        const auto close = [] (float x, float y) { return std::abs (x - y) < 0.051f; };
        return close (a.frequency, b.frequency) && close (a.intensity, b.intensity) && close (a.output, b.output) && a.originalBass == b.originalBass;
    }

    void store (juce::ValueTree& tree, const PresetValues& v)
    {
        tree.setProperty (ParamID::frequency,    v.frequency,    nullptr);
        tree.setProperty (ParamID::intensity,    v.intensity,    nullptr);
        tree.setProperty (ParamID::output,       v.output,       nullptr);
        tree.setProperty (ParamID::originalBass, v.originalBass, nullptr);
    }

    PresetValues limited (PresetValues v)
    {
        v.frequency = juce::jlimit (ParamRange::frequencyMin, ParamRange::frequencyMax, v.frequency);
        v.intensity = juce::jlimit (-ParamRange::intensityMax, ParamRange::intensityMax, v.intensity);
        v.output    = juce::jlimit (ParamRange::outputMin, 0.0f, v.output);
        return v;
    }

    PresetValues restore (const juce::ValueTree& tree)
    {
        const PresetValues d;
        return limited ({ (float) tree.getProperty (ParamID::frequency, d.frequency),
                          (float) tree.getProperty (ParamID::intensity, d.intensity),
                          (float) tree.getProperty (ParamID::output, d.output),
                          (bool)  tree.getProperty (ParamID::originalBass, d.originalBass) });
    }
}

const std::vector<PresetManager::FactoryPreset>& PresetManager::getFactoryPresets()
{
    // Output compensates the measured loudness: see Tools/measure_audio.py.
    static const std::vector<FactoryPreset> presets
    {
        { "Kick Body",         {  75.0f,  -4.0f, -0.6f, true  } },
        { "Kick No Sub",       {  60.0f,   3.0f,  0.0f, false } },
        { "808 On Phones",     {  70.0f,  -3.0f, -2.5f, true  } },
        { "Synth Bass",        {  90.0f,  -4.0f, -1.4f, true  } },
        { "Electric Bass",     { 100.0f,  -7.0f, -0.8f, true  } },
        { "Upright Bass",      { 110.0f,  -9.0f, -0.6f, true  } },
        { "Vocal Chest",       { 170.0f, -11.0f, -0.3f, true  } },
        { "Mix Floor",         {  60.0f, -12.0f, -0.2f, true  } },
        { "Thin Source",       { 150.0f,   2.0f, -1.8f, true  } },
        { "Five-Inch Speaker", { 110.0f,   4.0f, -1.5f, false } },
    };

    return presets;
}

PresetManager::PresetManager (PluginParameters& p) : parameters (p)
{
    loadDefault();
}

PresetValues PresetManager::readParameters() const
{
    const auto s = parameters.getSettings();
    return { (float) s.frequencyHz, (float) s.intensityDb, (float) s.outputDb, s.originalBass };
}

void PresetManager::writeParameters (const PresetValues& v)
{
    const auto set = [this] (const char* id, float value)
    {
        auto& parameter = parameters.get (id);
        const auto normalised = parameter.convertTo0to1 (value);

        if (std::abs (parameter.getValue() - normalised) < 1.0e-6f)
            return;

        parameter.beginChangeGesture();
        parameter.setValueNotifyingHost (normalised);
        parameter.endChangeGesture();
    };

    set (ParamID::frequency,    v.frequency);
    set (ParamID::intensity,    v.intensity);
    set (ParamID::output,       v.output);
    set (ParamID::originalBass, v.originalBass ? 1.0f : 0.0f);
}

void PresetManager::apply (const PresetValues& v, const juce::String& name, bool isUser)
{
    writeParameters (v);

    auto& tree = parameters.state.state;
    tree.setProperty (nameProperty,   name,   nullptr);
    tree.setProperty (isUserProperty, isUser, nullptr);
    auto loaded = tree.getOrCreateChildWithName (loadedType, nullptr);
    store (loaded, v);
}

void PresetManager::loadDefault() { apply ({}, defaultName, false); }

void PresetManager::loadFactory (int index)
{
    const auto& presets = getFactoryPresets();

    if (juce::isPositiveAndBelow (index, (int) presets.size()))
        apply (presets[(size_t) index].values, presets[(size_t) index].name, false);
}

bool PresetManager::loadUser (const juce::String& name)
{
    const auto xml = juce::parseXMLIfTagMatches (fileFor (name), fileTag);

    if (xml == nullptr)
        return false;

    apply (restore (juce::ValueTree::fromXml (*xml)), name, true);
    return true;
}

void PresetManager::step (int direction)
{
    // One list: Default, factory presets, user presets.
    const auto users   = getUserPresetNames();
    const int factory  = (int) getFactoryPresets().size();
    const int total    = 1 + factory + users.size();
    const auto current = getCurrentName();
    int index = 0;

    if (isCurrentUserPreset())
        index = juce::jmax (0, 1 + factory + users.indexOf (current));
    else
        for (int i = 0; i < factory; ++i)
            if (current == getFactoryPresets()[(size_t) i].name)
                index = i + 1;

    index = (index + direction + total) % total;

    if (index == 0)            loadDefault();
    else if (index <= factory) loadFactory (index - 1);
    else                       loadUser (users[index - 1 - factory]);
}

//==============================================================================
juce::ValueTree PresetManager::snapshot() const
{
    const auto& tree = parameters.state.state;
    juce::ValueTree slot (otherType);
    store (slot, readParameters());
    slot.setProperty (nameProperty,   getCurrentName(),      nullptr);
    slot.setProperty (isUserProperty, isCurrentUserPreset(), nullptr);
    slot.appendChild (tree.getChildWithName (loadedType).createCopy(), nullptr);
    return slot;
}

void PresetManager::toggleAB()
{
    auto& tree = parameters.state.state;
    const auto current = snapshot();
    auto other = tree.getChildWithName (otherType);

    if (! other.isValid()) // first use: B starts as a copy of A
        other = current.createCopy();

    tree.removeChild (tree.getChildWithName (otherType), nullptr);
    tree.removeChild (tree.getChildWithName (loadedType), nullptr);
    tree.appendChild (current, nullptr);
    tree.appendChild (other.getChildWithName (loadedType).createCopy(), nullptr);
    tree.setProperty (nameProperty,   other.getProperty (nameProperty),   nullptr);
    tree.setProperty (isUserProperty, other.getProperty (isUserProperty), nullptr);
    tree.setProperty (slotBProperty,  ! isShowingB(), nullptr);
    writeParameters (restore (other));
}

void PresetManager::copyToOther()
{
    auto& tree = parameters.state.state;
    tree.removeChild (tree.getChildWithName (otherType), nullptr);
    tree.appendChild (snapshot(), nullptr);
}

bool PresetManager::isShowingB() const { return parameters.state.state.getProperty (slotBProperty, false); }

//==============================================================================
juce::File PresetManager::getUserFolder() const
{
    const auto base = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
   #if JUCE_MAC
    return base.getChildFile ("Audio/Presets").getChildFile (JucePlugin_Manufacturer).getChildFile (JucePlugin_Name);
   #else
    return base.getChildFile (JucePlugin_Manufacturer).getChildFile (JucePlugin_Name).getChildFile ("Presets");
   #endif
}

juce::File PresetManager::fileFor (const juce::String& name) const
{
    return getUserFolder().getChildFile (juce::File::createLegalFileName (name) + fileExtension);
}

juce::StringArray PresetManager::getUserPresetNames() const
{
    juce::StringArray names;

    for (const auto& file : getUserFolder().findChildFiles (juce::File::findFiles, false, juce::String ("*") + fileExtension))
        names.add (file.getFileNameWithoutExtension());

    names.sortNatural();
    return names;
}

juce::Result PresetManager::saveUser (const juce::String& requestedName)
{
    const auto name = juce::File::createLegalFileName (requestedName.trim());

    if (name.isEmpty())
        return juce::Result::fail ("Escribe un nombre para el preset.");

    if (const auto created = getUserFolder().createDirectory(); created.failed())
        return created;

    const auto v = readParameters();
    juce::ValueTree tree (fileTag);
    tree.setProperty ("version", 1, nullptr);
    store (tree, v);

    if (const auto xml = tree.createXml(); xml == nullptr || ! xml->writeTo (fileFor (name)))
        return juce::Result::fail ("No se ha podido escribir en " + getUserFolder().getFullPathName());

    apply (v, name, true);
    return juce::Result::ok();
}

bool PresetManager::deleteUser (const juce::String& name)
{
    if (! fileFor (name).moveToTrash())
        return false;

    if (isCurrentUserPreset() && getCurrentName() == name)
        parameters.state.state.setProperty (isUserProperty, false, nullptr);

    return true;
}

juce::String PresetManager::getCurrentName() const { return parameters.state.state.getProperty (nameProperty, defaultName).toString(); }
bool PresetManager::isCurrentUserPreset() const    { return parameters.state.state.getProperty (isUserProperty, false); }
bool PresetManager::isModified() const             { return ! same (restore (parameters.state.state.getChildWithName (loadedType)), readParameters()); }

} // namespace hondo
