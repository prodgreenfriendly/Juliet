#include "Voice.h"

namespace juliet
{
namespace
{
    constexpr float voiceHeadroom = 0.25f;
}

Voice::Voice (const Wavetable& wavetable, const SynthParams& params)
    : table (wavetable), shared (params)
{
}

bool Voice::canPlaySound (juce::SynthesiserSound* sound)
{
    return dynamic_cast<Sound*> (sound) != nullptr;
}

void Voice::startNote (int, float velocity, juce::SynthesiserSound*, int pitchWheelPosition)
{
    velocityGain = velocity;
    bendSemitones = wheelToSemitones (pitchWheelPosition);

    // Si la voz estaba libre se arranca desde cero; si se roba, se conserva la fase.
    if (! ampEnv.isActive())
    {
        osc1.phase = 0.0;
        osc2.phase = 0.0;
    }

    osc1.position = shared.osc1.position;
    osc1.level = shared.osc1.level;
    osc2.position = shared.osc2.position;
    osc2.level = shared.osc2.level;

    ampEnv.setSampleRate (getSampleRate());
    ampEnv.setParameters (shared.ampEnv);
    ampEnv.noteOn();
}

void Voice::stopNote (float, bool allowTailOff)
{
    if (allowTailOff)
    {
        ampEnv.noteOff();
        return;
    }

    clearCurrentNote();
}

void Voice::pitchWheelMoved (int newValue)
{
    bendSemitones = wheelToSemitones (newValue);
}

double Voice::phaseDeltaFor (const OscParams& osc) const noexcept
{
    const double note = getCurrentlyPlayingNote() + osc.octave * 12 + osc.semitone + bendSemitones;
    const double hz = 440.0 * std::pow (2.0, (note - 69.0) / 12.0);
    return hz / getSampleRate();
}

void Voice::renderNextBlock (juce::AudioBuffer<float>& output, int startSample, int numSamples)
{
    if (! isVoiceActive() || numSamples <= 0)
        return;

    ampEnv.setParameters (shared.ampEnv);

    const double delta1 = phaseDeltaFor (shared.osc1);
    const double delta2 = phaseDeltaFor (shared.osc2);
    const int mip1 = Wavetable::levelFor (delta1);
    const int mip2 = Wavetable::levelFor (delta2);

    const float step = 1.0f / (float) numSamples;
    const float posStep1 = (shared.osc1.position - osc1.position) * step;
    const float posStep2 = (shared.osc2.position - osc2.position) * step;
    const float lvlStep1 = (shared.osc1.level - osc1.level) * step;
    const float lvlStep2 = (shared.osc2.level - osc2.level) * step;

    for (int i = 0; i < numSamples; ++i)
    {
        osc1.position += posStep1;
        osc2.position += posStep2;
        osc1.level += lvlStep1;
        osc2.level += lvlStep2;

        float sample = 0.0f;

        if (delta1 < 0.5)
            sample += table.getSample (osc1.phase, osc1.position, mip1) * osc1.level;

        if (delta2 < 0.5)
            sample += table.getSample (osc2.phase, osc2.position, mip2) * osc2.level;

        osc1.phase += delta1;
        osc1.phase -= std::floor (osc1.phase);
        osc2.phase += delta2;
        osc2.phase -= std::floor (osc2.phase);

        sample *= ampEnv.getNextSample() * velocityGain * voiceHeadroom;

        for (int channel = 0; channel < output.getNumChannels(); ++channel)
            output.addSample (channel, startSample + i, sample);

        if (! ampEnv.isActive())
        {
            clearCurrentNote();
            break;
        }
    }
}
} // namespace juliet
