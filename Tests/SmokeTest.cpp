#include "../Source/Synth/Factory.h"
#include "../Source/Synth/SynthEngine.h"
#include "../Source/Synth/VitalImport.h"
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
            juliet::applyTempo (values, 120.0);
            juliet::Arpeggiator arp;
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
                arp.process (midi, 512, values, sampleRate, 120.0, -1.0);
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

    // Arpegiador: una nota mantenida a 1/16 y 120 BPM son 8 pulsos por segundo.
    {
        auto values = juliet::defaultValues();
        values[juliet::arp_mode] = 1.0f;
        juliet::Arpeggiator arp;
        juce::MidiBuffer midi;
        midi.addEvent (juce::MidiMessage::noteOn (1, 60, 0.8f), 0);
        arp.process (midi, 48000, values, 48000.0, 120.0, -1.0);
        int notes = 0;

        for (const auto m : midi)
            notes += m.getMessage().isNoteOn() ? 1 : 0;

        if (notes != 8)
        {
            std::printf ("FALLO arpegiador: %d notas\n", notes);
            ++failures;
        }
    }

    // Importación de Vital con un preset mínimo.
    {
        juliet::ParamValues values;
        juliet::Wavetable::Frames frames[2];
        juce::StringArray notes;
        const bool ok = juliet::importVital (R"({"settings":{"osc_1_transpose":-12,"filter_1_on":1,"filter_1_cutoff":69,
            "modulations":[{"source":"lfo_1","destination":"filter_1_cutoff"}],"modulation_1_amount":0.3}})",
                                             values, frames, notes);

        if (! ok || std::abs (values[juliet::filt_cutoff] - 440.0f) > 1.0f
             || (int) values[juliet::osc1_oct] != -1 || (int) values[juliet::m1_src] != 2)
        {
            std::printf ("FALLO importando Vital\n");
            ++failures;
        }
    }

    // Archivos rotos o raros: se rechazan o se cargan, pero nunca fallan.
    for (const char* text : { "", "no es json", "[1,2]", R"({"settings":5})", R"({"settings":{"wavetables":7,"modulations":[1,null]}})",
                              R"({"settings":{"wavetables":[{"groups":[{"components":[{"keyframes":[{"wave_data":"xx"}]}]}]}]}})",
                              R"({"settings":{"osc_1_transpose":1e99,"lfo_1_sync":1e99,"env_1_attack":-1e99}})" })
    {
        juliet::ParamValues values;
        juliet::Wavetable::Frames frames[2];
        juce::StringArray notes;
        juliet::importVital (text, values, frames, notes);
    }

    std::printf ("Fallos: %d\n", failures);
    return failures == 0 ? 0 : 1;
}
