#pragma once

#include "Common.h"
#include "PluginProcessor.h"
#include "Pads/PadComponent.h"
#include "UI/KnobComponent.h"
#include "UI/MeterComponent.h"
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
    struct Group
    {
        const char* title;
        int row, firstCell, numCells;
    };

    struct LcdText
    {
        juce::String header, name, params, bottomLeft, bottomRight;
        juce::StringArray rows;
        juce::String signature;
    };

    void timerCallback() override;
    void forceSoftwareRenderer();
    void buildBackground();

    void selectPad (int pad);
    void setBank (int bank);
    void setPage (int page);
    void loadFileIntoPad (int pad, const juce::File& file);
    void requestLoadDialog (int pad);
    void requestSaveKit();
    void requestLoadKit();
    void refreshPad (int pad);
    void syncWaveform();
    void commitName();
    void updateLcd();
    void syncChoiceButtons();
    void setChoice (const juce::String& paramID, int index);
    int getChoice (const juce::String& paramID) const;

    static const std::array<Group, 8>& getGroups();
    juce::Rectangle<int> getLcdBezel() const;
    juce::Rectangle<int> getLcdScreen() const;
    juce::Rectangle<int> getLowerLeftPanel() const;
    juce::Rectangle<int> getKnobCell (int row, int cell, int numCells = 1) const;

    TongaProcessor& processor;
    TongaLookAndFeel lookAndFeel;
    juce::Image background;

    std::array<std::unique_ptr<PadComponent>, TongaProcessor::numPads> pads;
    WaveformComponent waveform;

    // Perillas
    KnobComponent tsAttackKnob, tsSustainKnob;
    KnobComponent pitchKnob, fineKnob;
    KnobComponent levelKnob, panKnob;
    KnobComponent attackKnob, sustainKnob;
    KnobComponent cutoffKnob, resonanceKnob;
    KnobComponent bitsKnob, rateKnob, driveKnob;

    juce::Slider dataKnob { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox };
    juce::Slider masterFader { juce::Slider::LinearVertical, juce::Slider::NoTextBox };
    MeterComponent meter;

    // Botones
    juce::TextButton bankAButton { "A" }, bankBButton { "B" };
    std::array<juce::TextButton, 6> pageButtons;
    std::array<juce::TextButton, 8> chokeButtons;
    std::array<juce::TextButton, 3> filterModeButtons;
    juce::TextButton reverseButton { "REVERSE" }, muteButton { "MUTE" }, soloButton { "SOLO" };
    juce::TextButton spButton { "SP CHARACTER" };
    juce::TextButton saveKitButton { "SAVE KIT" }, loadKitButton { "LOAD KIT" };
    juce::TextEditor nameEditor;

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> masterAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> reverseAttachment, muteAttachment,
                                                                          soloAttachment, spAttachment;

    int selectedPad = 0;
    int currentBank = 0;
    int currentPage = 0;
    bool updatingData = false;

    std::array<uint32_t, TongaProcessor::numPads> lastTriggerCount {};
    std::array<int, TongaProcessor::numPads> flashFrames {};

    LcdText lcd;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::File lastDirectory, lastKitDirectory;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TongaEditor)
};
