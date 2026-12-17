#pragma once

#include "Common.h"

// Transient shaper: realza o suaviza el ataque y la cola de un sonido.
// Compara un seguidor de envolvente rápido con uno lento (método diferencial).
class TransientShaper
{
public:
    void prepare (double sampleRate) noexcept;
    void reset() noexcept;

    // attack / sustain en -1..+1 (hasta ±12 dB)
    void setAmounts (float attack, float sustain) noexcept { attackAmount = attack; sustainAmount = sustain; }
    bool isActive() const noexcept { return std::abs (attackAmount) > 0.005f || std::abs (sustainAmount) > 0.005f; }

    void process (float* left, float* right, int numSamples) noexcept;

private:
    float attackAmount = 0.0f, sustainAmount = 0.0f;
    float fastEnv = 0.0f, slowEnv = 0.0f, gain = 1.0f;
    float fastAtk = 0.0f, fastRel = 0.0f, slowAtk = 0.0f, slowRel = 0.0f, gainCoef = 0.0f;
};
