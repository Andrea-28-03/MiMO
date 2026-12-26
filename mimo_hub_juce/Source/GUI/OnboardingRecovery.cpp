#include "OnboardingController.h"
#include "MainComponent.h"
#include "PresetCatalog.h"
#include "CanvasGraphEditor.h"
#include "CanvasInteraction.h"
#include "CanvasLayoutSolver.h"
#include "LiveAlbumView.h"
#include "MiMOLookAndFeel.h"
#include <algorithm>
#include <array>

namespace mimo
{

namespace
{

bool reachesMimoCore(const std::vector<CanvasCable>& cables, const juce::String& startNodeId)
{
    if (startNodeId.isEmpty() || startNodeId == "rockpi")
        return true;

    std::vector<juce::String> frontier { startNodeId };
    std::vector<juce::String> visited { startNodeId };
    for (int hop = 0; hop < 8 && !frontier.empty(); ++hop)
    {
        std::vector<juce::String> next;
        for (const auto& cur : frontier)
        {
            for (const auto& c : cables)
            {
                if (c.isModulation || c.sourceNodeId != cur)
                    continue;
                if (c.targetNodeId == "rockpi")
                    return true;
                if (std::find(visited.begin(), visited.end(), c.targetNodeId) == visited.end())
                {
                    visited.push_back(c.targetNodeId);
                    next.push_back(c.targetNodeId);
                }
            }
        }
        frontier = std::move(next);
    }
    return false;
}

void pushDistinctCategoryItem(std::vector<CatalogItem>& out,
                              std::vector<juce::String>& usedCats,
                              const CatalogItem& cand,
                              size_t maxItems)
{
    if (out.size() >= maxItems)
        return;
    for (const auto& existing : out)
        if (existing.id == cand.id)
            return;
    const juce::String cat = cand.category.isNotEmpty() ? cand.category : "Altro";
    if (std::find(usedCats.begin(), usedCats.end(), cat) != usedCats.end())
        return;
    usedCats.push_back(cat);
    out.push_back(cand);
}

bool isEffectConnectedInAudio(const std::vector<CanvasNode>& nodes, const std::vector<CanvasCable>& cables) noexcept
{
    for (const auto& n : nodes)
    {
        if (n.type != NodeType::NestedEffect && !n.id.startsWithIgnoreCase("fx-"))
            continue;
        for (const auto& c : cables)
        {
            if (c.isModulation || c.isTrigger || c.isSync)
                continue;
            if (c.targetNodeId == n.id || c.sourceNodeId == n.id)
                return true;
        }
    }
    return false;
}

juce::String findFirstFreeRockPiPort(const std::vector<CanvasCable>& cables)
{
    for (int i = 1; i <= 5; ++i)
    {
        const juce::String p = "audio:p" + juce::String(i);
        const bool used = std::any_of(cables.begin(), cables.end(), [&](const CanvasCable& c) {
            return c.targetNodeId == "rockpi" && c.targetPinId == p;
        });
        if (!used)
            return p;
    }
    return "audio:p1";
}

juce::String findFirstParamPin(const CanvasNode& n)
{
    for (const auto& kp : n.directParams)
        if (kp.isExposed && kp.key != "vol")
            return "param:direct." + kp.key;
    for (const auto& blk : n.innerBlocks)
        for (const auto& kp : blk.params)
            if (kp.isExposed && kp.key != "vol")
                return "param:" + blk.id + "." + kp.key;
    return {};
}

juce::String buildPlayfulIdleQuip(const OnboardingState& st)
{
    if (st.activeChapter == OnboardingChapter::Sound && st.activeSubStep == 0)
        return juce::String::fromUTF8("Fermo l\xc3\xac: MiMO Core aspetta voce! Trascina una card dalla mensola destra.");
    if (st.activeChapter == OnboardingChapter::Sound && st.activeSubStep == 1)
        return juce::String::fromUTF8("Dai un tocco ai tasti A\xe2\x80\x93P o trascina una Tastiera: il mimo non suona da solo!");
    if (st.activeChapter == OnboardingChapter::Sound && st.activeSubStep == 2)
        return juce::String::fromUTF8("Quel cavo ha ancora l'aria troppo pulita... appoggiaci sopra un effetto!");
    if (st.activeChapter == OnboardingChapter::RhythmBand)
        return juce::String::fromUTF8("Anche una band minimal ha bisogno di polso: dai play al ritmo!");
    if (st.activeChapter == OnboardingChapter::BodyVoice)
        return juce::String::fromUTF8("Muovi fader, voce o webcam: i cavi blu adorano i gesti vivi.");
    return juce::String::fromUTF8("Quando sei pronto fai un salto in Timeline o scatta una Polaroid in Live!");
}

} // namespace

std::vector<CatalogItem> OnboardingController::getRecommendedSidebarItems(const MainComponent& comp)
{
    std::vector<CatalogItem> out;
    std::vector<juce::String> usedCats;
    const auto& st = comp.onboarding;
    if (st.phase != OnboardingPhase::Active)
        return out;

    auto addByIds = [&](const std::array<const char*, 6>& ids)
    {
        for (const char* id : ids)
        {
            if (id == nullptr) break;
            if (const auto* item = findCatalogItem(comp, id))
                pushDistinctCategoryItem(out, usedCats, *item, 4);
        }
    };
    auto fillFromCatalog = [&](const std::vector<CatalogItem>& cat)
    {
        for (const auto& item : cat)
            pushDistinctCategoryItem(out, usedCats, item, 4);
    };

    if (st.activeChapter == OnboardingChapter::Sound)
    {
        if (st.activeSubStep == 0)
        {
            // Webcam Mani AI per prima (effetto WOW) + gli altri 3 Moduli chiave
            static const std::array<const char*, 4> kCoreMods {{ "hw-eye", "hw-midi-keyboard", "hw-drum", "integrated-mic" }};
            for (const char* id : kCoreMods)
            {
                if (const auto* item = findCatalogItem(comp, id))
                    out.push_back(*item);
            }
        }
        else if (st.activeSubStep == 1)
        {
            addByIds({ "ins-felt-piano", "ins-synth-va", "ins-karplus-pluck", "ins-aeolian-harp", "ins-granular-cloud", nullptr });
            fillFromCatalog(comp.instrumentCatalog);
        }
        else if (st.activeSubStep == 2)
        {
            addByIds({ "fx-eco-nastro", "fx-moog-ladder", "fx-riverbero-fdn", "fx-bitcrush", "fx-chorus-bbd", nullptr });
            fillFromCatalog(comp.effectCatalog);
        }
    }
    else if (st.activeChapter == OnboardingChapter::RhythmBand && st.activeSubStep == 0)
    {
        addByIds({ "util-drum-grid-sequencer", "util-circle-sequencer", "buddy-drummer", "util-arpeggiator", "buddy-euclidean", nullptr });
        fillFromCatalog(comp.utilityCatalog);
    }
    else if (st.activeChapter == OnboardingChapter::BodyVoice && st.activeSubStep == 0)
    {
        addByIds({ "hw-eye", "hw-midi-controller", "buddy-vocal-sketch", "mod-lfo-poly", "mod-env-follower", nullptr });
    }
    return out;
}

bool OnboardingController::isSidebarItemRecommended(const MainComponent& comp, const juce::String& catalogId) noexcept
{
    const auto recs = getRecommendedSidebarItems(comp);
    for (const auto& r : recs)
        if (r.id == catalogId)
            return true;
    return false;
}

void OnboardingController::evaluateCanvasReality(MainComponent& comp)
{
    auto& st = comp.onboarding;
    if (st.phase != OnboardingPhase::Active)
        return;

    st.moduleWiredToCore = false;
    st.instWiredToModule = false;
    st.eyeTriggerWired = false;
    st.effectWiredInAudio = isEffectConnectedInAudio(comp.nodes, comp.cables);
    st.rhythmWired = false;
    st.modWired = false;
    st.guideSrcNode.clear();
    st.guideSrcPin.clear();
    st.guideDstNode.clear();
    st.guideDstPin.clear();

    // 1. MiMO Core eliminato
    if (findNodeConst(comp, "rockpi") == nullptr)
    {
        st.recoveryAction = 1;
        st.playfulNote = juce::String::fromUTF8("Ehi, hai tolto il cuore di MiMO! Clicca Risolvi per riaccenderlo.");
        return;
    }

    // 2. SongMixer eliminato
    bool hasMixer = false;
    for (const auto& n : comp.nodes)
        if (n.type == NodeType::SongMixer) { hasMixer = true; st.starterMixerId = n.id; break; }
    if (!hasMixer)
    {
        st.recoveryAction = 2;
        st.playfulNote = juce::String::fromUTF8("Il Mixer \xc3\xa8 sparito dal palco! Clicca Risolvi per ricollegarlo.");
        return;
    }

    // 3. Modulo starter cancellato durante Ch0 Step 1 o 2 -> rollback intelligente a Step 0
    if (st.starterKbdId.isNotEmpty() && findNodeConst(comp, st.starterKbdId) == nullptr)
    {
        st.starterKbdId.clear();
        for (const auto& n : comp.nodes)
        {
            if (n.type == NodeType::HardwareModule && !n.id.startsWithIgnoreCase("hw-midi-controller"))
            {
                st.starterKbdId = n.id;
                break;
            }
        }
        if (st.starterKbdId.isEmpty() && st.activeChapter == OnboardingChapter::Sound && st.activeSubStep > 0)
        {
            st.stepDone[0][0] = false;
            st.stepDone[0][1] = false;
            st.activeSubStep = 0;
            st.recoveryAction = 0;
            st.playfulNote = juce::String::fromUTF8("Ops, hai tolto il Modulo! Scegline uno nuovo dalla mensola destra.");
            prepareSidebarForCurrentStep(comp);
            centerOnCurrentTarget(comp);
            return;
        }
    }

    if (st.starterInstId.isNotEmpty() && findNodeConst(comp, st.starterInstId) == nullptr)
        st.starterInstId.clear();
    if (st.starterEffectId.isNotEmpty() && findNodeConst(comp, st.starterEffectId) == nullptr)
        st.starterEffectId.clear();
    if (st.starterEffectId.isEmpty() && st.activeChapter == OnboardingChapter::Sound && st.activeSubStep == 2)
    {
        for (const auto& n : comp.nodes)
            if (n.type == NodeType::NestedEffect || n.id.startsWithIgnoreCase("fx-"))
                { st.starterEffectId = n.id; break; }
    }
    if (st.starterRhythmId.isNotEmpty() && findNodeConst(comp, st.starterRhythmId) == nullptr)
        st.starterRhythmId.clear();
    if (st.starterMotionId.isNotEmpty() && findNodeConst(comp, st.starterMotionId) == nullptr)
        st.starterMotionId.clear();

    // Analisi connessioni reali effettuate dall'utente
    const auto* hwNode = findNodeConst(comp, st.starterKbdId);
    const bool kEye = hwNode != nullptr && hwNode->isHandVisionNode();
    const bool kMidiKbd = st.starterKbdId.startsWith("hw-midi-keyboard");

    if (st.starterKbdId.isNotEmpty())
        st.moduleWiredToCore = reachesMimoCore(comp.cables, st.starterKbdId);

    if (st.starterKbdId.isNotEmpty() && st.starterInstId.isNotEmpty())
    {
        for (const auto& c : comp.cables)
        {
            if (c.sourceNodeId != st.starterKbdId || c.targetNodeId != st.starterInstId)
                continue;
            if (kMidiKbd && c.sourcePinId == "midi:out" && c.targetPinId == "midi:in")
                st.instWiredToModule = true;
            else if (!kMidiKbd && (c.sourcePinId.startsWith("inst:") || c.targetPinId == "inst:in"))
                st.instWiredToModule = true;
            if (kEye && c.sourcePinId.startsWith("trigger:") && c.targetPinId.startsWith("trigger:"))
                st.eyeTriggerWired = true;
        }
        if (kMidiKbd && st.instWiredToModule)
        {
            if (auto* kMut = findNodeMutable(comp, st.starterKbdId))
                kMut->pcKeyboardMode = true;
            comp.qwertyKeyboardEnabled = true;
            comp.qwertyTargetNodeId = st.starterInstId;
        }
        if (kEye && st.eyeTriggerWired)
            comp.eyeGesturePinchTrig = true;
    }

    if (st.starterRhythmId.isNotEmpty())
    {
        for (const auto& c : comp.cables)
        {
            if (c.sourceNodeId == st.starterRhythmId && (c.isTrigger || c.sourcePinId == "midi:out" || c.sourcePinId == "audio:out"))
            {
                st.rhythmWired = true;
                break;
            }
        }
    }

    if (st.starterMotionId.isNotEmpty())
    {
        for (const auto& c : comp.cables)
        {
            if (c.sourceNodeId == st.starterMotionId && c.isModulation)
            {
                st.modWired = true;
                break;
            }
        }
    }

    // Imposta guida pin-to-pin e completamento automatico appena il cavo reale viene tirato
    if (st.activeChapter == OnboardingChapter::Sound)
    {
        if (st.activeSubStep == 0 && st.starterKbdId.isNotEmpty())
        {
            if (st.moduleWiredToCore)
            {
                completeSubStep(comp, OnboardingChapter::Sound, 0);
                return;
            }
            st.guideSrcNode = st.starterKbdId;
            st.guideSrcPin  = "audio:out";
            st.guideDstNode = "rockpi";
            st.guideDstPin  = findFirstFreeRockPiPort(comp.cables);
        }
        else if (st.activeSubStep == 1 && st.starterKbdId.isNotEmpty() && st.starterInstId.isNotEmpty())
        {
            if (!st.instWiredToModule)
            {
                st.guideSrcNode = st.starterKbdId;
                st.guideSrcPin  = kMidiKbd ? "midi:out" : (kEye ? "inst:dx" : "inst:out");
                st.guideDstNode = st.starterInstId;
                st.guideDstPin  = kMidiKbd ? "midi:in" : "inst:in";
            }
            else if (kEye && !st.eyeTriggerWired)
            {
                if (auto* eyeMut = findNodeMutable(comp, st.starterKbdId))
                {
                    for (auto& g : eyeMut->outputGroups)
                        if (g.id == "eye_dx" || g.parentGroup == "eye_dx")
                            g.isExpanded = true;
                }
                st.guideSrcNode = st.starterKbdId;
                st.guideSrcPin  = "trigger:dx_pinch_idx";
                st.guideDstNode = st.starterInstId;
                st.guideDstPin  = st.starterInstId.startsWith("ins-drum") ? "trigger:kick" : "trigger:in";
            }
        }
        else if (st.activeSubStep == 2)
        {
            if (st.effectWiredInAudio)
            {
                st.effectInserted = true;
                completeSubStep(comp, OnboardingChapter::Sound, 2);
                return;
            }
            if (st.starterEffectId.isNotEmpty())
            {
                st.guideSrcNode = "rockpi";
                st.guideSrcPin  = "audio:out";
                st.guideDstNode = st.starterEffectId;
                st.guideDstPin  = "audio:in";
            }
        }
    }
    else if (st.activeChapter == OnboardingChapter::RhythmBand && st.activeSubStep == 0 && st.starterRhythmId.isNotEmpty())
    {
        if (st.rhythmWired)
        {
            completeSubStep(comp, OnboardingChapter::RhythmBand, 0);
            return;
        }
        if (st.starterRhythmId.startsWith("buddy-drummer"))
        {
            st.guideSrcNode = st.starterRhythmId;
            st.guideSrcPin  = "audio:out";
            st.guideDstNode = st.starterMixerId;
            st.guideDstPin  = "audio:ch1";
        }
        else if (st.starterInstId.isNotEmpty())
        {
            st.guideSrcNode = st.starterRhythmId;
            st.guideSrcPin  = st.starterRhythmId.startsWith("util-circle") ? "trigger:ring1"
                            : (st.starterRhythmId.startsWith("util-arpeggiator") ? "midi:out" : "trigger:kick");
            st.guideDstNode = st.starterInstId;
            st.guideDstPin  = st.starterRhythmId.startsWith("util-arpeggiator") ? "midi:in"
                            : (st.starterInstId.startsWith("ins-drum") ? "trigger:kick" : "trigger:in");
        }
    }
    else if (st.activeChapter == OnboardingChapter::BodyVoice && st.activeSubStep == 0 && st.starterMotionId.isNotEmpty())
    {
        if (st.modWired)
        {
            completeSubStep(comp, OnboardingChapter::BodyVoice, 0);
            return;
        }
        if (const auto* inst = findNodeConst(comp, st.starterInstId))
        {
            const juce::String pPin = findFirstParamPin(*inst);
            if (pPin.isNotEmpty())
            {
                st.guideSrcNode = st.starterMotionId;
                st.guideSrcPin  = st.starterMotionId.startsWith("hw-eye") ? "mod:dx_y"
                                : (st.starterMotionId.startsWith("hw-midi-controller") ? "mod:cc1" : "mod:out");
                st.guideDstNode = inst->id;
                st.guideDstPin  = pPin;
            }
        }
    }

    // 4. Modulo presente ma scollegato da MiMO Core (solo dopo il Passo 0!)
    const bool waitingManualCoreWire = (st.activeChapter == OnboardingChapter::Sound && st.activeSubStep == 0 && !st.stepDone[0][0]);
    if (st.starterKbdId.isNotEmpty() && !st.moduleWiredToCore && !waitingManualCoreWire)
    {
        st.recoveryAction = 3;
        st.playfulNote = juce::String::fromUTF8("Il Modulo non arriva a MiMO Core: clicca Risolvi per tirare il cavo.");
        return;
    }

    // 5. Audio spento o volume a zero
    if (!comp.audioEngine.isRunning() || comp.appMasterVolume.load() <= 0.02f)
    {
        st.recoveryAction = 4;
        st.playfulNote = juce::String::fromUTF8("Audio spento o al minimo: clicca Risolvi per ridare voce a MiMO.");
        return;
    }

    // 6. Nodo target fuori schermo nello Studio
    if (comp.activeTab == ActiveTab::Studio)
    {
        juce::String targetId = "rockpi";
        if (st.activeChapter == OnboardingChapter::Sound && st.activeSubStep >= 1 && st.starterInstId.isNotEmpty())
            targetId = st.starterInstId;
        else if (st.activeChapter == OnboardingChapter::RhythmBand && st.starterRhythmId.isNotEmpty())
            targetId = st.starterRhythmId;
        else if (st.activeChapter == OnboardingChapter::BodyVoice && st.starterMotionId.isNotEmpty())
            targetId = st.starterMotionId;

        if (const auto* tn = findNodeConst(comp, targetId))
        {
            const auto sr = comp.worldToScreenRect({ tn->pos.x, tn->pos.y, tn->size.x, tn->size.y });
            const float visibleRight = comp.sidebarOpen ? static_cast<float>(comp.getWidth() - 310) : static_cast<float>(comp.getWidth());
            const juce::Rectangle<float> viewRect(0.0f, 54.0f, juce::jmax(100.0f, visibleRight), juce::jmax(100.0f, static_cast<float>(comp.getHeight()) - 110.0f));
            if (!sr.intersects(viewRect) && !st.panAnimActive)
            {
                st.recoveryAction = 5;
                st.playfulNote = juce::String::fromUTF8("Il modulo si \xc3\xa8 nascosto fuori vista: clicca Risolvi per centrarlo.");
                return;
            }
        }
    }

    st.recoveryAction = 0;
    if (st.idleSeconds > 12.0f && st.playfulNote.isEmpty())
        st.playfulNote = buildPlayfulIdleQuip(st);
}

void OnboardingController::applyRecoveryFix(MainComponent& comp)
{
    auto& st = comp.onboarding;
    const int action = st.recoveryAction;

    if (action == 1 || action == 2)
    {
        st.starterMixerId = ensureMimoCoreAndMixer(comp);
        if (st.starterKbdId.isNotEmpty() && !reachesMimoCore(comp.cables, st.starterKbdId))
            CanvasInteraction::autoConnectModuleToFirstFreeMimoPort(comp, st.starterKbdId);
        CanvasLayoutSolver::resolveOverlapsSmoothly(comp);
    }
    else if (action == 3)
    {
        ensureMimoCoreAndMixer(comp);
        if (st.starterKbdId.isNotEmpty())
            CanvasInteraction::autoConnectModuleToFirstFreeMimoPort(comp, st.starterKbdId);
    }
    else if (action == 4)
    {
        comp.appMasterVolume.store(1.0f);
        comp.audioEngine.setMasterVolume(1.0f);
        if (!comp.audioEngine.isRunning())
        {
            comp.audioStudioModalOpen = true;
            comp.settingsModalTab = 0;
        }
    }
    else if (action == 5)
    {
        centerOnCurrentTarget(comp);
    }

    st.recoveryAction = 0;
    st.idleSeconds = 0.0f;
    st.playfulNote.clear();
    comp.syncAudioRoutes();
    comp.repaint();
}

void OnboardingController::notifyNotePlayed(MainComponent& comp)
{
    auto& st = comp.onboarding;
    st.idleSeconds = 0.0f;
    st.playfulNote.clear();
    const bool isEye = st.starterKbdId.startsWith("hw-eye") || st.starterKbdId == "hw-webcam";
    if (!st.moduleWiredToCore || !st.instWiredToModule || (isEye && !st.eyeTriggerWired))
        return;

    if (++st.notesPlayed >= 3)
    {
        if (st.phase == OnboardingPhase::Active && st.activeChapter == OnboardingChapter::Sound && st.activeSubStep == 1)
            completeSubStep(comp, OnboardingChapter::Sound, 1);
        else
            st.stepDone[0][1] = true;
    }
}

void OnboardingController::notifyEffectAdded(MainComponent& comp, const juce::String& fxCatalogId)
{
    auto& st = comp.onboarding;
    st.idleSeconds = 0.0f;
    st.playfulNote.clear();
    if (isEffectConnectedInAudio(comp.nodes, comp.cables))
    {
        st.effectInserted = true;
        if (st.phase == OnboardingPhase::Active && st.activeChapter == OnboardingChapter::Sound && st.activeSubStep == 2)
            completeSubStep(comp, OnboardingChapter::Sound, 2);
        else
            st.stepDone[0][2] = true;
    }

    if (fxCatalogId.containsIgnoreCase("eq") || fxCatalogId.containsIgnoreCase("compressor") ||
        fxCatalogId.containsIgnoreCase("ext-vst3") || fxCatalogId.containsIgnoreCase("lua"))
        recordProSignal(comp, "fx_pro");
}

void OnboardingController::notifyManualCableDrawn(MainComponent& comp, bool isModulation)
{
    comp.onboarding.idleSeconds = 0.0f;
    comp.onboarding.playfulNote.clear();
    evaluateCanvasReality(comp);
    recordProSignal(comp, isModulation ? "mod_cable" : "audio_cable");
    if (isModulation && comp.onboarding.activeChapter == OnboardingChapter::BodyVoice && comp.onboarding.activeSubStep >= 1)
    {
        comp.onboarding.motionActive = true;
        completeSubStep(comp, OnboardingChapter::BodyVoice, 1);
    }
}

void OnboardingController::notifyParamOrSeqEdited(MainComponent& comp, const juce::String& nodeId)
{
    auto& st = comp.onboarding;
    st.idleSeconds = 0.0f;
    st.playfulNote.clear();
    if (nodeId.startsWithIgnoreCase("util-") || nodeId.startsWithIgnoreCase("buddy-") ||
        (st.starterRhythmId.isNotEmpty() && nodeId == st.starterRhythmId) ||
        nodeId.containsIgnoreCase("sequencer") || nodeId.containsIgnoreCase("drum") ||
        nodeId.containsIgnoreCase("grid") || nodeId.containsIgnoreCase("arp"))
    {
        st.rhythmTouched = true;
        if (st.phase == OnboardingPhase::Active && st.activeChapter == OnboardingChapter::RhythmBand &&
            st.activeSubStep == 1 && comp.audioEngine.getGlobalTransport().isPlaying())
            completeSubStep(comp, OnboardingChapter::RhythmBand, 1);
    }
    if (nodeId.startsWithIgnoreCase("hw-midi-controller") || nodeId.startsWithIgnoreCase("mod-lfo") ||
        nodeId.startsWithIgnoreCase("buddy-vocal-sketch") ||
        (st.starterMotionId.isNotEmpty() && nodeId == st.starterMotionId))
    {
        st.motionActive = true;
        if (st.phase == OnboardingPhase::Active && st.activeChapter == OnboardingChapter::BodyVoice && st.activeSubStep == 1)
            completeSubStep(comp, OnboardingChapter::BodyVoice, 1);
    }
}

void OnboardingController::notifySceneTriggered(MainComponent& comp)
{
    auto& st = comp.onboarding;
    st.idleSeconds = 0.0f;
    st.playfulNote.clear();
    st.sceneTriggered = true;
    if (st.phase == OnboardingPhase::Active && st.activeChapter == OnboardingChapter::TimelineLive && st.activeSubStep == 1)
        completeSubStep(comp, OnboardingChapter::TimelineLive, 1);
}

void OnboardingController::notifyTabChanged(MainComponent& comp, ActiveTab newTab)
{
    auto& st = comp.onboarding;
    st.idleSeconds = 0.0f;
    st.playfulNote.clear();
    if (newTab == ActiveTab::Timeline)
    {
        st.visitedTimeline = true;
        prepareSidebarForCurrentStep(comp);
        recordProSignal(comp, "timeline");
    }
    else if (newTab == ActiveTab::Live)
    {
        st.visitedLive = true;
        prepareSidebarForCurrentStep(comp);
        if (st.phase == OnboardingPhase::Active && st.activeChapter == OnboardingChapter::TimelineLive && !comp.sceneSlots[0].isValid)
        {
            LiveAlbumView::triggerSnapPolaroid(comp);
            if (comp.hasPendingPolaroid) { LiveAlbumView::assignPolaroidToSlot(comp, 0, comp.pendingPolaroid); comp.hasPendingPolaroid = false; }
        }
    }
    else if (newTab == ActiveTab::Studio)
    {
        prepareSidebarForCurrentStep(comp);
    }
}

int OnboardingController::getSubStepCount(OnboardingChapter ch) noexcept
{
    switch (ch)
    {
        case OnboardingChapter::Sound:        return 3;
        case OnboardingChapter::RhythmBand:   return 2;
        case OnboardingChapter::BodyVoice:    return 2;
        case OnboardingChapter::TimelineLive: return 2;
        default:                              return 2;
    }
}

bool OnboardingController::isManualWireSubStep(const OnboardingState& st) noexcept
{
    return st.guideSrcNode.isNotEmpty() && st.guideDstNode.isNotEmpty();
}

juce::String OnboardingController::getPrompt5Words(const OnboardingState& st)
{
    switch (st.activeChapter)
    {
        case OnboardingChapter::Sound:
            if (st.activeSubStep == 0)
                return st.starterKbdId.isEmpty() ? "Trascina un Modulo in MiMO" : "Collega il Cerchio Audio";
            if (st.activeSubStep == 1)
            {
                if (st.starterInstId.isEmpty()) return "Scegli uno Strumento";
                const bool kEye = st.starterKbdId.startsWith("hw-eye") || st.starterKbdId == "hw-webcam";
                const bool kMidi = st.starterKbdId.startsWith("hw-midi-keyboard");
                if (!st.instWiredToModule)
                    return kMidi ? "Collega il Pentagono MIDI" : "Collega il Cerchio Strumento";
                if (kEye && !st.eyeTriggerWired)
                    return "Collega il Rombo Trigger";
                if (kEye) return "Suona con le dita!";
                if (st.starterKbdId == "hw-drum") return "Colpisci 3 pad!";
                if (st.starterKbdId == "hw-mic" || st.starterKbdId.startsWith("integrated-mic")) return "Fai un suono al mic!";
                return "Suona 3 note!";
            }
            return st.starterEffectId.isEmpty() ? "Metti un Effetto sul cavo" : "Collega l'Effetto al cavo Audio";
        case OnboardingChapter::RhythmBand:
            if (st.activeSubStep == 0)
                return st.starterRhythmId.isEmpty() ? "Aggiungi un Modulo Ritmo" : "Collega il Rombo Trigger";
            return "Premi Play e cambia groove";
        case OnboardingChapter::BodyVoice:
            if (st.activeSubStep == 0)
                return st.starterMotionId.isEmpty() ? "Aggiungi un Controllo CV" : "Collega il Triangolo CV";
            return "Muovi il suono dal vivo";
        case OnboardingChapter::TimelineLive:
            return (st.activeSubStep == 0) ? "Apri Timeline e premi Play" : "Scatta una Polaroid in Live";
        default:
            return "Crea il tuo strumento";
    }
}

juce::String OnboardingController::getFamilyBadgeText(const OnboardingState& st, juce::Colour& outColour) noexcept
{
    switch (st.activeChapter)
    {
        case OnboardingChapter::Sound:
            if (st.activeSubStep == 0)
            {
                outColour = MiMOLookAndFeel::familyInput;
                return juce::String::fromUTF8("CIANO \xc2\xb7 MODULO \xe2\x86\x92 MIMO \xe2\x86\x92 MIXER");
            }
            if (st.activeSubStep == 1)
            {
                outColour = MiMOLookAndFeel::familyInstrument;
                return juce::String::fromUTF8("CORALLO \xc2\xb7 STRUMENTO \xe2\x86\x92 MODULO");
            }
            outColour = MiMOLookAndFeel::familyEffect;
            return juce::String::fromUTF8("VIOLA \xc2\xb7 EFFETTI (trasformano i cavi)");
        case OnboardingChapter::RhythmBand:
            outColour = MiMOLookAndFeel::familyTempo;
            return juce::String::fromUTF8("AMBRA \xc2\xb7 RITMO & SEQUENCER (tempo)");
        case OnboardingChapter::BodyVoice:
            outColour = MiMOLookAndFeel::familyInput;
            return juce::String::fromUTF8("CIANO \xc2\xb7 INPUT & GESTO (controllo)");
        case OnboardingChapter::TimelineLive:
            outColour = MiMOLookAndFeel::familyMix;
            return juce::String::fromUTF8("VERDE \xc2\xb7 PALCO & ARRANGE (mix live)");
        default:
            outColour = MiMOLookAndFeel::familyInput;
            return "MIMO MODULAR";
    }
}

juce::String OnboardingController::getStepExplanation(const OnboardingState& st)
{
    switch (st.activeChapter)
    {
        case OnboardingChapter::Sound:
            if (st.activeSubStep == 0)
            {
                if (st.starterKbdId.isEmpty())
                    return juce::String::fromUTF8("Parti dalla Webcam Mani AI (o un Modulo ciano) dalla barra destra. I Moduli ciano sono i tuoi controller fisici reali.");
                return juce::String::fromUTF8("Trascina dal Cerchio scuro AUDIO in alto sul Modulo fino a un jack di MiMO Core per portare il suono al Mixer.");
            }
            if (st.activeSubStep == 1)
            {
                if (st.starterInstId.isEmpty())
                    return juce::String::fromUTF8("Trascina uno Strumento corallo sotto MiMO Core. I Moduli da soli sono muti: uno Strumento gli d\xc3\xa0 voce!");
                const bool kEye = st.starterKbdId.startsWith("hw-eye") || st.starterKbdId == "hw-webcam";
                const bool kMidi = st.starterKbdId.startsWith("hw-midi-keyboard");
                if (!st.instWiredToModule)
                {
                    if (kMidi)
                        return juce::String::fromUTF8("Collega il Pentagono Lilla MIDI OUT della Tastiera al MIDI IN dello Strumento (solo note, mai cerchi Strumento!).");
                    return juce::String::fromUTF8("Collega il Cerchio Corallo INST del Modulo al Cerchio Corallo IN dello Strumento per assegnargli il timbro.");
                }
                if (kEye && !st.eyeTriggerWired)
                    return juce::String::fromUTF8("Collega il Rombo Arancio Pinch Indice al Rombo TRIGGER IN dello Strumento per suonare chiudendo pollice e indice!");
                if (kEye)
                    return juce::String::fromUTF8("Fai 3 pinch (pollice + indice) davanti alla webcam per suonare le note!");
                if (st.starterKbdId == "hw-drum")
                    return juce::String::fromUTF8("Premi Q, W, E, R oppure tocca i pad del Modulo per 3 colpi.");
                if (st.starterKbdId == "hw-mic" || st.starterKbdId.startsWith("integrated-mic"))
                    return juce::String::fromUTF8("Parla, canticchia o batti le mani al microfono 3 volte!");
                return juce::String::fromUTF8("Premi 3 tasti A\xe2\x80\x93P sulla tastiera del PC per suonare!");
            }
            if (st.starterEffectId.isNotEmpty() && !st.effectWiredInAudio)
                return juce::String::fromUTF8("Trascina l'Effetto sul cavo Audio tra MiMO Core e il Mixer, oppure collega i Cerchi Audio (OUT verso IN).");
            return juce::String::fromUTF8("Trascina un Effetto viola sopra il cavo Audio tra MiMO Core e il Mixer: i nodi viola colorano il suono dal vivo.");
        case OnboardingChapter::RhythmBand:
            if (st.activeSubStep == 0)
            {
                if (st.starterRhythmId.isEmpty())
                    return juce::String::fromUTF8("Trascina un Sequencer ambra nel canvas per dare il tempo alla band.");
                return juce::String::fromUTF8("Collega il Rombo Arancio Trigger del Sequencer al Rombo IN dello Strumento: ogni impulso fa scattare un battito!");
            }
            return juce::String::fromUTF8("Premi Play in basso e tocca gli step per cambiare groove dal vivo.");
        case OnboardingChapter::BodyVoice:
            if (st.activeSubStep == 0)
            {
                if (st.starterMotionId.isEmpty())
                    return juce::String::fromUTF8("Trascina un Modulo ciano di gesto o LFO per animare il suono.");
                return juce::String::fromUTF8("Collega un Triangolo Ciano (CV/Mod) al Triangolo sotto una manopola dello Strumento per muovere i parametri dal vivo.");
            }
            return juce::String::fromUTF8("Muovi mani, voce o fader per vedere girare le manopole live.");
        case OnboardingChapter::TimelineLive:
            return (st.activeSubStep == 0)
                ? juce::String::fromUTF8("Apri Timeline in basso e premi Play per arrangiare le tracce.")
                : juce::String::fromUTF8("Vai su Live e lancia la Polaroid del tuo studio.");
        default:
            return "Trascina un modulo dalla barra destra per iniziare.";
    }
}

} // namespace mimo
