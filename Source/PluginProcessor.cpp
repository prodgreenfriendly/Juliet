#include "PluginProcessor.h"
#include "PluginEditor.h"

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
                                          .findChildFiles (juce::File::findFiles, false, "*.juliet"))
        names.addIfNotAlreadyThere (file.getFileNameWithoutExtension());

    return names;
}

void JulietAudioProcessor::loadPreset (const juce::String& category, const juce::String& name)
{
    const auto file = presetFolder().getChildFile (category).getChildFile (name + ".juliet");

    if (file.existsAsFile())
    {
        loadPresetFile (file);
        return;
    }

    for (const auto& p : factoryPresets)
    {
        ParamValues values;

        if (category != p.category || name != p.name || ! parsePreset (p.settings, values))
            continue;

        for (size_t i = 0; i < values.size(); ++i)
            if (auto* param = state.getParameter (paramDefs[i].id))
                param->setValueNotifyingHost (param->convertTo0to1 (values[i]));

        state.state.setProperty ("category", category, nullptr);
        state.state.setProperty ("preset", name, nullptr);
        state.state.removeProperty (waveProperty[0], nullptr);
        state.state.removeProperty (waveProperty[1], nullptr);
        restoreFrames();
        sendChangeMessage();
        return;
    }
}

bool JulietAudioProcessor::loadPresetFile (const juce::File& file)
{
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
