#pragma once

#include "Common.h"
#include "Crusher.h"

// "Carácter SP": inspirado en el sonido de los samplers de 12 bits de fines de los 80.
// Se aplica al bus master: cuantización a 12 bits, 26.04 kHz de sample rate, filtro suave
// en las agudas y una saturación leve.
class SpCharacter
{
public:
    void prepare (double sampleRate);
    void setEnabled (bool shouldBeEnabled) noexcept { enabled = shouldBeEnabled; }
    bool isEnabled() const noexcept { return enabled; }

    void process (juce::AudioBuffer<float>& buffer, int numSamples) noexcept;

private:
    bool enabled = false;
    double sampleRate = 44100.0;
    Crusher crusher;
    float lpCoef = 0.5f;
    float lp[2][2] {};
};
