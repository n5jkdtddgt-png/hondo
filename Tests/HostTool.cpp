// Small VST3 host used to test the finished binary from the outside, the way a
// DAW does.
//
//   hondo_host check  <plugin.vst3>
//   hondo_host render <plugin.vst3> <in.wav> <out.wav> [param=value ...]

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <iostream>

#if JUCE_MAC
 #include <pthread.h>
#endif

using namespace juce;

#if JUCE_MAC
// Called by the system allocator for every malloc/free in the process, so it
// also sees what the plug-in binary does.
extern "C" { typedef void (malloc_logger_t) (uint32_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uint32_t); extern malloc_logger_t* malloc_logger; }
// Plain globals: thread_local storage allocates on first use and would recurse.
static pthread_t watchedThread;
static volatile bool watchHeap = false;
static volatile int heapOperations = 0;
static void heapWatcher (uint32_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uint32_t)
{
    if (watchHeap && pthread_equal (pthread_self(), watchedThread)) heapOperations = heapOperations + 1;
}
#endif

static int failures = 0;

static void check (bool ok, const String& what, const String& detail = {})
{
    if (! ok) ++failures;
    std::cout << (ok ? "  [ ok ] " : "  [FAIL] ") << what.paddedRight (' ', 62) << detail << std::endl;
}

static std::unique_ptr<AudioPluginInstance> load (const String& path, double sampleRate, int blockSize)
{
    VST3PluginFormat format;
    OwnedArray<PluginDescription> found;
    format.findAllTypesForFile (found, path);

    if (found.isEmpty())
        return {};

    String error;
    auto plugin = format.createInstanceFromDescription (*found[0], sampleRate, blockSize, error);
    if (plugin == nullptr) std::cerr << error << std::endl;
    return plugin;
}

static AudioProcessorParameter* parameter (AudioPluginInstance& p, const String& name)
{
    for (auto* param : p.getParameters())
        if (param->getName (64).equalsIgnoreCase (name))
            return param;
    return nullptr;
}

static bool set (AudioPluginInstance& p, const String& name, const String& value)
{
    auto* param = parameter (p, name);
    if (param == nullptr) return false;
    param->setValue (param->getValueForText (value));
    return true;
}

static bool setLayout (AudioPluginInstance& p, const AudioChannelSet& in, const AudioChannelSet& out)
{
    AudioProcessor::BusesLayout layout;
    layout.inputBuses.add (in);
    layout.outputBuses.add (out);
    return p.setBusesLayout (layout);
}

static void applyAssignments (AudioPluginInstance& p, const StringArray& args, int from)
{
    for (int i = from; i < args.size(); ++i)
        if (args[i].contains ("="))
            if (! set (p, args[i].upToFirstOccurrenceOf ("=", false, false).replace ("_", " "), args[i].fromFirstOccurrenceOf ("=", false, false)))
                std::cerr << "unknown parameter in " << args[i] << std::endl;
}

static AudioBuffer<float> readWav (const String& path, double& sampleRate)
{
    AudioFormatManager formats;
    formats.registerBasicFormats();
    const std::unique_ptr<AudioFormatReader> reader (formats.createReaderFor (File (path)));
    if (reader == nullptr) { std::cerr << "cannot read " << path << std::endl; std::exit (2); }
    AudioBuffer<float> buffer ((int) reader->numChannels, (int) reader->lengthInSamples);
    reader->read (&buffer, 0, buffer.getNumSamples(), 0, true, true);
    sampleRate = reader->sampleRate;
    return buffer;
}

static void process (AudioPluginInstance& p, AudioBuffer<float>& audio, int start, int length)
{
    MidiBuffer midi;
    AudioBuffer<float> view (audio.getArrayOfWritePointers(), audio.getNumChannels(), start, length);
    p.processBlock (view, midi);
}

