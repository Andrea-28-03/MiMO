#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "MiMOLookAndFeel.h"
#include <algorithm>
#include <cmath>

namespace mimo::ui
{

// Restituisce nero inchiostro o bianco puro per garantire contrasto >= 4.5:1 su sfondi pieni colorati.
inline juce::Colour contrastTextOn(juce::Colour bg) noexcept
{
    return (bg.getPerceivedBrightness() > 0.60f) ? juce::Colour(0xff14161D) : juce::Colours::white;
}

// Ombreggiatura soffusa multi-livello stile Console Studio (elevation > 1.0 aumenta profondità su hover).
inline void drawAmbientShadow(juce::Graphics& g, juce::Rectangle<float> r, float radius, float elevation = 1.0f)
{
    if (elevation <= 0.01f)
        return;

    const bool dark = MiMOLookAndFeel::isDarkMode;
    const float k = juce::jlimit(0.4f, 1.8f, elevation);

    g.setColour(juce::Colours::black.withAlpha((dark ? 0.09f : 0.035f) * k));
    g.fillRoundedRectangle(r.expanded(3.5f * k, 2.5f * k).translated(0.0f, 4.5f * k), radius + 2.5f);

    g.setColour(juce::Colours::black.withAlpha((dark ? 0.16f : 0.06f) * k));
    g.fillRoundedRectangle(r.expanded(1.4f * k, 1.2f * k).translated(0.0f, 2.2f * k), radius + 1.0f);

    g.setColour(juce::Colours::black.withAlpha((dark ? 0.22f : 0.08f) * k));
    g.fillRoundedRectangle(r.translated(0.0f, 0.9f * k), radius);
}

// Superficie elevata Studio (gradiente verticale discreto + specular 1px + eventuale tinta controllata 60-30-10).
inline void drawStudioPanel(juce::Graphics& g,
                            juce::Rectangle<float> r,
                            float radius = 14.0f,
                            juce::Colour tint = juce::Colours::transparentBlack,
                            float tintAlpha = 0.0f,
                            juce::Colour borderOverride = juce::Colours::transparentBlack,
                            float borderWidth = 1.2f,
                            float elevation = 1.0f)
{
    const bool dark = MiMOLookAndFeel::isDarkMode;
    if (MiMOLookAndFeel::isComicStyle)
    {
        if (r.getWidth() >= 110.0f && r.getHeight() >= 32.0f)
        {
            MiMOLookAndFeel::drawCachedComicPanel(g, r, radius, tint, tintAlpha, borderOverride, borderWidth, elevation);
            return;
        }

        const juce::Colour inkCol = MiMOLookAndFeel::comicInkColour();
        const float rClamped = juce::jmin(radius, r.getWidth() * 0.45f, r.getHeight() * 0.45f);
        if (elevation > 0.05f)
        {
            g.setColour(MiMOLookAndFeel::comicShadowColour().withAlpha(dark ? 0.48f : 0.20f));
            g.fillRoundedRectangle(r.translated(2.0f, 2.8f), rClamped);
        }
        const juce::Colour cardCol = (!tint.isTransparent() && tintAlpha > 0.005f)
            ? MiMOLookAndFeel::paperCard.interpolatedWith(tint, juce::jlimit(0.0f, 0.58f, tintAlpha * 1.15f))
            : MiMOLookAndFeel::paperCard;
        g.setColour(cardCol);
        g.fillRoundedRectangle(r, rClamped);
        const bool useAccentBorder = !borderOverride.isTransparent() && (borderOverride != MiMOLookAndFeel::borderSubtle);
        g.setColour(useAccentBorder ? borderOverride : inkCol);
        g.drawRoundedRectangle(r, rClamped, juce::jmax(1.8f, borderWidth));
        return;
    }

    drawAmbientShadow(g, r, radius, elevation);

    const juce::Colour topBase = dark ? MiMOLookAndFeel::paperCard.brighter(0.08f)
                                      : MiMOLookAndFeel::polaroidWhite;
    const juce::Colour botBase = dark ? MiMOLookAndFeel::paperCard.darker(0.10f)
                                      : MiMOLookAndFeel::paperCard;

    juce::ColourGradient grad(topBase, r.getX(), r.getY(), botBase, r.getX(), r.getBottom(), false);
    g.setGradientFill(grad);
    g.fillRoundedRectangle(r, radius);

    if (tintAlpha > 0.005f && !tint.isTransparent())
    {
        g.setColour(tint.withAlpha(juce::jlimit(0.0f, 0.45f, tintAlpha)));
        g.fillRoundedRectangle(r, radius);
    }

    // Highlight superiore discreto da 1px
    if (r.getWidth() > radius * 2.0f + 4.0f)
    {
        g.setColour(juce::Colours::white.withAlpha(dark ? 0.085f : 0.65f));
        g.drawLine(r.getX() + radius, r.getY() + 1.0f, r.getRight() - radius, r.getY() + 1.0f, 1.0f);
    }

    const juce::Colour borderCol = borderOverride.isTransparent()
                                       ? MiMOLookAndFeel::borderSubtle.withAlpha(dark ? 0.92f : 0.88f)
                                       : borderOverride;
    g.setColour(borderCol);
    g.drawRoundedRectangle(r, radius, borderWidth);
}

// Binario incassato per controlli segmentati e input.
inline void drawRecessedRail(juce::Graphics& g, juce::Rectangle<float> r, float radius = 10.0f,
                             juce::Colour borderCol = juce::Colours::transparentBlack, float borderW = 1.0f)
{
    const bool dark = MiMOLookAndFeel::isDarkMode;
    if (MiMOLookAndFeel::isComicStyle)
    {
        g.setColour(MiMOLookAndFeel::paperBg.withAlpha(dark ? 0.88f : 0.85f));
        g.fillRoundedRectangle(r, radius);
        g.setColour(borderCol.isTransparent() ? MiMOLookAndFeel::comicInkColour() : borderCol);
        g.drawRoundedRectangle(r, radius, juce::jmax(1.8f, borderW));
        return;
    }
    g.setColour(MiMOLookAndFeel::paperBg.withAlpha(dark ? 0.68f : 0.62f));
    g.fillRoundedRectangle(r, radius);
    g.setColour(borderCol.isTransparent() ? MiMOLookAndFeel::borderSubtle.withAlpha(0.62f) : borderCol);
    g.drawRoundedRectangle(r, radius, borderW);
}

// Pillola attiva scorrevole animata (coerente con il dock inferiore).
inline void drawSlidingPill(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour accent, float radius = 8.0f)
{
    const bool dark = MiMOLookAndFeel::isDarkMode;
    if (MiMOLookAndFeel::isComicStyle)
    {
        g.setColour(MiMOLookAndFeel::comicShadowColour().withAlpha(0.32f));
        g.fillRoundedRectangle(r.translated(1.6f, 2.2f), radius);
        g.setColour(MiMOLookAndFeel::paperCard.interpolatedWith(accent, dark ? 0.55f : 0.45f));
        g.fillRoundedRectangle(r, radius);
        g.setColour(MiMOLookAndFeel::comicInkColour());
        g.drawRoundedRectangle(r, radius, 2.0f);
    }
    else
    {
        g.setColour(accent.withAlpha(dark ? 0.24f : 0.30f));
        g.fillRoundedRectangle(r, radius);
        g.setColour(accent.withAlpha(dark ? 0.78f : 0.85f));
        g.drawRoundedRectangle(r, radius, 1.25f);
    }

    const float glowW = std::min(30.0f, r.getWidth() - 12.0f);
    if (glowW > 6.0f)
    {
        g.setColour(accent);
        g.fillRoundedRectangle(r.getCentreX() - glowW * 0.5f, r.getBottom() - 3.0f, glowW, 2.2f, 1.1f);
    }
}

// LED stato con alone soffuso opzionale (per pulse/beat sync).
inline void drawStatusDot(juce::Graphics& g, juce::Point<float> c, float r, juce::Colour col, float pulseGlow = 0.0f)
{
    if (pulseGlow > 0.01f)
    {
        const float haloR = r * (1.8f + 0.8f * juce::jlimit(0.0f, 1.0f, pulseGlow));
        g.setColour(col.withAlpha(0.28f * juce::jlimit(0.0f, 1.0f, pulseGlow)));
        g.fillEllipse(c.x - haloR, c.y - haloR, haloR * 2.0f, haloR * 2.0f);
    }
    g.setColour(col);
    g.fillEllipse(c.x - r, c.y - r, r * 2.0f, r * 2.0f);
    g.setColour(juce::Colours::white.withAlpha(0.45f));
    g.fillEllipse(c.x - r * 0.45f, c.y - r * 0.55f, r * 0.45f, r * 0.45f);
}

// Micro-tooltip flottante ad alto contrasto (identico a BottomDock).
inline void drawFloatingTooltip(juce::Graphics& g, juce::Rectangle<float> anchor, const juce::String& text, int compWidth)
{
    if (text.isEmpty() || anchor.isEmpty())
        return;

    const juce::Font f(11.0f, juce::Font::bold);
    const float tipW = juce::jlimit(84.0f, 320.0f, static_cast<float>(f.getStringWidth(text)) + 20.0f);
    const float tipH = 24.0f;
    float tipX = anchor.getCentreX() - tipW * 0.5f;
    tipX = juce::jlimit(10.0f, juce::jmax(10.0f, static_cast<float>(compWidth) - tipW - 10.0f), tipX);
    float tipY = anchor.getY() - tipH - 8.0f;
    if (tipY < 8.0f)
        tipY = anchor.getBottom() + 8.0f;

    const juce::Rectangle<float> tipR(tipX, tipY, tipW, tipH);
    const bool dark = MiMOLookAndFeel::isDarkMode;
    if (MiMOLookAndFeel::isComicStyle)
    {
        const juce::Colour inkCol = MiMOLookAndFeel::comicInkColour();
        g.setColour(MiMOLookAndFeel::comicShadowColour().withAlpha(0.40f));
        g.fillRoundedRectangle(tipR.translated(2.2f, 3.0f), 9.0f);
        g.setColour(MiMOLookAndFeel::familyTempo.interpolatedWith(MiMOLookAndFeel::familyInstrument, 0.45f));
        g.fillRoundedRectangle(tipR.translated(-2.0f, -2.5f), 9.0f);
        g.setColour(inkCol);
        g.drawRoundedRectangle(tipR.translated(-2.0f, -2.5f), 9.0f, 1.6f);
        g.setColour(juce::Colour(0xFF125A9E));
        g.fillRoundedRectangle(tipR, 9.0f);
        g.setColour(inkCol);
        g.drawRoundedRectangle(tipR, 9.0f, 2.0f);
        g.setColour(juce::Colour(0xFFFFF8E8));
        g.setFont(f);
        g.drawText(text, tipR.reduced(6.0f, 0.0f).toNearestInt(), juce::Justification::centred, true);
        return;
    }
    g.setColour(juce::Colours::black.withAlpha(dark ? 0.34f : 0.16f));
    g.fillRoundedRectangle(tipR.translated(0.0f, 2.0f), 7.0f);
    g.setColour(dark ? juce::Colour(0xff1E2332) : juce::Colour(0xff1C2230));
    g.fillRoundedRectangle(tipR, 7.0f);
    g.setColour(juce::Colours::white.withAlpha(0.18f));
    g.drawRoundedRectangle(tipR, 7.0f, 1.0f);
    g.setColour(juce::Colours::white.withAlpha(0.95f));
    g.setFont(f);
    g.drawText(text, tipR.reduced(6.0f, 0.0f).toNearestInt(), juce::Justification::centred, true);
}

// Scrollbar discreta da 4px.
inline void drawScrollbarThumb(juce::Graphics& g, juce::Rectangle<float> track, float scrollY, float contentH, float viewH)
{
    if (contentH <= viewH + 2.0f || track.getHeight() < 24.0f)
        return;

    const float maxScroll = juce::jmax(1.0f, contentH - viewH);
    const float ratio = juce::jlimit(0.12f, 1.0f, viewH / contentH);
    const float thumbH = juce::jmax(22.0f, track.getHeight() * ratio);
    const float scrollNorm = juce::jlimit(0.0f, 1.0f, scrollY / maxScroll);
    const float thumbY = track.getY() + scrollNorm * (track.getHeight() - thumbH);

    g.setColour(MiMOLookAndFeel::borderSubtle.withAlpha(0.32f));
    g.fillRoundedRectangle(track, track.getWidth() * 0.5f);
    g.setColour(MiMOLookAndFeel::isComicStyle ? MiMOLookAndFeel::familyTempo.withAlpha(0.75f)
                                              : MiMOLookAndFeel::inkMuted.withAlpha(0.55f));
    g.fillRoundedRectangle(track.getX(), thumbY, track.getWidth(), thumbH, track.getWidth() * 0.5f);
    if (MiMOLookAndFeel::isComicStyle)
    {
        g.setColour(MiMOLookAndFeel::comicInkColour());
        g.drawRoundedRectangle(track.getX(), thumbY, track.getWidth(), thumbH, track.getWidth() * 0.5f, 1.3f);
    }
}

// --- Icone Vettoriali Crisp (juce::Path, zero ASCII brackets) ---

inline void drawSearchIcon(juce::Graphics& g, juce::Rectangle<float> b, juce::Colour col)
{
    const float s = std::min(b.getWidth(), b.getHeight());
    const float r = s * 0.28f;
    const float cx = b.getCentreX() - s * 0.08f;
    const float cy = b.getCentreY() - s * 0.08f;
    g.setColour(col);
    g.drawEllipse(cx - r, cy - r, r * 2.0f, r * 2.0f, 1.6f);
    g.drawLine(cx + r * 0.72f, cy + r * 0.72f, b.getCentreX() + s * 0.34f, b.getCentreY() + s * 0.34f, 1.8f);
}

inline void drawRefreshIcon(juce::Graphics& g, juce::Rectangle<float> b, juce::Colour col)
{
    const float s = std::min(b.getWidth(), b.getHeight());
    const float r = s * 0.34f;
    const auto c = b.getCentre();
    juce::Path arc;
    arc.addCentredArc(c.x, c.y, r, r, 0.0f, 0.45f, 5.45f, true);
    g.setColour(col);
    g.strokePath(arc, juce::PathStrokeType(1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    juce::Path tip;
    tip.addTriangle(c.x + r * 0.45f, c.y - r * 1.05f,
                    c.x + r * 1.12f, c.y - r * 0.55f,
                    c.x + r * 0.38f, c.y - r * 0.35f);
    g.fillPath(tip);
}

inline void drawFolderIcon(juce::Graphics& g, juce::Rectangle<float> b, juce::Colour col)
{
    const auto r = b.withSizeKeepingCentre(13.0f, 10.0f);
    juce::Path p;
    p.startNewSubPath(r.getX(), r.getY() + 2.0f);
    p.lineTo(r.getX(), r.getY());
    p.lineTo(r.getX() + 5.0f, r.getY());
    p.lineTo(r.getX() + 6.5f, r.getY() + 2.0f);
    p.lineTo(r.getRight(), r.getY() + 2.0f);
    p.lineTo(r.getRight(), r.getBottom());
    p.lineTo(r.getX(), r.getBottom());
    p.closeSubPath();
    g.setColour(col);
    g.strokePath(p, juce::PathStrokeType(1.45f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
}

inline void drawPlugIcon(juce::Graphics& g, juce::Rectangle<float> b, juce::Colour col)
{
    const auto c = b.getCentre();
    g.setColour(col);
    g.drawLine(c.x - 2.5f, c.y - 5.0f, c.x - 2.5f, c.y - 1.5f, 1.6f);
    g.drawLine(c.x + 2.5f, c.y - 5.0f, c.x + 2.5f, c.y - 1.5f, 1.6f);
    juce::Path body;
    body.addRoundedRectangle(c.x - 4.5f, c.y - 1.5f, 9.0f, 5.0f, 2.0f);
    g.fillPath(body);
    g.drawLine(c.x, c.y + 3.5f, c.x, c.y + 6.5f, 1.6f);
}

inline void drawPlusIcon(juce::Graphics& g, juce::Rectangle<float> b, juce::Colour col, float stroke = 1.8f)
{
    const auto c = b.getCentre();
    const float h = std::min(b.getWidth(), b.getHeight()) * 0.30f;
    g.setColour(col);
    g.drawLine(c.x - h, c.y, c.x + h, c.y, stroke);
    g.drawLine(c.x, c.y - h, c.x, c.y + h, stroke);
}

inline void drawFilterIcon(juce::Graphics& g, juce::Rectangle<float> b, juce::Colour col)
{
    const auto c = b.getCentre();
    juce::Path p;
    p.startNewSubPath(c.x - 5.5f, c.y - 4.0f);
    p.lineTo(c.x + 5.5f, c.y - 4.0f);
    p.lineTo(c.x + 1.5f, c.y + 0.5f);
    p.lineTo(c.x + 1.5f, c.y + 5.0f);
    p.lineTo(c.x - 1.5f, c.y + 3.5f);
    p.lineTo(c.x - 1.5f, c.y + 0.5f);
    p.closeSubPath();
    g.setColour(col);
    g.strokePath(p, juce::PathStrokeType(1.4f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
}

inline void drawCameraIcon(juce::Graphics& g, juce::Rectangle<float> b, juce::Colour col)
{
    const auto r = b.withSizeKeepingCentre(14.0f, 10.5f);
    g.setColour(col);
    g.drawRoundedRectangle(r, 2.2f, 1.45f);
    g.drawEllipse(r.getCentreX() - 2.6f, r.getCentreY() - 2.2f, 5.2f, 5.2f, 1.4f);
    g.fillRoundedRectangle(r.getX() + 3.5f, r.getY() - 2.0f, 5.0f, 2.2f, 1.0f);
}

inline void drawTrashIcon(juce::Graphics& g, juce::Rectangle<float> b, juce::Colour col)
{
    const auto c = b.getCentre();
    g.setColour(col);
    g.drawLine(c.x - 5.0f, c.y - 3.0f, c.x + 5.0f, c.y - 3.0f, 1.5f);
    g.drawLine(c.x - 2.0f, c.y - 5.0f, c.x + 2.0f, c.y - 5.0f, 1.5f);
    g.drawRoundedRectangle(c.x - 3.8f, c.y - 2.5f, 7.6f, 7.5f, 1.4f, 1.4f);
}

inline void drawPlayIcon(juce::Graphics& g, juce::Point<float> c, float rad, juce::Colour col)
{
    juce::Path tri;
    tri.addTriangle(c.x - rad * 0.55f, c.y - rad * 0.78f,
                    c.x + rad * 0.85f, c.y,
                    c.x - rad * 0.55f, c.y + rad * 0.78f);
    g.setColour(col);
    g.fillPath(tri);
}

// Banda superiore/laterale clippata dentro il raggio della card
inline void drawClippedTopBar(juce::Graphics& g, juce::Rectangle<float> r, float radius, juce::Colour col, float barH = 4.0f)
{
    juce::Graphics::ScopedSaveState clip(g);
    juce::Path p;
    p.addRoundedRectangle(r, radius);
    g.reduceClipRegion(p);
    g.setColour(col);
    g.fillRect(r.getX(), r.getY(), r.getWidth(), barH);
}

inline void drawClippedLeftStripe(juce::Graphics& g, juce::Rectangle<float> r, float radius, juce::Colour col, float barW = 4.5f)
{
    juce::Graphics::ScopedSaveState clip(g);
    juce::Path p;
    p.addRoundedRectangle(r, radius);
    g.reduceClipRegion(p);
    g.setColour(col);
    g.fillRect(r.getX(), r.getY(), barW, r.getHeight());
}

// Disegna immagine clippata dentro un rettangolo arrotondato
inline void drawClippedImage(juce::Graphics& g, juce::Rectangle<float> r, float radius, const juce::Image& img)
{
    if (!img.isValid())
        return;
    juce::Graphics::ScopedSaveState clip(g);
    juce::Path p;
    p.addRoundedRectangle(r, radius);
    g.reduceClipRegion(p);
    g.drawImageWithin(img, static_cast<int>(r.getX()), static_cast<int>(r.getY()),
                      static_cast<int>(r.getWidth()), static_cast<int>(r.getHeight()),
                      juce::RectanglePlacement::stretchToFit);
}

// Pillola solida ad alto contrasto automatico
inline void drawContrastPill(juce::Graphics& g, juce::Rectangle<float> r, float radius,
                             juce::Colour fill, const juce::String& text, float fontSize = 9.5f)
{
    g.setColour(fill);
    g.fillRoundedRectangle(r, radius);
    g.setColour(contrastTextOn(fill));
    g.setFont(juce::Font(fontSize, juce::Font::bold));
    g.drawText(text, r.reduced(4.0f, 0.0f).toNearestInt(), juce::Justification::centred, true);
}

// Font stile pennarello scritto a mano per le Polaroid
inline juce::Font getMarkerFont(float heightPx)
{
    return juce::Font("Segoe Print", heightPx, juce::Font::bold);
}

// Cornice Polaroid autentica (carta fotografica crema/avorio + finestra quadrata incassata)
inline void drawPolaroidPaper(juce::Graphics& g, juce::Rectangle<float> r, float cornerR,
                              juce::Colour borderCol, float borderW, float elevation)
{
    const bool dark = MiMOLookAndFeel::isDarkMode;
    drawAmbientShadow(g, r, cornerR, elevation);

    const juce::Colour topPaper = dark ? juce::Colour(0xffF3EFE6) : juce::Colour(0xffFFFFFF);
    const juce::Colour botPaper = dark ? juce::Colour(0xffE5DFD2) : juce::Colour(0xffF4EFE4);
    juce::ColourGradient paperGrad(topPaper, r.getX(), r.getY(), botPaper, r.getX(), r.getBottom(), false);
    g.setGradientFill(paperGrad);
    g.fillRoundedRectangle(r, cornerR);

    g.setColour(juce::Colours::white.withAlpha(dark ? 0.55f : 0.85f));
    g.drawLine(r.getX() + cornerR, r.getY() + 1.0f, r.getRight() - cornerR, r.getY() + 1.0f, 1.0f);

    g.setColour(borderCol.isTransparent() ? juce::Colour(0xffCFC8B8) : borderCol);
    g.drawRoundedRectangle(r, cornerR, borderW);
}

// Finestra fotografica quadrata incassata stile Polaroid SX-70/600
inline void drawPolaroidPhotoWell(juce::Graphics& g, juce::Rectangle<float> photoR, const juce::Image& img)
{
    g.setColour(juce::Colour(0xff141720));
    g.fillRoundedRectangle(photoR, 3.0f);

    if (img.isValid())
        drawClippedImage(g, photoR.reduced(0.5f), 2.5f, img);

    // Ombra interna discreta sui bordi superiore e sinistro (effetto fessura cartoncino)
    g.setColour(juce::Colours::black.withAlpha(0.32f));
    g.drawLine(photoR.getX() + 1.0f, photoR.getY() + 1.0f, photoR.getRight() - 1.0f, photoR.getY() + 1.0f, 1.4f);
    g.drawLine(photoR.getX() + 1.0f, photoR.getY() + 1.0f, photoR.getX() + 1.0f, photoR.getBottom() - 1.0f, 1.4f);

    g.setColour(juce::Colour(0xff232734).withAlpha(0.45f));
    g.drawRoundedRectangle(photoR, 3.0f, 1.0f);
}

// Testo scritto a mano a pennarello con leggera inclinazione naturale
inline void drawMarkerHandwriting(juce::Graphics& g, juce::Rectangle<float> bounds,
                                  const juce::String& text, float fontSize,
                                  juce::Colour inkCol = juce::Colour(0xff181B24),
                                  float tiltRad = -0.022f)
{
    juce::Graphics::ScopedSaveState ss(g);
    g.addTransform(juce::AffineTransform::rotation(tiltRad, bounds.getCentreX(), bounds.getCentreY()));
    g.setColour(inkCol);
    g.setFont(getMarkerFont(fontSize));
    g.drawText(text, bounds.toNearestInt(), juce::Justification::centred, true);
}

// Mini schizzo grafico modulare per Polaroid di preset senza screenshot catturato
inline void drawMiniPatchSketch(juce::Graphics& g, juce::Rectangle<float> photoR, juce::Colour accentCol)
{
    const float cx = photoR.getCentreX();
    const float cy = photoR.getCentreY() + 4.0f;
    const float dx = photoR.getWidth() * 0.25f;
    const float dy = photoR.getHeight() * 0.14f;

    const juce::Point<float> p1(cx - dx, cy - dy * 0.6f);
    const juce::Point<float> p2(cx, cy + dy * 0.7f);
    const juce::Point<float> p3(cx + dx, cy - dy * 0.3f);

    juce::Path wire;
    wire.startNewSubPath(p1);
    wire.cubicTo(p1.x + dx * 0.45f, p1.y, p2.x - dx * 0.45f, p2.y, p2.x, p2.y);
    wire.cubicTo(p2.x + dx * 0.45f, p2.y, p3.x - dx * 0.45f, p3.y, p3.x, p3.y);
    g.setColour(accentCol.withAlpha(0.55f));
    g.strokePath(wire, juce::PathStrokeType(1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    auto drawTinyNode = [&](juce::Point<float> c, juce::Colour col)
    {
        const juce::Rectangle<float> nb(c.x - 10.0f, c.y - 7.0f, 20.0f, 14.0f);
        g.setColour(juce::Colour(0xff232836));
        g.fillRoundedRectangle(nb, 3.0f);
        g.setColour(col.withAlpha(0.85f));
        g.fillRect(nb.getX(), nb.getY(), nb.getWidth(), 3.0f);
        g.setColour(col.withAlpha(0.55f));
        g.drawRoundedRectangle(nb, 3.0f, 1.0f);
    };
    drawTinyNode(p1, MiMOLookAndFeel::familyInput);
    drawTinyNode(p2, accentCol);
    drawTinyNode(p3, MiMOLookAndFeel::familyMix);
}

} // namespace mimo::ui
