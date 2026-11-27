#include "ThemeAssetPack.h"
#include <algorithm>

namespace mimo
{

namespace
{
std::unique_ptr<juce::Drawable> loadSvgAsset(const juce::File& file)
{
    if (!file.existsAsFile())
        return nullptr;
    if (auto xml = juce::XmlDocument::parse(file))
        return juce::Drawable::createFromSVG(*xml);
    return nullptr;
}
} // namespace

ThemeAssetPack& ThemeAssetPack::instance()
{
    static ThemeAssetPack pack;
    return pack;
}

void ThemeAssetPack::clear()
{
    std::lock_guard<std::mutex> lock(mutex);
    nineSliceFrame = {};
    frameSliceInset = 12;
    vectorKnob.reset();
    svgIcons.clear();
    canvasStickers.clear();
}

void ThemeAssetPack::loadFromThemeJson(const juce::var& themeRoot, const juce::File& themeDir)
{
    std::lock_guard<std::mutex> lock(mutex);
    nineSliceFrame = {};
    frameSliceInset = 12;
    vectorKnob.reset();
    svgIcons.clear();
    canvasStickers.clear();

    if (!themeRoot.isObject())
        return;

    const auto assetsVar = themeRoot["assets"];
    auto* assetsObj = assetsVar.getDynamicObject();
    if (assetsObj == nullptr)
        return;

    if (assetsObj->hasProperty("frameSliceInset"))
        frameSliceInset = juce::jlimit(2, 64, static_cast<int>(assetsObj->getProperty("frameSliceInset")));

    if (assetsObj->hasProperty("cardFrame9Slice"))
    {
        const juce::String rel = assetsObj->getProperty("cardFrame9Slice").toString().trim();
        if (rel.isNotEmpty())
        {
            const juce::File imgFile = themeDir.getChildFile(rel);
            if (imgFile.existsAsFile())
                nineSliceFrame = juce::ImageCache::getFromFile(imgFile);
        }
    }

    if (assetsObj->hasProperty("knobSvg"))
    {
        const juce::String rel = assetsObj->getProperty("knobSvg").toString().trim();
        if (rel.isNotEmpty())
            vectorKnob = loadSvgAsset(themeDir.getChildFile(rel));
    }

    if (auto* iconsObj = assetsObj->getProperty("icons").getDynamicObject())
    {
        for (const auto& prop : iconsObj->getProperties())
        {
            const juce::String rel = prop.value.toString().trim();
            if (rel.isNotEmpty())
            {
                if (auto dr = loadSvgAsset(themeDir.getChildFile(rel)))
                    svgIcons[prop.name.toString()] = std::move(dr);
            }
        }
    }

    if (auto* stickersArr = assetsObj->getProperty("stickers").getArray())
    {
        for (const auto& stVar : *stickersArr)
        {
            auto* stObj = stVar.getDynamicObject();
            if (stObj == nullptr)
                continue;
            CanvasStickerSpec spec;
            spec.id = stObj->getProperty("id").toString();
            spec.assetPath = stObj->getProperty("asset").toString().trim();
            spec.worldPos.x = static_cast<float>(stObj->getProperty("x"));
            spec.worldPos.y = static_cast<float>(stObj->getProperty("y"));
            if (stObj->hasProperty("w")) spec.size.x = juce::jmax(16.0f, static_cast<float>(stObj->getProperty("w")));
            if (stObj->hasProperty("h")) spec.size.y = juce::jmax(16.0f, static_cast<float>(stObj->getProperty("h")));
            if (stObj->hasProperty("rot")) spec.rotationRad = static_cast<float>(stObj->getProperty("rot"));

            if (spec.assetPath.isNotEmpty())
            {
                const juce::File f = themeDir.getChildFile(spec.assetPath);
                if (f.hasFileExtension(".svg"))
                    spec.svgDrawable = loadSvgAsset(f);
                else if (f.existsAsFile())
                    spec.rasterImage = juce::ImageCache::getFromFile(f);
            }
            if (spec.svgDrawable != nullptr || spec.rasterImage.isValid())
                canvasStickers.push_back(std::move(spec));
        }
    }
}

bool ThemeAssetPack::hasNineSliceFrame() const noexcept
{
    std::lock_guard<std::mutex> lock(mutex);
    return nineSliceFrame.isValid();
}

bool ThemeAssetPack::drawNineSliceCardFrame(juce::Graphics& g, juce::Rectangle<float> bounds) const
{
    std::lock_guard<std::mutex> lock(mutex);
    if (!nineSliceFrame.isValid())
        return false;

    const int sw = nineSliceFrame.getWidth();
    const int sh = nineSliceFrame.getHeight();
    const int ins = juce::jlimit(2, std::min(sw, sh) / 3, frameSliceInset);

    const float dx = bounds.getX();
    const float dy = bounds.getY();
    const float dw = bounds.getWidth();
    const float dh = bounds.getHeight();
    const float di = std::min(static_cast<float>(ins), std::min(dw, dh) * 0.35f);

    auto drawPiece = [&](int sx, int sy, int sW, int sH, float rx, float ry, float rw, float rh)
    {
        if (sW <= 0 || sH <= 0 || rw <= 0.0f || rh <= 0.0f)
            return;
        g.drawImage(nineSliceFrame,
                    static_cast<int>(rx), static_cast<int>(ry), static_cast<int>(rw), static_cast<int>(rh),
                    sx, sy, sW, sH);
    };

    const int midSW = sw - 2 * ins;
    const int midSH = sh - 2 * ins;
    const float midDW = dw - 2.0f * di;
    const float midDH = dh - 2.0f * di;

    // 4 Corners (un-distorted)
    drawPiece(0, 0, ins, ins, dx, dy, di, di);
    drawPiece(sw - ins, 0, ins, ins, dx + dw - di, dy, di, di);
    drawPiece(0, sh - ins, ins, ins, dx, dy + dh - di, di, di);
    drawPiece(sw - ins, sh - ins, ins, ins, dx + dw - di, dy + dh - di, di, di);

    // 4 Edges (stretched)
    drawPiece(ins, 0, midSW, ins, dx + di, dy, midDW, di);
    drawPiece(ins, sh - ins, midSW, ins, dx + di, dy + dh - di, midDW, di);
    drawPiece(0, ins, ins, midSH, dx, dy + di, di, midDH);
    drawPiece(sw - ins, ins, ins, midSH, dx + dw - di, dy + di, di, midDH);

    // Center
    drawPiece(ins, ins, midSW, midSH, dx + di, dy + di, midDW, midDH);
    return true;
}

bool ThemeAssetPack::hasVectorKnob() const noexcept
{
    std::lock_guard<std::mutex> lock(mutex);
    return vectorKnob != nullptr;
}

bool ThemeAssetPack::drawVectorKnobOverlay(juce::Graphics& g, juce::Rectangle<float> knobBounds, float angleRadians) const
{
    std::lock_guard<std::mutex> lock(mutex);
    if (vectorKnob == nullptr)
        return false;

    juce::Graphics::ScopedSaveState sss(g);
    const auto c = knobBounds.getCentre();
    g.addTransform(juce::AffineTransform::rotation(angleRadians, c.x, c.y));
    vectorKnob->drawWithin(g, knobBounds, juce::RectanglePlacement::centred, 1.0f);
    return true;
}

bool ThemeAssetPack::drawIcon(juce::Graphics& g, const juce::String& key, juce::Rectangle<float> bounds) const
{
    std::lock_guard<std::mutex> lock(mutex);
    const auto it = svgIcons.find(key);
    if (it == svgIcons.end() || it->second == nullptr)
        return false;
    it->second->drawWithin(g, bounds, juce::RectanglePlacement::centred, 1.0f);
    return true;
}

void ThemeAssetPack::paintCanvasStickers(juce::Graphics& g) const
{
    std::lock_guard<std::mutex> lock(mutex);
    for (const auto& s : canvasStickers)
    {
        const juce::Rectangle<float> r(s.worldPos.x, s.worldPos.y, s.size.x, s.size.y);
        juce::Graphics::ScopedSaveState sss(g);
        if (s.rotationRad != 0.0f)
            g.addTransform(juce::AffineTransform::rotation(s.rotationRad, r.getCentreX(), r.getCentreY()));

        if (s.svgDrawable != nullptr)
            s.svgDrawable->drawWithin(g, r, juce::RectanglePlacement::centred, 0.92f);
        else if (s.rasterImage.isValid())
            g.drawImage(s.rasterImage, r);
    }
}

} // namespace mimo
