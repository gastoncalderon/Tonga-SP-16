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

    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { spCharacterID(), 1 }, "SP Character", false));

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

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { panID (i), 1 }, "Pad " + n + " Pan",
            juce::NormalisableRange<float> (-1.0f, 1.0f, 0.01f), 0.0f));

        // Start / End: fracción del sample (0..1). Edición no destructiva.
        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { startID (i), 1 }, "Pad " + n + " Start",
            juce::NormalisableRange<float> (0.0f, 1.0f), 0.0f));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { endID (i), 1 }, "Pad " + n + " End",
            juce::NormalisableRange<float> (0.0f, 1.0f), 1.0f));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { attackID (i), 1 }, "Pad " + n + " Attack",
            juce::NormalisableRange<float> (0.0f, 2000.0f, 0.1f, 0.4f), 0.0f,
            juce::AudioParameterFloatAttributes().withLabel ("ms")));

        // Sustain: 0 = el sample suena completo; >0 = se corta tras ese tiempo.
        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { sustainID (i), 1 }, "Pad " + n + " Sustain",
            juce::NormalisableRange<float> (0.0f, 5000.0f, 1.0f, 0.4f), 0.0f,
            juce::AudioParameterFloatAttributes().withLabel ("ms")));

        layout.add (std::make_unique<juce::AudioParameterBool> (
            juce::ParameterID { reverseID (i), 1 }, "Pad " + n + " Reverse", false));

        layout.add (std::make_unique<juce::AudioParameterBool> (
            juce::ParameterID { muteID (i), 1 }, "Pad " + n + " Mute", false));

        layout.add (std::make_unique<juce::AudioParameterBool> (
            juce::ParameterID { soloID (i), 1 }, "Pad " + n + " Solo", false));

        // Choke: 0 = OFF, 1..8 = grupo. Los pads del mismo grupo se cortan entre sí.
        layout.add (std::make_unique<juce::AudioParameterChoice> (
            juce::ParameterID { chokeID (i), 1 }, "Pad " + n + " Choke",
            juce::StringArray { "OFF", "1", "2", "3", "4", "5", "6", "7", "8" }, 0));

        // --- Etapa 4: DSP por pad ---
        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { fineID (i), 1 }, "Pad " + n + " Fine Tune",
            juce::NormalisableRange<float> (-50.0f, 50.0f, 0.1f), 0.0f,
            juce::AudioParameterFloatAttributes().withLabel ("ct")));

        layout.add (std::make_unique<juce::AudioParameterChoice> (
            juce::ParameterID { filterModeID (i), 1 }, "Pad " + n + " Filter Mode",
            juce::StringArray { "OFF", "LPF", "HPF" }, 0));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { cutoffID (i), 1 }, "Pad " + n + " Filter Cutoff",
            juce::NormalisableRange<float> (20.0f, 20000.0f, 1.0f, 0.3f), 1000.0f,
            juce::AudioParameterFloatAttributes().withLabel ("Hz")));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { resonanceID (i), 1 }, "Pad " + n + " Filter Resonance",
            juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.0f));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { driveID (i), 1 }, "Pad " + n + " Saturation",
            juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.0f));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { bitsID (i), 1 }, "Pad " + n + " Bit Depth",
            juce::NormalisableRange<float> (4.0f, 16.0f, 0.1f), 16.0f,
            juce::AudioParameterFloatAttributes().withLabel ("bit")));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { rateID (i), 1 }, "Pad " + n + " Sample Rate Reduction",
            juce::NormalisableRange<float> (1.0f, 32.0f, 0.1f, 0.5f), 1.0f));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { tsAttackID (i), 1 }, "Pad " + n + " Transient Attack",
            juce::NormalisableRange<float> (-1.0f, 1.0f, 0.01f), 0.0f));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { tsSustainID (i), 1 }, "Pad " + n + " Transient Sustain",
            juce::NormalisableRange<float> (-1.0f, 1.0f, 0.01f), 0.0f));
    }

    return layout;
}

