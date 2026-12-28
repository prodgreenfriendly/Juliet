#pragma once
#include "Parameters.h"

namespace juliet
{
/** Duración en negras de cada opción de JULIET_DIVS. */
inline constexpr double divisionBeats[] = { 16, 8, 4, 2, 1, 1.5, 2.0 / 3, 0.5, 0.75, 1.0 / 3, 0.25, 1.0 / 6, 0.125 };
inline constexpr int numDivisions = 13;

/** Sustituye las velocidades libres del LFO y del delay por las del tempo. En *_sync, 0 es Off. */
inline void applyTempo (ParamValues& v, double bpm)
{
    auto beats = [&v] (int param) { return divisionBeats[juce::jlimit (0, numDivisions - 1, (int) v[(size_t) param] - 1)]; };

    if ((int) v[lfo1_sync] > 0) v[lfo1_rate] = (float) (bpm / 60.0 / beats (lfo1_sync));
    if ((int) v[lfo2_sync] > 0) v[lfo2_rate] = (float) (bpm / 60.0 / beats (lfo2_sync));

    if ((int) v[delay_sync] > 0)
    {
        double seconds = beats (delay_sync) * 60.0 / bpm;
        while (seconds > 1.5)
            seconds *= 0.5;
        v[delay_time] = (float) seconds;
    }
}

/** Arpegiador: convierte las notas mantenidas en una secuencia sincronizada con el tempo. */
class Arpeggiator
{
public:
    Arpeggiator() { out.ensureSize (8192); held.ensureStorageAllocated (128); }

    void reset() noexcept { held.clearQuick(); playing = -1; lastStep = -1; counter = 0; position = 0.0; active = false; }

    /** ppq < 0 significa que el host está parado: se usa un reloj propio. */
    void process (juce::MidiBuffer& midi, int numSamples, const ParamValues& v, double sampleRate, double bpm, double ppq)
    {
        const int mode = (int) v[arp_mode];

        if (mode == 0 && ! active)
            return;

        out.clear();

        if (mode == 0)
        {
            release (0);
            out.addEvents (midi, 0, numSamples, 0);
            reset();
            midi.swapWith (out);
            return;
        }

        if (! active)
        {
            out.addEvent (juce::MidiMessage::allNotesOff (1), 0);
            active = true;
        }

        const double step = divisionBeats[juce::jlimit (0, numDivisions - 1, (int) v[arp_rate])];
        const double perSample = bpm / 60.0 / sampleRate;
        auto event = midi.begin();

        for (int i = 0; i < numSamples; ++i)
        {
            for (; event != midi.end() && (*event).samplePosition <= i; ++event)
                handle ((*event).getMessage(), i);

            if (held.isEmpty())
            {
                release (i);
                lastStep = -1;
                counter = 0;
                position = 0.0;
                continue;
            }

            const double now = ppq >= 0.0 ? ppq + i * perSample : position;
            position += perSample;
            const auto index = (juce::int64) std::floor (now / step + 1.0e-9);

            if (index != lastStep)
            {
                release (i);
                lastStep = index;
                trigger (i, v, mode, index);
            }
            else if (now - (double) index * step >= step * v[arp_gate])
                release (i);
        }

        midi.swapWith (out);
    }

private:
    struct Note { int number; float velocity; bool operator== (const Note& o) const { return number == o.number; } };

    void handle (const juce::MidiMessage& m, int at)
    {
        if (m.isNoteOn())
        {
            held.removeFirstMatchingValue ({ m.getNoteNumber(), 0.0f });
            held.add ({ m.getNoteNumber(), m.getFloatVelocity() });
        }
        else if (m.isNoteOff())
            held.removeFirstMatchingValue ({ m.getNoteNumber(), 0.0f });
        else if (m.isAllNotesOff() || m.isAllSoundOff())
        {
            held.clearQuick();
            out.addEvent (m, at);
        }
        else if (! m.isSustainPedalOn())
            out.addEvent (m, at);
    }

    void release (int at)
    {
        if (playing >= 0)
            out.addEvent (juce::MidiMessage::noteOff (1, playing), at);

        playing = -1;
    }

    void trigger (int at, const ParamValues& v, int mode, juce::int64 index)
    {
        // Patrones de 16 pasos: recto, galope, a contratiempo y tresillo.
        static constexpr int patterns[] = { 0xffff, 0xdddd, 0xaaaa, 0x4949 };

        if (((patterns[juce::jlimit (0, 3, (int) v[arp_pattern])] >> (index % 16)) & 1) == 0)
            return;

        Note sorted[128];
        const int size = juce::jmin (128, held.size());
        std::copy (held.begin(), held.begin() + size, sorted);

        if (mode != 5) // 5 = en el orden tocado
            std::sort (sorted, sorted + size, [] (const Note& a, const Note& b) { return a.number < b.number; });

        const int total = size * juce::jlimit (1, 4, (int) v[arp_oct]);
        int pick = counter % total;

        if (mode == 2)
            pick = total - 1 - pick;
        else if (mode == 3 && total > 1)
        {
            const int cycle = counter % (2 * total - 2);
            pick = cycle < total ? cycle : 2 * total - 2 - cycle;
        }
        else if (mode == 4)
            pick = random.nextInt (total);

        ++counter;
        const auto note = sorted[pick % size];
        playing = juce::jlimit (0, 127, note.number + 12 * (pick / size));
        out.addEvent (juce::MidiMessage::noteOn (1, playing, note.velocity), at);
    }

    juce::Array<Note> held;
    juce::MidiBuffer out;
    juce::Random random;
    juce::int64 lastStep = -1;
    int playing = -1, counter = 0;
    double position = 0.0;
    bool active = false;
};
} // namespace juliet
