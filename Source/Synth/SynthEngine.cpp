#include "SynthEngine.h"
#include "Voice.h"

namespace juliet
{
SynthEngine::SynthEngine()
{
    for (int i = 0; i < numVoices; ++i)
        synth.addVoice (new Voice (wavetable, params));

    synth.addSound (new Sound());
    synth.setNoteStealingEnabled (true);
}

void SynthEngine::prepare (double sampleRate)
{
    synth.allNotesOff (0, false);
    synth.setCurrentPlaybackSampleRate (sampleRate);
}

void SynthEngine::render (juce::AudioBuffer<float>& output, const juce::MidiBuffer& midi, int startSample, int numSamples)
{
    synth.renderNextBlock (output, midi, startSample, numSamples);
}
} // namespace juliet
