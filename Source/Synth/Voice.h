#pragma once

#include "Parameters.h"
#include "Sound.h"
#include "Wavetable.h"

namespace juliet
{
class Voice : public juce::SynthesiserVoice
{
public:
    Voice (const Wavetable& wavetable, const SynthParams& params);

    bool canPlaySound (juce::SynthesiserSound* sound) override;
    void startNote (int midiNoteNumber, float velocity, juce::SynthesiserSound*, int pitchWheelPosition) override;
    void stopNote (float velocity, bool allowTailOff) override;
    void pitchWheelMoved (int newValue) override;
    void controllerMoved (int, int) override {}
    void renderNextBlock (juce::AudioBuffer<float>& output, int startSample, int numSamples) override;

    using juce::SynthesiserVoice::renderNextBlock;

private:
    struct Oscillator
    {
        double phase = 0.0;
        float position = 0.0f; // últimos valores usados, para rampas sin clics
        float level = 0.0f;
    };

    double phaseDeltaFor (const OscParams& osc) const noexcept;
    static double wheelToSemitones (int wheel) noexcept { return (wheel - 8192) / 8192.0 * 2.0; }

    const Wavetable& table;
    const SynthParams& shared;

    Oscillator osc1, osc2;
    juce::ADSR ampEnv;
    float velocityGain = 0.0f;
    double bendSemitones = 0.0;
};
} // namespace juliet
