#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Synth/Factory.h"
#include "Synth/SynthEngine.h"
#include "Synth/Timing.h"

/** Envía un cambio (ChangeBroadcaster) cuando se carga un preset o un estado. */
class JulietAudioProcessor : public juce::AudioProcessor,
                             public juce::ChangeBroadcaster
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

    juce::AudioProcessorValueTreeState& getState() noexcept { return state; }
    juce::MidiKeyboardState& getKeyboardState() noexcept    { return keyboardState; }

    // Presets (solo desde el hilo de mensajes).
    static juce::File presetFolder();
    juce::StringArray presetNames (const juce::String& category) const;
    void loadPreset (const juce::String& category, const juce::String& name);
    bool loadPresetFile (const juce::File& file);
    bool savePresetFile (const juce::File& file);
    juce::String currentCategory() const { return state.state.getProperty ("category", "Keyboards"); }
    juce::String currentPreset() const   { return state.state.getProperty ("preset", "Init"); }

    /** Importa una wavetable .wav (formato de Serum: ciclos de 2048 muestras). */
    bool importWavetable (int osc, const juce::File& file);
    /** Avisos de la última importación; vacío si no hay. */
    juce::String takeImportNotes() { auto n = importNotes; importNotes.clear(); return n; }

    // Wavetables editables (osc 0 = A, 1 = B).
    juliet::Wavetable::Frames getFrames (int osc) const;
    void setFrames (int osc, const juliet::Wavetable::Frames& frames);

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void applyState (const juce::ValueTree& tree);
    void restoreFrames();
    void setValues (const juliet::ParamValues& values);
    bool loadVital (const juce::File& file);

    juliet::Arpeggiator arp;
    double currentRate = 44100.0;
    juce::String importNotes;

    juce::AudioProcessorValueTreeState state;
    juce::MidiKeyboardState keyboardState;
    juliet::SynthEngine engine;
    juliet::Wavetable::Frames waves[2];
    juce::CriticalSection waveLock;
    std::array<std::atomic<float>*, juliet::numParams> raw {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (JulietAudioProcessor)
};
