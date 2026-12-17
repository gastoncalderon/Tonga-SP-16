#include "Crusher.h"

void Crusher::reset() noexcept
{
    phase = factor; // captura la primera muestra
    heldL = heldR = 0.0f;
}

void Crusher::setParameters (float bits, float rateFactor) noexcept
{
    bitsOn = bits < 15.95f;
    levels = std::exp2 (juce::jlimit (2.0f, 16.0f, bits) - 1.0f);
    invLevels = 1.0f / levels;

    rateOn = rateFactor > 1.001f;
    factor = juce::jmax (1.0f, rateFactor);
}

void Crusher::process (float* left, float* right, int numSamples) noexcept
{
    for (int i = 0; i < numSamples; ++i)
    {
        if (rateOn)
        {
            phase += 1.0f;

            if (phase >= factor)
            {
                phase -= factor;
                heldL = left[i];
                heldR = right[i];
            }

            left[i] = heldL;
            right[i] = heldR;
        }

        if (bitsOn)
        {
            left[i] = std::round (left[i] * levels) * invLevels;
            right[i] = std::round (right[i] * levels) * invLevels;
        }
    }
}
