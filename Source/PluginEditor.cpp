#include "PluginEditor.h"

namespace
{
    constexpr int editorW = 960;
    constexpr int editorH = 640;
    constexpr int cellW = 71;   // ancho de una celda de perilla
    constexpr int rowH = 110;   // alto de una fila de perillas
    constexpr int knobsX = 372; // inicio del bloque de perillas
    constexpr int knobsY = 300;

    juce::String formatDb (double v)        { return v <= -59.9 ? juce::String ("-inf dB") : juce::String (v, 1) + " dB"; }
    juce::String formatSemitones (double v) { return (v > 0.0 ? "+" : "") + juce::String (v, 2) + " st"; }
    juce::String formatPercent (double v)   { return juce::String (juce::roundToInt (v * 100.0)) + "%"; }
    juce::String formatCents (double v)     { return (v > 0.0 ? "+" : "") + juce::String (v, 1) + " ct"; }
    juce::String formatBits (double v)      { return v >= 15.95 ? juce::String ("OFF") : juce::String (v, 1) + " bit"; }
    juce::String formatRate (double v)      { return v <= 1.05 ? juce::String ("OFF") : "x" + juce::String (v, 1); }

    juce::String formatSignedPercent (double v)
    {
        const int pct = juce::roundToInt (v * 100.0);
        return (pct > 0 ? "+" : "") + juce::String (pct) + "%";
    }

    juce::String formatPan (double v)
    {
        const int pct = juce::roundToInt (std::abs (v) * 100.0);
        return pct == 0 ? juce::String ("C") : (v < 0.0 ? "L" : "R") + juce::String (pct);
    }

    juce::String formatMs (double v)
    {
        return v < 10.0 ? juce::String (v, 1) + " ms" : juce::String (juce::roundToInt (v)) + " ms";
    }

    juce::String formatSustain (double v) { return v < 0.5 ? juce::String ("FULL") : formatMs (v); }

    juce::String formatHz (double v)
    {
        return v >= 1000.0 ? juce::String (v / 1000.0, 2) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz";
    }
}

