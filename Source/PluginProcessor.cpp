#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    constexpr float minDb = -60.0f;

    float dbToGain (float db)
    {
        return db <= minDb + 0.05f ? 0.0f : juce::Decibels::decibelsToGain (db);
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout TongaProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { masterID(), 1 }, "Master Volume",
        juce::NormalisableRange<float> (minDb, 6.0f, 0.1f), -6.0f,
        juce::AudioParameterFloatAttributes().withLabel ("dB")));

    for (int i = 0; i < numPads; ++i)
    {
        const auto n = juce::String (i + 1);

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { levelID (i), 1 }, "Pad " + n + " Level",
            juce::NormalisableRange<float> (minDb, 6.0f, 0.1f), 0.0f,
            juce::AudioParameterFloatAttributes().withLabel ("dB")));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { pitchID (i), 1 }, "Pad " + n + " Pitch",
            juce::NormalisableRange<float> (-24.0f, 24.0f, 0.01f), 0.0f,
            juce::AudioParameterFloatAttributes().withLabel ("st")));
    }

    return layout;
}

TongaProcessor::TongaProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "TongaSP16", createLayout())
{
    formatManager.registerBasicFormats();

    masterParam = apvts.getRawParameterValue (masterID());

    for (int i = 0; i < numPads; ++i)
    {
        levelParams[(size_t) i] = apvts.getRawParameterValue (levelID (i));
        pitchParams[(size_t) i] = apvts.getRawParameterValue (pitchID (i));
    }
}

TongaProcessor::~TongaProcessor() = default;

void TongaProcessor::prepareToPlay (double sampleRate, int)
{
    engine.prepare (sampleRate);
    masterSmoothed.reset (sampleRate, 0.02);
    masterSmoothed.setCurrentAndTargetValue (dbToGain (masterParam->load()));
}

void TongaProcessor::releaseResources()
{
}

bool TongaProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        && layouts.getMainInputChannelSet().isDisabled();
}

void TongaProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    buffer.clear();

    // Clics de la interfaz -> MIDI (el motor no distingue el origen).
    keyboardState.processNextMidiBuffer (midi, 0, numSamples, true);

    std::array<PadSettings, numPads> settings;

    for (size_t i = 0; i < (size_t) numPads; ++i)
    {
        settings[i].gain = dbToGain (levelParams[i]->load());
        settings[i].semitones = pitchParams[i]->load();
    }

    engine.process (buffer, midi, settings);

    // Volumen general con suavizado.
    masterSmoothed.setTargetValue (dbToGain (masterParam->load()));
    const int numChannels = buffer.getNumChannels();

    for (int i = 0; i < numSamples; ++i)
    {
        const float g = masterSmoothed.getNextValue();

        for (int ch = 0; ch < numChannels; ++ch)
            buffer.getWritePointer (ch)[i] *= g;
    }

    midi.clear();
}

juce::AudioProcessorEditor* TongaProcessor::createEditor()
{
    return new TongaEditor (*this);
}

// ---------------------------------------------------------------------------
// Samples
// ---------------------------------------------------------------------------
bool TongaProcessor::installSample (int pad, std::shared_ptr<const SampleData> data,
                                    const juce::String& path, const juce::String& missingName)
{
    if (pad < 0 || pad >= numPads)
        return false;

    const juce::ScopedLock sl (padLock);
    purgeRetiredSamples();

    const uint32_t seq = engine.postSample (pad, data.get());

    if (seq == 0)
        return false; // cola llena (no debería pasar)

    auto& slot = slots[(size_t) pad];

    // El sample anterior se libera recién cuando el hilo de audio confirma el cambio.
    if (slot.data != nullptr)
        retired.push_back ({ std::move (slot.data), seq });

    slot.data = std::move (data);
    slot.path = path;
    slot.missingName = missingName;
    return true;
}

bool TongaProcessor::loadSample (int pad, const juce::File& file, juce::String& error)
{
    auto data = SampleData::loadFromFile (formatManager, file, error);

    if (data == nullptr)
        return false;

    if (! installSample (pad, std::move (data), file.getFullPathName(), {}))
    {
        error = "The engine is busy, try again.";
        return false;
    }

    return true;
}

void TongaProcessor::clearPad (int pad)
{
    installSample (pad, nullptr, {}, {});
}

PadInfo TongaProcessor::getPadInfo (int pad) const
{
    PadInfo info;

    if (pad < 0 || pad >= numPads)
        return info;

    const juce::ScopedLock sl (padLock);
    const auto& slot = slots[(size_t) pad];

    info.path = slot.path;

    if (slot.data != nullptr)
    {
        info.loaded = true;
        info.name = slot.data->getName();
        info.seconds = slot.data->getDurationSeconds();
        info.sampleRate = slot.data->getSampleRate();
        info.channels = slot.data->getNumChannels();
    }
    else if (slot.missingName.isNotEmpty())
    {
        info.missing = true;
        info.name = slot.missingName;
    }

    return info;
}

void TongaProcessor::purgeRetiredSamples()
{
    const juce::ScopedLock sl (padLock);
    const auto applied = engine.getCommandsApplied();

    retired.erase (std::remove_if (retired.begin(), retired.end(),
                                   [applied] (const Retired& r) { return (int32_t) (applied - r.releaseAfter) >= 0; }),
                   retired.end());
}

void TongaProcessor::triggerPad (int pad, float velocity)
{
    if (pad >= 0 && pad < numPads)
        keyboardState.noteOn (1, SamplerEngine::firstMidiNote + pad, juce::jlimit (0.01f, 1.0f, velocity));
}

void TongaProcessor::releasePad (int pad)
{
    if (pad >= 0 && pad < numPads)
        keyboardState.noteOff (1, SamplerEngine::firstMidiNote + pad, 0.0f);
}

// ---------------------------------------------------------------------------
// Estado (parámetros + rutas de los samples)
// ---------------------------------------------------------------------------
void TongaProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();

    while (state.getChildWithName ("PADS").isValid())
        state.removeChild (state.getChildWithName ("PADS"), nullptr);

    juce::ValueTree pads ("PADS");

    {
        const juce::ScopedLock sl (padLock);

        for (int i = 0; i < numPads; ++i)
        {
            const auto& path = slots[(size_t) i].path;

            if (path.isNotEmpty())
            {
                juce::ValueTree p ("PAD");
                p.setProperty ("index", i, nullptr);
                p.setProperty ("path", path, nullptr);
                pads.addChild (p, -1, nullptr);
            }
        }
    }

    state.addChild (pads, -1, nullptr);

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void TongaProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));

    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return;

    auto tree = juce::ValueTree::fromXml (*xml);
    auto pads = tree.getChildWithName ("PADS");

    if (pads.isValid())
        tree.removeChild (pads, nullptr);

    apvts.replaceState (tree);
    restorePads (pads);
}

void TongaProcessor::restorePads (const juce::ValueTree& pads)
{
    for (int i = 0; i < numPads; ++i)
    {
        juce::String path;

        for (const auto& child : pads)
            if ((int) child.getProperty ("index", -1) == i)
                path = child.getProperty ("path").toString();

        if (path.isEmpty())
        {
            clearPad (i);
            continue;
        }

        const juce::File file (path);
        juce::String error;

        if (! (file.existsAsFile() && loadSample (i, file, error)))
        {
            // Falta el archivo: el pad queda vacío pero recordamos la ruta
            // (si el archivo reaparece, se recupera al volver a abrir el proyecto).
            installSample (i, nullptr, path, file.getFileNameWithoutExtension());
        }
    }
}

// Punto de entrada que usa JUCE para crear el plugin.
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new TongaProcessor();
}
