#include "FilterProcessor.h"

void FilterProcessor::prepare (double newSampleRate) noexcept
{
    sampleRate = newSampleRate > 0.0 ? newSampleRate : 44100.0;
    reset();
    setParameters (1000.0f, 0.0f);
}

void FilterProcessor::reset() noexcept
{
    ic1[0] = ic1[1] = ic2[0] = ic2[1] = 0.0f;
}

void FilterProcessor::setParameters (float cutoffHz, float resonance) noexcept
{
    const float fc = juce::jlimit (20.0f, (float) (0.45 * sampleRate), cutoffHz);
    const float g = std::tan (juce::MathConstants<float>::pi * fc / (float) sampleRate);
    const float q = 0.7071f + resonance * resonance * 9.0f;

    k = 1.0f / q;
    a1 = 1.0f / (1.0f + g * (g + k));
    a2 = g * a1;
    a3 = g * a2;
}

void FilterProcessor::process (float* left, float* right, int numSamples) noexcept
{
    if (mode == Mode::off)
        return;

    float* channels[2] = { left, right };
    const bool low = (mode == Mode::lowpass);

    for (int c = 0; c < 2; ++c)
    {
        float s1 = ic1[c], s2 = ic2[c];
        float* x = channels[c];

        for (int i = 0; i < numSamples; ++i)
        {
            const float v0 = x[i];
            const float v3 = v0 - s2;
            const float v1 = a1 * s1 + a2 * v3;
            const float v2 = s2 + a2 * s1 + a3 * v3;
            s1 = 2.0f * v1 - s1;
            s2 = 2.0f * v2 - s2;
            x[i] = low ? v2 : (v0 - k * v1 - v2);
        }

        ic1[c] = s1;
        ic2[c] = s2;
    }
}
