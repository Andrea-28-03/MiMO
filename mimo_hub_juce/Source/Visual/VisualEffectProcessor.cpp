#include "VisualEffectProcessor.h"
#include <algorithm>
#include <cmath>

namespace mimo::visual
{

namespace
{
constexpr float kTwoPi = 6.28318530718f;
constexpr float kPi = 3.14159265359f;

inline juce::uint8 clampByte(float v) noexcept
{
    return static_cast<juce::uint8>(juce::jlimit(0, 255, juce::roundToInt(v)));
}

inline void hsvToRgb(float h, float s, float v, float& outR, float& outG, float& outB) noexcept
{
    h = h - std::floor(h);
    const float i = std::floor(h * 6.0f);
    const float f = h * 6.0f - i;
    const float p = v * (1.0f - s);
    const float q = v * (1.0f - f * s);
    const float t = v * (1.0f - (1.0f - f) * s);
    switch (static_cast<int>(i) % 6)
    {
        case 0: outR = v; outG = t; outB = p; break;
        case 1: outR = q; outG = v; outB = p; break;
        case 2: outR = p; outG = v; outB = t; break;
        case 3: outR = p; outG = q; outB = v; break;
        case 4: outR = t; outG = p; outB = v; break;
        default: outR = v; outG = p; outB = q; break;
    }
}

inline const juce::PixelARGB& sampleClamped(const juce::Image::BitmapData& bd, int x, int y, int w, int h) noexcept
{
    const int cx = juce::jlimit(0, w - 1, x);
    const int cy = juce::jlimit(0, h - 1, y);
    return reinterpret_cast<const juce::PixelARGB*>(bd.getLinePointer(cy))[cx];
}

void drawNeonHexagonBadge(juce::Graphics& g, juce::Point<float> centre, float radius, juce::Colour col)
{
    juce::Path hex;
    for (int i = 0; i < 6; ++i)
    {
        const float a = static_cast<float>(i) * (kTwoPi / 6.0f) - kPi * 0.5f;
        const float px = centre.x + std::cos(a) * radius;
        const float py = centre.y + std::sin(a) * radius;
        if (i == 0) hex.startNewSubPath(px, py);
        else hex.lineTo(px, py);
    }
    hex.closeSubPath();
    g.setColour(col.withAlpha(0.16f));
    g.fillPath(hex);
    g.setColour(col.withAlpha(0.75f));
    g.strokePath(hex, juce::PathStrokeType(1.6f));
}

void renderGenerativeStage(juce::Image& canvas,
                           const VisualEffectStage& stage,
                           const VisualOutputFrame& frame)
{
    const int w = canvas.getWidth();
    const int h = canvas.getHeight();
    if (w <= 0 || h <= 0)
        return;

    const float intens = juce::jlimit(0.05f, 1.0f, stage.intensity);
    const float t = frame.shaderTime * std::max(0.1f, stage.speed);
    const float baseHue = std::fmod(frame.hue + stage.hueShift + t * 0.05f, 1.0f);
    const float bri = juce::jlimit(0.30f, 1.0f, 0.38f + (frame.energy + frame.beatPulse * 0.55f) * intens);
    const int fx = ((stage.presetIdx % 10) + 10) % 10;

    if (fx == 1 || fx == 8) // Acid Thermal / Liquid Wave Warp plasma
    {
        juce::Image::BitmapData bd(canvas, juce::Image::BitmapData::writeOnly);
        const float invW = 1.0f / static_cast<float>(w);
        const float invH = 1.0f / static_cast<float>(h);
        for (int y = 0; y < h; ++y)
        {
            auto* row = reinterpret_cast<juce::PixelARGB*>(bd.getLinePointer(y));
            const float ny = static_cast<float>(y) * invH;
            for (int x = 0; x < w; ++x)
            {
                const float nx = static_cast<float>(x) * invW;
                const float v1 = std::sin(nx * 6.5f + t * 1.9f);
                const float v2 = std::cos(ny * 5.2f - t * 1.4f);
                const float v3 = std::sin((nx + ny) * 4.5f + t * 2.2f);
                const float val = 0.5f + 0.166f * (v1 + v2 + v3);
                float r, gg, b;
                const float ph = (fx == 1) ? std::fmod(baseHue + val * 0.65f, 1.0f)
                                           : std::fmod(baseHue + 0.55f + val * 0.35f, 1.0f);
                hsvToRgb(ph, 0.90f, bri * (0.45f + 0.55f * val), r, gg, b);
                row[x].setARGB(255, clampByte(r * 255.0f), clampByte(gg * 255.0f), clampByte(b * 255.0f));
            }
        }
        return;
    }

    juce::Graphics g(canvas);
    g.fillAll(juce::Colour(0xFF0B0D14));

    const float cx = stage.mirror ? (static_cast<float>(w) * 0.5f - (frame.energy - 0.5f) * 14.0f)
                                    : (static_cast<float>(w) * 0.5f);
    const float cy = static_cast<float>(h) * 0.5f;
    const float minDim = static_cast<float>(std::min(w, h));

    if (fx == 0) // RGB Split Glitch standalone bars
    {
        const int bands = 10;
        for (int i = 0; i < bands; ++i)
        {
            const float fy = static_cast<float>(i) / static_cast<float>(bands);
            const float phase = t * 2.6f + static_cast<float>(i) * 1.3f;
            const float xOff = std::sin(phase) * static_cast<float>(w) * 0.18f * intens;
            const float barW = static_cast<float>(w) * (0.45f + 0.35f * std::abs(std::cos(phase * 0.7f)));
            const float barH = static_cast<float>(h) / static_cast<float>(bands) * 0.65f;
            const float by = fy * static_cast<float>(h) + 2.0f;
            g.setColour(juce::Colour::fromRGBA(255, 45, 95, 190));
            g.fillRect(cx - barW * 0.5f + xOff - 6.0f * intens, by, barW, barH);
            g.setColour(juce::Colour::fromRGBA(40, 240, 255, 190));
            g.fillRect(cx - barW * 0.5f + xOff + 6.0f * intens, by, barW, barH);
            g.setColour(juce::Colour::fromRGBA(240, 245, 255, 165));
            g.fillRect(cx - barW * 0.5f + xOff, by, barW, barH * 0.5f);
        }
    }
    else if (fx == 2) // Kaleido Mirror 8x mandala
    {
        const int spokes = 8;
        const float maxR = minDim * 0.45f * (0.65f + 0.35f * bri);
        for (int s = 0; s < spokes; ++s)
        {
            const float ang = static_cast<float>(s) * (kTwoPi / static_cast<float>(spokes)) + t * 0.85f;
            const float px = cx + std::cos(ang) * maxR;
            const float py = cy + std::sin(ang) * maxR;
            const auto col = juce::Colour::fromHSV(std::fmod(baseHue + static_cast<float>(s) * 0.12f, 1.0f), 0.90f, bri, 0.88f);
            g.setColour(col);
            g.drawLine(cx, cy, px, py, 2.2f);
            g.drawEllipse(px - 6.0f, py - 6.0f, 12.0f, 12.0f, 1.8f);
        }
    }
    else if (fx == 3) // Neon Edge Glow concentric geometric polygons
    {
        for (int r = 1; r <= 4; ++r)
        {
            const float rad = minDim * (0.14f + 0.09f * static_cast<float>(r)) * (0.85f + 0.25f * std::sin(t * 2.0f + r));
            juce::Path poly;
            for (int v = 0; v < 6; ++v)
            {
                const float a = static_cast<float>(v) * (kTwoPi / 6.0f) + t * (r % 2 == 0 ? 0.5f : -0.4f);
                const float px = cx + std::cos(a) * rad;
                const float py = cy + std::sin(a) * rad;
                if (v == 0) poly.startNewSubPath(px, py);
                else poly.lineTo(px, py);
            }
            poly.closeSubPath();
            g.setColour(juce::Colour::fromHSV(std::fmod(baseHue + 0.15f * r, 1.0f), 0.92f, 1.0f, 0.90f));
            g.strokePath(poly, juce::PathStrokeType(2.2f));
        }
    }
    else if (fx == 4) // Cyber Halftone dot matrix
    {
        const int cols = 12, rows = 7;
        const float cw = static_cast<float>(w) / static_cast<float>(cols);
        const float ch = static_cast<float>(h) / static_cast<float>(rows);
        for (int r = 0; r < rows; ++r)
        {
            for (int c = 0; c < cols; ++c)
            {
                const float wave = 0.5f + 0.5f * std::sin(t * 3.0f + static_cast<float>(c) * 0.6f + static_cast<float>(r) * 0.8f);
                const float dotR = std::min(cw, ch) * 0.42f * (0.25f + 0.75f * wave * intens);
                g.setColour(juce::Colour::fromHSV(std::fmod(baseHue + wave * 0.22f, 1.0f), 0.86f, bri, 0.92f));
                g.fillEllipse(static_cast<float>(c) * cw + cw * 0.5f - dotR,
                              static_cast<float>(r) * ch + ch * 0.5f - dotR,
                              dotR * 2.0f, dotR * 2.0f);
            }
        }
    }
    else if (fx == 5) // VHS CRT Retro synthwave grid
    {
        const float horizonY = static_cast<float>(h) * 0.42f;
        const auto sunCol = juce::Colour::fromHSV(std::fmod(baseHue + 0.92f, 1.0f), 0.85f, bri, 0.90f);
        g.setColour(sunCol);
        g.fillEllipse(cx - minDim * 0.22f, horizonY - minDim * 0.20f, minDim * 0.44f, minDim * 0.44f);
        g.setColour(juce::Colour(0xFF0B0D14));
        g.fillRect(0.0f, horizonY, static_cast<float>(w), static_cast<float>(h) - horizonY);
        g.setColour(juce::Colour::fromHSV(std::fmod(baseHue + 0.45f, 1.0f), 0.88f, 1.0f, 0.85f));
        for (int i = -6; i <= 6; ++i)
            g.drawLine(cx + static_cast<float>(i) * 8.0f, horizonY, cx + static_cast<float>(i) * 34.0f, static_cast<float>(h), 1.3f);
        for (int j = 0; j < 6; ++j)
        {
            const float f = std::fmod(static_cast<float>(j) / 6.0f + t * 0.4f, 1.0f);
            const float y = horizonY + (static_cast<float>(h) - horizonY) * (f * f);
            g.drawLine(0.0f, y, static_cast<float>(w), y, 1.2f);
        }
    }
    else if (fx == 6) // Mirror Tunnel Echo
    {
        for (int i = 0; i < 6; ++i)
        {
            const float frac = std::fmod(static_cast<float>(i) / 6.0f + t * 0.28f, 1.0f);
            const float rw = static_cast<float>(w) * frac;
            const float rh = static_cast<float>(h) * frac;
            g.setColour(juce::Colour::fromHSV(std::fmod(baseHue + frac * 0.35f, 1.0f), 0.85f, bri, 0.85f));
            g.drawRoundedRectangle(cx - rw * 0.5f, cy - rh * 0.5f, rw, rh, 5.0f, 1.8f);
        }
    }
    else if (fx == 7) // Solarize Pop Art
    {
        const float cw = static_cast<float>(w) * 0.5f;
        const float ch = static_cast<float>(h) * 0.5f;
        for (int q = 0; q < 4; ++q)
        {
            const float qx = (q % 2) * cw;
            const float qy = (q / 2) * ch;
            g.setColour(juce::Colour::fromHSV(std::fmod(baseHue + static_cast<float>(q) * 0.25f, 1.0f), 0.90f, bri * 0.85f, 0.90f));
            g.fillRect(qx + 2.0f, qy + 2.0f, cw - 4.0f, ch - 4.0f);
            g.setColour(juce::Colour::fromHSV(std::fmod(baseHue + static_cast<float>(q) * 0.25f + 0.5f, 1.0f), 0.95f, 1.0f, 0.90f));
            const float rad = std::min(cw, ch) * (0.28f + 0.12f * std::sin(t * 2.5f + q));
            g.fillEllipse(qx + cw * 0.5f - rad, qy + ch * 0.5f - rad, rad * 2.0f, rad * 2.0f);
        }
    }
    else // 9: Neon Pulse Overlay standalone
    {
        for (int ring = 1; ring <= 4; ++ring)
        {
            const float rad = (static_cast<float>(ring) * 0.22f + std::fmod(t * 0.35f, 0.22f)) * minDim * 0.5f;
            const auto col = juce::Colour::fromHSV(std::fmod(baseHue + static_cast<float>(ring) * 0.08f, 1.0f), 0.88f, bri, 0.88f);
            g.setColour(col);
            g.drawEllipse(cx - rad, cy - rad, rad * 2.0f, rad * 2.0f, 2.2f);
        }
    }
}

void applyEffectStage(juce::Image& workImg,
                      const VisualEffectStage& stage,
                      const VisualOutputFrame& frame)
{
    if (stage.bypassed || stage.intensity <= 0.005f || !workImg.isValid())
        return;

    const int w = workImg.getWidth();
    const int h = workImg.getHeight();
    if (w <= 2 || h <= 2)
        return;

    const int fx = ((stage.presetIdx % 10) + 10) % 10;
    const float intens = juce::jlimit(0.0f, 1.0f, stage.intensity);
    const float t = frame.shaderTime * std::max(0.1f, stage.speed);
    const float beatBoost = std::max(frame.beatPulse, stage.triggerPulse);
    const float pulse = juce::jlimit(0.0f, 1.5f, frame.energy * 0.85f + beatBoost * 0.85f);

    if (stage.isPulseNode)
    {
        const float amt = juce::jlimit(0.0f, 1.0f, stage.triggerPulse * intens);
        if (amt <= 0.008f)
            return;

        const int mode = ((stage.presetIdx % 4) + 4) % 4;
        if (mode == 0) // Zoom Punch
        {
            juce::Image srcCopy = workImg.createCopy();
            juce::Graphics g(workImg);
            const float cx = static_cast<float>(w) * 0.5f;
            const float cy = static_cast<float>(h) * 0.5f;
            const float sc = 1.0f + 0.28f * amt;
            g.drawImageTransformed(srcCopy,
                                   juce::AffineTransform::translation(-cx, -cy).scaled(sc, sc).translated(cx, cy),
                                   false);
            g.setColour(juce::Colour(0xFFFF7A18).withAlpha(0.35f * amt));
            g.drawRect(0, 0, w, h, 3);
        }
        else if (mode == 1) // Flash Bianco
        {
            juce::Graphics g(workImg);
            g.setColour(juce::Colours::white.withAlpha(0.78f * amt));
            g.fillAll();
        }
        else if (mode == 2) // Invert Strobe
        {
            juce::Image::BitmapData bd(workImg, juce::Image::BitmapData::readWrite);
            for (int y = 0; y < h; ++y)
            {
                auto* row = reinterpret_cast<juce::PixelARGB*>(bd.getLinePointer(y));
                for (int x = 0; x < w; ++x)
                {
                    const float r = juce::jmap(amt, static_cast<float>(row[x].getRed()), 255.0f - static_cast<float>(row[x].getRed()));
                    const float gg = juce::jmap(amt, static_cast<float>(row[x].getGreen()), 255.0f - static_cast<float>(row[x].getGreen()));
                    const float b = juce::jmap(amt, static_cast<float>(row[x].getBlue()), 255.0f - static_cast<float>(row[x].getBlue()));
                    row[x].setARGB(255, clampByte(r), clampByte(gg), clampByte(b));
                }
            }
        }
        else // 3: Hue Shockwave
        {
            juce::Image::BitmapData bd(workImg, juce::Image::BitmapData::readWrite);
            const float hShift = 0.45f * amt;
            for (int y = 0; y < h; ++y)
            {
                auto* row = reinterpret_cast<juce::PixelARGB*>(bd.getLinePointer(y));
                for (int x = 0; x < w; ++x)
                {
                    juce::Colour col(row[x].getRed(), row[x].getGreen(), row[x].getBlue());
                    col = col.withRotatedHue(hShift);
                    row[x].setARGB(255, col.getRed(), col.getGreen(), col.getBlue());
                }
            }
            juce::Graphics g(workImg);
            const float rad = (1.0f - stage.triggerPulse) * static_cast<float>(std::min(w, h)) * 0.58f;
            g.setColour(juce::Colour(0xFFFF7A18).withAlpha(0.85f * amt));
            g.drawEllipse(static_cast<float>(w) * 0.5f - rad, static_cast<float>(h) * 0.5f - rad, rad * 2.0f, rad * 2.0f, 3.0f);
        }
        return;
    }

    if (fx == 6) // Mirror Tunnel Echo (vector + image feedback echo)
    {
        juce::Image srcCopy = workImg.createCopy();
        juce::Graphics g(workImg);
        const float cx = static_cast<float>(w) * 0.5f;
        const float cy = static_cast<float>(h) * 0.5f;
        const float baseHue = std::fmod(frame.hue + stage.hueShift + t * 0.08f, 1.0f);

        const float scales[3] = { 0.82f, 0.64f, 0.46f };
        for (int i = 0; i < 3; ++i)
        {
            const float sc = scales[i] + 0.05f * std::sin(t * 2.6f - static_cast<float>(i)) * (0.4f + pulse);
            const float rot = (stage.mirror ? -1.0f : 1.0f) * 0.14f * static_cast<float>(i + 1) * std::sin(t * 1.1f) * intens;
            const auto tr = juce::AffineTransform::translation(-cx, -cy)
                                .scaled(sc, sc)
                                .rotated(rot)
                                .translated(cx, cy);
            g.setOpacity(0.55f * intens);
            g.drawImageTransformed(srcCopy, tr, false);

            const float rw = static_cast<float>(w) * sc;
            const float rh = static_cast<float>(h) * sc;
            g.setOpacity(1.0f);
            g.setColour(juce::Colour::fromHSV(std::fmod(baseHue + 0.18f * i, 1.0f), 0.90f, 1.0f, 0.70f * intens));
            g.drawRoundedRectangle(cx - rw * 0.5f, cy - rh * 0.5f, rw, rh, 4.0f, 1.5f);
        }
        return;
    }

    if (fx == 9) // Neon Pulse Overlay (additive rings over live video)
    {
        juce::Graphics g(workImg);
        const float cx = stage.mirror ? (static_cast<float>(w) * 0.5f - (frame.energy - 0.5f) * 14.0f)
                                        : (static_cast<float>(w) * 0.5f);
        const float cy = static_cast<float>(h) * 0.5f;
        const float minDim = static_cast<float>(std::min(w, h));
        const float hue = std::fmod(frame.hue + stage.hueShift + t * 0.06f, 1.0f);
        const float bri = juce::jlimit(0.45f, 1.0f, 0.55f + pulse * 0.45f);
        for (int ring = 1; ring <= 4; ++ring)
        {
            const float rad = (static_cast<float>(ring) * 0.21f + std::fmod(t * 0.35f, 0.21f)) * minDim * 0.5f;
            const auto col = juce::Colour::fromHSV(std::fmod(hue + static_cast<float>(ring) * 0.09f, 1.0f),
                                                   0.92f, bri, (0.45f + 0.45f * intens));
            g.setColour(col);
            g.drawEllipse(cx - rad, cy - rad, rad * 2.0f, rad * 2.0f, 2.2f);
        }
        return;
    }

    if (fx == 4) // Cyber Halftone / LED Dot Matrix
    {
        juce::Image srcCopy = workImg.createCopy();
        const juce::Image::BitmapData srcBd(srcCopy, juce::Image::BitmapData::readOnly);
        juce::Graphics g(workImg);
        g.fillAll(juce::Colour(0xFF07090F));

        const int cell = juce::jlimit(4, 14, juce::roundToInt(5.0f + intens * 7.0f + pulse * 2.0f));
        const float hueShift = stage.hueShift + t * 0.04f;
        for (int cyPix = 0; cyPix < h; cyPix += cell)
        {
            const int sy = std::min(h - 1, cyPix + cell / 2);
            const auto* row = reinterpret_cast<const juce::PixelARGB*>(srcBd.getLinePointer(sy));
            for (int cxPix = 0; cxPix < w; cxPix += cell)
            {
                const int sx = std::min(w - 1, cxPix + cell / 2);
                const auto& px = row[sx];
                const float r = px.getRed() / 255.0f;
                const float gg = px.getGreen() / 255.0f;
                const float b = px.getBlue() / 255.0f;
                const float lum = 0.299f * r + 0.587f * gg + 0.114f * b;

                juce::Colour col(px.getRed(), px.getGreen(), px.getBlue());
                if (std::abs(stage.hueShift) > 0.01f)
                    col = juce::Colour::fromHSV(std::fmod(col.getHue() + hueShift, 1.0f),
                                                std::max(0.55f, col.getSaturation()), std::max(0.35f, lum), 1.0f);
                g.setColour(col);
                const float dotDia = static_cast<float>(cell) * juce::jlimit(0.20f, 1.05f, 0.25f + lum * 0.90f);
                const float off = (static_cast<float>(cell) - dotDia) * 0.5f;
                g.fillEllipse(static_cast<float>(cxPix) + off, static_cast<float>(cyPix) + off, dotDia, dotDia);
            }
        }
        return;
    }

    // Pixel-shader loop (effects 0, 1, 2, 3, 5, 7, 8)
    juce::Image srcCopy = workImg.createCopy();
    const juce::Image::BitmapData srcBd(srcCopy, juce::Image::BitmapData::readOnly);
    juce::Image::BitmapData dstBd(workImg, juce::Image::BitmapData::writeOnly);

    const float fw = static_cast<float>(w);
    const float fh = static_cast<float>(h);
    const float cx = fw * 0.5f;
    const float cy = fh * 0.5f;

    if (fx == 0) // RGB Split Glitch
    {
        const int shift = std::max(2, juce::roundToInt(fw * intens * (0.045f + pulse * 0.055f)));
        const int glitchBandY = static_cast<int>(std::fmod(t * 95.0f, fh));
        const int glitchBandH = std::max(4, h / 14);
        for (int y = 0; y < h; ++y)
        {
            const auto* sRow = reinterpret_cast<const juce::PixelARGB*>(srcBd.getLinePointer(y));
            auto* dRow = reinterpret_cast<juce::PixelARGB*>(dstBd.getLinePointer(y));
            const bool inBand = (std::abs(y - glitchBandY) < glitchBandH)
                             || (((y / 11 + static_cast<int>(t * 12.0f)) % 17) == 0 && (pulse > 0.15f || intens > 0.5f));
            const int tearOff = inBand ? juce::roundToInt(std::sin(static_cast<float>(y) * 0.4f + t * 25.0f) * fw * 0.09f * intens) : 0;
            const float scanMul = (y % 3 == 0) ? (1.0f - 0.18f * intens) : 1.0f;

            for (int x = 0; x < w; ++x)
            {
                const int bx = juce::jlimit(0, w - 1, x + tearOff);
                const int rx = juce::jlimit(0, w - 1, bx - shift);
                const int blx = juce::jlimit(0, w - 1, bx + shift);
                const auto& pr = sRow[rx];
                const auto& pg = sRow[bx];
                const auto& pb = sRow[blx];
                dRow[x].setARGB(255,
                                clampByte(static_cast<float>(pr.getRed()) * scanMul),
                                clampByte(static_cast<float>(pg.getGreen()) * scanMul),
                                clampByte(static_cast<float>(pb.getBlue()) * scanMul));
            }
        }
    }
    else if (fx == 1) // Acid Thermal false color
    {
        const float hueBase = stage.hueShift + t * 0.12f + frame.beatPulse * 0.10f;
        for (int y = 0; y < h; ++y)
        {
            const auto* sRow = reinterpret_cast<const juce::PixelARGB*>(srcBd.getLinePointer(y));
            auto* dRow = reinterpret_cast<juce::PixelARGB*>(dstBd.getLinePointer(y));
            for (int x = 0; x < w; ++x)
            {
                const auto& p = sRow[x];
                const float lum = (0.299f * p.getRed() + 0.587f * p.getGreen() + 0.114f * p.getBlue()) / 255.0f;
                const float hVal = std::fmod(hueBase + (1.0f - lum) * 0.78f, 1.0f);
                float tr, tg, tb;
                hsvToRgb(hVal, 0.95f, juce::jlimit(0.18f, 1.0f, 0.20f + lum * 0.95f), tr, tg, tb);
                const float r = juce::jmap(intens, p.getRed() / 255.0f, tr);
                const float g = juce::jmap(intens, p.getGreen() / 255.0f, tg);
                const float b = juce::jmap(intens, p.getBlue() / 255.0f, tb);
                dRow[x].setARGB(255, clampByte(r * 255.0f), clampByte(g * 255.0f), clampByte(b * 255.0f));
            }
        }
    }
    else if (fx == 2) // Kaleido Mirror 8x
    {
        const float wedges = stage.mirror ? 6.0f : 8.0f;
        const float sector = kTwoPi / wedges;
        const float rot = t * 0.45f * intens + stage.hueShift * kTwoPi;
        const float maxR = std::max(1.0f, std::min(cx, cy));
        for (int y = 0; y < h; ++y)
        {
            auto* dRow = reinterpret_cast<juce::PixelARGB*>(dstBd.getLinePointer(y));
            const float dy = static_cast<float>(y) - cy;
            for (int x = 0; x < w; ++x)
            {
                const float dx = static_cast<float>(x) - cx;
                const float rad = std::min(maxR, std::sqrt(dx * dx + dy * dy));
                float ang = std::atan2(dy, dx) + rot;
                ang = std::fmod(std::fmod(ang, sector) + sector, sector);
                if (ang > sector * 0.5f)
                    ang = sector - ang;
                const int sx = juce::roundToInt(cx + std::cos(ang) * rad);
                const int sy = juce::roundToInt(cy + std::sin(ang) * rad);
                const auto& kp = sampleClamped(srcBd, sx, sy, w, h);
                const auto& op = sampleClamped(srcBd, x, y, w, h);
                const float r = juce::jmap(intens, static_cast<float>(op.getRed()), static_cast<float>(kp.getRed()));
                const float g = juce::jmap(intens, static_cast<float>(op.getGreen()), static_cast<float>(kp.getGreen()));
                const float b = juce::jmap(intens, static_cast<float>(op.getBlue()), static_cast<float>(kp.getBlue()));
                dRow[x].setARGB(255, clampByte(r), clampByte(g), clampByte(b));
            }
        }
    }
    else if (fx == 3) // Neon Edge Glow (Sobel)
    {
        const float hueBase = stage.hueShift + t * 0.08f + frame.hue * 0.35f;
        const float bgKeep = 1.0f - intens * 0.82f;
        const float edgeGain = 1.4f + intens * 2.2f + pulse * 1.4f;
        for (int y = 0; y < h; ++y)
        {
            auto* dRow = reinterpret_cast<juce::PixelARGB*>(dstBd.getLinePointer(y));
            for (int x = 0; x < w; ++x)
            {
                auto lumAt = [&](int px, int py) noexcept -> float
                {
                    const auto& c = sampleClamped(srcBd, px, py, w, h);
                    return (0.299f * c.getRed() + 0.587f * c.getGreen() + 0.114f * c.getBlue()) / 255.0f;
                };
                const float tl = lumAt(x - 1, y - 1), tc = lumAt(x, y - 1), tr = lumAt(x + 1, y - 1);
                const float ml = lumAt(x - 1, y),                             mr = lumAt(x + 1, y);
                const float bl = lumAt(x - 1, y + 1), bc = lumAt(x, y + 1), br = lumAt(x + 1, y + 1);
                const float gx = -tl - 2.0f * ml - bl + tr + 2.0f * mr + br;
                const float gy = -tl - 2.0f * tc - tr + bl + 2.0f * bc + br;
                const float mag = juce::jlimit(0.0f, 1.0f, (std::abs(gx) + std::abs(gy)) * edgeGain);

                float er, eg, eb;
                const float hVal = std::fmod(hueBase + (static_cast<float>(x) / fw) * 0.32f, 1.0f);
                hsvToRgb(hVal, 0.95f, mag, er, eg, eb);
                const auto& orig = sampleClamped(srcBd, x, y, w, h);
                const float r = std::min(255.0f, orig.getRed() * bgKeep + er * 255.0f);
                const float g = std::min(255.0f, orig.getGreen() * bgKeep + eg * 255.0f);
                const float b = std::min(255.0f, orig.getBlue() * bgKeep + eb * 255.0f);
                dRow[x].setARGB(255, clampByte(r), clampByte(g), clampByte(b));
            }
        }
    }
    else if (fx == 5) // VHS CRT Retro
    {
        const float rollY = std::fmod(t * 0.32f, 1.0f);
        for (int y = 0; y < h; ++y)
        {
            const auto* sRow = reinterpret_cast<const juce::PixelARGB*>(srcBd.getLinePointer(y));
            auto* dRow = reinterpret_cast<juce::PixelARGB*>(dstBd.getLinePointer(y));
            const float ny = static_cast<float>(y) / fh;
            const float wobble = std::sin(ny * 18.0f + t * 5.0f) * fw * 0.018f * intens;
            const bool trackingBar = std::abs(ny - rollY) < 0.06f;
            const float trackOff = trackingBar ? (std::sin(t * 40.0f + ny * 90.0f) * fw * 0.055f * intens) : 0.0f;
            const float scan = (y % 2 == 0) ? (1.0f - 0.34f * intens) : 1.04f;
            for (int x = 0; x < w; ++x)
            {
                const int sx = juce::jlimit(0, w - 1, juce::roundToInt(static_cast<float>(x) + wobble + trackOff));
                const int sxR = juce::jlimit(0, w - 1, sx - 2);
                const float nx = (static_cast<float>(x) - cx) / cx;
                const float nvy = (static_cast<float>(y) - cy) / cy;
                const float vig = juce::jlimit(0.45f, 1.0f, 1.08f - 0.35f * (nx * nx + nvy * nvy) * intens);
                const float noise = trackingBar ? (24.0f * intens * std::abs(std::sin(static_cast<float>(x) * 1.7f + t * 19.0f))) : 0.0f;
                const float r = sRow[sxR].getRed() * scan * vig + noise;
                const float g = sRow[sx].getGreen() * scan * vig * (1.0f + 0.08f * intens) + noise;
                const float b = sRow[sx].getBlue() * scan * vig * (1.0f + 0.14f * intens) + noise;
                dRow[x].setARGB(255, clampByte(r), clampByte(g), clampByte(b));
            }
        }
    }
    else if (fx == 7) // Solarize Pop Art
    {
        const float thresh = 0.48f + 0.14f * std::sin(t * 1.8f);
        const float hueBase = stage.hueShift + t * 0.07f;
        for (int y = 0; y < h; ++y)
        {
            const auto* sRow = reinterpret_cast<const juce::PixelARGB*>(srcBd.getLinePointer(y));
            auto* dRow = reinterpret_cast<juce::PixelARGB*>(dstBd.getLinePointer(y));
            for (int x = 0; x < w; ++x)
            {
                const auto& p = sRow[x];
                auto sol = [&](float ch) noexcept -> float
                {
                    const float f = ch / 255.0f;
                    const float folded = (f > thresh) ? (1.0f - (f - thresh) / std::max(0.1f, 1.0f - thresh)) : (f / std::max(0.1f, thresh));
                    const float q = std::floor(folded * 4.0f) / 3.0f;
                    return juce::jlimit(0.0f, 1.0f, q);
                };
                const float sr = sol(p.getRed());
                const float sg = sol(p.getGreen());
                const float sb = sol(p.getBlue());
                juce::Colour popCol = juce::Colour::fromFloatRGBA(sr, sg, sb, 1.0f);
                popCol = juce::Colour::fromHSV(std::fmod(popCol.getHue() + hueBase, 1.0f),
                                               std::max(0.65f, popCol.getSaturation()),
                                               popCol.getBrightness(), 1.0f);
                const float r = juce::jmap(intens, static_cast<float>(p.getRed()), static_cast<float>(popCol.getRed()));
                const float g = juce::jmap(intens, static_cast<float>(p.getGreen()), static_cast<float>(popCol.getGreen()));
                const float b = juce::jmap(intens, static_cast<float>(p.getBlue()), static_cast<float>(popCol.getBlue()));
                dRow[x].setARGB(255, clampByte(r), clampByte(g), clampByte(b));
            }
        }
    }
    else // 8: Liquid Wave Warp
    {
        const float ampX = fw * 0.055f * (0.35f + intens) * (1.0f + pulse * 0.5f);
        const float ampY = fh * 0.055f * (0.35f + intens) * (1.0f + pulse * 0.5f);
        for (int y = 0; y < h; ++y)
        {
            auto* dRow = reinterpret_cast<juce::PixelARGB*>(dstBd.getLinePointer(y));
            const float ny = static_cast<float>(y) / fh;
            for (int x = 0; x < w; ++x)
            {
                const float nx = static_cast<float>(x) / fw;
                const int sx = juce::roundToInt(static_cast<float>(x) + std::sin(ny * 10.0f + t * 3.1f) * ampX);
                const int sy = juce::roundToInt(static_cast<float>(y) + std::cos(nx * 10.0f + t * 2.4f) * ampY);
                const auto& wp = sampleClamped(srcBd, sx, sy, w, h);
                const float waveTint = 0.5f + 0.5f * std::sin((nx + ny) * 8.0f + t * 2.5f);
                float ir, ig, ib;
                hsvToRgb(std::fmod(stage.hueShift + t * 0.08f + waveTint * 0.35f, 1.0f), 0.75f, 1.0f, ir, ig, ib);
                const float tintAmt = 0.25f * intens;
                dRow[x].setARGB(255,
                                clampByte(juce::jmap(tintAmt, static_cast<float>(wp.getRed()), ir * 255.0f)),
                                clampByte(juce::jmap(tintAmt, static_cast<float>(wp.getGreen()), ig * 255.0f)),
                                clampByte(juce::jmap(tintAmt, static_cast<float>(wp.getBlue()), ib * 255.0f)));
            }
        }
    }
}

void renderProprietaryGenerator(juce::Image& canvas,
                                 const VisualPipelineSpec& spec,
                                 const VisualOutputFrame& frame)
{
    const int w = canvas.getWidth();
    const int h = canvas.getHeight();
    if (w <= 0 || h <= 0)
        return;

    const float speed = juce::jlimit(0.1f, 3.0f, spec.generatorSpeed);
    const float energy = juce::jlimit(0.05f, 1.0f, spec.generatorEnergy * (0.45f + frame.energy * 0.75f + spec.generatorPulse * 0.4f));
    const float t = frame.shaderTime * speed;
    const float hueBase = std::fmod(std::max(0.0f, spec.generatorHue + frame.hue * 0.25f), 1.0f);
    const int style = ((spec.generatorStyle % 6) + 6) % 6;

    juce::Graphics g(canvas);
    g.fillAll(juce::Colour(0xFF070B12));

    const float fw = static_cast<float>(w);
    const float fh = static_cast<float>(h);
    const float cx = fw * 0.5f;
    const float cy = fh * 0.5f;

    if (style == 0) // Aurora Ondosa
    {
        for (int band = 0; band < 5; ++band)
        {
            const float bf = static_cast<float>(band);
            const auto col = juce::Colour::fromHSV(std::fmod(hueBase + bf * 0.08f, 1.0f), 0.85f, 0.92f, 0.32f + energy * 0.35f);
            juce::Path p;
            const int segs = 28;
            for (int i = 0; i <= segs; ++i)
            {
                const float u = static_cast<float>(i) / static_cast<float>(segs);
                const float px = u * fw;
                const float py = cy + std::sin(u * 5.5f + t * (1.2f + bf * 0.25f) + bf * 0.9f) * fh * (0.14f + energy * 0.22f)
                                    + (bf - 2.0f) * fh * 0.06f;
                if (i == 0) p.startNewSubPath(px, py);
                else p.lineTo(px, py);
            }
            g.setColour(col);
            g.strokePath(p, juce::PathStrokeType(3.5f + energy * 6.0f));
        }
    }
    else if (style == 1) // Particelle Vento
    {
        const int count = 26;
        for (int i = 0; i < count; ++i)
        {
            const float fi = static_cast<float>(i);
            const float u = std::fmod(fi * 0.173f + t * (0.28f + (i % 4) * 0.10f), 1.0f);
            const float yBase = (0.10f + 0.80f * std::fmod(fi * 0.317f, 1.0f)) * fh;
            const float py = yBase + std::sin(u * 8.0f + fi) * fh * 0.06f * energy;
            const float px = u * fw;
            const float len = 10.0f + energy * 24.0f;
            const auto col = juce::Colour::fromHSV(std::fmod(hueBase + fi * 0.03f, 1.0f), 0.78f, 0.95f, 0.45f + 0.45f * std::sin(u * kPi));
            g.setColour(col);
            g.drawLine(px - len, py, px, py, 1.8f + energy * 1.4f);
            g.fillEllipse(px - 2.0f, py - 2.0f, 4.0f, 4.0f);
        }
    }
    else if (style == 2) // Anelli Spettrali
    {
        const float maxR = std::min(fw, fh) * 0.48f;
        for (int r = 1; r <= 6; ++r)
        {
            const float rf = static_cast<float>(r) / 6.0f;
            const float pulseMod = 1.0f + std::sin(t * 2.4f - rf * 4.5f) * 0.14f * energy + frame.beatPulse * 0.18f;
            const float rad = maxR * rf * pulseMod;
            const auto col = juce::Colour::fromHSV(std::fmod(hueBase + rf * 0.25f, 1.0f), 0.88f, 0.95f, 0.75f);
            g.setColour(col);
            g.drawEllipse(cx - rad, cy - rad, rad * 2.0f, rad * 2.0f, 2.0f + energy * 2.2f);
        }
    }
    else if (style == 3) // Griglia Neon
    {
        const float horizonY = fh * 0.36f;
        const auto gridCol = juce::Colour::fromHSV(hueBase, 0.90f, 0.96f, 0.80f);
        g.setColour(gridCol.withAlpha(0.35f));
        g.drawLine(0.0f, horizonY, fw, horizonY, 1.5f);
        for (int i = -5; i <= 5; ++i)
        {
            const float xTop = cx + static_cast<float>(i) * fw * 0.06f;
            const float xBot = cx + static_cast<float>(i) * fw * 0.18f;
            g.setColour(gridCol.withAlpha(0.55f));
            g.drawLine(xTop, horizonY, xBot, fh, 1.2f);
        }
        const float scroll = std::fmod(t * 0.9f, 1.0f);
        for (int row = 0; row < 7; ++row)
        {
            const float u = std::fmod((static_cast<float>(row) / 7.0f) + scroll / 7.0f, 1.0f);
            const float y = horizonY + (u * u) * (fh - horizonY);
            g.setColour(gridCol.withAlpha(0.25f + u * 0.65f));
            g.drawLine(0.0f, y, fw, y, 1.0f + u * 1.4f);
        }
        const float sunR = std::min(fw, fh) * (0.16f + energy * 0.05f);
        g.setColour(juce::Colour::fromHSV(std::fmod(hueBase + 0.14f, 1.0f), 0.85f, 1.0f, 0.85f));
        g.fillEllipse(cx - sunR, horizonY - sunR * 0.85f, sunR * 2.0f, sunR * 2.0f);
    }
    else if (style == 4) // Onde Lissajous
    {
        juce::Path p;
        const int steps = 120;
        const float ax = 2.0f + std::floor(std::fmod(t * 0.25f, 3.0f));
        const float by = 3.0f;
        const float rx = fw * (0.34f + energy * 0.10f);
        const float ry = fh * (0.34f + energy * 0.10f);
        for (int i = 0; i <= steps; ++i)
        {
            const float u = static_cast<float>(i) / static_cast<float>(steps) * kTwoPi;
            const float px = cx + std::sin(ax * u + t * 1.3f) * rx;
            const float py = cy + std::sin(by * u) * ry;
            if (i == 0) p.startNewSubPath(px, py);
            else p.lineTo(px, py);
        }
        g.setColour(juce::Colour::fromHSV(hueBase, 0.88f, 0.98f, 0.88f));
        g.strokePath(p, juce::PathStrokeType(2.2f + energy * 2.0f));
    }
    else // Nebulosa Fluida
    {
        for (int orb = 0; orb < 5; ++orb)
        {
            const float fo = static_cast<float>(orb);
            const float ox = cx + std::sin(t * 0.7f + fo * 1.4f) * fw * 0.26f;
            const float oy = cy + std::cos(t * 0.55f + fo * 1.9f) * fh * 0.24f;
            const float rad = std::min(fw, fh) * (0.20f + 0.14f * energy);
            const auto col = juce::Colour::fromHSV(std::fmod(hueBase + fo * 0.13f, 1.0f), 0.82f, 0.95f, 0.42f);
            juce::ColourGradient grad(col, ox, oy, col.withAlpha(0.0f), ox + rad, oy + rad, true);
            g.setGradientFill(grad);
            g.fillEllipse(ox - rad, oy - rad, rad * 2.0f, rad * 2.0f);
        }
    }
}

void applyPaletteGrading(juce::Image& img, const VisualPipelineSpec& spec)
{
    if (!spec.hasPaletteTint || !img.isValid())
        return;
    const int w = img.getWidth();
    const int h = img.getHeight();
    if (w <= 0 || h <= 0)
        return;

    juce::Image::BitmapData bd(img, juce::Image::BitmapData::readWrite);
    const float sat = juce::jlimit(0.0f, 1.5f, spec.paletteSat);
    const float bri = juce::jlimit(0.2f, 1.5f, spec.paletteBright);
    const float pR = spec.palettePrimary.getFloatRed();
    const float pG = spec.palettePrimary.getFloatGreen();
    const float pB = spec.palettePrimary.getFloatBlue();
    const float sR = spec.paletteSecondary.getFloatRed();
    const float sG = spec.paletteSecondary.getFloatGreen();
    const float sB = spec.paletteSecondary.getFloatBlue();

    for (int y = 0; y < h; ++y)
    {
        auto* row = reinterpret_cast<juce::PixelARGB*>(bd.getLinePointer(y));
        for (int x = 0; x < w; ++x)
        {
            const float r = static_cast<float>(row[x].getRed()) / 255.0f;
            const float g = static_cast<float>(row[x].getGreen()) / 255.0f;
            const float b = static_cast<float>(row[x].getBlue()) / 255.0f;
            const float lum = juce::jlimit(0.0f, 1.0f, 0.299f * r + 0.587f * g + 0.114f * b);
            const float tR = juce::jmap(lum, pR, sR);
            const float tG = juce::jmap(lum, pG, sG);
            const float tB = juce::jmap(lum, pB, sB);
            const float mixAmt = 0.58f * std::min(1.0f, sat);
            const float outR = juce::jlimit(0.0f, 1.0f, juce::jmap(mixAmt, lum * (1.0f - sat) + r * sat, tR) * bri);
            const float outG = juce::jlimit(0.0f, 1.0f, juce::jmap(mixAmt, lum * (1.0f - sat) + g * sat, tG) * bri);
            const float outB = juce::jlimit(0.0f, 1.0f, juce::jmap(mixAmt, lum * (1.0f - sat) + b * sat, tB) * bri);
            row[x].setARGB(255, clampByte(outR * 255.0f), clampByte(outG * 255.0f), clampByte(outB * 255.0f));
        }
    }
}

void blendImagesInPlace(juce::Image& dstA, const juce::Image& srcB, float crossfade, float opacity, int blendMode)
{
    if (!dstA.isValid() || !srcB.isValid())
        return;
    const int w = dstA.getWidth();
    const int h = dstA.getHeight();
    if (w <= 0 || h <= 0 || srcB.getWidth() <= 0 || srcB.getHeight() <= 0)
        return;

    juce::Image scaledB = (srcB.getWidth() == w && srcB.getHeight() == h)
        ? srcB
        : srcB.rescaled(w, h, juce::Graphics::lowResamplingQuality);

    juce::Image::BitmapData bdA(dstA, juce::Image::BitmapData::readWrite);
    juce::Image::BitmapData bdB(scaledB, juce::Image::BitmapData::readOnly);

    const float cf = juce::jlimit(0.0f, 1.0f, crossfade);
    const float op = juce::jlimit(0.0f, 1.0f, opacity);
    const int mode = ((blendMode % 4) + 4) % 4;

    for (int y = 0; y < h; ++y)
    {
        auto* rowA = reinterpret_cast<juce::PixelARGB*>(bdA.getLinePointer(y));
        const auto* rowB = reinterpret_cast<const juce::PixelARGB*>(bdB.getLinePointer(y));
        for (int x = 0; x < w; ++x)
        {
            const float aR = static_cast<float>(rowA[x].getRed()) / 255.0f;
            const float aG = static_cast<float>(rowA[x].getGreen()) / 255.0f;
            const float aB = static_cast<float>(rowA[x].getBlue()) / 255.0f;
            const float bR = static_cast<float>(rowB[x].getRed()) / 255.0f;
            const float bG = static_cast<float>(rowB[x].getGreen()) / 255.0f;
            const float bB = static_cast<float>(rowB[x].getBlue()) / 255.0f;

            float oR = aR, oG = aG, oB = aB;
            if (mode == 0) // Mix (Crossfade)
            {
                oR = juce::jmap(cf, aR, bR);
                oG = juce::jmap(cf, aG, bG);
                oB = juce::jmap(cf, aB, bB);
            }
            else if (mode == 1) // Additivo
            {
                oR = std::min(1.0f, aR * (1.0f - cf * 0.5f) + bR * cf);
                oG = std::min(1.0f, aG * (1.0f - cf * 0.5f) + bG * cf);
                oB = std::min(1.0f, aB * (1.0f - cf * 0.5f) + bB * cf);
            }
            else if (mode == 2) // Schermo (Screen)
            {
                const float sbR = bR * cf;
                const float sbG = bG * cf;
                const float sbB = bB * cf;
                oR = 1.0f - (1.0f - aR) * (1.0f - sbR);
                oG = 1.0f - (1.0f - aG) * (1.0f - sbG);
                oB = 1.0f - (1.0f - aB) * (1.0f - sbB);
            }
            else // Differenza
            {
                oR = std::abs(aR - bR * cf);
                oG = std::abs(aG - bG * cf);
                oB = std::abs(aB - bB * cf);
            }

            rowA[x].setARGB(255, clampByte(oR * op * 255.0f), clampByte(oG * op * 255.0f), clampByte(oB * op * 255.0f));
        }
    }
}
} // namespace

juce::StringArray VisualEffectProcessor::getEffectNames()
{
    return {
        "RGB Split Glitch",
        "Acid Thermal",
        "Kaleido Mirror 8x",
        "Neon Edge Glow",
        "Cyber Halftone",
        "VHS CRT Retro",
        "Mirror Tunnel Echo",
        "Solarize Pop Art",
        "Liquid Wave Warp",
        "Neon Pulse Overlay"
    };
}

juce::StringArray VisualEffectProcessor::getPulseModeNames()
{
    return {
        "Zoom Punch",
        "Flash Bianco",
        "Invert Strobe",
        "Hue Shockwave"
    };
}

juce::StringArray VisualEffectProcessor::getGeneratorStyleNames()
{
    return {
        "Aurora Ondosa",
        "Particelle Vento",
        "Anelli Spettrali",
        "Griglia Neon",
        "Onde Lissajous",
        "Nebulosa Fluida"
    };
}

juce::StringArray VisualEffectProcessor::getPaletteNames()
{
    return {
        "Notte Nordica",
        "Tramonto Caldo",
        "Foresta Eolica",
        "Cyber Neon",
        "Ambra Palco",
        "Monocromo"
    };
}

juce::StringArray VisualEffectProcessor::getBlendModeNames()
{
    return {
        "Mix",
        "Additivo",
        "Schermo",
        "Differenza"
    };
}

std::pair<juce::Colour, juce::Colour> VisualEffectProcessor::getPaletteColours(int idx, float hueShiftNorm)
{
    static constexpr std::array<std::pair<uint32_t, uint32_t>, 6> kPalettes = {{
        { 0xFF1E3A8Au, 0xFF22D3EEu }, // Notte Nordica
        { 0xFF9A3412u, 0xFFF43F5Eu }, // Tramonto Caldo
        { 0xFF065F46u, 0xFF6EE7B7u }, // Foresta Eolica
        { 0xFF6D28D9u, 0xFF06B6D4u }, // Cyber Neon
        { 0xFF78350Fu, 0xFFFBBF24u }, // Ambra Palco
        { 0xFF334155u, 0xFFF8FAFCu }  // Monocromo
    }};
    const int safeIdx = ((idx % 6) + 6) % 6;
    auto c1 = juce::Colour(kPalettes[static_cast<size_t>(safeIdx)].first);
    auto c2 = juce::Colour(kPalettes[static_cast<size_t>(safeIdx)].second);
    if (std::abs(hueShiftNorm) > 0.005f)
    {
        c1 = c1.withRotatedHue(hueShiftNorm);
        c2 = c2.withRotatedHue(hueShiftNorm);
    }
    return { c1, c2 };
}

VisualOutputFrame VisualEffectProcessor::applyPaletteToFrame(const VisualOutputFrame& frame, const VisualPipelineSpec& spec)
{
    if (!spec.hasPaletteTint)
        return frame;

    VisualOutputFrame out = frame;
    const float blend = 0.5f + 0.5f * std::sin(frame.shaderTime * 0.9f + frame.energy * 2.2f);
    const auto tinted = spec.palettePrimary.interpolatedWith(spec.paletteSecondary, blend);
    out.r = juce::jlimit(0.0f, 1.0f, tinted.getFloatRed() * spec.paletteSat + (1.0f - spec.paletteSat) * 0.5f);
    out.g = juce::jlimit(0.0f, 1.0f, tinted.getFloatGreen() * spec.paletteSat + (1.0f - spec.paletteSat) * 0.5f);
    out.b = juce::jlimit(0.0f, 1.0f, tinted.getFloatBlue() * spec.paletteSat + (1.0f - spec.paletteSat) * 0.5f);
    out.brightness = juce::jlimit(0.05f, 1.0f, frame.brightness * spec.paletteBright);
    out.hue = tinted.getHue();
    return out;
}

juce::Image VisualEffectProcessor::renderToImage(const VisualPipelineSpec& spec,
                                                 const VisualOutputFrame& frame,
                                                 int maxWidth,
                                                 int maxHeight)
{
    const int safeMaxW = juce::jlimit(32, 640, maxWidth);
    const int safeMaxH = juce::jlimit(32, 480, maxHeight);

    int workW = safeMaxW;
    int workH = safeMaxH;
    const bool hasValidImage = spec.sourceImage.isValid() && spec.sourceImage.getWidth() > 0 && spec.sourceImage.getHeight() > 0;
    if (hasValidImage)
    {
        const float aspect = static_cast<float>(spec.sourceImage.getWidth())
                           / static_cast<float>(spec.sourceImage.getHeight());
        workW = safeMaxW;
        workH = juce::jlimit(24, safeMaxH, juce::roundToInt(static_cast<float>(workW) / std::max(0.2f, aspect)));
        if (workH > safeMaxH)
        {
            workH = safeMaxH;
            workW = juce::jlimit(24, safeMaxW, juce::roundToInt(static_cast<float>(workH) * aspect));
        }
    }

    juce::Image workImg(juce::Image::ARGB, workW, workH, false);
    if (spec.sourceBypassed)
    {
        juce::Graphics g(workImg);
        g.fillAll(juce::Colours::black);
        return workImg;
    }

    if (spec.sourceKind == VisualSourceKind::ProprietaryGenerator)
    {
        renderProprietaryGenerator(workImg, spec, frame);
        for (const auto& st : spec.stages)
            applyEffectStage(workImg, st, frame);
    }
    else if (hasValidImage)
    {
        juce::Graphics g(workImg);
        g.fillAll(juce::Colours::black);
        if (spec.sourceMirror)
        {
            g.saveState();
            g.addTransform(juce::AffineTransform::scale(-1.0f, 1.0f).translated(static_cast<float>(workW), 0.0f));
            g.drawImageWithin(spec.sourceImage, 0, 0, workW, workH, juce::RectanglePlacement::centred);
            g.restoreState();
        }
        else
        {
            g.drawImageWithin(spec.sourceImage, 0, 0, workW, workH, juce::RectanglePlacement::centred);
        }

        for (const auto& st : spec.stages)
            applyEffectStage(workImg, st, frame);
    }
    else if (spec.sourceKind == VisualSourceKind::CameraFeed || spec.sourceKind == VisualSourceKind::None)
    {
        juce::Graphics g(workImg);
        g.fillAll(juce::Colour(0xFF0A0C12));
    }
    else
    {
        VisualEffectStage firstStage;
        size_t startIdx = 0;
        if (!spec.stages.empty())
        {
            for (size_t i = 0; i < spec.stages.size(); ++i)
            {
                if (!spec.stages[i].bypassed)
                {
                    firstStage = spec.stages[i];
                    startIdx = i + 1;
                    break;
                }
            }
        }
        renderGenerativeStage(workImg, firstStage, frame);
        for (size_t i = startIdx; i < spec.stages.size(); ++i)
            applyEffectStage(workImg, spec.stages[i], frame);
    }

    if (spec.hasMixer && spec.secondaryBranch != nullptr
        && (spec.secondaryBranch->hasInputConnection || spec.secondaryBranch->sourceKind != VisualSourceKind::None)
        && !spec.secondaryBranch->sourceBypassed)
    {
        const juce::Image imgB = renderToImage(*spec.secondaryBranch, frame, workW, workH);
        blendImagesInPlace(workImg, imgB, spec.mixerCrossfade, spec.mixerOpacity, spec.mixerBlendMode);
    }

    if (spec.hasPaletteTint)
        applyPaletteGrading(workImg, spec);

    return workImg;
}

void VisualEffectProcessor::renderPipeline(juce::Graphics& g,
                                           const juce::Rectangle<float>& box,
                                           const VisualPipelineSpec& spec,
                                           const VisualOutputFrame& frame,
                                           bool highQuality)
{
    juce::Graphics::ScopedSaveState sss(g);
    g.reduceClipRegion(box.toNearestInt());

    g.setColour(juce::Colour(0xFF0A0C12));
    g.fillRoundedRectangle(box, 5.0f);

    if (spec.sourceBypassed)
    {
        g.setColour(juce::Colour(0xFF9EA4B8));
        g.setFont(juce::Font(11.0f, juce::Font::bold));
        g.drawText("Visual Bypass / Blackout", box.toNearestInt(), juce::Justification::centred, true);
        return;
    }

    const bool hasBranchB = (spec.hasMixer && spec.secondaryBranch != nullptr && spec.secondaryBranch->hasInputConnection);
    if (!spec.hasInputConnection && spec.sourceKind == VisualSourceKind::None && !hasBranchB)
    {
        const float cx = box.getCentreX();
        const float cy = box.getCentreY() - 10.0f;
        drawNeonHexagonBadge(g, { cx, cy }, 14.0f, juce::Colour(0xFFD946EF));
        g.setColour(juce::Colour(0xFFE9D5FF));
        g.setFont(juce::Font(10.5f, juce::Font::bold));
        g.drawText("Nessun segnale Visual collegato",
                   juce::Rectangle<int>(static_cast<int>(box.getX() + 8), static_cast<int>(cy + 16.0f),
                                        static_cast<int>(box.getWidth() - 16), 16),
                   juce::Justification::centred, true);
        g.setColour(juce::Colour(0xFF94A3B8));
        g.setFont(juce::Font(9.5f, juce::Font::plain));
        g.drawText("Collega Camera, Clip, Generatore o Shader",
                   juce::Rectangle<int>(static_cast<int>(box.getX() + 8), static_cast<int>(cy + 31.0f),
                                        static_cast<int>(box.getWidth() - 16), 14),
                   juce::Justification::centred, true);
        return;
    }

    if (spec.sourceKind == VisualSourceKind::CameraFeed && !spec.sourceImage.isValid() && !hasBranchB)
    {
        const float cx = box.getCentreX();
        const float cy = box.getCentreY() - 8.0f;
        drawNeonHexagonBadge(g, { cx, cy }, 13.0f, juce::Colour(0xFFD946EF));
        g.setColour(juce::Colour(0xFFF5D0FE));
        g.setFont(juce::Font(10.5f, juce::Font::bold));
        g.drawText("Camera / Video In collegata",
                   juce::Rectangle<int>(static_cast<int>(box.getX() + 8), static_cast<int>(cy + 14.0f),
                                        static_cast<int>(box.getWidth() - 16), 15),
                   juce::Justification::centred, true);
        g.setColour(juce::Colour(0xFFCBD5E1));
        g.setFont(juce::Font(9.5f, juce::Font::plain));
        g.drawText("Premi [Attiva Cam] sul modulo Camera",
                   juce::Rectangle<int>(static_cast<int>(box.getX() + 8), static_cast<int>(cy + 29.0f),
                                        static_cast<int>(box.getWidth() - 16), 14),
                   juce::Justification::centred, true);
        return;
    }

    const int maxW = highQuality ? 420 : 240;
    const int maxH = highQuality ? 236 : 140;
    const juce::Image rendered = renderToImage(spec, frame, maxW, maxH);
    if (rendered.isValid())
    {
        g.setOpacity(1.0f);
        g.drawImageWithin(rendered,
                          static_cast<int>(box.getX()), static_cast<int>(box.getY()),
                          static_cast<int>(box.getWidth()), static_cast<int>(box.getHeight()),
                          juce::RectanglePlacement::centred);
    }
}

} // namespace mimo::visual
