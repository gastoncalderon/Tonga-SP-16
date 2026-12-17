#pragma once

#include "Common.h"

// Medidor de nivel vertical de dos canales (segmentos verde / amarillo / rojo).
class MeterComponent : public juce::Component
{
public:
    MeterComponent() = default;

    // Se llama ~30 veces por segundo con el pico (0..1+) de cada canal desde el último llamado.
    void push (float peakLeft, float peakRight);

    void paint (juce::Graphics&) override;

private:
    float levelL = 0.0f, levelR = 0.0f;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MeterComponent)
};
