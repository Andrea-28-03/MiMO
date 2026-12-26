#include "BadgeShowcaseOverlay.h"
#include "MainComponent.h"
#include "MiMOLookAndFeel.h"
#include "StudioUiPrimitives.h"
#include "ManifestoPosterView.h"
#include "OnboardingController.h"
#include <algorithm>
#include <cmath>

namespace mimo
{

namespace
{

juce::File findBadgePngAsset(const juce::String& key)
{
    const juce::String fileName = key + ".png";
    const auto exeDir = juce::File::getSpecialLocation(juce::File::currentApplicationFile).getParentDirectory();
    const auto cwd = juce::File::getCurrentWorkingDirectory();
    const juce::File candidates[] = {
        exeDir.getChildFile("Resources").getChildFile("Badges").getChildFile(fileName),
        exeDir.getParentDirectory().getChildFile("Resources").getChildFile("Badges").getChildFile(fileName),
        cwd.getChildFile("Resources").getChildFile("Badges").getChildFile(fileName),
        cwd.getChildFile("mimo_hub_juce").getChildFile("Resources").getChildFile("Badges").getChildFile(fileName),
        juce::File("H:/Il mio Drive/5. Programmazione MIMO/MiMO_Project/mimo_hub_juce/Resources/Badges/" + fileName)
    };
    for (const auto& f : candidates)
        if (f.existsAsFile())
            return f;
    return {};
}

void ensureCustomBadgePngLoaded(BadgeShowcaseState& st, mimo::data::BadgeId id)
{
    const int idx = juce::jlimit(0, 5, static_cast<int>(id));
    if (st.customLoaded[static_cast<size_t>(idx)])
        return;

    st.customLoaded[static_cast<size_t>(idx)] = true;
    const auto f = findBadgePngAsset(mimo::data::BadgeProgressStore::getMeta(id).key);
    if (f.existsAsFile())
        st.customPngs[static_cast<size_t>(idx)] = juce::ImageFileFormat::loadFrom(f);
}

void drawBadgeEmblem(juce::Graphics& g, mimo::data::BadgeId id, juce::Rectangle<float> area, juce::Colour col)
{
    const float cx = area.getCentreX();
    const float cy = area.getCentreY();
    const float r = juce::jmin(area.getWidth(), area.getHeight()) * 0.34f;
    g.setColour(col);

    switch (id)
    {
        case mimo::data::BadgeId::Manifesto:
        {
            juce::Path star;
            for (int i = 0; i < 8; ++i)
            {
                const float ang = static_cast<float>(i) * juce::MathConstants<float>::pi * 0.25f - juce::MathConstants<float>::halfPi;
                const float rad = (i % 2 == 0) ? r * 1.1f : r * 0.42f;
                const float px = cx + std::cos(ang) * rad;
                const float py = cy + std::sin(ang) * rad;
                if (i == 0) star.startNewSubPath(px, py);
                else        star.lineTo(px, py);
            }
            star.closeSubPath();
            g.fillPath(star);
            break;
        }
        case mimo::data::BadgeId::Suono:
        {
            juce::Path wave;
            for (int i = 0; i <= 20; ++i)
            {
                const float t = static_cast<float>(i) / 20.0f;
                const float px = cx - r + t * r * 2.0f;
                const float py = cy - std::sin(t * juce::MathConstants<float>::twoPi) * r * 0.68f * std::sin(t * juce::MathConstants<float>::pi);
                if (i == 0) wave.startNewSubPath(px, py);
                else        wave.lineTo(px, py);
            }
            g.strokePath(wave, juce::PathStrokeType(3.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            break;
        }
        case mimo::data::BadgeId::Ritmo:
        {
            const float cell = r * 0.56f;
            for (int row = 0; row < 2; ++row)
            {
                for (int c = 0; c < 2; ++c)
                {
                    const float x = cx - cell * 1.1f + static_cast<float>(c) * cell * 1.2f;
                    const float y = cy - cell * 1.1f + static_cast<float>(row) * cell * 1.2f;
                    g.fillRoundedRectangle(x, y, cell, cell, 3.0f);
                }
            }
            break;
        }
        case mimo::data::BadgeId::Corpo:
        {
            juce::Path tri;
            tri.addTriangle(cx, cy - r * 0.95f, cx + r * 0.9f, cy + r * 0.78f, cx - r * 0.9f, cy + r * 0.78f);
            g.strokePath(tri, juce::PathStrokeType(3.0f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
            g.fillEllipse(cx - 4.0f, cy - 2.0f, 8.0f, 8.0f);
            break;
        }
        case mimo::data::BadgeId::Palco:
        {
            const juce::Rectangle<float> frame(cx - r * 0.85f, cy - r * 0.95f, r * 1.7f, r * 1.9f);
            g.drawRoundedRectangle(frame, 3.5f, 2.5f);
            g.fillRoundedRectangle(frame.reduced(r * 0.25f).withTrimmedBottom(r * 0.45f), 2.0f);
            break;
        }
        default:
        {
            juce::Path hex;
            for (int i = 0; i < 6; ++i)
            {
                const float ang = static_cast<float>(i) * juce::MathConstants<float>::pi / 3.0f - juce::MathConstants<float>::halfPi;
                const float px = cx + std::cos(ang) * r;
                const float py = cy + std::sin(ang) * r;
                if (i == 0) hex.startNewSubPath(px, py);
                else        hex.lineTo(px, py);
            }
            hex.closeSubPath();
            g.strokePath(hex, juce::PathStrokeType(3.0f));
            g.fillEllipse(cx - r * 0.36f, cy - r * 0.36f, r * 0.72f, r * 0.72f);
            break;
        }
    }
}

struct ShowcaseLayout
{
    juce::Rectangle<float> modal;
    juce::Rectangle<float> closeBtn;
    juce::Rectangle<float> badgeCards[6];
    juce::Rectangle<float> chapterBtns[4];
    juce::Rectangle<float> adaptiveBtns[3];
    juce::Rectangle<float> manifestoBtn;
    juce::Rectangle<float> foldersBtn;
    juce::Rectangle<float> resetTutorialBtn;
};

ShowcaseLayout computeShowcaseLayout(int w, int h) noexcept
{
    ShowcaseLayout L;
    const float fw = static_cast<float>(w);
    const float fh = static_cast<float>(h);
    const float mw = juce::jmin(820.0f, fw - 44.0f);
    const float mh = juce::jmin(610.0f, fh - 44.0f);
    L.modal = { (fw - mw) * 0.5f, (fh - mh) * 0.5f, mw, mh };
    L.closeBtn = { L.modal.getRight() - 40.0f, L.modal.getY() + 14.0f, 26.0f, 26.0f };

    const float padX = 22.0f;
    const float gapX = 14.0f;
    const float gapY = 12.0f;
    const float cardW = (mw - padX * 2.0f - gapX * 2.0f) / 3.0f;
    const float cardH = 152.0f;
    const float startY = L.modal.getY() + 66.0f;

    for (int i = 0; i < 6; ++i)
    {
        const int col = i % 3;
        const int row = i / 3;
        L.badgeCards[i] = { L.modal.getX() + padX + static_cast<float>(col) * (cardW + gapX),
                            startY + static_cast<float>(row) * (cardH + gapY),
                            cardW, cardH };
    }

    const float chapY = startY + cardH * 2.0f + gapY + 26.0f;
    const float chapW = (mw - padX * 2.0f - 10.0f * 3.0f) / 4.0f;
    for (int i = 0; i < 4; ++i)
        L.chapterBtns[i] = { L.modal.getX() + padX + static_cast<float>(i) * (chapW + 10.0f), chapY, chapW, 42.0f };

    const float adY = chapY + 66.0f;
    const float adW = (mw - padX * 2.0f - 8.0f * 2.0f) / 3.0f;
    for (int i = 0; i < 3; ++i)
        L.adaptiveBtns[i] = { L.modal.getX() + padX + static_cast<float>(i) * (adW + 8.0f), adY, adW, 34.0f };

    const float botY = L.modal.getBottom() - 48.0f;
    const float botW = (mw - padX * 2.0f - 20.0f) / 3.0f;
    L.manifestoBtn     = { L.modal.getX() + padX, botY, botW, 34.0f };
    L.foldersBtn       = { L.manifestoBtn.getRight() + 10.0f, botY, botW, 34.0f };
    L.resetTutorialBtn = { L.foldersBtn.getRight() + 10.0f, botY, botW, 34.0f };
    return L;
}

} // namespace

void BadgeShowcaseOverlay::open(MainComponent& comp)
{
    comp.badgeShowcase.isOpen = true;
    comp.badgeShowcase.resetTutorialArmed = false;
    comp.repaint();
}

void BadgeShowcaseOverlay::close(MainComponent& comp)
{
    comp.badgeShowcase.isOpen = false;
    comp.repaint();
}

void BadgeShowcaseOverlay::triggerUnlockCelebration(MainComponent& comp, mimo::data::BadgeId id)
{
    auto& st = comp.badgeShowcase;
    st.celebrating = true;
    st.celebratingBadge = id;
    st.celebrateTimer = 0.0f;
    st.ribbons.clear();

    const std::array<juce::Colour, 6> kMiMOCols = {
        MiMOLookAndFeel::familyInput,
        MiMOLookAndFeel::familyInstrument,
        MiMOLookAndFeel::familyEffect,
        MiMOLookAndFeel::familyTempo,
        MiMOLookAndFeel::familyMix,
        MiMOLookAndFeel::familyVisual
    };

    juce::Random rng(juce::Time::getHighResolutionTicks());
    const float originX = static_cast<float>(comp.getWidth()) * 0.5f;
    const float originY = 92.0f;

    for (int i = 0; i < 64; ++i)
    {
        ConfettiRibbon r;
        const float angle = (rng.nextFloat() - 0.5f) * juce::MathConstants<float>::pi * 1.35f - juce::MathConstants<float>::halfPi;
        const float speed = 180.0f + rng.nextFloat() * 440.0f;
        r.x = originX + (rng.nextFloat() - 0.5f) * 80.0f;
        r.y = originY + (rng.nextFloat() - 0.5f) * 20.0f;
        r.vx = std::cos(angle) * speed * (rng.nextBool() ? 1.15f : 0.85f);
        r.vy = std::sin(angle) * speed - 60.0f;
        r.rot = rng.nextFloat() * juce::MathConstants<float>::twoPi;
        r.vrot = (rng.nextFloat() - 0.5f) * 9.0f;
        r.w = 7.0f + rng.nextFloat() * 7.0f;
        r.h = 16.0f + rng.nextFloat() * 14.0f;
        r.flipPhase = rng.nextFloat() * juce::MathConstants<float>::twoPi;
        r.flipSpeed = 5.0f + rng.nextFloat() * 7.0f;
        r.life = 0.0f;
        r.maxLife = 2.0f + rng.nextFloat() * 1.1f;
        r.colour = kMiMOCols[static_cast<size_t>(rng.nextInt(6))];
        st.ribbons.push_back(r);
    }
    comp.repaint();
}

bool BadgeShowcaseOverlay::tick(MainComponent& comp, float dt)
{
    auto& st = comp.badgeShowcase;
    if (!st.celebrating && !st.isOpen)
        return false;

    if (!st.celebrating)
        return false;

    st.celebrateTimer += dt;
    for (auto& r : st.ribbons)
    {
        r.life += dt;
        r.vy += 520.0f * dt; // gravita' morbida
        r.vx *= (1.0f - 0.9f * dt);
        r.vy *= (1.0f - 0.45f * dt);
        r.x += r.vx * dt;
        r.y += r.vy * dt;
        r.rot += r.vrot * dt;
        r.flipPhase += r.flipSpeed * dt;
    }
    st.ribbons.erase(std::remove_if(st.ribbons.begin(), st.ribbons.end(),
                                    [](const ConfettiRibbon& r) { return r.life >= r.maxLife; }),
                     st.ribbons.end());

    if (st.celebrateTimer >= st.celebrateDuration && st.ribbons.empty())
        st.celebrating = false;

    return true;
}

void BadgeShowcaseOverlay::paintBadgePin3D(juce::Graphics& g,
                                           BadgeShowcaseState& state,
                                           mimo::data::BadgeId id,
                                           juce::Rectangle<float> bounds,
                                           bool unlocked,
                                           juce::Point<float> mousePos,
                                           float spinPhase)
{
    ensureCustomBadgePngLoaded(state, id);
    const int idx = juce::jlimit(0, 5, static_cast<int>(id));
    const auto& meta = mimo::data::BadgeProgressStore::getMeta(id);

    const float side = juce::jmin(bounds.getWidth(), bounds.getHeight());
    const juce::Rectangle<float> pinBox(bounds.getCentreX() - side * 0.5f, bounds.getCentreY() - side * 0.5f, side, side);

    float tiltX = 0.0f;
    float tiltY = 0.0f;
    if (mousePos.x >= 0.0f && pinBox.expanded(36.0f).contains(mousePos))
    {
        tiltX = juce::jlimit(-1.0f, 1.0f, (mousePos.x - pinBox.getCentreX()) / (side * 0.7f));
        tiltY = juce::jlimit(-1.0f, 1.0f, (mousePos.y - pinBox.getCentreY()) / (side * 0.7f));
    }

    const float spinScaleX = std::max(0.22f, std::abs(std::cos(spinPhase)));

    // Ombra morbida da oggetto fisico
    g.setColour(juce::Colours::black.withAlpha(unlocked ? 0.30f : 0.14f));
    g.fillEllipse(pinBox.translated(2.0f - tiltX * 3.0f, 4.0f - tiltY * 2.0f).reduced(side * 0.08f));

    if (unlocked && state.customPngs[static_cast<size_t>(idx)].isValid())
    {
        juce::Graphics::ScopedSaveState gs(g);
        g.addTransform(juce::AffineTransform::scale(spinScaleX, 1.0f, pinBox.getCentreX(), pinBox.getCentreY())
                           .translated(tiltX * 2.5f, tiltY * 2.5f));
        g.drawImageWithin(state.customPngs[static_cast<size_t>(idx)],
                          static_cast<int>(pinBox.getX()), static_cast<int>(pinBox.getY()),
                          static_cast<int>(pinBox.getWidth()), static_cast<int>(pinBox.getHeight()),
                          juce::RectanglePlacement::centred, false);
        return;
    }

    juce::Graphics::ScopedSaveState gs(g);
    g.addTransform(juce::AffineTransform::scale(spinScaleX, 1.0f, pinBox.getCentreX(), pinBox.getCentreY()));

    const auto disc = pinBox.reduced(side * 0.06f);
    const juce::Colour rimTop = unlocked ? meta.rimCol.brighter(0.35f) : juce::Colour(0xFF6B7280);
    const juce::Colour rimBot = unlocked ? meta.rimCol.darker(0.38f)  : juce::Colour(0xFF374151);

    // Bordo metallico smussato 2.5D
    g.setGradientFill(juce::ColourGradient(rimTop, disc.getX() + tiltX * 14.0f, disc.getY(),
                                           rimBot, disc.getRight(), disc.getBottom(), false));
    g.fillEllipse(disc);

    // Faccia smaltata interna
    const auto face = disc.reduced(side * 0.085f).translated(tiltX * 1.4f, tiltY * 1.4f);
    const juce::Colour faceCol = unlocked ? meta.primaryCol : juce::Colour(0xFF2B313D);
    g.setGradientFill(juce::ColourGradient(faceCol.brighter(unlocked ? 0.25f : 0.08f),
                                           face.getX(), face.getY(),
                                           faceCol.darker(0.30f),
                                           face.getRight(), face.getBottom(), false));
    g.fillEllipse(face);

    // Anello incassato
    g.setColour(juce::Colours::white.withAlpha(unlocked ? 0.28f : 0.08f));
    g.drawEllipse(face.reduced(2.0f), 1.2f);

    // Emblema MiMO al centro
    drawBadgeEmblem(g, id, face, unlocked ? juce::Colours::white.withAlpha(0.95f) : juce::Colours::white.withAlpha(0.24f));

    // Riflesso speculare 3D che segue il mouse
    if (unlocked)
    {
        juce::Path clipFace;
        clipFace.addEllipse(face);
        g.reduceClipRegion(clipFace);
        const float sheenX = face.getCentreX() + tiltX * side * 0.28f - side * 0.25f;
        const float sheenY = face.getY() - side * 0.15f;
        g.setGradientFill(juce::ColourGradient(juce::Colours::white.withAlpha(0.34f), sheenX, sheenY,
                                               juce::Colours::white.withAlpha(0.0f), sheenX + side * 0.45f, face.getBottom(), false));
        g.fillEllipse(sheenX, sheenY, side * 0.72f, side * 0.56f);
    }
}

void BadgeShowcaseOverlay::paint(juce::Graphics& g, MainComponent& comp)
{
    auto& st = comp.badgeShowcase;

    // 1. Fiocchi colorati fisici a 60 FPS (sempre sopra)
    for (const auto& r : st.ribbons)
    {
        const float lifeNorm = juce::jlimit(0.0f, 1.0f, r.life / r.maxLife);
        const float alpha = (lifeNorm < 0.72f) ? 0.94f : (1.0f - (lifeNorm - 0.72f) / 0.28f) * 0.94f;
        const float flipScale = std::max(0.18f, std::abs(std::cos(r.flipPhase)));

        juce::Graphics::ScopedSaveState gs(g);
        g.addTransform(juce::AffineTransform::rotation(r.rot, r.x, r.y)
                           .scaled(flipScale, 1.0f, r.x, r.y));
        g.setColour(r.colour.withAlpha(alpha));
        g.fillRoundedRectangle(r.x - r.w * 0.5f, r.y - r.h * 0.5f, r.w, r.h, 2.0f);
    }

    // 2. Banner non bloccante di spilla appena sbloccata
    if (st.celebrating && !st.isOpen)
    {
        const float inT = juce::jlimit(0.0f, 1.0f, st.celebrateTimer / 0.35f);
        const float outT = (st.celebrateTimer > st.celebrateDuration - 0.5f)
            ? juce::jlimit(0.0f, 1.0f, (st.celebrateDuration - st.celebrateTimer) / 0.5f)
            : 1.0f;
        const float alpha = inT * outT;
        const auto& meta = mimo::data::BadgeProgressStore::getMeta(st.celebratingBadge);
        const juce::Rectangle<float> toast(static_cast<float>(comp.getWidth()) * 0.5f - 175.0f, 18.0f, 350.0f, 68.0f);

        g.setOpacity(alpha);
        ui::drawStudioPanel(g, toast, 14.0f, meta.primaryCol, 0.16f, meta.rimCol, 1.6f, 0.98f);
        const float spin = (st.celebrateTimer < 0.85f) ? (1.0f - st.celebrateTimer / 0.85f) * juce::MathConstants<float>::twoPi : 0.0f;
        paintBadgePin3D(g, st, st.celebratingBadge, { toast.getX() + 10.0f, toast.getY() + 8.0f, 52.0f, 52.0f },
                        true, st.lastMouse, spin);

        g.setColour(meta.primaryCol);
        g.setFont(juce::Font("Segoe UI", 10.0f, juce::Font::bold));
        g.drawText("SPILLA SBLOCCATA", static_cast<int>(toast.getX() + 72.0f), static_cast<int>(toast.getY() + 12.0f), 260, 14, juce::Justification::centredLeft);

        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font("Segoe UI", 14.5f, juce::Font::bold));
        g.drawText(meta.title, static_cast<int>(toast.getX() + 72.0f), static_cast<int>(toast.getY() + 28.0f), 260, 20, juce::Justification::centredLeft);

        g.setColour(MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font("Segoe UI", 10.5f, juce::Font::plain));
        g.drawText(meta.subtitle, static_cast<int>(toast.getX() + 72.0f), static_cast<int>(toast.getY() + 47.0f), 260, 16, juce::Justification::centredLeft);
        g.setOpacity(1.0f);
    }

    if (!st.isOpen)
        return;

    // 3. Bacheca Spille & Percorso
    const int w = comp.getWidth();
    const int h = comp.getHeight();
    g.setColour(juce::Colours::black.withAlpha(0.68f));
    g.fillRect(0, 0, w, h);

    const auto L = computeShowcaseLayout(w, h);
    ui::drawStudioPanel(g, L.modal, 16.0f, MiMOLookAndFeel::familyTempo, 0.06f,
                        MiMOLookAndFeel::borderSubtle, 1.5f, 1.0f);

    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font("Segoe UI", 17.5f, juce::Font::bold));
    g.drawText("LE TUE SPILLE & PERCORSO MIMO  (" + juce::String(comp.badgeStore.getUnlockedCount()) + "/6)",
               static_cast<int>(L.modal.getX() + 24.0f), static_cast<int>(L.modal.getY() + 16.0f),
               520, 24, juce::Justification::centredLeft);

    g.setColour(MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font("Segoe UI", 11.5f, juce::Font::plain));
    g.drawText(juce::String::fromUTF8("Esplora i capitoli nell'ordine che preferisci: ogni spilla riflette ci\xc3\xb2 che hai costruito."),
               static_cast<int>(L.modal.getX() + 24.0f), static_cast<int>(L.modal.getY() + 40.0f),
               620, 18, juce::Justification::centredLeft);

    ui::drawStudioPanel(g, L.closeBtn, 8.0f, MiMOLookAndFeel::crayonCherry,
                        L.closeBtn.contains(st.lastMouse) ? 0.35f : 0.16f,
                        MiMOLookAndFeel::crayonCherry.withAlpha(0.6f), 1.0f, 0.96f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font("Segoe UI", 12.0f, juce::Font::bold));
    g.drawText("X", L.closeBtn.toNearestInt(), juce::Justification::centred);

    const auto allMeta = mimo::data::BadgeProgressStore::getAllMeta();
    for (int i = 0; i < 6; ++i)
    {
        const auto& m = allMeta[static_cast<size_t>(i)];
        const bool unlocked = comp.badgeStore.isUnlocked(m.id);
        const bool hov = (st.hoveredBadgeIdx == i);
        const auto cr = L.badgeCards[i];

        ui::drawStudioPanel(g, cr, 12.0f,
                            unlocked ? m.primaryCol : MiMOLookAndFeel::inkMuted,
                            unlocked ? (hov ? 0.18f : 0.08f) : 0.04f,
                            unlocked ? m.primaryCol.withAlpha(hov ? 0.85f : 0.45f) : MiMOLookAndFeel::borderSubtle,
                            hov ? 1.5f : 1.0f, 0.96f);

        paintBadgePin3D(g, st, m.id, { cr.getCentreX() - 40.0f, cr.getY() + 10.0f, 80.0f, 80.0f },
                        unlocked, st.lastMouse, 0.0f);

        g.setColour(unlocked ? MiMOLookAndFeel::fountainInk : MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font("Segoe UI", 12.5f, juce::Font::bold));
        g.drawText(m.title, static_cast<int>(cr.getX() + 8.0f), static_cast<int>(cr.getY() + 94.0f),
                   static_cast<int>(cr.getWidth() - 16.0f), 18, juce::Justification::centred, true);

        g.setColour(unlocked ? m.primaryCol : MiMOLookAndFeel::inkMuted.withAlpha(0.75f));
        g.setFont(juce::Font("Segoe UI", 10.2f, unlocked ? juce::Font::bold : juce::Font::plain));
        g.drawText(unlocked ? m.subtitle : m.unlockHint,
                   static_cast<int>(cr.getX() + 8.0f), static_cast<int>(cr.getY() + 114.0f),
                   static_cast<int>(cr.getWidth() - 16.0f), 16, juce::Justification::centred, true);

        if (unlocked)
        {
            const auto dtIso = comp.badgeStore.getUnlockedDateIso(m.id).substring(0, 10);
            if (dtIso.isNotEmpty())
            {
                g.setColour(MiMOLookAndFeel::inkMuted);
                g.setFont(juce::Font("Segoe UI", 9.0f, juce::Font::plain));
                g.drawText(dtIso, static_cast<int>(cr.getX() + 8.0f), static_cast<int>(cr.getY() + 131.0f),
                           static_cast<int>(cr.getWidth() - 16.0f), 14, juce::Justification::centred);
            }
        }
    }

    // Avvia/Riprendi i 4 Capitoli indipendenti
    static const char* kChapTitles[4] = { "1. Suono", "2. Ritmo & Band", "3. Corpo & Voce", "4. Timeline & Live" };
    const juce::Colour kChapCols[4] = {
        MiMOLookAndFeel::familyInstrument,
        MiMOLookAndFeel::familyTempo,
        MiMOLookAndFeel::familyInput,
        MiMOLookAndFeel::familyMix
    };
    g.setColour(MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font("Segoe UI", 10.5f, juce::Font::bold));
    g.drawText("CAPITOLI GUIDATI (ORDINE LIBERO):",
               static_cast<int>(L.modal.getX() + 22.0f), static_cast<int>(L.chapterBtns[0].getY() - 18.0f),
               340, 16, juce::Justification::centredLeft);

    for (int i = 0; i < 4; ++i)
    {
        const bool done = comp.badgeStore.isChapterDone(i);
        const bool hov = L.chapterBtns[i].contains(st.lastMouse);
        ui::drawStudioPanel(g, L.chapterBtns[i], 9.0f, kChapCols[i],
                            hov ? 0.30f : (done ? 0.16f : 0.10f),
                            kChapCols[i].withAlpha(0.7f), 1.2f, 0.96f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font("Segoe UI", 11.5f, juce::Font::bold));
        const juce::String txt = juce::String(kChapTitles[i]) + (done ? juce::String::fromUTF8(" \xe2\x9c\x93") : "");
        g.drawText(txt, L.chapterBtns[i].toNearestInt(), juce::Justification::centred, true);
    }

    // Selettore Adattamento Vista
    g.setColour(MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font("Segoe UI", 10.5f, juce::Font::bold));
    g.drawText(juce::String::fromUTF8("ADATTAMENTO LIBRERIA & COMPLESSIT\xc3\x80:"),
               static_cast<int>(L.modal.getX() + 22.0f), static_cast<int>(L.adaptiveBtns[0].getY() - 18.0f),
               340, 16, juce::Justification::centredLeft);

    static const char* kAdLabels[3] = { "Essenziale", "Adattivo Auto", "Completo Pro" };
    const int curLvl = static_cast<int>(comp.badgeStore.getAdaptiveViewLevel());
    for (int i = 0; i < 3; ++i)
    {
        const bool active = (curLvl == i);
        const bool hov = L.adaptiveBtns[i].contains(st.lastMouse);
        const juce::Colour ac = active ? MiMOLookAndFeel::familyInput : MiMOLookAndFeel::inkMuted;
        ui::drawStudioPanel(g, L.adaptiveBtns[i], 8.0f, ac,
                            active ? 0.28f : (hov ? 0.14f : 0.05f),
                            ac.withAlpha(active ? 0.9f : 0.35f), active ? 1.4f : 1.0f, 0.96f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font("Segoe UI", 11.2f, active ? juce::Font::bold : juce::Font::plain));
        g.drawText(kAdLabels[i], L.adaptiveBtns[i].toNearestInt(), juce::Justification::centred);
    }

    // Azioni in basso: Manifesto & Cartelle/VST3
    ui::drawStudioPanel(g, L.manifestoBtn, 9.0f, MiMOLookAndFeel::familyEffect,
                        L.manifestoBtn.contains(st.lastMouse) ? 0.24f : 0.12f,
                        MiMOLookAndFeel::familyEffect.withAlpha(0.65f), 1.1f, 0.96f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font("Segoe UI", 11.5f, juce::Font::bold));
    g.drawText("Rivedi Manifesto (4 Poster)", L.manifestoBtn.toNearestInt(), juce::Justification::centred);

    ui::drawStudioPanel(g, L.foldersBtn, 9.0f, MiMOLookAndFeel::familyMix,
                        L.foldersBtn.contains(st.lastMouse) ? 0.24f : 0.12f,
                        MiMOLookAndFeel::familyMix.withAlpha(0.65f), 1.1f, 0.96f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.drawText("Configura Cartelle & VST3", L.foldersBtn.toNearestInt(), juce::Justification::centred);

    const juce::Colour rstCol = st.resetTutorialArmed ? MiMOLookAndFeel::alarmRed : MiMOLookAndFeel::crayonCherry;
    ui::drawStudioPanel(g, L.resetTutorialBtn, 9.0f, rstCol,
                        st.resetTutorialArmed ? 0.34f : (L.resetTutorialBtn.contains(st.lastMouse) ? 0.22f : 0.10f),
                        rstCol.withAlpha(0.70f), st.resetTutorialArmed ? 1.5f : 1.1f, 0.96f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.drawText(st.resetTutorialArmed ? "Sicuro? Riclicca per azzerare" : "Ricomincia tutorial da capo",
               L.resetTutorialBtn.toNearestInt(), juce::Justification::centred, true);
}

bool BadgeShowcaseOverlay::handleMouseDown(MainComponent& comp, const juce::Point<float>& pt)
{
    auto& st = comp.badgeShowcase;
    if (!st.isOpen)
        return false;

    const auto L = computeShowcaseLayout(comp.getWidth(), comp.getHeight());
    if (L.closeBtn.contains(pt) || !L.modal.contains(pt))
    {
        close(comp);
        return true;
    }

    for (int i = 0; i < 4; ++i)
    {
        if (L.chapterBtns[i].contains(pt))
        {
            close(comp);
            OnboardingController::startOrResumeChapter(comp, static_cast<OnboardingChapter>(i), true);
            return true;
        }
    }

    for (int i = 0; i < 3; ++i)
    {
        if (L.adaptiveBtns[i].contains(pt))
        {
            comp.badgeStore.setAdaptiveViewLevel(static_cast<mimo::data::AdaptiveViewLevel>(i));
            comp.saveSettings();
            comp.repaint();
            return true;
        }
    }

    if (L.manifestoBtn.contains(pt))
    {
        close(comp);
        ManifestoPosterView::open(comp, false, 0);
        return true;
    }

    if (L.foldersBtn.contains(pt))
    {
        st.resetTutorialArmed = false;
        close(comp);
        comp.libraryModalOpen = true;
        comp.repaint();
        return true;
    }

    if (L.resetTutorialBtn.contains(pt))
    {
        if (st.resetTutorialArmed)
        {
            st.resetTutorialArmed = false;
            close(comp);
            OnboardingController::resetAndRestartTutorial(comp);
        }
        else
        {
            st.resetTutorialArmed = true;
            comp.repaint();
        }
        return true;
    }

    st.resetTutorialArmed = false;
    return true;
}

bool BadgeShowcaseOverlay::handleMouseMove(MainComponent& comp, const juce::Point<float>& pt)
{
    auto& st = comp.badgeShowcase;
    st.lastMouse = pt;
    if (!st.isOpen)
        return false;

    const auto L = computeShowcaseLayout(comp.getWidth(), comp.getHeight());
    int newHovBadge = -1;
    for (int i = 0; i < 6; ++i)
        if (L.badgeCards[i].contains(pt)) { newHovBadge = i; break; }
    st.hoveredBadgeIdx = newHovBadge;

    bool interactive = L.closeBtn.contains(pt) || L.manifestoBtn.contains(pt) || L.foldersBtn.contains(pt) || L.resetTutorialBtn.contains(pt);
    for (int i = 0; i < 4 && !interactive; ++i)
        if (L.chapterBtns[i].contains(pt)) interactive = true;
    for (int i = 0; i < 3 && !interactive; ++i)
        if (L.adaptiveBtns[i].contains(pt)) interactive = true;

    comp.setMouseCursor(interactive ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    comp.repaint();
    return true;
}

bool BadgeShowcaseOverlay::handleKeyPressed(MainComponent& comp, const juce::KeyPress& key)
{
    if (!comp.badgeShowcase.isOpen)
        return false;
    if (key == juce::KeyPress::escapeKey || key.getKeyCode() == juce::KeyPress::F1Key)
    {
        close(comp);
        return true;
    }
    return true;
}

} // namespace mimo
