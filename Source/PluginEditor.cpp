#include "PluginEditor.h"

namespace
{
    constexpr int editorW = 860;
    constexpr int editorH = 570;

    juce::String formatDb (double v)
    {
        return v <= -59.9 ? juce::String ("-inf dB") : juce::String (v, 1) + " dB";
    }

    juce::String formatSemitones (double v)
    {
        return (v > 0.0 ? "+" : "") + juce::String (v, 2) + " st";
    }
}

TongaEditor::TongaEditor (TongaProcessor& p)
    : AudioProcessorEditor (&p),
      processor (p),
      levelKnob ("LEVEL", formatDb),
      pitchKnob ("PITCH", formatSemitones),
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
        pad->onRequestClear = [this] (int idx) { processor.clearPad (idx); refreshPad (idx); updateLcd(); };

        addAndMakeVisible (*pad);
        pads[(size_t) i] = std::move (pad);
        lastTriggerCount[(size_t) i] = processor.getEngine().getPadTriggerCount (i);
    }

    addAndMakeVisible (levelKnob);
    addAndMakeVisible (pitchKnob);
    addAndMakeVisible (masterKnob);
    masterKnob.attachTo (processor.apvts, TongaProcessor::masterID());

    for (int i = 0; i < TongaProcessor::numPads; ++i)
        refreshPad (i);

    selectPad (0);

    // El tamaño se fija al final: setSize() llama a resized(), que necesita los pads ya creados.
    setSize (editorW, editorH);
    startTimerHz (30);
}

TongaEditor::~TongaEditor()
{
    stopTimer();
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
juce::Rectangle<int> TongaEditor::getLcdBounds() const        { return { 330, 18, editorW - 330 - 24, 76 }; }
juce::Rectangle<int> TongaEditor::getPadsPanelBounds() const  { return { 20, 112, 540, 440 }; }
juce::Rectangle<int> TongaEditor::getControlsPanelBounds() const { return { 580, 112, editorW - 580 - 20, 440 }; }

void TongaEditor::resized()
{
    // Pads 4x4: el pad 1 queda abajo a la izquierda (como en una MPC).
    auto area = getPadsPanelBounds().reduced (14);
    const int gap = 8;
    const int cellW = (area.getWidth() - gap * 3) / 4;
    const int cellH = (area.getHeight() - gap * 3) / 4;

    for (int i = 0; i < TongaProcessor::numPads; ++i)
    {
        if (pads[(size_t) i] == nullptr)
            return;

        const int col = i % 4;
        const int row = 3 - (i / 4);
        pads[(size_t) i]->setBounds (area.getX() + col * (cellW + gap),
                                     area.getY() + row * (cellH + gap), cellW, cellH);
    }

    auto ctl = getControlsPanelBounds().reduced (14);
    ctl.removeFromTop (34); // título del panel
    auto knobs = ctl.removeFromTop (170);
    levelKnob.setBounds (knobs.removeFromLeft (knobs.getWidth() / 2).reduced (4));
    pitchKnob.setBounds (knobs.reduced (4));

    ctl.removeFromTop (30);
    masterKnob.setBounds (ctl.removeFromTop (150).withSizeKeepingCentre (130, 150));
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
    auto text = screen.reduced (10.0f, 4.0f).toNearestInt();
    g.drawText (lcdLine1, text.removeFromTop (22), juce::Justification::centredLeft, true);
    g.setFont (TongaLookAndFeel::monoFont (13.0f));
    g.drawText (lcdLine2, text.removeFromTop (18), juce::Justification::centredLeft, true);
    g.drawText (lcdLine3, text.removeFromTop (18), juce::Justification::centredLeft, true);

    // Paneles
    for (auto r : { getPadsPanelBounds(), getControlsPanelBounds() })
    {
        g.setColour (TongaColours::panel);
        g.fillRoundedRectangle (r.toFloat(), 8.0f);
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.drawRoundedRectangle (r.toFloat(), 8.0f, 1.0f);
    }

    auto ctl = getControlsPanelBounds().reduced (14);
    g.setColour (TongaColours::accent);
    g.setFont (TongaLookAndFeel::monoFont (14.0f, true));
    g.drawText ("PAD " + juce::String (selectedPad + 1).paddedLeft ('0', 2), ctl.removeFromTop (26),
                juce::Justification::centredLeft);

    g.setColour (TongaColours::textDim);
    g.setFont (TongaLookAndFeel::labelFont (11.5f, false));
    g.drawFittedText ("Drop a WAV / AIFF file on a pad.\nRight-click a pad for more options.\n"
                      "MIDI: C1 (36) to D#2 (51).",
                      getControlsPanelBounds().reduced (16).removeFromBottom (52),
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

    levelKnob.attachTo (processor.apvts, TongaProcessor::levelID (selectedPad));
    pitchKnob.attachTo (processor.apvts, TongaProcessor::pitchID (selectedPad));

    updateLcd();
    repaint (getControlsPanelBounds());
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
    updateLcd();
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

    juce::String l1, l2, l3;

    if (info.loaded)
    {
        l1 = "PAD " + num + "  " + info.name.toUpperCase();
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

    const float db = processor.apvts.getRawParameterValue (TongaProcessor::levelID (selectedPad))->load();
    const float st = processor.apvts.getRawParameterValue (TongaProcessor::pitchID (selectedPad))->load();
    l3 = "LVL " + formatDb (db).toUpperCase() + "  PIT " + formatSemitones (st).toUpperCase();

    if (l1 != lcdLine1 || l2 != lcdLine2 || l3 != lcdLine3)
    {
        lcdLine1 = l1;
        lcdLine2 = l2;
        lcdLine3 = l3;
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
    }

    // Por si el DAW cargó un estado (kit/proyecto) mientras el editor estaba abierto.
    for (int i = 0; i < TongaProcessor::numPads; ++i)
        refreshPad (i);

    processor.purgeRetiredSamples();
    updateLcd();
}
