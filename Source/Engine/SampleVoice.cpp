#include "SampleVoice.h"

void SampleVoice::start (const SampleData* sampleToPlay, int padIndex, float velocity,
                         double hostSampleRate, uint64_t startOrder, int fadeInSamples) noexcept
{
    data = sampleToPlay;
    pad = padIndex;
    order = startOrder;
    velocityGain = velocity;
    position = 0.0;
    srRatio = sampleToPlay->getSampleRate() / hostSampleRate;

    fadeIn = 0.0f;
    fadeInStep = 1.0f / (float) juce::jmax (1, fadeInSamples);
    relGain = 1.0f;
    relStep = 0.0f;
    releasing = false;
    active = true;
}

void SampleVoice::startRelease (int fadeOutSamples) noexcept
{
    if (! active || releasing)
        return;

    releasing = true;
    relGain = 1.0f;
    relStep = 1.0f / (float) juce::jmax (1, fadeOutSamples);
}

void SampleVoice::render (juce::AudioBuffer<float>& out, int startSample, int numSamples,
                          int blockOffset, const PadRamp& ramp) noexcept
{
    if (! active || data == nullptr)
        return;

    const auto& src = data->getBuffer();
    const int len = data->getNumFrames();
    const float* srcL = src.getReadPointer (0);
    const float* srcR = src.getNumChannels() > 1 ? src.getReadPointer (1) : srcL;

    float* outL = out.getWritePointer (0, startSample);
    float* outR = out.getNumChannels() > 1 ? out.getWritePointer (1, startSample) : nullptr;

    for (int i = 0; i < numSamples; ++i)
    {
        const int i0 = (int) position;

        if (i0 >= len)
        {
            active = false;
            return;
        }

        const int i1 = (i0 + 1 < len) ? i0 + 1 : i0;
        const float frac = (float) (position - (double) i0);
        const float l = srcL[i0] + frac * (srcL[i1] - srcL[i0]);
        const float r = srcR[i0] + frac * (srcR[i1] - srcR[i0]);

        const float t = (float) (blockOffset + i);
        float g = velocityGain * (ramp.gain0 + ramp.gainStep * t);

        if (fadeIn < 1.0f)
        {
            fadeIn = juce::jmin (1.0f, fadeIn + fadeInStep);
            g *= fadeIn;
        }

        const float remaining = (float) ((double) len - position);
        if (remaining < tailFrames)
            g *= remaining * (1.0f / tailFrames);

        if (releasing)
        {
            relGain -= relStep;

            if (relGain <= 0.0f)
            {
                active = false;
                return;
            }

            g *= relGain;
        }

        outL[i] += l * g;
        if (outR != nullptr)
            outR[i] += r * g;

        position += srRatio * (double) (ramp.pitch0 + ramp.pitchStep * t);
    }
}
