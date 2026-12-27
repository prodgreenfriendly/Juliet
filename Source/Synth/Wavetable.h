#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <vector>

namespace juliet
{
/** Wavetable con varios frames (morph) y mipmaps limitados en banda contra el aliasing.
    Frames: seno -> triángulo -> sierra -> cuadrada. */
class Wavetable
{
public:
    static constexpr int tableSize = 2048;
    static constexpr int numFrames = 4;
    static constexpr int numLevels = 11; // 1023, 512, 256 ... 1 armónicos

    Wavetable();

    /** Nivel de mipmap cuyo armónico más alto no supera Nyquist.
        phaseDelta va en ciclos por muestra. */
    static int levelFor (double phaseDelta) noexcept;

    /** phase en [0, 1), position (morph) en [0, 1]. */
    float getSample (double phase, float position, int level) const noexcept
    {
        const float framePos = juce::jlimit (0.0f, 1.0f, position) * (float) (numFrames - 1);
        const int frameA = juce::jmin ((int) framePos, numFrames - 2);
        const float frameMix = framePos - (float) frameA;

        const double readPos = phase * tableSize;
        const int index = (int) readPos;
        const float frac = (float) (readPos - index);
        const int i0 = index & (tableSize - 1);

        const float* a = table (frameA, level);
        const float* b = table (frameA + 1, level);

        const float sa = a[i0] + frac * (a[i0 + 1] - a[i0]);
        const float sb = b[i0] + frac * (b[i0 + 1] - b[i0]);
        return sa + frameMix * (sb - sa);
    }

private:
    static constexpr int stride = tableSize + 1; // muestra de guarda para interpolar

    const float* table (int frame, int level) const noexcept
    {
        return data.data() + (size_t) ((frame * numLevels + level) * stride);
    }

    std::vector<float> data;
};
} // namespace juliet
