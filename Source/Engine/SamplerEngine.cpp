#include "SamplerEngine.h"

SamplerEngine::SamplerEngine()
{
    for (auto& c : padVoiceCount)   c.store (0);
    for (auto& c : padTriggerCount) c.store (0);
    for (auto& g : prevGainL)       g = 1.0f;
    for (auto& g : prevGainR)       g = 1.0f;
    for (auto& p : prevPitch)       p = 1.0f;
    for (auto& r : ramps)           r = PadRamp();
}

void SamplerEngine::prepare (double sampleRate)
{
    hostRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    fadeInSamples = juce::jmax (1, (int) (hostRate * 0.002));       // 2 ms
    fastReleaseSamples = juce::jmax (1, (int) (hostRate * 0.003));  // 3 ms
    reset();
}

void SamplerEngine::reset()
{
    for (auto& v : voices)
        v.kill();

    rampsInitialised = false;

    for (auto& c : padVoiceCount)
        c.store (0);
}

uint32_t SamplerEngine::postSample (int pad, const SampleData* data)
{
    if (pad < 0 || pad >= numPads)
        return 0;

    const juce::ScopedLock sl (writeLock);

    if (fifo.getFreeSpace() < 1)
        return 0;

    int start1, size1, start2, size2;
    fifo.prepareToWrite (1, start1, size1, start2, size2);
    commands[(size_t) start1] = { pad, data };
    fifo.finishedWrite (1);

    return ++commandsPosted;
}

void SamplerEngine::applyCommands() noexcept
{
    const int ready = fifo.getNumReady();

    if (ready <= 0)
        return;

    int start1, size1, start2, size2;
    fifo.prepareToRead (ready, start1, size1, start2, size2);

    auto apply = [this] (const Command& c)
    {
        // Matamos las voces de ese pad: el sample viejo puede liberarse
        // en cuanto se confirme este comando.
        for (auto& v : voices)
            if (v.isActive() && v.getPad() == c.pad)
                v.kill();

        padSample[(size_t) c.pad] = c.data;
        commandsApplied.fetch_add (1, std::memory_order_release);
    };

    for (int i = 0; i < size1; ++i) apply (commands[(size_t) (start1 + i)]);
    for (int i = 0; i < size2; ++i) apply (commands[(size_t) (start2 + i)]);

    fifo.finishedRead (size1 + size2);
}

void SamplerEngine::startVoice (int pad, float velocity) noexcept
{
    const SampleData* data = padSample[(size_t) pad];

    if (data == nullptr || data->getNumFrames() <= 0)
        return;

    const auto& s = currentSettings[(size_t) pad];

    if (! s.audible)
        return; // pad muteado: no dispara

    // Choke: una nota de este pad corta (con fundido) a los demás pads de su grupo.
    if (s.chokeGroup > 0)
        for (auto& v : voices)
            if (v.isActive() && ! v.isReleasing() && v.getPad() != pad
                && currentSettings[(size_t) v.getPad()].chokeGroup == s.chokeGroup)
                v.startRelease (fastReleaseSamples);

    int audible = 0;
    SampleVoice* oldestAudible = nullptr;
    SampleVoice* oldestAny = nullptr;
    SampleVoice* freeSlot = nullptr;

    for (auto& v : voices)
    {
        if (! v.isActive())
        {
            if (freeSlot == nullptr)
                freeSlot = &v;
            continue;
        }

        if (oldestAny == nullptr || v.getOrder() < oldestAny->getOrder())
            oldestAny = &v;

        if (! v.isReleasing())
        {
            ++audible;
            if (oldestAudible == nullptr || v.getOrder() < oldestAudible->getOrder())
                oldestAudible = &v;
        }
    }

    // Robo de voz con fundido corto para no generar clicks.
    if (audible >= maxVoices && oldestAudible != nullptr)
        oldestAudible->startRelease (fastReleaseSamples);

    if (freeSlot == nullptr)
        freeSlot = oldestAny; // caso extremo: robo duro

    if (freeSlot == nullptr)
        return;

    // Región, dirección y envolvente se fijan al disparar.
    const int len = data->getNumFrames();

    VoiceParams vp;
    vp.startFrame = juce::jlimit (0, len - 1, (int) std::floor (s.startFrac * (float) len));
    vp.endFrame = juce::jlimit (vp.startFrame + 1, len, (int) std::ceil (s.endFrac * (float) len));
    vp.reverse = s.reverse;
    vp.attackSamples = (int) ((double) juce::jmax (0.0f, s.attackMs) * 0.001 * hostRate);
    vp.sustainSamples = s.sustainMs > 0.5f ? (int) ((double) s.sustainMs * 0.001 * hostRate) : 0;

    freeSlot->start (data, pad, juce::jlimit (0.0f, 1.0f, velocity), hostRate, ++noteCounter,
                     fadeInSamples, fastReleaseSamples, vp);
    padTriggerCount[(size_t) pad].fetch_add (1, std::memory_order_relaxed);
}