TongaEditor::TongaEditor (TongaProcessor& p)
    : AudioProcessorEditor (&p),
      processor (p),
      tsAttackKnob ("ATTACK", formatSignedPercent),
      tsSustainKnob ("SUSTAIN", formatSignedPercent),
      pitchKnob ("PITCH", formatSemitones),
      fineKnob ("FINE", formatCents),
      levelKnob ("LEVEL", formatDb),
      panKnob ("PAN", formatPan),
      attackKnob ("ATTACK", formatMs),
      sustainKnob ("SUSTAIN", formatSustain),
      cutoffKnob ("CUTOFF", formatHz),
      resonanceKnob ("RESO", formatPercent),
      bitsKnob ("BITS", formatBits),
      rateKnob ("RATE", formatRate),
      driveKnob ("DRIVE", formatPercent)
{
    setLookAndFeel (&lookAndFeel);
    auto& apvts = processor.apvts;

    // --- Pads ---
    for (int i = 0; i < TongaProcessor::numPads; ++i)
    {
        auto pad = std::make_unique<PadComponent> (i);

        pad->onSelect = [this] (int idx) { selectPad (idx); };
        pad->onTrigger = [this] (int idx, float vel) { processor.triggerPad (idx, vel); };
        pad->onRelease = [this] (int idx) { processor.releasePad (idx); };
        pad->onFileDropped = [this] (int idx, const juce::File& f) { selectPad (idx); loadFileIntoPad (idx, f); };
        pad->onRequestLoad = [this] (int idx) { requestLoadDialog (idx); };
        pad->onRequestClear = [this] (int idx) { processor.clearPad (idx); refreshPad (idx); selectPad (idx); };

        addAndMakeVisible (*pad);
        pads[(size_t) i] = std::move (pad);
        lastTriggerCount[(size_t) i] = processor.getEngine().getPadTriggerCount (i);
    }

    // --- LCD / waveform ---
    waveform.setLcdStyle (true);
    waveform.onPreview = [this]
    {
        processor.triggerPad (selectedPad, 0.9f);
        processor.releasePad (selectedPad);
    };
    addAndMakeVisible (waveform);

    // --- Perillas ---
    for (auto* k : { &tsAttackKnob, &tsSustainKnob, &pitchKnob, &fineKnob, &levelKnob, &panKnob, &attackKnob,
                     &sustainKnob, &cutoffKnob, &resonanceKnob, &bitsKnob, &rateKnob, &driveKnob })
        addAndMakeVisible (*k);

    // --- DATA: selecciona el pad ---
    dataKnob.setRange (0.0, (double) (TongaProcessor::numPads - 1), 1.0);
    dataKnob.setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
    dataKnob.setMouseDragSensitivity (240);
    dataKnob.onValueChange = [this] { if (! updatingData) selectPad ((int) dataKnob.getValue()); };
    addAndMakeVisible (dataKnob);

    // --- Master: fader + medidor ---
    masterFader.setPopupDisplayEnabled (true, true, this);
    addAndMakeVisible (masterFader);
    addAndMakeVisible (meter);
    masterAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        apvts, TongaProcessor::masterID(), masterFader);

    // --- Banco A / B ---
    for (auto* b : { &bankAButton, &bankBButton })
    {
        b->setRadioGroupId (1001);
        b->setClickingTogglesState (true);
        b->getProperties().set ("greenOn", true);
        addAndMakeVisible (*b);
    }

    bankAButton.setToggleState (true, juce::dontSendNotification);
    bankAButton.onClick = [this] { if (bankAButton.getToggleState()) setBank (0); };
    bankBButton.onClick = [this] { if (bankBButton.getToggleState()) setBank (1); };

    // --- Páginas del LCD ---
    const char* pageNames[] = { "SAMPLE", "EDIT", "FX", "MIX", "PRESETS", "SETUP" };

    for (size_t i = 0; i < pageButtons.size(); ++i)
    {
        auto& b = pageButtons[i];
        b.setButtonText (pageNames[i]);
        b.setRadioGroupId (1002);
        b.setClickingTogglesState (true);
        b.getProperties().set ("ledStyle", true);
        b.setEnabled (i < 3); // MIX / PRESETS / SETUP llegan en la Etapa 5b
        b.onClick = [this, i] { if (pageButtons[i].getToggleState()) setPage ((int) i); };
        addAndMakeVisible (b);
    }

    pageButtons[0].setToggleState (true, juce::dontSendNotification);

    // --- Choke 1..8 y modo del filtro ---
    for (size_t g = 0; g < chokeButtons.size(); ++g)
    {
        chokeButtons[g].setButtonText (juce::String ((int) g + 1));
        chokeButtons[g].setClickingTogglesState (false);
        chokeButtons[g].onClick = [this, g]
        {
            const auto id = TongaProcessor::chokeID (selectedPad);
            setChoice (id, getChoice (id) == (int) g + 1 ? 0 : (int) g + 1);
            syncChoiceButtons();
        };
        addAndMakeVisible (chokeButtons[g]);
    }

    const char* filterNames[] = { "OFF", "LPF", "HPF" };

    for (size_t m = 0; m < filterModeButtons.size(); ++m)
    {
        filterModeButtons[m].setButtonText (filterNames[m]);
        filterModeButtons[m].setClickingTogglesState (false);
        filterModeButtons[m].onClick = [this, m]
        {
            setChoice (TongaProcessor::filterModeID (selectedPad), (int) m);
            syncChoiceButtons();
        };
        addAndMakeVisible (filterModeButtons[m]);
    }

    // --- Botones por pad / globales ---
    for (auto* b : { &reverseButton, &muteButton, &soloButton, &spButton })
    {
        b->setClickingTogglesState (true);
        addAndMakeVisible (*b);
    }

    spAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        apvts, TongaProcessor::spCharacterID(), spButton);

    // --- Nombre y kits ---
    nameEditor.setMultiLine (false);
    nameEditor.setReturnKeyStartsNewLine (false);
    nameEditor.setInputRestrictions (24);
    nameEditor.setFont (TongaLookAndFeel::labelFont (14.0f, false));
    nameEditor.onReturnKey = [this] { commitName(); nameEditor.giveAwayKeyboardFocus(); };
    nameEditor.onFocusLost = [this] { commitName(); };
    addAndMakeVisible (nameEditor);

    saveKitButton.onClick = [this] { requestSaveKit(); };
    loadKitButton.onClick = [this] { requestLoadKit(); };
    addAndMakeVisible (saveKitButton);
    addAndMakeVisible (loadKitButton);

    for (int i = 0; i < TongaProcessor::numPads; ++i)
        refreshPad (i);

    setPage (0);
    setBank (0);
    selectPad (0);

    // El tamaño se fija al final: setSize() llama a resized(), que necesita los componentes ya creados.
    setSize (editorW, editorH);
    startTimerHz (30);
}

TongaEditor::~TongaEditor()
{
    stopTimer();
    masterAttachment.reset();
    reverseAttachment.reset();
    muteAttachment.reset();
    soloAttachment.reset();
    spAttachment.reset();
    setLookAndFeel (nullptr);
}

// ---------------------------------------------------------------------------
// Render por software
// JUCE 8 dibuja en Windows con Direct2D (GPU) por defecto. En equipos con gráficos
// integrados o drivers viejos eso puede colgar o cerrar el host, así que usamos
// el renderer por software (motor 0), que es el más compatible.
// ---------------------------------------------------------------------------
void TongaEditor::forceSoftwareRenderer()
{
   #if JUCE_WINDOWS
    if (auto* peer = getPeer())
        if (peer->getCurrentRenderingEngine() != 0)
            peer->setCurrentRenderingEngine (0);
   #endif
}

