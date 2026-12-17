#include "WaveformComponent.h"
#include "TongaLookAndFeel.h"

WaveformComponent::WaveformComponent()
{
    setOpaque (false);
}

void WaveformComponent::setSample (std::shared_ptr<const SampleData> newSample,
                                   juce::RangedAudioParameter* startParameter,
                                   juce::RangedAudioParameter* endParameter)
{
    sample = std::move (newSample);
    startParam = startParameter;
    endParam = endParameter;
    viewStart = 0.0;
    viewEnd = 1.0;
    peaksDirty = true;
    dragMode = DragMode::none;
    repaint();
}

float WaveformComponent::getStart() const { return startParam != nullptr ? startParam->getValue() : 0.0f; }
float WaveformComponent::getEnd() const   { return endParam != nullptr ? endParam->getValue() : 1.0f; }

float WaveformComponent::getMinGap() const
{
    const int len = sample != nullptr ? juce::jmax (1, sample->getNumFrames()) : 1000;
    return juce::jmax (4.0f / (float) len, 1.0e-5f);
}

juce::Rectangle<int> WaveformComponent::getWaveArea() const
{
    return getLocalBounds().reduced (8);
}

double WaveformComponent::fracToX (double frac) const
{
    const auto area = getWaveArea();
    const double span = juce::jmax (1.0e-9, viewEnd - viewStart);
    return area.getX() + (frac - viewStart) / span * area.getWidth();
}

double WaveformComponent::xToFrac (double x) const
{
    const auto area = getWaveArea();
    const double span = viewEnd - viewStart;
    return viewStart + (x - area.getX()) / (double) juce::jmax (1, area.getWidth()) * span;
}

void WaveformComponent::refresh()
{
    const float s = getStart(), e = getEnd();

    if (! juce::exactlyEqual (s, lastStart) || ! juce::exactlyEqual (e, lastEnd))
    {
        lastStart = s;
        lastEnd = e;
        repaint();
    }
}

void WaveformComponent::resized()
{
    peaksDirty = true;
}

void WaveformComponent::rebuildPeaks()
{
    peaksDirty = false;
    const int width = getWaveArea().getWidth();
    peaksWidth = width;
    peaks.assign ((size_t) juce::jmax (0, width), { 0.0f, 0.0f });

    if (sample == nullptr || width <= 0)
        return;

    const auto& buf = sample->getBuffer();
    const int len = sample->getNumFrames();
    const int channels = sample->getNumChannels();
    const double span = viewEnd - viewStart;

    for (int x = 0; x < width; ++x)
    {
        const double f0 = (viewStart + (double) x / width * span) * len;
        const double f1 = (viewStart + (double) (x + 1) / width * span) * len;
        const int a = juce::jlimit (0, len - 1, (int) f0);
        const int b = juce::jlimit (a + 1, len, juce::jmax ((int) f1, a + 1));

        float mn = 0.0f, mx = 0.0f;

        for (int ch = 0; ch < channels; ++ch)
        {
            const float* d = buf.getReadPointer (ch);

            for (int i = a; i < b; ++i)
            {
                mn = juce::jmin (mn, d[i]);
                mx = juce::jmax (mx, d[i]);
            }
        }

        peaks[(size_t) x] = { mn, mx };
    }
}

void WaveformComponent::paint (juce::Graphics& g)
{
    const auto outer = getLocalBounds().toFloat();

    if (! lcdStyle)
    {
        g.setColour (TongaColours::panelDark);
        g.fillRoundedRectangle (outer, 6.0f);
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.drawRoundedRectangle (outer, 6.0f, 1.0f);
    }

    const auto waveColour = lcdStyle ? TongaColours::lcdText : TongaColours::lcdBack;
    const auto markerColour = lcdStyle ? TongaColours::lcdText : TongaColours::accent;

    const auto area = getWaveArea();

    if (sample == nullptr)
    {
        g.setColour (lcdStyle ? TongaColours::lcdText.withAlpha (0.6f) : TongaColours::textDim);
        g.setFont (TongaLookAndFeel::monoFont (12.0f));
        g.drawText ("NO SAMPLE - DROP A WAV / AIFF ON THE PAD", area, juce::Justification::centred);
        return;
    }

    if (peaksDirty || peaksWidth != area.getWidth())
        rebuildPeaks();

    const float midY = (float) area.getCentreY();
    const float halfH = (float) area.getHeight() * 0.5f - 2.0f;

    g.setColour ((lcdStyle ? TongaColours::lcdText : TongaColours::textDim).withAlpha (0.4f));
    g.drawHorizontalLine ((int) midY, (float) area.getX(), (float) area.getRight());

    // Waveform
    g.setColour (waveColour);
    for (int x = 0; x < (int) peaks.size(); ++x)
    {
        const float top = midY - juce::jlimit (-1.0f, 1.0f, peaks[(size_t) x].second) * halfH;
        const float bottom = midY - juce::jlimit (-1.0f, 1.0f, peaks[(size_t) x].first) * halfH;
        g.fillRect ((float) (area.getX() + x), top, 1.0f, juce::jmax (1.0f, bottom - top));
    }

    // Zonas fuera de Start / End (no se reproducen)
    const float sx = (float) juce::jlimit ((double) area.getX(), (double) area.getRight(), fracToX (getStart()));
    const float ex = (float) juce::jlimit ((double) area.getX(), (double) area.getRight(), fracToX (getEnd()));

    g.setColour (lcdStyle ? TongaColours::lcdBack.withAlpha (0.72f) : juce::Colours::black.withAlpha (0.55f));
    g.fillRect ((float) area.getX(), (float) area.getY(), sx - (float) area.getX(), (float) area.getHeight());
    g.fillRect (ex, (float) area.getY(), (float) area.getRight() - ex, (float) area.getHeight());

    // Marcadores
    auto drawMarker = [&] (double frac, bool isStart)
    {
        const float x = (float) fracToX (frac);

        if (x < (float) area.getX() - 1.0f || x > (float) area.getRight() + 1.0f)
            return;

        g.setColour (markerColour);
        g.fillRect (x - 1.0f, (float) area.getY(), 2.0f, (float) area.getHeight());

        juce::Path handle;
        const float y = (float) area.getY();
        const float dir = isStart ? 1.0f : -1.0f;
        handle.addTriangle (x, y, x + dir * 10.0f, y, x, y + 12.0f);
        g.fillPath (handle);
    };

    drawMarker (getStart(), true);
    drawMarker (getEnd(), false);

    // Indicador de zoom
    const double span = viewEnd - viewStart;
    if (span < 0.999)
    {
        g.setColour (TongaColours::text);
        g.setFont (TongaLookAndFeel::monoFont (11.0f));
        auto zoomArea = area;
        g.drawText ("ZOOM x" + juce::String (1.0 / span, 1), zoomArea.removeFromBottom (14),
                    juce::Justification::centredRight);
    }
}

