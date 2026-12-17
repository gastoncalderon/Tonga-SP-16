#pragma once

#include "Common.h"
#include "Crusher.h"
#include "FilterProcessor.h"
#include "TransientShaper.h"

struct PadFxParams
{
    int filterMode = 0;      // 0 = OFF, 1 = LPF, 2 = HPF
    float cutoff = 1000.0f;  // Hz
    float resonance = 0.0f;  // 0..1
    float drive = 0.0f;      // saturación 0..1
    float bits = 16.0f;      // 4..16 (16 = off)
    float rateFactor = 1.0f; // 1..32 (1 = off)
    float tsAttack = 0.0f;   // -1..1
    float tsSustain = 0.0f;  // -1..1
};

// Cadena de efectos de un pad:  transient shaper -> filtro -> saturación -> bitcrusher.
// Si todo está en su valor neutro, la cadena se saltea (isActive() == false).
class PadFx
{
public:
    void prepare (double sampleRate);
    void reset();

    void setParams (const PadFxParams& p);
    bool isActive() const noexcept { return active; }

    void process (float* left, float* right, int numSamples) noexcept;

private:
    static bool computeActive (const PadFxParams& p) noexcept;

    double sampleRate = 44100.0;
    bool active = false;
    PadFxParams params;

    TransientShaper shaper;
    FilterProcessor filter;
    Crusher crusher;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> cutoffSmoothed;
    juce::SmoothedValue<float> resonanceSmoothed, driveSmoothed;
};