void TongaEditor::parentHierarchyChanged() { forceSoftwareRenderer(); }
void TongaEditor::visibilityChanged()      { forceSoftwareRenderer(); }

// ---------------------------------------------------------------------------
// Geometría
// ---------------------------------------------------------------------------
juce::Rectangle<int> TongaEditor::getLcdBezel() const       { return { 372, 58, 404, 196 }; }
juce::Rectangle<int> TongaEditor::getLcdScreen() const      { return getLcdBezel().reduced (8); }
juce::Rectangle<int> TongaEditor::getLowerLeftPanel() const { return { 20, 470, 336, 160 }; }

juce::Rectangle<int> TongaEditor::getKnobCell (int row, int cell, int numCells) const
{
    return { knobsX + cell * cellW, knobsY + row * rowH + 16, numCells * cellW, 88 };
}

const std::array<TongaEditor::Group, 8>& TongaEditor::getGroups()
{
    static const std::array<Group, 8> groups { {
        { "TRANSIENT SHAPER", 0, 0, 2 }, { "PITCH", 0, 2, 2 }, { "OUTPUT", 0, 4, 2 },
        { "ENVELOPE", 1, 0, 2 },         { "FILTER", 1, 2, 3 },
        { "BIT CRUSH", 2, 0, 2 },        { "SATURATE", 2, 2, 1 }, { "MASTER BUS", 2, 4, 2 }
    } };
    return groups;
}

void TongaEditor::resized()
{
    // Pads 4 x 4 (el pad 1 abajo a la izquierda, como en una MPC)
    for (int i = 0; i < TongaProcessor::numPads; ++i)
    {
        if (pads[(size_t) i] == nullptr)
            return;

        {
            const int local = i % SamplerEngine::padsPerBank; // posición dentro del banco
            pads[(size_t) i]->setBounds (20 + (local % 4) * 86, 126 + (3 - local / 4) * 86, 78, 78);
        }
    }

    bankAButton.setBounds (24, 80, 44, 34);
    bankBButton.setBounds (74, 80, 44, 34);

    // LCD
    const auto content = getLcdScreen().reduced (10, 6).withTrimmedTop (14 + 30 + 16).withHeight (92);
    waveform.setBounds (content);

    for (size_t i = 0; i < pageButtons.size(); ++i)
        pageButtons[i].setBounds (372 + (int) i * 68, 268, 62, 26);

    dataKnob.setBounds (800, 72, 120, 120);

    // Perillas
    tsAttackKnob.setBounds (getKnobCell (0, 0));
    tsSustainKnob.setBounds (getKnobCell (0, 1));
    pitchKnob.setBounds (getKnobCell (0, 2));
    fineKnob.setBounds (getKnobCell (0, 3));
    levelKnob.setBounds (getKnobCell (0, 4));
    panKnob.setBounds (getKnobCell (0, 5));

    attackKnob.setBounds (getKnobCell (1, 0));
    sustainKnob.setBounds (getKnobCell (1, 1));
    const auto filterCell = getKnobCell (1, 2);
    for (size_t m = 0; m < filterModeButtons.size(); ++m)
        filterModeButtons[m].setBounds (filterCell.getX() + 8, filterCell.getY() + 4 + (int) m * 28, 55, 24);
    cutoffKnob.setBounds (getKnobCell (1, 3));
    resonanceKnob.setBounds (getKnobCell (1, 4));

    bitsKnob.setBounds (getKnobCell (2, 0));
    rateKnob.setBounds (getKnobCell (2, 1));
    driveKnob.setBounds (getKnobCell (2, 2));
    spButton.setBounds (getKnobCell (2, 4, 2).reduced (8, 0).withTrimmedTop (18).withHeight (32));

    // Master
    meter.setBounds (884, 326, 14, 270);
    masterFader.setBounds (900, 322, 40, 278);

    // Panel inferior izquierdo
    nameEditor.setBounds (68, 480, 284, 26);

    for (size_t g = 0; g < chokeButtons.size(); ++g)
        chokeButtons[g].setBounds (72 + (int) g * 32, 514, 28, 26);

    reverseButton.setBounds (28, 548, 104, 28);
    muteButton.setBounds (138, 548, 104, 28);
    soloButton.setBounds (248, 548, 104, 28);
    saveKitButton.setBounds (28, 590, 104, 28);
    loadKitButton.setBounds (138, 590, 104, 28);

    buildBackground();
}

