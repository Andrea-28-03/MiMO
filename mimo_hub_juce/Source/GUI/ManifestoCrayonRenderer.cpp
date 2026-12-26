#include "ManifestoCrayonRenderer.h"
#include "MiMOLookAndFeel.h"
#include <algorithm>
#include <cmath>

namespace mimo
{

namespace
{

float smoothStepCrayon(float e0, float e1, float x) noexcept
{
    const float t = juce::jlimit(0.0f, 1.0f, (x - e0) / juce::jmax(0.0001f, e1 - e0));
    return t * t * (3.0f - 2.0f * t);
}

juce::Point<float> evalCubicCrayon(const CrayonStrokeCue& s, float t) noexcept
{
    const float u = 1.0f - t;
    const float tt = t * t;
    const float uu = u * u;
    return {
        uu * u * s.p0.x + 3.0f * uu * t * s.p1.x + 3.0f * u * tt * s.p2.x + tt * t * s.p3.x,
        uu * u * s.p0.y + 3.0f * uu * t * s.p1.y + 3.0f * u * tt * s.p2.y + tt * t * s.p3.y
    };
}

void blendPixelOverCrayon(juce::Image::BitmapData& bd, int x, int y,
                          juce::uint8 r, juce::uint8 g, juce::uint8 b, float alpha) noexcept
{
    if (alpha <= 0.01f)
        return;

    auto* px = bd.getPixelPointer(x, y);
    const int sa = juce::jlimit(0, 255, juce::roundToInt(alpha * 255.0f));
    const int inv = 255 - sa;

    const int da = px[3];
    if (da == 0)
    {
        px[0] = static_cast<juce::uint8>((b * sa) / 255);
        px[1] = static_cast<juce::uint8>((g * sa) / 255);
        px[2] = static_cast<juce::uint8>((r * sa) / 255);
        px[3] = static_cast<juce::uint8>(sa);
        return;
    }

    px[0] = static_cast<juce::uint8>(juce::jmin(255, (b * sa + px[0] * inv) / 255));
    px[1] = static_cast<juce::uint8>(juce::jmin(255, (g * sa + px[1] * inv) / 255));
    px[2] = static_cast<juce::uint8>(juce::jmin(255, (r * sa + px[2] * inv) / 255));
    px[3] = static_cast<juce::uint8>(juce::jmin(255, sa + (da * inv) / 255));
}

} // namespace

void ManifestoCrayonRenderer::ensurePaperTooth(ManifestoPosterState& st)
{
    if (st.paperToothMap.size() == 256u * 256u)
        return;

    st.paperToothMap.resize(256u * 256u);
    for (int y = 0; y < 256; ++y)
    {
        for (int x = 0; x < 256; ++x)
        {
            const float fx = static_cast<float>(x);
            const float fy = static_cast<float>(y);
            const float weave = 0.5f + 0.5f * std::sin(fx * 0.78f + std::sin(fy * 0.35f) * 0.6f)
                                            * std::cos(fy * 0.74f - std::cos(fx * 0.31f) * 0.5f);
            const float fine1 = MiMOLookAndFeel::seededFloat((x & 255) * 97 + (y & 255) * 193, 3);
            const float coarse = MiMOLookAndFeel::seededFloat(((x >> 2) & 63) * 149 + ((y >> 2) & 63) * 271, 7);
            const float h = 0.44f * fine1 + 0.32f * coarse + 0.24f * weave;
            st.paperToothMap[static_cast<size_t>(y * 256 + x)] =
                static_cast<uint8_t>(juce::jlimit(0, 255, juce::roundToInt(h * 255.0f)));
        }
    }
}

void ManifestoCrayonRenderer::ensureCrayonLayerSized(ManifestoPosterState& st, int w, int h)
{
    const int lw = juce::jmax(320, w / 2);
    const int lh = juce::jmax(200, h / 2);
    if (!st.crayonLayer.isValid() || st.crayonLayerW != lw || st.crayonLayerH != lh)
    {
        st.crayonLayer = juce::Image(juce::Image::ARGB, lw, lh, true);
        st.crayonLayerW = lw;
        st.crayonLayerH = lh;
    }
}

void ManifestoCrayonRenderer::fadeCrayonLayer(ManifestoPosterState& st, int alphaDecay)
{
    if (!st.crayonLayer.isValid() || alphaDecay <= 0)
        return;

    const int lw = st.crayonLayerW;
    const int lh = st.crayonLayerH;
    juce::Image::BitmapData bd(st.crayonLayer, juce::Image::BitmapData::readWrite);
    for (int y = 0; y < lh; ++y)
    {
        juce::uint8* row = bd.getLinePointer(y);
        for (int x = 0; x < lw; ++x)
        {
            juce::uint8* px = row + x * bd.pixelStride;
            const int a = px[3];
            if (a == 0)
                continue;
            if (a <= alphaDecay)
            {
                px[0] = px[1] = px[2] = px[3] = 0;
            }
            else
            {
                const int na = a - alphaDecay;
                px[0] = static_cast<juce::uint8>((static_cast<int>(px[0]) * na) / a);
                px[1] = static_cast<juce::uint8>((static_cast<int>(px[1]) * na) / a);
                px[2] = static_cast<juce::uint8>((static_cast<int>(px[2]) * na) / a);
                px[3] = static_cast<juce::uint8>(na);
            }
        }
    }
}

void ManifestoCrayonRenderer::rasterizeCrayonSegment(ManifestoPosterState& st, const CrayonStrokeCue& s, float tFrom, float tTo)
{
    if (!st.crayonLayer.isValid() || st.paperToothMap.empty() || tTo <= tFrom)
        return;

    const int lw = st.crayonLayerW;
    const int lh = st.crayonLayerH;
    const float invHalf = 0.5f;

    const float approxLen = (s.p0.getDistanceFrom(s.p1) + s.p1.getDistanceFrom(s.p2) + s.p2.getDistanceFrom(s.p3)) * invHalf;
    const int steps = juce::jlimit(2, 96, juce::roundToInt((tTo - tFrom) * approxLen * 0.72f));

    juce::Image::BitmapData bd(st.crayonLayer, juce::Image::BitmapData::readWrite);
    const uint8_t* tooth = st.paperToothMap.data();

    const juce::uint8 baseR = s.colour.getRed();
    const juce::uint8 baseG = s.colour.getGreen();
    const juce::uint8 baseB = s.colour.getBlue();
    const juce::uint8 hiR = static_cast<juce::uint8>(juce::jmin(255, baseR + 28));
    const juce::uint8 hiG = static_cast<juce::uint8>(juce::jmin(255, baseG + 28));
    const juce::uint8 hiB = static_cast<juce::uint8>(juce::jmin(255, baseB + 28));

    const float baseRad = juce::jmax(2.2f, s.width * 0.25f);

    for (int i = 0; i <= steps; ++i)
    {
        const float f = static_cast<float>(i) / static_cast<float>(steps);
        const float t = tFrom + (tTo - tFrom) * f;
        const auto pt = evalCubicCrayon(s, t) * invHalf;
        const auto ptNext = evalCubicCrayon(s, juce::jmin(1.0f, t + 0.01f)) * invHalf;
        juce::Point<float> tan = ptNext - pt;
        const float tLen = std::sqrt(tan.x * tan.x + tan.y * tan.y);
        if (tLen > 0.001f) tan /= tLen;
        else tan = { 1.0f, 0.0f };
        const juce::Point<float> norm(-tan.y, tan.x);

        const float taper = std::sin(juce::MathConstants<float>::pi * juce::jlimit(0.05f, 0.95f, t));
        const float edgeJit = (MiMOLookAndFeel::seededFloat(s.seed + static_cast<int>(t * 140.0f), 1) - 0.5f) * 1.4f;
        const float rad = baseRad * (0.70f + 0.38f * taper);
        const int irad = static_cast<int>(std::ceil(rad + 1.5f));

        const int cx = juce::roundToInt(pt.x + norm.x * edgeJit);
        const int cy = juce::roundToInt(pt.y + norm.y * edgeJit);

        const int x0 = juce::jmax(0, cx - irad);
        const int x1 = juce::jmin(lw - 1, cx + irad);
        const int y0 = juce::jmax(0, cy - irad);
        const int y1 = juce::jmin(lh - 1, cy + irad);

        for (int py = y0; py <= y1; ++py)
        {
            const float dy = static_cast<float>(py - cy);
            for (int px = x0; px <= x1; ++px)
            {
                const float dx = static_cast<float>(px - cx);
                float distNorm = 1.0f;
                if (s.style == CrayonStyle::StriatedChisel)
                {
                    const float along = dx * tan.x + dy * tan.y;
                    const float across = dx * norm.x + dy * norm.y;
                    distNorm = std::sqrt((along * 1.55f) * (along * 1.55f) + (across * 0.85f) * (across * 0.85f)) / rad;
                }
                else
                {
                    distNorm = std::sqrt(dx * dx + dy * dy) / rad;
                }
                if (distNorm >= 1.0f)
                    continue;

                const float grain = static_cast<float>(tooth[(py & 255) * 256 + (px & 255)]) / 255.0f;
                const float profile = 1.0f - distNorm * distNorm;
                float cov = 0.0f;
                bool useHighlight = false;

                switch (s.style)
                {
                    case CrayonStyle::DryWax:
                    {
                        const float pressure = 0.56f * taper * profile;
                        cov = smoothStepCrayon(0.42f - pressure * 0.35f, 0.72f, grain * 0.75f + profile * 0.48f);
                        break;
                    }
                    case CrayonStyle::StriatedChisel:
                    {
                        const float across = dx * norm.x + dy * norm.y;
                        const float striation = 0.5f + 0.5f * std::sin(across * 2.1f + static_cast<float>(s.seed % 17));
                        cov = smoothStepCrayon(0.35f, 0.78f, grain * 0.55f + striation * 0.35f + profile * 0.35f);
                        break;
                    }
                    case CrayonStyle::CreamyPastel:
                    {
                        const float across = dx * norm.x + dy * norm.y;
                        cov = smoothStepCrayon(0.22f, 0.58f, grain * 0.45f + profile * 0.72f);
                        useHighlight = (across > rad * 0.12f && grain > 0.58f);
                        break;
                    }
                    case CrayonStyle::FineSketch:
                    {
                        cov = smoothStepCrayon(0.34f, 0.68f, grain * 0.60f + profile * 0.62f);
                        break;
                    }
                }

                const float finalA = cov * s.baseOpacity * (0.28f + 0.72f * profile) * 0.38f;
                if (finalA > 0.015f)
                {
                    blendPixelOverCrayon(bd, px, py,
                                         useHighlight ? hiR : baseR,
                                         useHighlight ? hiG : baseG,
                                         useHighlight ? hiB : baseB,
                                         finalA);
                }
            }
        }
    }
}

void ManifestoCrayonRenderer::drawPhysicalTape(juce::Graphics& g, juce::Point<float> topCenter, int posterIdx)
{
    const float w = 94.0f;
    const float h = 25.0f;
    const float tilt = (posterIdx == 0) ? -0.055f : 0.045f;

    juce::Graphics::ScopedSaveState gs(g);
    g.addTransform(juce::AffineTransform::rotation(tilt, topCenter.x, topCenter.y));

    const juce::Rectangle<float> r(topCenter.x - w * 0.5f, topCenter.y - h * 0.46f, w, h);

    g.setColour(juce::Colours::black.withAlpha(0.18f));
    g.fillRect(r.translated(1.5f, 2.5f));

    juce::Path tape;
    tape.startNewSubPath(r.getX(), r.getY());
    tape.lineTo(r.getRight(), r.getY());
    for (int i = 1; i <= 4; ++i)
        tape.lineTo(r.getRight() + ((i % 2 == 0) ? -2.8f : 2.2f), r.getY() + h * (static_cast<float>(i) / 5.0f));
    tape.lineTo(r.getRight(), r.getBottom());
    tape.lineTo(r.getX(), r.getBottom());
    for (int i = 4; i >= 1; --i)
        tape.lineTo(r.getX() + ((i % 2 == 0) ? 2.5f : -2.2f), r.getY() + h * (static_cast<float>(i) / 5.0f));
    tape.closeSubPath();

    g.setColour(juce::Colour(0xCBF3E9C9));
    g.fillPath(tape);
    g.setColour(juce::Colour(0x45B8A878));
    g.strokePath(tape, juce::PathStrokeType(0.9f));

    g.setColour(juce::Colours::white.withAlpha(0.24f));
    g.drawLine(r.getX() + 6.0f, r.getY() + 6.0f, r.getRight() - 6.0f, r.getY() + 6.0f, 1.0f);
    g.drawLine(r.getX() + 10.0f, r.getBottom() - 7.0f, r.getRight() - 8.0f, r.getBottom() - 7.0f, 0.8f);
}

void ManifestoCrayonRenderer::drawPhysicalPushpin(juce::Graphics& g, juce::Point<float> pinPos, juce::Colour accent)
{
    juce::Path pinShadow;
    pinShadow.startNewSubPath(pinPos.x, pinPos.y + 2.0f);
    pinShadow.lineTo(pinPos.x + 12.0f, pinPos.y + 15.0f);
    g.setColour(juce::Colours::black.withAlpha(0.32f));
    g.strokePath(pinShadow, juce::PathStrokeType(3.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.fillEllipse(pinPos.x + 5.0f, pinPos.y + 8.0f, 14.0f, 12.0f);

    g.setColour(juce::Colour(0xFF94A3B8));
    g.fillEllipse(pinPos.x - 8.5f, pinPos.y - 6.5f, 17.0f, 17.0f);

    const juce::Rectangle<float> head(pinPos.x - 10.0f, pinPos.y - 11.0f, 20.0f, 20.0f);
    juce::ColourGradient dome(accent.brighter(0.45f), head.getX() + 5.0f, head.getY() + 4.0f,
                              accent.darker(0.42f), head.getRight(), head.getBottom(), true);
    g.setGradientFill(dome);
    g.fillEllipse(head);
    g.setColour(accent.darker(0.55f));
    g.drawEllipse(head, 1.0f);

    g.setColour(juce::Colours::white.withAlpha(0.82f));
    g.fillEllipse(pinPos.x - 5.2f, pinPos.y - 7.0f, 5.2f, 4.0f);
}

} // namespace mimo
