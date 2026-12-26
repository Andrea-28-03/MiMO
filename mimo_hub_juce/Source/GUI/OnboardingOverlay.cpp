#include "OnboardingOverlay.h"
#include "OnboardingController.h"
#include "BadgeShowcaseOverlay.h"
#include "CanvasLayoutSolver.h"
#include "SidebarComponent.h"
#include "MimeHandCompanion.h"
#include "MiMOMascotChat.h"
#include "MainComponent.h"
#include "BottomDock.h"
#include "MiMOLookAndFeel.h"
#include "StudioUiPrimitives.h"
#include "LiveAlbumView.h"
#include <algorithm>
#include <cmath>

namespace mimo
{

namespace
{

bool isSidebarDragStep(const OnboardingState& st) noexcept
{
    return (st.activeChapter == OnboardingChapter::Sound &&
            ((st.activeSubStep == 0 && st.starterKbdId.isEmpty()) ||
             (st.activeSubStep == 1 && st.starterInstId.isEmpty()) ||
             (st.activeSubStep == 2 && st.starterEffectId.isEmpty()))) ||
           (st.activeChapter == OnboardingChapter::RhythmBand && st.activeSubStep == 0 && st.starterRhythmId.isEmpty()) ||
           (st.activeChapter == OnboardingChapter::BodyVoice && st.activeSubStep == 0 && st.starterMotionId.isEmpty());
}

bool isPlayTapStep(const OnboardingState& st) noexcept
{
    return (st.activeChapter == OnboardingChapter::Sound && st.activeSubStep == 1 &&
            st.starterInstId.isNotEmpty() && !OnboardingController::isManualWireSubStep(st)) ||
           (st.activeChapter == OnboardingChapter::RhythmBand && st.activeSubStep == 1) ||
           (st.activeChapter == OnboardingChapter::TimelineLive);
}

} // namespace

struct OnboardingOverlay::OverlayLayout
{
    juce::Rectangle<float> topBar;
    juce::Rectangle<float> chapterPills[4];
    juce::Rectangle<float> badgesBtn;
    juce::Rectangle<float> resetBtn;
    juce::Rectangle<float> closeTourBtn;

    juce::Rectangle<float> coachCard;
    juce::Rectangle<float> mascotRect;
    juce::Rectangle<float> bubbleRect;
    juce::Rectangle<float> recoveryBtn;
    juce::Rectangle<float> audioWarnBtn;
    juce::Rectangle<float> showMeBtn;
    juce::Rectangle<float> nextBtn;

