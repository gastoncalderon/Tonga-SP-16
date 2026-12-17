#include "MeterComponent.h"
#include "TongaLookAndFeel.h"

void MeterComponent::push (float peakLeft, float peakRight)
{
    // Subida inmediata, caída suave
    const float nl = juce::jmax (peakLeft, levelL * 0.82f);
    const float nr = juce::jmax (peakRight, levelR * 0.82f);

    if (! juce::approximatelyEqual (nl, levelL) || ! juce::approximatelyEqual (nr, levelR))
    {
        levelL = nl;
        levelR = nr;
        repaint();
    }
}

void MeterComponent::paint (juce::Graphics& g)
{
    constexpr int segments = 14;
    const auto b = getLocalBounds().toFloat();

    g.setColour (juce::Colours::black.withAlpha (0.7f));
    g.fillRoundedRectangle (b, 3.0f);

    const float colW = (b.getWidth() - 6.0f) / 2.0f;
    const float segH = (b.getHeight() - 4.0f) / (float) segments;

    for (int ch = 0; ch < 2; ++ch)
    {
        const float level = ch == 0 ? levelL : levelR;
        const float db = juce::Decibels::gainToDecibels (level, -60.0f);

        for (int s = 0; s < segments; ++s)
        {
            const float thresholdDb = -60.0f + (float) (s + 1) * (60.0f / (float) segments);
            const bool lit = db >= thresholdDb - 60.0f / (float) segments * 0.5f;
            const auto base = thresholdDb > -3.0f ? juce::Colour (0xffe5483b)
                            : thresholdDb > -12.0f ? juce::Colour (0xffe8c32a)
                                                   : TongaColours::green;

            const float y = b.getBottom() - 2.0f - (float) (s + 1) * segH;
            g.setColour (lit ? base : base.withAlpha (0.14f));
            g.fillRect (b.getX() + 2.0f + (float) ch * (colW + 2.0f), y + 1.0f, colW, segH - 1.5f);
        }
    }
}
