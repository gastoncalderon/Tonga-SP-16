#pragma once

#include "Common.h"

// Bitcrusher + reducción de sample rate (sample & hold), estéreo.
class Crusher
{
public:
    void reset() noexcept;

    // bits: 4..16 (>= 16 = sin cuantizar) | rateFactor: 1 = sin reducción, 4 = un cuarto de sample rate
    void setParameters (float bits, float rateFactor) noexcept;
    bool isActive() const noexcept { return bitsOn || rateOn; }

    void process (float* left, float* right, int numSamples) noexcept;

private:
    bool bitsOn = false, rateOn = false;
    float levels = 32768.0f, invLevels = 1.0f / 32768.0f;
    float factor = 1.0f, phase = 1.0f, heldL = 0.0f, heldR = 0.0f;
};
