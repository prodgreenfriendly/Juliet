#pragma once
#include "Parameters.h"

namespace juliet
{
struct FactoryPreset { const char* category; const char* name; const char* settings; };

inline const juce::StringArray categories { "Keyboards", "Bells", "Synths", "Synth Pads", "Plucks", "Bass",
                                            "Bass Pad", "FX", "Hits", "Leads", "Arps", "Textures" };

inline const std::vector<FactoryPreset> factoryPresets {
    { "Keyboards", "Velvet EP", "osc1_pos=0;osc2_level=0;osc2_oct=1;fm_amount=0.22;amp_decay=2.5;amp_sustain=0.2;amp_release=0.4;noise_level=0.15;noise_decay=0.03;m1_src=4;m1_dst=7;m1_amt=0.2;chorus_mix=0.4;reverb_mix=0.2" },
    { "Keyboards", "Soft Organ", "osc1_pos=0;osc2_pos=0;osc2_level=0.4;osc2_oct=1;sub_level=0.4;amp_sustain=1;amp_release=0.1;chorus_mix=0.7;reverb_mix=0.25" },
    { "Bells", "Glass Bell", "osc1_pos=0;osc2_oct=1;osc2_semi=7;fm_amount=0.45;amp_decay=3;amp_sustain=0;amp_release=2.5;mod_decay=1.2;m1_src=1;m1_dst=7;m1_amt=0.2;delay_mix=0.2;reverb_mix=0.4" },
    { "Synths", "Juliet Saw", "osc1_uni=5;osc1_detune=0.3;osc2_level=0.4;osc2_pos=1;osc2_oct=-1;filt_cutoff=5000;mod_decay=0.6;m1_src=1;m1_dst=1;m1_amt=0.2;chorus_mix=0.3;reverb_mix=0.15" },
    { "Synth Pads", "Silk Pad", "osc1_uni=7;osc1_detune=0.35;osc2_pos=0.33;osc2_level=0.5;osc2_oct=1;osc2_uni=3;amp_attack=1.2;amp_release=2.5;filt_cutoff=2200;m1_src=3;m1_dst=1;m1_amt=0.12;chorus_mix=0.6;reverb_mix=0.5;reverb_size=0.85" },
    { "Plucks", "Coral Pluck", "osc1_pos=0.66;osc1_uni=3;amp_decay=0.35;amp_sustain=0;amp_release=0.3;filt_cutoff=400;filt_res=0.25;mod_decay=0.22;m1_src=1;m1_dst=1;m1_amt=0.6;delay_mix=0.3;reverb_mix=0.2" },
    { "Bass", "Deep Sub", "osc1_pos=1;osc1_oct=-1;osc1_level=0.5;sub_level=0.9;filt_cutoff=350;filt_drive=0.35;mod_decay=0.25;m1_src=1;m1_dst=1;m1_amt=0.3;amp_release=0.1" },
    { "Bass Pad", "Low Tide", "osc1_oct=-1;osc1_uni=5;osc1_detune=0.2;sub_level=0.6;amp_attack=0.8;amp_release=1.8;filt_cutoff=600;m1_src=3;m1_dst=1;m1_amt=0.15;chorus_mix=0.4;reverb_mix=0.3" },
    { "FX", "Riser", "noise_level=0.5;osc1_uni=7;osc1_detune=0.6;amp_attack=3;mod_attack=4;mod_sustain=1;filt_type=2;filt_cutoff=300;filt_res=0.5;m1_src=1;m1_dst=2;m1_amt=0.5;m2_src=1;m2_dst=1;m2_amt=0.6;delay_mix=0.3;reverb_mix=0.4" },
    { "Hits", "Stab Hit", "osc1_uni=7;osc1_detune=0.4;osc2_level=0.6;osc2_semi=7;noise_level=0.6;noise_decay=0.12;amp_decay=0.5;amp_sustain=0;amp_release=0.5;filt_cutoff=6000;dist_amount=0.25;reverb_mix=0.35;reverb_size=0.8" },
    { "Leads", "Neon Lead", "osc1_pos=1;osc1_uni=3;osc2_level=0.5;osc2_pos=0.66;osc2_oct=1;filt_cutoff=4000;filt_drive=0.3;m1_src=5;m1_dst=1;m1_amt=0.3;m2_src=2;m2_dst=2;m2_amt=0.012;lfo1_rate=5.5;delay_mix=0.25;reverb_mix=0.15" },
    { "Arps", "Gate Pulse", "osc1_pos=1;osc1_uni=3;lfo1_rate=8;lfo1_shape=3;m1_src=2;m1_dst=5;m1_amt=1;filt_cutoff=3000;delay_mix=0.3;reverb_mix=0.2;master_gain=-9" },
    { "Textures", "Drift", "osc1_pos=0.3;osc1_uni=5;osc2_level=0.4;osc2_semi=7;osc2_pos=0.8;noise_level=0.08;amp_attack=2;amp_release=4;filt_type=2;filt_cutoff=1200;lfo1_rate=0.15;m1_src=2;m1_dst=3;m1_amt=0.5;m2_src=3;m2_dst=1;m2_amt=0.25;delay_mix=0.35;delay_fb=0.6;reverb_mix=0.6;reverb_size=0.9" },
};

/** Convierte "id=valor;..." en el juego completo de parámetros. Devuelve false si hay un id desconocido. */
inline bool parsePreset (const juce::String& settings, ParamValues& values)
{
    values = defaultValues();

    for (const auto& pair : juce::StringArray::fromTokens (settings, ";", ""))
    {
        const auto id = pair.upToFirstOccurrenceOf ("=", false, false);
        int index = 0;

        while (index < numParams && id != paramDefs[(size_t) index].id)
            ++index;

        if (index == numParams)
            return false;

        values[(size_t) index] = pair.fromFirstOccurrenceOf ("=", false, false).getFloatValue();
    }

    return true;
}
} // namespace juliet
