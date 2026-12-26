#include "CanvasRenderer.h"
#include "MainComponent.h"
#include "PresetCatalog.h"
#include "MiMOLookAndFeel.h"
#include "ThemeAssetPack.h"
#include "TrackCardGroupUi.h"
#include "StudioGhostOverlay.h"
#include <algorithm>

namespace mimo
{

void CanvasRenderer::paintStudioCanvas(juce::Graphics& g, MainComponent& comp)
{
    juce::Graphics::ScopedSaveState state(g);
    g.addTransform(juce::AffineTransform::scale(comp.canvasZoom).translated(comp.canvasOffset.x, comp.canvasOffset.y));

    const float invZ = 1.0f / juce::jmax(0.15f, comp.canvasZoom);
    const juce::Rectangle<float> visibleWorld(
        -comp.canvasOffset.x * invZ - 64.0f,
        -comp.canvasOffset.y * invZ - 64.0f,
        static_cast<float>(comp.getWidth()) * invZ + 128.0f,
        static_cast<float>(comp.getHeight()) * invZ + 128.0f);

    const auto& allPins = comp.collectAllPins();

    // 0. Disegna gli Sticker & Asset grafici del Tema (Fase B) e i Gruppi Visivi (Ctrl+G) sullo sfondo
    ThemeAssetPack::instance().paintCanvasStickers(g);
    paintGroups(g, comp);

    // 1. Disegna tutti i Cavi con evidenziazione selettiva e culling viewport
    paintCables(g, comp, allPins);

    // 2. Cavo in fase di disegno a mano libera
    paintLiveCable(g, comp);

    // 3. Disegna ciascun Nodo visibile nel viewport seguito immediatamente dai suoi Pin
    for (const auto& node : comp.nodes)
    {
        if (TrackCardGroupUi::isNodeHiddenByCollapsedGroup(comp, node.id))
            continue;
        const juce::Rectangle<float> nodeWorld(node.pos.x - 16.0f, node.pos.y - 16.0f,
                                               node.size.x + 32.0f, node.size.y + 32.0f);
        if (!visibleWorld.intersects(nodeWorld))
            continue;
        paintCanvasNode(g, comp, node);
        paintPinsForNode(g, comp, allPins, node.id);
    }

    StudioGhostOverlay::paintWorldGhostIndicators(g, comp);

    // 4. Selezione Multipla Lasso Pastello
    paintMarqueeSelection(g, comp);

    // 5. Tendine interattive per la selezione diretta di Webcam / Microfono
    paintCanvasDropdowns(g, comp);
}

void CanvasRenderer::paintGroups(juce::Graphics& g, MainComponent& comp)
{
    for (const auto& grp : comp.groups)
    {
        if (grp.isCollapsed)
            TrackCardGroupUi::paintCollapsedTrackCard(g, comp, grp);
        else
            TrackCardGroupUi::paintExpandedGroup(g, comp, grp);
    }
}

void CanvasRenderer::paintCables(juce::Graphics& g, MainComponent& comp, const std::vector<PinHit>& allPins)
{
    auto findPinInfo = [&allPins, &comp](const juce::String& nId, const juce::String& pId, juce::Point<float>& outPos, juce::Point<float>& outNorm)
    {
        for (const auto& p : allPins)
        {
            if (p.nodeId == nId && p.pinId == pId)
            {
                outPos = p.worldPos;
                outNorm = p.normal;
                return;
            }
        }

        // Fallback: se il pin è nascosto perché il gruppo/sottogruppo è collassato,
        // àncora il cavo sul bordo destro della rispettiva testata chiusa
        for (const auto& n : comp.nodes)
        {
            if (n.id == nId)
            {
                if (n.id == "hw-drum")
                {
                    float py = n.pos.y + 72.0f;
                    const int numPads = !n.outputGroups.empty() ? static_cast<int>(n.outputGroups.size()) : comp.activePiezoCount;
                    for (int i = 0; i < numPads; ++i)
                    {
                        const juce::String idxStr = juce::String(i + 1);
                        if (pId.endsWith(idxStr))
                        {
                            outPos = { n.pos.x + n.size.x, py + 13.0f };
                            outNorm = { 1.0f, 0.0f };
                            return;
                        }
                        py += 28.0f;
                        if (i < static_cast<int>(n.outputGroups.size()) && n.outputGroups[static_cast<size_t>(i)].isExpanded)
                            py += 50.0f;
                    }
                }
                else if (!n.outputGroups.empty())
                {
                    const bool isEye = n.isAnyVisionNode();
                    const bool isMic = (n.isIntegratedMic || n.id == "hw-mic");
                    float curY = isEye ? (n.pos.y + 168.0f) : (isMic ? (n.pos.y + 104.0f) : (n.pos.y + 96.0f));

                    for (size_t gIdx = 0; gIdx < n.outputGroups.size(); ++gIdx)
                    {
                        const auto& grp = n.outputGroups[gIdx];
                        if (!grp.parentGroup.isEmpty())
                            continue;

                        const float topHeaderCentreY = curY + 12.0f;
                        curY += 26.0f;

                        if (grp.items.empty()) // Ha sottogruppi
                        {
                            if (!grp.isExpanded)
                            {
                                for (const auto& sub : n.outputGroups)
                                {
                                    if (sub.parentGroup == grp.id)
                                    {
                                        for (const auto& item : sub.items)
                                        {
                                            if (item.pinId == pId)
                                            {
                                                outPos = { n.pos.x + n.size.x, topHeaderCentreY };
                                                outNorm = { 1.0f, 0.0f };
                                                return;
                                            }
                                        }
                                    }
                                }
                            }
                            else
                            {
                                for (const auto& sub : n.outputGroups)
                                {
                                    if (sub.parentGroup != grp.id)
                                        continue;

                                    const float subHeaderCentreY = curY + 11.0f;
                                    curY += 23.0f;

                                    if (!sub.isExpanded)
                                    {
                                        for (const auto& item : sub.items)
                                        {
                                            if (item.pinId == pId)
                                            {
                                                outPos = { n.pos.x + n.size.x, subHeaderCentreY };
                                                outNorm = { 1.0f, 0.0f };
                                                return;
                                            }
                                        }
                                    }
                                    else
                                    {
                                        curY += static_cast<float>(sub.items.size()) * 24.0f;
                                    }
                                }
                            }
                        }
                        else // Gruppo lineare diretto
                        {
                            if (!grp.isExpanded)
                            {
                                for (const auto& item : grp.items)
                                {
                                    if (item.pinId == pId)
                                    {
                                        outPos = { n.pos.x + n.size.x, topHeaderCentreY };
                                        outNorm = { 1.0f, 0.0f };
                                        return;
                                    }
                                }
                            }
                            else
                            {
                                curY += static_cast<float>(grp.items.size()) * 24.0f;
                            }
                        }
                    }
                }
                break;
            }
        }

        outPos = {};
        outNorm = {};
    };

    const int trigSrc = comp.lastTriggerSourceCode.load();
    const float pulseVal = comp.triggerPulseAlpha.load();
    const bool isPulse = (pulseVal > 0.08f);

    for (size_t i = 0; i < comp.cables.size(); ++i)
    {
        const auto& c = comp.cables[i];
        const auto* srcColGrp = TrackCardGroupUi::findCollapsedGroupForNode(comp, c.sourceNodeId);
        const auto* dstColGrp = TrackCardGroupUi::findCollapsedGroupForNode(comp, c.targetNodeId);
        if (srcColGrp != nullptr && srcColGrp == dstColGrp)
            continue;

        juce::Point<float> p1, p2, n1, n2;
        findPinInfo(c.sourceNodeId, c.sourcePinId, p1, n1);
        findPinInfo(c.targetNodeId, c.targetPinId, p2, n2);

        if (srcColGrp != nullptr)
        {
            const auto cb = TrackCardGroupUi::getCollapsedCardBounds(*srcColGrp);
            p1 = { cb.getRight(), cb.getCentreY() };
            n1 = { 1.0f, 0.0f };
        }
        if (dstColGrp != nullptr)
        {
            const auto cb = TrackCardGroupUi::getCollapsedCardBounds(*dstColGrp);
            p2 = { cb.getX(), cb.getCentreY() };
            n2 = { -1.0f, 0.0f };
        }
        {
            const float invZ = 1.0f / juce::jmax(0.15f, comp.canvasZoom);
            const juce::Rectangle<float> visW(
                -comp.canvasOffset.x * invZ - 140.0f,
                -comp.canvasOffset.y * invZ - 140.0f,
                static_cast<float>(comp.getWidth()) * invZ + 280.0f,
                static_cast<float>(comp.getHeight()) * invZ + 280.0f);
            const auto cableBox = juce::Rectangle<float>::leftTopRightBottom(
                std::min(p1.x, p2.x), std::min(p1.y, p2.y),
                std::max(p1.x, p2.x), std::max(p1.y, p2.y)).expanded(120.0f);
            if (!visW.intersects(cableBox))
                continue;
        }
        const bool isHover = (c.id == comp.hoveredAudioCableId || comp.isCableSelected(c.id));
        const bool isTrigCable = (c.isTrigger || c.sourcePinId.startsWith("trigger:") || c.targetPinId.startsWith("trigger:"));

        bool cableMatches = false;
        if (isPulse)
        {
            if (trigSrc == 1) // hw-drum
            {
                if (c.sourceNodeId == "hw-drum" || (c.sourceNodeId == "rockpi" && c.sourcePinId == "audio:p1"))
                    cableMatches = true;
            }
            else if (trigSrc == 2) // hw-mic
            {
                if (c.sourceNodeId == "hw-mic" || (c.sourceNodeId == "rockpi" && c.sourcePinId == "audio:p4"))
                    cableMatches = true;
            }
            else if (trigSrc == 3) // hw-eye
            {
                if (c.sourceNodeId == "hw-eye" || c.sourceNodeId == "hw-webcam" || (c.sourceNodeId == "rockpi" && c.sourcePinId == "audio:p2"))
                {
                    const int fIdx = comp.lastTriggerFingerIdx.load();
                    const bool isSec = comp.lastTriggerIsSecondary.load();
                    if (fIdx >= 0)
                    {
                        if (!isSec)
                        {
                            if (fIdx == 0 && (c.sourcePinId == "trigger:dx_pinch_idx" || c.sourcePinId == "trigger:out")) cableMatches = true;
                            else if (fIdx == 1 && c.sourcePinId == "trigger:dx_pinch_mid") cableMatches = true;
                            else if (fIdx == 2 && c.sourcePinId == "trigger:dx_pinch_rng") cableMatches = true;
                            else if (fIdx == 3 && c.sourcePinId == "trigger:dx_pinch_pky") cableMatches = true;
                        }
                        else
                        {
                            if (fIdx == 0 && (c.sourcePinId == "trigger:sx_pinch_idx" || c.sourcePinId == "trigger:out")) cableMatches = true;
                            else if (fIdx == 1 && c.sourcePinId == "trigger:sx_pinch_mid") cableMatches = true;
                            else if (fIdx == 2 && c.sourcePinId == "trigger:sx_pinch_rng") cableMatches = true;
                            else if (fIdx == 3 && c.sourcePinId == "trigger:sx_pinch_pky") cableMatches = true;
                        }
                    }
                    else
                    {
                        cableMatches = true;
                    }
                }
            }
            else if (trigSrc >= 5 && trigSrc <= 8)
            {
                const juce::String expectedSrc = (trigSrc == 5) ? "hw-brows"
                                               : (trigSrc == 6) ? "hw-eyes"
                                               : (trigSrc == 7) ? "hw-smile"
                                                                : "hw-mustache";
                if (c.sourceNodeId == expectedSrc)
                {
                    const juce::String lp = comp.getLastTriggerPin();
                    if (lp.isEmpty() || c.sourcePinId == lp || c.sourcePinId == "inst:out" ||
                        (c.sourcePinId == "inst:dx" && !comp.lastTriggerIsSecondary.load()) ||
                        (c.sourcePinId == "inst:sx" && comp.lastTriggerIsSecondary.load()))
                        cableMatches = true;
                }
            }
            else if (trigSrc == 4) // instrument
            {
                if (c.targetNodeId == comp.selectedNodeId || c.sourceNodeId == comp.selectedNodeId)
                    cableMatches = true;
            }
        }

        const bool isSyncCable = c.isSync || c.sourcePinId.startsWith("sync:") || c.targetPinId.startsWith("sync:");
        const bool isMidiCable = (c.sourcePinId == "midi:out" || c.sourcePinId == "note:out" || c.targetPinId == "midi:in");
        const bool isInstLinkCable = (c.sourcePinId.startsWith("inst:") || c.targetPinId == "inst:in");
        const bool isVisualCable = (c.sourcePinId.startsWith("visual:") || c.sourcePinId.startsWith("dmx:") || c.targetPinId.startsWith("visual:") || c.targetPinId.startsWith("dmx:"));
        juce::Colour cableColor = c.colour;
        if (isVisualCable)
        {
            cableColor = MiMOLookAndFeel::familyVisual;
        }
        else if (isSyncCable)
        {
            if (c.sourcePinId.startsWith("sync:chord") || c.targetPinId.startsWith("sync:chord"))
                cableColor = MiMOLookAndFeel::familyMix;
            else
                cableColor = MiMOLookAndFeel::familyTempo;
        }
        else if (isInstLinkCable || isMidiCable)
        {
            cableColor = MiMOLookAndFeel::familyInstrument;
        }
        else if (isTrigCable)
        {
            cableColor = MiMOLookAndFeel::familyTempo;
        }
        else if (c.isModulation)
        {
            cableColor = MiMOLookAndFeel::familyInput;
        }
        else
        {
            for (const auto& n : comp.nodes)
            {
                if (n.id == c.sourceNodeId)
                {
                    cableColor = MiMOLookAndFeel::familyColour(ThemeManager::classifyNodeFamily(n));
                    break;
                }
            }
        }

        if (c.isWirelessBus)
        {
            const juce::String bName = c.busName.isNotEmpty() ? c.busName : "Bus";
            const juce::Point<float> dir1 = (n1.getDistanceFromOrigin() > 0.1f) ? n1 : juce::Point<float>(1.0f, 0.0f);
            const juce::Point<float> dir2 = (n2.getDistanceFromOrigin() > 0.1f) ? n2 : juce::Point<float>(-1.0f, 0.0f);
            const juce::Rectangle<float> b1(p1.x + dir1.x * 48.0f - 42.0f, p1.y + dir1.y * 20.0f - 10.0f, 84.0f, 20.0f);
            const juce::Rectangle<float> b2(p2.x + dir2.x * 48.0f - 42.0f, p2.y + dir2.y * 20.0f - 10.0f, 84.0f, 20.0f);

            auto drawBusBadge = [&](const juce::Rectangle<float>& r, const juce::Point<float>& pinPt, const juce::String& txt)
            {
                g.setColour(cableColor.withAlpha(0.75f));
                g.drawLine(pinPt.x, pinPt.y, r.getCentreX(), r.getCentreY(), 1.6f);
                g.setColour(MiMOLookAndFeel::paperCard);
                g.fillRoundedRectangle(r, 6.0f);
                g.setColour(cableColor.withAlpha(isHover ? 1.0f : 0.85f));
                g.drawRoundedRectangle(r, 6.0f, isHover ? 2.0f : 1.3f);
                g.setColour(MiMOLookAndFeel::fountainInk);
                g.setFont(juce::Font(8.8f, juce::Font::bold));
                g.drawText(txt, r.toNearestInt(), juce::Justification::centred, true);
            };
            drawBusBadge(b1, p1, "-> " + bName);
            drawBusBadge(b2, p2, bName + " ->");
        }
        else
        {
            MiMOLookAndFeel::drawInkCable(g, p1, p2, c.freehandNorm,
                                          static_cast<int>(i) * 37 + 11, comp.boilTick,
                                          c.isModulation,
                                          cableColor,
                                          isHover, false,
                                          n1, n2,
                                          isTrigCable,
                                          (cableMatches && isTrigCable) ? pulseVal : 0.0f);
        }
    }
}

void CanvasRenderer::paintLiveCable(juce::Graphics& g, MainComponent& comp)
{
    if (comp.dragMode == MainComponent::DragMode::DrawCable)
    {
        juce::Path livePath;
        livePath.startNewSubPath(comp.cableStartWorld);
        for (const auto& pt : comp.cableFreehandWorld)
            livePath.lineTo(pt);
        livePath.lineTo(comp.cableCurrentWorld);

        if (comp.cableSourceShape == MiMOLookAndFeel::PinShapeType::VisualHexagon || comp.cableSourcePinId.startsWith("visual:") || comp.cableSourcePinId.startsWith("dmx:"))
        {
            g.setColour(MiMOLookAndFeel::familyVisual.withAlpha(0.95f));
            g.strokePath(livePath, juce::PathStrokeType(4.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        else if (comp.cableSourceIsSync || comp.cableSourceShape == MiMOLookAndFeel::PinShapeType::SyncSquare || comp.cableSourcePinId.startsWith("sync:"))
        {
            g.setColour(MiMOLookAndFeel::familyTempo.withAlpha(0.95f));
            g.strokePath(livePath, juce::PathStrokeType(4.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        else if (comp.cableSourceShape == MiMOLookAndFeel::PinShapeType::MidiPentagon || comp.cableSourcePinId == "midi:out" || comp.cableSourcePinId == "midi:in" || comp.cableSourcePinId.startsWith("inst:"))
        {
            g.setColour(MiMOLookAndFeel::familyInstrument.withAlpha(0.92f));
            g.strokePath(livePath, juce::PathStrokeType(4.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        else if (comp.cableSourceIsTrigger)
        {
            g.setColour(MiMOLookAndFeel::familyTempo.withAlpha(0.92f));
            g.strokePath(livePath, juce::PathStrokeType(4.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        else if (comp.cableSourceIsMod)
        {
            g.setColour(MiMOLookAndFeel::familyInput.withAlpha(0.88f));
            g.strokePath(livePath, juce::PathStrokeType(5.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        else if (comp.cableSourceColour != MiMOLookAndFeel::fountainInk && comp.cableSourceColour != juce::Colours::transparentBlack)
        {
            g.setColour(comp.cableSourceColour.withAlpha(0.85f));
            g.strokePath(livePath, juce::PathStrokeType(4.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.strokePath(livePath, juce::PathStrokeType(2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
}

void CanvasRenderer::paintPinsForNode(juce::Graphics& g, MainComponent& comp, const std::vector<PinHit>& allPins, const juce::String& nodeId)
{
    const int trigSrc = comp.lastTriggerSourceCode.load();
    const float pulseVal = comp.triggerPulseAlpha.load();
    const bool isPulse = (pulseVal > 0.08f);

    PinHit dragSourcePin;
    const bool isDrawingCable = (comp.dragMode == MainComponent::DragMode::DrawCable);
    if (isDrawingCable)
    {
        dragSourcePin.nodeId = comp.cableSourceNodeId;
        dragSourcePin.pinId = comp.cableSourcePinId;
        dragSourcePin.isOutput = comp.cableSourceIsOutput;
        dragSourcePin.isMod = comp.cableSourceIsMod;
        dragSourcePin.colour = comp.cableSourceColour;
        dragSourcePin.shapeType = comp.cableSourceShape;
    }

    for (const auto& pin : allPins)
    {
        if (pin.nodeId != nodeId)
            continue;

        const float r = (pin.shapeType == MiMOLookAndFeel::PinShapeType::TriggerDiamond) ? 7.5f : (pin.isMod ? 6.5f : 6.0f);
        const bool isHovered = (comp.hasHoveredPin && comp.hoveredPinNodeId == pin.nodeId && comp.hoveredPinId == pin.pinId);
        const bool isSelected = (comp.selectedPinNodeId == pin.nodeId && comp.selectedPinId == pin.pinId);
        const bool pinIsTrig = (pin.shapeType == MiMOLookAndFeel::PinShapeType::TriggerDiamond);
        const bool isValidTarget = isDrawingCable && CanvasGeometry::arePinsCompatible(dragSourcePin, pin);

        bool pinMatches = false;
        if (isPulse)
        {
            if (trigSrc == 1 && pin.nodeId == "hw-drum") pinMatches = true;
            else if (trigSrc == 2 && (pin.nodeId == "hw-mic")) pinMatches = true;
            else if (trigSrc == 3 && (pin.nodeId == "hw-eye" || pin.nodeId == "hw-webcam"))
            {
                const int fIdx = comp.lastTriggerFingerIdx.load();
                const bool isSec = comp.lastTriggerIsSecondary.load();
                if (fIdx >= 0)
                {
                    if (!isSec)
                    {
                        if (fIdx == 0 && pin.pinId == "trigger:dx_pinch_idx") pinMatches = true;
                        else if (fIdx == 1 && pin.pinId == "trigger:dx_pinch_mid") pinMatches = true;
                        else if (fIdx == 2 && pin.pinId == "trigger:dx_pinch_rng") pinMatches = true;
                        else if (fIdx == 3 && pin.pinId == "trigger:dx_pinch_pky") pinMatches = true;
                    }
                    else
                    {
                        if (fIdx == 0 && pin.pinId == "trigger:sx_pinch_idx") pinMatches = true;
                        else if (fIdx == 1 && pin.pinId == "trigger:sx_pinch_mid") pinMatches = true;
                        else if (fIdx == 2 && pin.pinId == "trigger:sx_pinch_rng") pinMatches = true;
                        else if (fIdx == 3 && pin.pinId == "trigger:sx_pinch_pky") pinMatches = true;
                    }
                }
                else
                {
                    pinMatches = true;
                }
            }
            else if (trigSrc >= 5 && trigSrc <= 8)
            {
                const juce::String expectedSrc = (trigSrc == 5) ? "hw-brows"
                                               : (trigSrc == 6) ? "hw-eyes"
                                               : (trigSrc == 7) ? "hw-smile"
                                                                : "hw-mustache";
                if (pin.nodeId == expectedSrc && pin.pinId == comp.getLastTriggerPin())
                    pinMatches = true;
            }
        }
        const bool isFiring = (pinIsTrig && pinMatches && isPulse);

        MiMOLookAndFeel::drawPinJack(g, pin.worldPos, r, pin.shapeType, pin.colour,
                                     isHovered, isSelected, isValidTarget, isFiring);
    }
}

void CanvasRenderer::paintPins(juce::Graphics& g, MainComponent& comp, const std::vector<PinHit>& allPins)
{
    for (const auto& node : comp.nodes)
        paintPinsForNode(g, comp, allPins, node.id);
}

void CanvasRenderer::paintCanvasDropdowns(juce::Graphics& g, MainComponent& comp)
{
    if (!comp.camDropdownOpen && !comp.micDropdownOpen)
        return;

    for (const auto& node : comp.nodes)
    {
        if (node.type != NodeType::HardwareModule)
            continue;

        const bool isMicNode = (node.isIntegratedMic || node.id == "hw-mic");
        const bool isCamNode = node.isAnyVisionNode();
        if (isMicNode && !comp.micDropdownOpen)
            continue;
        if (isCamNode && !comp.camDropdownOpen)
            continue;

        const juce::Rectangle<float> box(node.pos.x, node.pos.y, node.size.x, node.size.y);
        const auto devRow = MainComponent::getIntegratedDeviceRowBounds(box);
        const juce::StringArray options = isMicNode ? comp.getMicDropdownOptions() : comp.getCameraDropdownOptions();
        if (options.isEmpty())
            continue;

        const float itemH = 22.0f;
        const float totalH = static_cast<float>(options.size()) * itemH + 6.0f;
        const juce::Rectangle<float> dropdownBox(devRow.getX(), devRow.getBottom() + 3.0f, devRow.getWidth(), totalH);

        // Ombra sotto la tendina
        g.setColour(juce::Colours::black.withAlpha(comp.isDarkMode ? 0.40f : 0.18f));
        g.fillRoundedRectangle(dropdownBox.translated(0.0f, 3.0f), 5.0f);

        // Sfondo tendina
        g.setColour(MiMOLookAndFeel::paperBg);
        g.fillRoundedRectangle(dropdownBox, 4.0f);
        MiMOLookAndFeel::drawSketchBox(g, dropdownBox, 888, MiMOLookAndFeel::crayonCyan, 0.40f,
                                       juce::Colours::transparentBlack, 1.2f, false, MiMOLookAndFeel::paperBg);

        const int currentIdx = comp.micDeviceIndex.load();
        const auto videoItems = isCamNode ? comp.getVideoSourceItems() : std::vector<VideoSourceItem>{};

        for (int i = 0; i < options.size(); ++i)
        {
            const juce::Rectangle<float> itemRect(dropdownBox.getX() + 3.0f, dropdownBox.getY() + 3.0f + static_cast<float>(i) * itemH,
                                                  dropdownBox.getWidth() - 6.0f, itemH);

            bool isSelected = false;
            if (isCamNode)
            {
                if (i == 0)
                    isSelected = comp.preferredCameraName.isEmpty();
                else if (i < static_cast<int>(videoItems.size()))
                    isSelected = comp.preferredCameraName.equalsIgnoreCase(videoItems[static_cast<size_t>(i)].deviceName);
            }
            else
            {
                if (i == 0) isSelected = (currentIdx == -1);
                else isSelected = (currentIdx == (i - 1));
            }

            if (isSelected)
            {
                g.setColour(MiMOLookAndFeel::crayonCyan.withAlpha(0.25f));
                g.fillRoundedRectangle(itemRect, 3.0f);
            }

            if (i > 0)
            {
                g.setColour(MiMOLookAndFeel::inkMuted.withAlpha(0.20f));
                g.drawLine(itemRect.getX() + 4.0f, itemRect.getY(), itemRect.getRight() - 4.0f, itemRect.getY(), 0.8f);
            }

            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(9.5f, isSelected ? juce::Font::bold : juce::Font::plain));
            const juce::String prefix = isSelected ? "* " : "   ";
            g.drawText(prefix + options[i], itemRect.reduced(6.0f, 0.0f).toNearestInt(), juce::Justification::centredLeft);
        }
    }
}

void CanvasRenderer::paintNestedModal(juce::Graphics& g, MainComponent& comp, const CanvasNode& node)
{
    g.fillAll(MiMOLookAndFeel::fountainInk.withAlpha(0.62f));

    const auto modal = comp.getLocalBounds().toFloat().reduced(36.0f, 30.0f);
    MiMOLookAndFeel::drawSketchBox(g, modal, 600, node.crayonColour, 0.16f,
                                   juce::Colours::transparentBlack, 2.5f, false, MiMOLookAndFeel::paperBg);

    // Header Modale (Fase 9.1, 9.2, 9.3 & 11.2)
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(18.5f, juce::Font::bold));
    g.drawText("SUB-CANVAS A NODI DSP: " + node.label,
               static_cast<int>(modal.getX() + 20), static_cast<int>(modal.getY() + 14), 520, 24, juce::Justification::centredLeft);

    g.setColour(MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font(12.0f, juce::Font::plain));
    g.drawText("Flusso del segnale a nodi (INGRESSO -> Blocchi DSP collegati da cavi IN/OUT -> USCITA). Clicca a destra per aggiungere stadi.",
               static_cast<int>(modal.getX() + 20), static_cast<int>(modal.getY() + 38), 660, 18, juce::Justification::centredLeft);

    // 4 Pulsanti Gestione Preset & Ritorno (Fase 9.3)
    const juce::Rectangle<float> saveBtn(modal.getRight() - 620.0f, modal.getY() + 14.0f, 126.0f, 34.0f);
    const juce::Rectangle<float> copyBtn(modal.getRight() - 486.0f, modal.getY() + 14.0f, 134.0f, 34.0f);
    const juce::Rectangle<float> resetBtn(modal.getRight() - 344.0f, modal.getY() + 14.0f, 152.0f, 34.0f);
    const juce::Rectangle<float> closeBtn(modal.getRight() - 184.0f, modal.getY() + 14.0f, 166.0f, 34.0f);

    auto drawHdrBtn = [&](juce::Rectangle<float> r, const juce::String& txt, juce::Colour col, int seedId) {
        MiMOLookAndFeel::drawSketchBox(g, r, seedId, col, 0.72f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(11.5f, juce::Font::bold));
        g.drawText(txt, r.toNearestInt(), juce::Justification::centred);
    };
    drawHdrBtn(saveBtn,  "Salva Preset",         MiMOLookAndFeel::crayonSage,   604);
    drawHdrBtn(copyBtn,  "+ Salva Copia Custom", MiMOLookAndFeel::crayonCyan,   605);
    drawHdrBtn(resetBtn, "Ripristina Originale", MiMOLookAndFeel::crayonOchre,  606);
    drawHdrBtn(closeBtn, "<- Torna al Canvas",   MiMOLookAndFeel::crayonCherry, 601);

    // Nodo Group Input a sinistra con Pin Jack di uscita
    juce::Rectangle<float> groupIn(modal.getX() + 24.0f, modal.getY() + 145.0f, 178.0f, 142.0f);
    MiMOLookAndFeel::drawSketchBox(g, groupIn, 602, MiMOLookAndFeel::crayonOchre, 0.52f, juce::Colours::transparentBlack, 2.0f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(13.0f, juce::Font::bold));
    g.drawText("INGRESSO NODO", groupIn.reduced(10, 8).removeFromTop(18).toNearestInt(), juce::Justification::centredLeft);
    g.setFont(juce::Font(10.0f, juce::Font::plain));
    g.drawText("Riceve dal Canvas:\n- TRIG / Impulsi Ritmici\n- MIDI / Note & Accordi\n- Audio / Modulazioni CV", groupIn.reduced(10, 30).toNearestInt(), juce::Justification::topLeft);
    g.setFont(juce::Font(8.5f, juce::Font::bold));
    g.drawText("OUT", static_cast<int>(groupIn.getRight() - 34), static_cast<int>(groupIn.getCentreY() - 7.0f), 26, 14, juce::Justification::centredRight);

    // Palette Laterale Destra dei Micro-Componenti DSP (Fase 9.1, 9.2 & 11.2)
    const float palW = 248.0f;
    const juce::Rectangle<float> palBox(modal.getRight() - palW - 16.0f, modal.getY() + 62.0f, palW, modal.getHeight() - 78.0f);
    MiMOLookAndFeel::drawSketchBox(g, palBox, 610, MiMOLookAndFeel::paperCard, 0.85f, juce::Colours::transparentBlack, 1.8f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(12.5f, juce::Font::bold));
    g.drawText("LIBRERIA NODI MICRO-DSP", static_cast<int>(palBox.getX() + 10), static_cast<int>(palBox.getY() + 8), static_cast<int>(palW - 20), 18, juce::Justification::centredLeft);
    g.setColour(MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font(9.5f, juce::Font::plain));
    g.drawText("Clicca un nodo per inserirlo nella catena:", static_cast<int>(palBox.getX() + 10), static_cast<int>(palBox.getY() + 24), static_cast<int>(palW - 20), 14, juce::Justification::centredLeft);

    const auto paletteBlocks = PresetCatalog::getMicroDspPaletteBlocks();
    float py = palBox.getY() + 44.0f;
    for (size_t i = 0; i < paletteBlocks.size(); ++i)
    {
        const auto& pb = paletteBlocks[i];
        juce::Rectangle<float> card(palBox.getX() + 8.0f, py, palW - 16.0f, 38.0f);
        MiMOLookAndFeel::drawSketchBox(g, card, 620 + static_cast<int>(i), pb.colour, 0.48f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(10.5f, juce::Font::bold));
        g.drawText("+ " + pb.label, static_cast<int>(card.getX() + 8), static_cast<int>(card.getY() + 3), static_cast<int>(card.getWidth() - 16), 15, juce::Justification::centredLeft);
        g.setColour(MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font(8.8f, juce::Font::plain));
        g.drawText(pb.faustCode, static_cast<int>(card.getX() + 8), static_cast<int>(card.getY() + 19), static_cast<int>(card.getWidth() - 16), 14, juce::Justification::centredLeft);
        py += 44.0f;
    }

    // Nodo Group Output prima della palette con Pin Jack di ingresso
    juce::Rectangle<float> groupOut(palBox.getX() - 172.0f, modal.getY() + 160.0f, 154.0f, 110.0f);
    MiMOLookAndFeel::drawSketchBox(g, groupOut, 603, MiMOLookAndFeel::crayonSage, 0.52f, juce::Colours::transparentBlack, 2.0f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(13.0f, juce::Font::bold));
    g.drawText("USCITA NODO", groupOut.reduced(12, 8).removeFromTop(18).toNearestInt(), juce::Justification::centredLeft);
    g.setFont(juce::Font(10.0f, juce::Font::plain));
    g.drawText("Invia al Canvas:\n- Audio Stereo Out\n- Striscia VU Meter", groupOut.reduced(12, 30).toNearestInt(), juce::Justification::topLeft);
    g.setFont(juce::Font(8.5f, juce::Font::bold));
    g.drawText("IN", static_cast<int>(groupOut.getX() + 10), static_cast<int>(groupOut.getCentreY() - 7.0f), 22, 14, juce::Justification::centredLeft);

    // Fase 11.2: Cavi curvi (drawInkCable) e Pin Jack tra i nodi interni (INGRESSO -> Nodi DSP -> USCITA)
    const std::vector<juce::Point<float>> emptyFreehand;
    juce::Point<float> prevOutPin(groupIn.getRight(), groupIn.getCentreY());
    for (size_t bi = 0; bi < node.innerBlocks.size(); ++bi)
    {
        const auto& b = node.innerBlocks[bi];
        const float bw = std::max(225.0f, static_cast<float>(b.params.size()) * 95.0f + 36.0f);
        const juce::Rectangle<float> bRect(modal.getX() + b.pos.x, modal.getY() + b.pos.y, bw, 208.0f);
        const juce::Point<float> inPin(bRect.getX(), bRect.getY() + 42.0f);
        const juce::Colour cableCol = (b.colour != juce::Colours::transparentBlack) ? b.colour : node.crayonColour;
        MiMOLookAndFeel::drawInkCable(g, prevOutPin, inPin, emptyFreehand, 650 + static_cast<int>(bi), 0, false, cableCol, false, false, { 1.0f, 0.0f }, { -1.0f, 0.0f }, false, 0.35f);
        prevOutPin = { bRect.getRight(), bRect.getY() + 42.0f };
    }
    const juce::Point<float> finalInPin(groupOut.getX(), groupOut.getCentreY());
    MiMOLookAndFeel::drawInkCable(g, prevOutPin, finalInPin, emptyFreehand, 699, 0, false, MiMOLookAndFeel::crayonSage, false, false, { 1.0f, 0.0f }, { -1.0f, 0.0f }, false, 0.35f);

    // Pin Jack su INGRESSO NODO e USCITA NODO
    MiMOLookAndFeel::drawPinJack(g, { groupIn.getRight(), groupIn.getCentreY() }, 6.5f,
                                 MiMOLookAndFeel::PinShapeType::AudioCircle, MiMOLookAndFeel::crayonOchre, false, false, false, false);
    MiMOLookAndFeel::drawPinJack(g, finalInPin, 6.5f,
                                 MiMOLookAndFeel::PinShapeType::AudioCircle, MiMOLookAndFeel::crayonSage, false, false, false, false);

    // Disegna i blocchi Faust interni come veri Nodi con Badge Ruolo, Pin IN/OUT/CV e Spiegazione Didattica
    for (size_t bi = 0; bi < node.innerBlocks.size(); ++bi)
    {
        const auto& b = node.innerBlocks[bi];
        const float bw = std::max(225.0f, static_cast<float>(b.params.size()) * 95.0f + 36.0f);
        const juce::Rectangle<float> bRect(modal.getX() + b.pos.x, modal.getY() + b.pos.y, bw, 208.0f);
        const juce::Colour blkCol = (b.colour != juce::Colours::transparentBlack) ? b.colour : node.crayonColour;

        g.setColour(MiMOLookAndFeel::paperCard);
        g.fillRoundedRectangle(bRect.reduced(1.0f), 8.0f);
        MiMOLookAndFeel::drawSketchBox(g, bRect, b.id.hashCode(), blkCol, 0.48f, juce::Colours::transparentBlack, 2.0f, false, MiMOLookAndFeel::paperCard);

        // Determina il Badge Funzionale del nodo interno
        juce::String roleBadge = "STADIO DSP";
        if (b.label.containsIgnoreCase("Stadio Uscita") || b.label.containsIgnoreCase("Preamp") || b.label.containsIgnoreCase("VCA") || b.label.containsIgnoreCase("Mix"))
            roleBadge = "VOLUME / MIX";
        else if (b.label.containsIgnoreCase("Filtro") || b.label.containsIgnoreCase("SVF") || b.label.containsIgnoreCase("Risonatore"))
            roleBadge = "FILTRO TONALE";
        else if (b.label.containsIgnoreCase("Oscillatore") || b.label.containsIgnoreCase("Sintesi") || b.label.containsIgnoreCase("Motore") || b.label.containsIgnoreCase("Generatore") || b.label.containsIgnoreCase("Cassa") || b.label.containsIgnoreCase("Rullante") || b.label.containsIgnoreCase("Piatti") || b.label.containsIgnoreCase("Tom"))
            roleBadge = "GENERATORE SUONO";
        else if (b.label.containsIgnoreCase("Saturatore") || b.label.containsIgnoreCase("Wavefolder") || b.label.containsIgnoreCase("Bitcrusher") || b.label.containsIgnoreCase("Dist"))
            roleBadge = "SATURAZIONE";
        else if (b.label.containsIgnoreCase("Delay") || b.label.containsIgnoreCase("Riverbero") || b.label.containsIgnoreCase("Chorus") || b.label.containsIgnoreCase("Spazio"))
            roleBadge = "SPAZIO / DELAY";
        else if (b.label.containsIgnoreCase("Inviluppo") || b.label.containsIgnoreCase("LFO") || b.label.containsIgnoreCase("Mod"))
            roleBadge = "INVILUPPO / MOD";

        juce::Rectangle<float> badgeRect(bRect.getX() + 10.0f, bRect.getY() + 7.0f, 92.0f, 15.0f);
        g.setColour(blkCol.withAlpha(0.85f));
        g.fillRoundedRectangle(badgeRect, 3.5f);
        g.setColour(MiMOLookAndFeel::polaroidWhite);
        g.setFont(juce::Font(8.0f, juce::Font::bold));
        g.drawText(roleBadge, badgeRect.toNearestInt(), juce::Justification::centred);

        // Titolo nodo interno + Tasto [X] rimozione blocco
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(13.0f, juce::Font::bold));
        g.drawText(b.label, static_cast<int>(badgeRect.getRight() + 6.0f), static_cast<int>(bRect.getY() + 6), static_cast<int>(bw - 134.0f), 18, juce::Justification::centredLeft);

        // Box spiegazione didattica del nodo ("Cosa fa questo blocco")
        juce::Rectangle<float> descBox(bRect.getX() + 26.0f, bRect.getY() + 26.0f, bw - 52.0f, 22.0f);
        g.setColour(MiMOLookAndFeel::paperBg.withAlpha(0.80f));
        g.fillRoundedRectangle(descBox, 3.0f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(9.5f, juce::Font::italic));
        g.drawText(b.faustCode, descBox.reduced(6.0f, 1.0f).toNearestInt(), juce::Justification::centredLeft);

        // Etichette IN / OUT e Pin Jack laterali del nodo
        g.setFont(juce::Font(8.0f, juce::Font::bold));
        g.setColour(MiMOLookAndFeel::inkMuted);
        g.drawText("IN", static_cast<int>(bRect.getX() + 7), static_cast<int>(bRect.getY() + 35), 18, 14, juce::Justification::centredLeft);
        g.drawText("OUT", static_cast<int>(bRect.getRight() - 25), static_cast<int>(bRect.getY() + 35), 20, 14, juce::Justification::centredRight);

        MiMOLookAndFeel::drawPinJack(g, { bRect.getX(), bRect.getY() + 42.0f }, 6.0f,
                                     MiMOLookAndFeel::PinShapeType::AudioCircle, blkCol, false, false, false, false);
        MiMOLookAndFeel::drawPinJack(g, { bRect.getRight(), bRect.getY() + 42.0f }, 6.0f,
                                     MiMOLookAndFeel::PinShapeType::AudioCircle, blkCol, false, false, false, false);

        if (node.innerBlocks.size() > 1)
        {
            juce::Rectangle<float> delBlk(bRect.getRight() - 24.0f, bRect.getY() + 6.0f, 18.0f, 18.0f);
            MiMOLookAndFeel::drawSketchBox(g, delBlk, b.id.hashCode() + 9, MiMOLookAndFeel::crayonCherry, 0.45f);
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(10.0f, juce::Font::bold));
            g.drawText("X", delBlk.toNearestInt(), juce::Justification::centred);
        }

        // Manopole dei parametri interni + Pin triangolari CV sul fondo
        const float slotW = (bw - 20.0f) / static_cast<float>(std::max(1, static_cast<int>(b.params.size())));
        for (size_t pi = 0; pi < b.params.size(); ++pi)
        {
            const auto& p = b.params[pi];
            const juce::Rectangle<float> kb(bRect.getX() + 10.0f + static_cast<float>(pi) * slotW,
                                            bRect.getY() + 54.0f, slotW, 88.0f);

            MiMOLookAndFeel::drawCrayonKnob(
                g, kb, p.getNormalized(), blkCol,
                p.label, p.getFormattedValue(),
                (node.id + b.id + p.key).hashCode()
            );

            // Pulsante per esporre/nascondere il knob sul canvas padre
            const juce::Rectangle<float> expToggle(kb.getX() + 6.0f, kb.getBottom() + 2.0f, kb.getWidth() - 12.0f, 20.0f);
            MiMOLookAndFeel::drawSketchBox(g, expToggle, 700 + static_cast<int>(pi),
                                           p.isExposed ? MiMOLookAndFeel::crayonSage : MiMOLookAndFeel::paperBg,
                                           p.isExposed ? 0.70f : 0.40f, juce::Colours::transparentBlack, 1.2f);
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(9.5f, p.isExposed ? juce::Font::bold : juce::Font::plain));
            g.drawText(p.isExposed ? "[*] Nel Canvas" : "[ ] Solo Qui", expToggle.toNearestInt(), juce::Justification::centred);

            // Pin CV triangolare sul bordo inferiore in corrispondenza del parametro
            MiMOLookAndFeel::drawPinJack(g, { kb.getCentreX(), bRect.getBottom() }, 5.5f,
                                         MiMOLookAndFeel::PinShapeType::ModulationTri,
                                         p.isExposed ? MiMOLookAndFeel::crayonOchre : MiMOLookAndFeel::inkMuted,
                                         false, false, false, false);
        }

        // Striscia segnale sul fondo del nodo interno
        juce::Rectangle<float> sigBar(bRect.getX() + 14.0f, bRect.getBottom() - 10.0f, bw - 28.0f, 4.0f);
        g.setColour(juce::Colour(0xFF1E222A));
        g.fillRoundedRectangle(sigBar, 2.0f);
        g.setColour(juce::Colour(0xFF4ADE80));
        g.fillRoundedRectangle(sigBar.withWidth(sigBar.getWidth() * juce::jlimit(0.18f, 1.0f, std::max(0.22f, node.peakLevel))), 2.0f);
    }
}

void CanvasRenderer::paintMarqueeSelection(juce::Graphics& g, MainComponent& comp)
{
    if (comp.dragMode == MainComponent::DragMode::LassoSelection)
    {
        const auto lasso = comp.getLassoWorldRect();
        g.setColour(MiMOLookAndFeel::crayonCyan.withAlpha(0.18f));
        g.fillRect(lasso);

        g.setColour(MiMOLookAndFeel::crayonCyan.withAlpha(0.85f));
        const float dashPattern[2] = { 6.0f, 4.0f };
        g.drawDashedLine(juce::Line<float>(lasso.getTopLeft(), lasso.getTopRight()), dashPattern, 2, 1.6f);
        g.drawDashedLine(juce::Line<float>(lasso.getTopRight(), lasso.getBottomRight()), dashPattern, 2, 1.6f);
        g.drawDashedLine(juce::Line<float>(lasso.getBottomRight(), lasso.getBottomLeft()), dashPattern, 2, 1.6f);
        g.drawDashedLine(juce::Line<float>(lasso.getBottomLeft(), lasso.getTopLeft()), dashPattern, 2, 1.6f);
    }
}

bool CanvasRenderer::handleNestedModalMouseDown(MainComponent& comp, const juce::Point<float>& pt)
{
    if (comp.expandedNodeId.isEmpty())
        return false;

    const auto modal = comp.getLocalBounds().toFloat().reduced(36.0f, 30.0f);
    const juce::Rectangle<float> saveBtn(modal.getRight() - 620.0f, modal.getY() + 14.0f, 126.0f, 34.0f);
    const juce::Rectangle<float> copyBtn(modal.getRight() - 486.0f, modal.getY() + 14.0f, 134.0f, 34.0f);
    const juce::Rectangle<float> resetBtn(modal.getRight() - 344.0f, modal.getY() + 14.0f, 152.0f, 34.0f);
    const juce::Rectangle<float> closeBtn(modal.getRight() - 184.0f, modal.getY() + 14.0f, 166.0f, 34.0f);

    if (closeBtn.contains(pt) || !modal.contains(pt))
    {
        comp.expandedNodeId.clear();
        comp.repaint();
        return true;
    }

    for (auto& n : comp.nodes)
    {
        if (n.id != comp.expandedNodeId)
            continue;

        auto syncExposedParamsToDirect = [&comp](CanvasNode& node) {
            if (node.type == NodeType::InstrumentNode)
            {
                std::vector<KnobParam> exposed;
                for (const auto& blk : node.innerBlocks)
                    for (const auto& prm : blk.params)
                        if (prm.isExposed)
                            exposed.push_back(prm);
                if (!exposed.empty())
                    node.directParams = exposed;
            }
            // V4.8.4: Sincronizza catena Micro-DSP reale verso AudioEngine
            std::vector<std::tuple<int, float, float>> dspBlocks;
            for (const auto& blk : node.innerBlocks)
            {
                int kind = 0;
                const auto lid = (blk.id + " " + blk.label).toLowerCase();
                if (lid.contains("osc")) kind = 1;
                else if (lid.contains("noise")) kind = 2;
                else if (lid.contains("svf") || lid.contains("filtro")) kind = 3;
                else if (lid.contains("env") || lid.contains("vca") || lid.contains("uscita")) kind = 4;
                else if (lid.contains("sat") || lid.contains("tanh") || lid.contains("clip")) kind = 5;
                else if (lid.contains("dly") || lid.contains("delay") || lid.contains("comb")) kind = 6;
                else if (lid.contains("lfo")) kind = 7;
                if (kind > 0)
                {
                    const float p0 = !blk.params.empty() ? blk.params[0].value : 0.5f;
                    const float p1 = blk.params.size() > 1 ? blk.params[1].value : 0.5f;
                    dspBlocks.emplace_back(kind, p0, p1);
                }
            }
            comp.audioEngine.syncSubGraphDsp(node.id, dspBlocks);
        };

        // Fase 9.3: Salva Preset
        if (saveBtn.contains(pt))
        {
            comp.pushUndoSnapshot();
            n.originalBlocks = n.innerBlocks;
            syncExposedParamsToDirect(n);
            for (auto& cat : comp.effectCatalog)
                if (n.id.startsWithIgnoreCase(cat.id)) cat.templateBlocks = n.innerBlocks;
            for (auto& cat : comp.instrumentCatalog)
                if (n.id.startsWithIgnoreCase(cat.id)) cat.templateBlocks = n.innerBlocks;
            comp.repaint();
            return true;
        }

        // Fase 9.3: Salva Copia Custom nella Sidebar
        if (copyBtn.contains(pt))
        {
            comp.pushUndoSnapshot();
            if (!n.label.contains("(Custom)"))
                n.label += " (Custom)";
            n.originalBlocks = n.innerBlocks;
            syncExposedParamsToDirect(n);

            CatalogItem customItem;
            customItem.id = (n.type == NodeType::NestedEffect ? "fx-custom-" : "ins-custom-") + juce::String(comp.fxCounter++);
            customItem.category = "Preset Utente";
            customItem.name = n.label;
            customItem.engine = "Faust Custom";
            customItem.hint = "Architettura interna personalizzata (" + juce::String(n.innerBlocks.size()) + " blocchi)";
            customItem.colour = n.crayonColour;
            customItem.isEffect = (n.type == NodeType::NestedEffect);
            customItem.templateBlocks = n.innerBlocks;

            if (customItem.isEffect)
                comp.effectCatalog.push_back(customItem);
            else
                comp.instrumentCatalog.push_back(customItem);

            comp.repaint();
            return true;
        }

        // Fase 9.3: Ripristina Originale di Fabbrica
        if (resetBtn.contains(pt))
        {
            if (!n.originalBlocks.empty())
            {
                comp.pushUndoSnapshot();
                n.innerBlocks = n.originalBlocks;
                syncExposedParamsToDirect(n);
                comp.repaint();
            }
            return true;
        }

        // Fase 9.2: Click sulla Libreria Micro-DSP a destra per aggiungere un nuovo blocco nel Sub-Canvas
        const float palW = 248.0f;
        const juce::Rectangle<float> palBox(modal.getRight() - palW - 16.0f, modal.getY() + 62.0f, palW, modal.getHeight() - 78.0f);
        if (palBox.contains(pt))
        {
            const auto paletteBlocks = PresetCatalog::getMicroDspPaletteBlocks();
            float py = palBox.getY() + 44.0f;
            for (size_t i = 0; i < paletteBlocks.size(); ++i)
            {
                juce::Rectangle<float> card(palBox.getX() + 8.0f, py, palW - 16.0f, 38.0f);
                if (card.contains(pt))
                {
                    comp.pushUndoSnapshot();
                    InnerFaustBlock newBlk = paletteBlocks[i];
                    newBlk.id = "b" + juce::String(static_cast<int>(n.innerBlocks.size()) + 1) + "_" + juce::String(comp.fxCounter++);
                    const float offsetIdx = static_cast<float>(n.innerBlocks.size() % 3);
                    newBlk.pos = { 240.0f + offsetIdx * 235.0f, 120.0f + static_cast<float>(n.innerBlocks.size() / 3) * 195.0f };
                    n.innerBlocks.push_back(newBlk);
                    syncExposedParamsToDirect(n);
                    comp.repaint();
                    return true;
                }
                py += 44.0f;
            }
            return true;
        }

        for (size_t bi = 0; bi < n.innerBlocks.size(); ++bi)
        {
            auto& b = n.innerBlocks[bi];
            const float bw = std::max(225.0f, static_cast<float>(b.params.size()) * 95.0f + 36.0f);
            const juce::Rectangle<float> bRect(modal.getX() + b.pos.x, modal.getY() + b.pos.y, bw, 208.0f);

            // Tasto [X] elimina micro-blocco
            if (n.innerBlocks.size() > 1)
            {
                juce::Rectangle<float> delBlk(bRect.getRight() - 24.0f, bRect.getY() + 6.0f, 18.0f, 18.0f);
                if (delBlk.contains(pt))
                {
                    comp.pushUndoSnapshot();
                    n.innerBlocks.erase(n.innerBlocks.begin() + static_cast<std::ptrdiff_t>(bi));
                    syncExposedParamsToDirect(n);
                    comp.repaint();
                    return true;
                }
            }

            const float slotW = (bw - 20.0f) / static_cast<float>(std::max(1, static_cast<int>(b.params.size())));

            for (size_t pi = 0; pi < b.params.size(); ++pi)
            {
                auto& p = b.params[pi];
                juce::Rectangle<float> kb(bRect.getX() + 10.0f + static_cast<float>(pi) * slotW,
                                          bRect.getY() + 54.0f, slotW, 88.0f);
                juce::Rectangle<float> expToggle(kb.getX() + 6.0f, kb.getBottom() + 2.0f, kb.getWidth() - 12.0f, 20.0f);

                if (expToggle.contains(pt))
                {
                    p.isExposed = !p.isExposed;
                    syncExposedParamsToDirect(n);
                    comp.repaint();
                    return true;
                }
                if (kb.contains(pt))
                {
                    comp.dragMode = MainComponent::DragMode::TurnInnerKnob;
                    comp.draggedNodeId = n.id;
                    comp.draggedBlockId = b.id;
                    comp.draggedParamKey = p.key;
                    comp.dragStartMouse = pt;
                    comp.dragStartKnobNorm = p.getNormalized();
                    return true;
                }
            }

            if (bRect.contains(pt))
            {
                comp.dragMode = MainComponent::DragMode::MoveInnerBlock;
                comp.draggedNodeId = n.id;
                comp.draggedBlockId = b.id;
                comp.dragStartMouse = pt;
                comp.dragStartOffset = b.pos;
                return true;
            }
        }
    }
    return true;
}

} // namespace mimo
