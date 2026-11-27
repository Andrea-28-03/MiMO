#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <vector>

namespace mimo
{

struct CanvasStickerSpec
{
    juce::String id;
    juce::String assetPath;
    juce::Point<float> worldPos;
    juce::Point<float> size { 64.0f, 64.0f };
    float rotationRad = 0.0f;
    std::unique_ptr<juce::Drawable> svgDrawable;
    juce::Image rasterImage;
};

/**
 * Theme Engine Phase B (V4.6.5): Hand-drawn Asset Packs
 * Supports vector SVG knobs & icons, 60 FPS cached 9-Slice card frames, and canvas stickers.
 */
class ThemeAssetPack
{
public:
    static ThemeAssetPack& instance();

    void loadFromThemeJson(const juce::var& themeRoot, const juce::File& themeDir);
    void clear();

    bool hasNineSliceFrame() const noexcept;
    bool drawNineSliceCardFrame(juce::Graphics& g, juce::Rectangle<float> bounds) const;

    bool hasVectorKnob() const noexcept;
    bool drawVectorKnobOverlay(juce::Graphics& g, juce::Rectangle<float> knobBounds, float angleRadians) const;

    bool drawIcon(juce::Graphics& g, const juce::String& key, juce::Rectangle<float> bounds) const;
    void paintCanvasStickers(juce::Graphics& g) const;

private:
    ThemeAssetPack() = default;

    mutable std::mutex mutex;
    juce::Image nineSliceFrame;
    int frameSliceInset = 12;

    std::unique_ptr<juce::Drawable> vectorKnob;
    std::unordered_map<juce::String, std::unique_ptr<juce::Drawable>> svgIcons;
    std::vector<CanvasStickerSpec> canvasStickers;
};

} // namespace mimo