// ---------------------------------------------------------------------------
// Fondo estático (se dibuja una sola vez: metal con ruido, paneles, rótulos, tornillos)
// ---------------------------------------------------------------------------
void TongaEditor::buildBackground()
{
    const int w = getWidth(), h = getHeight();

    if (w <= 0 || h <= 0)
        return;

    background = juce::Image (juce::Image::RGB, w, h, true);

    {
        juce::Graphics g (background);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff40444a), 0.0f, 0.0f,
                                                 juce::Colour (0xff2a2d32), 0.0f, (float) h, false));
        g.fillAll();
    }

    // Ruido fino para dar textura de metal / plástico
    {
        juce::Random rng (1234);
        juce::Image::BitmapData data (background, juce::Image::BitmapData::readWrite);

        for (int y = 0; y < h; ++y)
        {
            for (int x = 0; x < w; ++x)
            {
                const int n = rng.nextInt (11) - 5;
                const auto c = data.getPixelColour (x, y);
                data.setPixelColour (x, y, juce::Colour ((juce::uint8) juce::jlimit (0, 255, c.getRed() + n),
                                                         (juce::uint8) juce::jlimit (0, 255, c.getGreen() + n),
                                                         (juce::uint8) juce::jlimit (0, 255, c.getBlue() + n)));
            }
        }
    }

    juce::Graphics g (background);

    // Borde biselado
    const auto frame = getLocalBounds().toFloat().reduced (3.0f);
    g.setColour (juce::Colours::white.withAlpha (0.12f));
    g.drawRoundedRectangle (frame, 10.0f, 2.0f);
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.drawRoundedRectangle (frame.reduced (2.0f), 9.0f, 1.5f);

    // Tornillos
    for (auto p : { juce::Point<float> (16.0f, 16.0f), { (float) w - 16.0f, 16.0f },
                    { 16.0f, (float) h - 16.0f }, { (float) w - 16.0f, (float) h - 16.0f } })
    {
        const auto r = juce::Rectangle<float> (11.0f, 11.0f).withCentre (p);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff8a8e95), r.getX(), r.getY(),
                                                 juce::Colour (0xff3a3c40), r.getRight(), r.getBottom(), false));
        g.fillEllipse (r);
        g.setColour (juce::Colours::black.withAlpha (0.7f));
        g.drawEllipse (r, 1.0f);
        g.drawLine (r.getX() + 2.5f, r.getCentreY() + 1.5f, r.getRight() - 2.5f, r.getCentreY() - 1.5f, 1.4f);
    }

    // Logo
    g.setColour (juce::Colour (0xffe9ebee));
    g.setFont (TongaLookAndFeel::labelFont (27.0f));
    g.drawText ("TONGA SP-16", 30, 8, 220, 40, juce::Justification::centredLeft);
    g.setColour (TongaColours::text);
    g.setFont (TongaLookAndFeel::monoFont (11.0f));
    g.drawText ("SAMPLER / DRUM MACHINE", 262, 22, 220, 16, juce::Justification::centredLeft);

    g.setColour (TongaColours::accent);
    g.setFont (juce::Font (juce::FontOptions (22.0f, juce::Font::bold | juce::Font::italic)));
    g.drawText ("Tonga Beats", w - 200, 12, 170, 32, juce::Justification::centredRight);

    // BANK SELECT
    g.setColour (TongaColours::text);
    g.setFont (TongaLookAndFeel::labelFont (11.5f));
    g.drawText ("BANK SELECT", 24, 62, 120, 16, juce::Justification::centredLeft);

    // Marco hundido de los pads
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillRoundedRectangle (14.0f, 120.0f, 348.0f, 348.0f, 8.0f);

    // Bisel del LCD
    const auto bezel = getLcdBezel().toFloat();
    g.setColour (juce::Colour (0xff131416));
    g.fillRoundedRectangle (bezel, 8.0f);
    g.setColour (juce::Colours::white.withAlpha (0.10f));
    g.drawRoundedRectangle (bezel.reduced (1.0f), 8.0f, 1.0f);

    // DATA
    g.setColour (TongaColours::text);
    g.setFont (TongaLookAndFeel::labelFont (13.0f));
    g.drawText ("DATA", 800, 194, 120, 16, juce::Justification::centred);
    g.setFont (TongaLookAndFeel::labelFont (15.0f));
    g.drawText ("-", 800, 212, 30, 18, juce::Justification::centred);
    g.drawText ("+", 890, 212, 30, 18, juce::Justification::centred);
    g.setColour (TongaColours::textDim);
    g.setFont (TongaLookAndFeel::labelFont (10.0f, false));
    g.drawText ("select pad", 800, 214, 120, 14, juce::Justification::centred);

    // Grupos de perillas
    for (const auto& grp : getGroups())
    {
        const auto r = juce::Rectangle<int> (knobsX + grp.firstCell * cellW + 2, knobsY + grp.row * rowH,
                                             grp.numCells * cellW - 4, 104).toFloat();
        g.setColour (juce::Colours::black.withAlpha (0.18f));
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (juce::Colours::white.withAlpha (0.10f));
        g.drawRoundedRectangle (r, 6.0f, 1.0f);
        g.setColour (TongaColours::text);
        g.setFont (TongaLookAndFeel::labelFont (10.5f));
        g.drawText (grp.title, r.toNearestInt().withTrimmedLeft (8).withHeight (16), juce::Justification::centredLeft);
    }

    // Columna MASTER
    const juce::Rectangle<float> masterBox (878.0f, (float) knobsY, 62.0f, 310.0f);
    g.setColour (juce::Colours::black.withAlpha (0.18f));
    g.fillRoundedRectangle (masterBox, 6.0f);
    g.setColour (juce::Colours::white.withAlpha (0.10f));
    g.drawRoundedRectangle (masterBox, 6.0f, 1.0f);
    g.setColour (TongaColours::text);
    g.setFont (TongaLookAndFeel::labelFont (10.5f));
    g.drawText ("MASTER", masterBox.toNearestInt().withHeight (18).translated (0, 1), juce::Justification::centred);

    // Panel inferior izquierdo
    const auto lower = getLowerLeftPanel().toFloat();
    g.setColour (juce::Colours::black.withAlpha (0.22f));
    g.fillRoundedRectangle (lower, 8.0f);
    g.setColour (juce::Colours::white.withAlpha (0.10f));
    g.drawRoundedRectangle (lower, 8.0f, 1.0f);
    g.setColour (TongaColours::text);
    g.setFont (TongaLookAndFeel::labelFont (11.0f));
    g.drawText ("NAME", 28, 480, 40, 26, juce::Justification::centredLeft);
    g.drawText ("CHOKE", 28, 514, 44, 26, juce::Justification::centredLeft);
}

