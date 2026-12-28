#pragma once
#include <juce_dsp/juce_dsp.h>
#include <vector>

namespace juliet
{
/** 4 frames editables (512 puntos cada uno) convertidos en mipmaps limitados en banda. */
class Wavetable
{
public:
    static constexpr int tableSize = 2048, numFrames = 4, numLevels = 11, numPoints = 512;
    using Frames = std::array<std::array<float, numPoints>, numFrames>;

    /** shape: 0 seno, 1 triángulo, 2 sierra, 3 cuadrada. */
    static float shapeSample (int shape, float phase)
    {
        switch (shape)
        {
            case 0:  return std::sin (juce::MathConstants<float>::twoPi * phase);
            case 1:  return phase < 0.25f ? 4.0f * phase : phase < 0.75f ? 2.0f - 4.0f * phase : 4.0f * phase - 4.0f;
            case 2:  return 1.0f - 2.0f * phase;
            default: return phase < 0.5f ? 1.0f : -1.0f;
        }
    }

    static Frames defaultFrames()
    {
        Frames f {};
        for (int frame = 0; frame < numFrames; ++frame)
            for (int i = 0; i < numPoints; ++i)
                f[(size_t) frame][(size_t) i] = shapeSample (frame, (float) i / numPoints);
        return f;
    }

    Wavetable() { setFrames (defaultFrames()); }

    /** Recalcula las tablas. Llamar fuera del hilo de audio; swapData() las publica. */
    void setFrames (const Frames& frames)
    {
        data.assign ((size_t) (numFrames * numLevels * stride), 0.0f);
        juce::dsp::FFT fft (11);
        std::vector<float> spectrum ((size_t) tableSize * 2), work ((size_t) tableSize * 2);

        for (int frame = 0; frame < numFrames; ++frame)
        {
            std::fill (spectrum.begin(), spectrum.end(), 0.0f);

            for (int i = 0; i < tableSize; ++i)
            {
                const float pos = (float) i * numPoints / tableSize;
                const int a = (int) pos;
                const auto& src = frames[(size_t) frame];
                spectrum[(size_t) i] = src[(size_t) a] + (pos - (float) a) * (src[(size_t) ((a + 1) % numPoints)] - src[(size_t) a]);
            }

            fft.performRealOnlyForwardTransform (spectrum.data());
            spectrum[0] = spectrum[1] = 0.0f; // sin componente continua

            for (int level = 0; level < numLevels; ++level)
            {
                work = spectrum;

                for (int k = harmonics (level) + 1; k < tableSize - harmonics (level); ++k)
                    work[(size_t) (2 * k)] = work[(size_t) (2 * k + 1)] = 0.0f;

                fft.performRealOnlyInverseTransform (work.data());
                auto* dest = data.data() + (size_t) ((frame * numLevels + level) * stride);
                std::copy (work.begin(), work.begin() + tableSize, dest);
                dest[tableSize] = dest[0];
            }
        }
    }

    void swapData (Wavetable& other) noexcept { data.swap (other.data); }

    static int levelFor (double phaseDelta) noexcept
    {
        int level = 0;
        while (level < numLevels - 1 && harmonics (level) * phaseDelta > 0.5)
            ++level;
        return level;
    }

    float getSample (double phase, float position, int level) const noexcept
    {
        const float framePos = juce::jlimit (0.0f, 1.0f, position) * (float) (numFrames - 1);
        const int frameA = juce::jmin ((int) framePos, numFrames - 2);
        const double readPos = (phase - std::floor (phase)) * tableSize;
        const int index = (int) readPos;
        const float frac = (float) (readPos - index);
        const int i0 = index & (tableSize - 1);
        const float* a = data.data() + (size_t) ((frameA * numLevels + level) * stride) + i0;
        const float* b = a + numLevels * stride;
        const float sa = a[0] + frac * (a[1] - a[0]);
        const float sb = b[0] + frac * (b[1] - b[0]);
        return sa + (framePos - (float) frameA) * (sb - sa);
    }

private:
    static constexpr int stride = tableSize + 1;
    static int harmonics (int level) noexcept { return juce::jmin (tableSize / 2 - 1, (tableSize / 2) >> level); }
    std::vector<float> data;
};
} // namespace juliet
