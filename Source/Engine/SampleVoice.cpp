#include "SampleVoice.h"

void SampleVoice::start (const SampleData* sampleToPlay, int padIndex, float velocity,
                         double hostSampleRate, uint64_t startOrder,
                         int minFadeInSamples, int releaseSamples, const VoiceParams& params) noexcept
{
    data = sampleToPlay;
    pad = padIndex;
    order = startOrder;
    velocityGain = velocity;
    srRatio = sampleToPlay->getSampleRate() / hostSampleRate;

    const int len = sampleToPlay->getNumFrames();
    regionStart = juce::jlimit (0, juce::jmax (0, len - 1), params.startFrame);
    regionEnd = juce::jlimit (regionStart + 1, len, params.endFrame);
    reverse = params.reverse;
    position = reverse ? (double) regionEnd - 1.0 : (double) regionStart;

    sustainSamples = params.sustainSamples;
    age = 0;
    defaultRelease = juce::jmax (1, releaseSamples);

    fadeIn = 0.0f;
    fadeInStep = 1.0f / (float) juce::jmax (1, juce::jmax (minFadeInSamples, params.attackSamples));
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

    const double dir = reverse ? -1.0 : 1.0;

    for (int i = 0; i < numSamples; ++i)
    {
        // ¿Terminó la región?
        if (reverse ? (position < (double) regionStart) : (position >= (double) regionEnd))
        {
            active = false;
            return;
        }

        const int i0 = (int) position;
        const int i1 = (i0 + 1 < len) ? i0 + 1 : i0;
        const float frac = (float) (position - (double) i0);
        const float l = srcL[i0] + frac * (srcL[i1] - srcL[i0]);
        const float r = srcR[i0] + frac * (srcR[i1] - srcR[i0]);

        const float t = (float) (blockOffset + i);
        float env = velocityGain;

        if (fadeIn < 1.0f)
        {
            fadeIn = juce::jmin (1.0f, fadeIn + fadeInStep);
            env *= fadeIn;
        }

        // Fundido de los últimos frames de la región (evita clicks al cortar).
        const float remaining = reverse ? (float) (position - (double) regionStart)
                                        : (float) ((double) regionEnd - position);
        if (remaining < tailFrames)
            env *= juce::jmax (0.0f, remaining) * (1.0f / tailFrames);

        // Sustain: pasado ese tiempo, se corta con un fundido corto.
        ++age;
        if (sustainSamples > 0 && ! releasing && age >= sustainSamples)
        {
            releasing = true;
            relGain = 1.0f;
            relStep = 1.0f / (float) defaultRelease;
        }

        if (releasing)
        {
            relGain -= relStep;

            if (relGain <= 0.0f)
            {
                active = false;
                return;
            }

            env *= relGain;
        }

        outL[i] += l * env * (ramp.gainL0 + ramp.gainLStep * t);
        if (outR != nullptr)
            outR[i] += r * env * (ramp.gainR0 + ramp.gainRStep * t);

        position += dir * srRatio * (double) (ramp.pitch0 + ramp.pitchStep * t);
    }
}
