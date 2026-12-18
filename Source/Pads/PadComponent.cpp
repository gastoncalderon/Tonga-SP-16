#include "PadComponent.h"
#include "UI/Assets.h"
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
    const auto bounds = getLocalBounds();
    const bool compact = getWidth() < 100;

    // Imagen según el estado: encendido (ámbar) > seleccionado (borde naranja) > reposo
    const auto id = active   ? Assets::Id::PadActive
                  : selected ? Assets::Id::PadSelected
                             : Assets::Id::PadRest;

    const auto img = Assets::scaled (id, bounds.getWidth(), bounds.getHeight());
    g.drawImageAt (img, 0, 0);

    const auto body = bounds.toFloat().reduced (compact ? 9.0f : 12.0f);

    if (down)
    {
        g.setColour (juce::Colours::black.withAlpha (0.28f));
        g.fillRoundedRectangle (body, 5.0f);
    }

    if (dragOver)
    {
        g.setColour (TongaColours::accent.withAlpha (0.35f));
        g.fillRoundedRectangle (body, 5.0f);
    }

    if (dimmed)
    {
        g.setColour (juce::Colours::black.withAlpha (0.28f));
        g.fillRoundedRectangle (body, 5.0f);
    }

    if (muted)
    {
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillRoundedRectangle (body, 5.0f);
    }

    const auto textColour = active ? juce::Colour (0xff231705) : juce::Colour (0xffd5d7db);

    // Número (dentro del banco: 1..16)
    g.setColour (textColour);
    g.setFont (TongaLookAndFeel::monoFont (compact ? 13.0f : 16.0f, true));
    g.drawText (juce::String ((index % 16) + 1), body.reduced (3.0f, 1.0f).withHeight (18.0f).toNearestInt(),
                juce::Justification::topLeft);

    // Etiquetas de estado (mute / solo / choke)
    {
        juce::String tags;
        if (muted)          tags << "MUTE ";
        if (solo)           tags << "SOLO ";
        if (chokeGroup > 0) tags << "CH" << juce::String (chokeGroup);

        if (tags.isNotEmpty())
        {
            g.setColour (active ? textColour : (muted ? TongaColours::led : TongaColours::accent));
            g.setFont (TongaLookAndFeel::monoFont (compact ? 9.0f : 11.0f, true));
            g.drawText (tags.trim(), body.reduced (3.0f, 1.0f).withHeight (18.0f).toNearestInt(),
                        juce::Justification::topRight);
        }
    }

    // Nombre del sample
    const auto nameArea = body.reduced (3.0f, 1.0f).removeFromBottom (compact ? 22.0f : 30.0f).toNearestInt();

    if (loaded)
    {
        g.setColour (textColour);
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
        g.setColour (textColour.withAlpha (0.55f));
        g.setFont (TongaLookAndFeel::labelFont (compact ? 9.5f : 11.5f, false));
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
