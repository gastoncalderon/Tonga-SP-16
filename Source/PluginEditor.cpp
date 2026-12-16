#include "PluginEditor.h"

namespace
{
    constexpr int editorW = 940;
    constexpr int editorH = 620;

    juce::String formatDb (double v)
    {
        return v <= -59.9 ? juce::String ("-inf dB") : juce::String (v, 1) + " dB";
    }

    juce::String formatSemitones (double v)
    {
        return (v > 0.0 ? "+" : "") + juce::String (v, 2) + " st";
    }

    juce::String formatPan (double v)
    {
        const int pct = juce::roundToInt (std::abs (v) * 100.0);
        if (pct == 0)
            return "C";
        return (v < 0.0 ? "L" : "R") + juce::String (pct);
    }

    juce::String formatMs (double v)
    {
        return v < 10.0 ? juce::String (v, 1) + " ms" : juce::String (juce::roundToInt (v)) + " ms";
    }

    juce::String formatSustain (double v)
    {
        return v < 0.5 ? juce::String ("FULL") : formatMs (v);
    }
}

TongaEditor::TongaEditor (TongaProcessor& p)
    : AudioProcessorEditor (&p),
      processor (p),
      levelKnob ("LEVEL", formatDb),
      pitchKnob ("PITCH", formatSemitones),
      panKnob ("PAN", formatPan),
      attackKnob ("ATTACK", formatMs),
      sustainKnob ("SUSTAIN", formatSustain),
      masterKnob ("MASTER", formatDb)
{
    setLookAndFeel (&lookAndFeel);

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

    addAndMakeVisible (waveform);
    waveform.onPreview = [this]
    {
        processor.triggerPad (selectedPad, 0.9f);
        processor.releasePad (selectedPad);
    };

    for (auto* k : { &levelKnob, &pitchKnob, &panKnob, &attackKnob, &sustainKnob, &masterKnob })
        addAndMakeVisible (*k);

    reverseButton.setClickingTogglesState (true);
    addAndMakeVisible (reverseButton);

    masterKnob.attachTo (processor.apvts, TongaProcessor::masterID());

    // --- Etapa 3 ---
    for (auto* b : { &bankAButton, &bankBButton })
    {
        b->setRadioGroupId (1001);
        b->setClickingTogglesState (true);
        addAndMakeVisible (*b);
    }

    bankAButton.setToggleState (true, juce::dontSendNotification);
    bankAButton.onClick = [this] { if (bankAButton.getToggleState()) setBank (0); };
    bankBButton.onClick = [this] { if (bankBButton.getToggleState()) setBank (1); };

    muteButton.setClickingTogglesState (true);
    soloButton.setClickingTogglesState (true);
    addAndMakeVisible (muteButton);
    addAndMakeVisible (soloButton);

    if (auto* choke = dynamic_cast<juce::AudioParameterChoice*> (processor.apvts.getParameter (TongaProcessor::chokeID (0))))
        chokeBox.addItemList (choke->choices, 1);
    addAndMakeVisible (chokeBox);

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

    setBank (0);
    selectPad (0);

    // El tamaño se fija al final: setSize() llama a resized(), que necesita los componentes ya creados.
    setSize (editorW, editorH);
    startTimerHz (30);
}