// ---------------------------------------------------------------------------
// Dibujo dinámico
// ---------------------------------------------------------------------------
void TongaEditor::paint (juce::Graphics& g)
{
    g.drawImageAt (background, 0, 0);

    // Pantalla LCD
    const auto screen = getLcdScreen();
    g.setColour (TongaColours::lcdBack);
    g.fillRoundedRectangle (screen.toFloat(), 4.0f);
    g.setColour (juce::Colours::black.withAlpha (0.18f));
    g.drawRoundedRectangle (screen.toFloat(), 4.0f, 1.5f);

    g.setColour (TongaColours::lcdText);
    auto r = screen.reduced (10, 6);

    g.setFont (TongaLookAndFeel::monoFont (11.5f));
    g.drawText (lcd.header, r.removeFromTop (14), juce::Justification::centredLeft, true);

    g.setFont (TongaLookAndFeel::monoFont (22.0f, true));
    g.drawText (lcd.name, r.removeFromTop (30), juce::Justification::centredLeft, true);

    g.setFont (TongaLookAndFeel::monoFont (11.5f));
    g.drawText (lcd.params, r.removeFromTop (16), juce::Justification::centredLeft, true);

    auto content = r.removeFromTop (92);

    if (currentPage != 0)
    {
        g.setFont (TongaLookAndFeel::monoFont (12.5f));

        for (const auto& row : lcd.rows)
            g.drawText (row, content.removeFromTop (18), juce::Justification::centredLeft, true);
    }

    g.setFont (TongaLookAndFeel::monoFont (11.5f));
    g.drawText (lcd.bottomLeft, r, juce::Justification::centredLeft, true);
    g.drawText (lcd.bottomRight, r, juce::Justification::centredRight, true);

    // LEDs de las páginas del LCD
    for (size_t i = 0; i < pageButtons.size(); ++i)
    {
        const auto led = juce::Rectangle<float> (7.0f, 7.0f).withCentre ({ (float) (372 + (int) i * 68 + 31), 261.0f });
        const bool lit = (int) i == currentPage;
        g.setColour (lit ? TongaColours::green : juce::Colours::black.withAlpha (0.6f));
        g.fillEllipse (led);
        g.setColour (juce::Colours::black.withAlpha (0.7f));
        g.drawEllipse (led, 1.0f);
    }

    // Nombre del kit (panel inferior izquierdo)
    const auto kit = processor.getKitName();
    g.setColour (TongaColours::textDim);
    g.setFont (TongaLookAndFeel::monoFont (11.0f));
    g.drawText ("KIT", 248, 590, 30, 28, juce::Justification::centredLeft);
    g.setColour (TongaColours::text);
    g.setFont (TongaLookAndFeel::monoFont (11.5f));
    g.drawText (kit.isEmpty() ? juce::String ("(unsaved)") : kit, 274, 590, 78, 28, juce::Justification::centredLeft, true);
}

// ---------------------------------------------------------------------------
// Lógica
// ---------------------------------------------------------------------------
void TongaEditor::setChoice (const juce::String& paramID, int index)
{
    if (auto* p = processor.apvts.getParameter (paramID))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 ((float) index));
        p->endChangeGesture();
    }
}

int TongaEditor::getChoice (const juce::String& paramID) const
{
    return juce::roundToInt (processor.apvts.getRawParameterValue (paramID)->load());
}

