#pragma once

#include "Common.h"

// Perilla con etiqueta y valor, enlazable a cualquier parámetro del APVTS.
class KnobComponent : public juce::Component
{
public:
    using Formatter = std::function<juce::String (double)>;

    KnobComponent (const juce::String& labelText, Formatter valueFormatter);
    ~KnobComponent() override;

    // Enlaza la perilla a un parámetro (reemplaza el enlace anterior).
    void attachTo (juce::AudioProcessorValueTreeState& apvts, const juce::String& paramID);

    void resized() override;

private:
    juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
    juce::Label label;
    Formatter formatter;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KnobComponent)
};
