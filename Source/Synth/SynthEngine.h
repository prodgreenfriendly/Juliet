#pragma once

#include "Parameters.h"
#include "Wavetable.h"

namespace juliet
{
/** Motor polifónico: posee la wavetable, los parámetros compartidos y las voces. */
class SynthEngine
{
public:
    static constexpr int numVoices = 16;

    SynthEngine();

    void prepare (double sampleRate);
    void setParameters (const SynthParams& newParams) noexcept { params = newParams; }
    void render (juce::AudioBuffer<float>& output, const juce::MidiBuffer& midi, int startSample, int numSamples);

    const Wavetable& getWavetable() const noexcept { return wavetable; }

private:
    Wavetable wavetable;
    SynthParams params;
    juce::Synthesiser synth;
};
} // namespace juliet