void TongaEditor::syncChoiceButtons()
{
    const int choke = getChoice (TongaProcessor::chokeID (selectedPad));
    const int mode = getChoice (TongaProcessor::filterModeID (selectedPad));

    for (size_t g = 0; g < chokeButtons.size(); ++g)
        chokeButtons[g].setToggleState (choke == (int) g + 1, juce::dontSendNotification);

    for (size_t m = 0; m < filterModeButtons.size(); ++m)
        filterModeButtons[m].setToggleState (mode == (int) m, juce::dontSendNotification);
}

void TongaEditor::selectPad (int pad)
{
    selectedPad = juce::jlimit (0, TongaProcessor::numPads - 1, pad);

    if (selectedPad / SamplerEngine::padsPerBank != currentBank)
        setBank (selectedPad / SamplerEngine::padsPerBank);

    for (int i = 0; i < TongaProcessor::numPads; ++i)
        pads[(size_t) i]->setSelected (i == selectedPad);

    updatingData = true;
    dataKnob.setValue (selectedPad, juce::dontSendNotification);
    updatingData = false;

    auto& apvts = processor.apvts;
    tsAttackKnob.attachTo (apvts, TongaProcessor::tsAttackID (selectedPad));
    tsSustainKnob.attachTo (apvts, TongaProcessor::tsSustainID (selectedPad));
    pitchKnob.attachTo (apvts, TongaProcessor::pitchID (selectedPad));
    fineKnob.attachTo (apvts, TongaProcessor::fineID (selectedPad));
    levelKnob.attachTo (apvts, TongaProcessor::levelID (selectedPad));
    panKnob.attachTo (apvts, TongaProcessor::panID (selectedPad));
    attackKnob.attachTo (apvts, TongaProcessor::attackID (selectedPad));
    sustainKnob.attachTo (apvts, TongaProcessor::sustainID (selectedPad));
    cutoffKnob.attachTo (apvts, TongaProcessor::cutoffID (selectedPad));
    resonanceKnob.attachTo (apvts, TongaProcessor::resonanceID (selectedPad));
    bitsKnob.attachTo (apvts, TongaProcessor::bitsID (selectedPad));
    rateKnob.attachTo (apvts, TongaProcessor::rateID (selectedPad));
    driveKnob.attachTo (apvts, TongaProcessor::driveID (selectedPad));

    reverseAttachment.reset();
    muteAttachment.reset();
    soloAttachment.reset();
    reverseAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        apvts, TongaProcessor::reverseID (selectedPad), reverseButton);
    muteAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        apvts, TongaProcessor::muteID (selectedPad), muteButton);
    soloAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        apvts, TongaProcessor::soloID (selectedPad), soloButton);

    const auto info = processor.getPadInfo (selectedPad);
    nameEditor.setText (info.customName, juce::dontSendNotification);
    nameEditor.setTextToShowWhenEmpty (info.sampleName.isNotEmpty() ? info.sampleName : "(pad name)",
                                       TongaColours::textDim);

    syncChoiceButtons();
    syncWaveform();
    updateLcd();
}

void TongaEditor::setBank (int bank)
{
    currentBank = juce::jlimit (0, 1, bank);

    // Cada banco tiene 16 pads propios: se muestra solo el banco activo (los dos suenan por MIDI).
    for (int i = 0; i < TongaProcessor::numPads; ++i)
        pads[(size_t) i]->setVisible (i / SamplerEngine::padsPerBank == currentBank);

    bankAButton.setToggleState (currentBank == 0, juce::dontSendNotification);
    bankBButton.setToggleState (currentBank == 1, juce::dontSendNotification);

    if (selectedPad / SamplerEngine::padsPerBank != currentBank)
        selectPad (currentBank * SamplerEngine::padsPerBank);
}

void TongaEditor::setPage (int page)
{
    currentPage = juce::jlimit (0, 2, page);
    waveform.setVisible (currentPage == 0);

    for (size_t i = 0; i < pageButtons.size(); ++i)
        pageButtons[i].setToggleState ((int) i == currentPage, juce::dontSendNotification);

    updateLcd();
    repaint (getLcdBezel());
}

void TongaEditor::syncWaveform()
{
    auto sample = processor.getPadSample (selectedPad);

    // Si el pad no cambió de sample, no tocamos la vista (conserva el zoom).
    if (sample.get() == waveform.getSampleData() && (sample != nullptr || waveform.getSampleData() == nullptr))
        return;

    waveform.setSample (std::move (sample),
                        processor.apvts.getParameter (TongaProcessor::startID (selectedPad)),
                        processor.apvts.getParameter (TongaProcessor::endID (selectedPad)));
}

void TongaEditor::refreshPad (int pad)
{
    const auto info = processor.getPadInfo (pad);
    pads[(size_t) pad]->setInfo (info.name, info.loaded, info.missing);
}

void TongaEditor::commitName()
{
    processor.setPadName (selectedPad, nameEditor.getText());
    refreshPad (selectedPad);
    updateLcd();
}

