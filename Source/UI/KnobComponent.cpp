#include "KnobComponent.h"
#include "TongaLookAndFeel.h"

KnobComponent::KnobComponent (const juce::String& labelText, Formatter valueFormatter)
    : formatter (std::move (valueFormatter))
{
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 90, 18);
    slider.setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
    slider.setMouseDragSensitivity (180);
    addAndMakeVisible (slider);

    label.setText (labelText, juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    label.setFont (TongaLookAndFeel::labelFont (13.0f));
    label.setColour (juce::Label::textColourId, TongaColours::text);
    addAndMakeVisible (label);
}

KnobComponent::~KnobComponent()
{
    attachment.reset(); // el attachment debe destruirse antes que el slider
}

void KnobComponent::attachTo (juce::AudioProcessorValueTreeState& apvts, const juce::String& paramID)
{
    attachment.reset();
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, paramID, slider);

    // Formato de texto propio (el attachment instala el suyo, por eso va después).
    slider.textFromValueFunction = formatter;
    slider.updateText();
}

void KnobComponent::resized()
{
    auto b = getLocalBounds();
    label.setBounds (b.removeFromTop (18));
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, juce::jmax (40, getWidth()), 18);
    slider.setBounds (b);
}
