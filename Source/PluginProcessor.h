#pragma once

#include "Common.h"
#include "DSP/SpCharacter.h"
#include "Engine/SamplerEngine.h"

// Información de un pad para mostrar en la interfaz (copia segura).
struct PadInfo
{
    juce::String name;        // nombre a mostrar (nombre propio o, si no hay, el del sample)
    juce::String customName;  // nombre editado por el usuario (puede estar vacío)
    juce::String sampleName;  // nombre del archivo (sin extensión)
    juce::String path;        // ruta completa (puede estar presente aunque falte el archivo)
    bool loaded = false;
    bool missing = false;     // el kit pedía un archivo que no se encontró
    double seconds = 0.0;
    double sampleRate = 0.0;
    int channels = 0;
};

class TongaProcessor : public juce::AudioProcessor
{
public:
    static constexpr int numPads = SamplerEngine::numPads;

    TongaProcessor();
    ~TongaProcessor() override;

    // --- AudioProcessor ---
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "TONGA SP-16"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // --- API para la interfaz (hilo de mensajes) ---
    bool loadSample (int pad, const juce::File& file, juce::String& error);
    void clearPad (int pad);
    PadInfo getPadInfo (int pad) const;
    std::shared_ptr<const SampleData> getPadSample (int pad) const; // para dibujar la waveform
    void purgeRetiredSamples();

    // Nombres y kits
    void setPadName (int pad, const juce::String& newName);
    juce::String getKitName() const;
    bool saveKit (const juce::File& kitFile, juce::String& error);
    bool loadKit (const juce::File& kitFile, juce::String& error, int& missingCount);

    void triggerPad (int pad, float velocity);
    void releasePad (int pad);

    SamplerEngine& getEngine() noexcept { return engine; }

    // Pico de salida desde la última lectura (para el medidor del editor). ch = 0 izq, 1 der.
    float takeOutputPeak (int ch) noexcept { return outputPeak[(size_t) juce::jlimit (0, 1, ch)].exchange (0.0f); }

    static juce::String paramID (int pad, const juce::String& suffix)
    {
        return "pad" + juce::String (pad + 1).paddedLeft ('0', 2) + "_" + suffix;
    }

    static juce::String levelID (int pad)   { return paramID (pad, "level"); }
    static juce::String pitchID (int pad)   { return paramID (pad, "pitch"); }
    static juce::String panID (int pad)     { return paramID (pad, "pan"); }
    static juce::String startID (int pad)   { return paramID (pad, "start"); }
    static juce::String endID (int pad)     { return paramID (pad, "end"); }
    static juce::String attackID (int pad)  { return paramID (pad, "attack"); }
    static juce::String sustainID (int pad) { return paramID (pad, "sustain"); }
    static juce::String reverseID (int pad) { return paramID (pad, "reverse"); }
    static juce::String muteID (int pad)    { return paramID (pad, "mute"); }
    static juce::String soloID (int pad)    { return paramID (pad, "solo"); }
    static juce::String chokeID (int pad)   { return paramID (pad, "choke"); }
    static juce::String fineID (int pad)    { return paramID (pad, "fine"); }
    static juce::String filterModeID (int pad) { return paramID (pad, "fmode"); }
    static juce::String cutoffID (int pad)  { return paramID (pad, "fcut"); }
    static juce::String resonanceID (int pad) { return paramID (pad, "fres"); }
    static juce::String driveID (int pad)   { return paramID (pad, "drive"); }
    static juce::String bitsID (int pad)    { return paramID (pad, "bits"); }
    static juce::String rateID (int pad)    { return paramID (pad, "rate"); }
    static juce::String tsAttackID (int pad) { return paramID (pad, "tsatk"); }
    static juce::String tsSustainID (int pad) { return paramID (pad, "tssus"); }
    static const char* masterID() { return "master"; }
    static const char* spCharacterID() { return "sp_character"; }

    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyboardState; // los clics de los pads entran por acá (thread-safe)

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    struct PadSlot
    {
        std::shared_ptr<const SampleData> data;
        juce::String path;
        juce::String missingName;
        juce::String customName;
    };

    struct Retired
    {
        std::shared_ptr<const SampleData> data;
        uint32_t releaseAfter = 0;
    };

    bool installSample (int pad, std::shared_ptr<const SampleData> data, const juce::String& path,
                        const juce::String& missingName);
    void restorePads (const juce::ValueTree& pads);

    SamplerEngine engine;
    juce::AudioFormatManager formatManager;

    mutable juce::CriticalSection padLock; // nunca se toma en el hilo de audio
    std::array<PadSlot, numPads> slots;
    std::vector<Retired> retired;
    juce::String kitName;

    struct PadParams
    {
        std::atomic<float>* level = nullptr;
        std::atomic<float>* pitch = nullptr;
        std::atomic<float>* pan = nullptr;
        std::atomic<float>* start = nullptr;
        std::atomic<float>* end = nullptr;
        std::atomic<float>* attack = nullptr;
        std::atomic<float>* sustain = nullptr;
        std::atomic<float>* reverse = nullptr;
        std::atomic<float>* mute = nullptr;
        std::atomic<float>* solo = nullptr;
        std::atomic<float>* choke = nullptr;
        std::atomic<float>* fine = nullptr;
        std::atomic<float>* filterMode = nullptr;
        std::atomic<float>* cutoff = nullptr;
        std::atomic<float>* resonance = nullptr;
        std::atomic<float>* drive = nullptr;
        std::atomic<float>* bits = nullptr;
        std::atomic<float>* rate = nullptr;
        std::atomic<float>* tsAttack = nullptr;
        std::atomic<float>* tsSustain = nullptr;
    };

    std::array<PadParams, numPads> padParams;
    std::atomic<float>* masterParam = nullptr;
    std::atomic<float>* spParam = nullptr;
    std::array<std::atomic<float>, 2> outputPeak { { { 0.0f }, { 0.0f } } };
    SpCharacter spCharacter;
    juce::SmoothedValue<float> masterSmoothed;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TongaProcessor)
};
