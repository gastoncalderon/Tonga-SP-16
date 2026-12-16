#pragma once

#include "Common.h"
#include "Engine/SamplerEngine.h"

// Información de un pad para mostrar en la interfaz (copia segura).
struct PadInfo
{
    juce::String name;        // nombre del sample (sin extensión)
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
    void purgeRetiredSamples();

    void triggerPad (int pad, float velocity);
    void releasePad (int pad);

    SamplerEngine& getEngine() noexcept { return engine; }

    static juce::String levelID (int pad) { return "pad" + juce::String (pad + 1).paddedLeft ('0', 2) + "_level"; }
    static juce::String pitchID (int pad) { return "pad" + juce::String (pad + 1).paddedLeft ('0', 2) + "_pitch"; }
    static const char* masterID() { return "master"; }

    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyboardState; // los clics de los pads entran por acá (thread-safe)

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    struct PadSlot
    {
        std::shared_ptr<const SampleData> data;
        juce::String path;
        juce::String missingName;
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

    std::array<std::atomic<float>*, numPads> levelParams {};
    std::array<std::atomic<float>*, numPads> pitchParams {};
    std::atomic<float>* masterParam = nullptr;
    juce::SmoothedValue<float> masterSmoothed;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TongaProcessor)
};
