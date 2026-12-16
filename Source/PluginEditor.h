#pragma once

#include "Common.h"
#include "PluginProcessor.h"
#include "Pads/PadComponent.h"
#include "UI/KnobComponent.h"
#include "UI/TongaLookAndFeel.h"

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
    void updateLcd();

    juce::Rectangle<int> getLcdBounds() const;
    juce::Rectangle<int> getPadsPanelBounds() const;
    juce::Rectangle<int> getControlsPanelBounds() const;

    TongaProcessor& processor;
    TongaLookAndFeel lookAndFeel;

    std::array<std::unique_ptr<PadComponent>, TongaProcessor::numPads> pads;
    KnobComponent levelKnob;
    KnobComponent pitchKnob;
    KnobComponent masterKnob;

    int selectedPad = 0;
    std::array<uint32_t, TongaProcessor::numPads> lastTriggerCount {};
    std::array<int, TongaProcessor::numPads> flashFrames {};

    juce::String lcdLine1, lcdLine2, lcdLine3;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::File lastDirectory;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TongaEditor)
};
