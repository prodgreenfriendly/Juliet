#include "../Source/Synth/SynthEngine.h"
#include <cstdio>

namespace
{
int failures = 0;

void expect (bool condition, const char* message, double sampleRate)
{
    if (! condition)
    {
        std::printf ("FALLO (%.0f Hz): %s\n", sampleRate, message);
        ++failures;
    }
}

bool allFinite (const juce::AudioBuffer<float>& buffer)
{
    for (int c = 0; c < buffer.getNumChannels(); ++c)
        for (int i = 0; i < buffer.getNumSamples(); ++i)
            if (! std::isfinite (buffer.getSample (c, i)))
                return false;

    return true;
}
} // namespace

int main()
{
    for (double sampleRate : { 44100.0, 48000.0, 96000.0 })
    {
        juliet::SynthEngine engine;
        juliet::SynthParams params;
        params.osc2 = { 1.0f, 1, 7, 0.5f };
        engine.setParameters (params);
        engine.prepare (sampleRate);

        juce::AudioBuffer<float> buffer (2, 512);
        juce::MidiBuffer midi;

        // Más notas que voces, para ejercitar el robo de voces y los extremos del teclado.
        for (int note = 0; note < juliet::SynthEngine::numVoices + 4; ++note)
            midi.addEvent (juce::MidiMessage::noteOn (1, note * 6, 0.8f), note);

        float peak = 0.0f;

        for (int block = 0; block < 100; ++block)
        {
            buffer.clear();
            engine.render (buffer, midi, 0, buffer.getNumSamples());
            midi.clear();
            expect (allFinite (buffer), "muestras no finitas", sampleRate);
            peak = juce::jmax (peak, buffer.getMagnitude (0, buffer.getNumSamples()));
        }

        expect (peak > 0.01f, "no suena", sampleRate);

        midi.addEvent (juce::MidiMessage::allNotesOff (1), 0);

        for (int block = 0; block < 300; ++block)
        {
            buffer.clear();
            engine.render (buffer, midi, 0, buffer.getNumSamples());
            midi.clear();
        }

        expect (buffer.getMagnitude (0, buffer.getNumSamples()) <= 0.0f, "no queda en silencio", sampleRate);
    }

    std::printf (failures == 0 ? "Motor OK\n" : "Motor con fallos\n");
    return failures == 0 ? 0 : 1;
}
