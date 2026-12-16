#include "SampleData.h"

SampleData::SampleData (juce::AudioBuffer<float>&& bufferToOwn, double rate, const juce::File& sourceFile)
    : buffer (std::move (bufferToOwn)), sampleRate (rate), file (sourceFile)
{
}

std::shared_ptr<const SampleData> SampleData::loadFromFile (juce::AudioFormatManager& formats,
                                                            const juce::File& file,
                                                            juce::String& error)
{
    if (! file.existsAsFile())
    {
        error = "The file does not exist.";
        return nullptr;
    }

    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));

    if (reader == nullptr)
    {
        error = "Unsupported or unreadable audio file (use WAV or AIFF).";
        return nullptr;
    }

    if (reader->lengthInSamples <= 0 || reader->sampleRate <= 0.0)
    {
        error = "The file contains no audio.";
        return nullptr;
    }

    if (static_cast<double> (reader->lengthInSamples) > reader->sampleRate * maxSeconds)
    {
        error = "The sample is too long (maximum " + juce::String ((int) maxSeconds) + " seconds).";
        return nullptr;
    }

    // Solo guardamos 1 o 2 canales (mono o estéreo).
    const int numChannels = juce::jlimit (1, 2, (int) reader->numChannels);
    const int numFrames = (int) reader->lengthInSamples;

    juce::AudioBuffer<float> data (numChannels, numFrames);
    data.clear();

    if (! reader->read (&data, 0, numFrames, 0, true, numChannels > 1))
    {
        error = "Error while reading the audio data.";
        return nullptr;
    }

    return std::make_shared<const SampleData> (std::move (data), reader->sampleRate, file);
}
