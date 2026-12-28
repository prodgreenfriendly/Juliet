#include "SynthEngine.h"

namespace juliet
{
namespace
{
constexpr int chunk = 32;
constexpr float twoPi = juce::MathConstants<float>::twoPi;

struct Sound : juce::SynthesiserSound
{
    bool appliesToNote (int) override    { return true; }
    bool appliesToChannel (int) override { return true; }
};

struct Voice : juce::SynthesiserVoice
{
    Voice (const ParamValues& values, const Wavetable* oscTables, const Wavetable& basicTable, const float& wheel)
        : v (values), tables (oscTables), basic (basicTable), modWheel (wheel) {}

    bool canPlaySound (juce::SynthesiserSound*) override { return true; }

    void startNote (int, float vel, juce::SynthesiserSound*, int wheel) override
    {
        velocity = vel;
        pitchWheelMoved (wheel);

        if (! amp.isActive())
        {
            for (auto& osc : phases)
                for (int u = 0; u < 7; ++u)
                    osc[u] = u == 0 ? 0.0 : random.nextDouble(); // fases libres en el unison

            subPhase = 0.0;
            filter.reset();
        }

        lfoPhase[0] = lfoPhase[1] = 0.0;
        noiseEnv = 1.0f;

        for (auto* env : { &amp, &mod })
            env->setSampleRate (getSampleRate());

        updateEnvelopes();
        amp.noteOn();
        mod.noteOn();
    }

    void stopNote (float, bool tail) override
    {
        if (tail) { amp.noteOff(); mod.noteOff(); }
        else      clearCurrentNote();
    }

    void pitchWheelMoved (int value) override { bend = (value - 8192) / 8192.0f * 2.0f; }
    void controllerMoved (int, int) override {}
    using juce::SynthesiserVoice::renderNextBlock;

    void updateEnvelopes()
    {
        amp.setParameters ({ v[amp_attack], v[amp_decay], v[amp_sustain], v[amp_release] });
        mod.setParameters ({ v[mod_attack], v[mod_decay], v[mod_sustain], v[mod_release] });
    }

    static float lfoValue (int shape, double phase) noexcept
    {
        return Wavetable::shapeSample (shape, (float) phase);
    }

    void renderNextBlock (juce::AudioBuffer<float>& out, int start, int total) override
    {
        if (! isVoiceActive())
            return;

        if (! filterReady || ! juce::approximatelyEqual (filterRate, getSampleRate()))
        {
            filterRate = getSampleRate();
            filter.prepare ({ filterRate, (juce::uint32) chunk, 2 });
            filterReady = true;
        }

        updateEnvelopes();

        while (total > 0 && isVoiceActive())
        {
            const int n = juce::jmin (chunk, total);
            renderChunk (out, start, n);
            start += n;
            total -= n;
        }
    }