TongaEditor::~TongaEditor()
{
    stopTimer();
    reverseAttachment.reset();
    muteAttachment.reset();
    soloAttachment.reset();
    chokeAttachment.reset();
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
// Layout
// ---------------------------------------------------------------------------
juce::Rectangle<int> TongaEditor::getLcdBounds() const           { return { 330, 12, editorW - 330 - 24, 88 }; }
juce::Rectangle<int> TongaEditor::getPadsPanelBounds() const     { return { 20, 112, 500, 488 }; }
juce::Rectangle<int> TongaEditor::getWaveformBounds() const      { return { 540, 112, editorW - 540 - 20, 190 }; }
juce::Rectangle<int> TongaEditor::getControlsPanelBounds() const { return { 540, 312, editorW - 540 - 20, 288 }; }

// Zona de ajustes del pad (nombre, mute, solo, choke, kit) debajo de la grilla de pads.
juce::Rectangle<int> TongaEditor::getStripBounds() const         { return { 34, 126 + 32 + 8 + 232 + 14, 472, 174 }; }

void TongaEditor::resized()
{
    // Fila superior: bancos A/B (izquierda) y kits (derecha)
    auto panel = getPadsPanelBounds().reduced (14);
    auto topRow = panel.removeFromTop (32);
    bankAButton.setBounds (topRow.removeFromLeft (84));
    topRow.removeFromLeft (6);
    bankBButton.setBounds (topRow.removeFromLeft (84));
    loadKitButton.setBounds (topRow.removeFromRight (84));
    topRow.removeFromRight (6);
    saveKitButton.setBounds (topRow.removeFromRight (84));
    panel.removeFromTop (8);

    // Grilla de 8 pads (4 x 2) del banco activo: el pad 1 / 9 queda abajo a la izquierda.
    const int gap = 8;
    const int cellW = (panel.getWidth() - gap * 3) / 4;
    const int cellH = 112;

    for (int i = 0; i < TongaProcessor::numPads; ++i)
    {
        if (pads[(size_t) i] == nullptr)
            return;

        const int local = i % 8;
        const int col = local % 4;
        const int row = 1 - (local / 4);
        pads[(size_t) i]->setBounds (panel.getX() + col * (cellW + gap),
                                     panel.getY() + row * (cellH + gap), cellW, cellH);
    }

    // Ajustes del pad seleccionado
    auto strip = getStripBounds();
    strip.removeFromTop (26);
    auto nameRow = strip.removeFromTop (28);
    nameRow.removeFromLeft (56);
    nameEditor.setBounds (nameRow);
    strip.removeFromTop (12);
    auto msRow = strip.removeFromTop (32);
    muteButton.setBounds (msRow.removeFromLeft (84));
    msRow.removeFromLeft (6);
    soloButton.setBounds (msRow.removeFromLeft (84));
    msRow.removeFromLeft (26);
    msRow.removeFromLeft (60); // etiqueta "CHOKE" (se dibuja en paint)
    chokeBox.setBounds (msRow.removeFromLeft (90).withHeight (28).withY (msRow.getY() + 2));

    waveform.setBounds (getWaveformBounds());

    auto ctl = getControlsPanelBounds().reduced (14);
    ctl.removeFromTop (28); // título del panel

    auto knobRow = ctl.removeFromTop (132);
    const int knobW = knobRow.getWidth() / 5;
    for (auto* k : { &levelKnob, &pitchKnob, &panKnob, &attackKnob, &sustainKnob })
        k->setBounds (knobRow.removeFromLeft (knobW).reduced (2, 0));

    auto bottom = ctl.reduced (0, 6);
    masterKnob.setBounds (bottom.removeFromRight (110));
    reverseButton.setBounds (bottom.removeFromTop (34).removeFromLeft (120));
}

// ---------------------------------------------------------------------------
// Dibujo
// ---------------------------------------------------------------------------
void TongaEditor::paint (juce::Graphics& g)
{
    g.fillAll (TongaColours::background);

    // Carcasa
    auto shell = getLocalBounds().toFloat().reduced (6.0f);
    g.setGradientFill (juce::ColourGradient (TongaColours::panel.brighter (0.08f), 0.0f, shell.getY(),
                                             TongaColours::background, 0.0f, shell.getBottom(), false));
    g.fillRoundedRectangle (shell, 10.0f);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawRoundedRectangle (shell, 10.0f, 1.5f);

    // Logo
    g.setColour (TongaColours::text);
    g.setFont (TongaLookAndFeel::labelFont (40.0f));
    g.drawText ("TONGA", 28, 16, 190, 50, juce::Justification::centredLeft);
    g.setColour (TongaColours::accent);
    g.drawText ("SP-16", 190, 16, 120, 50, juce::Justification::centredLeft);
    g.setColour (TongaColours::textDim);
    g.setFont (TongaLookAndFeel::monoFont (11.0f));
    g.drawText ("16-PAD VST3 SAMPLER", 30, 66, 270, 16, juce::Justification::centredLeft);
    g.setColour (TongaColours::accent);
    g.fillRect (30, 86, 270, 3);

    // LCD
    auto lcd = getLcdBounds().toFloat();
    g.setColour (TongaColours::panelDark);
    g.fillRoundedRectangle (lcd, 6.0f);
    auto screen = lcd.reduced (5.0f);
    g.setColour (TongaColours::lcdBack);
    g.fillRoundedRectangle (screen, 3.0f);

    g.setColour (TongaColours::lcdText);
    g.setFont (TongaLookAndFeel::monoFont (16.0f, true));
    auto text = screen.reduced (10.0f, 3.0f).toNearestInt();
    g.drawText (lcdLine1, text.removeFromTop (22), juce::Justification::centredLeft, true);
    g.setFont (TongaLookAndFeel::monoFont (12.5f));
    g.drawText (lcdLine2, text.removeFromTop (17), juce::Justification::centredLeft, true);
    g.drawText (lcdLine3, text.removeFromTop (17), juce::Justification::centredLeft, true);
    g.drawText (lcdLine4, text.removeFromTop (17), juce::Justification::centredLeft, true);

    // Paneles
    for (auto r : { getPadsPanelBounds(), getControlsPanelBounds() })
    {
        g.setColour (TongaColours::panel);
        g.fillRoundedRectangle (r.toFloat(), 8.0f);
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.drawRoundedRectangle (r.toFloat(), 8.0f, 1.0f);
    }

    // Franja de ajustes del pad
    {
        auto strip = getStripBounds();
        g.setColour (TongaColours::accent);
        g.setFont (TongaLookAndFeel::monoFont (14.0f, true));
        g.drawText ("PAD " + juce::String (selectedPad + 1).paddedLeft ('0', 2), strip.removeFromTop (26),
                    juce::Justification::centredLeft);

        g.setColour (TongaColours::textDim);
        g.setFont (TongaLookAndFeel::monoFont (11.0f, true));
        g.drawText ("NAME", strip.getX(), strip.getY(), 52, 28, juce::Justification::centredLeft);
        g.drawText ("CHOKE", strip.getX() + 28 + 84 + 6 + 84 + 26 - 28, strip.getY() + 40 + 12 - 12 + 2, 60, 28,
                    juce::Justification::centredLeft);

        auto kitRow = getStripBounds().removeFromBottom (34);
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillRoundedRectangle (kitRow.toFloat(), 4.0f);
        g.setColour (TongaColours::textDim);
        g.drawText ("KIT", kitRow.getX() + 10, kitRow.getY(), 34, kitRow.getHeight(), juce::Justification::centredLeft);
        g.setColour (TongaColours::text);
        g.setFont (TongaLookAndFeel::monoFont (13.0f));
        const auto kit = processor.getKitName();
        g.drawText (kit.isEmpty() ? juce::String ("(unsaved)") : kit, kitRow.withTrimmedLeft (48).withTrimmedRight (8),
                    juce::Justification::centredLeft, true);
    }

    auto ctl = getControlsPanelBounds().reduced (14);
    g.setColour (TongaColours::accent);
    g.setFont (TongaLookAndFeel::monoFont (14.0f, true));
    g.drawText ("PAD " + juce::String (selectedPad + 1).paddedLeft ('0', 2), ctl.removeFromTop (26),
                juce::Justification::centredLeft);

    g.setColour (TongaColours::textDim);
    g.setFont (TongaLookAndFeel::labelFont (11.0f, false));
    g.drawFittedText ("Waveform: drag the orange markers = Start / End.\n"
                      "Mouse wheel = zoom, click = preview.\n"
                      "MIDI: C1 (36) to D#2 (51).",
                      getControlsPanelBounds().reduced (16).removeFromBottom (52).withTrimmedRight (120),
                      juce::Justification::bottomLeft, 3);
}

// ---------------------------------------------------------------------------
// Lógica
// ---------------------------------------------------------------------------
void TongaEditor::selectPad (int pad)
{
    selectedPad = juce::jlimit (0, TongaProcessor::numPads - 1, pad);

    for (int i = 0; i < TongaProcessor::numPads; ++i)
        pads[(size_t) i]->setSelected (i == selectedPad);

    auto& apvts = processor.apvts;
    levelKnob.attachTo (apvts, TongaProcessor::levelID (selectedPad));
    pitchKnob.attachTo (apvts, TongaProcessor::pitchID (selectedPad));
    panKnob.attachTo (apvts, TongaProcessor::panID (selectedPad));
    attackKnob.attachTo (apvts, TongaProcessor::attackID (selectedPad));
    sustainKnob.attachTo (apvts, TongaProcessor::sustainID (selectedPad));

    reverseAttachment.reset();
    reverseAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        apvts, TongaProcessor::reverseID (selectedPad), reverseButton);

    muteAttachment.reset();
    soloAttachment.reset();
    chokeAttachment.reset();
    muteAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        apvts, TongaProcessor::muteID (selectedPad), muteButton);
    soloAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        apvts, TongaProcessor::soloID (selectedPad), soloButton);
    chokeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        apvts, TongaProcessor::chokeID (selectedPad), chokeBox);

    const auto info = processor.getPadInfo (selectedPad);
    nameEditor.setText (info.customName, juce::dontSendNotification);
    nameEditor.setTextToShowWhenEmpty (info.sampleName.isNotEmpty() ? info.sampleName : "(pad name)",
                                       TongaColours::textDim);

    syncWaveform();
    updateLcd();
    repaint (getControlsPanelBounds());
    repaint (getStripBounds());
}

