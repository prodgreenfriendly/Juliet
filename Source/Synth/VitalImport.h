#pragma once
#include "Timing.h"
#include "Wavetable.h"

namespace juliet
{
/** Conversión APROXIMADA de un preset .vital (JSON). Vital tiene mucho más que Juliet:
    lo que no tiene equivalente se descarta y se anota en `notes`. */
inline bool importVital (const juce::String& text, ParamValues& v, Wavetable::Frames (&frames)[2], juce::StringArray& notes)
{
    const auto root = juce::JSON::parse (text);
    const auto settings = root.getProperty ("settings", {});

    if (! settings.isObject())
        return false;

    v = defaultValues();
    frames[0] = frames[1] = Wavetable::defaultFrames();

    auto get = [&settings] (const juce::String& id, double fallback)
    {
        const double x = (double) settings.getProperty (juce::Identifier (id), fallback);
        return std::isfinite (x) ? juce::jlimit (-100000.0, 100000.0, x) : fallback;
    };
    auto set = [&v] (int param, double value)
    {
        const auto& d = paramDefs[(size_t) param];
        v[(size_t) param] = juce::jlimit (d.min, d.max, (float) value);
    };
    auto division = [] (double beats)
    {
        int best = 0;
        for (int i = 1; i < numDivisions; ++i)
            if (std::abs (std::log (divisionBeats[i] / beats)) < std::abs (std::log (divisionBeats[best] / beats)))
                best = i;
        return best + 1;
    };
    // Índice de tempo de Vital: 1 = 32/1 ... 8 = 1/4 ... 12 = 1/64; sync 2 = puntillo, 3 = tresillo.
    auto vitalBeats = [] (int tempo, int sync)
    {
        return 128.0 / std::pow (2.0, juce::jlimit (1, 12, tempo) - 1) * (sync == 2 ? 1.5 : sync == 3 ? 2.0 / 3.0 : 1.0);
    };

    for (int i = 0; i < 2; ++i)
    {
        const juce::String p = "osc_" + juce::String (i + 1) + "_";
        const int base = i == 0 ? (int) osc1_pos : (int) osc2_pos;
        const double level = get (p + "level", 0.7071);
        const int semis = juce::roundToInt (get (p + "transpose", 0));
        const double detune = get (p + "unison_detune", 4.4721);

        set (base + 1, semis / 12);
        set (base + 2, semis % 12);
        set (base + 3, get (p + "on", i == 0 ? 1 : 0) > 0.5 ? level * level * 1.6 : 0.0);
        set (base + 4, get (p + "unison_voices", 1));
        set (base + 5, detune * detune / 25.0);
        set (base + 6, get (p + "pan", 0));

        // Wavetable: 4 frames repartidos entre el primer y el último keyframe.
        std::vector<std::pair<double, juce::MemoryBlock>> keys;
        const auto tables = settings.getProperty ("wavetables", {});

        const auto* all = tables.getArray();
        const auto table = all != nullptr && i < all->size() ? all->getReference (i) : juce::var();

        if (const auto* groups = table.getProperty ("groups", {}).getArray())
            if (! groups->isEmpty())
                if (const auto* parts = groups->getReference (0).getProperty ("components", {}).getArray())
                    if (! parts->isEmpty())
                        if (const auto* list = parts->getReference (0).getProperty ("keyframes", {}).getArray())
                            for (const auto& key : *list)
                            {
                                juce::MemoryOutputStream decoded;

                                if (juce::Base64::convertFromBase64 (decoded, key.getProperty ("wave_data", "").toString())
                                     && decoded.getDataSize() == 2048 * sizeof (float))
                                    keys.push_back ({ (double) key.getProperty ("position", 0), decoded.getMemoryBlock() });
                            }

        if (keys.empty())
        {
            if (v[(size_t) base + 3] > 0.0f)
                notes.addIfNotAlreadyThere ("Alguna wavetable no se puede convertir: se usa la de Juliet.");
            continue;
        }

        const double first = keys.front().first, span = keys.back().first - first;

        for (int f = 0; f < Wavetable::numFrames; ++f)
        {
            const int k = juce::roundToInt ((double) f * (double) (keys.size() - 1) / 3.0);
            const auto* data = static_cast<const float*> (keys[(size_t) k].second.getData());

            for (int s = 0; s < Wavetable::numPoints; ++s)
            {
                const float sample = data[s * 4];
                frames[i][(size_t) f][(size_t) s] = std::isfinite (sample) ? juce::jlimit (-1.0f, 1.0f, sample) : 0.0f;
            }
        }

        set (base, span > 0.0 ? (get (p + "wave_frame", 0) - first) / span : 0.0);
    }

    const char* const envelopes[] = { "env_1_", "env_2_" };

    for (int e = 0; e < 2; ++e)
    {
        const juce::String p (envelopes[e]);
        const int base = e == 0 ? (int) amp_attack : (int) mod_attack;
        auto seconds = [&] (const char* stage, double fallback) { return std::pow (get (p + stage, fallback), 4.0); };

        set (base, seconds ("attack", 0.1495));
        set (base + 1, seconds ("decay", 1.0));
        set (base + 2, get (p + "sustain", 1.0));
        set (base + 3, seconds ("release", 0.5476));
    }

    if (get ("filter_1_on", 0) > 0.5)
    {
        const double blend = get ("filter_1_blend", 0);
        set (filt_type, blend < 0.5 ? 0 : blend < 1.5 ? 2 : 1);
        set (filt_cutoff, 440.0 * std::pow (2.0, (get ("filter_1_cutoff", 60) - 69.0) / 12.0));
        set (filt_res, get ("filter_1_resonance", 0.5) * 0.8);
        set (filt_drive, get ("filter_1_drive", 0) / 20.0);
    }

    for (int l = 0; l < 2; ++l)
    {
        const juce::String p = "lfo_" + juce::String (l + 1) + "_";
        const int sync = (int) get (p + "sync", 1);
        set (l == 0 ? lfo1_rate : lfo2_rate, std::pow (2.0, get (p + "frequency", 1)));
        set (l == 0 ? lfo1_sync : lfo2_sync,
             sync >= 1 && sync <= 3 ? division (vitalBeats ((int) get (p + "tempo", 7), sync)) : 0);
    }

    notes.addIfNotAlreadyThere ("Las formas dibujadas de los LFO no se importan.");

    if (get ("sample_on", 0) > 0.5)
    {
        set (noise_level, std::pow (get ("sample_level", 0.7071), 2.0));
        notes.add ("El sampler se sustituye por ruido blanco.");
    }

    if (get ("osc_3_on", 0) > 0.5)
        notes.add ("Juliet tiene 2 osciladores: se omite el tercero.");

    if (get ("chorus_on", 0) > 0.5)
        set (chorus_mix, get ("chorus_dry_wet", 0.5));

    if (get ("distortion_on", 0) > 0.5)
        set (dist_amount, get ("distortion_drive", 0) / 30.0 * get ("distortion_mix", 1));

    if (get ("reverb_on", 0) > 0.5)
    {
        set (reverb_mix, get ("reverb_dry_wet", 0.25));
        set (reverb_size, get ("reverb_size", 0.5));
    }

    if (get ("delay_on", 0) > 0.5)
    {
        const int sync = (int) get ("delay_sync", 1);
        set (delay_mix, get ("delay_dry_wet", 0.33));
        set (delay_fb, std::abs (get ("delay_feedback", 0.5)));
        set (delay_time, 1.0 / std::pow (2.0, get ("delay_frequency", 2)));
        set (delay_sync, sync >= 1 ? division (vitalBeats ((int) get ("delay_tempo", 9), sync)) : 0);
    }

    const juce::StringArray sources { "env_2", "lfo_1", "lfo_2", "velocity", "mod_wheel" };
    const juce::StringArray targets { "filter_1_cutoff", "osc_1_transpose", "osc_1_wave_frame",
                                      "osc_2_wave_frame", "osc_1_level", "osc_1_pan" };
    int slot = 0, skipped = 0;

    if (const auto* mods = settings.getProperty ("modulations", {}).getArray())
        for (int i = 0; i < mods->size(); ++i)
        {
            const auto source = mods->getReference (i).getProperty ("source", "").toString();
            const auto target = mods->getReference (i).getProperty ("destination", "").toString();

            if (source.isEmpty() || target.isEmpty())
                continue;

            const int s = sources.indexOf (source), d = targets.indexOf (target);

            if (s < 0 || d < 0 || slot >= 4)
            {
                ++skipped;
                continue;
            }

            // El corte de Vital abarca 128 semitonos; el de Juliet, 96 con cantidad 1.
            const double scale = d == 0 ? 128.0 / 96.0 : d == 1 ? 4.0 : 1.0;
            set (m1_src + slot * 3, s + 1);
            set (m1_dst + slot * 3, d + 1);
            set (m1_amt + slot * 3, get ("modulation_" + juce::String (i + 1) + "_amount", 0) * scale);
            ++slot;
        }

    if (skipped > 0)
        notes.add ("Modulaciones sin equivalente: " + juce::String (skipped) + ".");

    return true;
}
} // namespace juliet