    void renderChunk (juce::AudioBuffer<float>& out, int start, int n)
    {
        const float sr = (float) getSampleRate();
        const float sources[] = { 0.0f, modValue,
                                  lfoValue ((int) v[lfo1_shape], lfoPhase[0]),
                                  lfoValue ((int) v[lfo2_shape], lfoPhase[1]),
                                  velocity, modWheel };
        float dest[8] = {};

        for (int slot = 0; slot < 4; ++slot)
        {
            const int base = m1_src + slot * 3;
            dest[juce::jlimit (0, 7, (int) v[(size_t) base + 1])]
                += sources[juce::jlimit (0, 5, (int) v[(size_t) base])] * v[(size_t) base + 2];
        }

        lfoPhase[0] = std::fmod (lfoPhase[0] + v[lfo1_rate] * n / sr, 1.0);
        lfoPhase[1] = std::fmod (lfoPhase[1] + v[lfo2_rate] * n / sr, 1.0);

        const float note = (float) getCurrentlyPlayingNote() + bend + dest[2] * 24.0f;
        auto toDelta = [sr] (float midiNote) { return 440.0 * std::pow (2.0, (midiNote - 69.0) / 12.0) / sr; };

        struct Osc { int count, level; float gain, position; double delta[7]; float left[7], right[7]; } o[2];

        for (int i = 0; i < 2; ++i)
        {
            const int base = i == 0 ? (int) osc1_pos : (int) osc2_pos;
            auto p = [this, base] (int offset) { return v[(size_t) (base + offset)]; };
            auto& osc = o[i];
            osc.position = p (0) + dest[3 + i];
            osc.count = juce::jlimit (1, 7, (int) p (4));
            osc.gain = p (3) / std::sqrt ((float) osc.count);
            const float centre = note + p (1) * 12.0f + p (2);
            const float pan = juce::jlimit (-1.0f, 1.0f, p (6) + dest[6]);

            for (int u = 0; u < osc.count; ++u)
            {
                const float spread = osc.count > 1 ? (float) u / (float) (osc.count - 1) * 2.0f - 1.0f : 0.0f;
                osc.delta[u] = toDelta (centre + spread * p (5) * 0.5f);
                const float angle = (juce::jlimit (-1.0f, 1.0f, pan + spread * 0.7f) + 1.0f) * twoPi / 8.0f;
                osc.left[u] = std::cos (angle);
                osc.right[u] = std::sin (angle);
            }

            osc.level = Wavetable::levelFor (osc.delta[osc.count - 1]);
        }

        const float fm = juce::jlimit (0.0f, 1.0f, v[fm_amount] + dest[7]);
        const double subDelta = toDelta (note - 12.0f);
        const int subLevel = Wavetable::levelFor (subDelta);
        const float subShape = (int) v[sub_wave] == 0 ? 0.0f : (int) v[sub_wave] == 1 ? 1.0f / 3.0f : 1.0f;
        const float noiseDecay = v[noise_decay] > 0.001f ? std::exp (-6.9f / (v[noise_decay] * sr)) : 1.0f;

        using Type = juce::dsp::StateVariableTPTFilterType;
        const int type = (int) v[filt_type];
        filter.setType (type == 0 ? Type::lowpass : type == 1 ? Type::highpass : Type::bandpass);
        filter.setCutoffFrequency (juce::jlimit (20.0f, juce::jmin (20000.0f, sr * 0.45f),
                                                 v[filt_cutoff] * std::pow (2.0f, dest[1] * 8.0f)));
        filter.setResonance (0.707f + v[filt_res] * 8.0f);
        const float drive = 1.0f + v[filt_drive] * 8.0f;
        const float gain = 0.25f * velocity * juce::jlimit (0.0f, 2.0f, 1.0f + dest[5]);

        for (int i = 0; i < n; ++i)
        {
            float left = 0.0f, right = 0.0f, modulator = 0.0f;

            for (int k = 1; k >= 0; --k) // B primero porque modula a A
            {
                auto& osc = o[k];

                for (int u = 0; u < osc.count; ++u)
                {
                    if (osc.delta[u] >= 0.5)
                        continue;

                    const double offset = k == 0 ? modulator * fm * 1.5f : 0.0f;
                    const float s = tables[k].getSample (phases[k][u] + offset, osc.position, osc.level);

                    if (k == 1 && u == 0)
                        modulator = s;

                    left += s * osc.gain * osc.left[u];
                    right += s * osc.gain * osc.right[u];
                    phases[k][u] += osc.delta[u];
                    phases[k][u] -= std::floor (phases[k][u]);
                }
            }

            float centre = basic.getSample (subPhase, subShape, subLevel) * v[sub_level];
            subPhase = std::fmod (subPhase + subDelta, 1.0);
            centre += (random.nextFloat() * 2.0f - 1.0f) * noiseEnv * v[noise_level];
            noiseEnv *= noiseDecay;
            left += centre * 0.7f;
            right += centre * 0.7f;

            if (v[filt_drive] > 0.0f)
            {
                left = std::tanh (left * drive) / std::sqrt (drive);
                right = std::tanh (right * drive) / std::sqrt (drive);
            }

            modValue = mod.getNextSample();
            const float env = amp.getNextSample() * gain;
            out.addSample (0, start + i, filter.processSample (0, left) * env);
            out.addSample (1, start + i, filter.processSample (1, right) * env);

            if (! amp.isActive())
            {
                clearCurrentNote();
                break;
            }
        }

        filter.snapToZero();
    }

