#pragma once
#include "Parameters.h"
#include "Wavetable.h"

namespace juliet
{
/** Motor polifónico de 16 voces más la cadena de efectos. */
class SynthEngine
{
public:
    static constexpr int numVoices = 16;

    SynthEngine();
    void prepare (double sampleRate, int blockSize);
    void setParameters (const ParamValues& v) noexcept { values = v; }
    /** El buffer debe ser estéreo. */
    void render (juce::AudioBuffer<float>& output, juce::MidiBuffer& midi);
    /** Sustituye la wavetable del oscilador 0 o 1 sin parar el audio. */
    void setFrames (int osc, const Wavetable::Frames& frames);

private:
    void applyEffects (juce::AudioBuffer<float>&);

    ParamValues values = defaultValues();
    Wavetable tables[2], basic;
    juce::SpinLock tableLock;
    juce::Synthesiser synth;
    float modWheel = 0.0f;
    double rate = 44100.0;
    int maxBlock = 512;

    juce::dsp::Chorus<float> chorus;
    juce::dsp::DelayLine<float> delay { 1 << 19 };
    juce::Reverb reverb;
    juce::SmoothedValue<float> delaySamples;
};
} // namespace juliet
