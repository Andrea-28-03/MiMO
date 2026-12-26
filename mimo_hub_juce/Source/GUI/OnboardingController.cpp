#include "OnboardingController.h"
#include "OnboardingOverlay.h"
#include "MainComponent.h"
#include "PresetCatalog.h"
#include "CanvasGraphEditor.h"
#include "CanvasInteraction.h"
#include "CanvasLayoutSolver.h"
#include "SidebarComponent.h"
#include "ManifestoPosterView.h"
#include "BadgeShowcaseOverlay.h"
#include "LiveAlbumView.h"
#include "MiMOMascotChat.h"
#include "../Data/LibraryManager.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace mimo
{

namespace
{

bool cableExistsBetween(const std::vector<CanvasCable>& cables, const juce::String& src, const juce::String& dst) noexcept
{
    for (const auto& c : cables)
        if (c.sourceNodeId == src && c.targetNodeId == dst)
            return true;
    return false;
}

void lerpRect(juce::Rectangle<float>& cur, const juce::Rectangle<float>& dst, float a) noexcept
{
    cur.setPosition(cur.getX() + (dst.getX() - cur.getX()) * a, cur.getY() + (dst.getY() - cur.getY()) * a);
    cur.setSize(cur.getWidth() + (dst.getWidth() - cur.getWidth()) * a, cur.getHeight() + (dst.getHeight() - cur.getHeight()) * a);
}

} // namespace

const CatalogItem* OnboardingController::findCatalogItem(const MainComponent& comp, const juce::String& id) noexcept
{
    for (const auto& item : comp.instrumentCatalog) if (item.id == id) return &item;
    for (const auto& item : comp.effectCatalog)     if (item.id == id) return &item;
    for (const auto& item : comp.utilityCatalog)    if (item.id == id) return &item;
    for (const auto& item : PresetCatalog::getHardwareCatalog()) if (item.id == id) return &item;
    return nullptr;
}

CanvasNode* OnboardingController::findNodeMutable(MainComponent& comp, const juce::String& id) noexcept
{
    for (auto& n : comp.nodes) if (n.id == id) return &n;
    return nullptr;
}

const CanvasNode* OnboardingController::findNodeConst(const MainComponent& comp, const juce::String& id) noexcept
{
    for (const auto& n : comp.nodes) if (n.id == id) return &n;
    return nullptr;
}

juce::String OnboardingController::resolveOrEnsureMixerId(MainComponent& comp)
{
    for (const auto& n : comp.nodes)
        if (n.type == NodeType::SongMixer)
            return n.id;

    float mixX = 515.0f, mixY = -120.0f;
    if (const auto* rpi = findNodeConst(comp, "rockpi"))
        { mixX = rpi->pos.x + rpi->size.x + 340.0f; mixY = rpi->pos.y; }

    CanvasNode mixerNode;
    mixerNode.id = "song-mixer-1";
    mixerNode.type = NodeType::SongMixer;
    mixerNode.label = "Song Part Mixer";
    mixerNode.subtitle = "Arrangiamento Canzone & Sommatore";
    mixerNode.pos = { mixX, mixY };
    mixerNode.targetPos = mixerNode.pos;
    mixerNode.crayonColour = MiMOLookAndFeel::familyMix;
    mixerNode.hasInstrument = false;
    MixerChannel ch1("Canale 1", 0.0f, 0.0f, 0.0f, 1.0f, false, false, 0.0f);
    ch1.isAutoMimo = false;
    ch1.inputPinId = "audio:ch1";
    mixerNode.mixerChannels = { ch1 };
    mixerNode.size = { 10.0f + 92.0f + 4.0f + 86.0f + 12.0f, 496.0f };
    mixerNode.directParams = { { "vol", "Master Vol", 0.0f, 1.5f, 1.0f, 1.0f, "", true } };
    comp.nodes.push_back(mixerNode);
    return mixerNode.id;
}

juce::String OnboardingController::ensureMimoCoreAndMixer(MainComponent& comp)
{
    if (findNodeConst(comp, "rockpi") == nullptr)
    {
        CanvasNode rockPi;
        rockPi.id = "rockpi"; rockPi.type = NodeType::RockPiCentral; rockPi.label = "MiMO Core";
        rockPi.subtitle = "Hub I2C + Audio (5 Porte)"; rockPi.pos = { -175.0f, -120.0f }; rockPi.targetPos = rockPi.pos;
        rockPi.size = { 350.0f, 218.0f }; rockPi.crayonColour = MiMOLookAndFeel::familyInput;
        comp.nodes.push_back(rockPi);
    }
    const juce::String mixerId = resolveOrEnsureMixerId(comp);
    if (!cableExistsBetween(comp.cables, "rockpi", mixerId))
        comp.cables.push_back({ "c-onb-pi-mix", "rockpi", "audio:out", mixerId, "audio:mimo", false, MiMOLookAndFeel::fountainInk, {} });
    return mixerId;
}

void OnboardingController::removeNodeAndCables(MainComponent& comp, const juce::String& nodeId)
{
    if (nodeId.isEmpty()) return;
    comp.cables.erase(std::remove_if(comp.cables.begin(), comp.cables.end(),
        [&nodeId](const CanvasCable& c) { return c.sourceNodeId == nodeId || c.targetNodeId == nodeId; }), comp.cables.end());
    comp.nodes.erase(std::remove_if(comp.nodes.begin(), comp.nodes.end(),
        [&nodeId](const CanvasNode& n) { return n.id == nodeId; }), comp.nodes.end());
    if (comp.selectedNodeId == nodeId) comp.selectedNodeId.clear();
}

void OnboardingController::openFirstLaunchFlow(MainComponent& comp)
{
    mimo::data::LibraryManager::instance().ensureDefaultHierarchy();
    mimo::data::LibraryManager::instance().markFirstRunCompleted(true);
    comp.libraryWizardOpen = false;
    buildPlayableStarterGraph(comp);
    comp.onboarding.shownChapterPosters[0] = true;
    if (!comp.badgeStore.isManifestoViewed()) ManifestoPosterView::open(comp, true, 0, true, 0);
    else startOrResumeChapter(comp, OnboardingChapter::Sound, false);
}

void OnboardingController::buildPlayableStarterGraph(MainComponent& comp)
{
    comp.nodes.clear(); comp.cables.clear(); comp.groups.clear();
    comp.selectedNodeId.clear(); comp.selectedNodeIds.clear();
    comp.qwertyKeyboardEnabled = false; comp.qwertyTargetNodeId.clear();
    auto& st = comp.onboarding;
    st.starterInstId.clear(); st.starterKbdId.clear(); st.starterEffectId.clear();
    st.starterRhythmId.clear(); st.starterDrumVoiceId.clear(); st.starterMotionId.clear();
    st.recoveryAction = 0; st.playfulNote.clear(); st.idleSeconds = 0.0f; st.resetTutorialArmed = false;

    st.starterMixerId = ensureMimoCoreAndMixer(comp);
    comp.activeTab = ActiveTab::Studio; comp.sidebarOpen = false; comp.canvasZoom = 0.90f;
    comp.canvasOffset = { static_cast<float>(comp.getWidth()) * 0.42f, static_cast<float>(comp.getHeight()) * 0.44f };
    comp.audioEngine.getGlobalTransport().stopAndRewind();
    comp.updateHardwareDeviceStates(); comp.syncAudioRoutes(); comp.repaint();
}

void OnboardingController::resetAndRestartTutorial(MainComponent& comp)
{
    const auto savedMimeHand = comp.onboarding.mimeHand;
    comp.badgeStore.resetAll();
    comp.onboarding = OnboardingState{};
    comp.onboarding.mimeHand = savedMimeHand;
    comp.badgeShowcase.resetTutorialArmed = false;
    comp.badgeShowcase.isOpen = false;

    buildPlayableStarterGraph(comp);
    comp.saveSettings();

    comp.onboarding.shownChapterPosters[0] = true;
    ManifestoPosterView::open(comp, true, 0, true, 0);
}

void OnboardingController::selectChapter(MainComponent& comp, OnboardingChapter chapter)
{
    auto& st = comp.onboarding;
    st.phase = OnboardingPhase::Active;
    st.activeChapter = chapter;
    st.cardFade = 0.0f;
    st.idleSeconds = 0.0f;
    st.playfulNote.clear();
    st.resetTutorialArmed = false;

    const int ci = static_cast<int>(chapter);
    const int count = getSubStepCount(chapter);
    int firstUndone = 0;
    while (firstUndone < count - 1 && st.stepDone[ci][firstUndone])
        ++firstUndone;
    st.activeSubStep = firstUndone;

    if (chapter == OnboardingChapter::Sound ||
        chapter == OnboardingChapter::RhythmBand ||
        chapter == OnboardingChapter::BodyVoice)
    {
        comp.activeTab = ActiveTab::Studio;
        st.starterMixerId = ensureMimoCoreAndMixer(comp);

        if (findNodeConst(comp, st.starterKbdId) == nullptr)    st.starterKbdId.clear();
        if (findNodeConst(comp, st.starterInstId) == nullptr)   st.starterInstId.clear();
        if (findNodeConst(comp, st.starterEffectId) == nullptr) st.starterEffectId.clear();
        if (findNodeConst(comp, st.starterRhythmId) == nullptr) st.starterRhythmId.clear();
        if (findNodeConst(comp, st.starterMotionId) == nullptr) st.starterMotionId.clear();
        for (const auto& n : comp.nodes)
        {
            if (st.starterKbdId.isEmpty() && n.type == NodeType::HardwareModule && !n.id.startsWithIgnoreCase("hw-midi-controller"))
                st.starterKbdId = n.id;
            if (st.starterInstId.isEmpty() && n.type == NodeType::InstrumentNode && n.hasInstrument && !CanvasGraphHelper::isUtilityNodeId(n.id))
                st.starterInstId = n.id;
            if (st.starterEffectId.isEmpty() && (n.type == NodeType::NestedEffect || n.id.startsWithIgnoreCase("fx-")))
                st.starterEffectId = n.id;
            if (st.starterRhythmId.isEmpty() && (n.id.startsWith("util-drum-grid") || n.id.startsWith("util-circle") || n.id.startsWith("buddy-drummer")))
                st.starterRhythmId = n.id;
            if (st.starterMotionId.isEmpty() && (n.isHandVisionNode() || n.id.startsWith("hw-midi-controller") || n.id.startsWith("mod-") || n.id.startsWith("buddy-vocal")))
                st.starterMotionId = n.id;
        }
    }
    else if (chapter == OnboardingChapter::TimelineLive && st.activeSubStep == 0 && comp.activeTab != ActiveTab::Timeline)
    {
        comp.activeTab = ActiveTab::Studio;
    }

    evaluateCanvasReality(comp);
    prepareSidebarForCurrentStep(comp);
    centerOnCurrentTarget(comp);
    comp.syncAudioRoutes();
    comp.repaint();
}

void OnboardingController::centerOnCurrentTarget(MainComponent& comp)
{
    auto& st = comp.onboarding;
    if (comp.activeTab != ActiveTab::Studio)
        return;

    juce::Rectangle<float> focusWorld;
    bool hasFocus = false;
    auto includeRect = [&](juce::Rectangle<float> r) noexcept
    {
        if (r.isEmpty()) return;
        focusWorld = hasFocus ? focusWorld.getUnion(r) : r;
        hasFocus = true;
    };
    auto includeNode = [&](const juce::String& id) noexcept
    {
        if (const auto* n = findNodeConst(comp, id))
            includeRect({ n->pos.x, n->pos.y, n->size.x, n->size.y });
    };

    if (st.activeChapter == OnboardingChapter::Sound)
    {
        if (st.activeSubStep == 0)
        {
            includeNode("rockpi");
            const auto slot = CanvasLayoutSolver::findFreeWorldSlot(comp, SemanticZone::LeftInput, { 280.0f, 170.0f });
            includeRect({ slot.x, slot.y, 280.0f, 170.0f });
        }
        else if (st.activeSubStep == 1)
        {
            includeNode(st.starterKbdId.isNotEmpty() ? st.starterKbdId : "rockpi");
            if (st.starterInstId.isNotEmpty())
                includeNode(st.starterInstId);
            else
            {
                const auto slot = CanvasLayoutSolver::findFreeWorldSlot(comp, SemanticZone::LowerLeftInstrument, { 265.0f, 155.0f }, {}, st.starterKbdId);
                includeRect({ slot.x, slot.y, 265.0f, 155.0f });
            }
        }
        else
        {
            includeNode("rockpi");
            includeNode(st.starterMixerId);
            if (st.starterEffectId.isNotEmpty())
                includeNode(st.starterEffectId);
            else
            {
                const auto slot = CanvasLayoutSolver::findFreeWorldSlot(comp, SemanticZone::CableMidEffect, { 245.0f, 145.0f });
                includeRect({ slot.x, slot.y, 245.0f, 145.0f });
            }
        }
    }
    else if (st.activeChapter == OnboardingChapter::RhythmBand)
    {
        if (st.activeSubStep == 0)
        {
            includeNode("rockpi");
            const auto slot = CanvasLayoutSolver::findFreeWorldSlot(comp, SemanticZone::LowerRhythm, { 260.0f, 148.0f });
            includeRect({ slot.x, slot.y, 260.0f, 148.0f });
        }
        else
            includeNode(st.starterRhythmId.isNotEmpty() ? st.starterRhythmId : "rockpi");
    }
    else if (st.activeChapter == OnboardingChapter::BodyVoice)
    {
        if (st.activeSubStep == 0)
        {
            includeNode("rockpi");
            const auto slot = CanvasLayoutSolver::findFreeWorldSlot(comp, SemanticZone::UpperModulator, { 255.0f, 142.0f });
            includeRect({ slot.x, slot.y, 255.0f, 142.0f });
        }
        else
            includeNode(st.starterMotionId.isNotEmpty() ? st.starterMotionId : st.starterInstId);
    }

    if (!hasFocus)
        includeNode("rockpi");
    if (!hasFocus)
        return;

    const float fw = static_cast<float>(juce::jmax(800, comp.getWidth()));
    const float fh = static_cast<float>(juce::jmax(600, comp.getHeight()));
    const float leftSafe = 24.0f;
    const float rightSafe = comp.sidebarOpen ? (fw - 320.0f) : (fw - 24.0f);
    const float topSafe = 68.0f;
    const float botSafe = fh - (comp.qwertyKeyboardEnabled ? 144.0f : 94.0f);
    const float safeW = juce::jmax(240.0f, rightSafe - leftSafe);
    const float safeH = juce::jmax(200.0f, botSafe - topSafe);

    if (focusWorld.getWidth() * comp.canvasZoom > safeW * 0.90f ||
        focusWorld.getHeight() * comp.canvasZoom > safeH * 0.88f)
    {
        const float fitZ = std::min((safeW * 0.86f) / std::max(120.0f, focusWorld.getWidth()),
                                    (safeH * 0.84f) / std::max(120.0f, focusWorld.getHeight()));
        comp.canvasZoom = juce::jlimit(0.74f, 0.92f, fitZ);
    }

    const juce::Point<float> safeCenter(leftSafe + safeW * 0.5f, topSafe + safeH * 0.5f);
    st.panTarget = safeCenter - focusWorld.getCentre() * comp.canvasZoom;
    st.panAnimActive = true;
}

void OnboardingController::notifySidebarItemDropped(MainComponent& comp, const juce::String& droppedNodeId, const CatalogItem& item)
{
    auto& st = comp.onboarding;
    if (droppedNodeId.isEmpty())
        return;

    st.idleSeconds = 0.0f;
    st.playfulNote.clear();

    const auto* dn = findNodeConst(comp, droppedNodeId);
    if (dn == nullptr)
        return;

    auto alignNearSpotlight = [&]()
    {
        if (st.phase != OnboardingPhase::Active || !st.hasSpotlight) return;
        if (auto* mut = findNodeMutable(comp, droppedNodeId))
        {
            if (mut->isAnimatingPos) return;
            const auto scrRect = comp.worldToScreenRect({ mut->pos.x, mut->pos.y, mut->size.x, mut->size.y });
            if (scrRect.getCentre().getDistanceFrom(st.targetSpotlight.getCentre()) <= 115.0f)
            {
                mut->targetPos = comp.screenToWorld(st.targetSpotlight.getTopLeft());
                mut->isAnimatingPos = true;
            }
        }
    };

    if (item.isEffect || dn->type == NodeType::NestedEffect)
    {
        st.starterEffectId = droppedNodeId;
        st.starterMixerId = ensureMimoCoreAndMixer(comp);
        comp.selectedNodeId = droppedNodeId;
        comp.sidebarOpen = false;
        alignNearSpotlight();
        CanvasLayoutSolver::resolveOverlapsSmoothly(comp, droppedNodeId);
        evaluateCanvasReality(comp);
        centerOnCurrentTarget(comp);
        notifyEffectAdded(comp, item.id);
        return;
    }

    if (st.phase == OnboardingPhase::Active && st.activeChapter == OnboardingChapter::Sound && st.activeSubStep == 0)
    {
        if (dn->type == NodeType::HardwareModule && !droppedNodeId.startsWithIgnoreCase("hw-midi-controller"))
        {
            st.starterKbdId = droppedNodeId;
            st.starterMixerId = ensureMimoCoreAndMixer(comp);
            comp.selectedNodeId = droppedNodeId;
            comp.sidebarOpen = false;
            comp.updateHardwareDeviceStates();
            alignNearSpotlight();
            CanvasLayoutSolver::resolveOverlapsSmoothly(comp, droppedNodeId);
            evaluateCanvasReality(comp);
            centerOnCurrentTarget(comp);
            return;
        }
        if (dn->type == NodeType::InstrumentNode && !CanvasGraphHelper::isUtilityNodeId(dn->id))
        {
            st.starterInstId = droppedNodeId;
            st.playfulNote = juce::String::fromUTF8("Prima posiziona e collega un Modulo ciano a MiMO Core!");
            CanvasLayoutSolver::resolveOverlapsSmoothly(comp, droppedNodeId);
            return;
        }
    }

    if (st.phase == OnboardingPhase::Active && st.activeChapter == OnboardingChapter::Sound && st.activeSubStep == 1)
    {
        if (dn->type == NodeType::InstrumentNode && !CanvasGraphHelper::isUtilityNodeId(dn->id))
        {
            st.starterInstId = droppedNodeId;
            st.starterMixerId = ensureMimoCoreAndMixer(comp);
            comp.selectedNodeId = droppedNodeId;
            comp.qwertyTargetNodeId = droppedNodeId;
            comp.sidebarOpen = false;
            alignNearSpotlight();
            CanvasLayoutSolver::resolveOverlapsSmoothly(comp, droppedNodeId);
            evaluateCanvasReality(comp);
            centerOnCurrentTarget(comp);
            return;
        }
        if (droppedNodeId.startsWith("hw-midi-keyboard") || dn->isHandVisionNode() || dn->type == NodeType::HardwareModule)
        {
            if (st.starterKbdId.isEmpty())
                st.starterKbdId = droppedNodeId;
            else
                st.starterMotionId = droppedNodeId;
            comp.updateHardwareDeviceStates();
            CanvasLayoutSolver::resolveOverlapsSmoothly(comp, droppedNodeId);
            evaluateCanvasReality(comp);
            return;
        }
    }

    if (st.phase == OnboardingPhase::Active && st.activeChapter == OnboardingChapter::RhythmBand && st.activeSubStep == 0)
    {
        const bool isRhythm = droppedNodeId.startsWith("util-") || droppedNodeId.startsWith("buddy-") || item.category.containsIgnoreCase("Ritmo");
        if (isRhythm)
        {
            st.starterRhythmId = droppedNodeId;
            st.starterMixerId = ensureMimoCoreAndMixer(comp);
            comp.sidebarOpen = false;
            CanvasLayoutSolver::resolveOverlapsSmoothly(comp, droppedNodeId);
            evaluateCanvasReality(comp);
            centerOnCurrentTarget(comp);
            return;
        }
    }

    if (st.phase == OnboardingPhase::Active && st.activeChapter == OnboardingChapter::BodyVoice && st.activeSubStep == 0)
    {
        const bool isBodyMod = (dn->type == NodeType::HardwareModule) || droppedNodeId.startsWith("mod-") ||
                               droppedNodeId.startsWith("buddy-vocal") || dn->isHandVisionNode();
        if (isBodyMod)
        {
            st.starterMotionId = droppedNodeId;
            if (droppedNodeId.startsWith("buddy-vocal-sketch"))
                comp.startRealMicrophone();
            if (dn->isHandVisionNode() || dn->type == NodeType::HardwareModule)
                comp.updateHardwareDeviceStates();
            comp.sidebarOpen = false;
            CanvasLayoutSolver::resolveOverlapsSmoothly(comp, droppedNodeId);
            evaluateCanvasReality(comp);
            centerOnCurrentTarget(comp);
        }
    }
}

void OnboardingController::completeSubStep(MainComponent& comp, OnboardingChapter ch, int subStep)
{
    auto& st = comp.onboarding;
    const int ci = juce::jlimit(0, 3, static_cast<int>(ch));
    const int si = juce::jlimit(0, 2, subStep);
    const bool wasAlreadyDone = st.stepDone[ci][si];
    st.stepDone[ci][si] = true;
    st.stepPulse = 1.0f;
    st.idleSeconds = 0.0f;
    st.playfulNote.clear();

    const int count = getSubStepCount(ch);
    bool allDone = true;
    for (int i = 0; i < count; ++i)
        if (!st.stepDone[ci][i]) { allDone = false; break; }

    if (allDone)
    {
        const auto unlocked = comp.badgeStore.markChapterDone(ci, "onboarding");
        if (!unlocked.empty())
            BadgeShowcaseOverlay::triggerUnlockCelebration(comp, unlocked.front());
        if (ci >= 0 && ci <= 2)
        {
            const int rewardPoster = ci + 1;
            if (!st.shownChapterPosters[static_cast<size_t>(rewardPoster)])
            {
                st.shownChapterPosters[static_cast<size_t>(rewardPoster)] = true;
                ManifestoPosterView::open(comp, false, rewardPoster, true, -1);
            }
        }
    }

    if (!wasAlreadyDone && st.phase == OnboardingPhase::Active && st.activeChapter == ch && st.activeSubStep == si)
        advanceSubStep(comp);
}

bool OnboardingController::tick(MainComponent& comp, float dt)
{
    auto& st = comp.onboarding;
    bool needsRepaint = false;

    if (comp.pendingOnboardingNoteEvents > 0)
    {
        const int n = comp.pendingOnboardingNoteEvents;
        comp.pendingOnboardingNoteEvents = 0;
        for (int i = 0; i < n; ++i)
            notifyNotePlayed(comp);
    }

    if (st.phase == OnboardingPhase::Active)
    {
        st.cuePhase += dt * 0.68f;
        if (st.cuePhase > 1.0f) st.cuePhase -= 1.0f;
        st.haloPhase += dt * 3.1f;
        st.idleSeconds += dt;

        const juce::String pKey = juce::String(static_cast<int>(st.activeChapter)) + ":" + juce::String(st.activeSubStep)
            + ":" + st.starterKbdId + ":" + st.starterInstId + ":" + st.starterEffectId + ":" + st.starterRhythmId + ":" + st.starterMotionId
            + ":" + juce::String(st.moduleWiredToCore ? 1 : 0) + juce::String(st.instWiredToModule ? 1 : 0)
            + juce::String(st.eyeTriggerWired ? 1 : 0) + juce::String(st.effectWiredInAudio ? 1 : 0)
            + juce::String(st.rhythmWired ? 1 : 0) + juce::String(st.modWired ? 1 : 0) + ":" + juce::String(st.recoveryAction);
        bool textAnimating = false;
        if (st.lastPromptKey != pKey)
        {
            st.lastPromptKey = pKey;
            st.chatChunkIdx = 0;
            st.textRevealChars = 0.0f;
            textAnimating = true;
        }
        else
        {
            const auto chunks = OnboardingOverlay::getCurrentSpeechChunks(comp);
            const int cIdx = juce::jlimit(0, juce::jmax(0, static_cast<int>(chunks.size()) - 1), st.chatChunkIdx);
            const float maxLen = static_cast<float>(chunks[static_cast<size_t>(cIdx)].length());
            if (st.textRevealChars < maxLen - 0.1f)
            {
                st.textRevealChars = std::min(maxLen, st.textRevealChars + dt * 88.0f);
                textAnimating = true;
            }
        }

        if (st.activeChapter == OnboardingChapter::Sound && st.activeSubStep == 1 && st.starterInstId.isNotEmpty() &&
            (st.starterKbdId == "hw-mic" || st.starterKbdId.startsWith("integrated-mic")))
        {
            static float sMicCooldown = 0.0f;
            sMicCooldown = std::max(0.0f, sMicCooldown - dt);
            if (sMicCooldown <= 0.0f && comp.realMicVelocity.load() > 0.14f)
            {
                sMicCooldown = 0.45f;
                notifyNotePlayed(comp);
            }
        }

        bool uiLerpActive = textAnimating;
        if (st.stepPulse > 0.0f) { st.stepPulse = std::max(0.0f, st.stepPulse - dt * 1.8f); uiLerpActive = true; }
        if (st.cardFade < 1.0f)  { st.cardFade = std::min(1.0f, st.cardFade + dt * 5.5f); uiLerpActive = true; }

        const bool wantShelf = comp.sidebarOpen && comp.sidebarSearchQuery.isEmpty() && !getRecommendedSidebarItems(comp).empty();
        const float shelfTarget = wantShelf ? 1.0f : 0.0f;
        if (std::abs(st.sidebarShelfAnim - shelfTarget) >= 0.005f)
        {
            st.sidebarShelfAnim += (shelfTarget - st.sidebarShelfAnim) * (1.0f - std::exp(-11.0f * dt));
            if (std::abs(st.sidebarShelfAnim - shelfTarget) < 0.005f) st.sidebarShelfAnim = shelfTarget;
            uiLerpActive = true;
        }

        const float smoothAlpha = 1.0f - std::exp(-10.0f * dt);
        if (st.hasSpotlight)
        {
            if (!st.spotlightInitialized) { st.currentSpotlight = st.targetSpotlight; st.spotlightInitialized = true; uiLerpActive = true; }
            else if (std::abs(st.currentSpotlight.getX() - st.targetSpotlight.getX()) > 0.4f ||
                     std::abs(st.currentSpotlight.getY() - st.targetSpotlight.getY()) > 0.4f ||
                     std::abs(st.currentSpotlight.getWidth() - st.targetSpotlight.getWidth()) > 0.4f ||
                     std::abs(st.currentSpotlight.getHeight() - st.targetSpotlight.getHeight()) > 0.4f)
            { lerpRect(st.currentSpotlight, st.targetSpotlight, smoothAlpha); uiLerpActive = true; }
        }
        if (st.cardInitialized && (std::abs(st.cardRect.getX() - st.targetCardRect.getX()) > 0.4f || std::abs(st.cardRect.getY() - st.targetCardRect.getY()) > 0.4f))
        { lerpRect(st.cardRect, st.targetCardRect, smoothAlpha); uiLerpActive = true; }

        if (st.panAnimActive)
        {
            comp.canvasOffset += (st.panTarget - comp.canvasOffset) * (1.0f - std::exp(-7.5f * dt));
            if (comp.canvasOffset.getDistanceFrom(st.panTarget) < 1.5f) { comp.canvasOffset = st.panTarget; st.panAnimActive = false; }
            uiLerpActive = true;
        }

        static int sEvalTick = 0;
        if ((++sEvalTick % 6) == 0) evaluateCanvasReality(comp);

        if (comp.audioEngine.getGlobalTransport().isPlaying())
        {
            st.transportStarted = true;
            if (st.activeChapter == OnboardingChapter::RhythmBand && st.activeSubStep == 1 && st.rhythmTouched)
                completeSubStep(comp, OnboardingChapter::RhythmBand, 1);
            if (st.activeChapter == OnboardingChapter::TimelineLive && st.activeSubStep == 0 && comp.activeTab == ActiveTab::Timeline)
                completeSubStep(comp, OnboardingChapter::TimelineLive, 0);
        }

        if (st.activeChapter == OnboardingChapter::BodyVoice && st.activeSubStep == 1)
        {
            if (comp.latestEyeState.hasHand || comp.latestEyeState.hasSecondaryHand || st.starterMotionId.startsWith("mod-lfo"))
            {
                st.motionActive = true;
                completeSubStep(comp, OnboardingChapter::BodyVoice, 1);
            }
        }

        static int sHaloThrottle = 0;
        if (uiLerpActive || st.hasSpotlight || ((++sHaloThrottle % 4) == 0))
            needsRepaint = true;
    }

    if (st.showFullModeBanner)
    {
        const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
        if (now >= st.bannerExpireSec)
        {
            st.showFullModeBanner = false;
            needsRepaint = true;
        }
    }

    return needsRepaint;
}

void OnboardingController::recordProSignal(MainComponent& comp, const juce::String& /*reason*/)
{
    const int nextCnt = comp.badgeStore.getProActionCount() + 1;
    comp.badgeStore.setProActionCount(nextCnt);

    if (comp.badgeStore.getAdaptiveViewLevel() == mimo::data::AdaptiveViewLevel::AdaptiveAuto &&
        !comp.badgeStore.isAdaptiveProUnlocked() &&
        !comp.onboarding.fullModePromptDismissed &&
        nextCnt >= 3)
    {
        comp.onboarding.showFullModeBanner = true;
        comp.onboarding.bannerExpireSec = juce::Time::getMillisecondCounterHiRes() * 0.001 + 14.0;
    }
}

void OnboardingController::acceptFullModeBanner(MainComponent& comp)
{
    comp.badgeStore.setAdaptiveProUnlocked(true);
    comp.badgeStore.setAdaptiveViewLevel(mimo::data::AdaptiveViewLevel::FullPro);
    comp.onboarding.showFullModeBanner = false;
    comp.saveSettings();
    comp.repaint();
}

void OnboardingController::dismissFullModeBanner(MainComponent& comp)
{
    comp.onboarding.fullModePromptDismissed = true;
    comp.onboarding.showFullModeBanner = false;
    comp.repaint();
}

void OnboardingController::startOrResumeChapter(MainComponent& comp, OnboardingChapter chapter, bool saveBackupIfDirty)
{
    auto& st = comp.onboarding;
    if (saveBackupIfDirty && !st.preTourBackup.has_value() && comp.projectDirty)
        st.preTourBackup = GraphSnapshot{ comp.nodes, comp.cables, comp.groups };

    st.phase = OnboardingPhase::Active;
    for (int c = 0; c < 4; ++c)
    {
        if (comp.badgeStore.isChapterDone(c))
        {
            const int cnt = getSubStepCount(static_cast<OnboardingChapter>(c));
            for (int s = 0; s < cnt; ++s)
                st.stepDone[c][s] = true;
        }
    }
    selectChapter(comp, chapter);
}

void OnboardingController::advanceSubStep(MainComponent& comp)
{
    auto& st = comp.onboarding;
    st.idleSeconds = 0.0f;
    st.playfulNote.clear();
    const int ci = static_cast<int>(st.activeChapter);
    const int cnt = getSubStepCount(st.activeChapter);
    if (st.activeSubStep + 1 < cnt)
    {
        ++st.activeSubStep;
        st.cardFade = 0.0f;
        evaluateCanvasReality(comp);
        prepareSidebarForCurrentStep(comp);
        centerOnCurrentTarget(comp);
    }
    else if (comp.badgeStore.isChapterDone(ci))
    {
        for (int offset = 1; offset <= 4; ++offset)
        {
            const int nextIdx = (ci + offset) % 4;
            if (!comp.badgeStore.isChapterDone(nextIdx))
            {
                selectChapter(comp, static_cast<OnboardingChapter>(nextIdx));
                return;
            }
        }
    }
    comp.repaint();
}

void OnboardingController::closeTour(MainComponent& comp, bool restoreBackup)
{
    auto& st = comp.onboarding;
    if (restoreBackup && st.preTourBackup.has_value())
    {
        comp.nodes = st.preTourBackup->nodes;
        comp.cables = st.preTourBackup->cables;
        comp.groups = st.preTourBackup->groups;
        comp.syncAudioRoutes();
        comp.updateHardwareDeviceStates();
    }
    st.preTourBackup.reset();
    st.phase = OnboardingPhase::Hidden;
    st.hasSpotlight = false;
    st.sidebarShelfAnim = 0.0f;
    st.resetTutorialArmed = false;
    comp.badgeStore.setOnboardingDismissed(true);
    comp.saveSettings();
    comp.repaint();
}

juce::String OnboardingController::getChapterName(OnboardingChapter ch)
{
    switch (ch)
    {
        case OnboardingChapter::Sound:        return "Suono";
        case OnboardingChapter::RhythmBand:   return "Ritmo & Band";
        case OnboardingChapter::BodyVoice:    return "Corpo & Voce";
        case OnboardingChapter::TimelineLive: return "Timeline & Live";
        default:                              return "MiMO";
    }
}

juce::Colour OnboardingController::getChapterColour(OnboardingChapter ch) noexcept
{
    switch (ch)
    {
        case OnboardingChapter::Sound:        return MiMOLookAndFeel::familyInstrument;
        case OnboardingChapter::RhythmBand:   return MiMOLookAndFeel::familyTempo;
        case OnboardingChapter::BodyVoice:    return MiMOLookAndFeel::familyInput;
        case OnboardingChapter::TimelineLive: return MiMOLookAndFeel::familyMix;
        default:                              return MiMOLookAndFeel::familyInput;
    }
}

void OnboardingController::prepareSidebarForCurrentStep(MainComponent& comp)
{
    const auto& st = comp.onboarding;
    if (st.phase != OnboardingPhase::Active || comp.activeTab != ActiveTab::Studio)
        return;

    const bool needCatalog = (st.activeChapter == OnboardingChapter::Sound &&
                              ((st.activeSubStep == 0 && st.starterKbdId.isEmpty()) ||
                               (st.activeSubStep == 1 && st.starterInstId.isEmpty()) ||
                               (st.activeSubStep == 2 && st.starterEffectId.isEmpty() && !st.effectWiredInAudio))) ||
                             (st.activeChapter == OnboardingChapter::RhythmBand && st.activeSubStep == 0 && st.starterRhythmId.isEmpty()) ||
                             (st.activeChapter == OnboardingChapter::BodyVoice && st.activeSubStep == 0 && st.starterMotionId.isEmpty());
    if (!needCatalog)
    {
        comp.sidebarOpen = false;
        return;
    }

    comp.sidebarOpen = true;
    comp.sidebarSearchFocused = false;
    comp.sidebarSearchQuery.clear();
    comp.integratedSectionOpen = false;
    comp.instrumentsSectionOpen = false;
    comp.effectsSectionOpen = false;
    comp.utilitiesSectionOpen = false;
    comp.visualSectionOpen = false;

    if (st.activeChapter == OnboardingChapter::Sound && st.activeSubStep == 0)
        comp.integratedSectionOpen = true;
    else if (st.activeChapter == OnboardingChapter::Sound && st.activeSubStep == 1)
    {
        comp.instrumentsSectionOpen = true;
        comp.collapsedSubFolders.erase("Piani, Corde & Acustici");
        comp.collapsedSubFolders.erase("Synth & Espressivi");
        comp.collapsedSubFolders.erase("Eolo & Vento");
    }
    else if (st.activeChapter == OnboardingChapter::Sound && st.activeSubStep == 2)
        comp.effectsSectionOpen = true;
    else if (st.activeChapter == OnboardingChapter::RhythmBand && st.activeSubStep == 0)
    {
        comp.utilitiesSectionOpen = true;
        comp.collapsedSubFolders.erase("Ritmo & Sequencer");
        comp.collapsedSubFolders.erase("Band Buddy & Stile");
    }
    else if (st.activeChapter == OnboardingChapter::BodyVoice && st.activeSubStep == 0)
    {
        comp.integratedSectionOpen = true;
        comp.utilitiesSectionOpen = true;
        comp.collapsedSubFolders.erase("Tastiere & Fader");
        comp.collapsedSubFolders.erase("Corpo & Mani (Camera)");
        comp.collapsedSubFolders.erase("Melodia & Accordi");
        comp.collapsedSubFolders.erase("Modulazione & CV");
    }
    comp.sidebarScrollY = 0.0f;
}

} // namespace mimo
