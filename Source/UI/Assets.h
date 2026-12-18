#pragma once

#include "Common.h"

// Imágenes incrustadas en el plugin (carpeta Assets/ del proyecto, vía BinaryData).
// Se decodifican una sola vez y las versiones escaladas se guardan en caché,
// así dibujar la interfaz no repite trabajo (importante con el render por software).
namespace Assets
{
    enum class Id
    {
        ButtonUp, ButtonDown, ButtonLit,
        PadRest, PadActive, PadSelected,
        Knob, Screw, FaderThumb, FaderSlot,
        LcdBezel, Plate, LogoBar, MetalTexture
    };

    // Imagen original ya decodificada.
    const juce::Image& get (Id id);

    // Versión escalada a w x h (en caché).
    juce::Image scaled (Id id, int w, int h);

    // Escala "de 9 partes": las esquinas conservan su aspecto y los bordes / centro se estiran.
    // srcInsets = grosor del borde en la imagen original, dstInsets = grosor en el destino.
    juce::Image nineSlice (Id id, int w, int h, juce::BorderSize<int> srcInsets, juce::BorderSize<int> dstInsets);
}
