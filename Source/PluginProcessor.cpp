#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Synth/VitalImport.h"

using namespace juliet;

namespace
{
const char* const waveProperty[] = { "waveA", "waveB" };
}

JulietAudioProcessor::JulietAudioProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "JulietState", createLayout())
{
    for (int i = 0; i < numParams; ++i)
        raw[(size_t) i] = state.getRawParameterValue (paramDefs[(size_t) i].id);

    waves[0] = waves[1] = Wavetable::defaultFrames();
}

juce::AudioProcessorValueTreeState::ParameterLayout JulietAudioProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    for (const auto& d : paramDefs)
    {
        const juce::ParameterID id { d.id, 1 };
        const juce::String choices (d.choices);

        if (choices == "int")
            layout.add (std::make_unique<juce::AudioParameterInt> (id, d.name, (int) d.min, (int) d.max, (int) d.def));
        else if (choices.isNotEmpty())
            layout.add (std::make_unique<juce::AudioParameterChoice> (id, d.name,
                            juce::StringArray::fromTokens (choices, "|", ""), (int) d.def));
        else
        {
            juce::NormalisableRange<float> range (d.min, d.max);

            if (d.mid > 0.0f)
                range.setSkewForCentre (d.mid);

            layout.add (std::make_unique<juce::AudioParameterFloat> (id, d.name, range, d.def));
        }
    }

    return layout;
}

void JulietAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, samplesPerBlock);
    keyboardState.reset();
    arp.reset();
    currentRate = sampleRate;
}

bool JulietAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void JulietAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();

    if (buffer.getNumChannels() < 2)
        return;

    keyboardState.processNextMidiBuffer (midi, 0, buffer.getNumSamples(), true);

    ParamValues values;
    for (size_t i = 0; i < values.size(); ++i)
        values[i] = raw[i]->load();

    double bpm = 120.0, ppq = -1.0;

    if (auto* head = getPlayHead())
        if (const auto info = head->getPosition())
        {
            bpm = juce::jlimit (20.0, 999.0, info->getBpm().orFallback (120.0));

            if (info->getIsPlaying())
                ppq = info->getPpqPosition().orFallback (-1.0);
        }

    applyTempo (values, bpm);
    arp.process (midi, buffer.getNumSamples(), values, currentRate, bpm, ppq);
    engine.setParameters (values);
    engine.render (buffer, midi);
}

juce::AudioProcessorEditor* JulietAudioProcessor::createEditor()
{
    return new JulietAudioProcessorEditor (*this);
}

juce::File JulietAudioProcessor::presetFolder()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Juliet/Presets");
}

juce::StringArray JulietAudioProcessor::presetNames (const juce::String& category) const
{
    juce::StringArray names;

    for (const auto& p : factoryPresets)
        if (category == p.category)
            names.add (p.name);

    for (const auto& file : presetFolder().getChildFile (category)
                                          .findChildFiles (juce::File::findFiles, false, "*.juliet;*.vital"))
        names.addIfNotAlreadyThere (file.getFileNameWithoutExtension());

    return names;
}

void JulietAudioProcessor::loadPreset (const juce::String& category, const juce::String& name)
{
    for (const auto* extension : { ".juliet", ".vital" })
    {
        const auto file = presetFolder().getChildFile (category).getChildFile (name + extension);

        if (file.existsAsFile())
        {
            if (loadPresetFile (file))
            {
                state.state.setProperty ("category", category, nullptr);
                sendChangeMessage();
            }

            return;
        }
    }

    for (const auto& p : factoryPresets)
    {
        ParamValues values;

        if (category != p.category || name != p.name || ! parsePreset (p.settings, values))
            continue;

        setValues (values);

        state.state.setProperty ("category", category, nullptr);
        state.state.setProperty ("preset", name, nullptr);
        state.state.removeProperty (waveProperty[0], nullptr);
        state.state.removeProperty (waveProperty[1], nullptr);
        restoreFrames();
        sendChangeMessage();
        return;
    }
}

void JulietAudioProcessor::setValues (const ParamValues& values)
{
    for (size_t i = 0; i < values.size(); ++i)
        if (auto* param = state.getParameter (paramDefs[i].id))
            param->setValueNotifyingHost (param->convertTo0to1 (values[i]));
}

