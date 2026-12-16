#pragma once

#include "Common.h"
#include "PluginProcessor.h"
#include "Pads/PadComponent.h"
#include "UI/KnobComponent.h"
#include "UI/TongaLookAndFeel.h"
#include "UI/WaveformComponent.h"

class TongaEditor : public juce::AudioProcessorEditor,
                    private juce::Timer
{
public:
    explicit TongaEditor (TongaProcessor&);
    ~TongaEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void parentHierarchyChanged() override;
    void visibilityChanged() override;

private:
    void timerCallback() override;
    void forceSoftwareRenderer();

    void selectPad (int pad);
    void loadFileIntoPad (int pad, const juce::File& file);
    void requestLoadDialog (int pad);
    void refreshPad (int pad);
    void syncWaveform();
    void setBank (int bank);
    void commitName();
    void requestSaveKit();
    void requestLoadKit();
    void updateLcd();

    juce::Rectangle<int> getLcdBounds() const;
    juce::Rectangle<int> getPadsPanelBounds() const;
    juce::Rectangle<int> getWaveformBounds() const;
    juce::Rectangle<int> getControlsPanelBounds() const;
    juce::Rectangle<int> getStripBounds() const;

    TongaProcessor& processor;
    TongaLookAndFeel lookAndFeel;

    std::array<std::unique_ptr<PadComponent>, TongaProcessor::numPads> pads;
    WaveformComponent waveform;
    KnobComponent levelKnob;
    KnobComponent pitchKnob;
    KnobComponent panKnob;
    KnobComponent attackKnob;
    KnobComponent sustainKnob;
    KnobComponent masterKnob;
    juce::TextButton reverseButton { "REVERSE" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> reverseAttachment;

    // Etapa 3: bancos, mute/solo/choke, nombres y kits
    juce::TextButton bankAButton { "BANK A" }, bankBButton { "BANK B" };
    juce::TextButton saveKitButton { "SAVE KIT" }, loadKitButton { "LOAD KIT" };
    juce::TextButton muteButton { "MUTE" }, soloButton { "SOLO" };
    juce::ComboBox chokeBox;
    juce::TextEditor nameEditor;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> muteAttachment, soloAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> chokeAttachment;
    int currentBank = 0;

    int selectedPad = 0;
    std::array<uint32_t, TongaProcessor::numPads> lastTriggerCount {};
    std::array<int, TongaProcessor::numPads> flashFrames {};

    juce::String lcdLine1, lcdLine2, lcdLine3, lcdLine4;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::File lastDirectory, lastKitDirectory;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TongaEditor)
};
