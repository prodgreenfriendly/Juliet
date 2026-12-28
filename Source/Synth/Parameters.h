#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>

// X(id, nombre, min, max, defecto, centro, opciones). centro 0 = lineal; opciones "" = número.
#define JULIET_OSC(X, p, n, lvl, pos) \
    X(p##_pos,    n " Morph",   0, 1, pos, 0, "") \
    X(p##_oct,    n " Octave", -3, 3, 0, 0, "int") \
    X(p##_semi,   n " Semi",  -12, 12, 0, 0, "int") \
    X(p##_level,  n " Level",   0, 1, lvl, 0, "") \
    X(p##_uni,    n " Unison",  1, 7, 1, 0, "int") \
    X(p##_detune, n " Detune",  0, 1, 0.2f, 0, "") \
    X(p##_pan,    n " Pan",    -1, 1, 0, 0, "")
#define JULIET_ENV(X, p, n, a, d, s, r) \
    X(p##_attack,  n " Attack",  0.001f, 10, a, 0.5f, "") \
    X(p##_decay,   n " Decay",   0.001f, 10, d, 0.8f, "") \
    X(p##_sustain, n " Sustain", 0, 1, s, 0, "") \
    X(p##_release, n " Release", 0.001f, 10, r, 0.8f, "")
#define JULIET_SOURCES "Off|Env 2|LFO 1|LFO 2|Velocity|Mod Wheel"
#define JULIET_DESTS "Off|Cutoff|Pitch|Morph A|Morph B|Volume|Pan|FM"
#define JULIET_MOD(X, p, n) \
    X(p##_src, n " Source", 0, 5, 0, 0, JULIET_SOURCES) \
    X(p##_dst, n " Target", 0, 7, 0, 0, JULIET_DESTS) \
    X(p##_amt, n " Amount", -1, 1, 0, 0, "")

#define JULIET_DIVS "4/1|2/1|1/1|1/2|1/4|1/4 D|1/4 T|1/8|1/8 D|1/8 T|1/16|1/16 T|1/32"
#define JULIET_SYNC "Off|" JULIET_DIVS

#define JULIET_PARAMS(X) \
    JULIET_OSC(X, osc1, "A", 0.8f, 0.66f) JULIET_OSC(X, osc2, "B", 0.0f, 0.0f) \
    X(sub_wave, "Sub Wave", 0, 2, 0, 0, "Sine|Triangle|Square") \
    X(sub_level, "Sub Level", 0, 1, 0, 0, "") \
    X(noise_level, "Noise Level", 0, 1, 0, 0, "") \
    X(noise_decay, "Noise Decay", 0, 2, 0, 0.3f, "") \
    X(fm_amount, "FM B>A", 0, 1, 0, 0, "") \
    X(filt_type, "Filter Type", 0, 2, 0, 0, "Low Pass|High Pass|Band Pass") \
    X(filt_cutoff, "Cutoff", 20, 20000, 20000, 1000, "") \
    X(filt_res, "Resonance", 0, 1, 0.1f, 0, "") \
    X(filt_drive, "Filter Drive", 0, 1, 0, 0, "") \
    JULIET_ENV(X, amp, "Amp", 0.005f, 0.3f, 0.8f, 0.25f) \
    JULIET_ENV(X, mod, "Env 2", 0.005f, 0.5f, 0.0f, 0.3f) \
    X(lfo1_rate, "LFO 1 Rate", 0.02f, 20, 2, 2, "") \
    X(lfo1_shape, "LFO 1 Shape", 0, 3, 0, 0, "Sine|Triangle|Saw|Square") \
    X(lfo2_rate, "LFO 2 Rate", 0.02f, 20, 0.3f, 2, "") \
    X(lfo2_shape, "LFO 2 Shape", 0, 3, 1, 0, "Sine|Triangle|Saw|Square") \
    JULIET_MOD(X, m1, "Mod 1") JULIET_MOD(X, m2, "Mod 2") \
    JULIET_MOD(X, m3, "Mod 3") JULIET_MOD(X, m4, "Mod 4") \
    X(dist_amount, "Distortion", 0, 1, 0, 0, "") \
    X(chorus_mix, "Chorus Mix", 0, 1, 0, 0, "") \
    X(delay_time, "Delay Time", 0.02f, 1.5f, 0.375f, 0.35f, "") \
    X(delay_fb, "Delay Feedback", 0, 0.9f, 0.35f, 0, "") \
    X(delay_mix, "Delay Mix", 0, 1, 0, 0, "") \
    X(reverb_size, "Reverb Size", 0, 1, 0.6f, 0, "") \
    X(reverb_mix, "Reverb Mix", 0, 1, 0, 0, "") \
    X(lfo1_sync, "LFO 1 Sync", 0, 13, 0, 0, JULIET_SYNC) \
    X(lfo2_sync, "LFO 2 Sync", 0, 13, 0, 0, JULIET_SYNC) \
    X(delay_sync, "Delay Sync", 0, 13, 0, 0, JULIET_SYNC) \
    X(arp_mode, "Arp Mode", 0, 5, 0, 0, "Off|Up|Down|Up Down|Random|As Played") \
    X(arp_rate, "Arp Rate", 0, 12, 10, 0, JULIET_DIVS) \
    X(arp_oct, "Arp Octaves", 1, 4, 1, 0, "int") \
    X(arp_gate, "Arp Gate", 0.05f, 1, 0.6f, 0, "") \
    X(arp_pattern, "Arp Pattern", 0, 3, 0, 0, "Straight|Gallop|Offbeat|Tresillo") \
    X(master_gain, "Master dB", -48, 6, -6, 0, "")

namespace juliet
{
#define JULIET_ENUM(id, ...) id,
enum ParamIndex { JULIET_PARAMS(JULIET_ENUM) numParams };
#undef JULIET_ENUM

struct ParamDef { const char* id; const char* name; float min, max, def, mid; const char* choices; };

#define JULIET_DEF(id, name, mn, mx, def, mid, ch) { #id, name, (float) (mn), (float) (mx), (float) (def), (float) (mid), ch },
inline const std::array<ParamDef, numParams> paramDefs {{ JULIET_PARAMS(JULIET_DEF) }};
#undef JULIET_DEF

using ParamValues = std::array<float, numParams>;

inline ParamValues defaultValues()
{
    ParamValues v {};
    for (int i = 0; i < numParams; ++i)
        v[(size_t) i] = paramDefs[(size_t) i].def;
    return v;
}
} // namespace juliet
