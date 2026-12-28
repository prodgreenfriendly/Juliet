#include "../Source/Synth/Factory.h"
#include "../Source/Synth/SynthEngine.h"
#include <cstdio>

int main()
{
    int failures = 0;
    juliet::SynthEngine engine;

    for (double sampleRate : { 44100.0, 96000.0 })
        for (const auto& preset : juliet::factoryPresets)
        {
            juliet::ParamValues values;
            const bool parsed = juliet::parsePreset (preset.settings, values);
            engine.setParameters (values);
            engine.prepare (sampleRate, 512);

            juce::AudioBuffer<float> buffer (2, 512);
            juce::MidiBuffer midi;

            for (int i = 0; i < 6; ++i)
                midi.addEvent (juce::MidiMessage::noteOn (1, 40 + i * 7, 0.9f), 0);

            float peak = 0.0f;
            bool finite = true;

            for (int block = 0; block < (int) (sampleRate * 4 / 512); ++block)
            {
                buffer.clear();
                engine.render (buffer, midi);
                midi.clear();

                for (int c = 0; c < 2; ++c)
                    for (int i = 0; i < 512; ++i)
                        finite = finite && std::isfinite (buffer.getSample (c, i));

                peak = juce::jmax (peak, buffer.getMagnitude (0, 512));
            }

            std::printf ("%-12s %6.0f Hz pico %.3f\n", preset.name, sampleRate, (double) peak);

            if (! parsed || ! finite || peak < 0.01f || peak > 1.5f)
            {
                std::printf ("  FALLO\n");
                ++failures;
            }
        }

    return failures == 0 ? 0 : 1;
}