bool JulietAudioProcessor::loadVital (const juce::File& file)
{
    ParamValues values;
    Wavetable::Frames frames[2];
    juce::StringArray notes;

    if (file.getSize() > 64 * 1024 * 1024 || ! importVital (file.loadFileAsString(), values, frames, notes))
        return false;

    setValues (values);
    state.state.setProperty ("preset", file.getFileNameWithoutExtension(), nullptr);
    setFrames (0, frames[0]);
    setFrames (1, frames[1]);
    importNotes = "Preset de Vital convertido: no sonará igual que en Vital.\n" + notes.joinIntoString ("\n");
    sendChangeMessage();
    return true;
}

bool JulietAudioProcessor::importWavetable (int osc, const juce::File& file)
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    const std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));

    if (reader == nullptr || reader->lengthInSamples < 16)
        return false;

    const int length = (int) juce::jmin ((juce::int64) 256 * 2048, reader->lengthInSamples);
    juce::AudioBuffer<float> audio (1, length);

    if (! reader->read (&audio, 0, length, 0, true, false))
        return false;

    const int cycle = length >= 2048 ? 2048 : length;
    const int count = length / cycle;
    Wavetable::Frames frames;

    for (int f = 0; f < Wavetable::numFrames; ++f)
    {
        const int start = juce::roundToInt (f * (count - 1) / 3.0) * cycle;

        for (int s = 0; s < Wavetable::numPoints; ++s)
        {
            const float x = audio.getSample (0, start + s * cycle / Wavetable::numPoints);
            frames[(size_t) f][(size_t) s] = std::isfinite (x) ? juce::jlimit (-1.0f, 1.0f, x) : 0.0f;
        }
    }

    setFrames (osc, frames);
    sendChangeMessage();
    return true;
}

bool JulietAudioProcessor::loadPresetFile (const juce::File& file)
{
    if (file.hasFileExtension ("vital"))
        return loadVital (file);

    const auto xml = juce::parseXML (file);

    if (xml == nullptr || ! xml->hasTagName (state.state.getType()))
        return false;

    auto tree = juce::ValueTree::fromXml (*xml);
    tree.setProperty ("preset", file.getFileNameWithoutExtension(), nullptr);
    applyState (tree);
    return true;
}

bool JulietAudioProcessor::savePresetFile (const juce::File& file)
{
    const auto folder = file.getParentDirectory();

    if (categories.contains (folder.getFileName()))
        state.state.setProperty ("category", folder.getFileName(), nullptr);

    state.state.setProperty ("preset", file.getFileNameWithoutExtension(), nullptr);
    const auto xml = state.copyState().createXml();
    const bool ok = folder.createDirectory().wasOk() && xml != nullptr && xml->writeTo (file);
    sendChangeMessage();
    return ok;
}

Wavetable::Frames JulietAudioProcessor::getFrames (int osc) const
{
    const juce::ScopedLock lock (waveLock);
    return waves[osc];
}

void JulietAudioProcessor::setFrames (int osc, const Wavetable::Frames& frames)
{
    const juce::ScopedLock lock (waveLock);
    waves[osc] = frames;
    engine.setFrames (osc, frames);
    state.state.setProperty (waveProperty[osc],
                             juce::MemoryBlock (frames.data(), sizeof (frames)).toBase64Encoding(), nullptr);
}

void JulietAudioProcessor::restoreFrames()
{
    const juce::ScopedLock lock (waveLock);

    for (int osc = 0; osc < 2; ++osc)
    {
        auto frames = Wavetable::defaultFrames();
        juce::MemoryBlock block;

        if (block.fromBase64Encoding (state.state.getProperty (waveProperty[osc]).toString())
             && block.getSize() == sizeof (frames))
        {
            block.copyTo (frames.data(), 0, sizeof (frames));

            for (auto& frame : frames)
                for (auto& s : frame)
                    s = std::isfinite (s) ? juce::jlimit (-1.0f, 1.0f, s) : 0.0f;
        }

        waves[osc] = frames;
        engine.setFrames (osc, frames);
    }
}

void JulietAudioProcessor::applyState (const juce::ValueTree& tree)
{
    state.replaceState (tree);
    restoreFrames();
    sendChangeMessage();
}

void JulietAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = state.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void JulietAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            applyState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new JulietAudioProcessor();
}
