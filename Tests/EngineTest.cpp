// Test de consola del motor de audio (sin interfaz ni DAW).
// Se compila con:  cmake -B build -DTONGA_BUILD_TESTS=ON
#include "Common.h"
#include "Engine/SamplerEngine.h"

static int failures = 0;

#define CHECK(cond, msg)                                                        \
    do { if (! (cond)) { ++failures; std::printf ("FAIL: %s\n", msg); }          \
         else          { std::printf ("ok:   %s\n", msg); } } while (0)

static std::shared_ptr<const SampleData> makeSine (int frames, double sr, float freq)
{
    juce::AudioBuffer<float> b (1, frames);
    for (int i = 0; i < frames; ++i)
        b.setSample (0, i, 0.8f * std::sin (juce::MathConstants<float>::twoPi * freq * (float) i / (float) sr));
    return std::make_shared<const SampleData> (std::move (b), sr, juce::File());
}

static float peak (const juce::AudioBuffer<float>& b, int from, int to)
{
    float p = 0.0f;
    for (int ch = 0; ch < b.getNumChannels(); ++ch)
        for (int i = from; i < to; ++i)
            p = juce::jmax (p, std::abs (b.getSample (ch, i)));
    return p;
}

int main()
{
    juce::ScopedJuceInitialiser_GUI init; // por si JUCE necesita infraestructura de mensajes

    constexpr double sr = 48000.0;
    constexpr int block = 512;

    SamplerEngine engine;
    engine.prepare (sr);

    std::array<PadSettings, SamplerEngine::numPads> settings;
    juce::AudioBuffer<float> out (2, block);
    juce::MidiBuffer midi;

    auto sine = makeSine (4800, sr, 440.0f); // 100 ms

    // 1) Sin sample no suena
    midi.addEvent (juce::MidiMessage::noteOn (1, 36, 1.0f), 10);
    out.clear();
    engine.process (out, midi, settings);
    CHECK (peak (out, 0, block) == 0.0f, "pad vacio no produce sonido");

    // 2) Cargar sample y disparar con MIDI sample-accurate
    CHECK (engine.postSample (0, sine.get()) == 1, "postSample devuelve secuencia 1");
    out.clear();
    engine.process (out, midi, settings);
    CHECK (engine.getCommandsApplied() == 1, "el hilo de audio aplico el comando");
    CHECK (peak (out, 0, 10) == 0.0f, "silencio antes del evento MIDI");
    CHECK (peak (out, 20, block) > 0.1f, "suena despues del evento MIDI");
    CHECK (engine.getPadVoiceCount (0) == 1, "1 voz activa en el pad 1");
    CHECK (engine.getPadTriggerCount (0) == 1, "contador de disparos = 1");

    // 3) La nota 36 es pad 1 y 51 es pad 16; 52 no hace nada
    juce::MidiBuffer m2;
    m2.addEvent (juce::MidiMessage::noteOn (1, 52, 1.0f), 0);
    out.clear();
    engine.process (out, m2, settings);
    CHECK (engine.getPadTriggerCount (0) == 1, "nota fuera de rango se ignora");

    // 4) Termina solo (one-shot) y queda en silencio
    juce::MidiBuffer empty;
    for (int i = 0; i < 20; ++i) { out.clear(); engine.process (out, empty, settings); }
    CHECK (engine.getPadVoiceCount (0) == 0, "la voz termina al acabar el sample");

    // 5) Pitch +12 st: el sample (4800 frames) dura ~la mitad.
    //    Bloque 1: rampa de velocidad 1x -> 2x (~768 frames); luego 1024 frames por bloque.
    settings[0].semitones = 12.0f;
    juce::MidiBuffer m3;
    m3.addEvent (juce::MidiMessage::noteOn (1, 36, 1.0f), 0);
    out.clear();
    engine.process (out, m3, settings);
    for (int i = 0; i < 2; ++i) { out.clear(); engine.process (out, empty, settings); }
    CHECK (engine.getPadVoiceCount (0) == 1, "con +12 st la voz sigue sonando antes de tiempo");
    for (int i = 0; i < 2; ++i) { out.clear(); engine.process (out, empty, settings); }
    CHECK (engine.getPadVoiceCount (0) == 0, "con +12 st el sample termina en ~mitad de tiempo (5 bloques, no 10)");

    // 6) Polifonia: 40 disparos no superan los slots y no rompen nada
    settings[0].semitones = 0.0f;
    juce::MidiBuffer m4;
    for (int i = 0; i < 40; ++i) m4.addEvent (juce::MidiMessage::noteOn (1, 36, 0.7f), i);
    out.clear();
    engine.process (out, m4, settings);
    CHECK (engine.getPadVoiceCount (0) >= 32 && engine.getPadVoiceCount (0) <= SamplerEngine::voiceSlots,
           "polifonia con robo de voces acotada");
    CHECK (peak (out, 0, block) < 40.0f, "salida finita");

    // 7) Reemplazar el sample mata las voces de ese pad
    auto sine2 = makeSine (2400, sr, 880.0f);
    CHECK (engine.postSample (0, sine2.get()) == 2, "segundo postSample");
    out.clear();
    engine.process (out, empty, settings);
    CHECK (engine.getPadVoiceCount (0) == 0, "reemplazo de sample detiene las voces del pad");
    CHECK (engine.getCommandsApplied() == 2, "comandos aplicados = 2");

    // 8) Level en -inf silencia
    settings[0].gain = 0.0f;
    out.clear();
    engine.process (out, empty, settings); // asienta la rampa
    juce::MidiBuffer m5;
    m5.addEvent (juce::MidiMessage::noteOn (1, 36, 1.0f), 0);
    out.clear();
    engine.process (out, m5, settings);
    CHECK (peak (out, 0, block) < 1.0e-6f, "level 0 produce silencio");

    // 9) All notes off apaga todo con fundido
    settings[0].gain = 1.0f;
    juce::MidiBuffer m6;
    m6.addEvent (juce::MidiMessage::noteOn (1, 36, 1.0f), 0);
    out.clear();
    engine.process (out, m6, settings);
    juce::MidiBuffer m7;
    m7.addEvent (juce::MidiMessage::allNotesOff (1), 0);
    out.clear();
    engine.process (out, m7, settings);
    out.clear();
    engine.process (out, empty, settings);
    CHECK (engine.getPadVoiceCount (0) == 0, "all notes off detiene las voces");

    std::printf (failures == 0 ? "\nTODOS LOS TESTS PASARON\n" : "\n%d TEST(S) FALLARON\n", failures);
    return failures == 0 ? 0 : 1;
}
