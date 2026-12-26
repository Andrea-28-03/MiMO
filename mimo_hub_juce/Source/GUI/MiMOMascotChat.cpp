#include "MiMOMascotChat.h"
#include "MiMOLookAndFeel.h"
#include <algorithm>
#include <cmath>

namespace mimo
{

namespace
{

juce::File findMascotAsset(const char* fileName)
{
    const auto exeDir = juce::File::getSpecialLocation(juce::File::currentApplicationFile).getParentDirectory();
    const auto cwd = juce::File::getCurrentWorkingDirectory();
    const auto envLocal = juce::SystemStats::getEnvironmentVariable("LOCALAPPDATA", "");
    juce::Array<juce::File> candidates;
    if (envLocal.isNotEmpty())
        candidates.add(juce::File(envLocal).getChildFile("MiMOHub/Resources/Mascot").getChildFile(fileName));
    candidates.add(exeDir.getChildFile("Resources/Mascot").getChildFile(fileName));
    candidates.add(exeDir.getParentDirectory().getChildFile("Resources/Mascot").getChildFile(fileName));
    candidates.add(cwd.getChildFile("Resources/Mascot").getChildFile(fileName));
    candidates.add(cwd.getChildFile("mimo_hub_juce/Resources/Mascot").getChildFile(fileName));
    candidates.add(juce::File("H:/Il mio Drive/5. Programmazione MIMO/MiMO_Project/mimo_hub_juce/Resources/Mascot/" + juce::String(fileName)));
    for (const auto& f : candidates)
        if (f.existsAsFile())
            return f;
    return {};
}

juce::Image stripBackgroundAndCrop(const juce::Image& src, bool isDarkArtwork)
{
    if (!src.isValid())
        return {};

    const int w = src.getWidth();
    const int h = src.getHeight();
    juce::Image argb(juce::Image::ARGB, w, h, true);

    int minX = w, minY = h, maxX = -1, maxY = -1;
    for (int y = 0; y < h; ++y)
    {
        for (int x = 0; x < w; ++x)
        {
            const auto c = src.getPixelAt(x, y);
            const float lum = (0.299f * c.getRed() + 0.587f * c.getGreen() + 0.114f * c.getBlue()) / 255.0f;
            const float srcA = c.getFloatAlpha();
            float outA = 0.0f;

            if (isDarkArtwork)
                outA = srcA * juce::jlimit(0.0f, 1.0f, (lum - 0.14f) / 0.50f);
            else
                outA = srcA * juce::jlimit(0.0f, 1.0f, (0.86f - lum) / 0.50f);

            if (outA > 0.04f)
            {
                minX = std::min(minX, x);
                minY = std::min(minY, y);
                maxX = std::max(maxX, x);
                maxY = std::max(maxY, y);
                const juce::uint8 alphaByte = static_cast<juce::uint8>(juce::jlimit(0, 255, juce::roundToInt(outA * 255.0f)));
                // Biancopuro per tema scuro, nero inchiostro puro per tema chiaro (nessun wrap uint8)
                const juce::Colour px = isDarkArtwork
                    ? juce::Colour::fromRGBA(255, 255, 255, alphaByte)
                    : juce::Colour::fromRGBA(16, 17, 20, alphaByte);
                argb.setPixelAt(x, y, px);
            }
        }
    }

    if (maxX <= minX || maxY <= minY)
        return argb;

    const int cx = std::max(0, minX - 4);
    const int cy = std::max(0, minY - 4);
    const juce::Rectangle<int> crop(cx, cy, std::min(w - cx, (maxX - minX) + 9), std::min(h - cy, (maxY - minY) + 9));
    return argb.getClippedImage(crop);
}

const juce::Image& getMascotImage(bool useDarkArtwork)
{
    static juce::Image sLight, sDark;
    static bool sLightTried = false, sDarkTried = false;

    if (useDarkArtwork)
    {
        if (!sDarkTried)
        {
            sDarkTried = true;
            const auto f = findMascotAsset("mimo_char_dark.png");
            if (f.existsAsFile())
                sDark = stripBackgroundAndCrop(juce::ImageFileFormat::loadFrom(f), true);
        }
        return sDark;
    }

    if (!sLightTried)
    {
        sLightTried = true;
        const auto f = findMascotAsset("mimo_char_light.png");
        if (f.existsAsFile())
            sLight = stripBackgroundAndCrop(juce::ImageFileFormat::loadFrom(f), false);
    }
    return sLight;
}

juce::Path buildOrganicBubblePath(juce::Rectangle<float> r, juce::Point<float> tailTip)
{
    const float x0 = r.getX();
    const float y0 = r.getY();
    const float x1 = r.getRight();
    const float y1 = r.getBottom();
    const float w = r.getWidth();
    const float h = r.getHeight();
    const float rx = juce::jmin(26.0f, w * 0.14f);
    const float ry = juce::jmin(24.0f, h * 0.24f);
    const float bow = juce::jmin(8.5f, h * 0.05f);
    const bool tailRight = (tailTip.x >= r.getCentreX());

    const float tx = tailRight
        ? juce::jlimit(x1 - 8.0f, x1 + 30.0f, tailTip.x)
        : juce::jlimit(x0 - 30.0f, x0 + 8.0f, tailTip.x);
    const float ty = juce::jlimit(y0 + ry + 12.0f, y1 + 20.0f, tailTip.y);

    juce::Path p;
    if (!tailRight)
    {
        // Codina organica integrata sul fianco sinistro-basso (come riferimento a mano libera)
        p.startNewSubPath(x0 + rx, y0 + 2.0f);
        p.cubicTo(x0 + w * 0.32f, y0 - bow, x0 + w * 0.68f, y0 - bow * 0.65f, x1 - rx, y0 + 3.0f);
        p.cubicTo(x1 + 5.0f, y0 + 5.0f, x1 + 6.0f, y1 - 8.0f, x1 - rx, y1 - 3.0f);
        p.cubicTo(x0 + w * 0.66f, y1 + bow, x0 + w * 0.30f, y1 + bow * 0.55f, x0 + rx + 18.0f, y1 - 4.0f);
        p.quadraticTo(x0 + 8.0f, y1 - 4.0f, tx, ty);
        p.quadraticTo(x0 + 2.0f, (y1 + y0 + ry) * 0.5f, x0 + 2.0f, y0 + ry);
        p.quadraticTo(x0 + 2.0f, y0 + 2.0f, x0 + rx, y0 + 2.0f);
    }
    else
    {
        p.startNewSubPath(x0 + rx, y0 + 2.0f);
        p.cubicTo(x0 + w * 0.32f, y0 - bow, x0 + w * 0.68f, y0 - bow * 0.65f, x1 - rx, y0 + 3.0f);
        p.quadraticTo(x1 - 2.0f, y0 + 3.0f, x1 - 2.0f, y0 + ry);
        p.quadraticTo(x1 - 2.0f, (y1 + y0 + ry) * 0.5f, tx, ty);
        p.quadraticTo(x1 - 10.0f, y1 - 4.0f, x1 - rx - 18.0f, y1 - 4.0f);
        p.cubicTo(x0 + w * 0.65f, y1 + bow * 0.55f, x0 + w * 0.32f, y1 + bow, x0 + rx, y1 - 3.0f);
        p.cubicTo(x0 - 6.0f, y1 - 8.0f, x0 - 5.0f, y0 + 5.0f, x0 + rx, y0 + 2.0f);
    }
    p.closeSubPath();
    return p;
}

juce::Path buildOrganicPlaquePath(juce::Rectangle<float> r)
{
    const float x0 = r.getX();
    const float y0 = r.getY();
    const float x1 = r.getRight();
    const float y1 = r.getBottom();
    const float w = r.getWidth();
    const float h = r.getHeight();
    const float rx = juce::jmin(24.0f, w * 0.14f);
    const float bow = juce::jmin(5.5f, h * 0.11f);

    juce::Path p;
    p.startNewSubPath(x0 + rx, y0 + 2.0f);
    p.cubicTo(x0 + w * 0.34f, y0 - bow, x0 + w * 0.68f, y0 - bow * 0.7f, x1 - rx, y0 + 2.5f);
    p.cubicTo(x1 + 4.0f, y0 + 5.0f, x1 + 4.0f, y1 - 5.0f, x1 - rx, y1 - 2.5f);
    p.cubicTo(x0 + w * 0.66f, y1 + bow, x0 + w * 0.32f, y1 + bow * 0.6f, x0 + rx, y1 - 2.0f);
    p.cubicTo(x0 - 4.0f, y1 - 5.0f, x0 - 4.0f, y0 + 5.0f, x0 + rx, y0 + 2.0f);
    p.closeSubPath();
    return p;
}

} // namespace

void MiMOMascotChat::paintMascot(juce::Graphics& g,
                                 bool useDarkArtwork,
                                 juce::Rectangle<float> bounds,
                                 float bobOffset,
                                 float alpha)
{
    const auto& img = getMascotImage(useDarkArtwork);
    const auto drawRect = bounds.translated(0.0f, bobOffset);

    if (img.isValid())
    {
        g.setOpacity(alpha);
        g.drawImageWithin(img, static_cast<int>(drawRect.getX()), static_cast<int>(drawRect.getY()),
                          static_cast<int>(drawRect.getWidth()), static_cast<int>(drawRect.getHeight()),
                          juce::RectanglePlacement::centred | juce::RectanglePlacement::onlyReduceInSize, false);
        g.setOpacity(1.0f);
        return;
    }

    const juce::Colour ink = useDarkArtwork ? juce::Colours::white : MiMOLookAndFeel::fountainInk;
    g.setColour(ink.withAlpha(0.85f * alpha));
    g.drawEllipse(drawRect.reduced(drawRect.getWidth() * 0.25f), 2.5f);
}

void MiMOMascotChat::paintSpeechBubble(juce::Graphics& g,
                                       juce::Rectangle<float> r,
                                       juce::Point<float> tailTip,
                                       juce::Colour accent,
                                       bool darkSurface,
                                       float alpha)
{
    const auto fgBubble = buildOrganicBubblePath(r, tailTip);
    const bool tailRight = (tailTip.x >= r.getCentreX());
    const float backDx = tailRight ? 5.0f : -5.0f;
    auto backBubble = fgBubble;
    backBubble.applyTransform(juce::AffineTransform::translation(backDx, -6.0f));

    const juce::Colour inkCol(0xFF161920);
    const juce::Colour backCol = accent.interpolatedWith(juce::Colour(0xFFF4827E), 0.55f);
    const juce::Colour fgCol = darkSurface
        ? juce::Colour(0xFF125A9E).interpolatedWith(accent.darker(0.35f), 0.25f)
        : juce::Colour(0xFFFFFDF7);

    // Pass 1: ombra morbida sfalsata
    g.setColour(juce::Colours::black.withAlpha(0.30f * alpha));
    g.fillPath(fgBubble, juce::AffineTransform::translation(3.0f, 6.0f));

    // Pass 2: fascia posteriore sfalsata con bordo spesso stile fumetto disegnato a mano
    g.setColour(backCol.withAlpha(alpha));
    g.fillPath(backBubble);
    g.setColour(inkCol.withAlpha(alpha));
    g.strokePath(backBubble, juce::PathStrokeType(2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Pass 3: bolla principale blu/avorio con contorno inchiostro netto
    g.setColour(fgCol.withAlpha(alpha));
    g.fillPath(fgBubble);
    g.setColour(inkCol.withAlpha(alpha));
    g.strokePath(fgBubble, juce::PathStrokeType(2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

std::vector<juce::String> MiMOMascotChat::splitSpeechChunks(const juce::String& text, int maxChars)
{
    std::vector<juce::String> out;
    juce::StringArray explicitParts;
    explicitParts.addTokens(text, "|", "");

    for (auto part : explicitParts)
    {
        part = part.trim();
        if (part.isEmpty())
            continue;
        if (part.length() <= maxChars)
        {
            out.push_back(part);
            continue;
        }

        juce::StringArray words;
        words.addTokens(part, " ", "");
        juce::String cur;
        for (const auto& w : words)
        {
            if (cur.isNotEmpty() && cur.length() + 1 + w.length() > maxChars)
            {
                out.push_back(cur.trim());
                cur = w;
            }
            else
            {
                if (cur.isNotEmpty()) cur += " ";
                cur += w;
            }
        }
        if (cur.trim().isNotEmpty())
            out.push_back(cur.trim());
    }
    if (out.empty())
        out.push_back("");
    return out;
}

std::vector<juce::String> MiMOMascotChat::splitSpeechChunksToFit(const juce::String& text,
                                                                 const juce::String& title,
                                                                 float maxWidthPx,
                                                                 float maxTotalHeightPx)
{
    juce::String normalized = text.replace("|", " ").trim();
    while (normalized.contains("  "))
        normalized = normalized.replace("  ", " ");
    if (normalized.isEmpty())
        return { "" };

    const float wrapW = juce::jmax(80.0f, maxWidthPx);
    float titleH = 0.0f;
    if (title.isNotEmpty())
    {
        juce::AttributedString tAttr;
        tAttr.append(title, juce::Font("Segoe UI", 17.0f, juce::Font::bold), juce::Colours::white);
        tAttr.setLineSpacing(1.12f);
        juce::TextLayout tLay;
        tLay.createLayout(tAttr, wrapW);
        titleH = tLay.getHeight() + 5.0f;
    }

    auto measureBodyHeight = [wrapW](const juce::String& s) -> float
    {
        if (s.isEmpty()) return 0.0f;
        juce::AttributedString bAttr;
        bAttr.append(s, juce::Font("Segoe UI", 15.5f, juce::Font::plain), juce::Colours::white);
        bAttr.setLineSpacing(1.24f);
        juce::TextLayout bLay;
        bLay.createLayout(bAttr, wrapW);
        return bLay.getHeight();
    };

    const float availSingleH = juce::jmax(34.0f, maxTotalHeightPx - titleH - 2.0f);
    if (measureBodyHeight(normalized) <= availSingleH)
        return { normalized };

    const float availPagedH = juce::jmax(30.0f, availSingleH - 24.0f);
    juce::StringArray words;
    words.addTokens(normalized, " ", "");
    std::vector<juce::String> out;
    juce::String cur;
    for (int i = 0; i < words.size(); ++i)
    {
        const juce::String& w = words[i];
        const juce::String cand = cur.isEmpty() ? w : (cur + " " + w);
        if (cur.isNotEmpty() && measureBodyHeight(cand) > availPagedH)
        {
            out.push_back(cur.trim());
            cur = w;
        }
        else
        {
            cur = cand;
        }
    }
    if (cur.trim().isNotEmpty())
        out.push_back(cur.trim());
    if (out.empty())
        out.push_back(normalized);
    return out;
}

void MiMOMascotChat::drawComicBubbleText(juce::Graphics& g,
                                         juce::Rectangle<float> textArea,
                                         const juce::String& title,
                                         const juce::String& fullChunk,
                                         float revealChars,
                                         bool hasMoreChunks,
                                         int chunkIdx,
                                         int totalChunks,
                                         juce::Colour titleCol,
                                         juce::Colour bodyCol,
                                         float animTime)
{
    float topCursor = textArea.getY();
    if (title.isNotEmpty())
    {
        juce::AttributedString tAttr;
        tAttr.append(title, juce::Font("Segoe UI", 17.0f, juce::Font::bold), titleCol);
        tAttr.setLineSpacing(1.12f);
        juce::TextLayout tLay;
        tLay.createLayout(tAttr, textArea.getWidth());
        tLay.draw(g, { textArea.getX(), topCursor, textArea.getWidth(), tLay.getHeight() + 4.0f });
        topCursor += tLay.getHeight() + 5.0f;
    }

    const int nChars = juce::jlimit(0, fullChunk.length(), static_cast<int>(revealChars));
    const juce::String visible = fullChunk.substring(0, nChars);
    const bool doneTyping = (nChars >= fullChunk.length());

    if (visible.isNotEmpty())
    {
        juce::AttributedString bAttr;
        bAttr.append(visible, juce::Font("Segoe UI", 15.5f, juce::Font::plain), bodyCol);
        bAttr.setLineSpacing(1.24f);
        juce::TextLayout bLay;
        bLay.createLayout(bAttr, textArea.getWidth());
        const float bodyH = juce::jmax(22.0f, textArea.getBottom() - topCursor - (hasMoreChunks ? 22.0f : 2.0f));
        bLay.draw(g, { textArea.getX(), topCursor, textArea.getWidth(), bodyH });
    }

    if (doneTyping && hasMoreChunks)
    {
        const float bob = std::sin(animTime * 5.2f) * 2.5f;
        const juce::String cueTxt = "Clicca per continuare (" + juce::String(chunkIdx + 1) + "/" + juce::String(totalChunks) + ")";
        const float pw = 176.0f;
        const juce::Rectangle<float> cuePill(textArea.getRight() - pw, textArea.getBottom() - 21.0f + bob, pw, 20.0f);
        g.setColour(juce::Colour(0xFFFFD166).withAlpha(0.92f));
        g.fillRoundedRectangle(cuePill, 9.0f);
        g.setColour(juce::Colour(0xFF161920));
        g.drawRoundedRectangle(cuePill, 9.0f, 1.4f);
        g.setFont(juce::Font("Segoe UI", 11.0f, juce::Font::bold));
        g.drawText(cueTxt, cuePill.withTrimmedRight(16.0f).toNearestInt(), juce::Justification::centred, false);

        juce::Path tri;
        const float tx = cuePill.getRight() - 12.0f;
        const float ty = cuePill.getCentreY() - 2.0f;
        tri.addTriangle(tx - 4.0f, ty, tx + 4.0f, ty, tx, ty + 5.0f);
        g.fillPath(tri);
    }
}

void MiMOMascotChat::drawCrayonBannerTitle(juce::Graphics& g,
                                           juce::Rectangle<float> area,
                                           const juce::String& title,
                                           const juce::String& subtitle,
                                           juce::Colour accent,
                                           float revealProgress)
{
    const float p = juce::jlimit(0.0f, 1.0f, revealProgress);
    const juce::Font titleFont("Segoe UI", 20.0f, juce::Font::bold);
    const juce::Font subFont("Segoe UI", 12.2f, juce::Font::bold);
    const float titleW = titleFont.getStringWidthFloat(title);
    const float subW = subtitle.isNotEmpty() ? subFont.getStringWidthFloat(subtitle) : 0.0f;
    const float maxTextW = std::max(titleW, subW);

    const float plaqueW = juce::jlimit(236.0f, juce::jmin(540.0f, area.getWidth() - 28.0f), maxTextW + 56.0f);
    const float plaqueH = subtitle.isNotEmpty() ? 58.0f : 42.0f;
    const juce::Rectangle<float> plaqueRect(area.getCentreX() - plaqueW * 0.5f,
                                            area.getCentreY() - plaqueH * 0.5f + 2.0f,
                                            plaqueW, plaqueH);

    juce::Graphics::ScopedSaveState ss(g);
    const float scale = 0.93f + 0.07f * p;
    g.addTransform(juce::AffineTransform::scale(scale, scale, plaqueRect.getCentreX(), plaqueRect.getCentreY()));

    const auto fgPlaque = buildOrganicPlaquePath(plaqueRect);
    auto backPlaque = fgPlaque;
    backPlaque.applyTransform(juce::AffineTransform::translation(-4.5f, -5.0f));

    const juce::Colour inkCol(0xFF161920);
    const juce::Colour backCol = accent.interpolatedWith(juce::Colour(0xFFF4827E), 0.50f);
    const juce::Colour fgCol = juce::Colour(0xFF125A9E).interpolatedWith(accent.darker(0.35f), 0.24f);

    g.setColour(juce::Colours::black.withAlpha(0.30f * p));
    g.fillPath(fgPlaque, juce::AffineTransform::translation(3.0f, 5.0f));

    g.setColour(backCol.withAlpha(p));
    g.fillPath(backPlaque);
    g.setColour(inkCol.withAlpha(p));
    g.strokePath(backPlaque, juce::PathStrokeType(2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    g.setColour(fgCol.withAlpha(p));
    g.fillPath(fgPlaque);
    g.setColour(inkCol.withAlpha(p));
    g.strokePath(fgPlaque, juce::PathStrokeType(2.3f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const auto inner = plaqueRect.reduced(16.0f, 5.0f);
    if (subtitle.isNotEmpty())
    {
        g.setColour(juce::Colour(0xFFFFF8E8).withAlpha(p));
        g.setFont(titleFont);
        g.drawText(title, inner.withHeight(28.0f).toNearestInt(), juce::Justification::centred, true);

        g.setColour(juce::Colour(0xFFFFD166).withAlpha(p));
        g.setFont(subFont);
        g.drawText(subtitle, inner.withTrimmedTop(27.0f).toNearestInt(), juce::Justification::centred, true);
    }
    else
    {
        g.setColour(juce::Colour(0xFFFFF8E8).withAlpha(p));
        g.setFont(titleFont);
        g.drawText(title, inner.toNearestInt(), juce::Justification::centred, true);
    }
}

} // namespace mimo