    juce::Rectangle<float> adaptiveBanner;
    juce::Rectangle<float> adaptiveAcceptBtn;
    juce::Rectangle<float> adaptiveDismissBtn;
};

const CanvasNode* OnboardingOverlay::findNodeByIdLocal(const MainComponent& comp, const juce::String& id) noexcept
{
    if (id.isEmpty())
        return nullptr;
    for (const auto& n : comp.nodes)
        if (n.id == id) return &n;
    return nullptr;
}

juce::Rectangle<float> OnboardingOverlay::resolveNodeScreenRect(const MainComponent& comp, const juce::String& id) noexcept
{
    if (const auto* n = findNodeByIdLocal(comp, id))
        return comp.worldToScreenRect({ n->pos.x, n->pos.y, n->size.x, n->size.y }).expanded(10.0f);
    return {};
}

juce::Rectangle<float> OnboardingOverlay::resolveTargetSpotlight(const MainComponent& comp, bool& outHasSpot)
{
    const auto& st = comp.onboarding;
    outHasSpot = false;

    if (OnboardingController::isManualWireSubStep(st))
    {
        const auto sR = resolveNodeScreenRect(comp, st.guideSrcNode);
        const auto dR = resolveNodeScreenRect(comp, st.guideDstNode);
        if (!sR.isEmpty() && !dR.isEmpty()) { outHasSpot = true; return sR.getUnion(dR).expanded(6.0f); }
        if (!sR.isEmpty()) { outHasSpot = true; return sR; }
        if (!dR.isEmpty()) { outHasSpot = true; return dR; }
    }

    if (st.activeChapter == OnboardingChapter::Sound)
    {
        if (st.activeSubStep == 0)
        {
            const auto slot = CanvasLayoutSolver::findFreeWorldSlot(comp, SemanticZone::LeftInput, { 280.0f, 170.0f });
            outHasSpot = true; return comp.worldToScreenRect({ slot.x, slot.y, 280.0f, 170.0f });
        }
        if (st.activeSubStep == 1)
        {
            if (st.starterInstId.isEmpty())
            {
                const auto slot = CanvasLayoutSolver::findFreeWorldSlot(comp, SemanticZone::LowerLeftInstrument, { 265.0f, 155.0f }, {}, st.starterKbdId);
                outHasSpot = true; return comp.worldToScreenRect({ slot.x, slot.y, 265.0f, 155.0f });
            }
            const auto kbdR = resolveNodeScreenRect(comp, st.starterKbdId), instR = resolveNodeScreenRect(comp, st.starterInstId);
            if (!kbdR.isEmpty() && !instR.isEmpty()) { outHasSpot = true; return kbdR.getUnion(instR).expanded(6.0f); }
            if (!instR.isEmpty()) { outHasSpot = true; return instR; }
            if (!kbdR.isEmpty()) { outHasSpot = true; return kbdR; }
        }
        if (st.activeSubStep == 2)
        {
            if (st.starterEffectId.isNotEmpty() && !st.effectWiredInAudio)
            {
                const auto fxR = resolveNodeScreenRect(comp, st.starterEffectId);
                outHasSpot = !fxR.isEmpty(); return fxR;
            }
            juce::String targetCableId;
            for (const auto& c : comp.cables)
                if (!c.isModulation && !c.isTrigger && !c.isSync && c.sourceNodeId == "rockpi") { targetCableId = c.id; break; }
            if (targetCableId.isEmpty())
                for (const auto& c : comp.cables)
                    if (!c.isModulation && !c.isTrigger && !c.isSync && c.targetNodeId == "rockpi")
                        { targetCableId = c.id; if (st.starterKbdId.isEmpty() || c.sourceNodeId == st.starterKbdId) break; }
            const auto slot = targetCableId.isNotEmpty()
                ? CanvasLayoutSolver::computeCableMidpointSlot(comp, targetCableId, { 245.0f, 145.0f })
                : CanvasLayoutSolver::findFreeWorldSlot(comp, SemanticZone::CableMidEffect, { 245.0f, 145.0f });
            outHasSpot = true; return comp.worldToScreenRect({ slot.x, slot.y, 245.0f, 145.0f });
        }
    }
    else if (st.activeChapter == OnboardingChapter::RhythmBand)
    {
        if (st.activeSubStep == 0)
        {
            const auto slot = CanvasLayoutSolver::findFreeWorldSlot(comp, SemanticZone::LowerRhythm, { 260.0f, 148.0f });
            outHasSpot = true;
            return comp.worldToScreenRect({ slot.x, slot.y, 260.0f, 148.0f });
        }
        if (st.activeSubStep == 1 && !comp.audioEngine.getGlobalTransport().isPlaying())
        {
            const auto tz = BottomDock::getTransportZoneBounds(comp);
            if (!tz.isEmpty())
            {
                outHasSpot = true;
                return tz.withWidth(juce::jmin(180.0f, tz.getWidth())).expanded(6.0f);
            }
        }
        const auto r = resolveNodeScreenRect(comp, st.starterRhythmId);
        if (!r.isEmpty()) { outHasSpot = true; return r; }
    }
    else if (st.activeChapter == OnboardingChapter::BodyVoice)
    {
        if (st.activeSubStep == 0)
        {
            const auto slot = CanvasLayoutSolver::findFreeWorldSlot(comp, SemanticZone::UpperModulator, { 255.0f, 142.0f });
            outHasSpot = true;
            return comp.worldToScreenRect({ slot.x, slot.y, 255.0f, 142.0f });
        }
        if (st.starterMotionId.isNotEmpty())
        {
            const auto r = resolveNodeScreenRect(comp, st.starterMotionId);
            if (!r.isEmpty()) { outHasSpot = true; return r; }
        }
        const auto r = resolveNodeScreenRect(comp, st.starterInstId);
        if (!r.isEmpty()) { outHasSpot = true; return r; }
    }
    else if (st.activeChapter == OnboardingChapter::TimelineLive)
    {
        if (st.activeSubStep == 0)
        {
            if (comp.activeTab != ActiveTab::Timeline)
            {
                const auto tabR = BottomDock::getDockTabBounds(comp, 1);
                if (!tabR.isEmpty()) { outHasSpot = true; return tabR.expanded(8.0f); }
            }
            else
            {
                const auto tz = BottomDock::getTransportZoneBounds(comp);
                if (!tz.isEmpty()) { outHasSpot = true; return tz.withWidth(juce::jmin(180.0f, tz.getWidth())).expanded(6.0f); }
            }
        }
        else
        {
            if (comp.activeTab != ActiveTab::Live)
            {
                const auto tabR = BottomDock::getDockTabBounds(comp, 2);
                if (!tabR.isEmpty()) { outHasSpot = true; return tabR.expanded(8.0f); }
            }
            else
            {
                const auto s1 = BottomDock::getSlotBounds(0, comp.getWidth(), comp.getHeight(), ActiveTab::Live);
                const auto s2 = BottomDock::getSlotBounds(1, comp.getWidth(), comp.getHeight(), ActiveTab::Live);
                outHasSpot = true;
                return s1.getUnion(s2).expanded(8.0f);
            }
        }
    }

    return {};
}

OnboardingOverlay::OverlayLayout OnboardingOverlay::computeOverlayLayout(MainComponent& comp)
{
    OverlayLayout L;
    const int w = comp.getWidth();
    const int h = comp.getHeight();
    const float fw = static_cast<float>(w);
    const float fh = static_cast<float>(h);

    // 1. Barra Capitoli non-lineare in alto (lascia libero spazio alla sidebar se aperta)
    const float availW = comp.sidebarOpen ? (fw - 340.0f) : (fw - 32.0f);
    const float barW = juce::jmin(750.0f, availW);
    const float barX = comp.sidebarOpen ? juce::jmax(16.0f, (availW - barW) * 0.5f) : (fw - barW) * 0.5f;
    L.topBar = { barX, 14.0f, barW, 40.0f };

    L.closeTourBtn = { L.topBar.getRight() - 34.0f, L.topBar.getY() + 6.0f, 28.0f, 28.0f };
    const float rstW = comp.onboarding.resetTutorialArmed ? 72.0f : 32.0f;
    L.resetBtn     = { L.closeTourBtn.getX() - rstW - 6.0f, L.topBar.getY() + 6.0f, rstW, 28.0f };
    L.badgesBtn    = { L.resetBtn.getX() - 88.0f, L.topBar.getY() + 6.0f, 82.0f, 28.0f };

    const float pillsAreaW = L.badgesBtn.getX() - L.topBar.getX() - 16.0f;
    const float pillGap = 6.0f;
    const float pillW = (pillsAreaW - pillGap * 3.0f) / 4.0f;
    for (int i = 0; i < 4; ++i)
        L.chapterPills[i] = { L.topBar.getX() + 8.0f + static_cast<float>(i) * (pillW + pillGap),
                              L.topBar.getY() + 6.0f, pillW, 28.0f };

    // 2. Fumetto di MiMO posizionato nello spazio libero (personaggio + bolla parlante)
    const bool hasRecovery = (comp.onboarding.recoveryAction != 0);
    const bool hasAudioWarn = (!comp.audioEngine.isRunning() || comp.appMasterVolume.load() <= 0.02f) && comp.onboarding.recoveryAction != 4;
    const bool hasAlert = comp.onboarding.playfulNote.isNotEmpty() && (hasRecovery || comp.onboarding.idleSeconds > 12.0f);
    const float cardW = juce::jmin(490.0f, fw - 36.0f);
    float cardH = 204.0f;
    if (hasRecovery || hasAudioWarn) cardH += 34.0f;
    if (hasAlert) cardH += 22.0f;

    const auto avoidR = comp.onboarding.hasSpotlight ? comp.onboarding.targetSpotlight : juce::Rectangle<float>{};
    juce::Rectangle<float> dragCorridor;
    if (isSidebarDragStep(comp.onboarding) && comp.sidebarOpen && !avoidR.isEmpty())
    {
        const bool hasShelf = SidebarComponent::getOnboardingShelfHeight(comp) > 4.0f;
        const juce::Point<float> pFrom = hasShelf
            ? SidebarComponent::getOnboardingShelfCardBounds(comp, 0).getCentre()
            : juce::Point<float>(fw - 280.0f, 170.0f);
        const juce::Point<float> pTo = avoidR.getCentre();
        dragCorridor = juce::Rectangle<float>::leftTopRightBottom(
            std::min(pFrom.x, pTo.x), std::min(pFrom.y, pTo.y),
            std::max(pFrom.x, pTo.x), std::max(pFrom.y, pTo.y)).expanded(24.0f);
    }
    static int sLastW = -1, sLastH = -1;
    static size_t sLastNodes = 0;
    static bool sLastSidebar = false;
    static float sLastOffX = 0.0f, sLastOffY = 0.0f, sLastZoom = 0.0f, sLastCardH = 0.0f;
    static juce::Rectangle<float> sLastAvoid, sLastCorridor;
    if (!comp.onboarding.cardInitialized ||
        sLastW != w || sLastH != h || sLastNodes != comp.nodes.size() || sLastSidebar != comp.sidebarOpen ||
        std::abs(sLastOffX - comp.canvasOffset.x) > 1.5f || std::abs(sLastOffY - comp.canvasOffset.y) > 1.5f ||
        std::abs(sLastZoom - comp.canvasZoom) > 0.005f || std::abs(sLastCardH - cardH) > 1.0f ||
        sLastAvoid != avoidR || sLastCorridor != dragCorridor)
    {
        sLastW = w; sLastH = h; sLastNodes = comp.nodes.size(); sLastSidebar = comp.sidebarOpen;
        sLastOffX = comp.canvasOffset.x; sLastOffY = comp.canvasOffset.y; sLastZoom = comp.canvasZoom; sLastCardH = cardH;
        sLastAvoid = avoidR; sLastCorridor = dragCorridor;
        comp.onboarding.targetCardRect = CanvasLayoutSolver::findFreeScreenRectForCard(comp, { cardW, cardH }, avoidR, dragCorridor);
    }
    if (!comp.onboarding.cardInitialized)
    {
        comp.onboarding.cardRect = comp.onboarding.targetCardRect;
        comp.onboarding.cardInitialized = true;
    }
    L.coachCard = comp.onboarding.cardRect;
    const float maxCardX = juce::jmax(18.0f, fw - L.coachCard.getWidth() - 18.0f);
    const float maxCardY = juce::jmax(64.0f, fh - L.coachCard.getHeight() - 88.0f);
    L.coachCard.setPosition(juce::jlimit(18.0f, maxCardX, L.coachCard.getX()),
                            juce::jlimit(64.0f, maxCardY, L.coachCard.getY()));

    const bool mascotOnLeft = (L.coachCard.getCentreX() < fw * 0.5f);
    const float mascotW = 82.0f;
    if (mascotOnLeft)
    {
        L.mascotRect = { L.coachCard.getX(), L.coachCard.getBottom() - 118.0f, mascotW, 118.0f };
        L.bubbleRect = { L.mascotRect.getRight() + 10.0f, L.coachCard.getY(), L.coachCard.getWidth() - mascotW - 10.0f, L.coachCard.getHeight() };
    }
    else
    {
        L.mascotRect = { L.coachCard.getRight() - mascotW, L.coachCard.getBottom() - 118.0f, mascotW, 118.0f };
        L.bubbleRect = { L.coachCard.getX(), L.coachCard.getY(), L.coachCard.getWidth() - mascotW - 10.0f, L.coachCard.getHeight() };
    }

    if (hasRecovery)
        L.recoveryBtn = { L.bubbleRect.getX() + 14.0f, L.bubbleRect.getBottom() - 74.0f, L.bubbleRect.getWidth() - 28.0f, 26.0f };
    else if (hasAudioWarn)
        L.audioWarnBtn = { L.bubbleRect.getX() + 14.0f, L.bubbleRect.getBottom() - 74.0f, L.bubbleRect.getWidth() - 28.0f, 26.0f };

    const float footY = L.bubbleRect.getBottom() - 38.0f;
    L.showMeBtn = { L.bubbleRect.getX() + 14.0f, footY, 96.0f, 26.0f };
    L.nextBtn   = { L.bubbleRect.getRight() - 102.0f, footY, 88.0f, 26.0f };

    // 3. Banner Adattamento Silenzioso
    if (comp.onboarding.showFullModeBanner)
    {
        const float bw = juce::jmin(440.0f, fw - 32.0f);
        L.adaptiveBanner = { (fw - bw) * 0.5f, fh - 118.0f, bw, 42.0f };
        L.adaptiveDismissBtn = { L.adaptiveBanner.getRight() - 96.0f, L.adaptiveBanner.getY() + 7.0f, 86.0f, 28.0f };
        L.adaptiveAcceptBtn  = { L.adaptiveDismissBtn.getX() - 78.0f, L.adaptiveBanner.getY() + 7.0f, 70.0f, 28.0f };
    }

    return L;
}

void OnboardingOverlay::paint(juce::Graphics& g, MainComponent& comp)
{
    auto& st = comp.onboarding;

    if (st.phase == OnboardingPhase::Active)
    {
        bool hasSpot = false;
        const auto targetSpot = resolveTargetSpotlight(comp, hasSpot);
        st.hasSpotlight = hasSpot;
        if (hasSpot)
        {
            st.targetSpotlight = targetSpot;
            if (!st.spotlightInitialized)
            {
                st.currentSpotlight = targetSpot;
                st.spotlightInitialized = true;
            }
        }

        const auto L = computeOverlayLayout(comp);
        const juce::Colour chCol = OnboardingController::getChapterColour(st.activeChapter);

        // 1. Maschera Spotlight leggera che NON oscura la sidebar destra durante il drag
        if (st.hasSpotlight && !st.currentSpotlight.isEmpty())
        {
            juce::Path mask;
            mask.setUsingNonZeroWinding(false);
            const float maskW = comp.sidebarOpen
                ? static_cast<float>(juce::jmax(100, comp.getWidth() - 310))
                : static_cast<float>(comp.getWidth());
            mask.addRectangle(0.0f, 0.0f, maskW, static_cast<float>(comp.getHeight()));
            mask.addRoundedRectangle(st.currentSpotlight, 14.0f);
            g.setColour(juce::Colours::black.withAlpha(0.24f));
            g.fillPath(mask);

            const float pulse = 0.5f + 0.5f * std::sin(st.haloPhase);
            g.setColour(chCol.withAlpha(0.28f + 0.25f * pulse));
            g.drawRoundedRectangle(st.currentSpotlight.expanded(3.0f + pulse * 3.0f), 16.0f, 2.5f);
            g.setColour(chCol);
            g.drawRoundedRectangle(st.currentSpotlight, 14.0f, 2.0f);

            // Preview cavo + pill "Rilascia qui" sugli step di trascinamento
            const bool isDraggingItem = (comp.dragMode == MainComponent::DragMode::DragSidebarItem);
            if (isSidebarDragStep(st) && comp.activeTab == ActiveTab::Studio)
            {
                auto drawPreviewLink = [&](juce::Point<float> pA, juce::Point<float> pB)
                {
                    juce::Path p, d;
                    p.startNewSubPath(pA);
                    p.cubicTo((pA.x + pB.x) * 0.5f, pA.y, (pA.x + pB.x) * 0.5f, pB.y, pB.x, pB.y);
                    const float dashes[2] = { 6.0f, 5.0f };
                    juce::PathStrokeType(2.0f).createDashedStroke(d, p, dashes, 2);
                    g.setColour(chCol.withAlpha(0.68f));
                    g.fillPath(d);
                };

                if (st.activeChapter == OnboardingChapter::Sound && st.activeSubStep == 0)
                {
                    if (const auto* rpi = findNodeByIdLocal(comp, "rockpi"))
                        drawPreviewLink({ st.currentSpotlight.getRight(), st.currentSpotlight.getCentreY() },
                                        comp.worldToScreen({ rpi->pos.x, rpi->pos.y + rpi->size.y * 0.5f }));
                }
                else if (st.activeChapter == OnboardingChapter::Sound && st.activeSubStep == 1 && st.starterInstId.isEmpty())
                {
                    if (const auto* hw = findNodeByIdLocal(comp, st.starterKbdId))
                        drawPreviewLink(comp.worldToScreen({ hw->pos.x + hw->size.x, hw->pos.y + juce::jmin(hw->size.y * 0.5f, 120.0f) }),
                                        { st.currentSpotlight.getX(), st.currentSpotlight.getCentreY() });
                }
                else if (st.activeChapter == OnboardingChapter::Sound && st.activeSubStep == 2 && st.starterEffectId.isEmpty())
                {
                    const auto* rpi = findNodeByIdLocal(comp, "rockpi");
                    const auto* mix = findNodeByIdLocal(comp, st.starterMixerId);
                    const bool onCoreMixerSpine = (rpi != nullptr && st.currentSpotlight.getCentreX() >= comp.worldToScreen({ rpi->pos.x + rpi->size.x, rpi->pos.y }).x);
                    if (onCoreMixerSpine)
                    {
                        drawPreviewLink(comp.worldToScreen({ rpi->pos.x + rpi->size.x, rpi->pos.y + rpi->size.y * 0.5f }),
                                        { st.currentSpotlight.getX(), st.currentSpotlight.getCentreY() });
                        if (mix != nullptr)
                            drawPreviewLink({ st.currentSpotlight.getRight(), st.currentSpotlight.getCentreY() },
                                            comp.worldToScreen({ mix->pos.x, mix->pos.y + rpi->size.y * 0.5f }));
                    }
                    else
                    {
                        if (const auto* hw = findNodeByIdLocal(comp, st.starterKbdId))
                            drawPreviewLink(comp.worldToScreen({ hw->pos.x + hw->size.x, hw->pos.y + hw->size.y * 0.5f }),
                                            { st.currentSpotlight.getX(), st.currentSpotlight.getCentreY() });
                        if (rpi != nullptr)
                            drawPreviewLink({ st.currentSpotlight.getRight(), st.currentSpotlight.getCentreY() },
                                            comp.worldToScreen({ rpi->pos.x, rpi->pos.y + rpi->size.y * 0.5f }));
                    }
                }

                juce::String dropLbl = "Rilascia qui";
                if (isDraggingItem) dropLbl = "Rilascia qui!";
                else if (st.activeChapter == OnboardingChapter::Sound && st.activeSubStep == 0) dropLbl = "Rilascia qui il Modulo";
                else if (st.activeChapter == OnboardingChapter::Sound && st.activeSubStep == 1) dropLbl = "Rilascia qui lo Strumento";
                else if (st.activeChapter == OnboardingChapter::Sound && st.activeSubStep == 2) dropLbl = "Rilascia qui l'Effetto";
                else if (st.activeChapter == OnboardingChapter::RhythmBand) dropLbl = "Rilascia qui il Ritmo";
                else if (st.activeChapter == OnboardingChapter::BodyVoice) dropLbl = "Rilascia qui il Controllo";

                const auto pillR = juce::Rectangle<float>(st.currentSpotlight.getCentreX() - 96.0f,
                                                        st.currentSpotlight.getCentreY() - 14.0f, 192.0f, 28.0f);
                ui::drawStudioPanel(g, pillR, 8.0f, chCol, isDraggingItem ? 0.42f : 0.20f, chCol, 1.3f, 0.96f);
                g.setColour(MiMOLookAndFeel::fountainInk);
                g.setFont(juce::Font("Segoe UI", 11.2f, juce::Font::bold));
                g.drawText(dropLbl, pillR.toNearestInt(), juce::Justification::centred, true);
            }

            // Guanto del Mimo animato (drag da mensola -> canvas OPPURE drag pin-to-pin reale!)
            const bool manualWire = OnboardingController::isManualWireSubStep(st) && comp.activeTab == ActiveTab::Studio;
            juce::Point<float> toPt = st.currentSpotlight.getCentre();
            const bool hasShelf = comp.sidebarOpen && SidebarComponent::getOnboardingShelfHeight(comp) > 4.0f;
            juce::Point<float> fromPt = (isSidebarDragStep(st) && hasShelf)
                ? SidebarComponent::getOnboardingShelfCardBounds(comp, 0).getCentre()
                : ((isSidebarDragStep(st) && comp.sidebarOpen)
                    ? juce::Point<float>(static_cast<float>(comp.getWidth() - 280), 170.0f)
                    : L.coachCard.getCentre());

            juce::Colour handAccent = chCol;
            if (manualWire)
            {
                const auto& allPins = comp.collectAllPins();
                auto resolvePinPt = [&](const juce::String& nodeId, const juce::String& pinId,
                                        bool wantOutput, juce::Colour& outCol) noexcept -> juce::Point<float>
                {
                    for (const auto& p : allPins)
                        if (p.nodeId == nodeId && p.pinId == pinId) { outCol = p.colour; return comp.worldToScreen(p.worldPos); }
                    for (const auto& p : allPins)
                        if (p.nodeId == nodeId && p.isOutput == wantOutput) { outCol = p.colour; return comp.worldToScreen(p.worldPos); }
                    for (const auto& n : comp.nodes)
                        if (n.id == nodeId) return comp.worldToScreen({ wantOutput ? (n.pos.x + n.size.x) : n.pos.x, n.pos.y + n.size.y * 0.5f });
                    return {};
                };
                juce::Colour srcCol = chCol, dstCol = chCol;
                const auto sPt = resolvePinPt(st.guideSrcNode, st.guideSrcPin, true, srcCol);
                const auto dPt = resolvePinPt(st.guideDstNode, st.guideDstPin, false, dstCol);
                if (sPt.x != 0.0f && dPt.x != 0.0f)
                {
                    fromPt = sPt;
                    toPt = dPt;
                    handAccent = srcCol;

                    const float pulse = 0.5f + 0.5f * std::sin(st.haloPhase * 1.4f);
                    g.setColour(srcCol.withAlpha(0.75f));
                    g.drawEllipse(sPt.x - 11.0f - pulse * 4.0f, sPt.y - 11.0f - pulse * 4.0f, 22.0f + pulse * 8.0f, 22.0f + pulse * 8.0f, 2.4f);
                    g.setColour(dstCol.withAlpha(0.75f));
                    g.drawEllipse(dPt.x - 11.0f - pulse * 4.0f, dPt.y - 11.0f - pulse * 4.0f, 22.0f + pulse * 8.0f, 22.0f + pulse * 8.0f, 2.4f);

                    juce::Path guideCurve, dashed;
                    guideCurve.startNewSubPath(sPt);
                    guideCurve.cubicTo((sPt.x + dPt.x) * 0.5f, sPt.y, (sPt.x + dPt.x) * 0.5f, dPt.y, dPt.x, dPt.y);
                    const float dashes[2] = { 7.0f, 5.0f };
                    juce::PathStrokeType(2.6f).createDashedStroke(dashed, guideCurve, dashes, 2);
                    g.setColour(srcCol.withAlpha(0.85f));
                    g.fillPath(dashed);
                }
            }

            const bool isDrag = manualWire || (isSidebarDragStep(st) && comp.sidebarOpen);
            const bool isTap = !manualWire && isPlayTapStep(st);
            const bool isShrug = (st.recoveryAction != 0 || st.idleSeconds > 12.0f);
            if (!isDraggingItem && comp.dragMode != MainComponent::DragMode::DrawCable)
                MimeHandCompanion::paintChoreography(g, comp, st.mimeHand, fromPt, toPt,
                                                     isDrag, isTap, isShrug, handAccent, st.cuePhase, st.haloPhase);

            if (st.stepPulse > 0.08f)
                MimeHandCompanion::paintMimeGlove(g, st.mimeHand, MimePose::ThumbsUp,
                                                  { L.coachCard.getRight() - 26.0f, L.coachCard.getY() + 20.0f },
                                                  0.95f, -0.15f, juce::jlimit(0.0f, 1.0f, st.stepPulse * 1.4f));
        }

        // 2. Barra Capitoli Non-Lineare in alto
        ui::drawStudioPanel(g, L.topBar, 12.0f, chCol, 0.08f, MiMOLookAndFeel::borderSubtle, 1.2f, 0.96f);
        for (int i = 0; i < 4; ++i)
        {
            const auto ch = static_cast<OnboardingChapter>(i);
            const juce::Colour pc = OnboardingController::getChapterColour(ch);
            const bool active = (st.activeChapter == ch);
            const bool done = comp.badgeStore.isChapterDone(i);
            const bool hov = (st.hoveredChapterPill == i);

            ui::drawStudioPanel(g, L.chapterPills[i], 8.0f, pc,
                                active ? 0.30f : (done ? 0.16f : (hov ? 0.12f : 0.04f)),
                                active ? pc : (done ? pc.withAlpha(0.55f) : MiMOLookAndFeel::borderSubtle),
                                active ? 1.5f : 1.0f, 0.96f);
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font("Segoe UI", 11.0f, active ? juce::Font::bold : juce::Font::plain));
            const juce::String lbl = OnboardingController::getChapterName(ch)
                + (done ? juce::String::fromUTF8(" \xe2\x9c\x93") : "");
            g.drawText(lbl, L.chapterPills[i].toNearestInt(), juce::Justification::centred, true);
        }

        ui::drawStudioPanel(g, L.badgesBtn, 8.0f, MiMOLookAndFeel::familyTempo,
                            L.badgesBtn.contains(st.lastMouse) ? 0.28f : 0.14f,
                            MiMOLookAndFeel::familyTempo.withAlpha(0.65f), 1.1f, 0.96f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font("Segoe UI", 11.0f, juce::Font::bold));
        g.drawText(juce::String::fromUTF8("\xe2\x98\x85 ") + juce::String(comp.badgeStore.getUnlockedCount()) + "/6",
                   L.badgesBtn.toNearestInt(), juce::Justification::centred);

        const juce::Colour rstCol = st.resetTutorialArmed ? MiMOLookAndFeel::crayonCherry : MiMOLookAndFeel::inkMuted;
        ui::drawStudioPanel(g, L.resetBtn, 8.0f, rstCol,
                            st.resetTutorialArmed ? 0.30f : (L.resetBtn.contains(st.lastMouse) ? 0.20f : 0.08f),
                            rstCol.withAlpha(st.resetTutorialArmed ? 0.9f : 0.45f), 1.0f, 0.96f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font("Segoe UI", st.resetTutorialArmed ? 10.5f : 13.0f, juce::Font::bold));
        g.drawText(st.resetTutorialArmed ? "Sicuro?" : juce::String::fromUTF8("\xe2\x86\xba"),
                   L.resetBtn.toNearestInt(), juce::Justification::centred);

        ui::drawStudioPanel(g, L.closeTourBtn, 8.0f, MiMOLookAndFeel::crayonCherry,
                            L.closeTourBtn.contains(st.lastMouse) ? 0.32f : 0.14f,
                            MiMOLookAndFeel::crayonCherry.withAlpha(0.5f), 1.0f, 0.96f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.drawText("X", L.closeTourBtn.toNearestInt(), juce::Justification::centred);

        // 3. Fumetto vivo con il personaggio MiMO (testo chiaro, essenziale e leggibile subito)
        const float fadeAlpha = juce::jlimit(0.15f, 1.0f, st.cardFade);
        g.setOpacity(fadeAlpha);
        const float bob = std::sin(st.haloPhase * 1.15f) * 3.5f;
        MiMOMascotChat::paintMascot(g, comp.isDarkMode, L.mascotRect, bob, fadeAlpha);

        const juce::Point<float> tailTip(
            L.mascotRect.getCentreX() < L.bubbleRect.getCentreX() ? L.mascotRect.getRight() - 10.0f : L.mascotRect.getX() + 10.0f,
            L.mascotRect.getY() + 36.0f + bob);
        MiMOMascotChat::paintSpeechBubble(g, L.bubbleRect, tailTip, chCol, comp.isDarkMode, fadeAlpha);

        const int totalSub = OnboardingController::getSubStepCount(st.activeChapter);
        const bool isDarkBubble = comp.isDarkMode;
        const juce::Colour tagCol = isDarkBubble ? juce::Colour(0xFFFFD166) : chCol.darker(0.15f);
        const juce::Colour titleCol = isDarkBubble ? juce::Colour(0xFFFFE57F) : MiMOLookAndFeel::fountainInk;
        const juce::Colour bodyCol = isDarkBubble ? juce::Colour(0xFFF9FAFB) : MiMOLookAndFeel::fountainInk;

        g.setColour(tagCol);
        g.setFont(juce::Font("Segoe UI", 10.5f, juce::Font::bold));
        g.drawText("MiMO  " + juce::String::fromUTF8("\xc2\xb7 ") + OnboardingController::getChapterName(st.activeChapter).toUpperCase()
                       + " " + juce::String(st.activeSubStep + 1) + "/" + juce::String(totalSub),
                   static_cast<int>(L.bubbleRect.getX() + 18.0f), static_cast<int>(L.bubbleRect.getY() + 11.0f),
                   static_cast<int>(L.bubbleRect.getWidth() - 36.0f), 15, juce::Justification::centredLeft);

        const float actionTop = (!L.recoveryBtn.isEmpty() ? L.recoveryBtn.getY()
                               : (!L.audioWarnBtn.isEmpty() ? L.audioWarnBtn.getY() : L.showMeBtn.getY()));
        const bool showNote = st.playfulNote.isNotEmpty() && (st.recoveryAction != 0 || st.idleSeconds > 12.0f);
        const float noteH = showNote ? 22.0f : 0.0f;
        const float descTop = L.bubbleRect.getY() + 28.0f;
        const float descBot = actionTop - noteH - 6.0f;
        const juce::Rectangle<float> textBox(L.bubbleRect.getX() + 18.0f, descTop,
                                             L.bubbleRect.getWidth() - 36.0f, juce::jmax(56.0f, descBot - descTop));
        const auto titleStr = OnboardingController::getPrompt5Words(st);
        const auto chunks = MiMOMascotChat::splitSpeechChunksToFit(
            OnboardingController::getStepExplanation(st), titleStr, textBox.getWidth(), textBox.getHeight());
        const int cIdx = juce::jlimit(0, juce::jmax(0, static_cast<int>(chunks.size()) - 1), st.chatChunkIdx);
        const bool hasMore = (cIdx + 1 < static_cast<int>(chunks.size()));
        MiMOMascotChat::drawComicBubbleText(g, textBox, titleStr, chunks[static_cast<size_t>(cIdx)],
                                            st.textRevealChars, hasMore, cIdx, static_cast<int>(chunks.size()),
                                            titleCol, bodyCol, st.haloPhase);

        if (showNote)
        {
            const juce::Colour noteCol = (st.recoveryAction != 0) ? juce::Colour(0xFFFFB4A2) : tagCol;
            g.setColour(isDarkBubble ? noteCol : MiMOLookAndFeel::crayonCherry);
            g.setFont(juce::Font("Segoe UI", 11.4f, juce::Font::bold));
            g.drawText(st.playfulNote,
                       static_cast<int>(L.bubbleRect.getX() + 18.0f), static_cast<int>(actionTop - 22.0f),
                       static_cast<int>(L.bubbleRect.getWidth() - 36.0f), 18, juce::Justification::centredLeft, true);
        }

        if (!L.recoveryBtn.isEmpty())
        {
            ui::drawStudioPanel(g, L.recoveryBtn, 8.0f, MiMOLookAndFeel::crayonCherry,
                                L.recoveryBtn.contains(st.lastMouse) ? 0.34f : 0.20f,
                                MiMOLookAndFeel::crayonCherry, 1.2f, 0.98f);
            g.setColour(bodyCol);
            g.setFont(juce::Font("Segoe UI", 11.2f, juce::Font::bold));
            g.drawText("Risolvi", L.recoveryBtn.toNearestInt(), juce::Justification::centred);
        }
        else if (!L.audioWarnBtn.isEmpty())
        {
            ui::drawStudioPanel(g, L.audioWarnBtn, 8.0f, MiMOLookAndFeel::alarmRed, 0.22f,
                                MiMOLookAndFeel::alarmRed, 1.1f, 0.96f);
            g.setColour(bodyCol);
            g.setFont(juce::Font("Segoe UI", 11.0f, juce::Font::bold));
            g.drawText("Attiva Audio", L.audioWarnBtn.toNearestInt(), juce::Justification::centred);
        }

        const juce::Colour btnInk = isDarkBubble ? juce::Colours::white : MiMOLookAndFeel::fountainInk;
        const juce::Colour btnOutline = isDarkBubble ? juce::Colour(0xFFFFD166) : chCol;
        ui::drawStudioPanel(g, L.showMeBtn, 7.0f, btnOutline,
                            L.showMeBtn.contains(st.lastMouse) ? 0.28f : 0.14f,
                            btnOutline.withAlpha(0.75f), 1.2f, 0.96f);
        g.setColour(btnInk);
        g.setFont(juce::Font("Segoe UI", 11.0f, juce::Font::bold));
        g.drawText("Mostramelo", L.showMeBtn.toNearestInt(), juce::Justification::centred);

        ui::drawStudioPanel(g, L.nextBtn, 7.0f, btnOutline,
                            L.nextBtn.contains(st.lastMouse) ? 0.42f : 0.26f,
                            btnOutline, 1.3f, 0.98f);
        g.setColour(btnInk);
        g.drawText(juce::String::fromUTF8("Avanti \xe2\x86\x92"), L.nextBtn.toNearestInt(), juce::Justification::centred);
        g.setOpacity(1.0f);
    }

    // 4. Banner Adattamento Silenzioso
    if (st.showFullModeBanner)
    {
        const auto L = computeOverlayLayout(comp);
        ui::drawStudioPanel(g, L.adaptiveBanner, 12.0f, MiMOLookAndFeel::familyInput, 0.16f,
                            MiMOLookAndFeel::familyInput.withAlpha(0.8f), 1.3f, 0.98f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font("Segoe UI", 11.5f, juce::Font::bold));
        g.drawText("Vista Completa disponibile",
                   static_cast<int>(L.adaptiveBanner.getX() + 14.0f), static_cast<int>(L.adaptiveBanner.getY()),
                   230, static_cast<int>(L.adaptiveBanner.getHeight()), juce::Justification::centredLeft);

        ui::drawStudioPanel(g, L.adaptiveAcceptBtn, 7.0f, MiMOLookAndFeel::familyMix, 0.32f,
                            MiMOLookAndFeel::familyMix, 1.1f, 0.96f);
        g.setFont(juce::Font("Segoe UI", 11.0f, juce::Font::bold));
        g.drawText("Attiva", L.adaptiveAcceptBtn.toNearestInt(), juce::Justification::centred);

        ui::drawStudioPanel(g, L.adaptiveDismissBtn, 7.0f, MiMOLookAndFeel::inkMuted, 0.12f,
                            MiMOLookAndFeel::borderSubtle, 1.0f, 0.96f);
        g.setColour(MiMOLookAndFeel::inkMuted);
        g.drawText("Essenziale", L.adaptiveDismissBtn.toNearestInt(), juce::Justification::centred);
    }
}

bool OnboardingOverlay::handleMouseDown(MainComponent& comp, const juce::Point<float>& pt)
{
    auto& st = comp.onboarding;
    const auto L = computeOverlayLayout(comp);

    if (st.showFullModeBanner && L.adaptiveBanner.contains(pt))
    {
        if (L.adaptiveAcceptBtn.contains(pt))
            OnboardingController::acceptFullModeBanner(comp);
        else
            OnboardingController::dismissFullModeBanner(comp);
        return true;
    }

    if (st.phase != OnboardingPhase::Active)
        return false;

    if (L.topBar.contains(pt))
    {
        if (L.resetBtn.contains(pt))
        {
            if (st.resetTutorialArmed)
                OnboardingController::resetAndRestartTutorial(comp);
            else
            {
                st.resetTutorialArmed = true;
                comp.repaint();
            }
            return true;
        }
        st.resetTutorialArmed = false;
        if (L.closeTourBtn.contains(pt))
        {
            OnboardingController::closeTour(comp, false);
            return true;
        }
        if (L.badgesBtn.contains(pt))
        {
            BadgeShowcaseOverlay::open(comp);
            return true;
        }
        for (int i = 0; i < 4; ++i)
        {
            if (L.chapterPills[i].contains(pt))
            {
                OnboardingController::selectChapter(comp, static_cast<OnboardingChapter>(i));
                return true;
            }
        }
        return true;
    }
    st.resetTutorialArmed = false;

    if (L.coachCard.contains(pt))
    {
        if (!L.recoveryBtn.isEmpty() && L.recoveryBtn.contains(pt))
        {
            OnboardingController::applyRecoveryFix(comp);
            return true;
        }
        if (!L.audioWarnBtn.isEmpty() && L.audioWarnBtn.contains(pt))
        {
            comp.appMasterVolume.store(1.0f);
            comp.audioEngine.setMasterVolume(1.0f);
            comp.audioStudioModalOpen = true;
            comp.settingsModalTab = 0;
            comp.repaint();
            return true;
        }

        if (L.showMeBtn.contains(pt))
        {
            OnboardingController::prepareSidebarForCurrentStep(comp);
            OnboardingController::centerOnCurrentTarget(comp);
            comp.repaint();
            return true;
        }
        if (L.nextBtn.contains(pt))
        {
            OnboardingController::advanceSubStep(comp);
            return true;
        }
        const auto chunks = getCurrentSpeechChunks(comp);
        const int cIdx = juce::jlimit(0, juce::jmax(0, static_cast<int>(chunks.size()) - 1), st.chatChunkIdx);
        const float fullLen = static_cast<float>(chunks[static_cast<size_t>(cIdx)].length());
        if (st.textRevealChars < fullLen - 0.5f)
            st.textRevealChars = fullLen;
        else if (cIdx + 1 < static_cast<int>(chunks.size()))
            { st.chatChunkIdx = cIdx + 1; st.textRevealChars = 0.0f; }
        comp.repaint();
        return true;
    }

    // Pass-through trasparente verso Sidebar destra, Canvas, Dock, Timeline, Live!
    return false;
}

bool OnboardingOverlay::handleMouseMove(MainComponent& comp, const juce::Point<float>& pt)
{
    auto& st = comp.onboarding;
    st.lastMouse = pt;

    const auto L = computeOverlayLayout(comp);
    if (st.showFullModeBanner && L.adaptiveBanner.contains(pt))
    {
        comp.setMouseCursor(juce::MouseCursor::PointingHandCursor);
        return true;
    }
    if (st.phase != OnboardingPhase::Active)
        return false;

    int newHovPill = -1;
    for (int i = 0; i < 4; ++i)
        if (L.chapterPills[i].contains(pt)) { newHovPill = i; break; }
    st.hoveredChapterPill = newHovPill;

    if (L.topBar.contains(pt) || L.coachCard.contains(pt))
    {
        const auto chunks = getCurrentSpeechChunks(comp);
        const int cIdx = juce::jlimit(0, juce::jmax(0, static_cast<int>(chunks.size()) - 1), st.chatChunkIdx);
        const bool canClickBubble = L.bubbleRect.contains(pt) &&
            (st.textRevealChars < static_cast<float>(chunks[static_cast<size_t>(cIdx)].length()) - 0.5f ||
             cIdx + 1 < static_cast<int>(chunks.size()));
        const bool overBtn = (newHovPill >= 0 || canClickBubble ||
                              L.badgesBtn.contains(pt) || L.resetBtn.contains(pt) || L.closeTourBtn.contains(pt) ||
                              L.showMeBtn.contains(pt) || L.nextBtn.contains(pt) ||
                              (!L.recoveryBtn.isEmpty() && L.recoveryBtn.contains(pt)) ||
                              (!L.audioWarnBtn.isEmpty() && L.audioWarnBtn.contains(pt)));
        comp.setMouseCursor(overBtn ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        comp.repaint();
        return true;
    }
    return false;
}

std::vector<juce::String> OnboardingOverlay::getCurrentSpeechChunks(MainComponent& comp)
{
    const auto L = computeOverlayLayout(comp);
    const float actionTop = !L.recoveryBtn.isEmpty() ? L.recoveryBtn.getY()
                          : (!L.audioWarnBtn.isEmpty() ? L.audioWarnBtn.getY() : L.showMeBtn.getY());
    const float noteH = (comp.onboarding.playfulNote.isNotEmpty() && (comp.onboarding.recoveryAction != 0 || comp.onboarding.idleSeconds > 12.0f)) ? 22.0f : 0.0f;
    const float textH = juce::jmax(56.0f, actionTop - noteH - 6.0f - (L.bubbleRect.getY() + 28.0f));
    return MiMOMascotChat::splitSpeechChunksToFit(OnboardingController::getStepExplanation(comp.onboarding),
        OnboardingController::getPrompt5Words(comp.onboarding), L.bubbleRect.getWidth() - 36.0f, textH);
}

bool OnboardingOverlay::handleKeyPressed(MainComponent& comp, const juce::KeyPress& key)
{
    if (comp.onboarding.phase != OnboardingPhase::Active)
        return false;
    if (key == juce::KeyPress::escapeKey)
    {
        OnboardingController::closeTour(comp, comp.onboarding.preTourBackup.has_value());
        return true;
    }
    return false;
}

} // namespace mimo
