#include "CanvasInteraction.h"
#include "TrackCardGroupUi.h"
#include "CanvasContextMenu.h"
#include "CanvasStage14Modules.h"
#include "RhythmSeqModuleUi.h"
#include "WindModuleUi.h"
#include "BuddyBandUi.h"
#include "MixingEffectsUi.h"
#include "MainComponent.h"
#include "OnboardingController.h"
#include "CanvasLayoutSolver.h"
#include "MiMOLookAndFeel.h"
#include "SidebarComponent.h"
#include "BottomDock.h"
#include "../Audio/Modules/Instruments/MiMOSoundBank.h"
#include <algorithm>

namespace mimo
{

juce::String CanvasInteraction::findAudioCapableNodeAt(MainComponent& comp, juce::Point<float> worldPt, const juce::String& excludeId)
{
    const auto allPins = comp.collectAllPins();
    for (auto it = comp.nodes.rbegin(); it != comp.nodes.rend(); ++it)
    {
        const auto& n = *it;
        if (n.id == excludeId || n.id == "master" || n.id == "master-out")
            continue;
        if (juce::Rectangle<float>(n.pos.x, n.pos.y, n.size.x, n.size.y).contains(worldPt))
        {
            for (const auto& p : allPins)
            {
                if (p.nodeId == n.id && p.shapeType == MiMOLookAndFeel::PinShapeType::AudioCircle && p.pinId.startsWith("audio:"))
                    return n.id;
            }
        }
    }
    return {};
}

bool CanvasInteraction::autoConnectDroppedEffectToNode(MainComponent& comp, const juce::String& fxId, const juce::String& targetId)
{
    if (fxId.isEmpty() || targetId.isEmpty() || fxId == targetId)
        return false;

    CanvasNode* fxNode = nullptr;
    CanvasNode* targetNode = nullptr;
    for (auto& n : comp.nodes)
    {
        if (n.id == fxId) fxNode = &n;
        else if (n.id == targetId) targetNode = &n;
    }
    if (fxNode == nullptr || targetNode == nullptr)
        return false;

    // Evita duplicati se già collegato direttamente
    for (const auto& c : comp.cables)
    {
        if (!c.isModulation && !c.isTrigger && !c.isSync &&
            ((c.sourceNodeId == targetId && c.targetNodeId == fxId) ||
             (c.sourceNodeId == fxId && c.targetNodeId == targetId)))
            return false;
    }

    const auto allPins = comp.collectAllPins();
    juce::String targetAudioOutPin;
    juce::String targetAudioInPin;
    for (const auto& p : allPins)
    {
        if (p.nodeId != targetId || p.shapeType != MiMOLookAndFeel::PinShapeType::AudioCircle || !p.pinId.startsWith("audio:"))
            continue;
        if (p.isOutput && targetAudioOutPin.isEmpty())
            targetAudioOutPin = p.pinId;
        if (!p.isOutput && targetAudioInPin.isEmpty())
            targetAudioInPin = p.pinId;
    }

    // Se rilasciato sopra un SongMixer: se ha canali liberi collega fx -> mixer:chN, altrimenti mixer:out -> fx
    if (targetNode->type == NodeType::SongMixer)
    {
        juce::String freeChPin;
        for (const auto& p : allPins)
        {
            if (p.nodeId == targetId && !p.isOutput && p.pinId.startsWith("audio:ch"))
            {
                bool taken = false;
                for (const auto& c : comp.cables)
                    if (c.targetNodeId == targetId && c.targetPinId == p.pinId) { taken = true; break; }
                if (!taken) { freeChPin = p.pinId; break; }
            }
        }

        if (freeChPin.isNotEmpty())
        {
            comp.cables.push_back({
                "c-" + juce::String(juce::Time::getMillisecondCounter()) + "-" + juce::String(rand() % 1000),
                fxId, "audio:out", targetId, freeChPin,
                false, fxNode->crayonColour, {}, false, false
            });
            fxNode->pos = { targetNode->pos.x - fxNode->size.x - 28.0f, targetNode->pos.y };
            fxNode->targetPos = fxNode->pos;
            return true;
        }
        else if (targetAudioOutPin.isNotEmpty())
        {
            comp.cables.push_back({
                "c-" + juce::String(juce::Time::getMillisecondCounter()) + "-" + juce::String(rand() % 1000),
                targetId, targetAudioOutPin, fxId, "audio:in",
                false, targetNode->crayonColour, {}, false, false
            });
            fxNode->pos = { targetNode->pos.x + targetNode->size.x + 28.0f, targetNode->pos.y };
            fxNode->targetPos = fxNode->pos;
            return true;
        }
        return false;
    }

    if (targetAudioOutPin.isNotEmpty())
    {
        // Splice automatico se il nodo target aveva già cavi audio in uscita!
        for (auto& c : comp.cables)
        {
            if (c.sourceNodeId == targetId && !c.isModulation && !c.isTrigger && !c.isSync &&
                c.sourcePinId == targetAudioOutPin && c.targetNodeId != fxId)
            {
                c.sourceNodeId = fxId;
                c.sourcePinId = "audio:out";
            }
        }

        comp.cables.push_back({
            "c-" + juce::String(juce::Time::getMillisecondCounter()) + "-" + juce::String(rand() % 1000),
            targetId, targetAudioOutPin, fxId, "audio:in",
            false, targetNode->crayonColour, {}, false, false
        });
        fxNode->pos = { targetNode->pos.x + targetNode->size.x + 28.0f, targetNode->pos.y };
        fxNode->targetPos = fxNode->pos;
        return true;
    }
    else if (targetAudioInPin.isNotEmpty())
    {
        comp.cables.push_back({
            "c-" + juce::String(juce::Time::getMillisecondCounter()) + "-" + juce::String(rand() % 1000),
            fxId, "audio:out", targetId, targetAudioInPin,
            false, fxNode->crayonColour, {}, false, false
        });
        fxNode->pos = { targetNode->pos.x - fxNode->size.x - 28.0f, targetNode->pos.y };
        fxNode->targetPos = fxNode->pos;
        return true;
    }

    return false;
}

bool CanvasInteraction::isNodeCompletelyUnconnected(const MainComponent& comp, const juce::String& nodeId)
{
    if (nodeId.isEmpty())
        return false;
    for (const auto& c : comp.cables)
    {
        if (c.sourceNodeId == nodeId || c.targetNodeId == nodeId)
            return false;
    }
    return true;
}

namespace
{
bool findBestSplicePinsForCable(const std::vector<PinHit>& allPins,
                                const juce::String& nodeId,
                                const CanvasCable& orig,
                                PinHit& outInPin,
                                PinHit& outOutPin)
{
    if (nodeId.isEmpty() || nodeId == orig.sourceNodeId || nodeId == orig.targetNodeId)
        return false;

    PinHit origOut {};
    PinHit origIn {};
    bool hasOrigOut = false;
    bool hasOrigIn = false;
    for (const auto& p : allPins)
    {
        if (!hasOrigOut && p.nodeId == orig.sourceNodeId && p.pinId == orig.sourcePinId && p.isOutput)
        {
            origOut = p;
            hasOrigOut = true;
        }
        if (!hasOrigIn && p.nodeId == orig.targetNodeId && p.pinId == orig.targetPinId && !p.isOutput)
        {
            origIn = p;
            hasOrigIn = true;
        }
    }
    if (!hasOrigOut || !hasOrigIn)
        return false;

    auto scoreInPin = [](const juce::String& pid) -> int
    {
        if (pid == "audio:in" || pid == "midi:in" || pid == "trigger:in" || pid == "sync:in") return 100;
        if (pid == "mod:in") return 95;
        if (pid.startsWith("audio:")) return 80;
        if (pid.startsWith("midi:") || pid.startsWith("trigger:") || pid.startsWith("sync:")) return 75;
        return 50;
    };
    auto scoreOutPin = [](const juce::String& pid) -> int
    {
        if (pid == "audio:out" || pid == "midi:out" || pid == "note:out" || pid == "trigger:out" || pid == "sync:out") return 100;
        if (pid == "mod:out") return 95;
        if (pid.startsWith("audio:")) return 80;
        if (pid.startsWith("midi:") || pid.startsWith("trigger:") || pid.startsWith("sync:")) return 75;
        return 50;
    };

    int bestInScore = -1;
    int bestOutScore = -1;
    for (const auto& p : allPins)
    {
        if (p.nodeId != nodeId)
            continue;
        if (!p.isOutput && CanvasGeometry::arePinsCompatible(origOut, p))
        {
            const int sc = scoreInPin(p.pinId);
            if (sc > bestInScore) { bestInScore = sc; outInPin = p; }
        }
        else if (p.isOutput && CanvasGeometry::arePinsCompatible(p, origIn))
        {
            const int sc = scoreOutPin(p.pinId);
            if (sc > bestOutScore) { bestOutScore = sc; outOutPin = p; }
        }
    }
    return (bestInScore >= 0 && bestOutScore >= 0);
}
} // namespace

bool CanvasInteraction::canInsertNodeOnCable(MainComponent& comp, const juce::String& nodeId, const juce::String& cableId)
{
    if (cableId.isEmpty() || !isNodeCompletelyUnconnected(comp, nodeId))
        return false;
    const auto allPins = comp.collectAllPins();
    for (const auto& c : comp.cables)
    {
        if (c.id == cableId)
        {
            PinHit inPin, outPin;
            return findBestSplicePinsForCable(allPins, nodeId, c, inPin, outPin);
        }
    }
    return false;
}

bool CanvasInteraction::tryInsertNodeOnCable(MainComponent& comp, const juce::String& nodeId, const juce::String& cableId)
{
    if (cableId.isEmpty() || !isNodeCompletelyUnconnected(comp, nodeId))
        return false;

    CanvasCable orig;
    auto foundIt = comp.cables.end();
    for (auto it = comp.cables.begin(); it != comp.cables.end(); ++it)
    {
        if (it->id == cableId)
        {
            orig = *it;
            foundIt = it;
            break;
        }
    }
    if (foundIt == comp.cables.end())
        return false;

    PinHit bestIn, bestOut;
    if (!findBestSplicePinsForCable(comp.collectAllPins(), nodeId, orig, bestIn, bestOut))
        return false;

    juce::Point<float> nodeSize { 260.0f, 165.0f };
    for (const auto& n : comp.nodes)
        if (n.id == nodeId) { nodeSize = n.size; break; }
    const auto midSlot = CanvasLayoutSolver::computeCableMidpointSlot(comp, cableId, nodeSize);

    juce::Colour nodeColour = orig.colour;
    for (const auto& n : comp.nodes)
        if (n.id == nodeId && !n.crayonColour.isTransparent())
            { nodeColour = n.crayonColour; break; }

    comp.cables.erase(foundIt);

    const juce::String ts = juce::String(juce::Time::getMillisecondCounter());
    comp.cables.push_back({
        "c-ins-a-" + ts + "-" + juce::String(rand() % 1000),
        orig.sourceNodeId, orig.sourcePinId,
        nodeId, bestIn.pinId,
        orig.isModulation, orig.colour, {}, orig.isTrigger, orig.isSync
    });
    comp.cables.push_back({
        "c-ins-b-" + ts + "-" + juce::String(rand() % 1000),
        nodeId, bestOut.pinId,
        orig.targetNodeId, orig.targetPinId,
        orig.isModulation, nodeColour, {}, orig.isTrigger, orig.isSync
    });
    for (auto& n : comp.nodes)
    {
        if (n.id == nodeId)
        {
            n.targetPos = midSlot;
            n.isAnimatingPos = true;
            break;
        }
    }
    CanvasLayoutSolver::resolveOverlapsSmoothly(comp, nodeId);
    return true;
}

void CanvasInteraction::autoConnectModuleToFirstFreeMimoPort(MainComponent& comp, const juce::String& sourceNodeId)
{
    const auto itSrc = std::find_if(comp.nodes.begin(), comp.nodes.end(),
                                    [&](const CanvasNode& n) { return n.id == sourceNodeId; });
    if (itSrc == comp.nodes.end() || itSrc->type != NodeType::HardwareModule ||
        sourceNodeId.startsWithIgnoreCase("hw-midi-controller"))
        return;

    // Auto-connessione ordinata dei soli Moduli (Hardware/Controllo) a MiMO Core (In 1..5)
    for (const auto& c : comp.cables)
    {
        if (c.sourceNodeId == sourceNodeId && c.sourcePinId == "audio:out")
            return;
    }

    for (int i = 1; i <= 5; ++i)
    {
        const juce::String targetPin = "audio:p" + juce::String(i);
        bool taken = false;
        for (const auto& c : comp.cables)
        {
            if (c.targetNodeId == "rockpi" && c.targetPinId == targetPin)
            {
                taken = true;
                break;
            }
        }
        if (!taken)
        {
            comp.cables.push_back({
                "c-auto-" + juce::String(juce::Time::getMillisecondCounter()) + "-" + juce::String(rand() % 1000),
                sourceNodeId, "audio:out",
                "rockpi", targetPin,
                false, MiMOLookAndFeel::fountainInk, {}
            });
            break;
        }
    }
}

void CanvasInteraction::handleMouseDrag(MainComponent& comp, const juce::MouseEvent& e)
{
    const auto pt = e.position;
    comp.currentMousePos = pt;

    if (TrackCardGroupUi::handleMouseDrag(comp, comp.screenToWorld(pt)))
        return;

    if (comp.dragMode == MainComponent::DragMode::InteractModule)
    {
        const auto worldPt = comp.screenToWorld(pt);
        for (auto& n : comp.nodes)
        {
            if (n.id == comp.draggedNodeId)
            {
                if (!MixingEffectsUi::handleMouseDragIfHandled(comp, n, worldPt))
                {
                    if (!WindModuleUi::handleMouseDragIfHandled(comp, n, worldPt, e))
                    {
                        if (!BuddyBandUi::handleMouseDragIfHandled(comp, n, worldPt, e))
                            RhythmSeqModuleUi::handleMouseDragIfHandled(comp, n, worldPt, e);
                    }
                }
                break;
            }
        }
        comp.repaint();
        return;
    }

    if (comp.dragMode == MainComponent::DragMode::PanCanvas)
    {
        if (pt.getDistanceFrom(comp.rightMouseDownPos) > 4.0f)
            comp.isRightClickPan = true;

        comp.canvasOffset = comp.dragStartOffset + (pt - comp.dragStartMouse);
        comp.panVelocity = { 0.0f, 0.0f };
        comp.repaint();
    }
    else if (comp.dragMode == MainComponent::DragMode::MoveNode)
    {
        const auto worldPt = comp.screenToWorld(pt);
        const auto delta = worldPt - comp.dragStartMouse;

        std::vector<juce::String> movedIds;
        for (auto& n : comp.nodes)
        {
            if (comp.isNodeSelected(n.id))
            {
                auto itOffset = comp.dragStartNodeOffsets.find(n.id);
                if (itOffset != comp.dragStartNodeOffsets.end())
                    n.pos = itOffset->second + delta;
                else if (n.id == comp.draggedNodeId)
                    n.pos = comp.dragStartOffset + delta;

                n.targetPos = n.pos;
                n.isAnimatingPos = false;
                movedIds.push_back(n.id);
            }
        }
        TrackCardGroupUi::syncGroupsOnMemberMove(comp, movedIds, delta, e.mods.isAltDown());

        if (comp.selectedNodeIds.size() <= 1 && isNodeCompletelyUnconnected(comp, comp.draggedNodeId))
        {
            juce::String matchedCable;
            const auto nearCursor = comp.findAudioCableNear(worldPt, 45.0f);
            if (canInsertNodeOnCable(comp, comp.draggedNodeId, nearCursor))
            {
                matchedCable = nearCursor;
            }
            else
            {
                for (const auto& n : comp.nodes)
                {
                    if (n.id == comp.draggedNodeId)
                    {
                        const auto nearCenter = comp.findAudioCableNear(n.pos + n.size * 0.5f, 45.0f);
                        if (canInsertNodeOnCable(comp, comp.draggedNodeId, nearCenter))
                            matchedCable = nearCenter;
                        break;
                    }
                }
            }
            comp.hoveredAudioCableId = matchedCable;
        }
        else
        {
            comp.hoveredAudioCableId.clear();
        }
        comp.repaint();
    }
    else if (comp.dragMode == MainComponent::DragMode::MoveGroup)
    {
        const auto worldPt = comp.screenToWorld(pt);
        const auto delta = worldPt - comp.dragStartMouse;

        for (auto& grp : comp.groups)
        {
            if (grp.id == comp.draggedGroupId)
            {
                const auto oldPos = grp.bounds.getPosition();
                grp.bounds.setPosition(comp.dragStartGroupBounds.getPosition() + delta);
                if (grp.isCollapsed && !grp.expandedBounds.isEmpty())
                    grp.expandedBounds.setPosition(grp.expandedBounds.getPosition() + (grp.bounds.getPosition() - oldPos));
                for (const auto& nid : grp.nodeIds)
                {
                    auto itOffset = comp.dragStartNodeOffsets.find(nid);
                    if (itOffset != comp.dragStartNodeOffsets.end())
                    {
                        for (auto& n : comp.nodes)
                        {
                            if (n.id == nid)
                            {
                                n.pos = itOffset->second + delta;
                                n.targetPos = n.pos;
                                n.isAnimatingPos = false;
                                break;
                            }
                        }
                    }
                }
                break;
            }
        }
        comp.repaint();
    }
    else if (comp.dragMode == MainComponent::DragMode::ResizeGroup)
    {
        const auto worldPt = comp.screenToWorld(pt);
        const auto delta = worldPt - comp.dragStartMouse;
        for (auto& grp : comp.groups)
        {
            if (grp.id == comp.draggedGroupId)
            {
                juce::Rectangle<float> r = comp.dragStartGroupBounds;
                const int mask = comp.groupResizeEdgeMask != 0
                                 ? comp.groupResizeEdgeMask
                                 : (TrackCardGroupUi::EdgeRight | TrackCardGroupUi::EdgeBottom);
                constexpr float minW = 180.0f;
                constexpr float minH = 110.0f;

                float memMinX = 1e9f, memMinY = 1e9f, memMaxX = -1e9f, memMaxY = -1e9f;
                bool hasMembers = false;
                for (const auto& nid : grp.nodeIds)
                {
                    for (const auto& n : comp.nodes)
                    {
                        if (n.id == nid)
                        {
                            memMinX = std::min(memMinX, n.pos.x);
                            memMinY = std::min(memMinY, n.pos.y);
                            memMaxX = std::max(memMaxX, n.pos.x + n.size.x);
                            memMaxY = std::max(memMaxY, n.pos.y + n.size.y);
                            hasMembers = true;
                            break;
                        }
                    }
                }

                const float limitLeft   = hasMembers ? std::min(r.getRight() - minW, memMinX - 24.0f) : (r.getRight() - minW);
                const float limitRight  = hasMembers ? std::max(r.getX() + minW, memMaxX + 24.0f)     : (r.getX() + minW);
                const float limitTop    = hasMembers ? std::min(r.getBottom() - minH, memMinY - 36.0f) : (r.getBottom() - minH);
                const float limitBottom = hasMembers ? std::max(r.getY() + minH, memMaxY + 24.0f)    : (r.getY() + minH);

                if ((mask & TrackCardGroupUi::EdgeLeft) != 0)
                    r.setLeft(std::min(limitLeft, r.getX() + delta.x));
                if ((mask & TrackCardGroupUi::EdgeRight) != 0)
                    r.setRight(std::max(limitRight, r.getRight() + delta.x));
                if ((mask & TrackCardGroupUi::EdgeTop) != 0)
                    r.setTop(std::min(limitTop, r.getY() + delta.y));
                if ((mask & TrackCardGroupUi::EdgeBottom) != 0)
                    r.setBottom(std::max(limitBottom, r.getBottom() + delta.y));
                grp.bounds = r;
                grp.expandedBounds = r;
                break;
            }
        }
        comp.repaint();
    }
    else if (comp.dragMode == MainComponent::DragMode::ResizePhraseNode)
    {
        const auto worldPt = comp.screenToWorld(pt);
        for (auto& n : comp.nodes)
        {
            if (n.id == comp.draggedNodeId && CanvasStage14Modules::isPhraseDirectorId(n.id))
            {
                const float newW = juce::jlimit(280.0f, 820.0f, worldPt.x - n.pos.x);
                const int targetBlocks = juce::jlimit(2, dsp::PhraseDirectorNode::kMaxBlocks,
                                                      juce::roundToInt((newW - 118.0f) / 86.0f));
                if (targetBlocks != n.phraseBlockCount)
                {
                    comp.audioEngine.phraseAction(n.id, "setBlocks", targetBlocks);
                    CanvasStage14Modules::syncPhraseNodeWidth(n, targetBlocks);
                    comp.repaint();
                }
                break;
            }
        }
    }
    else if (comp.dragMode == MainComponent::DragMode::LassoSelection)
    {
        comp.lassoCurrentWorld = comp.screenToWorld(pt);
        const auto lassoRect = comp.getLassoWorldRect();

        for (const auto& n : comp.nodes)
        {
            if (n.type == NodeType::RockPiCentral)
                continue;

            const auto nodeBox = juce::Rectangle<float>(n.pos.x, n.pos.y, n.size.x, n.size.y);
            if (lassoRect.intersects(nodeBox))
            {
                if (!comp.isNodeSelected(n.id))
                    comp.selectedNodeIds.push_back(n.id);
            }
            else if (!e.mods.isShiftDown())
            {
                auto it = std::find(comp.selectedNodeIds.begin(), comp.selectedNodeIds.end(), n.id);
                if (it != comp.selectedNodeIds.end())
                    comp.selectedNodeIds.erase(it);
            }
        }

        if (!comp.selectedNodeIds.empty())
            comp.selectedNodeId = comp.selectedNodeIds.back();
        else
            comp.selectedNodeId.clear();

        // Selezione box anche per i cavi (campionamento curva bezier tra i due pin)
        const auto allPins = comp.collectAllPins();
        auto findPinPos = [&](const juce::String& nid, const juce::String& pid, juce::Point<float>& outP, juce::Point<float>& outN) {
            for (const auto& ph : allPins)
                if (ph.nodeId == nid && ph.pinId == pid) { outP = ph.worldPos; outN = ph.normal; return true; }
            return false;
        };

        for (const auto& c : comp.cables)
        {
            juce::Point<float> p1, p2, n1, n2;
            bool hits = false;
            if (findPinPos(c.sourceNodeId, c.sourcePinId, p1, n1) && findPinPos(c.targetNodeId, c.targetPinId, p2, n2))
            {
                const float dist = juce::jlimit(30.0f, 180.0f, p1.getDistanceFrom(p2) * 0.45f);
                const auto cp1 = p1 + n1 * dist;
                const auto cp2 = p2 + n2 * dist;
                for (int s = 0; s <= 12; ++s)
                {
                    const float t = static_cast<float>(s) / 12.0f;
                    const float u = 1.0f - t;
                    const auto ptOnCurve = p1 * (u * u * u) + cp1 * (3.0f * u * u * t) + cp2 * (3.0f * u * t * t) + p2 * (t * t * t);
                    if (lassoRect.contains(ptOnCurve)) { hits = true; break; }
                }
            }

            if (hits)
            {
                if (std::find(comp.selectedCableIds.begin(), comp.selectedCableIds.end(), c.id) == comp.selectedCableIds.end())
                    comp.selectedCableIds.push_back(c.id);
            }
            else if (!e.mods.isShiftDown())
            {
                auto it = std::find(comp.selectedCableIds.begin(), comp.selectedCableIds.end(), c.id);
                if (it != comp.selectedCableIds.end())
                    comp.selectedCableIds.erase(it);
            }
        }
        comp.selectedCableId = comp.selectedCableIds.empty() ? juce::String() : comp.selectedCableIds.back();

        comp.repaint();
    }
    else if (comp.dragMode == MainComponent::DragMode::MoveInnerBlock)
    {
        for (auto& n : comp.nodes)
            if (n.id == comp.draggedNodeId)
                for (auto& b : n.innerBlocks)
                    if (b.id == comp.draggedBlockId)
                        b.pos = comp.dragStartOffset + (pt - comp.dragStartMouse);
        comp.repaint();
    }
    else if (comp.dragMode == MainComponent::DragMode::TurnKnob || comp.dragMode == MainComponent::DragMode::TurnInnerKnob)
    {
        const float dy = comp.dragStartMouse.y - pt.y;
        const float sensitivity = e.mods.isShiftDown() ? 900.0f : 150.0f;
        const float newNorm = juce::jlimit(0.0f, 1.0f, comp.dragStartKnobNorm + dy / sensitivity);
        for (auto& n : comp.nodes)
        {
            if (n.id != comp.draggedNodeId)
                continue;
            if (comp.draggedBlockId == "direct" && !n.directParams.empty())
            {
                for (auto& p : n.directParams)
                {
                    if (p.key == comp.draggedParamKey)
                    {
                        p.setFromNormalized(newNorm);
                        if (n.type == NodeType::MasterOut)
                        {
                            const float g = juce::Decibels::decibelsToGain(p.value);
                            comp.audioEngine.setMasterVolume(g);
                            comp.synthMasterGain.store(g);
                            comp.appMasterVolume.store(g);
                        }
                        else
                        {
                            comp.audioEngine.setModulation(n.id, p.key, newNorm);
                            comp.recordAutomationForNodeParam(n.id, p.key, newNorm);
                            if (p.key == "bpm" && (n.id.startsWithIgnoreCase("buddy-bpm") ||
                                                   CanvasStage14Modules::isClockedMasterId(n.id) ||
                                                   CanvasStage14Modules::isPhraseDirectorId(n.id)))
                            {
                                comp.audioEngine.setNodeBpm(n.id, p.value);
                                for (const auto& c : comp.cables)
                                {
                                    if (c.sourceNodeId == n.id && c.sourcePinId.startsWith("sync:bpm"))
                                    {
                                        comp.audioEngine.setNodeBpm(c.targetNodeId, p.value);
                                        for (auto& tn : comp.nodes)
                                        {
                                            if (tn.id == c.targetNodeId)
                                            {
                                                for (auto& tp : tn.directParams) if (tp.key == "bpm") tp.value = p.value;
                                                for (auto& tb : tn.innerBlocks) for (auto& tp : tb.params) if (tp.key == "bpm") tp.value = p.value;
                                                break;
                                            }
                                        }
                                    }
                                }
                            }
                            else if (n.id.startsWithIgnoreCase("buddy-steps") && p.key == "steps")
                            {
                                const int newSteps = juce::jlimit(1, 64, juce::roundToInt(p.value));
                                comp.audioEngine.setNodeSteps(n.id, newSteps);
                                for (const auto& c : comp.cables)
                                {
                                    if (c.sourceNodeId == n.id && c.sourcePinId.startsWith("sync:step"))
                                    {
                                        comp.audioEngine.setNodeSteps(c.targetNodeId, newSteps);
                                        for (auto& tn : comp.nodes)
                                        {
                                            if (tn.id == c.targetNodeId)
                                            {
                                                for (auto& tp : tn.directParams) if (tp.key == "steps" || tp.key == "length") tp.value = static_cast<float>(newSteps);
                                                for (auto& tb : tn.innerBlocks) for (auto& tp : tb.params) if (tp.key == "steps" || tp.key == "length") tp.value = static_cast<float>(newSteps);
                                                if (newSteps <= 32) tn.drumPage = 0;
                                                CanvasGraphHelper::syncSequencerNodeWidthForSteps(tn, newSteps);
                                                break;
                                            }
                                        }
                                    }
                                }
                            }
                            else if (n.id.startsWithIgnoreCase("buddy-chord") && (p.key == "root" || p.key == "type"))
                            {
                                int curRoot = 0, curType = 0;
                                for (const auto& dp : n.directParams)
                                {
                                    if (dp.key == "root") curRoot = juce::jlimit(0, 11, juce::roundToInt(dp.value));
                                    else if (dp.key == "type") curType = juce::jlimit(0, 7, juce::roundToInt(dp.value));
                                }
                                comp.audioEngine.setNodeChord(n.id, curRoot, curType);
                            }
                            else if (n.id.startsWithIgnoreCase("buddy-math") && (p.key == "b" || p.key == "op"))
                            {
                                comp.audioEngine.setModulation(n.id, p.key, (p.key == "b") ? p.value : p.value);
                            }
                            else if (n.id.startsWithIgnoreCase("buddy-invert") && p.key == "mode")
                            {
                                comp.audioEngine.setModulation(n.id, "mode", p.value);
                            }
                            else if (CanvasGraphHelper::supportsCt200ToneSelector(n) && (p.key == "program" || p.key == "bank"))
                            {
                                auto& bank = mimo::dsp::MiMOSoundBank::instance();
                                if (p.key == "program")
                                {
                                    const int maxP = juce::jmax(1, juce::roundToInt(p.maxVal));
                                    const int nextTone = juce::jlimit(1, maxP, juce::roundToInt(p.value));
                                    comp.applyCt200ToneToNode(n.id, nextTone, false, false);
                                }
                                else if (p.key == "bank" && CanvasGraphHelper::getLockedCategoryId(n) == 0)
                                {
                                    if (bank.isAvailable())
                                    {
                                        const int maxCat = juce::jmax(1, bank.getCategoryCount());
                                        const int nextCat = juce::jlimit(1, maxCat, juce::roundToInt(p.value));
                                        if (nextCat - 1 != n.bankIndex)
                                        {
                                            if (const auto* cat = bank.findCategory(nextCat))
                                            {
                                                const int curCatId = n.bankIndex + 1;
                                                const int curLocal = bank.toLocalIndex(curCatId, n.toneNumber > 0 ? n.toneNumber : 1);
                                                const int clampedLocal = juce::jlimit(0, juce::jmax(0, static_cast<int>(cat->presets.size()) - 1), curLocal);
                                                comp.applyCt200ToneToNode(n.id, cat->firstGlobalIndex + clampedLocal, false, false);
                                            }
                                        }
                                    }
                                    else
                                    {
                                        const int nextCat = juce::jlimit(1, 17, juce::roundToInt(p.value));
                                        const auto& cat = mimo::dsp::ct200::getCategoryInfo(nextCat);
                                        comp.applyCt200ToneToNode(n.id, cat.rangeStart, false, false);
                                    }
                                }
                            }
                        }
                        break;
                    }
                }
            }
            else if (comp.draggedBlockId == "mixer")
            {
                if (comp.draggedParamKey == "master")
                {
                    if (!n.directParams.empty())
                        n.directParams[0].setFromNormalized(newNorm);
                    comp.audioEngine.setModulation(n.id, "master", newNorm);
                }
                else if (comp.draggedParamKey.startsWith("ch"))
                {
                    const int chIdx = comp.draggedParamKey.substring(2).upToFirstOccurrenceOf(".", false, false).getIntValue() - 1;
                    const juce::String sub = comp.draggedParamKey.fromFirstOccurrenceOf(".", false, false);
                    if (chIdx >= 0 && chIdx < static_cast<int>(n.mixerChannels.size()))
                    {
                        auto& ch = n.mixerChannels[static_cast<size_t>(chIdx)];
                        if (sub == "low")       ch.eqLow  = -18.0f + newNorm * 36.0f;
                        else if (sub == "mid")  ch.eqMid  = -18.0f + newNorm * 36.0f;
                        else if (sub == "high") ch.eqHigh = -18.0f + newNorm * 36.0f;
                        else if (sub == "pan")  ch.pan    = -1.0f  + newNorm * 2.0f;
                        else if (sub == "vol")  ch.volume = newNorm * 1.5f;
                        comp.audioEngine.setModulation(n.id, comp.draggedParamKey, newNorm);
                        comp.recordAutomationForNodeParam(n.id, comp.draggedParamKey, newNorm);
                    }
                }
            }
            else
            {
                for (auto& b : n.innerBlocks)
                {
                    if (b.id == comp.draggedBlockId)
                    {
                        for (auto& p : b.params)
                        {
                            if (p.key == comp.draggedParamKey)
                            {
                                p.setFromNormalized(newNorm);
                                comp.audioEngine.setModulation(n.id, p.key, newNorm);
                                break;
                            }
                        }
                    }
                }
            }
        }
        comp.repaint();
    }
    else if (comp.dragMode == MainComponent::DragMode::DrawCable)
    {
        comp.cableCurrentWorld = comp.screenToWorld(pt);

        // Snap magnetico verso la presa compatibile per tipo segnale (regola unica condivisa)
        PinHit sourcePin;
        sourcePin.nodeId = comp.cableSourceNodeId;
        sourcePin.pinId = comp.cableSourcePinId;
        sourcePin.isOutput = comp.cableSourceIsOutput;
        sourcePin.isMod = comp.cableSourceIsMod;
        sourcePin.colour = comp.cableSourceColour;
        sourcePin.shapeType = comp.cableSourceShape;

        const PinHit* snapPin = nullptr;
        float snapDist = 28.0f;
        for (const auto& pin : comp.collectAllPins())
        {
            if (CanvasGeometry::arePinsCompatible(sourcePin, pin))
            {
                const float d = pin.worldPos.getDistanceFrom(comp.cableCurrentWorld);
                if (d <= snapDist)
                {
                    snapDist = d;
                    snapPin = &pin;
                }
            }
        }
        if (snapPin != nullptr)
            comp.cableCurrentWorld = snapPin->worldPos;

        if (comp.cableFreehandWorld.empty() || comp.cableFreehandWorld.back().getDistanceFrom(comp.cableCurrentWorld) >= 10.0f)
            comp.cableFreehandWorld.push_back(comp.cableCurrentWorld);
        comp.repaint();
    }
    else if (comp.dragMode == MainComponent::DragMode::DragSidebarItem)
    {
        const auto worldPt = comp.screenToWorld(pt);
        const auto& itemId = comp.draggedCatalogItem.id;
        const bool isPureHwSource = (itemId == "hw-drum" || itemId == "integrated-mic" ||
                                     itemId == "integrated-webcam" || itemId == "integrated-cam" ||
                                     itemId.startsWith("hw-"));
        if (isPureHwSource)
        {
            comp.hoveredAudioCableId.clear();
        }
        else
        {
            const float hoverTol = comp.draggedCatalogItem.isEffect ? 64.0f : 45.0f;
            auto nearCable = comp.findAudioCableNear(worldPt, hoverTol);
            if (comp.draggedCatalogItem.isEffect && nearCable.isEmpty() &&
                comp.onboarding.phase == OnboardingPhase::Active &&
                comp.onboarding.activeChapter == OnboardingChapter::Sound &&
                comp.onboarding.activeSubStep == 2 &&
                comp.onboarding.hasSpotlight &&
                comp.onboarding.targetSpotlight.expanded(18.0f).contains(pt))
            {
                for (const auto& c : comp.cables)
                    if (!c.isModulation && !c.isTrigger && !c.isSync && c.sourceNodeId == "rockpi")
                        { nearCable = c.id; break; }
                if (nearCable.isEmpty())
                    for (const auto& c : comp.cables)
                        if (!c.isModulation && !c.isTrigger && !c.isSync && c.targetNodeId == "rockpi")
                            { nearCable = c.id; break; }
            }
            if (comp.draggedCatalogItem.isEffect && nearCable.isNotEmpty())
            {
                bool isAudioCable = false;
                for (const auto& c : comp.cables)
                    if (c.id == nearCable)
                        { isAudioCable = (!c.isModulation && !c.isTrigger && !c.isSync); break; }
                comp.hoveredAudioCableId = isAudioCable ? nearCable : juce::String();
            }
            else
            {
                comp.hoveredAudioCableId = nearCable;
            }
        }
        comp.hoveredHwNodeId.clear();
        comp.repaint();
    }
    else if (comp.dragMode == MainComponent::DragMode::DragPolaroid)
    {
        comp.hoveredSlotIndex = -1;
        for (int i = 0; i < 5; ++i)
            if (comp.getSlotBounds(i).contains(pt))
                comp.hoveredSlotIndex = i;
        comp.repaint();
    }
    else if (comp.dragMode == MainComponent::DragMode::DragCanvasMicSensitivity)
    {
        for (auto& n : comp.nodes)
        {
            if (n.isIntegratedMic || n.id == "hw-mic")
            {
                const auto worldPt = comp.screenToWorld(pt);
                juce::Rectangle<float> vuBox(n.pos.x + 12.0f, n.pos.y + 46.0f, n.size.x - 24.0f, 24.0f);
                if (vuBox.getWidth() > 4.0f)
                {
                    const float th = juce::jlimit(0.05f, 0.95f, (worldPt.x - (vuBox.getX() + 2.0f)) / (vuBox.getWidth() - 4.0f));
                    comp.setMicThresholdDirect(th);
                    comp.repaint();
                }
                break;
            }
        }
    }
}

void CanvasInteraction::handleMouseUp(MainComponent& comp, const juce::MouseEvent& e)
{
    if (TrackCardGroupUi::handleMouseUp(comp))
        return;

    if (comp.virtualKeyboardActiveNote >= 0 && comp.virtualKeyboardActiveNodeId.isNotEmpty())
    {
        comp.audioEngine.triggerMidiFromSource(comp.virtualKeyboardActiveNodeId, comp.virtualKeyboardActiveNote, 0.0f, false);
        comp.virtualKeyboardActiveNodeId.clear();
        comp.virtualKeyboardActiveNote = -1;
    }

    const auto pt = e.position;
    const auto worldPt = comp.screenToWorld(pt);

    if (comp.dragMode == MainComponent::DragMode::DrawCable)
    {
        PinHit sourcePin;
        sourcePin.nodeId = comp.cableSourceNodeId;
        sourcePin.pinId = comp.cableSourcePinId;
        sourcePin.isOutput = comp.cableSourceIsOutput;
        sourcePin.isMod = comp.cableSourceIsMod;
        sourcePin.colour = comp.cableSourceColour;
        sourcePin.shapeType = comp.cableSourceShape;

        const PinHit* bestPin = nullptr;
        float bestDist = 32.0f;
        const auto allPins = comp.collectAllPins();
        for (const auto& pin : allPins)
        {
            if (CanvasGeometry::arePinsCompatible(sourcePin, pin))
            {
                const float dist = pin.worldPos.getDistanceFrom(worldPt);
                if (dist <= bestDist)
                {
                    bestDist = dist;
                    bestPin = &pin;
                }
            }
        }

        if (bestPin != nullptr)
        {
            const auto& pin = *bestPin;
            auto srcNode = comp.cableSourceIsOutput ? comp.cableSourceNodeId : pin.nodeId;
            auto srcPin  = comp.cableSourceIsOutput ? comp.cableSourcePinId  : pin.pinId;
            auto dstNode = comp.cableSourceIsOutput ? pin.nodeId        : comp.cableSourceNodeId;
            auto dstPin  = comp.cableSourceIsOutput ? pin.pinId         : comp.cableSourcePinId;
            if (srcPin == "note:out") srcPin = "midi:out";

            const bool isInstLink = srcPin.startsWith("inst:") || dstPin == "inst:in";
            const bool isVisual = (srcPin.startsWith("visual:") || dstPin.startsWith("visual:") || pin.shapeType == MiMOLookAndFeel::PinShapeType::VisualHexagon || comp.cableSourceShape == MiMOLookAndFeel::PinShapeType::VisualHexagon);
            const bool isSync = !isVisual && (srcPin.startsWith("sync:") || dstPin.startsWith("sync:") || comp.cableSourceIsSync || pin.shapeType == MiMOLookAndFeel::PinShapeType::SyncSquare);
            const bool isMidi = !isVisual && (srcPin == "midi:out" || dstPin == "midi:in" || pin.shapeType == MiMOLookAndFeel::PinShapeType::MidiPentagon || comp.cableSourceShape == MiMOLookAndFeel::PinShapeType::MidiPentagon);
            const bool isMod = !isVisual && !isMidi && !isInstLink && !isSync && (comp.cableSourceIsMod || pin.isMod);
            const bool isTrig = !isVisual && !isInstLink && !isSync && !isMidi && !isMod &&
                                (comp.cableSourceIsTrigger || pin.shapeType == MiMOLookAndFeel::PinShapeType::TriggerDiamond || srcPin.startsWith("trigger:") || dstPin.startsWith("trigger:"));

            // Task 3.6: Topologia Hub MiMO (Rock Pi) - Reindirizza cavi audio HW verso porte Rock Pi, mai a MasterOut
            bool isSrcHw = false;
            for (const auto& n : comp.nodes)
            {
                if (n.id == srcNode && n.type == NodeType::HardwareModule)
                {
                    isSrcHw = true;
                    break;
                }
            }

            if (isSrcHw && !isMod && !isTrig && !isSync && !isMidi && !isInstLink && srcPin.startsWith("audio:"))
            {
                bool isDstMaster = false;
                for (const auto& n : comp.nodes)
                {
                    if (n.id == dstNode && n.type == NodeType::MasterOut)
                    {
                        isDstMaster = true;
                        break;
                    }
                }

                if (isDstMaster)
                {
                    bool foundPort = false;
                    for (int pIdx = 1; pIdx <= 5; ++pIdx)
                    {
                        const juce::String rPiPin = "audio:p" + juce::String(pIdx);
                        bool slotTaken = false;
                        for (const auto& c : comp.cables)
                        {
                            if (c.targetNodeId == "rockpi" && c.targetPinId == rPiPin)
                            {
                                slotTaken = true;
                                break;
                            }
                        }
                        if (!slotTaken)
                        {
                            dstNode = "rockpi";
                            dstPin = rPiPin;
                            foundPort = true;
                            break;
                        }
                    }

                    if (!foundPort)
                    {
                        comp.isUnhookingExistingCable = false;
                        comp.cableFreehandWorld.clear();
                        comp.dragMode = MainComponent::DragMode::None;
                        comp.repaint();
                        return;
                    }
                }
            }

            juce::Colour cableCol = MiMOLookAndFeel::fountainInk;
            if (isSync)
            {
                if (srcPin.startsWith("sync:step") || dstPin.startsWith("sync:step"))
                    cableCol = MiMOLookAndFeel::crayonLilac;
                else if (srcPin.startsWith("sync:chord") || dstPin.startsWith("sync:chord"))
                    cableCol = juce::Colour(0xFF34A853);
                else
                    cableCol = MiMOLookAndFeel::crayonOchre;
            }
            else if (isVisual)
            {
                cableCol = MiMOLookAndFeel::familyVisual;
            }
            else if (isInstLink)
            {
                cableCol = MiMOLookAndFeel::crayonCherry;
            }
            else if (isMidi)
            {
                cableCol = MiMOLookAndFeel::crayonLilac;
            }
            else if (isTrig)
            {
                cableCol = juce::Colour(0xFFFF7A18);
            }
            else if (isMod)
            {
                cableCol = comp.cableSourceIsOutput ? comp.cableSourceColour : pin.colour;
            }
            else
            {
                for (const auto& n : comp.nodes)
                {
                    if (n.id == srcNode && (n.type == NodeType::NestedEffect || n.type == NodeType::InstrumentNode))
                    {
                        cableCol = n.crayonColour;
                        break;
                    }
                }
            }

            // Singola sorgente su param:*, inst:in, sync:* (bpm/steps/chord), rockpi audio:p*, mixer audio:ch*;
            // Multi-sorgente ammessa su trigger:*, midi:in e audio:in
            const bool isFanInAllowed = isTrig || isMidi || dstPin.startsWith("trigger:") || dstPin == "midi:in" || (dstPin == "audio:in" && !isMod);
            comp.cables.erase(std::remove_if(comp.cables.begin(), comp.cables.end(),
                [&](const CanvasCable& c) {
                    if (!isFanInAllowed && c.targetNodeId == dstNode && c.targetPinId == dstPin)
                        return true;
                    if (c.sourceNodeId == srcNode && c.sourcePinId == srcPin &&
                        c.targetNodeId == dstNode && c.targetPinId == dstPin)
                        return true;
                    if (c.sourceNodeId == dstNode && c.sourcePinId == dstPin &&
                        c.targetNodeId == srcNode && c.targetPinId == srcPin)
                        return true;
                    return false;
                }),
                comp.cables.end());

            comp.cables.push_back({
                "c-" + juce::String(juce::Time::getMillisecondCounter()) + "-" + juce::String(rand() % 1000),
                srcNode, srcPin,
                dstNode, dstPin,
                isMod, cableCol, {},
                isTrig,
                isSync
            });
            OnboardingController::notifyManualCableDrawn(comp, isMod);

            if (dstPin == "inst:in")
            {
                // Regola ibrida Punto 1: quando uno Strumento riceve inst:in da un Modulo,
                // rimuove immediatamente eventuali cavi in uscita dal proprio audio:out
                comp.cables.erase(std::remove_if(comp.cables.begin(), comp.cables.end(),
                    [&](const CanvasCable& c) { return c.sourceNodeId == dstNode && c.sourcePinId == "audio:out"; }),
                    comp.cables.end());
            }

            if (isSync)
            {
                if (srcPin == "sync:steps" || srcPin.startsWith("sync:step") || dstPin == "sync:steps" || dstPin.startsWith("sync:step"))
                {
                    int srcSteps = 16;
                    for (const auto& sn : comp.nodes)
                    {
                        if (sn.id == srcNode)
                        {
                            for (const auto& p : sn.directParams) if (p.key == "steps") { srcSteps = juce::jlimit(1, 64, juce::roundToInt(p.value)); break; }
                            break;
                        }
                    }
                    comp.audioEngine.setNodeSteps(dstNode, srcSteps);
                    for (auto& dn : comp.nodes)
                    {
                        if (dn.id == dstNode)
                        {
                            for (auto& p : dn.directParams) if (p.key == "steps" || p.key == "length") p.value = static_cast<float>(srcSteps);
                            for (auto& b : dn.innerBlocks) for (auto& p : b.params) if (p.key == "steps" || p.key == "length") p.value = static_cast<float>(srcSteps);
                            if (srcSteps <= 32) dn.drumPage = 0;
                            CanvasGraphHelper::syncSequencerNodeWidthForSteps(dn, srcSteps);
                            break;
                        }
                    }
                }
                else if (srcPin == "sync:chord" || srcPin.startsWith("sync:chord") || dstPin == "sync:chord" || dstPin.startsWith("sync:chord"))
                {
                    int srcRoot = 0, srcType = 0;
                    for (const auto& sn : comp.nodes)
                    {
                        if (sn.id == srcNode)
                        {
                            for (const auto& p : sn.directParams)
                            {
                                if (p.key == "root") srcRoot = juce::jlimit(0, 11, juce::roundToInt(p.value));
                                else if (p.key == "type") srcType = juce::jlimit(0, 7, juce::roundToInt(p.value));
                            }
                            break;
                        }
                    }
                    comp.audioEngine.setNodeChord(dstNode, srcRoot, srcType);
                }
                else
                {
                    float srcBpm = 120.0f;
                    for (const auto& sn : comp.nodes)
                    {
                        if (sn.id == srcNode)
                        {
                            for (const auto& p : sn.directParams) if (p.key == "bpm") { srcBpm = p.value; break; }
                            break;
                        }
                    }
                    comp.audioEngine.setNodeBpm(dstNode, srcBpm);
                    for (auto& dn : comp.nodes)
                    {
                        if (dn.id == dstNode)
                        {
                            for (auto& p : dn.directParams) if (p.key == "bpm") p.value = srcBpm;
                            for (auto& b : dn.innerBlocks) for (auto& p : b.params) if (p.key == "bpm") p.value = srcBpm;
                            break;
                        }
                    }
                }
            }

            comp.syncAudioRoutes();
            comp.pushUndoSnapshot();
        }

        comp.isUnhookingExistingCable = false;
        comp.cableFreehandWorld.clear();
        comp.dragMode = MainComponent::DragMode::None;
        comp.repaint();
    }
    else if (comp.dragMode == MainComponent::DragMode::MoveGroup || comp.dragMode == MainComponent::DragMode::ResizeGroup)
    {
        comp.pushUndoSnapshot();
        comp.dragMode = MainComponent::DragMode::None;
        comp.draggedGroupId.clear();
        comp.groupResizeEdgeMask = 0;
        comp.repaint();
    }
    else if (comp.dragMode == MainComponent::DragMode::ResizePhraseNode)
    {
        comp.pushUndoSnapshot();
        comp.dragMode = MainComponent::DragMode::None;
        comp.draggedNodeId.clear();
        comp.repaint();
    }
    else if (comp.dragMode == MainComponent::DragMode::LassoSelection)
    {
        comp.dragMode = MainComponent::DragMode::None;
        comp.repaint();
    }
    else if (comp.dragMode == MainComponent::DragMode::MoveNode)
    {
        const float sidebarThreshold = static_cast<float>(comp.getWidth()) - (comp.sidebarOpen ? 280.0f : 50.0f);
        if (pt.x >= sidebarThreshold)
        {
            comp.pushUndoSnapshot();
            comp.deleteNode(comp.draggedNodeId);
            comp.hoveredAudioCableId.clear();
            comp.dragMode = MainComponent::DragMode::None;
            comp.draggedNodeId.clear();
            comp.repaint();
            return;
        }

        // Regola unica: solo un nodo singolo completamente scollegato può inserirsi in mezzo a una connessione
        if (comp.selectedNodeIds.size() <= 1 && comp.hoveredAudioCableId.isNotEmpty() &&
            isNodeCompletelyUnconnected(comp, comp.draggedNodeId))
        {
            if (tryInsertNodeOnCable(comp, comp.draggedNodeId, comp.hoveredAudioCableId))
            {
                comp.syncAudioRoutes();
                OnboardingController::notifyManualCableDrawn(comp, false);
            }
        }

        std::vector<juce::String> movedIds;
        for (const auto& n : comp.nodes)
            if (comp.isNodeSelected(n.id) || n.id == comp.draggedNodeId)
                movedIds.push_back(n.id);
        TrackCardGroupUi::finalizeNodeDropIntoGroup(comp, movedIds);
        comp.dragStartGroupBoundsMap.clear();
        if (comp.draggedNodeId.isNotEmpty())
            CanvasLayoutSolver::resolveOverlapsSmoothly(comp, comp.draggedNodeId);

        comp.hoveredAudioCableId.clear();
        comp.pushUndoSnapshot();
        comp.dragMode = MainComponent::DragMode::None;
        comp.draggedNodeId.clear();
        comp.repaint();
    }
    else if (comp.dragMode == MainComponent::DragMode::DragSidebarItem)
    {
        const float sidebarThreshold = static_cast<float>(comp.getWidth()) - (comp.sidebarOpen ? 308.0f : 44.0f);
        if (pt.x < sidebarThreshold)
        {
            juce::String droppedNodeId;
            if (!comp.draggedCatalogItem.isEffect)
            {
                if (comp.draggedCatalogItem.id == "hw-drum")
                {
                    if (!comp.isDrumInCanvas())
                        comp.toggleDrumInCanvas();

                    for (auto& n : comp.nodes)
                    {
                        if (n.id == "hw-drum")
                        {
                            n.pos = worldPt - n.size * 0.5f;
                            n.targetPos = n.pos;
                            n.isAnimatingPos = false;
                            droppedNodeId = n.id;
                            break;
                        }
                    }
                }
                else if (comp.draggedCatalogItem.id == "integrated-mic")
                {
                    if (!comp.isMicInCanvas())
                        comp.toggleMicInCanvas();

                    for (auto& n : comp.nodes)
                    {
                        if (n.isIntegratedMic || n.id == "hw-mic")
                        {
                            n.pos = worldPt - n.size * 0.5f;
                            n.targetPos = n.pos;
                            n.isAnimatingPos = false;
                            droppedNodeId = n.id;
                            break;
                        }
                    }
                }
                else if (comp.draggedCatalogItem.id == "integrated-webcam" || comp.draggedCatalogItem.id == "integrated-cam" ||
                         comp.draggedCatalogItem.id == "hw-eye" || comp.draggedCatalogItem.id == "hw-brows" ||
                         comp.draggedCatalogItem.id == "hw-eyes" || comp.draggedCatalogItem.id == "hw-smile" ||
                         comp.draggedCatalogItem.id == "hw-mustache" || comp.draggedCatalogItem.id == "hw-body" ||
                         comp.draggedCatalogItem.id == "hw-gest-hands" || comp.draggedCatalogItem.id == "hw-gest-face" ||
                         comp.draggedCatalogItem.id == "hw-gest-body" || comp.draggedCatalogItem.id == "hw-gest-social" ||
                         comp.draggedCatalogItem.id == "hw-crowd-space")
                {
                    const juce::String targetId = (comp.draggedCatalogItem.id == "integrated-webcam" || comp.draggedCatalogItem.id == "integrated-cam")
                        ? juce::String("hw-eye")
                        : comp.draggedCatalogItem.id;

                    const bool alreadyIn = std::any_of(comp.nodes.begin(), comp.nodes.end(), [&](const CanvasNode& n) {
                        return (targetId == "hw-eye") ? n.isHandVisionNode() : (n.id == targetId);
                    });
                    if (!alreadyIn)
                        comp.toggleVisionModuleInCanvas(targetId);

                    for (auto& n : comp.nodes)
                    {
                        const bool matches = (targetId == "hw-eye") ? n.isHandVisionNode() : (n.id == targetId);
                        if (matches)
                        {
                            n.pos = worldPt - n.size * 0.5f;
                            n.targetPos = n.pos;
                            n.isAnimatingPos = false;
                            droppedNodeId = n.id;
                            break;
                        }
                    }
                }
                else
                {
                    auto instNode = comp.createInstrumentNodeFromCatalog(comp.draggedCatalogItem, worldPt - juce::Point<float>{ 115.0f, 60.0f }, comp.fxCounter++);
                    droppedNodeId = instNode.id;
                    comp.nodes.push_back(instNode);
                }
            }
            else
            {
                auto fxNode = comp.createFxNodeFromCatalog(comp.draggedCatalogItem, worldPt - juce::Point<float>{ 130.0f, 80.0f }, comp.fxCounter++, false);
                droppedNodeId = fxNode.id;
                comp.nodes.push_back(fxNode);
            }

            if (comp.hoveredAudioCableId.isNotEmpty() && droppedNodeId.isNotEmpty())
            {
                tryInsertNodeOnCable(comp, droppedNodeId, comp.hoveredAudioCableId);
            }
            // Nessun cablaggio automatico su drop libero: l'utente collega i nodi reali come nell'hardware.

            if (droppedNodeId.isNotEmpty())
                OnboardingController::notifySidebarItemDropped(comp, droppedNodeId, comp.draggedCatalogItem);

            if (droppedNodeId.isNotEmpty())
            {
                for (auto git = comp.groups.rbegin(); git != comp.groups.rend(); ++git)
                {
                    if (!git->isCollapsed && git->bounds.contains(worldPt))
                    {
                        TrackCardGroupUi::addNodeToGroup(*git, droppedNodeId);
                        TrackCardGroupUi::fitGroupToMembers(comp, *git);
                        break;
                    }
                }
            }

            comp.syncAudioRoutes();
            comp.updateHardwareDeviceStates();
            if (droppedNodeId.isNotEmpty())
                CanvasLayoutSolver::resolveOverlapsSmoothly(comp, droppedNodeId);
            comp.pushUndoSnapshot();
        }
        comp.hoveredHwNodeId.clear();
        comp.hoveredAudioCableId.clear();
        comp.dragMode = MainComponent::DragMode::None;
        comp.repaint();
    }
    else if (comp.dragMode == MainComponent::DragMode::DragPolaroid)
    {
        for (int i = 0; i < 5; ++i)
        {
            if (comp.getSlotBounds(i).contains(pt))
            {
                comp.assignPolaroidToSlot(i, comp.pendingPolaroid);
                break;
            }
        }
        comp.hasPendingPolaroid = false;
        comp.hoveredSlotIndex = -1;
        comp.dragMode = MainComponent::DragMode::None;
        comp.repaint();
    }
    else
    {
        if (comp.dragMode == MainComponent::DragMode::PanCanvas)
        {
            if (!comp.isRightClickPan && comp.rightMouseDownPos.getDistanceFrom({ 0.0f, 0.0f }) > 0.001f)
            {
                comp.dragMode = MainComponent::DragMode::None;
                comp.rightMouseDownPos = { 0.0f, 0.0f };
                comp.isRightClickPan = false;
                CanvasContextMenu::showContextMenu(comp, pt);
                comp.repaint();
                return;
            }
        }

        if (comp.dragMode == MainComponent::DragMode::DragSettingsVolume)
            comp.saveSettings();

        // Molla di ritorno al centro per la manopola Pitch Bend al rilascio del mouse
        if (comp.dragMode == MainComponent::DragMode::TurnKnob && comp.draggedBlockId == "direct" && comp.draggedParamKey == "pitch_bend")
        {
            for (auto& n : comp.nodes)
            {
                if (n.id != comp.draggedNodeId)
                    continue;
                for (auto& p : n.directParams)
                {
                    if (p.key == "pitch_bend")
                    {
                        p.setFromNormalized(0.5f);
                        comp.audioEngine.setModulation(n.id, "pitch_bend", 0.5f);
                        break;
                    }
                }
                break;
            }
        }

        if (comp.dragMode == MainComponent::DragMode::InteractModule)
        {
            for (auto& n : comp.nodes)
            {
                if (n.id == comp.draggedNodeId)
                {
                    MixingEffectsUi::handleMouseUpIfHandled(comp, n);
                    WindModuleUi::handleMouseUpIfHandled(comp, n);
                    BuddyBandUi::handleMouseUpIfHandled(comp, n);
                    RhythmSeqModuleUi::handleMouseUpIfHandled(comp, n, worldPt, e);
                    break;
                }
            }
        }

        if ((comp.dragMode == MainComponent::DragMode::TurnKnob ||
             comp.dragMode == MainComponent::DragMode::InteractModule) &&
            comp.draggedNodeId.isNotEmpty())
            OnboardingController::notifyParamOrSeqEdited(comp, comp.draggedNodeId);

        comp.dragMode = MainComponent::DragMode::None;
        comp.rightMouseDownPos = { 0.0f, 0.0f };
        comp.isRightClickPan = false;
        comp.repaint();
    }
}

} // namespace mimo
