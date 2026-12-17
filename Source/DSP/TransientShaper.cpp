#include "TransientShaper.h"

void TransientShaper::prepare (double sampleRate) noexcept
{
    auto coef = [sampleRate] (double ms) { return (float) std::exp (-1.0 / (ms * 0.001 * sampleRate)); };

    fastAtk = coef (0.5);
    fastRel = coef (10.0);
    slowAtk = coef (15.0);
    slowRel = coef (120.0);
    gainCoef = 1.0f - coef (1.0);
    reset();
}

void TransientShaper::reset() noexcept
{
    fastEnv = slowEnv = 0.0f;
    gain = 1.0f;
}

void TransientShaper::process (float* left, float* right, int numSamples) noexcept
{
    constexpr float eps = 1.0e-5f;

    for (int i = 0; i < numSamples; ++i)
    {
        const float x = 0.5f * (std::abs (left[i]) + std::abs (right[i]));

        fastEnv = x > fastEnv ? fastAtk * fastEnv + (1.0f - fastAtk) * x : fastRel * fastEnv + (1.0f - fastRel) * x;
        slowEnv = x > slowEnv ? slowAtk * slowEnv + (1.0f - slowAtk) * x : slowRel * slowEnv + (1.0f - slowRel) * x;

        // > 0 dB al comienzo de un golpe, < 0 dB durante la caída
        const float ratioDb = 8.685889f * std::log ((fastEnv + eps) / (slowEnv + eps));

        const float gainDb = attackAmount * juce::jlimit (0.0f, 12.0f, ratioDb)
                           + sustainAmount * juce::jlimit (0.0f, 12.0f, -ratioDb);

        gain += (std::exp (gainDb * 0.1151293f) - gain) * gainCoef;

        left[i] *= gain;
        right[i] *= gain;
    }
}
