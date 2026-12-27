#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

namespace juliet
{
struct OscParams
{
    float position = 0.0f; // morph 0..1
    int octave = 0;
    int semitone = 0;
    float level = 0.0f;    // 0..1
};

/** Valores que el processor entrega al motor una vez por bloque. */
struct SynthParams
{
    OscParams osc1 { 0.66f, 0, 0, 0.8f };
    OscParams osc2;
    juce::ADSR::Parameters ampEnv { 0.005f, 0.3f, 0.8f, 0.25f };
};
} // namespace juliet
