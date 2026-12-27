#include "PluginProcessor.h"
#include "PluginEditor.h"

JulietAudioProcessor::JulietAudioProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "JulietState", createLayout())
{
    auto raw = [this] (const juce::String& id) { return state.getRawParameterValue (id); };

    osc1 = { raw ("osc1_pos"), raw ("osc1_oct"), raw ("osc1_semi"), raw ("osc1_level") };
    osc2 = { raw ("osc2_pos"), raw ("osc2_oct"), raw ("osc2_semi"), raw ("osc2_level") };
    attack = raw ("amp_attack");
    decay = raw ("amp_decay");
    sustain = raw ("amp_sustain");
    release = raw ("amp_release");
    gainDb = raw ("master_gain");
}

juce::AudioProcessorValueTreeState::ParameterLayout JulietAudioProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    const juliet::SynthParams defaults;

    auto addFloat = [&layout] (const juce::String& id, const juce::String& name,
                               juce::NormalisableRange<float> range, float value)
    {
        layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name, range, value));
    };

    auto addInt = [&layout] (const juce::String& id, const juce::String& name, int min, int max, int value)
    {
        layout.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { id, 1 }, name, min, max, value));
    };

    auto addOsc = [&] (const juce::String& prefix, const juce::String& label, const juliet::OscParams& d)
    {
        addFloat (prefix + "_pos", label + " Morph", { 0.0f, 1.0f }, d.position);
        addInt (prefix + "_oct", label + " Octave", -3, 3, d.octave);
        addInt (prefix + "_semi", label + " Semitone", -12, 12, d.semitone);
        addFloat (prefix + "_level", label + " Level", { 0.0f, 1.0f }, d.level);
    };

    addOsc ("osc1", "Osc A", defaults.osc1);
    addOsc ("osc2", "Osc B", defaults.osc2);

    const juce::NormalisableRange<float> timeRange { 0.001f, 10.0f, 0.0f, 0.3f };
    addFloat ("amp_attack", "Attack", timeRange, defaults.ampEnv.attack);
    addFloat ("amp_decay", "Decay", timeRange, defaults.ampEnv.decay);
    addFloat ("amp_sustain", "Sustain", { 0.0f, 1.0f }, defaults.ampEnv.sustain);
    addFloat ("amp_release", "Release", timeRange, defaults.ampEnv.release);
    addFloat ("master_gain", "Master (dB)", { -48.0f, 6.0f, 0.1f }, -6.0f);

    return layout;
}

juliet::SynthParams JulietAudioProcessor::readParameters() const noexcept
{
    auto readOsc = [] (const OscPointers& p)
    {
        return juliet::OscParams { p.position->load(),
                                   juce::roundToInt (p.octave->load()),
                                   juce::roundToInt (p.semitone->load()),
                                   p.level->load() };
    };

    juliet::SynthParams params;
    params.osc1 = readOsc (osc1);
    params.osc2 = readOsc (osc2);
    params.ampEnv = { attack->load(), decay->load(), sustain->load(), release->load() };
    return params;
}

void JulietAudioProcessor::prepareToPlay (double sampleRate, int)
{
    engine.setParameters (readParameters());
    engine.prepare (sampleRate);
    keyboardState.reset();

    masterGain.reset (sampleRate, 0.02);
    masterGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (gainDb->load()));
}

bool JulietAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto output = layouts.getMainOutputChannelSet();
    return output == juce::AudioChannelSet::mono() || output == juce::AudioChannelSet::stereo();
}

void JulietAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();

    const int numSamples = buffer.getNumSamples();
    keyboardState.processNextMidiBuffer (midi, 0, numSamples, true);

    engine.setParameters (readParameters());
    engine.render (buffer, midi, 0, numSamples);

    masterGain.setTargetValue (juce::Decibels::decibelsToGain (gainDb->load()));
    masterGain.applyGain (buffer, numSamples);
}

juce::AudioProcessorEditor* JulietAudioProcessor::createEditor()
{
    return new JulietAudioProcessorEditor (*this);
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
            state.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new JulietAudioProcessor();
}