TongaProcessor::TongaProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "TongaSP16", createLayout())
{
    formatManager.registerBasicFormats();

    masterParam = apvts.getRawParameterValue (masterID());
    spParam = apvts.getRawParameterValue (spCharacterID());

    for (int i = 0; i < numPads; ++i)
    {
        auto& pp = padParams[(size_t) i];
        pp.level   = apvts.getRawParameterValue (levelID (i));
        pp.pitch   = apvts.getRawParameterValue (pitchID (i));
        pp.pan     = apvts.getRawParameterValue (panID (i));
        pp.start   = apvts.getRawParameterValue (startID (i));
        pp.end     = apvts.getRawParameterValue (endID (i));
        pp.attack  = apvts.getRawParameterValue (attackID (i));
        pp.sustain = apvts.getRawParameterValue (sustainID (i));
        pp.reverse = apvts.getRawParameterValue (reverseID (i));
        pp.mute    = apvts.getRawParameterValue (muteID (i));
        pp.solo    = apvts.getRawParameterValue (soloID (i));
        pp.choke   = apvts.getRawParameterValue (chokeID (i));
        pp.fine       = apvts.getRawParameterValue (fineID (i));
        pp.filterMode = apvts.getRawParameterValue (filterModeID (i));
        pp.cutoff     = apvts.getRawParameterValue (cutoffID (i));
        pp.resonance  = apvts.getRawParameterValue (resonanceID (i));
        pp.drive      = apvts.getRawParameterValue (driveID (i));
        pp.bits       = apvts.getRawParameterValue (bitsID (i));
        pp.rate       = apvts.getRawParameterValue (rateID (i));
        pp.tsAttack   = apvts.getRawParameterValue (tsAttackID (i));
        pp.tsSustain  = apvts.getRawParameterValue (tsSustainID (i));
    }
}

TongaProcessor::~TongaProcessor() = default;

void TongaProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, samplesPerBlock);
    spCharacter.prepare (sampleRate);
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

    bool anySolo = false;
    for (const auto& pp : padParams)
        anySolo = anySolo || pp.solo->load() >= 0.5f;

    for (size_t i = 0; i < (size_t) numPads; ++i)
    {
        const auto& pp = padParams[i];
        settings[i].gain = dbToGain (pp.level->load());
        settings[i].semitones = pp.pitch->load();
        settings[i].pan = pp.pan->load();
        settings[i].startFrac = pp.start->load();
        settings[i].endFrac = pp.end->load();
        settings[i].attackMs = pp.attack->load();
        settings[i].sustainMs = pp.sustain->load();
        settings[i].reverse = pp.reverse->load() >= 0.5f;
        settings[i].audible = pp.mute->load() < 0.5f && (! anySolo || pp.solo->load() >= 0.5f);
        settings[i].chokeGroup = juce::jlimit (0, 8, (int) std::lround (pp.choke->load()));
        settings[i].fineCents = pp.fine->load();

        auto& fx = settings[i].fx;
        fx.filterMode = juce::jlimit (0, 2, (int) std::lround (pp.filterMode->load()));
        fx.cutoff = pp.cutoff->load();
        fx.resonance = pp.resonance->load();
        fx.drive = pp.drive->load();
        fx.bits = pp.bits->load();
        fx.rateFactor = pp.rate->load();
        fx.tsAttack = pp.tsAttack->load();
        fx.tsSustain = pp.tsSustain->load();
    }

    engine.process (buffer, midi, settings);

    // Carácter SP (12 bits / 26 kHz) en el bus master
    spCharacter.setEnabled (spParam->load() >= 0.5f);
    spCharacter.process (buffer, numSamples);

    // Volumen general con suavizado.
    masterSmoothed.setTargetValue (dbToGain (masterParam->load()));
    const int numChannels = buffer.getNumChannels();

    for (int i = 0; i < numSamples; ++i)
    {
        const float g = masterSmoothed.getNextValue();

        for (int ch = 0; ch < numChannels; ++ch)
            buffer.getWritePointer (ch)[i] *= g;
    }

    // Pico de salida para el medidor del editor
    for (int ch = 0; ch < juce::jmin (2, numChannels); ++ch)
    {
        const float p = buffer.getMagnitude (ch, 0, numSamples);

        if (p > outputPeak[(size_t) ch].load (std::memory_order_relaxed))
            outputPeak[(size_t) ch].store (p, std::memory_order_relaxed);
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

    setPadName (pad, {}); // el nombre vuelve a seguir al archivo
    return true;
}

