#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "Synth/SynthEngine.h"

class JulietAudioProcessor : public juce::AudioProcessor
{
public:
    JulietAudioProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                     { return true; }

    const juce::String getName() const override         { return JucePlugin_Name; }
    bool acceptsMidi() const override                   { return true; }
    bool producesMidi() const override                  { return false; }
    bool isMidiEffect() const override                  { return false; }
    double getTailLengthSeconds() const override        { return 10.0; }

    int getNumPrograms() override                       { return 1; }
    int getCurrentProgram() override                    { return 0; }
    void setCurrentProgram (int) override               {}
    const juce::String getProgramName (int) override    { return "Init"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getState() noexcept    { return state; }
    juce::MidiKeyboardState& getKeyboardState() noexcept       { return keyboardState; }
    const juliet::Wavetable& getWavetable() const noexcept     { return engine.getWavetable(); }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    juliet::SynthParams readParameters() const noexcept;

    juce::AudioProcessorValueTreeState state;
    juce::MidiKeyboardState keyboardState;
    juliet::SynthEngine engine;
    juce::SmoothedValue<float> masterGain;

    struct OscPointers
    {
        std::atomic<float>* position = nullptr;
        std::atomic<float>* octave = nullptr;
        std::atomic<float>* semitone = nullptr;
        std::atomic<float>* level = nullptr;
    };

    OscPointers osc1, osc2;
    std::atomic<float>* attack = nullptr;
    std::atomic<float>* decay = nullptr;
    std::atomic<float>* sustain = nullptr;
    std::atomic<float>* release = nullptr;
    std::atomic<float>* gainDb = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (JulietAudioProcessor)
};