void SamplerEngine::releaseAllVoices() noexcept
{
    for (auto& v : voices)
        v.startRelease (fastReleaseSamples);
}

void SamplerEngine::handleMidi (const juce::MidiMessage& m) noexcept
{
    if (m.isNoteOn())
    {
        const int pad = m.getNoteNumber() - firstMidiNote;

        if (pad >= 0 && pad < numPads)
            startVoice (pad, m.getFloatVelocity());
    }
    else if (m.isAllNotesOff() || m.isAllSoundOff())
    {
        releaseAllVoices();
    }
}

void SamplerEngine::renderSegment (juce::AudioBuffer<float>& buffer, int start, int num) noexcept
{
    for (auto& v : voices)
        if (v.isActive())
            v.render (buffer, start, num, start, ramps[(size_t) v.getPad()]);
}

void SamplerEngine::process (juce::AudioBuffer<float>& buffer, const juce::MidiBuffer& midi,
                             const std::array<PadSettings, numPads>& settings)
{
    applyCommands();

    const int n = buffer.getNumSamples();

    if (n <= 0 || buffer.getNumChannels() <= 0)
        return;

    // Rampas lineales de ganancia (con pan de potencia constante) y pitch a lo largo del bloque.
    currentSettings = settings;
    const float invN = 1.0f / (float) n;

    for (size_t p = 0; p < (size_t) numPads; ++p)
    {
        const float pan = juce::jlimit (-1.0f, 1.0f, settings[p].pan);
        const float theta = (pan + 1.0f) * (juce::MathConstants<float>::pi * 0.25f);
        const float padGain = settings[p].audible ? settings[p].gain : 0.0f; // mute / solo con rampa
        const float targetL = padGain * juce::MathConstants<float>::sqrt2 * std::cos (theta);
        const float targetR = padGain * juce::MathConstants<float>::sqrt2 * std::sin (theta);
        const float targetPitch = std::exp2 (settings[p].semitones * (1.0f / 12.0f));

        if (! rampsInitialised)
        {
            prevGainL[p] = targetL;
            prevGainR[p] = targetR;
            prevPitch[p] = targetPitch;
        }

        ramps[p] = { prevGainL[p], (targetL - prevGainL[p]) * invN,
                     prevGainR[p], (targetR - prevGainR[p]) * invN,
                     prevPitch[p], (targetPitch - prevPitch[p]) * invN };

        prevGainL[p] = targetL;
        prevGainR[p] = targetR;
        prevPitch[p] = targetPitch;
    }

    rampsInitialised = true;

    // MIDI con precisión de muestra.
    int pos = 0;

    for (const auto meta : midi)
    {
        const int eventPos = juce::jlimit (pos, n, meta.samplePosition);

        if (eventPos > pos)
        {
            renderSegment (buffer, pos, eventPos - pos);
            pos = eventPos;
        }

        handleMidi (meta.getMessage());
    }

    if (pos < n)
        renderSegment (buffer, pos, n - pos);

    // Actividad por pad (para los LEDs de la interfaz).
    std::array<int, numPads> counts {};

    for (auto& v : voices)
        if (v.isActive())
            ++counts[(size_t) v.getPad()];

    for (size_t p = 0; p < (size_t) numPads; ++p)
        padVoiceCount[p].store (counts[p], std::memory_order_relaxed);
}