//==============================================================================
static int runCheck (const String& path)
{
    std::cout << "VST3 binary, driven as a DAW would" << std::endl;
    auto plugin = load (path, 48000.0, 512);
    check (plugin != nullptr, "scans and instantiates");
    if (plugin == nullptr) return 1;

    const auto description = plugin->getPluginDescription();
    check (description.name == "Hondo", "name and category", description.name + " / " + description.category);

    for (auto* name : { "Frequency", "Intensity", "Original Bass", "Output", "Bypass" })
        check (parameter (*plugin, name) != nullptr && parameter (*plugin, name)->isAutomatable(), String ("exposes automatable parameter ") + name);

    const auto mono = AudioChannelSet::mono(), stereo = AudioChannelSet::stereo();
    for (double rate : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 })
    {
        plugin->releaseResources();
        const bool ok = setLayout (*plugin, stereo, stereo);
        plugin->prepareToPlay (rate, 512);
        check (ok && plugin->getLatencySamples() > 0, "stereo at " + String (rate), String (plugin->getLatencySamples()) + " samples latency");
    }

    // Real audio through the binary, mono and stereo
    for (const auto& layout : { mono, stereo })
    {
        plugin->releaseResources();
        const bool ok = setLayout (*plugin, layout, layout);
        plugin->prepareToPlay (48000.0, 512);
        set (*plugin, "Frequency", "80"); set (*plugin, "Intensity", "0"); set (*plugin, "Original Bass", "Out");
        AudioBuffer<float> audio (jmax (plugin->getTotalNumInputChannels(), plugin->getTotalNumOutputChannels()), 48000);
        for (int ch = 0; ch < audio.getNumChannels(); ++ch)
            for (int i = 0; i < audio.getNumSamples(); ++i)
                audio.setSample (ch, i, 0.25f * std::sin (MathConstants<float>::twoPi * 40.0f * (float) i / 48000.0f));
        for (int pos = 0; pos + 512 <= 48000; pos += 512) process (*plugin, audio, pos, 512);

        const auto level = [&] (double hz)
        {
            double re = 0, im = 0;
            for (int i = 0; i < 24000; ++i) { const double w = MathConstants<double>::twoPi * hz * i / 48000.0; const double x = audio.getSample (0, 20000 + i); re += x * std::cos (w); im += x * std::sin (w); }
            return Decibels::gainToDecibels (std::hypot (re, im) / 12000.0);
        };
        check (ok && level (40.0) < -34.0 && level (120.0) > -24.0, "40 Hz replaced by its harmonics, channels: " + String (layout.size()),
               "40 Hz " + String (level (40.0), 1) + ", 80 Hz " + String (level (80.0), 1) + ", 120 Hz " + String (level (120.0), 1) + " dBFS");
    }

    // State: save, change everything, restore
    set (*plugin, "Frequency", "63.5"); set (*plugin, "Intensity", "-7.3"); set (*plugin, "Output", "-5.5"); set (*plugin, "Original Bass", "Out");
    AudioBuffer<float> silence (2, 512); silence.clear(); process (*plugin, silence, 0, 512);
    MemoryBlock saved; plugin->getStateInformation (saved);
    auto second = load (path, 48000.0, 512);
    second->prepareToPlay (48000.0, 512);
    second->setStateInformation (saved.getData(), (int) saved.getSize());
    bool same = true; String values;
    for (auto* name : { "Frequency", "Intensity", "Original Bass", "Output" })
    {
        same = same && std::abs (parameter (*second, name)->getValue() - parameter (*plugin, name)->getValue()) < 1.0e-3f;
        values << parameter (*second, name)->getCurrentValueAsText() << "  ";
    }
    check (same, "a second instance recovers the saved state", values);
    second->setStateInformation ("garbage", 7);
    check (true, "survives a corrupt state");

    // Allocation and locking behaviour under automation, blocks of changing size
   #if JUCE_MAC
    {
        MidiBuffer midi;
        AudioBuffer<float> audio (2, 512);
        Random random (3);
        const auto pass = [&] (int blocks)
        {
            for (int i = 0; i < blocks; ++i)
            {
                for (int ch = 0; ch < 2; ++ch)
                    for (int s = 0; s < 512; ++s) audio.setSample (ch, s, random.nextFloat() - 0.5f);
                AudioBuffer<float> view (audio.getArrayOfWritePointers(), 2, 0, 1 + random.nextInt (512));
                watchHeap = true;
                plugin->processBlock (view, midi);
                watchHeap = false;
            }
        };
        pass (50); // lets the host wrapper settle
        watchedThread = pthread_self();
        malloc_logger = heapWatcher;
        heapOperations = 0;
        pass (2000);
        const int counted = heapOperations;
        watchHeap = true;
        void* volatile probe = std::malloc (64); // proves that the watcher works
        std::free (probe);
        watchHeap = false;
        const bool watcherWorks = heapOperations > counted;
        malloc_logger = nullptr;
        check (watcherWorks && counted == 0, "no heap traffic on the audio thread in 2000 blocks", String (counted) + " operations");
    }
   #endif

    // CPU
    {
        AudioBuffer<float> audio (2, 128);
        Random random (5);
        for (int ch = 0; ch < 2; ++ch) for (int s = 0; s < 128; ++s) audio.setSample (ch, s, random.nextFloat() - 0.5f);
        MidiBuffer midi;
        double worst = 0.0;
        const int blocks = 48000 * 20 / 128;
        const auto start = Time::getMillisecondCounterHiRes();
        for (int i = 0; i < blocks; ++i)
        {
            const auto t = Time::getMillisecondCounterHiRes();
            plugin->processBlock (audio, midi);
            worst = jmax (worst, Time::getMillisecondCounterHiRes() - t);
        }
        const double load100 = (Time::getMillisecondCounterHiRes() - start) / 200.0; // 20 s of audio
        check (load100 < 1.0, "CPU, stereo 48 kHz, 128-sample blocks", String (load100, 3) + " % of one core, worst block " + String (worst * 1000.0, 1) + " us of 2667");
    }

    // Editor: open and close repeatedly
    bool opened = true;
    for (int i = 0; i < 20; ++i)
    {
        std::unique_ptr<AudioProcessorEditor> editor (plugin->createEditorAndMakeActive());
        opened = opened && editor != nullptr && editor->getWidth() > 100;
        editor.reset();
    }
    check (opened, "window opens and closes 20 times");

    plugin->releaseResources();
    second.reset(); plugin.reset();
    std::cout << failures << " failures" << std::endl;
    return failures == 0 ? 0 : 1;
}