    const ParamValues& v;
    const Wavetable* tables;
    const Wavetable& basic;
    const float& modWheel;
    double phases[2][7] = {}, subPhase = 0.0, lfoPhase[2] = {}, filterRate = 0.0;
    float velocity = 0.0f, bend = 0.0f, modValue = 0.0f, noiseEnv = 0.0f;
    bool filterReady = false;
    juce::ADSR amp, mod;
    juce::dsp::StateVariableTPTFilter<float> filter;
    juce::Random random;
};
} // namespace

SynthEngine::SynthEngine()
{
    for (int i = 0; i < numVoices; ++i)
        synth.addVoice (new Voice (values, tables, basic, modWheel));

    synth.addSound (new Sound());
}

void SynthEngine::prepare (double sampleRate, int blockSize)
{
    rate = sampleRate;
    maxBlock = juce::jmax (1, blockSize);
    synth.allNotesOff (0, false);
    synth.setCurrentPlaybackSampleRate (sampleRate);
    const juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) maxBlock, 2 };
    chorus.prepare (spec);
    chorus.setRate (0.8f);
    chorus.setDepth (0.3f);
    chorus.setCentreDelay (9.0f);
    delay.setMaximumDelayInSamples ((int) (sampleRate * 1.6));
    delay.prepare (spec);
    reverb.setSampleRate (sampleRate);
    reverb.reset();
    delaySamples.reset (sampleRate, 0.2);
    delaySamples.setCurrentAndTargetValue (values[delay_time] * (float) sampleRate);
}

void SynthEngine::setFrames (int osc, const Wavetable::Frames& frames)
{
    Wavetable next;
    next.setFrames (frames);
    const juce::SpinLock::ScopedLockType lock (tableLock);
    tables[osc].swapData (next);
}

void SynthEngine::render (juce::AudioBuffer<float>& output, juce::MidiBuffer& midi)
{
    for (const auto metadata : midi)
    {
        const auto message = metadata.getMessage();
        if (message.isControllerOfType (1))
            modWheel = (float) message.getControllerValue() / 127.0f;
    }

    {
        const juce::SpinLock::ScopedLockType lock (tableLock);
        synth.renderNextBlock (output, midi, 0, output.getNumSamples());
    }

    applyEffects (output);
}

void SynthEngine::applyEffects (juce::AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    auto* left = buffer.getWritePointer (0);
    auto* right = buffer.getWritePointer (1);

    if (values[dist_amount] > 0.0f)
    {
        const float drive = 1.0f + values[dist_amount] * 20.0f;
        const float makeup = 1.0f / std::pow (drive, 0.6f);

        for (auto* data : { left, right })
            for (int i = 0; i < n; ++i)
                data[i] = std::tanh (data[i] * drive) * makeup;
    }

    chorus.setMix (values[chorus_mix] * 0.5f);
    juce::dsp::AudioBlock<float> block (buffer);
    // El host puede mandar bloques mayores que el anunciado: se procesan por partes.
    for (int pos = 0; pos < n; pos += maxBlock)
    {
        auto part = block.getSubBlock ((size_t) pos, (size_t) juce::jmin (maxBlock, n - pos));
        chorus.process (juce::dsp::ProcessContextReplacing<float> (part));
    }

    delaySamples.setTargetValue (values[delay_time] * (float) rate);

    for (int i = 0; i < n; ++i)
    {
        const float time = delaySamples.getNextValue();

        for (int c = 0; c < 2; ++c)
        {
            auto* data = c == 0 ? left : right;
            const float echo = delay.popSample (c, time);
            delay.pushSample (c, data[i] + echo * values[delay_fb]);
            data[i] += echo * values[delay_mix];
        }
    }

    juce::Reverb::Parameters p;
    p.roomSize = values[reverb_size];
    p.wetLevel = values[reverb_mix] * 0.4f;
    p.dryLevel = (1.0f - values[reverb_mix] * 0.5f) * 0.5f;
    reverb.setParameters (p);
    reverb.processStereo (left, right, n);

    buffer.applyGain (juce::Decibels::decibelsToGain (values[master_gain]));
}
} // namespace juliet
