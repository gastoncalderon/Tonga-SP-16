#include "PadComponent.h"
#include "UI/TongaLookAndFeel.h"

PadComponent::PadComponent (int padIndex) : index (padIndex)
{
    setRepaintsOnMouseActivity (false);
}

void PadComponent::setInfo (const juce::String& sampleName, bool hasSample, bool isMissing)
{
    if (name == sampleName && loaded == hasSample && missing == isMissing)
        return;

    name = sampleName;
    loaded = hasSample;
    missing = isMissing;
    repaint();
}

void PadComponent::setSelected (bool shouldBeSelected)
{
    if (selected != shouldBeSelected)
    {
        selected = shouldBeSelected;
        repaint();
    }
}

void PadComponent::setActive (bool isActive)
{
    if (active != isActive)
    {
        active = isActive;
        repaint();
    }
}

void PadComponent::setDimmed (bool shouldBeDimmed)
{
    if (dimmed != shouldBeDimmed)
    {
        dimmed = shouldBeDimmed;
        repaint();
    }
}

void PadComponent::setFlags (bool isMuted, bool isSolo, int chokeGroupNumber)
{
    if (muted != isMuted || solo != isSolo || chokeGroup != chokeGroupNumber)
    {
        muted = isMuted;
        solo = isSolo;
        chokeGroup = chokeGroupNumber;
        repaint();
    }
}

bool PadComponent::isSupportedFile (const juce::File& f)
{
    return f.hasFileExtension ("wav;aif;aiff");
}

void PadComponent::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat().reduced (2.0f);
    const bool compact = getWidth() < 100;

    // Marco hundido
    g.setColour (TongaColours::panelDark);
    g.fillRoundedRectangle (bounds, 9.0f);

    // Cuerpo del pad (goma)
    const auto body = bounds.reduced (3.0f);
    const auto top = down ? juce::Colour (0xff25272c) : juce::Colour (0xff3a3d44);
    const auto bottom = down ? juce::Colour (0xff1a1b1f) : juce::Colour (0xff24262b);
    g.setGradientFill (juce::ColourGradient (top, body.getX(), body.getY(), bottom, body.getX(), body.getBottom(), false));
    g.fillRoundedRectangle (body, 7.0f);

    if (active)
    {
        g.setColour (TongaColours::accent.withAlpha (0.55f));
        g.fillRoundedRectangle (body, 7.0f);
    }

    if (dragOver)
    {
        g.setColour (TongaColours::accent.withAlpha (0.20f));
        g.fillRoundedRectangle (body, 7.0f);
    }

    if (dimmed)
    {
        g.setColour (juce::Colours::black.withAlpha (0.28f));
        g.fillRoundedRectangle (body, 7.0f);
    }

    if (muted)
    {
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillRoundedRectangle (body, 7.0f);
    }

    g.setColour (selected ? TongaColours::accent : juce::Colours::black.withAlpha (0.55f));
    g.drawRoundedRectangle (body, 7.0f, selected ? 2.0f : 1.0f);

    // Número
    g.setColour (TongaColours::text);
    g.setFont (TongaLookAndFeel::monoFont (compact ? 12.0f : 15.0f, true));
    g.drawText (juce::String ((index % 16) + 1),
                body.reduced (8.0f, 6.0f).withHeight (18.0f).toNearestInt(), juce::Justification::topLeft);

    // Etiquetas de estado (mute / solo / choke)
    {
        juce::String tags;
        if (muted)          tags << "MUTE ";
        if (solo)           tags << "SOLO ";
        if (chokeGroup > 0) tags << "CH" << juce::String (chokeGroup);

        if (tags.isNotEmpty())
        {
            g.setColour (muted ? TongaColours::led : TongaColours::accent);
            g.setFont (TongaLookAndFeel::monoFont (compact ? 9.0f : 11.0f, true));
            g.drawText (tags.trim(), body.reduced (8.0f, 6.0f).withHeight (18.0f).withTrimmedRight (22.0f).toNearestInt(),
                        juce::Justification::topRight);
        }
    }

    // LED de actividad
    const auto ledArea = juce::Rectangle<float> (compact ? 7.0f : 10.0f, compact ? 7.0f : 10.0f).withCentre ({ body.getRight() - (compact ? 11.0f : 15.0f), body.getY() + (compact ? 11.0f : 15.0f) });
    g.setColour (active ? TongaColours::led : (loaded ? TongaColours::led.withAlpha (0.22f) : juce::Colours::black.withAlpha (0.5f)));
    g.fillEllipse (ledArea);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawEllipse (ledArea, 1.0f);

    // Nombre del sample
    auto nameArea = body.reduced (8.0f, 6.0f).removeFromBottom (compact ? 24.0f : 32.0f).toNearestInt();

    if (loaded)
    {
        g.setColour (TongaColours::text);
        g.setFont (TongaLookAndFeel::labelFont (compact ? 10.5f : 12.5f));
        g.drawFittedText (name.toUpperCase(), nameArea, juce::Justification::bottomLeft, 2);
    }
    else if (missing)
    {
        g.setColour (TongaColours::led);
        g.setFont (TongaLookAndFeel::labelFont (compact ? 9.0f : 11.5f));
        g.drawFittedText ("MISSING: " + name.toUpperCase(), nameArea, juce::Justification::bottomLeft, 2);
    }
    else
    {
        g.setColour (TongaColours::textDim);
        g.setFont (TongaLookAndFeel::labelFont (compact ? 9.0f : 11.5f, false));
        g.drawFittedText ("EMPTY", nameArea, juce::Justification::bottomLeft, 1);
    }
}

void PadComponent::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
    {
        if (onSelect) onSelect (index);
        showContextMenu();
        return;
    }

    down = true;
    repaint();

    if (onSelect) onSelect (index);

    // Más abajo en el pad = más fuerte (0.5 a 1.0).
    const float h = (float) juce::jmax (1, getHeight());
    const float velocity = 0.5f + 0.5f * juce::jlimit (0.0f, 1.0f, e.position.y / h);

    if (onTrigger) onTrigger (index, velocity);
}

void PadComponent::mouseUp (const juce::MouseEvent&)
{
    if (down)
    {
        down = false;
        repaint();
        if (onRelease) onRelease (index);
    }
}

void PadComponent::showContextMenu()
{
    juce::PopupMenu menu;
    menu.addItem (1, "Load sample...");
    menu.addItem (2, "Clear pad", loaded || missing);

    juce::Component::SafePointer<PadComponent> safe (this);

    menu.showMenuAsync (juce::PopupMenu::Options(), [safe] (int result)
    {
        if (safe == nullptr)
            return;

        if (result == 1 && safe->onRequestLoad)  safe->onRequestLoad (safe->index);
        if (result == 2 && safe->onRequestClear) safe->onRequestClear (safe->index);
    });
}

bool PadComponent::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (const auto& f : files)
        if (isSupportedFile (juce::File (f)))
            return true;

    return false;
}

void PadComponent::fileDragEnter (const juce::StringArray&, int, int)
{
    dragOver = true;
    repaint();
}

void PadComponent::fileDragExit (const juce::StringArray&)
{
    dragOver = false;
    repaint();
}

void PadComponent::filesDropped (const juce::StringArray& files, int, int)
{
    dragOver = false;
    repaint();

    for (const auto& f : files)
    {
        const juce::File file (f);

        if (isSupportedFile (file))
        {
            if (onFileDropped) onFileDropped (index, file);
            break; // un archivo por pad
        }
    }
}
