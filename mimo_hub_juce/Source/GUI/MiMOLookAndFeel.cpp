#include "MiMOLookAndFeel.h"
#include "ThemeAssetPack.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace mimo
{

namespace
{
struct ComicCardCacheEntry
{
    int w = 0;
    int h = 0;
    uint32_t sigArgb = 0;
    uint8_t flags = 0;
    uint64_t lastUse = 0;
    juce::Image img;
};

struct ComicPanelCacheEntry
{
    int w = 0;
    int h = 0;
    int radKey = 0;
    uint32_t tintArgb = 0;
    int tintAlphaKey = 0;
    uint32_t borderArgb = 0;
    int borderWKey = 0;
    uint8_t flags = 0;
    uint64_t lastUse = 0;
    juce::Image img;
};

struct CableGeomCacheEntry
{
    int sx = 0, sy = 0, ex = 0, ey = 0;
    int seed = 0, boilTick = 0;
    uint8_t flags = 0;
    uint64_t lastUse = 0;
    juce::Path basePath;
    juce::Path dashedSpine;
};

std::vector<ComicCardCacheEntry>& cardCache()
{
    static std::vector<ComicCardCacheEntry> c;
    return c;
}

std::vector<ComicPanelCacheEntry>& panelCache()
{
    static std::vector<ComicPanelCacheEntry> c;
    return c;
}

std::vector<CableGeomCacheEntry>& cableCache()
{
    static std::vector<CableGeomCacheEntry> c;
    return c;
}

uint64_t& cacheClock() noexcept
{
    static uint64_t clk = 0;
    return clk;
}
} // namespace

bool MiMOLookAndFeel::isDarkMode = true;
bool MiMOLookAndFeel::isComicStyle = false;

// Palette Notte "Blueprint / Charcoal Studio" (Predefinita di sistema / ThemeManager)
juce::Colour MiMOLookAndFeel::paperBg       = juce::Colour(0xff16181d);
juce::Colour MiMOLookAndFeel::paperCard     = juce::Colour(0xff222631);
juce::Colour MiMOLookAndFeel::polaroidWhite = juce::Colour(0xff2d323e);
juce::Colour MiMOLookAndFeel::fountainInk   = juce::Colour(0xffedf1f7);
juce::Colour MiMOLookAndFeel::inkMuted      = juce::Colour(0xff9aa6b8);
juce::Colour MiMOLookAndFeel::borderSubtle  = juce::Colour(0xff323949);
juce::Colour MiMOLookAndFeel::alarmRed      = juce::Colour(0xffdc2626);
juce::Colour MiMOLookAndFeel::focusRing     = juce::Colour(0xff93c5fd);

float MiMOLookAndFeel::cardCornerRadius     = 6.0f;
float MiMOLookAndFeel::cardStrokeWidth      = 1.8f;

juce::Colour MiMOLookAndFeel::crayonCherry  = juce::Colour(0xffff7575);
juce::Colour MiMOLookAndFeel::crayonOchre   = juce::Colour(0xfff5cb58);
juce::Colour MiMOLookAndFeel::crayonSage    = juce::Colour(0xff7de493);
juce::Colour MiMOLookAndFeel::crayonCyan    = juce::Colour(0xff68bbf8);
juce::Colour MiMOLookAndFeel::crayonLilac   = juce::Colour(0xffcca8f9);
juce::Colour MiMOLookAndFeel::crayonPeach   = juce::Colour(0xffff9f64);
juce::Colour MiMOLookAndFeel::crayonMint    = juce::Colour(0xff60d892);

juce::Colour MiMOLookAndFeel::familyInput      = juce::Colour(0xff38bdf8);
juce::Colour MiMOLookAndFeel::familyInstrument = juce::Colour(0xfff27464);
juce::Colour MiMOLookAndFeel::familyEffect     = juce::Colour(0xffa78bfa);
juce::Colour MiMOLookAndFeel::familyTempo      = juce::Colour(0xfff4b942);
juce::Colour MiMOLookAndFeel::familyMix        = juce::Colour(0xff4ade80);
juce::Colour MiMOLookAndFeel::familyVisual     = juce::Colour(0xfff472b6);

juce::Colour MiMOLookAndFeel::familyColour(ModuleFamily fam) noexcept
{
    switch (fam)
    {
        case ModuleFamily::InputSensor: return familyInput;
        case ModuleFamily::Instrument:  return familyInstrument;
        case ModuleFamily::Effect:      return familyEffect;
        case ModuleFamily::TempoBuddy:  return familyTempo;
        case ModuleFamily::MixOutput:   return familyMix;
        case ModuleFamily::VisualLight: return familyVisual;
        default:                        return familyInput;
    }
}

void MiMOLookAndFeel::applyActiveTheme()
{
    setDarkMode(isDarkMode);
}

void MiMOLookAndFeel::setDarkMode(bool dark)
{
    isDarkMode = dark;
    auto& tm = ThemeManager::instance();
    const auto& pal = tm.getActivePalette(dark);
    const auto& met = tm.getMetrics();

    paperBg       = pal.paperBg;
    paperCard     = pal.paperCard;
    polaroidWhite = pal.polaroidWhite;
    fountainInk   = pal.fountainInk;
    inkMuted      = pal.inkMuted;
    borderSubtle  = pal.borderSubtle;
    alarmRed      = pal.alarmRed;
    focusRing     = pal.focusRing;

    cardCornerRadius = met.cardCornerRadius;
    cardStrokeWidth  = met.strokeWidth;
    isComicStyle     = met.comicStyle;

    crayonCherry  = pal.crayonCherry;
    crayonOchre   = pal.crayonOchre;
    crayonSage    = pal.crayonSage;
    crayonCyan    = pal.crayonCyan;
    crayonLilac   = pal.crayonLilac;
    crayonPeach   = pal.crayonPeach;
    crayonMint    = pal.crayonMint;

    familyInput      = pal.familyInput;
    familyInstrument = pal.familyInstrument;
    familyEffect     = pal.familyEffect;
    familyTempo      = pal.familyTempo;
    familyMix        = pal.familyMix;
    familyVisual     = pal.familyVisual;

    clearRenderCaches();
}

void MiMOLookAndFeel::clearRenderCaches()
{
    cardCache().clear();
    panelCache().clear();
    cableCache().clear();
}

MiMOLookAndFeel::MiMOLookAndFeel()
{
    setColour(juce::ResizableWindow::backgroundColourId, paperBg);
    setColour(juce::Label::textColourId, fountainInk);
    setColour(juce::TextButton::textColourOffId, fountainInk);
    setColour(juce::TextButton::textColourOnId, fountainInk);
}

float MiMOLookAndFeel::seededFloat(int seed, int index)
{
    unsigned int h = static_cast<unsigned int>(seed * 374761393 + index * 668265263);
    h = (h ^ (h >> 13)) * 1274126177u;
    h = h ^ (h >> 16);
    return static_cast<float>(h & 0x00ffffffu) / static_cast<float>(0x01000000u);
}

juce::Path MiMOLookAndFeel::createRoughLine(juce::Point<float> p1, juce::Point<float> p2,
                                            int seed, float amp, float overshoot)
{
    juce::ignoreUnused(seed, amp, overshoot);
    juce::Path path;
    path.startNewSubPath(p1);
    path.lineTo(p2);
    return path;
}

juce::Path MiMOLookAndFeel::createSketchRect(juce::Rectangle<float> bounds, int seed, float amp)
{
    juce::ignoreUnused(seed, amp);
    juce::Path p;
    p.addRoundedRectangle(bounds.reduced(1.0f), cardCornerRadius);
    return p;
}

juce::Path MiMOLookAndFeel::createSketchEllipse(juce::Point<float> centre, float rx, float ry,
                                                int seed, float amp)
{
    juce::ignoreUnused(seed, amp);
    juce::Path p;
    p.addEllipse(centre.x - rx, centre.y - ry, rx * 2.0f, ry * 2.0f);
    return p;
}

juce::Path MiMOLookAndFeel::createComicCardPath(juce::Rectangle<float> bounds, float radius, float bow)
{
    const float w = bounds.getWidth();
    const float h = bounds.getHeight();
    const float x0 = bounds.getX();
    const float y0 = bounds.getY();
    const float x1 = bounds.getRight();
    const float y1 = bounds.getBottom();
    const float r = juce::jmin(radius, w * 0.24f, h * 0.24f);
    const float b = juce::jmin(bow, h * 0.045f, w * 0.045f);

    juce::Path p;
    p.startNewSubPath(x0 + r, y0);
    p.cubicTo(x0 + w * 0.34f, y0 - b, x0 + w * 0.66f, y0 - b * 0.65f, x1 - r, y0);
    p.quadraticTo(x1, y0, x1, y0 + r);
    p.cubicTo(x1 + b * 0.78f, y0 + h * 0.35f, x1 + b * 0.62f, y0 + h * 0.68f, x1, y1 - r);
    p.quadraticTo(x1, y1, x1 - r, y1);
    p.cubicTo(x0 + w * 0.66f, y1 + b, x0 + w * 0.32f, y1 + b * 0.6f, x0 + r, y1);
    p.quadraticTo(x0, y1, x0, y1 - r);
    p.cubicTo(x0 - b * 0.68f, y0 + h * 0.66f, x0 - b * 0.78f, y0 + h * 0.34f, x0, y0 + r);
    p.quadraticTo(x0, y0, x0 + r, y0);
    p.closeSubPath();
    return p;
}

const juce::Image& MiMOLookAndFeel::getPaperGrainTile(bool darkMode)
{
    static juce::Image sDarkTile, sLightTile;
    juce::Image& tile = darkMode ? sDarkTile : sLightTile;
    if (tile.isValid())
        return tile;

    constexpr int kS = 160;
    tile = juce::Image(juce::Image::ARGB, kS, kS, true);
    juce::Image::BitmapData bd(tile, juce::Image::BitmapData::writeOnly);

    for (int y = 0; y < kS; ++y)
    {
        for (int x = 0; x < kS; ++x)
        {
            const float fx = static_cast<float>(x);
            const float fy = static_cast<float>(y);
            const float tooth = seededFloat(x * 73 + y * 179, darkMode ? 11 : 23);
            const float cluster = seededFloat((x / 2) * 131 + (y / 2) * 241, 7);
            const float weave = 0.5f + 0.5f * std::sin(fx * 0.3927f + fy * 0.1963f)
                                            * std::cos(fy * 0.3927f - fx * 0.1963f);
            const float fVal = 0.48f * tooth + 0.30f * cluster + 0.22f * weave;

            juce::Colour px = juce::Colours::transparentBlack;
            if (fVal > 0.62f)
            {
                const float str = juce::jlimit(0.0f, 1.0f, (fVal - 0.62f) / 0.38f);
                const juce::uint8 a = static_cast<juce::uint8>(juce::roundToInt(str * (darkMode ? 88.0f : 72.0f)));
                px = darkMode ? juce::Colour::fromRGBA(238, 228, 210, a)
                              : juce::Colour::fromRGBA(255, 253, 246, a);
            }
            else if (fVal < 0.38f)
            {
                const float str = juce::jlimit(0.0f, 1.0f, (0.38f - fVal) / 0.38f);
                const juce::uint8 a = static_cast<juce::uint8>(juce::roundToInt(str * (darkMode ? 96.0f : 68.0f)));
                px = darkMode ? juce::Colour::fromRGBA(8, 10, 16, a)
                              : juce::Colour::fromRGBA(68, 56, 42, a);
            }
            bd.setPixelColour(x, y, px);
        }
    }
    return tile;
}

void MiMOLookAndFeel::fillPaperGrain(juce::Graphics& g, const juce::Path& path, float alpha)
{
    if (!isComicStyle || alpha <= 0.005f)
        return;
    const auto b = path.getBounds();
    g.setTiledImageFill(getPaperGrainTile(isDarkMode),
                        juce::roundToInt(b.getX()), juce::roundToInt(b.getY()), alpha);
    g.fillPath(path);
}

void MiMOLookAndFeel::fillPaperGrainRect(juce::Graphics& g, juce::Rectangle<float> r, float cornerRadius, float alpha)
{
    if (!isComicStyle || alpha <= 0.005f)
        return;
    g.setTiledImageFill(getPaperGrainTile(isDarkMode),
                        juce::roundToInt(r.getX()), juce::roundToInt(r.getY()), alpha);
    g.fillRoundedRectangle(r, cornerRadius);
}

void MiMOLookAndFeel::drawCachedComicPanel(juce::Graphics& g, juce::Rectangle<float> bounds, float radius,
                                           juce::Colour tint, float tintAlpha, juce::Colour borderOverride,
                                           float borderWidth, float elevation)
{
    const auto r = bounds;
    const int wPx = juce::jmax(12, juce::roundToInt(r.getWidth()));
    const int hPx = juce::jmax(12, juce::roundToInt(r.getHeight()));
    const int radKey = juce::roundToInt(radius * 2.0f);
    const uint32_t tintArgb = tint.getARGB();
    const int tintAlphaKey = juce::roundToInt(juce::jlimit(0.0f, 1.0f, tintAlpha) * 100.0f);
    const uint32_t borderArgb = borderOverride.getARGB();
    const int borderWKey = juce::roundToInt(borderWidth * 10.0f);
    const uint8_t flags = static_cast<uint8_t>((isDarkMode ? 1 : 0) | ((elevation > 0.05f) ? 2 : 0));

    auto& pc = panelCache();
    const uint64_t now = ++cacheClock();
    for (auto& entry : pc)
    {
        if (entry.w == wPx && entry.h == hPx && entry.radKey == radKey &&
            entry.tintArgb == tintArgb && entry.tintAlphaKey == tintAlphaKey &&
            entry.borderArgb == borderArgb && entry.borderWKey == borderWKey && entry.flags == flags)
        {
            entry.lastUse = now;
            g.drawImage(entry.img, r.getX() - 7.0f, r.getY() - 7.0f,
                        static_cast<float>(wPx + 16), static_cast<float>(hPx + 18),
                        0, 0, wPx + 16, hPx + 18);
            return;
        }
    }

    ComicPanelCacheEntry newEntry;
    newEntry.w = wPx;
    newEntry.h = hPx;
    newEntry.radKey = radKey;
    newEntry.tintArgb = tintArgb;
    newEntry.tintAlphaKey = tintAlphaKey;
    newEntry.borderArgb = borderArgb;
    newEntry.borderWKey = borderWKey;
    newEntry.flags = flags;
    newEntry.lastUse = now;
    newEntry.img = juce::Image(juce::Image::ARGB, wPx + 16, hPx + 18, true);

    {
        juce::Graphics ig(newEntry.img);
        const juce::Rectangle<float> lr(7.0f, 7.0f, static_cast<float>(wPx), static_cast<float>(hPx));
        const juce::Colour inkCol = comicInkColour();
        const float rClamped = juce::jmin(radius, lr.getWidth() * 0.45f, lr.getHeight() * 0.45f);
        const juce::Path panelPath = createComicCardPath(lr, rClamped, 2.6f);

        if (elevation > 0.05f)
        {
            ig.setColour(comicShadowColour().withAlpha(isDarkMode ? 0.54f : 0.22f));
            ig.fillPath(panelPath, juce::AffineTransform::translation(3.2f, 4.4f));
        }

        const juce::Colour backCol = !tint.isTransparent()
            ? tint.interpolatedWith(juce::Colour(0xFFFFD166), 0.16f).withAlpha(0.90f)
            : familyInput.withAlpha(0.75f);
        ig.setColour(backCol);
        ig.fillPath(panelPath, juce::AffineTransform::translation(-3.2f, -3.8f));
        ig.setColour(inkCol);
        ig.strokePath(panelPath, juce::PathStrokeType(1.9f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded),
                      juce::AffineTransform::translation(-3.2f, -3.8f));

        const juce::Colour cardCol = (!tint.isTransparent() && tintAlpha > 0.005f)
            ? paperCard.interpolatedWith(tint, juce::jlimit(0.0f, 0.58f, tintAlpha * 1.15f))
            : paperCard;
        ig.setColour(cardCol);
        ig.fillPath(panelPath);
        fillPaperGrain(ig, panelPath, isDarkMode ? 0.16f : 0.13f);

        if (lr.getWidth() > rClamped * 2.0f + 8.0f)
        {
            ig.setColour(juce::Colours::white.withAlpha(isDarkMode ? 0.14f : 0.58f));
            ig.drawLine(lr.getX() + rClamped, lr.getY() + 1.8f, lr.getRight() - rClamped, lr.getY() + 1.8f, 1.1f);
        }

        const bool useAccentBorder = !borderOverride.isTransparent() && (borderOverride != borderSubtle);
        ig.setColour(useAccentBorder ? borderOverride : inkCol);
        ig.strokePath(panelPath, juce::PathStrokeType(juce::jmax(1.9f, borderWidth), juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    g.drawImage(newEntry.img, r.getX() - 7.0f, r.getY() - 7.0f,
                static_cast<float>(wPx + 16), static_cast<float>(hPx + 18),
                0, 0, wPx + 16, hPx + 18);

    if (pc.size() >= 28)
    {
        auto oldest = std::min_element(pc.begin(), pc.end(),
                                       [](const auto& a, const auto& b) { return a.lastUse < b.lastUse; });
        *oldest = std::move(newEntry);
    }
    else
    {
        pc.push_back(std::move(newEntry));
    }
}

juce::Path MiMOLookAndFeel::createScribbleFill(juce::Rectangle<float> bounds, int seed, float gap)
{
    juce::ignoreUnused(bounds, seed, gap);
    return {}; // Nessun tratto disordinato a mano
}

void MiMOLookAndFeel::drawPaperTexture(juce::Graphics& g, juce::Rectangle<int> bounds, juce::Image& cachedTexture)
{
    if (!cachedTexture.isValid() || cachedTexture.getWidth() != bounds.getWidth() || cachedTexture.getHeight() != bounds.getHeight())
    {
        cachedTexture = juce::Image(juce::Image::RGB, std::max(10, bounds.getWidth()), std::max(10, bounds.getHeight()), false);
        juce::Graphics tg(cachedTexture);

        tg.fillAll(paperBg);

        const juce::Colour topCol = isComicStyle
            ? (isDarkMode ? juce::Colour(0xff232d40) : juce::Colour(0xfff6efe0))
            : (isDarkMode ? juce::Colour(0xff222631) : juce::Colour(0xfffaf6ee));
        const juce::Colour botCol = isComicStyle
            ? (isDarkMode ? juce::Colour(0xff141a26) : juce::Colour(0xffe6dbc5))
            : (isDarkMode ? juce::Colour(0xff121418) : juce::Colour(0xffece3d0));

        juce::ColourGradient vignette(
            topCol, static_cast<float>(bounds.getCentreX()), static_cast<float>(bounds.getCentreY()),
            botCol, 0.0f, 0.0f, true
        );
        tg.setGradientFill(vignette);
        tg.fillRect(bounds);

        if (isComicStyle)
        {
            tg.setTiledImageFill(getPaperGrainTile(isDarkMode), 0, 0, isDarkMode ? 0.38f : 0.34f);
            tg.fillRect(bounds);

            tg.setColour(fountainInk.withAlpha(isDarkMode ? 0.075f : 0.085f));
            for (int py = 18; py < bounds.getHeight(); py += 36)
            {
                for (int px = 18; px < bounds.getWidth(); px += 36)
                {
                    const float fx = static_cast<float>(px);
                    const float fy = static_cast<float>(py);
                    tg.fillEllipse(fx - 1.1f, fy - 1.1f, 2.2f, 2.2f);
                    if (((px / 36) + (py / 36)) % 2 == 0)
                    {
                        tg.drawLine(fx - 3.5f, fy, fx + 3.5f, fy, 0.7f);
                        tg.drawLine(fx, fy - 3.5f, fx, fy + 3.5f, 0.7f);
                    }
                }
            }
        }
    }

    g.drawImageAt(cachedTexture, 0, 0);
}

void MiMOLookAndFeel::drawSketchBox(juce::Graphics& g, juce::Rectangle<float> bounds, int seed,
                                    juce::Colour crayonFill, float fillOpacity,
                                    juce::Colour glowColour, float strokeWidth,
                                    bool dashed, juce::Colour basePaper)
{
    juce::ignoreUnused(seed);
    const float cornerRadius = cardCornerRadius;
    const auto r = bounds.reduced(1.0f);

    if (isComicStyle)
    {
        const float cr = juce::jmin(11.0f, r.getHeight() * 0.36f, r.getWidth() * 0.25f);
        const juce::Colour inkCol = comicInkColour();

        if (!glowColour.isTransparent())
        {
            g.setColour(glowColour.withAlpha(0.45f));
            g.drawRoundedRectangle(r.expanded(2.0f), cr + 2.0f, strokeWidth + 2.0f);
        }

        if (!dashed)
        {
            g.setColour(comicShadowColour().withAlpha(isDarkMode ? 0.44f : 0.20f));
            g.fillRoundedRectangle(r.translated(1.8f, 2.4f), cr);
        }

        if (!crayonFill.isTransparent() && fillOpacity > 0.08f && r.getHeight() >= 20.0f && !dashed)
        {
            const auto backR = r.translated(-2.0f, -2.2f);
            g.setColour(crayonFill.interpolatedWith(juce::Colour(0xFFFFD166), 0.16f).withAlpha(juce::jlimit(0.35f, 0.92f, fillOpacity + 0.15f)));
            g.fillRoundedRectangle(backR, cr);
            g.setColour(inkCol);
            g.drawRoundedRectangle(backR, cr, 1.5f);
        }

        const bool hasFill = (!crayonFill.isTransparent() && fillOpacity > 0.01f);
        if (!basePaper.isTransparent())
        {
            const juce::Colour cardCol = hasFill
                ? basePaper.interpolatedWith(crayonFill, juce::jlimit(0.0f, 0.72f, fillOpacity * 0.62f))
                : basePaper;
            g.setColour(cardCol);
            g.fillRoundedRectangle(r, cr);
        }
        else if (hasFill)
        {
            g.setColour(crayonFill.withAlpha(juce::jmin(0.85f, fillOpacity)));
            g.fillRoundedRectangle(r, cr);
        }

        if (dashed)
        {
            juce::Path p;
            p.addRoundedRectangle(r, cr);
            juce::Path dashedPath;
            const float dashLengths[2] = { 6.0f, 6.0f };
            juce::PathStrokeType(strokeWidth, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)
                .createDashedStroke(dashedPath, p, dashLengths, 2);
            g.setColour(fountainInk.withAlpha(0.85f));
            g.fillPath(dashedPath);
        }
        else
        {
            if (r.getWidth() > cr * 2.0f + 8.0f && (!basePaper.isTransparent() || hasFill))
            {
                g.setColour(juce::Colours::white.withAlpha(isDarkMode ? 0.14f : 0.55f));
                g.drawLine(r.getX() + cr, r.getY() + 1.5f, r.getRight() - cr, r.getY() + 1.5f, 1.1f);
            }
            g.setColour(inkCol);
            g.drawRoundedRectangle(r, cr, juce::jmax(1.85f, strokeWidth));
        }
        return;
    }

    // Alone esterno per evidenziazione / selezione
    if (!glowColour.isTransparent())
    {
        g.setColour(glowColour.withAlpha(0.40f));
        g.drawRoundedRectangle(r.expanded(2.0f), cornerRadius + 2.0f, strokeWidth + 2.0f);
    }

    // Fondo solido pulito
    if (!basePaper.isTransparent())
    {
        g.setColour(basePaper);
        g.fillRoundedRectangle(r, cornerRadius);
    }

    // Campitura a colore pieno e pulito (senza scarabocchi a zig-zag)
    if (!crayonFill.isTransparent() && fillOpacity > 0.01f)
    {
        g.setColour(crayonFill.withAlpha(std::min(1.0f, fillOpacity * 0.85f)));
        g.fillRoundedRectangle(r, cornerRadius);
    }

    // Bordo pulito e geometrico
    g.setColour(fountainInk);
    if (dashed)
    {
        juce::Path p;
        p.addRoundedRectangle(r, cornerRadius);
        juce::Path dashedPath;
        const float dashLengths[2] = { 6.0f, 6.0f };
        juce::PathStrokeType(strokeWidth, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)
            .createDashedStroke(dashedPath, p, dashLengths, 2);
        g.fillPath(dashedPath);
    }
    else
    {
        g.drawRoundedRectangle(r, cornerRadius, strokeWidth);
    }
}

void MiMOLookAndFeel::drawNeutralFamilyCard(juce::Graphics& g, juce::Rectangle<float> bounds, int /*seed*/,
                                            ModuleFamily family, juce::Colour accentOverride,
                                            bool isBypassed, bool isSelected, juce::Colour glowColour)
{
    const float cr = cardCornerRadius;
    const auto r = bounds.reduced(1.0f);

    juce::Colour sig = (accentOverride.isTransparent() || accentOverride == juce::Colour(0x00000000))
                         ? familyColour(family)
                         : accentOverride;
    if (isBypassed)
        sig = sig.withSaturation(0.08f).withAlpha(0.50f);

    if (isComicStyle)
    {
        if (!glowColour.isTransparent())
        {
            g.setColour(glowColour.withAlpha(0.45f));
            g.strokePath(createComicCardPath(r.expanded(2.8f), 16.5f, 3.4f),
                         juce::PathStrokeType(4.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        const int wPx = juce::jmax(16, juce::roundToInt(r.getWidth()));
        const int hPx = juce::jmax(16, juce::roundToInt(r.getHeight()));
        const uint32_t sigArgb = sig.getARGB();
        const uint8_t flags = static_cast<uint8_t>((isDarkMode ? 1 : 0) | (isBypassed ? 2 : 0) | (isSelected ? 4 : 0));

        auto& cc = cardCache();
        const uint64_t now = ++cacheClock();
        for (auto& entry : cc)
        {
            if (entry.w == wPx && entry.h == hPx && entry.sigArgb == sigArgb && entry.flags == flags)
            {
                entry.lastUse = now;
                g.drawImage(entry.img, r.getX() - 7.0f, r.getY() - 7.0f,
                            static_cast<float>(wPx + 16), static_cast<float>(hPx + 18),
                            0, 0, wPx + 16, hPx + 18);
                ThemeAssetPack::instance().drawNineSliceCardFrame(g, r);
                return;
            }
        }

        ComicCardCacheEntry newEntry;
        newEntry.w = wPx;
        newEntry.h = hPx;
        newEntry.sigArgb = sigArgb;
        newEntry.flags = flags;
        newEntry.lastUse = now;
        newEntry.img = juce::Image(juce::Image::ARGB, wPx + 16, hPx + 18, true);

        {
            juce::Graphics ig(newEntry.img);
            const juce::Rectangle<float> lr(7.0f, 7.0f, static_cast<float>(wPx), static_cast<float>(hPx));
            const auto cardPath = createComicCardPath(lr, 15.0f, 3.4f);
            const juce::Colour inkCol = comicInkColour();

            ig.setColour(comicShadowColour().withAlpha(isDarkMode ? 0.56f : 0.22f));
            ig.fillPath(cardPath, juce::AffineTransform::translation(4.5f, 5.8f));

            auto backPath = cardPath;
            backPath.applyTransform(juce::AffineTransform::translation(-4.5f, -5.0f));
            const juce::Colour backGouache = isBypassed
                ? sig.withAlpha(0.35f)
                : sig.interpolatedWith(juce::Colour(0xFFFFD166), 0.18f).brighter(isDarkMode ? 0.12f : 0.06f);
            ig.setColour(backGouache);
            ig.fillPath(backPath);
            fillPaperGrain(ig, backPath, 0.14f);
            ig.setColour(inkCol);
            ig.strokePath(backPath, juce::PathStrokeType(2.3f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

            const juce::Colour bodyGouache = paperCard.interpolatedWith(sig, isBypassed ? 0.08f : (isDarkMode ? 0.34f : 0.22f));
            ig.setColour(bodyGouache);
            ig.fillPath(cardPath);

            {
                juce::Graphics::ScopedSaveState clipState(ig);
                ig.reduceClipRegion(cardPath);

                const float headerH = std::min(36.0f, lr.getHeight() * 0.34f);
                ig.setColour(sig.withAlpha(isBypassed ? 0.10f : (isDarkMode ? 0.26f : 0.32f)));
                ig.fillRect(lr.getX(), lr.getY(), lr.getWidth(), headerH);

                fillPaperGrain(ig, cardPath, isDarkMode ? 0.17f : 0.14f);

                ig.setColour(juce::Colours::white.withAlpha(isDarkMode ? 0.16f : 0.62f));
                ig.strokePath(createComicCardPath(lr.reduced(1.5f), 13.5f, 2.8f),
                              juce::PathStrokeType(1.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

                ig.setColour(inkCol.withAlpha(0.55f));
                ig.drawLine(lr.getX() + 8.0f, lr.getY() + headerH, lr.getRight() - 8.0f, lr.getY() + headerH, 1.5f);
            }

            ig.setColour(isSelected ? sig.brighter(0.25f) : inkCol);
            ig.strokePath(cardPath, juce::PathStrokeType(isSelected ? 3.0f : 2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        g.drawImage(newEntry.img, r.getX() - 7.0f, r.getY() - 7.0f,
                    static_cast<float>(wPx + 16), static_cast<float>(hPx + 18),
                    0, 0, wPx + 16, hPx + 18);

        if (cc.size() >= 48)
        {
            auto oldest = std::min_element(cc.begin(), cc.end(),
                                           [](const auto& a, const auto& b) { return a.lastUse < b.lastUse; });
            *oldest = std::move(newEntry);
        }
        else
        {
            cc.push_back(std::move(newEntry));
        }

        ThemeAssetPack::instance().drawNineSliceCardFrame(g, r);
        return;
    }

    // Glow selezione / hover
    if (!glowColour.isTransparent())
    {
        g.setColour(glowColour.withAlpha(0.38f));
        g.drawRoundedRectangle(r.expanded(2.0f), cr + 2.0f, 3.6f);
    }

    // Corpo base 100% opaco per occlusione perfetta dei cavi sotto le card
    g.setColour(paperCard);
    g.fillRoundedRectangle(r, cr);

    // Riempimento pieno con il colore specifico del componente (preferito su MIMO per colpo d'occhio immediato)
    const float bodyFillAlpha = isBypassed ? 0.14f : (isDarkMode ? 0.34f : 0.46f);
    const float headerBandH = std::min(34.0f, r.getHeight() * 0.34f);
    {
        juce::Graphics::ScopedSaveState clipState(g);
        juce::Path clipPath;
        clipPath.addRoundedRectangle(r, cr);
        g.reduceClipRegion(clipPath);

        g.setColour(sig.withAlpha(bodyFillAlpha));
        g.fillRect(r);

        // Fascia header leggermente più profonda per ancorare LED, titolo e pulsanti
        g.setColour(sig.withAlpha(isBypassed ? 0.08f : 0.18f));
        g.fillRect(r.getX(), r.getY(), r.getWidth(), headerBandH);

        // Micro-accento superiore di 3px per distinguere la famiglia anche ad alta densità
        g.setColour(sig.withAlpha(isBypassed ? 0.40f : 0.92f));
        g.fillRect(r.getX(), r.getY(), r.getWidth(), 3.0f);
    }

    // Bordo pulito ad alto contrasto
    const juce::Colour borderCol = isSelected ? sig : (isBypassed ? borderSubtle : fountainInk.withAlpha(0.78f));
    g.setColour(borderCol);
    g.drawRoundedRectangle(r, cr, isSelected ? 2.6f : cardStrokeWidth);

    // Theme Engine Fase B: cornice 9-Slice opzionale in cache a 60 FPS
    ThemeAssetPack::instance().drawNineSliceCardFrame(g, r);
}

void MiMOLookAndFeel::drawCrayonHighlight(juce::Graphics& g, juce::Rectangle<float> bounds,
                                          juce::Colour colour, int seed)
{
    juce::ignoreUnused(seed);
    g.setColour(colour.withAlpha(0.65f));
    g.fillRoundedRectangle(bounds, 4.0f);
}

juce::Path MiMOLookAndFeel::createInkCablePath(juce::Point<float> start, juce::Point<float> end,
                                               const std::vector<juce::Point<float>>& freehandNorm,
                                               int seed, int boilTick, float amp,
                                               juce::Point<float> startNormal,
                                               juce::Point<float> endNormal)
{
    juce::ignoreUnused(freehandNorm);
    juce::Path path;
    path.startNewSubPath(start);

    const float dx = end.x - start.x;
    const float dy = end.y - start.y;
    const float dist = std::max(10.0f, std::hypot(dx, dy));

    // Determina le normali di uscita e di ingresso se non esplicitate
    juce::Point<float> n1 = startNormal;
    juce::Point<float> n2 = endNormal;

    if (n1.isOrigin() && n2.isOrigin())
    {
        if (std::abs(dy) > std::abs(dx) * 1.15f)
        {
            // Cavo prevalentemente verticale
            n1 = (dy > 0.0f) ? juce::Point<float>(0.0f, 1.0f) : juce::Point<float>(0.0f, -1.0f);
            n2 = (dy > 0.0f) ? juce::Point<float>(0.0f, -1.0f) : juce::Point<float>(0.0f, 1.0f);
        }
        else
        {
            // Cavo prevalentemente orizzontale
            n1 = (dx >= 0.0f) ? juce::Point<float>(1.0f, 0.0f) : juce::Point<float>(-1.0f, 0.0f);
            n2 = (dx >= 0.0f) ? juce::Point<float>(-1.0f, 0.0f) : juce::Point<float>(1.0f, 0.0f);
        }
    }
    else if (n1.isOrigin())
    {
        n1 = -n2;
    }
    else if (n2.isOrigin())
    {
        n2 = -n1;
    }

    const float k1 = juce::jlimit(30.0f, 140.0f, dist * 0.45f);
    const float k2 = juce::jlimit(30.0f, 140.0f, dist * 0.45f);

    const juce::Point<float> c1 = start + n1 * k1;
    const juce::Point<float> c2 = end + n2 * k2;

    // Linea viva con jittering organico controllato (pulsazione a 6 Hz lungo la campata)
    const int steps = juce::jlimit(12, 28, static_cast<int>(dist / 24.0f));

    for (int i = 1; i <= steps; ++i)
    {
        const float t = static_cast<float>(i) / static_cast<float>(steps);
        const float mt = 1.0f - t;

        const float x = mt * mt * mt * start.x
                      + 3.0f * mt * mt * t * c1.x
                      + 3.0f * mt * t * t * c2.x
                      + t * t * t * end.x;
        const float y = mt * mt * mt * start.y
                      + 3.0f * mt * mt * t * c1.y
                      + 3.0f * mt * t * t * c2.y
                      + t * t * t * end.y;

        const float tx = 3.0f * mt * mt * (c1.x - start.x)
                       + 6.0f * mt * t * (c2.x - c1.x)
                       + 3.0f * t * t * (end.x - c2.x);
        const float ty = 3.0f * mt * mt * (c1.y - start.y)
                       + 6.0f * mt * t * (c2.y - c1.y)
                       + 3.0f * t * t * (end.y - c2.y);
        const float tlen = std::max(1.0f, std::hypot(tx, ty));
        const float nx = -ty / tlen;
        const float ny = tx / tlen;

        // Jittering organico: gli estremi restano fissi sui pin (env = 0),
        // mentre la linea vibra con micro-irregolarità da inchiostro vivo a 6 Hz
        const float env = std::sin(juce::MathConstants<float>::pi * t);
        const float boilJitter = (seededFloat(seed + boilTick * 41, i * 3) - 0.5f) * amp * 1.6f;
        const float off = boilJitter * env;

        path.lineTo(x + nx * off, y + ny * off);
    }

    return path;
}

void MiMOLookAndFeel::drawPinJack(juce::Graphics& g, juce::Point<float> pos, float radius,
                                  PinShapeType shapeType, juce::Colour colour,
                                  bool isHovered, bool isSelected,
                                  bool isValidDropTarget, bool isFiringPulse)
{
    float r = radius;

    // Alone verde/salvia se è un target valido durante il trascinamento del cavo
    if (isValidDropTarget)
    {
        g.setColour(crayonSage.withAlpha(0.40f));
        g.fillEllipse(pos.x - r - 6.0f, pos.y - r - 6.0f, (r + 6.0f) * 2.0f, (r + 6.0f) * 2.0f);
        g.setColour(crayonSage);
        g.drawEllipse(pos.x - r - 6.0f, pos.y - r - 6.0f, (r + 6.0f) * 2.0f, (r + 6.0f) * 2.0f, 1.8f);
    }
    // Alone rosso/ciliegia se è selezionato
    else if (isSelected)
    {
        g.setColour(crayonCherry.withAlpha(0.45f));
        g.fillEllipse(pos.x - r - 7.0f, pos.y - r - 7.0f, (r + 7.0f) * 2.0f, (r + 7.0f) * 2.0f);
        g.setColour(crayonCherry);
        g.drawEllipse(pos.x - r - 7.0f, pos.y - r - 7.0f, (r + 7.0f) * 2.0f, (r + 7.0f) * 2.0f, 2.0f);
    }
    // Glow di hover quando il mouse passa sopra
    else if (isHovered)
    {
        g.setColour(crayonOchre.withAlpha(0.50f));
        g.fillEllipse(pos.x - r - 5.0f, pos.y - r - 5.0f, (r + 5.0f) * 2.0f, (r + 5.0f) * 2.0f);
    }

    if (shapeType == PinShapeType::TriggerDiamond)
    {
        // -------------------------------------------------------------
        // FORMA: ROMBO / DIAMOND (TRIGGER & IMPULSI)
        // -------------------------------------------------------------
        if (isFiringPulse)
            r *= 1.35f;

        juce::Path diamond;
        diamond.startNewSubPath(pos.x, pos.y - r);
        diamond.lineTo(pos.x + r, pos.y);
        diamond.lineTo(pos.x, pos.y + r);
        diamond.lineTo(pos.x - r, pos.y);
        diamond.closeSubPath();

        // Flash luminoso se il trigger è scattato in questo momento
        if (isFiringPulse)
        {
            g.setColour(colour.withAlpha(0.60f));
            g.strokePath(diamond, juce::PathStrokeType(6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // Base opaca scura/carta + ombra fumetto opzionale
        if (isComicStyle)
        {
            g.setColour(comicShadowColour().withAlpha(0.32f));
            g.fillPath(diamond, juce::AffineTransform::translation(1.5f, 1.8f));
        }
        g.setColour(isComicStyle ? (isDarkMode ? juce::Colour(0xFF29354A) : juce::Colour(0xFFFFFBF2))
                                 : (isDarkMode ? juce::Colour(0xFF1E2126) : juce::Colour(0xFFECE7DE)));
        g.fillPath(diamond);

        // Riempimento interno colore arancio ambra
        g.setColour(colour);
        juce::Path innerDiamond;
        const float ir = r * 0.58f;
        innerDiamond.startNewSubPath(pos.x, pos.y - ir);
        innerDiamond.lineTo(pos.x + ir, pos.y);
        innerDiamond.lineTo(pos.x, pos.y + ir);
        innerDiamond.lineTo(pos.x - ir, pos.y);
        innerDiamond.closeSubPath();
        g.fillPath(innerDiamond);

        // Bordo stilografico scuro o evidenziato
        g.setColour(isHovered ? crayonOchre : (isSelected ? crayonCherry : (isComicStyle ? comicInkColour() : fountainInk)));
        g.strokePath(diamond, juce::PathStrokeType(isSelected ? 2.4f : (isComicStyle ? 2.2f : 1.6f), juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    else if (shapeType == PinShapeType::ModulationTri)
    {
        // -------------------------------------------------------------
        // FORMA: TRIANGOLO (MODULAZIONE KNOB / CV)
        // -------------------------------------------------------------
        juce::Path tri;
        tri.startNewSubPath(pos.x, pos.y - r * 1.15f);
        tri.lineTo(pos.x + r * 1.05f, pos.y + r * 0.75f);
        tri.lineTo(pos.x - r * 1.05f, pos.y + r * 0.75f);
        tri.closeSubPath();

        // Base opaca
        if (isComicStyle)
        {
            g.setColour(comicShadowColour().withAlpha(0.32f));
            g.fillPath(tri, juce::AffineTransform::translation(1.5f, 1.8f));
        }
        g.setColour(isComicStyle ? (isDarkMode ? juce::Colour(0xFF29354A) : juce::Colour(0xFFFFFBF2))
                                 : (isDarkMode ? juce::Colour(0xFF1E2126) : juce::Colour(0xFFECE7DE)));
        g.fillPath(tri);

        // Riempimento interno pastello crayon
        g.setColour(colour);
        juce::Path innerTri;
        const float ir = r * 0.55f;
        innerTri.startNewSubPath(pos.x, pos.y - ir * 1.15f);
        innerTri.lineTo(pos.x + ir * 1.05f, pos.y + ir * 0.75f);
        innerTri.lineTo(pos.x - ir * 1.05f, pos.y + ir * 0.75f);
        innerTri.closeSubPath();
        g.fillPath(innerTri);

        // Bordo stilografico
        g.setColour(isHovered ? crayonOchre : (isSelected ? crayonCherry : (isComicStyle ? comicInkColour() : fountainInk)));
        g.strokePath(tri, juce::PathStrokeType(isSelected ? 2.4f : (isComicStyle ? 2.2f : 1.6f), juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    else if (shapeType == PinShapeType::SyncSquare)
    {
        // -------------------------------------------------------------
        // FORMA: QUADRATO (SINCRONIZZAZIONE BPM / TEMPO)
        // -------------------------------------------------------------
        if (isFiringPulse)
            r *= 1.30f;

        const float halfSide = r * 0.95f;
        const juce::Rectangle<float> sq(pos.x - halfSide, pos.y - halfSide, halfSide * 2.0f, halfSide * 2.0f);

        // Flash luminoso all'impulso di battito
        if (isFiringPulse)
        {
            g.setColour(colour.withAlpha(0.65f));
            g.drawRoundedRectangle(sq.expanded(3.0f), 2.5f, 3.0f);
        }

        // Base opaca scura o carta
        if (isComicStyle)
        {
            g.setColour(comicShadowColour().withAlpha(0.32f));
            g.fillRoundedRectangle(sq.translated(1.5f, 1.8f), 2.5f);
        }
        g.setColour(isComicStyle ? (isDarkMode ? juce::Colour(0xFF29354A) : juce::Colour(0xFFFFFBF2))
                                 : (isDarkMode ? juce::Colour(0xFF1E2126) : juce::Colour(0xFFECE7DE)));
        g.fillRoundedRectangle(sq, 2.0f);

        // Riempimento interno colore giallo/ocra vivo
        g.setColour(colour);
        const float innerHalf = halfSide * 0.60f;
        g.fillRoundedRectangle(juce::Rectangle<float>(pos.x - innerHalf, pos.y - innerHalf, innerHalf * 2.0f, innerHalf * 2.0f), 1.5f);

        // Bordo stilografico scuro o evidenziato
        g.setColour(isHovered ? crayonOchre : (isSelected ? crayonCherry : (isComicStyle ? comicInkColour() : fountainInk)));
        g.drawRoundedRectangle(sq, 2.0f, isSelected ? 2.4f : (isComicStyle ? 2.2f : 1.6f));
    }
    else if (shapeType == PinShapeType::MidiPentagon)
    {
        // -------------------------------------------------------------
        // FORMA: PENTAGONO (NOTE MIDI IN / OUT)
        // -------------------------------------------------------------
        if (isFiringPulse)
            r *= 1.30f;

        auto makePentagon = [&](float rad)
        {
            juce::Path p;
            for (int k = 0; k < 5; ++k)
            {
                const float angle = -juce::MathConstants<float>::halfPi
                                  + static_cast<float>(k) * (juce::MathConstants<float>::twoPi / 5.0f);
                const float px = pos.x + rad * std::cos(angle);
                const float py = pos.y + rad * std::sin(angle);
                if (k == 0) p.startNewSubPath(px, py);
                else        p.lineTo(px, py);
            }
            p.closeSubPath();
            return p;
        };

        const juce::Path pent = makePentagon(r * 1.12f);

        if (isFiringPulse)
        {
            g.setColour(colour.withAlpha(0.60f));
            g.strokePath(pent, juce::PathStrokeType(5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // Base opaca scura/carta
        if (isComicStyle)
        {
            g.setColour(comicShadowColour().withAlpha(0.32f));
            g.fillPath(pent, juce::AffineTransform::translation(1.5f, 1.8f));
        }
        g.setColour(isComicStyle ? (isDarkMode ? juce::Colour(0xFF29354A) : juce::Colour(0xFFFFFBF2))
                                 : (isDarkMode ? juce::Colour(0xFF1E2126) : juce::Colour(0xFFECE7DE)));
        g.fillPath(pent);

        // Contatto interno pastello MIDI
        g.setColour(colour);
        g.fillPath(makePentagon(r * 0.62f));

        // Bordo stilografico scuro o evidenziato
        g.setColour(isHovered ? crayonOchre : (isSelected ? crayonCherry : (isComicStyle ? comicInkColour() : fountainInk)));
        g.strokePath(pent, juce::PathStrokeType(isSelected ? 2.4f : (isComicStyle ? 2.2f : 1.6f), juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    else if (shapeType == PinShapeType::VisualHexagon)
    {
        // -------------------------------------------------------------
        // FORMA: ESAGONO (VIDEO / ISF SHADER / DMX / WLED)
        // -------------------------------------------------------------
        if (isFiringPulse)
            r *= 1.30f;

        auto makeHexagon = [&](float rad)
        {
            juce::Path p;
            for (int k = 0; k < 6; ++k)
            {
                const float angle = static_cast<float>(k) * (juce::MathConstants<float>::twoPi / 6.0f);
                const float px = pos.x + rad * std::cos(angle);
                const float py = pos.y + rad * std::sin(angle);
                if (k == 0) p.startNewSubPath(px, py);
                else        p.lineTo(px, py);
            }
            p.closeSubPath();
            return p;
        };

        const juce::Path hex = makeHexagon(r * 1.12f);

        if (isFiringPulse)
        {
            g.setColour(colour.withAlpha(0.60f));
            g.strokePath(hex, juce::PathStrokeType(5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        if (isComicStyle)
        {
            g.setColour(comicShadowColour().withAlpha(0.32f));
            g.fillPath(hex, juce::AffineTransform::translation(1.5f, 1.8f));
        }
        g.setColour(isComicStyle ? (isDarkMode ? juce::Colour(0xFF29354A) : juce::Colour(0xFFFFFBF2))
                                 : (isDarkMode ? juce::Colour(0xFF1E2126) : juce::Colour(0xFFECE7DE)));
        g.fillPath(hex);

        g.setColour(colour);
        g.fillPath(makeHexagon(r * 0.60f));

        g.setColour(isHovered ? crayonOchre : (isSelected ? crayonCherry : (isComicStyle ? comicInkColour() : fountainInk)));
        g.strokePath(hex, juce::PathStrokeType(isSelected ? 2.4f : (isComicStyle ? 2.2f : 1.6f), juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    else
    {
        // -------------------------------------------------------------
        // FORMA: CERCHIO (AUDIO STEREO)
        // -------------------------------------------------------------
        // Base presa jack
        if (isFiringPulse)
        {
            r *= 1.30f;
            g.setColour(colour.withAlpha(0.60f));
            g.drawEllipse(pos.x - r - 2.0f, pos.y - r - 2.0f, (r + 2.0f) * 2.0f, (r + 2.0f) * 2.0f, 3.0f);
        }
        if (isComicStyle)
        {
            g.setColour(comicShadowColour().withAlpha(0.32f));
            g.fillEllipse(pos.x - r + 1.5f, pos.y - r + 1.8f, r * 2.0f, r * 2.0f);
        }
        g.setColour(isComicStyle ? (isDarkMode ? juce::Colour(0xFF29354A) : juce::Colour(0xFFFFFBF2))
                                 : (isDarkMode ? juce::Colour(0xFF1E2126) : juce::Colour(0xFFECE7DE)));
        g.fillEllipse(pos.x - r, pos.y - r, r * 2.0f, r * 2.0f);

        // Contatto interno inchiostro
        g.setColour(colour);
        const float ir = r * 0.55f;
        g.fillEllipse(pos.x - ir, pos.y - ir, ir * 2.0f, ir * 2.0f);

        // Bordo esterno presa jack
        g.setColour(isHovered ? crayonOchre : (isSelected ? crayonCherry : (isComicStyle ? comicInkColour() : fountainInk)));
        g.drawEllipse(pos.x - r, pos.y - r, r * 2.0f, r * 2.0f, isSelected ? 2.4f : (isComicStyle ? 2.2f : 1.6f));
    }
}

void MiMOLookAndFeel::drawInkCable(juce::Graphics& g, juce::Point<float> start, juce::Point<float> end,
                                   const std::vector<juce::Point<float>>& freehandNorm,
                                   int seed, int boilTick, bool isModulation,
                                   juce::Colour modColour, bool isHighlighted,
                                   bool isExposeCable,
                                   juce::Point<float> startNormal,
                                   juce::Point<float> endNormal,
                                   bool isTrigger,
                                   float pulseAlpha)
{
    const float amp = (isModulation || isTrigger) ? 2.3f : 1.7f;
    const bool needDashedSpine = (isTrigger || isModulation || isExposeCable);
    const int sx = juce::roundToInt(start.x);
    const int sy = juce::roundToInt(start.y);
    const int ex = juce::roundToInt(end.x);
    const int ey = juce::roundToInt(end.y);
    const uint8_t cFlags = static_cast<uint8_t>((isModulation ? 1 : 0) | (isTrigger ? 2 : 0) | (isExposeCable ? 4 : 0) | (isComicStyle ? 8 : 0));

    const CableGeomCacheEntry* cachedCable = nullptr;
    if (freehandNorm.empty())
    {
        auto& cList = cableCache();
        const uint64_t now = ++cacheClock();
        for (auto& entry : cList)
        {
            if (entry.sx == sx && entry.sy == sy && entry.ex == ex && entry.ey == ey &&
                entry.seed == seed && entry.boilTick == boilTick && entry.flags == cFlags)
            {
                entry.lastUse = now;
                cachedCable = &entry;
                break;
            }
        }
        if (cachedCable == nullptr)
        {
            CableGeomCacheEntry entry;
            entry.sx = sx; entry.sy = sy; entry.ex = ex; entry.ey = ey;
            entry.seed = seed; entry.boilTick = boilTick; entry.flags = cFlags;
            entry.lastUse = now;
            entry.basePath = createInkCablePath(start, end, freehandNorm, seed, boilTick, amp, startNormal, endNormal);
            if (needDashedSpine)
            {
                const float sLen[2] = { isExposeCable ? 3.5f : 7.0f, 5.0f };
                juce::PathStrokeType(isComicStyle ? 1.35f : 1.3f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)
                    .createDashedStroke(entry.dashedSpine, entry.basePath, sLen, 2);
            }
            if (cList.size() >= 96)
            {
                auto oldest = std::min_element(cList.begin(), cList.end(),
                                               [](const auto& a, const auto& b) { return a.lastUse < b.lastUse; });
                *oldest = std::move(entry);
                cachedCable = &(*oldest);
            }
            else
            {
                cList.push_back(std::move(entry));
                cachedCable = &cList.back();
            }
        }
    }

    juce::Path tempPath;
    juce::Path tempDashed;
    if (cachedCable == nullptr)
    {
        tempPath = createInkCablePath(start, end, freehandNorm, seed, boilTick, amp, startNormal, endNormal);
        if (needDashedSpine)
        {
            const float sLen[2] = { isExposeCable ? 3.5f : 7.0f, 5.0f };
            juce::PathStrokeType(isComicStyle ? 1.35f : 1.3f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)
                .createDashedStroke(tempDashed, tempPath, sLen, 2);
        }
    }
    const juce::Path& d1 = (cachedCable != nullptr) ? cachedCable->basePath : tempPath;
    const juce::Path& dashedSpine = (cachedCable != nullptr) ? cachedCable->dashedSpine : tempDashed;

    if (isHighlighted)
    {
        g.setColour(crayonCherry.withAlpha(0.65f));
        g.strokePath(d1, juce::PathStrokeType(14.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    if (isComicStyle)
    {
        const juce::Colour trigCol(0xFFFF7A18);
        const bool hasCustomCol = (modColour != fountainInk && !modColour.isTransparent() && modColour != juce::Colour(0x00000000));
        const juce::Colour waxCol = isTrigger ? trigCol
                                              : (hasCustomCol ? modColour : (isDarkMode ? familyInput : fountainInk));
        const juce::Colour inkCol = comicInkColour();

        if (isTrigger && pulseAlpha > 0.05f)
        {
            g.setColour(trigCol.withAlpha(pulseAlpha * 0.58f));
            g.strokePath(d1, juce::PathStrokeType(9.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // Cavo leggero a pastello a cera (4 passate snelle senza createDashedStroke per frame)
        g.setColour(waxCol.withAlpha(0.38f));
        g.strokePath(d1, juce::PathStrokeType(4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        g.setColour(waxCol.withAlpha(0.92f));
        g.strokePath(d1, juce::PathStrokeType(2.35f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        {
            auto sideFiber = d1;
            sideFiber.applyTransform(juce::AffineTransform::translation(-0.9f, -0.8f));
            g.setColour(waxCol.brighter(0.24f).withAlpha(0.58f));
            g.strokePath(sideFiber, juce::PathStrokeType(1.15f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        if (needDashedSpine)
        {
            g.setColour(inkCol.withAlpha(0.84f));
            g.fillPath(dashedSpine);
        }
        else
        {
            auto shadowCurve = d1;
            shadowCurve.applyTransform(juce::AffineTransform::translation(0.6f, 1.1f));
            g.setColour(inkCol.withAlpha(0.42f));
            g.strokePath(shadowCurve, juce::PathStrokeType(1.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        return;
    }

    if (isTrigger)
    {
        // Cavo Trigger: linea arancio fiamma con bagliore all'impulso
        const juce::Colour trigCol = juce::Colour(0xFFFF7A18);
        if (pulseAlpha > 0.05f)
        {
            g.setColour(trigCol.withAlpha(pulseAlpha * 0.70f));
            g.strokePath(d1, juce::PathStrokeType(10.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        g.setColour(trigCol.withAlpha(0.90f));
        g.strokePath(d1, juce::PathStrokeType(4.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        g.setColour(fountainInk);
        g.fillPath(dashedSpine);
    }
    else if (!isModulation && !isExposeCable)
    {
        // Cavo Audio: se possiede un colore timbrico caratteristico, disegna la guaina pastello con anima a inchiostro
        if (modColour != fountainInk && modColour != juce::Colours::transparentBlack && modColour != juce::Colour(0x00000000))
        {
            g.setColour(modColour.withAlpha(0.88f));
            g.strokePath(d1, juce::PathStrokeType(4.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

            g.setColour(fountainInk);
            g.strokePath(d1, juce::PathStrokeType(1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        else
        {
            g.setColour(fountainInk);
            g.strokePath(d1, juce::PathStrokeType(2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }
    else
    {
        // Cavo di Modulazione o Esposizione: traccia a pastello + tratteggio
        g.setColour(modColour.withAlpha(0.85f));
        g.strokePath(d1, juce::PathStrokeType(5.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        g.setColour(fountainInk);
        g.fillPath(dashedSpine);
    }
}

void MiMOLookAndFeel::drawCrayonKnob(juce::Graphics& g, juce::Rectangle<float> bounds,
                                     float normValue, juce::Colour crayonColour,
                                     const juce::String& label, const juce::String& valueText,
                                     int seed, bool isModulated, juce::Colour modColour)
{
    const float knobDiameter = std::min(bounds.getWidth() - 8.0f, bounds.getHeight() - 28.0f);
    const float radius = std::max(14.0f, knobDiameter * 0.5f);
    const juce::Point<float> centre(bounds.getCentreX(), bounds.getY() + radius + 4.0f);

    const float startAngle = -0.75f * juce::MathConstants<float>::pi;
    const float endAngle   =  0.75f * juce::MathConstants<float>::pi;
    const float clamped    = juce::jlimit(0.0f, 1.0f, normValue);
    const float curAngle   = startAngle + clamped * (endAngle - startAngle);

    // 1. Anello se modulato
    if (isModulated)
    {
        g.setColour(modColour);
        g.drawEllipse(centre.x - radius - 3.0f, centre.y - radius - 3.0f, (radius + 3.0f) * 2.0f, (radius + 3.0f) * 2.0f, 2.0f);
    }

    // 2. Traccia di fondo a inchiostro
    juce::Path bgTrack;
    bgTrack.addCentredArc(centre.x, centre.y, radius - 1.0f, radius - 1.0f, 0.0f, startAngle, endAngle, true);
    g.setColour(fountainInk.withAlpha(0.25f));
    g.strokePath(bgTrack, juce::PathStrokeType(1.5f));

    // 3. Arco pastello attivo
    if (clamped > 0.01f)
    {
        juce::Path activeArc;
        activeArc.addCentredArc(centre.x, centre.y, radius - 1.5f, radius - 1.5f, 0.0f, startAngle, curAngle, true);
        if (isComicStyle)
        {
            g.setColour(crayonColour.withAlpha(0.30f));
            g.strokePath(activeArc, juce::PathStrokeType(8.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour(crayonColour.withAlpha(0.92f));
            g.strokePath(activeArc, juce::PathStrokeType(5.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        else
        {
            g.setColour(crayonColour.withAlpha(0.88f));
            g.strokePath(activeArc, juce::PathStrokeType(6.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }

    // 4. Disco interno / SVG vettoriale Fase B
    const float innerR = radius - 6.0f;
    const juce::Rectangle<float> knobBounds(centre.x - innerR, centre.y - innerR, innerR * 2.0f, innerR * 2.0f);
    if (!ThemeAssetPack::instance().hasVectorKnob()
        || !ThemeAssetPack::instance().drawVectorKnobOverlay(g, knobBounds, curAngle))
    {
        if (isComicStyle)
        {
            g.setColour(comicShadowColour().withAlpha(isDarkMode ? 0.52f : 0.22f));
            g.fillEllipse(knobBounds.translated(2.0f, 2.8f));
        }

        g.setColour(paperCard);
        g.fillEllipse(knobBounds);

        g.setColour(isComicStyle ? comicInkColour() : fountainInk);
        g.drawEllipse(knobBounds, isComicStyle ? 2.3f : 1.5f);
        if (isComicStyle && isDarkMode)
        {
            g.setColour(crayonColour.withAlpha(0.38f));
            g.drawEllipse(knobBounds.reduced(1.8f), 1.1f);
        }

        // 5. Lancetta a inchiostro
        const juce::Point<float> p1(
            centre.x + std::sin(curAngle) * (innerR * 0.15f),
            centre.y - std::cos(curAngle) * (innerR * 0.15f)
        );
        const juce::Point<float> p2(
            centre.x + std::sin(curAngle) * (innerR - 2.0f),
            centre.y - std::cos(curAngle) * (innerR - 2.0f)
        );
        g.setColour(fountainInk);
        g.drawLine(p1.x, p1.y, p2.x, p2.y, isComicStyle ? 2.6f : 2.0f);
    }

    // 6. Testi
    const int textY = static_cast<int>(centre.y + radius + 3.0f);
    g.setColour(fountainInk);
    g.setFont(juce::Font(12.5f, juce::Font::bold));
    g.drawFittedText(label, static_cast<int>(bounds.getX()), textY, static_cast<int>(bounds.getWidth()), 14,
                     juce::Justification::centred, 1);

    g.setColour(inkMuted);
    g.setFont(juce::Font(11.0f, juce::Font::plain));
    g.drawFittedText(valueText, static_cast<int>(bounds.getX()), textY + 13, static_cast<int>(bounds.getWidth()), 13,
                     juce::Justification::centred, 1);
}

void MiMOLookAndFeel::drawCrayonToggleButton(juce::Graphics& g, juce::Rectangle<float> bounds,
                                             bool isOn, juce::Colour crayonColour,
                                             const juce::String& label, int /*seed*/,
                                             bool isModulated, juce::Colour modColour)
{
    const float padW = juce::jlimit(34.0f, 52.0f, bounds.getWidth() - 12.0f);
    const float padH = juce::jlimit(28.0f, 38.0f, bounds.getHeight() - 36.0f);
    const juce::Rectangle<float> cap(bounds.getCentreX() - padW * 0.5f,
                                     bounds.getY() + 10.0f,
                                     padW, padH);

    if (isModulated)
    {
        g.setColour(modColour);
        g.drawRoundedRectangle(cap.expanded(3.0f), 9.0f, 2.0f);
    }

    const float capR = isComicStyle ? 10.0f : 7.0f;
    if (isComicStyle && isOn)
    {
        const auto backCap = cap.translated(-2.0f, -2.2f);
        g.setColour(crayonColour.interpolatedWith(juce::Colour(0xFFFFD166), 0.18f));
        g.fillRoundedRectangle(backCap, capR);
        g.setColour(comicInkColour());
        g.drawRoundedRectangle(backCap, capR, 1.6f);
    }

    // Ombra tattile sottostante
    g.setColour(isComicStyle ? comicShadowColour().withAlpha(isDarkMode ? 0.50f : 0.22f)
                             : fountainInk.withAlpha(0.18f));
    g.fillRoundedRectangle(isComicStyle ? cap.translated(2.0f, 2.8f)
                                        : cap.translated(0.0f, isOn ? 1.0f : 2.5f), capR);

    const juce::Colour fillCol = isOn ? crayonColour.withAlpha(0.90f) : paperCard;
    g.setColour(fillCol);
    g.fillRoundedRectangle(cap, capR);

    g.setColour(isComicStyle ? comicInkColour() : (isOn ? fountainInk : fountainInk.withAlpha(0.55f)));
    g.drawRoundedRectangle(cap, capR, isComicStyle ? 2.2f : 1.5f);

    // LED stato
    const juce::Rectangle<float> led(cap.getCentreX() - 4.0f, cap.getY() + 5.0f, 8.0f, 8.0f);
    g.setColour(isOn ? juce::Colour(0xFF22C55E) : fountainInk.withAlpha(0.18f));
    g.fillEllipse(led);
    g.setColour(fountainInk.withAlpha(0.45f));
    g.drawEllipse(led, 1.0f);

    g.setColour(fountainInk);
    g.setFont(juce::Font(10.0f, juce::Font::bold));
    g.drawText(isOn ? "ON" : "OFF",
               cap.withTrimmedTop(12.0f).toNearestInt(),
               juce::Justification::centred, false);

    const int textY = static_cast<int>(cap.getBottom() + 7.0f);
    g.setColour(fountainInk);
    g.setFont(juce::Font(12.0f, juce::Font::bold));
    g.drawFittedText(label, static_cast<int>(bounds.getX()), textY, static_cast<int>(bounds.getWidth()), 14,
                     juce::Justification::centred, 1);
}

void MiMOLookAndFeel::drawCrayonFader(juce::Graphics& g, juce::Rectangle<float> bounds,
                                      float normValue, juce::Colour crayonColour,
                                      const juce::String& label, const juce::String& valueText,
                                      int /*seed*/, bool isModulated, juce::Colour modColour)
{
    const float clamped = juce::jlimit(0.0f, 1.0f, normValue);
    const float trackW = 10.0f;
    const float trackH = juce::jlimit(28.0f, 44.0f, bounds.getHeight() - 34.0f);
    const juce::Rectangle<float> track(bounds.getCentreX() - trackW * 0.5f,
                                       bounds.getY() + 6.0f,
                                       trackW, trackH);

    if (isModulated)
    {
        g.setColour(modColour);
        g.drawRoundedRectangle(track.expanded(4.0f), 6.0f, 2.0f);
    }

    g.setColour(isComicStyle ? paperBg.withAlpha(0.92f) : fountainInk.withAlpha(0.16f));
    g.fillRoundedRectangle(track, 4.0f);
    g.setColour(isComicStyle ? comicInkColour() : fountainInk.withAlpha(0.40f));
    g.drawRoundedRectangle(track, 4.0f, isComicStyle ? 1.9f : 1.2f);

    const float fillH = trackH * clamped;
    if (fillH > 1.0f)
    {
        const juce::Rectangle<float> active(track.getX() + 1.5f, track.getBottom() - fillH,
                                            track.getWidth() - 3.0f, fillH);
        g.setColour(crayonColour.withAlpha(isComicStyle ? 0.92f : 0.86f));
        g.fillRoundedRectangle(active, 3.0f);
    }

    const float thumbY = track.getBottom() - clamped * (trackH - 8.0f) - 4.0f;
    const juce::Rectangle<float> thumb(bounds.getCentreX() - 12.0f, thumbY - 4.5f, 24.0f, 9.0f);
    if (isComicStyle)
    {
        g.setColour(comicShadowColour().withAlpha(0.35f));
        g.fillRoundedRectangle(thumb.translated(1.4f, 1.8f), 4.0f);
    }
    g.setColour(paperCard);
    g.fillRoundedRectangle(thumb, isComicStyle ? 4.0f : 3.5f);
    g.setColour(isComicStyle ? comicInkColour() : fountainInk);
    g.drawRoundedRectangle(thumb, isComicStyle ? 4.0f : 3.5f, isComicStyle ? 2.0f : 1.4f);
    g.drawLine(thumb.getX() + 5.0f, thumb.getCentreY(), thumb.getRight() - 5.0f, thumb.getCentreY(), 1.2f);

    const int textY = static_cast<int>(track.getBottom() + 4.0f);
    g.setColour(fountainInk);
    g.setFont(juce::Font(12.0f, juce::Font::bold));
    g.drawFittedText(label, static_cast<int>(bounds.getX()), textY, static_cast<int>(bounds.getWidth()), 14,
                     juce::Justification::centred, 1);

    g.setColour(inkMuted);
    g.setFont(juce::Font(10.5f, juce::Font::plain));
    g.drawFittedText(valueText, static_cast<int>(bounds.getX()), textY + 13, static_cast<int>(bounds.getWidth()), 13,
                     juce::Justification::centred, 1);
}

void MiMOLookAndFeel::drawModWheel(juce::Graphics& g, juce::Rectangle<float> bounds,
                                   float normValue, juce::Colour accentColour,
                                   const juce::String& label, const juce::String& valueText,
                                   bool isModulated, juce::Colour modColour)
{
    const float clamped = juce::jlimit(0.0f, 1.0f, normValue);
    const float wheelW = juce::jlimit(18.0f, 26.0f, bounds.getWidth() - 18.0f);
    const float wheelH = juce::jlimit(28.0f, 52.0f, bounds.getHeight() - 34.0f);
    const juce::Rectangle<float> wheel(bounds.getCentreX() - wheelW * 0.5f,
                                       bounds.getY() + 4.0f,
                                       wheelW, wheelH);

    if (isModulated)
    {
        g.setColour(modColour);
        g.drawRoundedRectangle(wheel.expanded(3.0f), 6.0f, 2.0f);
    }

    // Alloggiamento incassato della ruota
    g.setColour(juce::Colour(0xFF14161B));
    g.fillRoundedRectangle(wheel, 4.5f);

    // Zigrinatura orizzontale della wheel
    g.setColour(juce::Colours::white.withAlpha(0.11f));
    for (int rib = 1; rib <= 7; ++rib)
    {
        const float ry = wheel.getY() + (wheel.getHeight() * static_cast<float>(rib) / 8.0f);
        g.drawLine(wheel.getX() + 3.0f, ry, wheel.getRight() - 3.0f, ry, 1.0f);
    }

    // Riempimento luminoso dal basso verso l'alto
    if (clamped > 0.005f)
    {
        const float fillH = wheel.getHeight() * clamped;
        const juce::Rectangle<float> activeFill(wheel.getX() + 1.5f, wheel.getBottom() - fillH,
                                                wheel.getWidth() - 3.0f, fillH);
        g.setColour(accentColour.withAlpha(0.55f));
        g.fillRoundedRectangle(activeFill, 3.0f);
    }

    // Bordo housing
    g.setColour(isComicStyle ? comicInkColour() : fountainInk);
    g.drawRoundedRectangle(wheel, 4.5f, isComicStyle ? 2.0f : 1.5f);

    // Tacca cursore luminosa ad alto contrasto
    const float thumbY = juce::jlimit(wheel.getY() + 3.0f, wheel.getBottom() - 3.0f,
                                      wheel.getBottom() - clamped * wheel.getHeight());
    const juce::Rectangle<float> thumb(wheel.getX() + 2.0f, thumbY - 2.5f, wheel.getWidth() - 4.0f, 5.0f);
    if (isComicStyle)
    {
        g.setColour(comicShadowColour().withAlpha(0.35f));
        g.fillRoundedRectangle(thumb.translated(1.2f, 1.5f), 2.5f);
    }
    g.setColour(accentColour);
    g.fillRoundedRectangle(thumb, 2.0f);
    g.setColour(isComicStyle ? comicInkColour() : juce::Colour(0xFF14161B));
    g.drawRoundedRectangle(thumb, 2.0f, isComicStyle ? 1.6f : 1.0f);

    // Etichetta e valore allineati al piede come drawCrayonKnob
    const int textY = static_cast<int>(wheel.getBottom() + 4.0f);
    g.setColour(fountainInk);
    g.setFont(juce::Font(12.0f, juce::Font::bold));
    g.drawFittedText(label, static_cast<int>(bounds.getX()), textY, static_cast<int>(bounds.getWidth()), 14,
                     juce::Justification::centred, 1);

    g.setColour(inkMuted);
    g.setFont(juce::Font(11.0f, juce::Font::plain));
    g.drawFittedText(valueText, static_cast<int>(bounds.getX()), textY + 13, static_cast<int>(bounds.getWidth()), 13,
                     juce::Justification::centred, 1);
}

void MiMOLookAndFeel::drawCameraIcon(juce::Graphics& g, juce::Rectangle<float> bounds)
{
    const auto b = bounds.reduced(3.0f);
    juce::Rectangle<float> body(b.getX(), b.getY() + b.getHeight() * 0.22f, b.getWidth(), b.getHeight() * 0.72f);
    g.setColour(paperCard);
    g.fillRoundedRectangle(body, 3.0f);

    g.setColour(fountainInk);
    g.drawRoundedRectangle(body, 3.0f, 1.6f);

    juce::Path top;
    top.startNewSubPath(body.getX() + body.getWidth() * 0.28f, body.getY());
    top.lineTo(body.getX() + body.getWidth() * 0.36f, b.getY());
    top.lineTo(body.getX() + body.getWidth() * 0.64f, b.getY());
    top.lineTo(body.getX() + body.getWidth() * 0.72f, body.getY());
    g.strokePath(top, juce::PathStrokeType(1.6f));

    const float lr = std::min(body.getWidth(), body.getHeight()) * 0.28f;
    g.setColour(crayonCyan.withAlpha(0.65f));
    g.fillEllipse(body.getCentreX() - lr, body.getCentreY() - lr, lr * 2.0f, lr * 2.0f);
    g.setColour(fountainInk);
    g.drawEllipse(body.getCentreX() - lr, body.getCentreY() - lr, lr * 2.0f, lr * 2.0f, 1.5f);
}

void MiMOLookAndFeel::drawStudioIcon(juce::Graphics& g, juce::Rectangle<float> bounds, juce::Colour accent)
{
    const auto b = bounds.reduced(3.0f);
    drawSketchBox(g, b, 801, accent, 0.55f, juce::Colours::transparentBlack, 1.5f);
    g.setColour(fountainInk);
    g.drawLine(b.getX() + 4.0f, b.getCentreY(), b.getRight() - 4.0f, b.getCentreY(), 1.4f);
}

void MiMOLookAndFeel::drawTimelineIcon(juce::Graphics& g, juce::Rectangle<float> bounds, juce::Colour accent)
{
    const auto b = bounds.reduced(3.0f);
    const float h = b.getHeight() / 3.0f;
    g.setColour(accent.withAlpha(0.85f));
    g.fillRoundedRectangle(b.getX(), b.getY() + 1.0f, b.getWidth() * 0.72f, std::max(2.5f, h - 2.0f), 1.5f);
    g.fillRoundedRectangle(b.getX() + b.getWidth() * 0.24f, b.getY() + h + 1.0f, b.getWidth() * 0.76f, std::max(2.5f, h - 2.0f), 1.5f);
    g.fillRoundedRectangle(b.getX() + 2.0f, b.getY() + h * 2.0f + 1.0f, b.getWidth() * 0.58f, std::max(2.5f, h - 2.0f), 1.5f);
    g.setColour(fountainInk);
    g.drawRoundedRectangle(b.getX(), b.getY() + 1.0f, b.getWidth() * 0.72f, std::max(2.5f, h - 2.0f), 1.5f, 1.1f);
    g.drawRoundedRectangle(b.getX() + b.getWidth() * 0.24f, b.getY() + h + 1.0f, b.getWidth() * 0.76f, std::max(2.5f, h - 2.0f), 1.5f, 1.1f);
}

void MiMOLookAndFeel::drawLiveIcon(juce::Graphics& g, juce::Rectangle<float> bounds, juce::Colour accent)
{
    const auto b = bounds.reduced(3.0f);
    juce::Path bolt;
    bolt.startNewSubPath(b.getCentreX() + 2.0f, b.getY());
    bolt.lineTo(b.getX() + 3.0f, b.getCentreY() + 1.0f);
    bolt.lineTo(b.getCentreX() + 1.0f, b.getCentreY() + 1.0f);
    bolt.lineTo(b.getCentreX() - 2.0f, b.getBottom());
    bolt.lineTo(b.getRight() - 3.0f, b.getCentreY() - 1.0f);
    bolt.lineTo(b.getCentreX() - 1.0f, b.getCentreY() - 1.0f);
    bolt.closeSubPath();

    g.setColour(accent.withAlpha(0.8f));
    g.fillPath(bolt);
    g.setColour(fountainInk);
    g.strokePath(bolt, juce::PathStrokeType(1.5f));
}

void MiMOLookAndFeel::drawCommunityIcon(juce::Graphics& g, juce::Rectangle<float> bounds, juce::Colour accent)
{
    const auto b = bounds.reduced(3.0f);
    const float r = b.getWidth() * 0.22f;
    g.setColour(accent.withAlpha(0.75f));
    g.fillEllipse(b.getCentreX() - r, b.getY() + 1.0f, r * 2.0f, r * 2.0f);
    g.setColour(fountainInk);
    g.drawEllipse(b.getCentreX() - r, b.getY() + 1.0f, r * 2.0f, r * 2.0f, 1.5f);
    g.drawRoundedRectangle(b.getX() + 2.0f, b.getCentreY() + 1.0f, b.getWidth() - 4.0f, b.getHeight() * 0.42f, 4.0f, 1.5f);
}

void MiMOLookAndFeel::drawDesignIcon(juce::Graphics& g, juce::Rectangle<float> bounds, juce::Colour accent)
{
    const auto b = bounds.reduced(3.5f);
    juce::Path tri;
    tri.startNewSubPath(b.getX(), b.getBottom());
    tri.lineTo(b.getX(), b.getY() + 1.0f);
    tri.lineTo(b.getRight(), b.getBottom());
    tri.closeSubPath();

    g.setColour(accent.withAlpha(0.72f));
    g.fillPath(tri);
    g.setColour(fountainInk);
    g.strokePath(tri, juce::PathStrokeType(1.5f));
    // Matita obliqua in alto a destra
    g.drawLine(b.getCentreX() + 1.0f, b.getCentreY() - 2.0f, b.getRight() - 1.0f, b.getY() + 1.0f, 1.8f);
}

void MiMOLookAndFeel::drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                                       float sliderPosProportional, float rotaryStartAngle,
                                       float rotaryEndAngle, juce::Slider& slider)
{
    juce::ignoreUnused(rotaryStartAngle, rotaryEndAngle);
    const juce::Rectangle<float> bounds(static_cast<float>(x), static_cast<float>(y),
                                        static_cast<float>(width), static_cast<float>(height));
    drawCrayonKnob(g, bounds, sliderPosProportional, crayonOchre,
                   slider.getName(), slider.getTextFromValue(slider.getValue()),
                   slider.getName().hashCode());
}

void MiMOLookAndFeel::drawButtonBackground(juce::Graphics& g, juce::Button& button,
                                           const juce::Colour& backgroundColour,
                                           bool shouldDrawButtonAsHighlighted,
                                           bool shouldDrawButtonAsDown)
{
    auto bounds = button.getLocalBounds().toFloat().reduced(1.5f);
    auto fill = backgroundColour.isTransparent() ? crayonOchre : backgroundColour;
    float alpha = shouldDrawButtonAsDown ? 0.85f : (shouldDrawButtonAsHighlighted ? 0.65f : 0.42f);
    drawSketchBox(g, bounds, button.getButtonText().hashCode(), fill, alpha,
                  juce::Colours::transparentBlack, 1.6f);
}

void MiMOLookAndFeel::drawButtonText(juce::Graphics& g, juce::TextButton& button,
                                     bool shouldDrawButtonAsHighlighted,
                                     bool shouldDrawButtonAsDown)
{
    juce::ignoreUnused(shouldDrawButtonAsHighlighted, shouldDrawButtonAsDown);
    g.setFont(juce::Font(13.5f, juce::Font::bold));
    g.setColour(fountainInk);
    g.drawFittedText(button.getButtonText(), button.getLocalBounds().reduced(6, 2),
                     juce::Justification::centred, 1);
}

} // namespace mimo
