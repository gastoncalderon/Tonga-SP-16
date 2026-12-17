#pragma once

#include "Common.h"

// Filtro estéreo de variable de estado (TPT / Zavalishin): pasa-bajos o pasa-altos con resonancia.
class FilterProcessor
{
public:
    enum class Mode { off, lowpass, highpass };

    void prepare (double newSampleRate) noexcept;
    void reset() noexcept;

    void setMode (Mode newMode) noexcept { mode = newMode; }
    Mode getMode() const noexcept { return mode; }

    // cutoff en Hz, resonancia 0..1
    void setParameters (float cutoffHz, float resonance) noexcept;

    void process (float* left, float* right, int numSamples) noexcept;

private:
    double sampleRate = 44100.0;
    Mode mode = Mode::off;
    float a1 = 0.0f, a2 = 0.0f, a3 = 0.0f, k = 1.4142f;
    float ic1[2] { 0.0f, 0.0f };
    float ic2[2] { 0.0f, 0.0f };
};
