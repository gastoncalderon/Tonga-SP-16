#include "SpCharacter.h"

void SpCharacter::prepare (double newSampleRate)
{
    sampleRate = newSampleRate > 0.0 ? newSampleRate : 44100.0;
    const float factor = sampleRate > 26040.0 ? (float) (sampleRate / 26040.0) : 1.0f;
    crusher.setParameters (12.0f, factor);
    crusher.reset();
    lpCoef = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * 9000.0f / (float) sampleRate);

    for (auto& ch : lp)
        ch[0] = ch[1] = 0.0f;
}

void SpCharacter::process (juce::AudioBuffer<float>& buffer, int numSamples) noexcept
{
    if (! enabled || buffer.getNumChannels() < 2)
        return;

    float* l = buffer.getWritePointer (0);
    float* r = buffer.getWritePointer (1);

    crusher.process (l, r, numSamples);

    constexpr float drive = 1.4f;
    const float norm = 1.0f / std::tanh (drive);
    float* ch[2] = { l, r };

    for (int c = 0; c < 2; ++c)
    {
        float s1 = lp[c][0], s2 = lp[c][1];

        for (int i = 0; i < numSamples; ++i)
        {
            s1 += lpCoef * (ch[c][i] - s1); // dos filtros de un polo en cascada (12 dB/oct)
            s2 += lpCoef * (s1 - s2);
            ch[c][i] = std::tanh (drive * s2) * norm;
        }

        lp[c][0] = s1;
        lp[c][1] = s2;
    }
}
