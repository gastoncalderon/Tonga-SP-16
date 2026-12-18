#pragma once

#include "Common.h"

namespace TongaColours
{
    const juce::Colour background  { 0xff1f2125 };
    const juce::Colour panel       { 0xff2c2f35 };
    const juce::Colour panelLight  { 0xff3d414a };
    const juce::Colour panelDark   { 0xff16171a };
    const juce::Colour accent      { 0xffe8742a }; // naranja
    const juce::Colour led         { 0xffe5483b };
    const juce::Colour text        { 0xffc9ccd2 };
    const juce::Colour textDim     { 0xff7d828c };
    const juce::Colour lcdBack     { 0xff93c955 };
    const juce::Colour lcdText     { 0xff12200a };
    const juce::Colour green       { 0xff7bd34b };
}

// Perillas estilo hardware: cuerpo metálico oscuro con marca naranja.
class TongaLookAndFeel : public juce::LookAndFeel_V4
{
public:
    TongaLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height, float sliderPos,
                           float rotaryStartAngle, float rotaryEndAngle, juce::Slider&) override;

    void drawLinearSlider (juce::Graphics&, int x, int y, int width, int height, float sliderPos,
                           float minSliderPos, float maxSliderPos, juce::Slider::SliderStyle, juce::Slider&) override;

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour& backgroundColour,
                               bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
    juce::Font getLabelFont (juce::Label&) override;

    static juce::Font monoFont (float height, bool bold = false);
    static juce::Font labelFont (float height, bool bold = true);
};
