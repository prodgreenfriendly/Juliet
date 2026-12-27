#include "Wavetable.h"

namespace juliet
{
namespace
{
    int harmonicsForLevel (int level) noexcept
    {
        return juce::jmin (Wavetable::tableSize / 2 - 1, (Wavetable::tableSize / 2) >> level);
    }

    double harmonicAmplitude (int frame, int h) noexcept
    {
        const double pi = juce::MathConstants<double>::pi;
        const bool odd = (h % 2) == 1;

        switch (frame)
        {
            case 0:  return h == 1 ? 1.0 : 0.0;
            case 1:  return odd ? (((h / 2) % 2 == 0 ? 8.0 : -8.0) / (pi * pi * (double) h * (double) h)) : 0.0;
            case 2:  return 2.0 / (pi * (double) h);
            default: return odd ? 4.0 / (pi * (double) h) : 0.0;
        }
    }
} // namespace

Wavetable::Wavetable()
    : data ((size_t) (numFrames * numLevels * stride), 0.0f)
{
    std::vector<double> sine ((size_t) tableSize);

    for (int i = 0; i < tableSize; ++i)
        sine[(size_t) i] = std::sin (juce::MathConstants<double>::twoPi * i / tableSize);

    std::vector<double> sum ((size_t) tableSize);

    for (int frame = 0; frame < numFrames; ++frame)
    {
        std::fill (sum.begin(), sum.end(), 0.0);
        double gain = 1.0;
        int added = 0;

        // Del nivel con menos armónicos al de más: cada uno reutiliza la suma anterior.
        for (int level = numLevels - 1; level >= 0; --level)
        {
            const int target = harmonicsForLevel (level);

            for (int h = added + 1; h <= target; ++h)
            {
                const double amp = harmonicAmplitude (frame, h);

                if (std::abs (amp) > 0.0)
                    for (int i = 0; i < tableSize; ++i)
                        sum[(size_t) i] += amp * sine[(size_t) ((h * i) & (tableSize - 1))];
            }

            added = target;
            auto* dest = data.data() + (size_t) ((frame * numLevels + level) * stride);

            for (int i = 0; i < tableSize; ++i)
                dest[i] = (float) sum[(size_t) i];
        }

        // Misma ganancia en todos los niveles para que el volumen no salte entre notas.
        double peak = 0.0;

        for (auto v : sum)
            peak = juce::jmax (peak, std::abs (v));

        if (peak > 0.0)
            gain = 1.0 / peak;

        for (int level = 0; level < numLevels; ++level)
        {
            auto* dest = data.data() + (size_t) ((frame * numLevels + level) * stride);

            for (int i = 0; i < tableSize; ++i)
                dest[i] = (float) (dest[i] * gain);

            dest[tableSize] = dest[0];
        }
    }
}

int Wavetable::levelFor (double phaseDelta) noexcept
{
    int level = 0;

    while (level < numLevels - 1 && harmonicsForLevel (level) * phaseDelta > 0.5)
        ++level;

    return level;
}
} // namespace juliet
