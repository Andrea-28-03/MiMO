#include "LiveAlbumView.h"
#include "MainComponent.h"
#include "BottomDock.h"
#include "MiMOLookAndFeel.h"
#include "StudioUiPrimitives.h"
#include "OnboardingController.h"
#include "../Devices/RockPiMacroBridge.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace mimo
{

namespace
{

std::array<juce::Colour, 5> getSlotFamilyPalette() noexcept
{
    return {
        MiMOLookAndFeel::familyInstrument,
        MiMOLookAndFeel::familyInput,
        MiMOLookAndFeel::familyTempo,
        MiMOLookAndFeel::familyMix,
        MiMOLookAndFeel::familyEffect
    };
}

juce::Colour colourForPolaroidEngine(const juce::String& engineType) noexcept
{
    if (engineType == "faust")  return MiMOLookAndFeel::familyEffect;
    if (engineType == "hybrid") return MiMOLookAndFeel::familyMix;
    if (engineType == "sfizz")  return MiMOLookAndFeel::familyInstrument;
    return MiMOLookAndFeel::familyTempo;
}

juce::Colour colourForLiveFilter(int idx) noexcept
{
    if (idx == 1) return MiMOLookAndFeel::familyInstrument;
    if (idx == 2) return MiMOLookAndFeel::familyEffect;
    return MiMOLookAndFeel::familyTempo;
}

struct LiveLayout
{
    juce::Rectangle<float> headerRect, albumBox, albumTopBar, filterRail, albumGridRect, scrollTrack, emptyResetBtn;
    juce::Rectangle<float> filterBtns[3];

    static LiveLayout build(int w, int h) noexcept
    {
        LiveLayout l;
        const float fw = static_cast<float>(w);
        const float fh = static_cast<float>(h);

        l.headerRect = { 24.0f, 12.0f, juce::jmax(480.0f, fw - 48.0f), 46.0f };
        l.albumBox = { 24.0f, 64.0f, juce::jmax(480.0f, fw - 48.0f), juce::jmax(180.0f, fh - 324.0f) };
        l.albumTopBar = { l.albumBox.getX() + 14.0f, l.albumBox.getY() + 8.0f, l.albumBox.getWidth() - 28.0f, 34.0f };

        const float railW = juce::jmin(282.0f, l.albumTopBar.getWidth() * 0.42f);
        l.filterRail = { l.albumTopBar.getRight() - railW, l.albumTopBar.getY() + 3.0f, railW, 28.0f };

        const float innerW = l.filterRail.getWidth() - 6.0f;
        const float w0 = innerW * 0.27f, w1 = innerW * 0.35f, w2 = innerW - w0 - w1;
        const float fy = l.filterRail.getY() + 3.0f, fhBtn = l.filterRail.getHeight() - 6.0f;
        l.filterBtns[0] = { l.filterRail.getX() + 3.0f, fy, w0, fhBtn };
        l.filterBtns[1] = { l.filterBtns[0].getRight(), fy, w1, fhBtn };
        l.filterBtns[2] = { l.filterBtns[1].getRight(), fy, w2, fhBtn };

        l.albumGridRect = { l.albumBox.getX() + 14.0f, l.albumBox.getY() + 48.0f,
                            l.albumBox.getWidth() - 28.0f, juce::jmax(80.0f, l.albumBox.getHeight() - 56.0f) };
        l.scrollTrack = { l.albumBox.getRight() - 10.0f, l.albumGridRect.getY() + 4.0f,
                          4.0f, juce::jmax(20.0f, l.albumGridRect.getHeight() - 8.0f) };
        l.emptyResetBtn = { l.albumGridRect.getCentreX() - 96.0f, l.albumGridRect.getCentreY() + 16.0f, 192.0f, 32.0f };
        return l;
    }
};

struct AlbumCardPos
{
    int albumIndex = -1;
    juce::Rectangle<float> rect;
};

void collectFilteredCards(const LiveLayout& lay, const std::vector<PolaroidItem>& album,
                          const juce::String& filterEngine, float scrollY,
                          std::vector<AlbumCardPos>& outCards, float& outContentH)
{
    outCards.clear();
    // Proporzioni classiche Polaroid (1 : 1.225 -> 178 x 218)
    const float cardW = 178.0f, cardH = 218.0f, gapX = 16.0f, gapY = 16.0f;
    const float availW = juce::jmax(cardW, lay.albumGridRect.getWidth() - 10.0f);
    const int cols = juce::jmax(1, static_cast<int>((availW + gapX) / (cardW + gapX)));

    int visibleIdx = 0, maxRow = -1;
    for (size_t i = 0; i < album.size(); ++i)
    {
        const auto& pol = album[i];
        if (filterEngine == "sfizz" && pol.engineType != "sfizz" && pol.engineType != "hybrid") continue;
        if (filterEngine == "faust" && pol.engineType != "faust" && pol.engineType != "hybrid") continue;

        const int col = visibleIdx % cols, row = visibleIdx / cols;
        maxRow = row;
        outCards.push_back({ static_cast<int>(i),
                             { lay.albumGridRect.getX() + static_cast<float>(col) * (cardW + gapX),
                               lay.albumGridRect.getY() + static_cast<float>(row) * (cardH + gapY) - scrollY,
                               cardW, cardH } });
        ++visibleIdx;
    }
    outContentH = (maxRow >= 0) ? (static_cast<float>(maxRow + 1) * (cardH + gapY)) : 0.0f;
}

int activeFilterIndexFromEngine(const juce::String& engine) noexcept
{
    if (engine == "sfizz") return 1;
    if (engine == "faust") return 2;
    return 0;
}

} // namespace

juce::Rectangle<float> LiveAlbumView::getFilterPillBounds(const MainComponent& comp, int filterIdx) noexcept
{
    return LiveLayout::build(comp.getWidth(), comp.getHeight()).filterBtns[juce::jlimit(0, 2, filterIdx)];
}

void LiveAlbumView::paintPolaroidOverlay(juce::Graphics& g, MainComponent& comp)
{
    g.fillAll(juce::Colours::black.withAlpha(MiMOLookAndFeel::isDarkMode ? 0.58f : 0.36f));

    const auto card = comp.getPolaroidCardBounds(); // 336 x 412 (proporzione reale Polaroid 1 : 1.226)
    ui::drawPolaroidPaper(g, card, 6.0f, MiMOLookAndFeel::familyTempo.withAlpha(0.85f), 2.0f, 1.55f);

    // Barra progresso countdown discreta sul bordo superiore della Polaroid
    if (!comp.polaroidHasTyped)
    {
        const float frac = juce::jlimit(0.0f, 1.0f, static_cast<float>(comp.polaroidCountdownTicks) / 18.0f);
        const juce::Rectangle<float> track(card.getX() + 18.0f, card.getY() + 8.0f, card.getWidth() - 36.0f, 3.5f);
        g.setColour(juce::Colour(0xffD6D0C4));
        g.fillRoundedRectangle(track, 1.75f);
        g.setColour(MiMOLookAndFeel::familyTempo);
        g.fillRoundedRectangle(track.withWidth(track.getWidth() * frac), 1.75f);
    }

    // Finestra fotografica quadrata SX-70/600 (300 x 276) con bordi laterali/superiore uniformi da 18px
    const juce::Rectangle<float> photoArea(card.getX() + 18.0f, card.getY() + 18.0f, card.getWidth() - 36.0f, 276.0f);
    ui::drawPolaroidPhotoWell(g, photoArea, comp.pendingPolaroid.previewImage);

    if (!comp.polaroidHasTyped)
    {
        const int secs = std::max(1, (comp.polaroidCountdownTicks + 5) / 6);
        const juce::Rectangle<float> tb(photoArea.getRight() - 138.0f, photoArea.getBottom() - 28.0f, 130.0f, 22.0f);
        g.setColour(juce::Colour(0xff14161D).withAlpha(0.84f));
        g.fillRoundedRectangle(tb, 6.0f);
        g.setColour(MiMOLookAndFeel::familyTempo);
        g.drawRoundedRectangle(tb, 6.0f, 1.0f);
        g.setColour(juce::Colours::white);
        g.setFont(juce::Font(10.8f, juce::Font::bold));
        g.drawText("Salvo tra " + juce::String(secs) + "s...", tb.toNearestInt(), juce::Justification::centred);
    }

    // Ampio mento inferiore Polaroid con scritta a pennarello a mano
    const juce::Rectangle<float> chinTitle(card.getX() + 18.0f, photoArea.getBottom() + 8.0f, card.getWidth() - 36.0f, 38.0f);
    ui::drawMarkerHandwriting(g, chinTitle, comp.pendingPolaroid.title + "|", 24.0f, juce::Colour(0xff181B24), -0.018f);

    g.setColour(juce::Colour(0xff5C6374));
    g.setFont(juce::Font(10.8f, juce::Font::plain));
    g.drawText(comp.polaroidHasTyped
                   ? "Premi INVIO o clicca fuori per archiviare nell'Album"
                   : "Digita il nome a pennarello o assegna a uno Slot 1-5",
               static_cast<int>(card.getX() + 14), static_cast<int>(chinTitle.getBottom() + 2.0f),
               static_cast<int>(card.getWidth() - 28), 18, juce::Justification::centred, true);

    const auto slotCols = getSlotFamilyPalette();
    const float btnW = (card.getWidth() - 36.0f - 24.0f) / 5.0f;
    for (int i = 0; i < 5; ++i)
    {
        const juce::Rectangle<float> sb(card.getX() + 18.0f + static_cast<float>(i) * (btnW + 6.0f),
                                        card.getBottom() - 42.0f, btnW, 28.0f);
        const auto sc = slotCols[static_cast<size_t>(i)];
        ui::drawContrastPill(g, sb, 7.0f, sc, "S" + juce::String(i + 1), 11.5f);
    }
}

void LiveAlbumView::paintLiveAlbumView(juce::Graphics& g, MainComponent& comp)
{
    const int w = comp.getWidth(), h = comp.getHeight();
    const bool dark = MiMOLookAndFeel::isDarkMode;
    const auto slotColours = getSlotFamilyPalette();
    const auto lay = LiveLayout::build(w, h);
    const auto tSnap = comp.audioEngine.getGlobalTransport().getSnapshot();

    // 1. Studio Header Live (layout adattivo anti-collisione)
    {
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(18.5f, juce::Font::bold));
        g.drawText("LIVE PERFORMANCE", static_cast<int>(lay.headerRect.getX()), static_cast<int>(lay.headerRect.getY()),
                   195, 24, juce::Justification::centredLeft);

        static const char* kKeys[12] = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
        static const char* kScales[6] = { "Maj", "Min", "Dor", "Pent", "Blues", "Chrom" };
        const juce::String telText = juce::String(static_cast<int>(std::round(tSnap.bpm))) + " BPM  |  "
                                     + juce::String(tSnap.timeSigNum) + "/" + juce::String(tSnap.timeSigDen) + "  |  "
                                     + kKeys[juce::jlimit(0, 11, tSnap.projectKeyRoot)] + " "
                                     + kScales[juce::jlimit(0, 5, tSnap.projectScaleIdx)];
        const juce::Rectangle<float> telPill(lay.headerRect.getX() + 196.0f, lay.headerRect.getY() + 1.0f, 178.0f, 24.0f);
        ui::drawStudioPanel(g, telPill, 8.0f, MiMOLookAndFeel::familyTempo, 0.14f,
                            MiMOLookAndFeel::familyTempo.withAlpha(0.55f), 1.1f, 0.4f);
        ui::drawStatusDot(g, { telPill.getX() + 12.0f, telPill.getCentreY() }, 3.5f,
                          MiMOLookAndFeel::familyTempo, tSnap.playing ? tSnap.beatGlow : 0.0f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(10.8f, juce::Font::bold));
        g.drawText(telText, telPill.withTrimmedLeft(20.0f).reduced(2.0f, 0.0f).toNearestInt(), juce::Justification::centredLeft, true);

        g.setColour(MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font(11.5f, juce::Font::plain));
        g.drawText("Switch istantaneo <1ms | Tasti 1-5 per suonare, Hold 1s per modifica Studio.",
                   static_cast<int>(lay.headerRect.getX()), static_cast<int>(lay.headerRect.getY() + 26.0f),
                   520, 18, juce::Justification::centredLeft, true);

        float rx = lay.headerRect.getRight();
        const juce::Rectangle<float> helpPill(rx - 252.0f, lay.headerRect.getY() + 1.0f, 252.0f, 24.0f);
        ui::drawRecessedRail(g, helpPill, 8.0f);
        g.setColour(MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font(10.3f, juce::Font::plain));
        g.drawText("1-5 Scena | Spazio Looper | Dx Clear", helpPill.toNearestInt(), juce::Justification::centred, true);
        rx = helpPill.getX() - 8.0f;

        const auto liteRep = RockPiMacroBridge::inspectStandaloneCompatibility(comp.nodes);
        const juce::Colour liteCol = liteRep.standaloneReady ? MiMOLookAndFeel::familyMix : MiMOLookAndFeel::familyTempo;
        const juce::Rectangle<float> litePill(rx - 148.0f, lay.headerRect.getY() + 1.0f, 148.0f, 24.0f);
        if (litePill.getX() > telPill.getRight() + 10.0f)
        {
            ui::drawStudioPanel(g, litePill, 8.0f, liteCol, 0.14f, liteCol.withAlpha(0.60f), 1.1f, 0.4f);
            ui::drawStatusDot(g, { litePill.getX() + 11.0f, litePill.getCentreY() }, 3.2f, liteCol, 0.25f);
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(10.2f, juce::Font::bold));
            g.drawText(liteRep.getBadgeText(), litePill.withTrimmedLeft(18.0f).reduced(4.0f, 0.0f).toNearestInt(), juce::Justification::centredLeft, true);
            rx = litePill.getX() - 8.0f;
        }

        const juce::Rectangle<float> rockPill(rx - 118.0f, lay.headerRect.getY() + 1.0f, 118.0f, 24.0f);
        if (rockPill.getX() > telPill.getRight() + 10.0f)
        {
            ui::drawStudioPanel(g, rockPill, 8.0f, MiMOLookAndFeel::familyMix, 0.14f,
                                MiMOLookAndFeel::familyMix.withAlpha(0.60f), 1.1f, 0.4f);
            ui::drawStatusDot(g, { rockPill.getX() + 11.0f, rockPill.getCentreY() }, 3.2f, MiMOLookAndFeel::familyMix, 0.35f);
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(10.2f, juce::Font::bold));
            g.drawText("Rock Pi I2C", rockPill.withTrimmedLeft(18.0f).reduced(2.0f, 0.0f).toNearestInt(), juce::Justification::centredLeft, true);
        }

        const auto unifiedMacros = RockPiMacroBridge::collectUnifiedMacros(comp.nodes);
        const float macroAvail = lay.headerRect.getRight() - (lay.headerRect.getX() + 530.0f);
        if (!unifiedMacros.empty() && macroAvail >= 220.0f)
        {
            const int count = juce::jmin(8, static_cast<int>(unifiedMacros.size()));
            const float chipW = juce::jmin(62.0f, (macroAvail - static_cast<float>(count - 1) * 4.0f) / static_cast<float>(count));
            float mx = lay.headerRect.getRight() - (static_cast<float>(count) * (chipW + 4.0f) - 4.0f);
            for (int mi = 0; mi < count; ++mi)
            {
                const auto& ms = unifiedMacros[static_cast<size_t>(mi)];
                const juce::Rectangle<float> mr(mx, lay.headerRect.getY() + 28.0f, chipW, 17.0f);
                ui::drawRecessedRail(g, mr, 5.0f, ms.colour.withAlpha(0.45f), 1.0f);
                ui::drawStatusDot(g, { mr.getX() + 7.0f, mr.getCentreY() }, 2.4f, ms.colour);
                g.setColour(MiMOLookAndFeel::inkMuted);
                g.setFont(juce::Font(8.8f, juce::Font::bold));
                g.drawText("M" + juce::String(ms.index + 1) + " " + ms.label,
                           mr.withTrimmedLeft(12.0f).reduced(2.0f, 0.0f).toNearestInt(), juce::Justification::centredLeft, true);
                mx += chipW + 4.0f;
            }
        }
    }

    // 2. Pannello Album delle Polaroid
    ui::drawStudioPanel(g, lay.albumBox, 16.0f, juce::Colours::transparentBlack, 0.0f, juce::Colours::transparentBlack, 1.2f, 0.85f);

    float contentH = 0.0f;
    std::vector<AlbumCardPos> cards;
    collectFilteredCards(lay, comp.photoAlbum, comp.filterEngine, comp.liveAlbumScrollY, cards, contentH);
    const float maxScroll = juce::jmax(0.0f, contentH - lay.albumGridRect.getHeight());
    comp.liveAlbumTargetScrollY = juce::jlimit(0.0f, maxScroll, comp.liveAlbumTargetScrollY);
    comp.liveAlbumScrollY = juce::jlimit(0.0f, maxScroll, comp.liveAlbumScrollY);

    {
        ui::drawCameraIcon(g, { lay.albumTopBar.getX(), lay.albumTopBar.getCentreY() - 9.0f, 18.0f, 18.0f }, MiMOLookAndFeel::familyTempo);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(13.5f, juce::Font::bold));
        g.drawText("ALBUM DELLE SCENE", static_cast<int>(lay.albumTopBar.getX() + 24.0f),
                   static_cast<int>(lay.albumTopBar.getY()), 160, static_cast<int>(lay.albumTopBar.getHeight()), juce::Justification::centredLeft);

        const juce::String countTxt = (cards.size() == comp.photoAlbum.size())
                                          ? (juce::String(cards.size()) + " scene")
                                          : (juce::String(cards.size()) + " / " + juce::String(comp.photoAlbum.size()));
        const juce::Rectangle<float> cntBadge(lay.albumTopBar.getX() + 184.0f, lay.albumTopBar.getCentreY() - 10.0f, 76.0f, 20.0f);
        ui::drawRecessedRail(g, cntBadge, 7.0f);
        g.setColour(MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font(10.0f, juce::Font::bold));
        g.drawText(countTxt, cntBadge.toNearestInt(), juce::Justification::centred);

        if (comp.selectedAlbumIndex >= 0 && comp.selectedAlbumIndex < static_cast<int>(comp.photoAlbum.size()))
        {
            const float selW = juce::jmin(340.0f, lay.filterRail.getX() - cntBadge.getRight() - 18.0f);
            if (selW > 110.0f)
            {
                const juce::Rectangle<float> selBadge(cntBadge.getRight() + 10.0f, lay.albumTopBar.getCentreY() - 11.0f, selW, 22.0f);
                ui::drawStudioPanel(g, selBadge, 8.0f, MiMOLookAndFeel::familyTempo, 0.20f, MiMOLookAndFeel::familyTempo.withAlpha(0.8f), 1.2f, 0.35f);
                g.setColour(MiMOLookAndFeel::fountainInk);
                g.setFont(juce::Font(10.8f, juce::Font::bold));
                g.drawText("Clicca uno Slot 1-5 per assegnare: " + comp.photoAlbum[static_cast<size_t>(comp.selectedAlbumIndex)].title,
                           selBadge.reduced(8.0f, 0.0f).toNearestInt(), juce::Justification::centredLeft, true);
            }
        }

        ui::drawRecessedRail(g, lay.filterRail, 9.0f);
        const int activeFi = activeFilterIndexFromEngine(comp.filterEngine);
        const auto targetPill = lay.filterBtns[activeFi];
        if (!comp.liveFilterAnimInit || std::abs(comp.liveFilterAnimX - targetPill.getX()) > 400.0f)
        {
            comp.liveFilterAnimX = targetPill.getX();
            comp.liveFilterAnimW = targetPill.getWidth();
            comp.liveFilterAnimInit = true;
        }
        ui::drawSlidingPill(g, { comp.liveFilterAnimX, targetPill.getY(), comp.liveFilterAnimW, targetPill.getHeight() },
                            colourForLiveFilter(activeFi), 7.0f);

        const char* filterLabels[3] = { "Tutti", "Sfizz", "Faust" };
        for (int fi = 0; fi < 3; ++fi)
        {
            const auto& fb = lay.filterBtns[fi];
            const bool isAct = (activeFi == fi);
            if (!isAct && comp.liveHoveredFilterIndex == fi)
            {
                g.setColour(colourForLiveFilter(fi).withAlpha(dark ? 0.14f : 0.16f));
                g.fillRoundedRectangle(fb, 7.0f);
            }
            g.setColour(isAct ? MiMOLookAndFeel::fountainInk : MiMOLookAndFeel::inkMuted);
            g.setFont(juce::Font(11.0f, isAct ? juce::Font::bold : juce::Font::plain));
            g.drawText(filterLabels[fi], fb.toNearestInt(), juce::Justification::centred);
        }
    }

    if (cards.empty())
    {
        ui::drawFilterIcon(g, { lay.albumGridRect.getCentreX() - 14.0f, lay.albumGridRect.getCentreY() - 48.0f, 28.0f, 28.0f }, MiMOLookAndFeel::inkMuted);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(13.5f, juce::Font::bold));
        g.drawText("Nessuna scena corrisponde al filtro corrente",
                   lay.albumGridRect.withHeight(24.0f).withY(lay.albumGridRect.getCentreY() - 14.0f).toNearestInt(),
                   juce::Justification::centred, true);

        const bool rstHov = comp.liveHoveredEmptyReset;
        ui::drawStudioPanel(g, lay.emptyResetBtn, 9.0f, MiMOLookAndFeel::familyTempo, rstHov ? 0.24f : 0.14f,
                            MiMOLookAndFeel::familyTempo.withAlpha(0.80f), 1.3f, rstHov ? 0.9f : 0.45f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(11.5f, juce::Font::bold));
        g.drawText("Mostra tutte le scene", lay.emptyResetBtn.toNearestInt(), juce::Justification::centred);
    }
    else
    {
        juce::Graphics::ScopedSaveState clipGuard(g);
        g.reduceClipRegion(lay.albumGridRect.toNearestInt());

        for (const auto& c : cards)
        {
            if (c.rect.getBottom() < lay.albumGridRect.getY() - 6.0f || c.rect.getY() > lay.albumGridRect.getBottom() + 6.0f)
                continue;

            const auto& pol = comp.photoAlbum[static_cast<size_t>(c.albumIndex)];
            const bool isSelected = (comp.selectedAlbumIndex == c.albumIndex);
            const bool isHovered = (comp.liveHoveredAlbumIndex == c.albumIndex);
            const juce::Colour engCol = colourForPolaroidEngine(pol.engineType);
            const auto drawR = isHovered ? c.rect.translated(0.0f, -4.0f) : c.rect;

            juce::Graphics::ScopedSaveState cardRot(g);
            const float baseTilt = (c.albumIndex % 2 == 0 ? -0.008f : 0.008f);
            g.addTransform(juce::AffineTransform::rotation(isHovered ? -0.016f : baseTilt, drawR.getCentreX(), drawR.getCentreY()));

            const juce::Colour frameBorder = isSelected ? engCol
                                           : (isHovered ? engCol.withAlpha(0.85f) : juce::Colour(0xffCFC8B8));
            ui::drawPolaroidPaper(g, drawR, 5.0f, frameBorder,
                                  isSelected ? 2.2f : (isHovered ? 1.6f : 1.1f),
                                  isHovered ? 1.45f : (isSelected ? 1.2f : 0.75f));

            // Finestra fotografica quadrata SX-70/600 (158 x 146) con bordi uniformi 10px
            const juce::Rectangle<float> pPhoto(drawR.getX() + 10.0f, drawR.getY() + 10.0f, drawR.getWidth() - 20.0f, 146.0f);
            ui::drawPolaroidPhotoWell(g, pPhoto, pol.previewImage);
            if (!pol.previewImage.isValid())
                ui::drawMiniPatchSketch(g, pPhoto, engCol);

            ui::drawContrastPill(g, { pPhoto.getX() + 6.0f, pPhoto.getY() + 6.0f, 52.0f, 16.0f }, 4.5f,
                                 engCol, pol.engineType.toUpperCase(), 8.8f);
            if (isSelected)
            {
                const juce::Rectangle<float> selPill(pPhoto.getRight() - 58.0f, pPhoto.getY() + 6.0f, 52.0f, 16.0f);
                g.setColour(juce::Colour(0xff14161D).withAlpha(0.88f));
                g.fillRoundedRectangle(selPill, 4.5f);
                g.setColour(MiMOLookAndFeel::familyTempo);
                g.setFont(juce::Font(8.4f, juce::Font::bold));
                g.drawText("ATTIVA", selPill.toNearestInt(), juce::Justification::centred);
            }

            // Ampio mento inferiore Polaroid (~52px) con nome scritto a pennarello a mano
            const juce::String polTitle = pol.title.isNotEmpty() ? pol.title : (pol.autoName.isNotEmpty() ? pol.autoName : "Scena Studio");
            const juce::Rectangle<float> chinTitle(drawR.getX() + 8.0f, pPhoto.getBottom() + 6.0f, drawR.getWidth() - 16.0f, 26.0f);
            ui::drawMarkerHandwriting(g, chinTitle, polTitle, 15.0f, juce::Colour(0xff181B24), -0.022f);

            g.setColour(juce::Colour(0xff5C6374));
            g.setFont(juce::Font(9.5f, juce::Font::plain));
            g.drawText(pol.timestamp + " | " + juce::String(pol.nodeCount) + " nodi | " + juce::String(pol.cableCount) + " cavi",
                       static_cast<int>(drawR.getX() + 10.0f), static_cast<int>(drawR.getBottom() - 22.0f),
                       static_cast<int>(drawR.getWidth() - 20.0f), 14, juce::Justification::centred, true);
        }

        ui::drawScrollbarThumb(g, lay.scrollTrack, comp.liveAlbumScrollY, contentH, lay.albumGridRect.getHeight());
    }

    // 3. I 5 Performance Scene Slots (60-30-10 Studio Console Cards)
    {
        const float pulseNorm = 0.5f + 0.5f * std::sin(comp.livePulsePhase);
        for (int i = 0; i < 5; ++i)
        {
            auto slotBox = BottomDock::getSlotBounds(i, w, h, comp.activeTab).translated(0.0f, -4.0f * comp.liveSlotHoverAnim[i]);
            if (comp.snappedSlotIndex == i && comp.snapAnimScale > 1.01f)
            {
                const float dw = slotBox.getWidth() * (comp.snapAnimScale - 1.0f);
                const float dh = slotBox.getHeight() * (comp.snapAnimScale - 1.0f);
                slotBox.expand(dw * 0.5f, dh * 0.5f);
            }

            const bool isActive = (comp.activeSceneSlot == i);
            const bool assigned = comp.sceneSlots[i].isValid;
            const bool isHover = (comp.hoveredSlotIndex == i);
            const juce::Colour slotCol = slotColours[static_cast<size_t>(i)];

            if (isActive && assigned)
            {
                g.setColour(slotCol.withAlpha(0.14f + 0.14f * (tSnap.playing ? tSnap.beatGlow : pulseNorm * 0.5f)));
                g.fillRoundedRectangle(slotBox.expanded(4.0f, 3.0f), 17.0f);
            }

            ui::drawStudioPanel(g, slotBox, 14.0f,
                                (assigned || isHover) ? slotCol : juce::Colours::transparentBlack,
                                isActive ? (dark ? 0.15f : 0.17f) : (isHover ? (dark ? 0.08f : 0.10f) : 0.0f),
                                isActive ? slotCol : (isHover ? slotCol.withAlpha(0.75f) : juce::Colours::transparentBlack),
                                isActive ? 2.1f : (isHover ? 1.5f : 1.15f),
                                0.85f + 0.55f * comp.liveSlotHoverAnim[i] + (isActive ? 0.25f : 0.0f));
            ui::drawClippedTopBar(g, slotBox, 14.0f, slotCol.withAlpha(assigned ? 0.95f : 0.45f), 4.5f);

            // Proporzioni reali Polaroid (1 : 1.22) inserita dentro l'alloggiamento del tasto Scena
            const float polW = juce::jlimit(92.0f, 114.0f, slotBox.getWidth() * 0.52f);
            const float polH = juce::jmin(136.0f, polW * 1.22f);
            const juce::Rectangle<float> miniPol(slotBox.getX() + 11.0f, slotBox.getY() + 13.0f, polW, polH);

            const float infoX = miniPol.getRight() + 10.0f;
            const float infoW = juce::jmax(36.0f, slotBox.getRight() - 10.0f - infoX);

            // Keycap numerico [1..5] in alto a destra accanto alla Polaroid
            const juce::Rectangle<float> numBadge(slotBox.getRight() - 36.0f, slotBox.getY() + 14.0f, 26.0f, 26.0f);
            g.setColour(slotCol);
            g.fillEllipse(numBadge);
            g.setColour(ui::contrastTextOn(slotCol));
            g.setFont(juce::Font(13.5f, juce::Font::bold));
            g.drawText(juce::String(i + 1), numBadge.toNearestInt(), juce::Justification::centred);

            if (assigned)
            {
                const auto& slotPol = comp.sceneSlots[i];
                const juce::Colour engCol = colourForPolaroidEngine(slotPol.engineType);
                const juce::String slotTitle = slotPol.title.isNotEmpty()
                                                   ? slotPol.title
                                                   : (slotPol.autoName.isNotEmpty() ? slotPol.autoName : ("Scena " + juce::String(i + 1)));

                // Alloggiamento incassato da cui emerge fisicamente la Polaroid
                ui::drawRecessedRail(g, miniPol.expanded(2.5f), 6.0f,
                                     isActive ? slotCol.withAlpha(0.55f) : MiMOLookAndFeel::borderSubtle.withAlpha(0.5f), 1.0f);

                {
                    juce::Graphics::ScopedSaveState pRot(g);
                    const float tilt = isHover ? -0.025f : (isActive ? 0.0f : -0.014f);
                    g.addTransform(juce::AffineTransform::rotation(tilt, miniPol.getCentreX(), miniPol.getCentreY()));
                    ui::drawPolaroidPaper(g, miniPol, 4.0f, isActive ? slotCol : juce::Colour(0xffCFC8B8),
                                          isActive ? 1.8f : 1.1f, isActive || isHover ? 1.25f : 0.75f);

                    const float pad = 6.5f;
                    const float photoH = polH * 0.63f;
                    const juce::Rectangle<float> photoR(miniPol.getX() + pad, miniPol.getY() + pad,
                                                        polW - pad * 2.0f, photoH);
                    ui::drawPolaroidPhotoWell(g, photoR, slotPol.previewImage);
                    if (!slotPol.previewImage.isValid())
                        ui::drawMiniPatchSketch(g, photoR, engCol);

                    const juce::Rectangle<float> chinR(miniPol.getX() + 4.0f, photoR.getBottom() + 2.0f,
                                                       polW - 8.0f, miniPol.getBottom() - photoR.getBottom() - 4.0f);
                    ui::drawMarkerHandwriting(g, chinR, slotTitle, 11.6f, juce::Colour(0xff181B24), -0.020f);
                }

                // Colonna destra: badge ON AIR, famiglia motore & statistiche patch
                float ry = numBadge.getBottom() + 8.0f;
                if (isActive && infoW >= 46.0f)
                {
                    const juce::Rectangle<float> onAir(infoX, ry, juce::jmin(infoW, 74.0f), 19.0f);
                    g.setColour(MiMOLookAndFeel::familyMix.withAlpha(dark ? 0.22f : 0.26f));
                    g.fillRoundedRectangle(onAir, 6.5f);
                    g.setColour(MiMOLookAndFeel::familyMix.withAlpha(0.80f));
                    g.drawRoundedRectangle(onAir, 6.5f, 1.0f);
                    ui::drawStatusDot(g, { onAir.getX() + 9.0f, onAir.getCentreY() }, 3.0f,
                                      MiMOLookAndFeel::crayonCherry, tSnap.playing ? tSnap.beatGlow : pulseNorm);
                    g.setColour(MiMOLookAndFeel::fountainInk);
                    g.setFont(juce::Font(8.8f, juce::Font::bold));
                    g.drawText("ON AIR", onAir.withTrimmedLeft(13.0f).toNearestInt(), juce::Justification::centred);
                    ry += 24.0f;
                }

                if (infoW >= 46.0f)
                {
                    ui::drawContrastPill(g, { infoX, ry, juce::jmin(infoW, 56.0f), 16.0f }, 4.5f,
                                         engCol, slotPol.engineType.toUpperCase(), 8.5f);
                    ry += 21.0f;

                    g.setColour(MiMOLookAndFeel::inkMuted);
                    g.setFont(juce::Font(9.8f, juce::Font::plain));
                    g.drawText(juce::String(slotPol.nodeCount) + " nodi", static_cast<int>(infoX), static_cast<int>(ry),
                               static_cast<int>(infoW), 14, juce::Justification::centredLeft, true);
                    g.drawText(juce::String(slotPol.cableCount) + " cavi", static_cast<int>(infoX), static_cast<int>(ry + 14.0f),
                               static_cast<int>(infoW), 14, juce::Justification::centredLeft, true);
                }
            }
            else
            {
                // Sagoma Polaroid vuota incassata (stesse proporzioni 1 : 1.22)
                ui::drawRecessedRail(g, miniPol, 5.0f,
                                     isHover ? slotCol.withAlpha(0.75f) : MiMOLookAndFeel::borderSubtle.withAlpha(0.65f), 1.2f);
                ui::drawPlusIcon(g, miniPol.withSizeKeepingCentre(20.0f, 20.0f),
                                 isHover ? slotCol : MiMOLookAndFeel::inkMuted.withAlpha(0.65f));

                if (infoW >= 46.0f)
                {
                    g.setColour(MiMOLookAndFeel::fountainInk);
                    g.setFont(juce::Font(11.5f, juce::Font::bold));
                    g.drawText("Slot " + juce::String(i + 1), static_cast<int>(infoX), static_cast<int>(numBadge.getBottom() + 8.0f),
                               static_cast<int>(infoW), 16, juce::Justification::centredLeft, true);
                    g.setColour(MiMOLookAndFeel::inkMuted);
                    g.setFont(juce::Font(9.5f, juce::Font::plain));
                    g.drawFittedText("Trascina Polaroid", static_cast<int>(infoX), static_cast<int>(numBadge.getBottom() + 26.0f),
                                     static_cast<int>(infoW), 28, juce::Justification::topLeft, 2);
                }
            }

            const juce::Rectangle<float> footR(slotBox.getX() + 11.0f, slotBox.getBottom() - 25.0f, slotBox.getWidth() - 22.0f, 16.0f);
            if (comp.holdSlotIndex == i && comp.holdProgress > 0.02f)
            {
                const auto bar = footR.withHeight(6.0f).withCentre(footR.getCentre());
                ui::drawRecessedRail(g, bar, 3.0f);
                g.setColour(slotCol);
                g.fillRoundedRectangle(bar.withWidth(bar.getWidth() * juce::jlimit(0.0f, 1.0f, comp.holdProgress)), 3.0f);
            }
            else if (comp.selectedAlbumIndex >= 0)
            {
                g.setColour(MiMOLookAndFeel::familyTempo);
                g.setFont(juce::Font(10.0f, juce::Font::bold));
                g.drawText("Clicca per assegnare qui", footR.toNearestInt(), juce::Justification::centredLeft, true);
            }
            else if (assigned)
            {
                g.setColour(isActive ? slotCol : MiMOLookAndFeel::inkMuted.withAlpha(0.75f));
                g.setFont(juce::Font(9.6f, isActive ? juce::Font::bold : juce::Font::plain));
                g.drawText(isActive ? "Uscita Master | Hold 1s = Modifica" : "Tasto [" + juce::String(i + 1) + "] | Hold 1s = Modifica",
                           footR.toNearestInt(), juce::Justification::centredLeft, true);
            }
        }

        // 4. Sculpted 1-Button Looper Console Pad
        const auto looperBox = BottomDock::getLooperBounds(w, h, comp.activeTab);
        juce::Colour loopAccent = MiMOLookAndFeel::familyInput;
        juce::String loopTitle = "PRONTO";
        if (comp.looperState == LooperState::Recording)      { loopAccent = MiMOLookAndFeel::crayonCherry; loopTitle = "REC"; }
        else if (comp.looperState == LooperState::Playing)   { loopAccent = MiMOLookAndFeel::familyMix;    loopTitle = "PLAY"; }
        else if (comp.looperState == LooperState::Overdubbing){ loopAccent = MiMOLookAndFeel::familyTempo; loopTitle = "OVERDUB"; }

        const bool looperIdle = (comp.looperState == LooperState::Idle);
        ui::drawStudioPanel(g, looperBox, 16.0f, loopAccent,
                            looperIdle ? (comp.liveHoveredLooper ? 0.08f : 0.0f) : 0.14f,
                            comp.liveHoveredLooper ? loopAccent.withAlpha(0.80f)
                                                   : (!looperIdle ? loopAccent.withAlpha(0.65f) : juce::Colours::transparentBlack),
                            (comp.liveHoveredLooper || !looperIdle) ? 1.6f : 1.15f,
                            comp.liveHoveredLooper ? 1.3f : 0.9f);

        g.setColour(MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font(9.5f, juce::Font::bold));
        g.drawText("LOOPER", static_cast<int>(looperBox.getX()), static_cast<int>(looperBox.getY() + 8.0f),
                   static_cast<int>(looperBox.getWidth()), 14, juce::Justification::centred);

        const float lcx = looperBox.getCentreX(), lcy = looperBox.getY() + 76.0f, lrad = 38.0f;
        if (!looperIdle)
        {
            const float pulse = 0.5f + 0.5f * std::sin(comp.livePulsePhase * 1.4f);
            const float haloR = lrad + 6.0f + 5.0f * std::max(pulse, tSnap.beatGlow);
            g.setColour(loopAccent.withAlpha(0.22f + 0.14f * pulse));
            g.fillEllipse(lcx - haloR, lcy - haloR, haloR * 2.0f, haloR * 2.0f);
        }

        g.setColour(MiMOLookAndFeel::paperBg.withAlpha(0.82f));
        g.fillEllipse(lcx - lrad - 3.0f, lcy - lrad - 3.0f, (lrad + 3.0f) * 2.0f, (lrad + 3.0f) * 2.0f);
        if (looperIdle)
            ui::drawStudioPanel(g, { lcx - lrad, lcy - lrad, lrad * 2.0f, lrad * 2.0f }, lrad,
                                comp.liveHoveredLooper ? loopAccent : juce::Colours::transparentBlack,
                                comp.liveHoveredLooper ? 0.16f : 0.0f, MiMOLookAndFeel::borderSubtle, 1.4f, 0.5f);
        else
        {
            g.setColour(loopAccent);
            g.fillEllipse(lcx - lrad, lcy - lrad, lrad * 2.0f, lrad * 2.0f);
        }

        if (!looperIdle && comp.looperSweepProgress > 0.01f)
        {
            juce::Path sweep;
            sweep.addCentredArc(lcx, lcy, lrad + 2.0f, lrad + 2.0f, 0.0f, 0.0f,
                                comp.looperSweepProgress * juce::MathConstants<float>::twoPi, true);
            g.setColour(juce::Colours::white.withAlpha(0.90f));
            g.strokePath(sweep, juce::PathStrokeType(3.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        const juce::Colour glyphCol = looperIdle ? MiMOLookAndFeel::fountainInk : ui::contrastTextOn(loopAccent);
        if (comp.looperState == LooperState::Recording)       { g.setColour(glyphCol); g.fillEllipse(lcx - 10.0f, lcy - 10.0f, 20.0f, 20.0f); }
        else if (comp.looperState == LooperState::Playing)    ui::drawPlayIcon(g, { lcx, lcy }, 14.0f, glyphCol);
        else if (comp.looperState == LooperState::Overdubbing) ui::drawPlusIcon(g, { lcx - 14.0f, lcy - 14.0f, 28.0f, 28.0f }, glyphCol, 3.2f);
        else
        {
            g.setColour(MiMOLookAndFeel::crayonCherry.withAlpha(comp.liveHoveredLooper ? 0.95f : 0.72f));
            g.fillEllipse(lcx - 8.5f, lcy - 8.5f, 17.0f, 17.0f);
        }

        const juce::Rectangle<float> statePill(looperBox.getX() + 16.0f, lcy + lrad + 12.0f, looperBox.getWidth() - 32.0f, 20.0f);
        g.setColour(looperIdle ? MiMOLookAndFeel::paperBg.withAlpha(0.7f) : loopAccent.withAlpha(0.24f));
        g.fillRoundedRectangle(statePill, 7.0f);
        g.setColour(looperIdle ? MiMOLookAndFeel::fountainInk : loopAccent);
        g.setFont(juce::Font(11.0f, juce::Font::bold));
        g.drawText(loopTitle, statePill.toNearestInt(), juce::Justification::centred);

        g.setColour(MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font(9.5f, juce::Font::plain));
        g.drawText("Spazio | Dx: Clear", static_cast<int>(looperBox.getX()), static_cast<int>(looperBox.getBottom() - 22.0f),
                   static_cast<int>(looperBox.getWidth()), 15, juce::Justification::centred);
    }

    if (comp.liveHoveredTip.isNotEmpty() && !comp.liveHoveredRect.isEmpty())
        ui::drawFloatingTooltip(g, comp.liveHoveredRect, comp.liveHoveredTip, w);
}

void LiveAlbumView::paintCommunityView(juce::Graphics&, MainComponent&) {}

bool LiveAlbumView::handlePolaroidMouseDown(MainComponent& comp, const juce::Point<float>& pt)
{
    if (!comp.hasPendingPolaroid) return false;
    const auto card = comp.getPolaroidCardBounds();
    if (!card.contains(pt))
    {
        comp.commitPolaroidToAlbum(comp.pendingPolaroid);
        return true;
    }
    const float btnW = (card.getWidth() - 36.0f - 24.0f) / 5.0f;
    for (int i = 0; i < 5; ++i)
    {
        if (juce::Rectangle<float>(card.getX() + 18.0f + static_cast<float>(i) * (btnW + 6.0f),
                                   card.getBottom() - 44.0f, btnW, 30.0f).contains(pt))
        {
            comp.assignPolaroidToSlot(i, comp.pendingPolaroid);
            return true;
        }
    }
    comp.polaroidHasTyped = true;
    comp.draggedPolaroid = comp.pendingPolaroid;
    comp.dragMode = MainComponent::DragMode::DragPolaroid;
    return true;
}

bool LiveAlbumView::handleLiveMouseDown(MainComponent& comp, const juce::Point<float>& pt, const juce::MouseEvent& e)
{
    const int w = comp.getWidth(), h = comp.getHeight();
    const auto lay = LiveLayout::build(w, h);

    if (BottomDock::getLooperBounds(w, h, comp.activeTab).contains(pt))
    {
        if (e.mods.isRightButtonDown()) comp.clearLooper();
        else comp.toggleLooper();
        return true;
    }

    for (int i = 0; i < 5; ++i)
    {
        if (BottomDock::getSlotBounds(i, w, h, comp.activeTab).contains(pt))
        {
            if (comp.selectedAlbumIndex >= 0 && comp.selectedAlbumIndex < static_cast<int>(comp.photoAlbum.size()))
            {
                comp.assignPolaroidToSlot(i, comp.photoAlbum[static_cast<size_t>(comp.selectedAlbumIndex)]);
                comp.selectedAlbumIndex = -1;
                OnboardingController::notifySceneTriggered(comp);
            }
            else
            {
                comp.triggerSceneSlot(i);
                comp.holdSlotIndex = i;
                comp.holdProgress = 0.0f;
                OnboardingController::notifySceneTriggered(comp);
            }
            return true;
        }
    }

    static const char* kFilterNames[3] = { "ALL", "sfizz", "faust" };
    for (int fi = 0; fi < 3; ++fi)
    {
        if (lay.filterBtns[fi].contains(pt))
        {
            comp.filterEngine = kFilterNames[fi];
            comp.selectedAlbumIndex = -1;
            comp.liveAlbumTargetScrollY = 0.0f;
            comp.repaint();
            return true;
        }
    }

    float contentH = 0.0f;
    std::vector<AlbumCardPos> cards;
    collectFilteredCards(lay, comp.photoAlbum, comp.filterEngine, comp.liveAlbumScrollY, cards, contentH);
    if (cards.empty() && lay.emptyResetBtn.contains(pt))
    {
        comp.filterEngine = "ALL";
        comp.liveAlbumTargetScrollY = 0.0f;
        comp.repaint();
        return true;
    }

    if (lay.albumGridRect.contains(pt))
    {
        for (const auto& c : cards)
        {
            if (c.rect.contains(pt))
            {
                comp.selectedAlbumIndex = (comp.selectedAlbumIndex == c.albumIndex ? -1 : c.albumIndex);
                comp.draggedPolaroid = comp.photoAlbum[static_cast<size_t>(c.albumIndex)];
                comp.dragMode = MainComponent::DragMode::DragPolaroid;
                comp.repaint();
                return true;
            }
        }
    }
    return true;
}

bool LiveAlbumView::handleLiveMouseMove(MainComponent& comp, const juce::Point<float>& pt)
{
    const int w = comp.getWidth(), h = comp.getHeight();
    const auto lay = LiveLayout::build(w, h);

    const int prevSlot = comp.hoveredSlotIndex, prevAlbum = comp.liveHoveredAlbumIndex, prevFilter = comp.liveHoveredFilterIndex;
    const bool prevLooper = comp.liveHoveredLooper, prevReset = comp.liveHoveredEmptyReset;
    const auto prevTip = comp.liveHoveredTip;

    comp.hoveredSlotIndex = -1;
    comp.liveHoveredAlbumIndex = -1;
    comp.liveHoveredFilterIndex = -1;
    comp.liveHoveredLooper = false;
    comp.liveHoveredEmptyReset = false;
    comp.liveHoveredTip.clear();
    comp.liveHoveredRect = {};

    bool overInteractive = false;
    const auto looperBox = BottomDock::getLooperBounds(w, h, comp.activeTab);
    if (looperBox.contains(pt))
    {
        comp.liveHoveredLooper = true;
        comp.liveHoveredTip = "Clic o Spazio: Registra / Riproduci / Overdub (Tasto Dx: Azzera)";
        comp.liveHoveredRect = looperBox;
        overInteractive = true;
    }

    if (!overInteractive)
    {
        for (int i = 0; i < 5; ++i)
        {
            const auto sb = BottomDock::getSlotBounds(i, w, h, comp.activeTab);
            if (sb.contains(pt))
            {
                comp.hoveredSlotIndex = i;
                comp.liveHoveredTip = comp.sceneSlots[i].isValid
                                          ? ("Tasto [" + juce::String(i + 1) + "]: Lancia Scena | Tieni premuto 1s per Studio")
                                          : ("Slot " + juce::String(i + 1) + " vuoto: trascina qui una Polaroid dall'Album");
                comp.liveHoveredRect = sb;
                overInteractive = true;
                break;
            }
        }
    }

    if (!overInteractive)
    {
        static const char* kFilterTips[3] = {
            "Mostra tutte le Polaroid salvate",
            "Filtra scene basate su strumenti Sfizz / Sample",
            "Filtra scene basate su DSP / Sintesi Faust"
        };
        for (int fi = 0; fi < 3; ++fi)
        {
            if (lay.filterBtns[fi].contains(pt))
            {
                comp.liveHoveredFilterIndex = fi;
                comp.liveHoveredTip = kFilterTips[fi];
                comp.liveHoveredRect = lay.filterBtns[fi];
                overInteractive = true;
                break;
            }
        }
    }

    if (!overInteractive)
    {
        float contentH = 0.0f;
        std::vector<AlbumCardPos> cards;
        collectFilteredCards(lay, comp.photoAlbum, comp.filterEngine, comp.liveAlbumScrollY, cards, contentH);
        if (cards.empty() && lay.emptyResetBtn.contains(pt))
        {
            comp.liveHoveredEmptyReset = true;
            overInteractive = true;
        }
        else if (lay.albumGridRect.contains(pt))
        {
            for (const auto& c : cards)
            {
                if (c.rect.contains(pt))
                {
                    comp.liveHoveredAlbumIndex = c.albumIndex;
                    comp.liveHoveredTip = "Clicca per selezionare | Trascina su uno Slot 1-5";
                    comp.liveHoveredRect = c.rect;
                    overInteractive = true;
                    break;
                }
            }
        }
    }

    comp.setMouseCursor(overInteractive ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    if (prevSlot != comp.hoveredSlotIndex || prevAlbum != comp.liveHoveredAlbumIndex || prevFilter != comp.liveHoveredFilterIndex
        || prevLooper != comp.liveHoveredLooper || prevReset != comp.liveHoveredEmptyReset || prevTip != comp.liveHoveredTip)
    {
        comp.repaint();
    }
    return overInteractive;
}

void LiveAlbumView::handleLiveMouseWheel(MainComponent& comp, const juce::Point<float>& pt, float deltaY)
{
    const auto lay = LiveLayout::build(comp.getWidth(), comp.getHeight());
    if (!lay.albumGridRect.contains(pt)) return;
    float contentH = 0.0f;
    std::vector<AlbumCardPos> cards;
    collectFilteredCards(lay, comp.photoAlbum, comp.filterEngine, comp.liveAlbumScrollY, cards, contentH);
    const float maxScroll = juce::jmax(0.0f, contentH - lay.albumGridRect.getHeight());
    comp.liveAlbumTargetScrollY = juce::jlimit(0.0f, maxScroll, comp.liveAlbumTargetScrollY - deltaY * 54.0f);
    comp.repaint();
}

void LiveAlbumView::triggerSnapPolaroid(MainComponent& comp)
{
    PolaroidItem pol;
    pol.id = "pol-" + juce::String(juce::Time::getMillisecondCounter());
    pol.timestamp = juce::Time::getCurrentTime().formatted("%H:%M");
    pol.nodeCount = static_cast<int>(comp.nodes.size());
    pol.cableCount = static_cast<int>(comp.cables.size());
    pol.modCount = 0;
    for (const auto& c : comp.cables)
        if (c.isModulation) ++pol.modCount;

    juce::StringArray parts;
    for (const auto& n : comp.nodes)
    {
        if (n.type == NodeType::HardwareModule && n.hasInstrument)
        {
            parts.add(n.instrumentName.upToFirstOccurrenceOf(" ", false, false));
            pol.badges.push_back({ n.instrumentName, n.crayonColour });
        }
        else if (n.type == NodeType::NestedEffect)
        {
            parts.add(n.label.upToFirstOccurrenceOf(" ", false, false));
            pol.badges.push_back({ n.label, n.crayonColour });
        }
    }

    pol.autoName = parts.isEmpty() ? "Scena Studio" : parts.joinIntoString(" + ");
    pol.title = pol.autoName;
    pol.snapshot = { comp.nodes, comp.cables };
    pol.isValid = true;
    const juce::Rectangle<int> captureArea(20, 70, std::max(200, comp.getWidth() - 340), std::max(160, comp.getHeight() - 190));
    pol.previewImage = comp.createComponentSnapshot(captureArea, true, 0.5f);

    comp.pendingPolaroid = pol;
    comp.hasPendingPolaroid = true;
    comp.polaroidHasTyped = false;
    comp.polaroidCountdownTicks = 18;
    comp.grabKeyboardFocus();
    comp.repaint();
}

void LiveAlbumView::commitPolaroidToAlbum(MainComponent& comp, const PolaroidItem& item)
{
    PolaroidItem saved = item;
    if (saved.title.trim().isEmpty()) saved.title = saved.autoName;

    bool exists = false;
    for (auto& existing : comp.photoAlbum)
    {
        if (existing.id == saved.id) { existing = saved; exists = true; break; }
    }
    if (!exists) comp.photoAlbum.insert(comp.photoAlbum.begin(), saved);

    comp.hasPendingPolaroid = false;
    comp.repaint();
}

void LiveAlbumView::assignPolaroidToSlot(MainComponent& comp, int slotIdx, const PolaroidItem& item)
{
    if (slotIdx < 0 || slotIdx >= 5) return;
    const auto oldItem = comp.sceneSlots[slotIdx];
    PolaroidItem saved = item;
    if (saved.title.trim().isEmpty()) saved.title = saved.autoName;
    saved.isValid = true;

    comp.sceneSlots[slotIdx] = saved;
    comp.activeSceneSlot = slotIdx;
    comp.snappedSlotIndex = slotIdx;
    comp.snapAnimScale = 1.18f;

    if (oldItem.isValid && oldItem.id != saved.id)
    {
        bool inAlbum = false;
        for (const auto& p : comp.photoAlbum)
            if (p.id == oldItem.id) { inAlbum = true; break; }
        if (!inAlbum) comp.photoAlbum.insert(comp.photoAlbum.begin(), oldItem);
    }
    commitPolaroidToAlbum(comp, saved);
}

} // namespace mimo
