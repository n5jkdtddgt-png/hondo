#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace hondo
{

HondoProcessor::HondoProcessor()
    : AudioProcessor (BusesProperties().withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
}

bool HondoProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto mono   = juce::AudioChannelSet::mono();
    const auto stereo = juce::AudioChannelSet::stereo();
    const auto in     = layouts.getMainInputChannelSet();
    const auto out    = layouts.getMainOutputChannelSet();

    return (in == mono && (out == mono || out == stereo)) || (in == stereo && out == stereo);
}

void HondoProcessor::prepareToPlay (double sampleRate, int)
{
    engine.prepare (sampleRate, getTotalNumOutputChannels());
    setLatencySamples (engine.getLatency());
    snapOnNextBlock = true;
}

void HondoProcessor::reset()
{
    engine.reset();
    snapOnNextBlock = true;
}

template <typename Sample>
void HondoProcessor::processInternal (juce::AudioBuffer<Sample>& buffer) noexcept
{
    const juce::ScopedNoDenormals noDenormals;
    const int inputs  = getTotalNumInputChannels();
    const int outputs = juce::jmin (getTotalNumOutputChannels(), buffer.getNumChannels());

    for (int ch = inputs; ch < outputs; ++ch) // mono in, stereo out
        buffer.copyFrom (ch, 0, buffer, 0, 0, buffer.getNumSamples());

    engine.setSettings (parameters.getSettings());

    if (std::exchange (snapOnNextBlock, false))
        engine.snapSettings();

    engine.process (buffer.getArrayOfWritePointers(), outputs, buffer.getNumSamples());
}

void HondoProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)  { processInternal (buffer); }
void HondoProcessor::processBlock (juce::AudioBuffer<double>& buffer, juce::MidiBuffer&) { processInternal (buffer); }

void HondoProcessor::getStateInformation (juce::MemoryBlock& destination)
{
    auto tree = parameters.state.copyState();
    tree.setProperty ("stateVersion", 1, nullptr);

    if (const auto xml = tree.createXml())
        copyXmlToBinary (*xml, destination);
}

void HondoProcessor::setStateInformation (const void* data, int size)
{
    if (const auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (parameters.state.state.getType()))
            parameters.state.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* HondoProcessor::createEditor()
{
    return new HondoEditor (*this);
}

} // namespace hondo

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new hondo::HondoProcessor();
}