void TongaEditor::setBank (int bank)
{
    currentBank = juce::jlimit (0, 1, bank);

    for (int i = 0; i < TongaProcessor::numPads; ++i)
        pads[(size_t) i]->setVisible (i / 8 == currentBank);

    bankAButton.setToggleState (currentBank == 0, juce::dontSendNotification);
    bankBButton.setToggleState (currentBank == 1, juce::dontSendNotification);

    if (selectedPad / 8 != currentBank)
        selectPad (currentBank * 8);
}

void TongaEditor::commitName()
{
    processor.setPadName (selectedPad, nameEditor.getText());
    refreshPad (selectedPad);
    updateLcd();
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

                              safe->repaint (safe->getStripBounds());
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

                              if (missing > 0)
                                  juce::AlertWindow::showMessageBoxAsync (
                                      juce::MessageBoxIconType::InfoIcon, "Kit loaded with missing files",
                                      juce::String (missing) + " sample(s) were not found. Those pads are marked MISSING; "
                                      "the rest of the kit loaded normally.");
                          });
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

void TongaEditor::updateLcd()
{
    const auto info = processor.getPadInfo (selectedPad);
    const auto num = juce::String (selectedPad + 1).paddedLeft ('0', 2);
    auto& apvts = processor.apvts;
    auto value = [&] (const juce::String& id) { return apvts.getRawParameterValue (id)->load(); };

    juce::String l1, l2, l3, l4;

    if (info.loaded)
    {
        l1 = "PAD " + num + (selectedPad < 8 ? "A  " : "B  ") + info.name.toUpperCase();
        l2 = juce::String (info.seconds, 2) + "S  " + juce::String (info.sampleRate / 1000.0, 1) + "KHZ  "
             + (info.channels == 1 ? "MONO" : "STEREO");
    }
    else if (info.missing)
    {
        l1 = "PAD " + num + "  FILE MISSING";
        l2 = info.name.toUpperCase();
    }
    else
    {
        l1 = "PAD " + num + "  EMPTY";
        l2 = "DROP WAV / AIFF HERE";
    }

    l3 = "LVL " + formatDb (value (TongaProcessor::levelID (selectedPad))).toUpperCase()
         + "  PIT " + formatSemitones (value (TongaProcessor::pitchID (selectedPad))).toUpperCase()
         + "  PAN " + formatPan (value (TongaProcessor::panID (selectedPad)))
         + (value (TongaProcessor::muteID (selectedPad)) >= 0.5f ? "  MUTE" : "")
         + (value (TongaProcessor::soloID (selectedPad)) >= 0.5f ? "  SOLO" : "")
         + (value (TongaProcessor::chokeID (selectedPad)) >= 0.5f
                ? "  CHK " + juce::String (juce::roundToInt (value (TongaProcessor::chokeID (selectedPad)))) : "");

    const double startSec = value (TongaProcessor::startID (selectedPad)) * info.seconds;
    const double endSec = value (TongaProcessor::endID (selectedPad)) * info.seconds;

    l4 = "STA " + juce::String (startSec, 3) + "S  END " + juce::String (endSec, 3) + "S  ATK "
         + formatMs (value (TongaProcessor::attackID (selectedPad))).toUpperCase()
         + "  SUS " + formatSustain (value (TongaProcessor::sustainID (selectedPad))).toUpperCase()
         + (value (TongaProcessor::reverseID (selectedPad)) >= 0.5f ? "  REV" : "");

    if (l1 != lcdLine1 || l2 != lcdLine2 || l3 != lcdLine3 || l4 != lcdLine4)
    {
        lcdLine1 = l1;
        lcdLine2 = l2;
        lcdLine3 = l3;
        lcdLine4 = l4;
        repaint (getLcdBounds());
    }
}

void TongaEditor::timerCallback()
{
    forceSoftwareRenderer();

    auto& engine = processor.getEngine();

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

        auto& apvts = processor.apvts;
        pads[(size_t) i]->setFlags (apvts.getRawParameterValue (TongaProcessor::muteID (i))->load() >= 0.5f,
                                    apvts.getRawParameterValue (TongaProcessor::soloID (i))->load() >= 0.5f,
                                    juce::roundToInt (apvts.getRawParameterValue (TongaProcessor::chokeID (i))->load()));
    }

    // Si un kit / el DAW cambió el nombre del pad seleccionado y no se está editando, lo reflejamos.
    if (! nameEditor.hasKeyboardFocus (true))
    {
        const auto custom = processor.getPadInfo (selectedPad).customName;

        if (nameEditor.getText() != custom)
            nameEditor.setText (custom, juce::dontSendNotification);
    }

    // Por si el DAW cargó un estado (kit/proyecto) mientras el editor estaba abierto.
    for (int i = 0; i < TongaProcessor::numPads; ++i)
        refreshPad (i);

    syncWaveform();
    waveform.refresh();

    processor.purgeRetiredSamples();
    updateLcd();
}
