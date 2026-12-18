#include "TongaLookAndFeel.h"
#include "Assets.h"

TongaLookAndFeel::TongaLookAndFeel()
{
    setColour (juce::Slider::textBoxTextColourId, TongaColours::text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Label::textColourId, TongaColours::text);
    setColour (juce::TextButton::buttonColourId, TongaColours::panelLight);
    setColour (juce::TextButton::buttonOnColourId, TongaColours::accent);
    setColour (juce::TextButton::textColourOffId, TongaColours::text);
    setColour (juce::TextButton::textColourOnId, TongaColours::text);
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

    // Sombra + perilla (imagen) girada según el valor
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillEllipse (area.translated (0.0f, 2.0f));

    const int d = juce::jmax (8, (int) std::round (diameter));
    const auto knobImage = Assets::scaled (Assets::Id::Knob, d, d);

    if (knobImage.isValid())
        g.drawImageTransformed (knobImage,
                                juce::AffineTransform::rotation (angle, (float) d * 0.5f, (float) d * 0.5f)
                                    .translated (centre.x - (float) d * 0.5f, centre.y - (float) d * 0.5f),
                                false);

    // Marca clara
    const float r1 = diameter * 0.12f, r2 = diameter * 0.42f;
    const float s = std::sin (angle), c = std::cos (angle);
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.drawLine (centre.x + s * r1 + 0.8f, centre.y - c * r1 + 0.8f, centre.x + s * r2 + 0.8f, centre.y - c * r2 + 0.8f, 2.8f);
    g.setColour (juce::Colour (0xffeceef1));
    g.drawLine (centre.x + s * r1, centre.y - c * r1, centre.x + s * r2, centre.y - c * r2, 2.4f);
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

    // Ranura (imagen)
    const auto slot = Assets::scaled (Assets::Id::FaderSlot, 14, juce::jmax (20, height - 8));
    if (slot.isValid())
        g.drawImageAt (slot, (int) std::round (cx - 7.0f), y + 4);

    // Tapa del fader (imagen)
    const auto thumb = Assets::scaled (Assets::Id::FaderThumb, 38, 58);
    if (thumb.isValid())
    {
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillRoundedRectangle (cx - 18.0f, sliderPos - 26.0f, 38.0f, 58.0f, 4.0f);
        g.drawImageAt (thumb, (int) std::round (cx - 19.0f), (int) std::round (sliderPos - 29.0f));
    }
}

void TongaLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&,
                                             bool highlighted, bool down)
{
    const auto bounds = b.getLocalBounds();
    const bool on = b.getToggleState();
    const bool ledStyle = b.getProperties().getWithDefault ("ledStyle", false);

    // Estados: reposo / presionado / encendido (borde verde). Las páginas del LCD usan "hundido" como activo.
    const auto id = (down || (on && ledStyle)) ? Assets::Id::ButtonDown
                  : on                         ? Assets::Id::ButtonLit
                                               : Assets::Id::ButtonUp;

    const int inset = juce::jlimit (5, 11, bounds.getHeight() / 3);
    const auto img = Assets::nineSlice (id, bounds.getWidth(), bounds.getHeight(),
                                        juce::BorderSize<int> (34), juce::BorderSize<int> (inset));

    g.setOpacity (b.isEnabled() ? 1.0f : 0.5f);
    g.drawImageAt (img, 0, 0);

    if (highlighted && b.isEnabled())
    {
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.fillRoundedRectangle (bounds.toFloat().reduced ((float) inset * 0.6f), 3.0f);
    }
}

juce::Font TongaLookAndFeel::getTextButtonFont (juce::TextButton&, int buttonHeight)
{
    return labelFont (buttonHeight < 30 ? 11.5f : 13.0f);
}

juce::Font TongaLookAndFeel::getLabelFont (juce::Label&)
{
    return labelFont (11.5f, false);
}