void TongaEditor::loadFileIntoPad (int pad, const juce::File& file)
{
    juce::String error;

    if (processor.loadSample (pad, file, error))
        lastDirectory = file.getParentDirectory();
    else
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon,
                                                "Could not load sample", error);

    refreshPad (pad);
    selectPad (pad); // refresca nombre, waveform y LCD
}

void TongaEditor::requestLoadDialog (int pad)
{
    chooser = std::make_unique<juce::FileChooser> ("Load sample into pad " + juce::String (pad + 1),
                                                   lastDirectory, "*.wav;*.aif;*.aiff");

    juce::Component::SafePointer<TongaEditor> safe (this);

    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [safe, pad] (const juce::FileChooser& fc)
                          {
                              if (safe == nullptr)
                                  return;

                              const auto result = fc.getResult();

                              if (result != juce::File())
                                  safe->loadFileIntoPad (pad, result);
                          });
}

void TongaEditor::requestSaveKit()
{
    const auto kit = processor.getKitName();
    const auto start = lastKitDirectory.getChildFile ((kit.isEmpty() ? juce::String ("My Kit") : kit) + ".tongakit");

    chooser = std::make_unique<juce::FileChooser> ("Save kit (samples are copied next to it)", start, "*.tongakit");
    juce::Component::SafePointer<TongaEditor> safe (this);

    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::warnAboutOverwriting,
                          [safe] (const juce::FileChooser& fc)
                          {
                              if (safe == nullptr || fc.getResult() == juce::File())
                                  return;

                              const auto file = fc.getResult().withFileExtension ("tongakit");
                              juce::String error;

                              if (safe->processor.saveKit (file, error))
                                  safe->lastKitDirectory = file.getParentDirectory();
                              else
                                  juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon,
                                                                          "Could not save kit", error);

                              safe->repaint (safe->getLowerLeftPanel());
                              safe->updateLcd();
                          });
}

void TongaEditor::requestLoadKit()
{
    chooser = std::make_unique<juce::FileChooser> ("Load kit", lastKitDirectory, "*.tongakit");
    juce::Component::SafePointer<TongaEditor> safe (this);

    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [safe] (const juce::FileChooser& fc)
                          {
                              if (safe == nullptr || fc.getResult() == juce::File())
                                  return;

                              const auto file = fc.getResult();
                              juce::String error;
                              int missing = 0;

                              if (! safe->processor.loadKit (file, error, missing))
                              {
                                  juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon,
                                                                          "Could not load kit", error);
                                  return;
                              }

                              safe->lastKitDirectory = file.getParentDirectory();

                              for (int i = 0; i < TongaProcessor::numPads; ++i)
                                  safe->refreshPad (i);

                              safe->selectPad (safe->selectedPad);
                              safe->repaint (safe->getLowerLeftPanel());

                              if (missing > 0)
                                  juce::AlertWindow::showMessageBoxAsync (
                                      juce::MessageBoxIconType::InfoIcon, "Kit loaded with missing files",
                                      juce::String (missing) + " sample(s) were not found. Those pads are marked MISSING; "
                                      "the rest of the kit loaded normally.");
                          });
}