void TongaProcessor::clearPad (int pad)
{
    installSample (pad, nullptr, {}, {});
    setPadName (pad, {});
}

PadInfo TongaProcessor::getPadInfo (int pad) const
{
    PadInfo info;

    if (pad < 0 || pad >= numPads)
        return info;

    const juce::ScopedLock sl (padLock);
    const auto& slot = slots[(size_t) pad];

    info.path = slot.path;
    info.customName = slot.customName;

    if (slot.data != nullptr)
    {
        info.loaded = true;
        info.sampleName = slot.data->getName();
        info.name = slot.customName.isNotEmpty() ? slot.customName : info.sampleName;
        info.seconds = slot.data->getDurationSeconds();
        info.sampleRate = slot.data->getSampleRate();
        info.channels = slot.data->getNumChannels();
    }
    else if (slot.missingName.isNotEmpty())
    {
        info.missing = true;
        info.sampleName = slot.missingName;
        info.name = slot.customName.isNotEmpty() ? slot.customName : slot.missingName;
    }
    else
    {
        info.name = slot.customName;
    }

    return info;
}

std::shared_ptr<const SampleData> TongaProcessor::getPadSample (int pad) const
{
    if (pad < 0 || pad >= numPads)
        return nullptr;

    const juce::ScopedLock sl (padLock);
    return slots[(size_t) pad].data;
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
        pads.setProperty ("kitName", kitName, nullptr);

        for (int i = 0; i < numPads; ++i)
        {
            const auto& path = slots[(size_t) i].path;
            const auto& customName = slots[(size_t) i].customName;

            if (path.isNotEmpty() || customName.isNotEmpty())
            {
                juce::ValueTree p ("PAD");
                p.setProperty ("index", i, nullptr);
                p.setProperty ("path", path, nullptr);
                p.setProperty ("name", customName, nullptr);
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
    {
        const juce::ScopedLock sl (padLock);
        kitName = pads.getProperty ("kitName").toString();
    }

    for (int i = 0; i < numPads; ++i)
    {
        juce::String path, name;

        for (const auto& child : pads)
            if ((int) child.getProperty ("index", -1) == i)
            {
                path = child.getProperty ("path").toString();
                name = child.getProperty ("name").toString();
            }

        if (path.isEmpty())
        {
            clearPad (i);
        }
        else
        {
            const juce::File file (path);
            juce::String error;

            if (! (file.existsAsFile() && loadSample (i, file, error)))
            {
                // Falta el archivo: el pad queda vacío pero recordamos la ruta
                // (si el archivo reaparece, se recupera al volver a abrir el proyecto).
                installSample (i, nullptr, path, file.getFileNameWithoutExtension());
            }
        }

        setPadName (i, name);
    }
}

// ---------------------------------------------------------------------------
// Nombres y kits
// ---------------------------------------------------------------------------
void TongaProcessor::setPadName (int pad, const juce::String& newName)
{
    if (pad < 0 || pad >= numPads)
        return;

    const juce::ScopedLock sl (padLock);
    slots[(size_t) pad].customName = newName.trim().substring (0, 24);
}

juce::String TongaProcessor::getKitName() const
{
    const juce::ScopedLock sl (padLock);
    return kitName;
}

namespace
{
    const char* const kitParamSuffixes[] = { "level", "pitch", "pan", "start", "end", "attack",
                                             "sustain", "reverse", "mute", "solo", "choke",
                                             "fine", "fmode", "fcut", "fres", "drive", "bits", "rate",
                                             "tsatk", "tssus" };
}

// Un kit es un archivo .tongakit (XML) con los parámetros y nombres de los 16 pads.
// Al guardar, los samples se copian a la carpeta "<kit>_samples" junto al kit, así el kit
// se puede mover a otra PC. Al cargar se busca primero la copia relativa y después la ruta original.
bool TongaProcessor::saveKit (const juce::File& kitFile, juce::String& error)
{
    const auto dir = kitFile.getParentDirectory();
    const auto stem = kitFile.getFileNameWithoutExtension();
    const auto samplesDir = dir.getChildFile (stem + "_samples");

    juce::XmlElement kit ("TongaKit");
    kit.setAttribute ("version", 1);
    kit.setAttribute ("name", stem);

    for (int i = 0; i < numPads; ++i)
    {
        std::shared_ptr<const SampleData> data;
        juce::String path, customName;

        {
            const juce::ScopedLock sl (padLock);
            data = slots[(size_t) i].data;
            path = slots[(size_t) i].path;
            customName = slots[(size_t) i].customName;
        }

        auto* e = kit.createNewChildElement ("Pad");
        e->setAttribute ("index", i);
        e->setAttribute ("name", customName);

        for (auto* suffix : kitParamSuffixes)
            if (auto* p = apvts.getParameter (paramID (i, suffix)))
                e->setAttribute (suffix, (double) p->convertFrom0to1 (p->getValue()));

        if (path.isNotEmpty())
        {
            const juce::File src (path);
            juce::String rel;

            if (data != nullptr && src.existsAsFile())
            {
                const auto dest = samplesDir.getChildFile ("pad" + juce::String (i + 1).paddedLeft ('0', 2)
                                                           + "_" + src.getFileName());

                if (samplesDir.exists() || samplesDir.createDirectory().wasOk())
                    if (src.copyFileTo (dest))
                        rel = dest.getRelativePathFrom (dir).replaceCharacter ('\\', '/');
            }

            e->setAttribute ("sampleRel", rel);
            e->setAttribute ("sampleAbs", path);
        }
    }

    if (! kit.writeTo (kitFile))
    {
        error = "Could not write the kit file.";
        return false;
    }

    const juce::ScopedLock sl (padLock);
    kitName = stem;
    return true;
}

bool TongaProcessor::loadKit (const juce::File& kitFile, juce::String& error, int& missingCount)
{
    missingCount = 0;

    std::unique_ptr<juce::XmlElement> xml (juce::XmlDocument::parse (kitFile));

    if (xml == nullptr || ! xml->hasTagName ("TongaKit"))
    {
        error = "This is not a valid TONGA kit file.";
        return false;
    }

    const auto dir = kitFile.getParentDirectory();

    for (int i = 0; i < numPads; ++i)
    {
        const juce::XmlElement* e = nullptr;

        for (auto* child : xml->getChildWithTagNameIterator ("Pad"))
            if (child->getIntAttribute ("index", -1) == i)
                e = child;

        // Parámetros (si el kit no trae ese pad, vuelven a su valor por defecto)
        for (auto* suffix : kitParamSuffixes)
        {
            if (auto* p = apvts.getParameter (paramID (i, suffix)))
            {
                const float def = p->convertFrom0to1 (p->getDefaultValue());
                const float v = e != nullptr ? (float) e->getDoubleAttribute (suffix, (double) def) : def;
                p->setValueNotifyingHost (p->convertTo0to1 (v));
            }
        }

        const auto rel = e != nullptr ? e->getStringAttribute ("sampleRel") : juce::String();
        const auto abs = e != nullptr ? e->getStringAttribute ("sampleAbs") : juce::String();
        const auto name = e != nullptr ? e->getStringAttribute ("name") : juce::String();

        if (rel.isEmpty() && abs.isEmpty())
        {
            clearPad (i);
        }
        else
        {
            juce::File found;

            if (rel.isNotEmpty() && dir.getChildFile (rel).existsAsFile())
                found = dir.getChildFile (rel);
            else if (abs.isNotEmpty() && juce::File (abs).existsAsFile())
                found = juce::File (abs);

            juce::String loadError;

            if (found == juce::File() || ! loadSample (i, found, loadError))
            {
                // No se encontró: el pad queda marcado como MISSING, el resto del kit carga igual.
                ++missingCount;
                const auto wanted = rel.isNotEmpty() ? dir.getChildFile (rel).getFullPathName() : abs;
                installSample (i, nullptr, wanted, juce::File (wanted).getFileNameWithoutExtension());
            }
        }

        setPadName (i, name);
    }

    const juce::ScopedLock sl (padLock);
    kitName = kitFile.getFileNameWithoutExtension();
    return true;
}

// Punto de entrada que usa JUCE para crear el plugin.
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new TongaProcessor();
}
