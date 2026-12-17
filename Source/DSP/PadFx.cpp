#include "PadFx.h"

bool PadFx::computeActive (const PadFxParams& p) noexcept
{
    return p.filterMode != 0 || p.drive > 0.001f || p.bits < 15.95f || p.rateFactor > 1.001f
        || std::abs (p.tsAttack) > 0.005f || std::abs (p.tsSustain) > 0.005f;
}

void PadFx::prepare (double newSampleRate)
{
    sampleRate = newSampleRate > 0.0 ? newSampleRate : 44100.0;
    shaper.prepare (sampleRate);
    filter.prepare (sampleRate);
    cutoffSmoothed.reset (sampleRate, 0.03);
    resonanceSmoothed.reset (sampleRate, 0.03);
    driveSmoothed.reset (sampleRate, 0.03);
    active = false;
    reset();
}

void PadFx::reset()
{
    shaper.reset();
    filter.reset();
    crusher.reset();
    cutoffSmoothed.setCurrentAndTargetValue (params.cutoff);
    resonanceSmoothed.setCurrentAndTargetValue (params.resonance);
    driveSmoothed.setCurrentAndTargetValue (params.drive);
}

void PadFx::setParams (const PadFxParams& p)
{
    const bool nowActive = computeActive (p);
    params = p;

    if (nowActive && ! active)
        reset(); // al activarse arranca con estados limpios y valores sin rampa

    active = nowActive;

    cutoffSmoothed.setTargetValue (juce::jlimit (20.0f, 20000.0f, p.cutoff));
    resonanceSmoothed.setTargetValue (p.resonance);
    driveSmoothed.setTargetValue (p.drive);

    filter.setMode (p.filterMode == 1 ? FilterProcessor::Mode::lowpass
                  : p.filterMode == 2 ? FilterProcessor::Mode::highpass
                                      : FilterProcessor::Mode::off);
    shaper.setAmounts (p.tsAttack, p.tsSustain);
    crusher.setParameters (p.bits, p.rateFactor);
}

void PadFx::process (float* left, float* right, int numSamples) noexcept
{
    constexpr int subBlock = 32; // los parámetros suavizados se actualizan cada 32 muestras

    for (int pos = 0; pos < numSamples; pos += subBlock)
    {
        const int len = juce::jmin (subBlock, numSamples - pos);
        float* l = left + pos;
        float* r = right + pos;

        const float fc = cutoffSmoothed.skip (len);
        const float res = resonanceSmoothed.skip (len);
        const float drv = driveSmoothed.skip (len);

        if (shaper.isActive())
            shaper.process (l, r, len);

        if (filter.getMode() != FilterProcessor::Mode::off)
        {
            filter.setParameters (fc, res);
            filter.process (l, r, len);
        }

        if (drv > 0.001f)
        {
            const float g = 1.0f + drv * 7.0f;          // hasta ~18 dB de ganancia previa
            const float norm = 1.0f / std::tanh (g);    // los picos de escala completa se mantienen

            for (int i = 0; i < len; ++i)
            {
                l[i] = std::tanh (g * l[i]) * norm;
                r[i] = std::tanh (g * r[i]) * norm;
            }
        }

        if (crusher.isActive())
            crusher.process (l, r, len);
    }
}