void TongaEditor::updateLcd()
{
    const auto info = processor.getPadInfo (selectedPad);
    auto& apvts = processor.apvts;
    auto value = [&] (const juce::String& id) { return (double) apvts.getRawParameterValue (id)->load(); };
    auto onOff = [] (double v) { return v >= 0.5 ? "ON" : "OFF"; };

    const auto padNum = juce::String ((selectedPad % SamplerEngine::padsPerBank) + 1).paddedLeft ('0', 2);
    const auto kit = processor.getKitName();

    LcdText t;
    t.header = "PAD: " + padNum + "   BANK: " + (selectedPad < SamplerEngine::padsPerBank ? "A" : "B") + "   KIT: "
               + (kit.isEmpty() ? juce::String ("-") : kit.toUpperCase());

    if (info.loaded)       t.name = info.name.toUpperCase();
    else if (info.missing) t.name = "MISSING: " + info.name.toUpperCase();
    else                   t.name = info.name.isNotEmpty() ? info.name.toUpperCase() : juce::String ("EMPTY");

    const double startSec = value (TongaProcessor::startID (selectedPad)) * info.seconds;
    const double endSec = value (TongaProcessor::endID (selectedPad)) * info.seconds;
    t.bottomLeft = "START: " + juce::String (startSec, 3) + "S";
    t.bottomRight = "END: " + juce::String (endSec, 3) + "S";

    if (currentPage == 0)
    {
        t.params = "PITCH: " + formatSemitones (value (TongaProcessor::pitchID (selectedPad))).toUpperCase()
                   + "  ATK: " + formatMs (value (TongaProcessor::attackID (selectedPad))).toUpperCase()
                   + "  LVL: " + formatDb (value (TongaProcessor::levelID (selectedPad))).toUpperCase();
    }
    else
    {
        t.params = info.loaded ? juce::String (info.seconds, 2) + "S  " + juce::String (info.sampleRate / 1000.0, 1)
                                     + "KHZ  " + (info.channels == 1 ? "MONO" : "STEREO")
                               : juce::String ("NO SAMPLE");
    }

    if (currentPage == 1) // EDIT
    {
        const int choke = getChoice (TongaProcessor::chokeID (selectedPad));
        t.rows.add ("LEVEL " + formatDb (value (TongaProcessor::levelID (selectedPad)))
                    + "  PAN " + formatPan (value (TongaProcessor::panID (selectedPad))));
        t.rows.add ("PITCH " + formatSemitones (value (TongaProcessor::pitchID (selectedPad)))
                    + "  FINE " + formatCents (value (TongaProcessor::fineID (selectedPad))));
        t.rows.add ("ATTACK " + formatMs (value (TongaProcessor::attackID (selectedPad)))
                    + "  SUSTAIN " + formatSustain (value (TongaProcessor::sustainID (selectedPad))));
        t.rows.add (juce::String ("REVERSE ") + onOff (value (TongaProcessor::reverseID (selectedPad)))
                    + "  MUTE " + onOff (value (TongaProcessor::muteID (selectedPad)))
                    + "  SOLO " + onOff (value (TongaProcessor::soloID (selectedPad))));
        t.rows.add ("CHOKE GROUP " + (choke > 0 ? juce::String (choke) : juce::String ("OFF")));
    }
    else if (currentPage == 2) // FX
    {
        const char* modes[] = { "OFF", "LPF", "HPF" };
        const int mode = juce::jlimit (0, 2, getChoice (TongaProcessor::filterModeID (selectedPad)));
        t.rows.add ("T.ATTACK " + formatSignedPercent (value (TongaProcessor::tsAttackID (selectedPad)))
                    + "  T.SUSTAIN " + formatSignedPercent (value (TongaProcessor::tsSustainID (selectedPad))));
        t.rows.add (juce::String ("FILTER ") + modes[mode] + "  CUTOFF " + formatHz (value (TongaProcessor::cutoffID (selectedPad)))
                    + "  RESO " + formatPercent (value (TongaProcessor::resonanceID (selectedPad))));
        t.rows.add ("DRIVE " + formatPercent (value (TongaProcessor::driveID (selectedPad)))
                    + "  BITS " + formatBits (value (TongaProcessor::bitsID (selectedPad)))
                    + "  RATE " + formatRate (value (TongaProcessor::rateID (selectedPad))));
        t.rows.add (juce::String ("SP CHARACTER ") + onOff (value (TongaProcessor::spCharacterID())));
    }

    for (auto& row : t.rows)
        row = row.toUpperCase();

    t.signature = t.header + "|" + t.name + "|" + t.params + "|" + t.bottomLeft + "|" + t.bottomRight + "|"
                  + t.rows.joinIntoString ("|") + "|" + juce::String (currentPage);

    if (t.signature != lcd.signature)
    {
        lcd = t;
        repaint (getLcdScreen());
    }
}

void TongaEditor::timerCallback()
{
    forceSoftwareRenderer();

    auto& engine = processor.getEngine();
    auto& apvts = processor.apvts;

    for (int i = 0; i < TongaProcessor::numPads; ++i)
    {
        const auto trig = engine.getPadTriggerCount (i);

        if (trig != lastTriggerCount[(size_t) i])
        {
            lastTriggerCount[(size_t) i] = trig;
            flashFrames[(size_t) i] = 4; // ~130 ms de luz aunque el sample sea corto
        }

        auto& flash = flashFrames[(size_t) i];
        if (flash > 0)
            --flash;

        pads[(size_t) i]->setActive (flash > 0 || engine.getPadVoiceCount (i) > 0);
        pads[(size_t) i]->setFlags (apvts.getRawParameterValue (TongaProcessor::muteID (i))->load() >= 0.5f,
                                    apvts.getRawParameterValue (TongaProcessor::soloID (i))->load() >= 0.5f,
                                    juce::roundToInt (apvts.getRawParameterValue (TongaProcessor::chokeID (i))->load()));
        refreshPad (i); // por si un kit / el DAW cambió nombres o samples con el editor abierto
    }

    // Si un kit / el DAW cambió el nombre del pad seleccionado y no se está editando, lo reflejamos.
    if (! nameEditor.hasKeyboardFocus (true))
    {
        const auto custom = processor.getPadInfo (selectedPad).customName;

        if (nameEditor.getText() != custom)
            nameEditor.setText (custom, juce::dontSendNotification);
    }

    syncChoiceButtons();
    syncWaveform();
    waveform.refresh();
    meter.push (processor.takeOutputPeak (0), processor.takeOutputPeak (1));

    processor.purgeRetiredSamples();
    updateLcd();
}