static int runRender (const StringArray& args)
{
    double rate = 0.0;
    auto audio = readWav (args[2], rate);
    auto plugin = load (args[1], rate, 512);
    if (plugin == nullptr) return 1;
    const auto set = audio.getNumChannels() == 1 ? AudioChannelSet::mono() : AudioChannelSet::stereo();
    setLayout (*plugin, set, set);
    applyAssignments (*plugin, args, 4);
    plugin->prepareToPlay (rate, 512);
    const int latency = plugin->getLatencySamples(), length = audio.getNumSamples();
    audio.setSize (audio.getNumChannels(), length + latency, true, true);
    for (int pos = 0; pos < audio.getNumSamples(); pos += 512) process (*plugin, audio, pos, jmin (512, audio.getNumSamples() - pos));

    const File out (args[3]);
    out.deleteFile();
    std::unique_ptr<OutputStream> stream (out.createOutputStream());
    WavAudioFormat wav;
    const auto writer = wav.createWriterFor (stream, AudioFormatWriterOptions{}.withSampleRate (rate).withNumChannels (audio.getNumChannels()).withBitsPerSample (32)
                                                         .withSampleFormat (AudioFormatWriterOptions::SampleFormat::floatingPoint));
    if (writer == nullptr) return 1;
    writer->writeFromAudioSampleBuffer (audio, latency, length); // latency compensated
    return 0;
}

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui;
    StringArray args;
    for (int i = 1; i < argc; ++i) args.add (String::fromUTF8 (argv[i]));

    if (args.size() >= 2 && args[0] == "check")  return runCheck (args[1]);
    if (args.size() >= 4 && args[0] == "render") return runRender (args);

    std::cerr << "usage: hondo_host check <vst3> | render <vst3> <in.wav> <out.wav> [Intensity=-6 Original_Bass=Out ...]" << std::endl;
    return 2;
}
