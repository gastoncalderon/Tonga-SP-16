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

static float peakCh (const juce::AudioBuffer<float>& b, int ch, int from, int to)
{
    float p = 0.0f;
    for (int i = from; i < to; ++i)
        p = juce::jmax (p, std::abs (b.getSample (ch, i)));
    return p;
}

// Rampa lineal 0 -> 0.8 (sirve para distinguir reproducción normal de reversa).
static std::shared_ptr<const SampleData> makeRamp (int frames, double sr)
{
    juce::AudioBuffer<float> b (1, frames);
    for (int i = 0; i < frames; ++i)
        b.setSample (0, i, 0.8f * (float) i / (float) frames);
    return std::make_shared<const SampleData> (std::move (b), sr, juce::File());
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


    // ======================= ETAPA 2 =======================
    SamplerEngine e2;
    e2.prepare (sr);
    std::array<PadSettings, SamplerEngine::numPads> st;
    juce::MidiBuffer note;
    note.addEvent (juce::MidiMessage::noteOn (1, 36, 1.0f), 0);

    auto sine4800 = makeSine (4800, sr, 440.0f);
    auto ramp = makeRamp (4800, sr);
    e2.postSample (0, sine4800.get());
    e2.postSample (1, ramp.get());

    // 10) Start/End: solo la mitad final -> dura ~2400 frames
    st = {};
    st[0].startFrac = 0.5f;
    out.clear(); e2.process (out, note, st);
    for (int i = 0; i < 1; ++i) { out.clear(); e2.process (out, empty, st); }
    CHECK (e2.getPadVoiceCount (0) == 1, "Start=0.5: la voz sigue sonando a mitad de la region");
    for (int i = 0; i < 4; ++i) { out.clear(); e2.process (out, empty, st); }
    CHECK (e2.getPadVoiceCount (0) == 0, "Start=0.5: la voz termina en ~la mitad del tiempo");

    // 11) End: region corta (primer 10%) -> termina enseguida
    st = {};
    st[0].endFrac = 0.1f;
    out.clear(); e2.process (out, note, st);
    out.clear(); e2.process (out, empty, st);
    CHECK (e2.getPadVoiceCount (0) == 0, "End=0.1: la region de 480 frames termina en 2 bloques");

    // 12) Reverse: la rampa suena de mas fuerte a mas suave
    juce::MidiBuffer note1;
    note1.addEvent (juce::MidiMessage::noteOn (1, 37, 1.0f), 0); // pad 2 (rampa)
    st = {};
    out.clear(); e2.process (out, empty, st); // asienta rampas
    out.clear(); e2.process (out, note1, st);
    const float fwdPeak = peak (out, 0, 100);
    for (int i = 0; i < 12; ++i) { out.clear(); e2.process (out, empty, st); }
    st[1].reverse = true;
    out.clear(); e2.process (out, note1, st);
    const float revPeak = peak (out, 0, 200);
    CHECK (fwdPeak < 0.1f, "forward: el inicio de la rampa es suave");
    CHECK (revPeak > 0.5f, "reverse: arranca desde el final (fuerte)");

    // 13) Attack largo: fundido de entrada lento
    for (int i = 0; i < 12; ++i) { out.clear(); e2.process (out, empty, st); }
    st = {};
    st[0].attackMs = 100.0f; // 4800 frames
    out.clear(); e2.process (out, note, st);
    CHECK (peak (out, 0, 200) < 0.1f, "Attack=100ms: arranque suave (sin golpe inicial)");

    // 14) Sustain corto: corta la voz mucho antes del final del sample
    for (int i = 0; i < 12; ++i) { out.clear(); e2.process (out, empty, st); }
    st = {};
    st[0].sustainMs = 5.0f;
    out.clear(); e2.process (out, note, st);
    out.clear(); e2.process (out, empty, st);
    CHECK (e2.getPadVoiceCount (0) == 0, "Sustain=5ms: la voz se corta antes del final");

    // 15) Pan: a la izquierda el canal derecho queda en silencio
    st = {};
    st[0].pan = -1.0f;
    out.clear(); e2.process (out, empty, st); // asienta la rampa de pan
    out.clear(); e2.process (out, empty, st);
    out.clear(); e2.process (out, note, st);
    CHECK (peakCh (out, 0, 100, block) > 0.1f && peakCh (out, 1, 100, block) < 1.0e-4f,
           "Pan=-1: suena solo por la izquierda");

    st[0].pan = 1.0f;
    for (int i = 0; i < 12; ++i) { out.clear(); e2.process (out, empty, st); }
    out.clear(); e2.process (out, empty, st);
    out.clear(); e2.process (out, note, st);
    CHECK (peakCh (out, 1, 100, block) > 0.1f && peakCh (out, 0, 100, block) < 1.0e-4f,
           "Pan=+1: suena solo por la derecha");

    // ======================= ETAPA 3 =======================
    SamplerEngine e3;
    e3.prepare (sr);
    std::array<PadSettings, SamplerEngine::numPads> s3;
    auto longSine = makeSine (48000, sr, 220.0f); // 1 s
    e3.postSample (0, longSine.get());
    e3.postSample (1, longSine.get());
    juce::MidiBuffer n0, n1;
    n0.addEvent (juce::MidiMessage::noteOn (1, 36, 1.0f), 0);
    n1.addEvent (juce::MidiMessage::noteOn (1, 37, 1.0f), 0);

    // 16) Mute: el pad no dispara
    s3[0].audible = false;
    out.clear(); e3.process (out, n0, s3);
    CHECK (e3.getPadVoiceCount (0) == 0 && e3.getPadTriggerCount (0) == 0, "Mute: el pad muteado no dispara");

    // 17) Choke: pads 1 y 2 en el grupo 1 -> el segundo corta al primero
    s3 = {};
    s3[0].chokeGroup = 1;
    s3[1].chokeGroup = 1;
    out.clear(); e3.process (out, n0, s3);
    CHECK (e3.getPadVoiceCount (0) == 1, "Choke: el pad 1 suena");
    out.clear(); e3.process (out, n1, s3);
    out.clear(); e3.process (out, empty, s3);
    CHECK (e3.getPadVoiceCount (0) == 0 && e3.getPadVoiceCount (1) == 1, "Choke: el pad 2 corta al pad 1 del mismo grupo");

    // 18) Sin grupo no se cortan entre si
    s3 = {};
    out.clear(); e3.process (out, n0, s3);
    out.clear(); e3.process (out, n1, s3);
    out.clear(); e3.process (out, empty, s3);
    CHECK (e3.getPadVoiceCount (0) >= 1 && e3.getPadVoiceCount (1) >= 1, "Sin choke: ambos pads siguen sonando");

    std::printf (failures == 0 ? "\nTODOS LOS TESTS PASARON\n" : "\n%d TEST(S) FALLARON\n", failures);
    return failures == 0 ? 0 : 1;
}
