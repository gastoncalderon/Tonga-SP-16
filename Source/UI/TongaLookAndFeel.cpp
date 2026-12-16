#include "TongaLookAndFeel.h"

TongaLookAndFeel::TongaLookAndFeel()
{
    setColour (juce::Slider::textBoxTextColourId, TongaColours::text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Label::textColourId, TongaColours::text);
    setColour (juce::TextButton::buttonColourId, TongaColours::panelLight);
    setColour (juce::TextButton::buttonOnColourId, TongaColours::accent);
    setColour (juce::TextButton::textColourOffId, TongaColours::text);
    setColour (juce::TextButton::textColourOnId, juce::Colours::black);
    setColour (juce::ComboBox::backgroundColourId, TongaColours::panelDark);
    setColour (juce::ComboBox::textColourId, TongaColours::text);
    setColour (juce::ComboBox::outlineColourId, TongaColours::panelLight);
    setColour (juce::ComboBox::arrowColourId, TongaColours::accent);
    setColour (juce::TextEditor::backgroundColourId, TongaColours::panelDark);
    setColour (juce::TextEditor::textColourId, TongaColours::text);
    setColour (juce::TextEditor::outlineColourId, TongaColours::panelLight);
    setColour (juce::TextEditor::focusedOutlineColourId, TongaColours::accent);
    setColour (juce::TextEditor::highlightColourId, TongaColours::accent.withAlpha (0.5f));
    setColour (juce::CaretComponent::caretColourId, TongaColours::accent);
    setColour (juce::PopupMenu::backgroundColourId, TongaColours::panel);
    setColour (juce::PopupMenu::textColourId, TongaColours::text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, TongaColours::accent);
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::black);
}

juce::Font TongaLookAndFeel::monoFont (float height, bool bold)
{
    return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), height,
                                          bold ? juce::Font::bold : juce::Font::plain));
}

juce::Font TongaLookAndFeel::labelFont (float height, bool bold)
{
    return juce::Font (juce::FontOptions (height, bold ? juce::Font::bold : juce::Font::plain));
}

void TongaLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                                         float startAngle, float endAngle, juce::Slider&)
{
    const auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height).reduced (6.0f);
    const float diameter = juce::jmin (bounds.getWidth(), bounds.getHeight());
    const auto area = juce::Rectangle<float> (diameter, diameter).withCentre (bounds.getCentre());
    const auto centre = area.getCentre();
    const float angle = startAngle + sliderPos * (endAngle - startAngle);

    // Marcas de escala alrededor
    const float tickOuter = diameter * 0.5f + 4.0f;
    const float tickInner = diameter * 0.5f + 1.0f;

    for (int i = 0; i <= 10; ++i)
    {
        const float a = startAngle + (float) i / 10.0f * (endAngle - startAngle);
        const float s = std::sin (a), c = std::cos (a);
        g.setColour (TongaColours::textDim);
        g.drawLine (centre.x + s * tickInner, centre.y - c * tickInner,
                    centre.x + s * tickOuter, centre.y - c * tickOuter, 1.0f);
    }

    // Sombra + cuerpo
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillEllipse (area.translated (0.0f, 2.0f));

    g.setGradientFill (juce::ColourGradient (TongaColours::panelLight, centre.x, area.getY(),
                                             TongaColours::panelDark, centre.x, area.getBottom(), false));
    g.fillEllipse (area);

    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawEllipse (area, 1.2f);

    const auto cap = area.reduced (diameter * 0.16f);
    g.setGradientFill (juce::ColourGradient (TongaColours::panel.brighter (0.15f), centre.x, cap.getY(),
                                             TongaColours::panelDark, centre.x, cap.getBottom(), false));
    g.fillEllipse (cap);

    // Indicador
    const float r1 = diameter * 0.18f, r2 = diameter * 0.46f;
    const float s = std::sin (angle), c = std::cos (angle);
    g.setColour (TongaColours::accent);
    g.drawLine (centre.x + s * r1, centre.y - c * r1, centre.x + s * r2, centre.y - c * r2, 3.0f);
}

void TongaLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&,
                                             bool highlighted, bool down)
{
    const auto area = b.getLocalBounds().toFloat().reduced (1.0f);
    const bool on = b.getToggleState();

    auto base = on ? TongaColours::accent : TongaColours::panelLight;
    if (down)             base = base.darker (0.3f);
    else if (highlighted) base = base.brighter (0.12f);

    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.fillRoundedRectangle (area.translated (0.0f, 1.5f), 5.0f);
    g.setGradientFill (juce::ColourGradient (base.brighter (0.15f), area.getX(), area.getY(),
                                             base.darker (0.2f), area.getX(), area.getBottom(), false));
    g.fillRoundedRectangle (area, 5.0f);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawRoundedRectangle (area, 5.0f, 1.0f);
}

juce::Font TongaLookAndFeel::getTextButtonFont (juce::TextButton&, int)
{
    return labelFont (13.0f);
}

juce::Font TongaLookAndFeel::getLabelFont (juce::Label&)
{
    return labelFont (12.0f, false);
}
