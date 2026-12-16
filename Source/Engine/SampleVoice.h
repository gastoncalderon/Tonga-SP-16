#pragma once

#include "Common.h"
#include "SampleData.h"

// Rampa de parámetros de un pad dentro de un bloque de audio.
// valor(t) = valor0 + paso * t   (t = muestra dentro del bloque)
struct PadRamp
{
    float gainL0 = 1.0f, gainLStep = 0.0f; // nivel * pan (canal izquierdo)
    float gainR0 = 1.0f, gainRStep = 0.0f; // nivel * pan (canal derecho)
    float pitch0 = 1.0f, pitchStep = 0.0f; // factor de velocidad (2^(st/12))
};

// Parámetros que se "congelan" al disparar la voz.
struct VoiceParams
{
    int startFrame = 0;     // primer frame reproducido
    int endFrame = 0;       // frame final (exclusivo)
    bool reverse = false;
    int attackSamples = 0;  // fundido de entrada (en muestras del host)
    int sustainSamples = 0; // 0 = reproduce toda la región; >0 = corta tras ese tiempo
};

// Una voz reproduce una región de un sample (one-shot) con interpolación lineal.
// Todo su código es seguro para el hilo de audio: sin asignaciones ni bloqueos.
class SampleVoice
{
public:
    void start (const SampleData* sampleToPlay, int padIndex, float velocity,
                double hostSampleRate, uint64_t startOrder,
                int minFadeInSamples, int releaseSamples, const VoiceParams& params) noexcept;

    // Fundido rápido de salida (evita clicks al robar voces / all notes off).
    void startRelease (int fadeOutSamples) noexcept;
    void kill() noexcept { active = false; }

    bool isActive() const noexcept { return active; }
    bool isReleasing() const noexcept { return releasing; }
    int getPad() const noexcept { return pad; }
    uint64_t getOrder() const noexcept { return order; }

    // Suma (no reemplaza) su salida en "out".
    void render (juce::AudioBuffer<float>& out, int startSample, int numSamples,
                 int blockOffset, const PadRamp& ramp) noexcept;

private:
    static constexpr float tailFrames = 64.0f; // fundido al final de la región

    const SampleData* data = nullptr;
    bool active = false;
    bool releasing = false;
    int pad = 0;
    uint64_t order = 0;

    double position = 0.0;
    double srRatio = 1.0;
    float velocityGain = 1.0f;

    int regionStart = 0, regionEnd = 0;
    bool reverse = false;
    int sustainSamples = 0;
    int age = 0;
    int defaultRelease = 132;

    float fadeIn = 1.0f, fadeInStep = 0.0f;
    float relGain = 1.0f, relStep = 0.0f;
};
