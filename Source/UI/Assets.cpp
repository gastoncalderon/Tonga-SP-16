#include "Assets.h"
#include <BinaryData.h>
#include <map>

namespace
{
    struct Resource { const char* data; int size; };

    Resource resourceFor (Assets::Id id)
    {
        using Id = Assets::Id;

        switch (id)
        {
            case Id::ButtonUp:     return { BinaryData::button_up_png,     BinaryData::button_up_pngSize };
            case Id::ButtonDown:   return { BinaryData::button_down_png,   BinaryData::button_down_pngSize };
            case Id::ButtonLit:    return { BinaryData::button_lit_png,    BinaryData::button_lit_pngSize };
            case Id::PadRest:      return { BinaryData::pad_rest_png,      BinaryData::pad_rest_pngSize };
            case Id::PadActive:    return { BinaryData::pad_active_png,    BinaryData::pad_active_pngSize };
            case Id::PadSelected:  return { BinaryData::pad_selected_png,  BinaryData::pad_selected_pngSize };
            case Id::Knob:         return { BinaryData::knob_png,          BinaryData::knob_pngSize };
            case Id::Screw:        return { BinaryData::screw_png,         BinaryData::screw_pngSize };
            case Id::FaderThumb:   return { BinaryData::fader_thumb_png,   BinaryData::fader_thumb_pngSize };
            case Id::FaderSlot:    return { BinaryData::fader_slot_png,    BinaryData::fader_slot_pngSize };
            case Id::LcdBezel:     return { BinaryData::lcd_bezel_png,     BinaryData::lcd_bezel_pngSize };
            case Id::Plate:        return { BinaryData::plate_png,         BinaryData::plate_pngSize };
            case Id::LogoBar:      return { BinaryData::logo_bar_png,      BinaryData::logo_bar_pngSize };
            case Id::MetalTexture: return { BinaryData::metal_texture_jpg, BinaryData::metal_texture_jpgSize };
        }

        return { nullptr, 0 };
    }

    juce::CriticalSection cacheLock;
}

namespace Assets
{
    const juce::Image& get (Id id)
    {
        static std::map<int, juce::Image> cache;
        const juce::ScopedLock sl (cacheLock);

        auto it = cache.find ((int) id);

        if (it == cache.end())
        {
            const auto r = resourceFor (id);
            it = cache.emplace ((int) id, juce::ImageFileFormat::loadFrom (r.data, (size_t) r.size)).first;
        }

        return it->second;
    }

    juce::Image scaled (Id id, int w, int h)
    {
        static std::map<juce::String, juce::Image> cache;
        const auto key = juce::String ((int) id) + ":" + juce::String (w) + "x" + juce::String (h);

        {
            const juce::ScopedLock sl (cacheLock);
            const auto it = cache.find (key);

            if (it != cache.end())
                return it->second;
        }

        const auto& src = get (id);
        auto result = src.isValid() && w > 0 && h > 0 ? src.rescaled (w, h, juce::Graphics::highResamplingQuality)
                                                        : juce::Image();

        const juce::ScopedLock sl (cacheLock);
        cache[key] = result;
        return result;
    }

    juce::Image nineSlice (Id id, int w, int h, juce::BorderSize<int> src, juce::BorderSize<int> dst)
    {
        static std::map<juce::String, juce::Image> cache;
        const auto key = juce::String ((int) id) + ":" + juce::String (w) + "x" + juce::String (h) + ":"
                         + juce::String (src.getTop()) + "," + juce::String (src.getLeft()) + ","
                         + juce::String (src.getBottom()) + "," + juce::String (src.getRight()) + ":"
                         + juce::String (dst.getTop()) + "," + juce::String (dst.getLeft()) + ","
                         + juce::String (dst.getBottom()) + "," + juce::String (dst.getRight());

        {
            const juce::ScopedLock sl (cacheLock);
            const auto it = cache.find (key);

            if (it != cache.end())
                return it->second;
        }

        const auto& im = get (id);

        if (! im.isValid() || w <= 0 || h <= 0)
            return {};

        juce::Image out (juce::Image::ARGB, w, h, true);
        juce::Graphics g (out);
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);

        const int sw = im.getWidth(), sh = im.getHeight();

        // Columnas / filas: [borde, centro, borde] en origen y destino
        const int sx[4] = { 0, src.getLeft(), sw - src.getRight(), sw };
        const int sy[4] = { 0, src.getTop(), sh - src.getBottom(), sh };
        const int dx[4] = { 0, dst.getLeft(), w - dst.getRight(), w };
        const int dy[4] = { 0, dst.getTop(), h - dst.getBottom(), h };

        for (int row = 0; row < 3; ++row)
        {
            for (int col = 0; col < 3; ++col)
            {
                const int dw = dx[col + 1] - dx[col], dh = dy[row + 1] - dy[row];
                const int srcW = sx[col + 1] - sx[col], srcH = sy[row + 1] - sy[row];

                if (dw > 0 && dh > 0 && srcW > 0 && srcH > 0)
                    g.drawImage (im, dx[col], dy[row], dw, dh, sx[col], sy[row], srcW, srcH);
            }
        }

        const juce::ScopedLock sl (cacheLock);
        cache[key] = out;
        return out;
    }
}
