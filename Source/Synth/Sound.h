#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

namespace juliet
{
/** Sonido único: responde a todas las notas y canales. */
class Sound : public juce::SynthesiserSound
{
public:
    bool appliesToNote (int) override    { return true; }
    bool appliesToChannel (int) override { return true; }
};
} // namespace juliet
