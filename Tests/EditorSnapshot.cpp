// Genera una captura PNG del editor (sin DAW) para revisar el diseño.
// Uso: EditorSnapshot salida.png
#include "Common.h"
#include "PluginProcessor.h"
#include "PluginEditor.h"

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;

    const juce::File out (argc > 1 ? argv[1] : "editor.png");

    TongaProcessor processor;
    processor.prepareToPlay (44100.0, 512);

    // Sample de prueba: seno con envolvente, guardado como WAV temporal
    auto wav = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("tonga_test_kick.wav");
    {
        juce::WavAudioFormat fmt;
        wav.deleteFile();
        std::unique_ptr<juce::AudioFormatWriter> w (fmt.createWriterFor (new juce::FileOutputStream (wav), 44100.0, 2, 16, {}, 0));
        juce::AudioBuffer<float> b (2, 44100);
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            const float t = (float) i / 44100.0f;
            const float v = 0.9f * std::sin (2.0f * juce::MathConstants<float>::pi * (60.0f + 200.0f * std::exp (-t * 25.0f)) * t) * std::exp (-t * 6.0f);
            b.setSample (0, i, v); b.setSample (1, i, v);
        }
        w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
    }

    juce::String err;
    processor.loadSample (0, wav, err);
    processor.loadSample (1, wav, err);
    processor.loadSample (5, wav, err);
    if (auto* p = processor.apvts.getParameter (TongaProcessor::startID (0))) p->setValueNotifyingHost (0.1f);
    if (auto* p = processor.apvts.getParameter (TongaProcessor::endID (0)))   p->setValueNotifyingHost (0.7f);
    if (auto* p = processor.apvts.getParameter (TongaProcessor::attackID (0))) p->setValueNotifyingHost (0.3f);

    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    editor->setVisible (true);

    // Dejamos correr el timer del editor para que sincronice la waveform
    juce::MessageManager::getInstance()->runDispatchLoopUntil (400);

    auto img = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
    out.deleteFile();
    juce::PNGImageFormat png;
    std::unique_ptr<juce::FileOutputStream> os (out.createOutputStream());
    png.writeImageToStream (img, *os);
    std::printf ("Editor %dx%d -> %s\n", editor->getWidth(), editor->getHeight(), out.getFullPathName().toRawUTF8());

    editor.reset();
    return 0;
}
