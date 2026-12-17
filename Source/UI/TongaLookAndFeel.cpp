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
    const auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height).reduced (5.0f);
    const float diameter = juce::jmin (bounds.getWidth(), bounds.getHeight());
    const auto area = juce::Rectangle<float> (diameter, diameter).withCentre (bounds.getCentre());
    const auto centre = area.getCentre();
    const float angle = startAngle + sliderPos * (endAngle - startAngle);

    // Marcas de escala alrededor
    const float tickOuter = diameter * 0.5f + 4.0f;
    const float tickInner = diameter * 0.5f + 1.5f;

    for (int i = 0; i <= 10; ++i)
    {
        const float a = startAngle + (float) i / 10.0f * (endAngle - startAngle);
        const float s = std::sin (a), c = std::cos (a);
        g.setColour (TongaColours::text.withAlpha (i == 0 || i == 5 || i == 10 ? 0.75f : 0.4f));
        g.drawLine (centre.x + s * tickInner, centre.y - c * tickInner,
                    centre.x + s * tickOuter, centre.y - c * tickOuter, 1.0f);
    }

    // Sombra + cuerpo negro mate con borde estriado
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillEllipse (area.translated (0.0f, 2.0f));

    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4a4d53), centre.x, area.getY(),
                                             juce::Colour (0xff0e0f11), centre.x, area.getBottom(), false));
    g.fillEllipse (area);

    const auto cap = area.reduced (diameter * 0.10f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2b2d31), centre.x - diameter * 0.2f, cap.getY(),
                                             juce::Colour (0xff111214), centre.x + diameter * 0.2f, cap.getBottom(), false));
    g.fillEllipse (cap);

    g.setColour (juce::Colours::white.withAlpha (0.08f));
    g.drawEllipse (cap, 1.0f);

    // Marca clara
    const float r1 = diameter * 0.12f, r2 = diameter * 0.42f;
    const float s = std::sin (angle), c = std::cos (angle);
    g.setColour (juce::Colour (0xffe9ebee));
    g.drawLine (centre.x + s * r1, centre.y - c * r1, centre.x + s * r2, centre.y - c * r2, 2.6f);
}

void TongaLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                                         float minSliderPos, float maxSliderPos,
                                         juce::Slider::SliderStyle style, juce::Slider& slider)
{
    if (style != juce::Slider::LinearVertical)
    {
        LookAndFeel_V4::drawLinearSlider (g, x, y, width, height, sliderPos, minSliderPos, maxSliderPos, style, slider);
        return;
    }

    const float cx = (float) x + (float) width * 0.5f;

    // Marcas de escala
    for (int i = 0; i <= 10; ++i)
    {
        const float ty = (float) y + 14.0f + (float) i / 10.0f * ((float) height - 28.0f);
        g.setColour (TongaColours::text.withAlpha (i % 5 == 0 ? 0.7f : 0.35f));
        g.drawHorizontalLine ((int) ty, cx - 16.0f, cx - 9.0f);
        g.drawHorizontalLine ((int) ty, cx + 9.0f, cx + 16.0f);
    }

    // Ranura
    g.setColour (juce::Colours::black.withAlpha (0.85f));
    g.fillRoundedRectangle (cx - 3.0f, (float) y + 6.0f, 6.0f, (float) height - 12.0f, 3.0f);

    // Tapa (metal con línea central)
    const juce::Rectangle<float> thumb (cx - 14.0f, sliderPos - 18.0f, 28.0f, 36.0f);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.fillRoundedRectangle (thumb.translated (0.0f, 2.0f), 4.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffa9adb4), thumb.getX(), thumb.getY(),
                                             juce::Colour (0xff4b4e54), thumb.getX(), thumb.getBottom(), false));
    g.fillRoundedRectangle (thumb, 4.0f);
    g.setColour (juce::Colours::black.withAlpha (0.7f));
    g.drawRoundedRectangle (thumb, 4.0f, 1.0f);
    g.setColour (juce::Colour (0xff17181a));
    g.fillRect (thumb.getX() + 3.0f, thumb.getCentreY() - 1.0f, thumb.getWidth() - 6.0f, 2.0f);
}

void TongaLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&,
                                             bool highlighted, bool down)
{
    const auto area = b.getLocalBounds().toFloat().reduced (1.0f);
    const bool on = b.getToggleState();

    auto base = on ? (b.getProperties().getWithDefault ("greenOn", false) ? TongaColours::green : TongaColours::accent)
                   : TongaColours::panelLight;
    if (b.getProperties().getWithDefault ("ledStyle", false))
        base = on ? TongaColours::panelLight.brighter (0.3f) : TongaColours::panelLight;
    if (! b.isEnabled())  base = base.withMultipliedBrightness (0.7f);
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

juce::Font TongaLookAndFeel::getTextButtonFont (juce::TextButton&, int buttonHeight)
{
    return labelFont (buttonHeight < 30 ? 11.5f : 13.0f);
}

juce::Font TongaLookAndFeel::getLabelFont (juce::Label&)
{
    return labelFont (11.5f, false);
}