WaveformComponent::DragMode WaveformComponent::hitTestMarkers (float x) const
{
    const float ds = std::abs (x - (float) fracToX (getStart()));
    const float de = std::abs (x - (float) fracToX (getEnd()));
    constexpr float tolerance = 8.0f;

    if (ds <= tolerance && ds <= de) return DragMode::start;
    if (de <= tolerance)             return DragMode::end;
    return DragMode::pan;
}

void WaveformComponent::setParameter (juce::RangedAudioParameter* p, float value)
{
    if (p != nullptr)
        p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void WaveformComponent::mouseDown (const juce::MouseEvent& e)
{
    if (sample == nullptr)
        return;

    dragMode = hitTestMarkers ((float) e.x);
    moved = false;
    panViewStartAtDown = viewStart;

    if (dragMode == DragMode::start && startParam != nullptr) startParam->beginChangeGesture();
    if (dragMode == DragMode::end && endParam != nullptr)     endParam->beginChangeGesture();
}

void WaveformComponent::mouseDrag (const juce::MouseEvent& e)
{
    if (sample == nullptr || dragMode == DragMode::none)
        return;

    if (e.getDistanceFromDragStart() > 3)
        moved = true;

    const float gap = getMinGap();

    if (dragMode == DragMode::start)
    {
        const float f = (float) juce::jlimit (0.0, (double) (getEnd() - gap), xToFrac ((double) e.x));
        setParameter (startParam, f);
    }
    else if (dragMode == DragMode::end)
    {
        const float f = (float) juce::jlimit ((double) (getStart() + gap), 1.0, xToFrac ((double) e.x));
        setParameter (endParam, f);
    }
    else if (dragMode == DragMode::pan)
    {
        const double span = viewEnd - viewStart;

        if (span < 0.999)
        {
            const double delta = -(double) e.getDistanceFromDragStartX() / (double) juce::jmax (1, getWaveArea().getWidth()) * span;
            viewStart = juce::jlimit (0.0, 1.0 - span, panViewStartAtDown + delta);
            viewEnd = viewStart + span;
            peaksDirty = true;
        }
    }

    repaint();
}

void WaveformComponent::mouseUp (const juce::MouseEvent&)
{
    if (dragMode == DragMode::start && startParam != nullptr) startParam->endChangeGesture();
    if (dragMode == DragMode::end && endParam != nullptr)     endParam->endChangeGesture();

    // Clic simple (sin arrastrar) = preescucha
    if (dragMode == DragMode::pan && ! moved && onPreview)
        onPreview();

    dragMode = DragMode::none;
}

void WaveformComponent::mouseMove (const juce::MouseEvent& e)
{
    if (sample == nullptr)
    {
        setMouseCursor (juce::MouseCursor::NormalCursor);
        return;
    }

    setMouseCursor (hitTestMarkers ((float) e.x) == DragMode::pan ? juce::MouseCursor::NormalCursor
                                                                  : juce::MouseCursor::LeftRightResizeCursor);
}

void WaveformComponent::mouseDoubleClick (const juce::MouseEvent&)
{
    viewStart = 0.0;
    viewEnd = 1.0;
    peaksDirty = true;
    repaint();
}

void WaveformComponent::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (sample == nullptr || juce::exactlyEqual (wheel.deltaY, 0.0f))
        return;

    const double span = viewEnd - viewStart;
    const double minSpan = juce::jmax (64.0 / (double) juce::jmax (1, sample->getNumFrames()), 1.0e-6);
    const double newSpan = juce::jlimit (minSpan, 1.0, span * (wheel.deltaY > 0.0f ? 0.8 : 1.25));

    const double anchor = juce::jlimit (0.0, 1.0, xToFrac ((double) e.x));
    const double relative = (anchor - viewStart) / span;

    viewStart = juce::jlimit (0.0, 1.0 - newSpan, anchor - relative * newSpan);
    viewEnd = viewStart + newSpan;
    peaksDirty = true;
    repaint();
}
