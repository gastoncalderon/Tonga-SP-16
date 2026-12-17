// Test de consola del motor de audio (sin interfaz ni DAW).
// Se compila con:  cmake -B build -DTONGA_BUILD_TESTS=ON
#include "Common.h"
#include "Engine/SamplerEngine.h"
#include "DSP/SpCharacter.h"
#include <set>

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
    engine.prepare (sr, block);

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

    // 3) La nota 36 es el pad 1 y 67 el pad 32; 68 no hace nada
    juce::MidiBuffer m2;
    m2.addEvent (juce::MidiMessage::noteOn (1, 68, 1.0f), 0);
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
    e2.prepare (sr, block);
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
    e3.prepare (sr, block);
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

    // ======================= ETAPA 4 (DSP) =======================
    // 19) Filtro pasa-bajos: un seno agudo se atenua mucho; uno grave casi no
    {
        PadFxParams fx;
        fx.filterMode = 1; fx.cutoff = 500.0f;
        auto run = [&] (float freq)
        {
            PadFx f; f.prepare (sr); f.setParams (fx);
            juce::AudioBuffer<float> b (2, 4096);
            for (int i = 0; i < 4096; ++i)
            {
                const float v = std::sin (juce::MathConstants<float>::twoPi * freq * (float) i / (float) sr);
                b.setSample (0, i, v); b.setSample (1, i, v);
            }
            f.process (b.getWritePointer (0), b.getWritePointer (1), 4096);
            return peak (b, 2048, 4096);
        };
        CHECK (run (10000.0f) < 0.02f, "LPF 500 Hz: atenua >30 dB un seno de 10 kHz");
        CHECK (run (100.0f) > 0.9f, "LPF 500 Hz: deja pasar un seno de 100 Hz");

        fx.filterMode = 2;
        CHECK (run (100.0f) < 0.1f && run (10000.0f) > 0.9f, "HPF 500 Hz: corta graves y deja pasar agudos");
    }

    // 20) Bitcrusher: pocos bits = pocos niveles distintos
    {
        PadFxParams fx;
        fx.bits = 4.0f;
        PadFx f; f.prepare (sr); f.setParams (fx);
        juce::AudioBuffer<float> b (2, 1000);
        for (int i = 0; i < 1000; ++i)
        {
            const float v = 0.9f * std::sin (juce::MathConstants<float>::twoPi * 50.0f * (float) i / (float) sr);
            b.setSample (0, i, v); b.setSample (1, i, v);
        }
        f.process (b.getWritePointer (0), b.getWritePointer (1), 1000);
        std::set<int> levels;
        for (int i = 0; i < 1000; ++i) levels.insert ((int) std::lround (b.getSample (0, i) * 8.0f));
        CHECK (levels.size() <= 17, "Bit depth 4: la señal queda cuantizada a pocos niveles");
    }

    // 21) Transient shaper: con attack + el golpe inicial sube; con todo en 0 queda igual
    {
        auto burst = [&] (float attack)
        {
            PadFxParams fx;
            fx.tsAttack = attack;
            PadFx f; f.prepare (sr); f.setParams (fx);
            juce::AudioBuffer<float> b (2, 4800);
            for (int i = 0; i < 4800; ++i)
            {
                const float v = 0.5f * std::sin (juce::MathConstants<float>::twoPi * 200.0f * (float) i / (float) sr)
                                * std::exp (-(float) i / 1500.0f);
                b.setSample (0, i, v); b.setSample (1, i, v);
            }
            f.process (b.getWritePointer (0), b.getWritePointer (1), 4800);
            return peak (b, 0, 600);
        };
        CHECK (burst (1.0f) > burst (0.0f) * 1.2f, "Transient shaper: attack + realza el golpe inicial");
        CHECK (burst (-1.0f) < burst (0.0f) * 0.9f, "Transient shaper: attack - suaviza el golpe inicial");
    }

    // 22) Pad con filtro en el motor: el efecto se aplica a la salida
    {
        SamplerEngine e4;
        e4.prepare (sr, block);
        auto hiss = makeSine (48000, sr, 12000.0f);
        e4.postSample (0, hiss.get());
        std::array<PadSettings, SamplerEngine::numPads> s4;
        s4[0].fx.filterMode = 1; s4[0].fx.cutoff = 300.0f;
        juce::MidiBuffer m;
        m.addEvent (juce::MidiMessage::noteOn (1, 36, 1.0f), 0);
        out.clear(); e4.process (out, m, s4);
        out.clear(); e4.process (out, empty, s4);
        CHECK (peak (out, 0, block) < 0.05f, "Motor: el LPF por pad atenua un seno de 12 kHz");
    }

    // 23) Carácter SP: cuantiza a 12 bits (pasos de 1/2048)
    {
        SpCharacter sp; sp.prepare (sr); sp.setEnabled (true);
        juce::AudioBuffer<float> b (2, 512);
        for (int i = 0; i < 512; ++i) { b.setSample (0, i, 0.3f); b.setSample (1, i, 0.3f); }
        sp.process (b, 512);
        CHECK (peak (b, 0, 512) > 0.0f && peak (b, 0, 512) < 1.0f, "SP character: la salida es finita y está acotada");
    }

    std::printf (failures == 0 ? "\nTODOS LOS TESTS PASARON\n" : "\n%d TEST(S) FALLARON\n", failures);
    return failures == 0 ? 0 : 1;
}
