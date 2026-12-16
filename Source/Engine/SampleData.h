#pragma once

#include "Common.h"

// Un sample cargado en memoria (inmutable una vez creado).
// Se crea en el hilo de mensajes; el hilo de audio solo lo lee.
class SampleData
{
public:
    static constexpr double maxSeconds = 120.0;

    SampleData (juce::AudioBuffer<float>&& bufferToOwn, double rate, const juce::File& sourceFile);

    // Devuelve nullptr y completa "error" si no se pudo cargar.
    static std::shared_ptr<const SampleData> loadFromFile (juce::AudioFormatManager& formats,
                                                           const juce::File& file,
                                                           juce::String& error);

    const juce::AudioBuffer<float>& getBuffer() const noexcept { return buffer; }
    int getNumFrames() const noexcept { return buffer.getNumSamples(); }
    int getNumChannels() const noexcept { return buffer.getNumChannels(); }
    double getSampleRate() const noexcept { return sampleRate; }
    double getDurationSeconds() const noexcept { return sampleRate > 0.0 ? getNumFrames() / sampleRate : 0.0; }
    const juce::File& getFile() const noexcept { return file; }
    juce::String getName() const { return file.getFileNameWithoutExtension(); }

private:
    juce::AudioBuffer<float> buffer;
    double sampleRate = 44100.0;
    juce::File file;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SampleData)
};
