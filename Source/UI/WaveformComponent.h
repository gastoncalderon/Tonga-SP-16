#pragma once

#include "Common.h"
#include "Engine/SampleData.h"

// Muestra la waveform del pad seleccionado con marcadores Start / End arrastrables.
//  - Arrastrar un marcador: cambia Start / End (edición no destructiva, parámetros del plugin).
//  - Rueda del mouse: zoom centrado en el cursor.
//  - Arrastrar fuera de los marcadores (con zoom): desplaza la vista.
//  - Clic simple sobre la waveform: preescucha (dispara el pad).
//  - Doble clic: vuelve al zoom completo.
class WaveformComponent : public juce::Component
{
public:
    WaveformComponent();

    // Cambia el sample mostrado y los parámetros Start / End a los que está enlazado.
    void setSample (std::shared_ptr<const SampleData> newSample,
                    juce::RangedAudioParameter* startParameter,
                    juce::RangedAudioParameter* endParameter);

    // En modo LCD no dibuja fondo: se ve sobre la pantalla verde del editor.
    void setLcdStyle (bool shouldUseLcdStyle) { lcdStyle = shouldUseLcdStyle; repaint(); }

    const SampleData* getSampleData() const noexcept { return sample.get(); }

    // Se llama desde el timer del editor: repinta si cambiaron Start / End (p. ej. por automatización).
    void refresh();

    std::function<void()> onPreview;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    enum class DragMode { none, start, end, pan };

    float getStart() const;
    float getEnd() const;
    float getMinGap() const;
    double fracToX (double frac) const;
    double xToFrac (double x) const;
    juce::Rectangle<int> getWaveArea() const;
    void rebuildPeaks();
    void setParameter (juce::RangedAudioParameter* p, float value);
    DragMode hitTestMarkers (float x) const;

    std::shared_ptr<const SampleData> sample;
    juce::RangedAudioParameter* startParam = nullptr;
    juce::RangedAudioParameter* endParam = nullptr;

    double viewStart = 0.0, viewEnd = 1.0;
    std::vector<std::pair<float, float>> peaks; // min/max por columna de pixeles
    bool peaksDirty = true;
    int peaksWidth = 0;

    DragMode dragMode = DragMode::none;
    double panViewStartAtDown = 0.0;
    bool moved = false;
    float lastStart = -1.0f, lastEnd = -1.0f;
    bool lcdStyle = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WaveformComponent)
};
