#pragma once

#include "Common.h"
#include "DSP/PadFx.h"
#include "SampleData.h"
#include "SampleVoice.h"

struct PadSettings
{
    float gain = 1.0f;       // lineal
    float semitones = 0.0f;  // transposición
    float fineCents = 0.0f;  // afinación fina (centésimas de semitono)
    float pan = 0.0f;        // -1 (izq) .. +1 (der)
    float startFrac = 0.0f;  // inicio de la región (0..1 del sample)
    float endFrac = 1.0f;    // fin de la región (0..1 del sample)
    float attackMs = 0.0f;   // fundido de entrada
    float sustainMs = 0.0f;  // 0 = reproduce toda la región
    bool reverse = false;
    bool audible = true;     // false si el pad está muteado (o hay solos y no es uno de ellos)
    int chokeGroup = 0;      // 0 = sin grupo; 1..8 = grupo de choke
    PadFxParams fx;          // efectos por pad (filtro, saturación, crusher, transient shaper)
};

// Motor del sampler: 32 pads (2 bancos de 16), polifonía, MIDI sample-accurate y efectos por pad.
//
// Hilos:
//  - postSample()           -> hilo de mensajes (cola sin bloqueo hacia audio)
//  - process() y el resto   -> hilo de audio
//  - getPad*() (lecturas)   -> cualquier hilo (atómicos)
class SamplerEngine
{
public:
    static constexpr int numPads = 32;       // 2 bancos de 16 pads
    static constexpr int padsPerBank = 16;
    static constexpr int firstMidiNote = 36; // C1 (36) = pad A1 ... D#2 (51) = A16, E2 (52) = B1 ... G3 (67) = B16
    static constexpr int maxVoices = 32;     // polifonía máxima "audible"
    static constexpr int voiceSlots = 64;    // espacio extra para voces en fundido

    SamplerEngine();

    void prepare (double sampleRate, int maxBlockSize);
    void reset();

    // Envía un cambio de sample al hilo de audio (nullptr = vaciar el pad).
    // Devuelve un número de secuencia (>0) o 0 si la cola está llena.
    uint32_t postSample (int pad, const SampleData* data);

    // Cantidad de cambios ya aplicados por el hilo de audio.
    uint32_t getCommandsApplied() const noexcept { return commandsApplied.load (std::memory_order_acquire); }

    void process (juce::AudioBuffer<float>& buffer, const juce::MidiBuffer& midi,
                  const std::array<PadSettings, numPads>& settings);

    int getPadVoiceCount (int pad) const noexcept { return padVoiceCount[(size_t) pad].load (std::memory_order_relaxed); }
    uint32_t getPadTriggerCount (int pad) const noexcept { return padTriggerCount[(size_t) pad].load (std::memory_order_relaxed); }

private:
    struct Command
    {
        int pad = 0;
        const SampleData* data = nullptr;
    };

    void applyCommands() noexcept;
    void handleMidi (const juce::MidiMessage& m) noexcept;
    void startVoice (int pad, float velocity) noexcept;
    void releaseAllVoices() noexcept;
    void renderSegment (int start, int num) noexcept;

    double hostRate = 44100.0;
    int fadeInSamples = 88;
    int fastReleaseSamples = 132;
    int fxTailSamples = 22050;

    std::array<SampleVoice, voiceSlots> voices;
    std::array<const SampleData*, numPads> padSample {};
    std::array<PadRamp, numPads> ramps;
    std::array<PadSettings, numPads> currentSettings;
    std::array<float, numPads> prevPanL {};
    std::array<float, numPads> prevPanR {};
    std::array<float, numPads> prevPitch {};
    std::array<float, numPads> prevLevel {};
    std::array<float, numPads> levelStart {};
    std::array<float, numPads> levelStep {};
    bool rampsInitialised = false;
    uint64_t noteCounter = 0;

    // Un bus estéreo por pad: las voces se suman acá, luego pasan por los efectos del pad.
    std::array<juce::AudioBuffer<float>, numPads> padBuffers;
    std::array<PadFx, numPads> padFx;
    std::array<bool, numPads> padTouched {};
    std::array<int, numPads> fxTail {};

    // Cola hilo de mensajes -> hilo de audio
    static constexpr int fifoSize = 64;
    juce::AbstractFifo fifo { fifoSize };
    std::array<Command, fifoSize> commands;
    juce::CriticalSection writeLock; // solo entre hilos NO de audio
    uint32_t commandsPosted = 0;
    std::atomic<uint32_t> commandsApplied { 0 };

    // Actividad para la interfaz
    std::array<std::atomic<int>, numPads> padVoiceCount;
    std::array<std::atomic<uint32_t>, numPads> padTriggerCount;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SamplerEngine)
};
