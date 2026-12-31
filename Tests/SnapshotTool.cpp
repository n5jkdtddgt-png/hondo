// hondo_snapshot <in.wav> <out.png> <scale> <seconds> [Intensity=-6 ...] [Preset=n]
// Plays the file through the processor and draws the editor as it looks at that moment.

#include "../Source/PluginEditor.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <iostream>

using namespace juce;

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui;

    if (argc < 5) { std::cerr << "usage: hondo_snapshot <in.wav> <out.png> <scale> <seconds> [Intensity=-6 ...]" << std::endl; return 2; }

    WavAudioFormat wav;
    const std::unique_ptr<AudioFormatReader> reader (wav.createReaderFor (File (argv[1]).createInputStream().release(), true));
    if (reader == nullptr) return 1;

    const int channels = (int) reader->numChannels, block = 480;
    hondo::HondoProcessor processor;
    const auto set = channels == 1 ? AudioChannelSet::mono() : AudioChannelSet::stereo();
    AudioProcessor::BusesLayout layout;
    layout.inputBuses.add (set);
    layout.outputBuses.add (set);
    processor.setBusesLayout (layout);

    for (int i = 5; i < argc; ++i)
    {
        const auto name = String (argv[i]).upToFirstOccurrenceOf ("=", false, false);
        const auto value = String (argv[i]).fromFirstOccurrenceOf ("=", false, false).getFloatValue();
        if (name == "Preset") { processor.getPresets().loadFactory ((int) value); continue; }
        for (auto* p : processor.getParameters())
            if (p->getName (64) == name)
                if (auto* ranged = dynamic_cast<RangedAudioParameter*> (p))
                    ranged->setValueNotifyingHost (ranged->convertTo0to1 (value));
    }

    processor.prepareToPlay (reader->sampleRate, block);
    const std::unique_ptr<AudioProcessorEditor> base (processor.createEditorAndMakeActive());
    auto& editor = dynamic_cast<hondo::HondoEditor&> (*base);
    const float scale = String (argv[3]).getFloatValue();
    editor.setSize (roundToInt (hondo::MainPanel::baseWidth * scale), roundToInt (hondo::MainPanel::baseHeight * scale));

    AudioBuffer<float> audio (channels, block);
    MidiBuffer midi;
    const int total = roundToInt (String (argv[4]).getDoubleValue() * reader->sampleRate);

    for (int pos = 0; pos < total; pos += block)
    {
        reader->read (&audio, 0, block, pos, true, true);
        processor.processBlock (audio, midi);
        editor.advance (block / reader->sampleRate);
    }

    const auto image = editor.createComponentSnapshot (editor.getLocalBounds(), true, 2.0f);
    File out (argv[2]);
    out.deleteFile();
    FileOutputStream stream (out);
    return PNGImageFormat().writeImageToStream (image, stream) ? 0 : 1;
}
