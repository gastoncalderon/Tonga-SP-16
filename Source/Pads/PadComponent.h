#pragma once

#include "Common.h"

// Un pad cuadrado: dispara con clic, acepta archivos arrastrados y muestra actividad.
class PadComponent : public juce::Component,
                     public juce::FileDragAndDropTarget
{
public:
    explicit PadComponent (int padIndex);

    // Callbacks que conecta el editor
    std::function<void (int pad, float velocity)> onTrigger;
    std::function<void (int pad)> onRelease;
    std::function<void (int pad)> onSelect;
    std::function<void (int pad, const juce::File&)> onFileDropped;
    std::function<void (int pad)> onRequestLoad;
    std::function<void (int pad)> onRequestClear;

    void setInfo (const juce::String& sampleName, bool hasSample, bool isMissing);
    void setSelected (bool shouldBeSelected);
    void setActive (bool isActive);
    void setDimmed (bool shouldBeDimmed);
    void setFlags (bool isMuted, bool isSolo, int chokeGroupNumber);

    static bool isSupportedFile (const juce::File& f);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray& files, int x, int y) override;
    void fileDragExit (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int x, int y) override;

private:
    void showContextMenu();

    int index;
    juce::String name;
    bool loaded = false, missing = false;
    bool selected = false, active = false, down = false, dragOver = false;
    bool muted = false, solo = false, dimmed = false;
    int chokeGroup = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PadComponent)
};
