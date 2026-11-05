#include "CanvasInteraction.h"
#include "CanvasContextMenu.h"
#include "MainComponent.h"
#include "MiMOLookAndFeel.h"
#include "CanvasRenderer.h"
#include "MiMOEyeDrawer.h"
#include "../Audio/Modules/Utilities/AdvancedSequencerUnits.h"
#include <algorithm>

namespace mimo
{

void CanvasInteraction::handleMouseMove(MainComponent& comp, const juce::MouseEvent& e)
{
    const auto worldPt = comp.screenToWorld(e.position);

    // 1. Hover sui pin di connessione (per snap magnetico, glow e cursore)
    comp.hasHoveredPin = false;
    const auto allPins = comp.collectAllPins();
    for (const auto& pin : allPins)
    {
        const float snapDist = (pin.shapeType == MiMOLookAndFeel::PinShapeType::TriggerDiamond) ? 14.0f : 12.0f;
        if (worldPt.getDistanceFrom(pin.worldPos) <= snapDist)
        {
            comp.hoveredPinNodeId = pin.nodeId;
            comp.hoveredPinId = pin.pinId;
            comp.hoveredPinPos = pin.worldPos;
            comp.hasHoveredPin = true;
            comp.setMouseCursor(juce::MouseCursor::PointingHandCursor);
            comp.repaint();
            return;
        }
    }

    // 2. Hover sulle manopole pastello
    for (const auto& kh : comp.collectCanvasKnobs())
        if (kh.worldBounds.contains(worldPt))
        {
            comp.setMouseCursor(juce::MouseCursor::UpDownResizeCursor);
            return;
        }

    // 3. Hover su un cavo audio o di modulazione
    if (comp.findAudioCableNear(worldPt, 18.0f).isNotEmpty())
    {
        comp.setMouseCursor(juce::MouseCursor::PointingHandCursor);
        return;
    }

    // 4. Hover su una card di nodo
    for (const auto& n : comp.nodes)
    {
        const auto box = juce::Rectangle<float>(n.pos.x, n.pos.y, n.size.x, n.size.y);
        if (box.contains(worldPt))
        {
            comp.setMouseCursor(juce::MouseCursor::NormalCursor);
            return;
        }
    }

    // 5. Spazio vuoto del Canvas: cursore a manina di navigazione (Task 1.6)
    comp.setMouseCursor(juce::MouseCursor::DraggingHandCursor);
}

void CanvasInteraction::handleMouseDown(MainComponent& comp, const juce::MouseEvent& e)
{
    const auto pt = e.position;
    const auto worldPt = comp.screenToWorld(pt);
    comp.panVelocity = { 0.0f, 0.0f };

    // Tasto centrale del mouse (Middle Button) o Barra Spaziatrice -> Pan immediato ovunque!
    if (e.mods.isMiddleButtonDown() || juce::KeyPress::isKeyCurrentlyDown(juce::KeyPress::spaceKey))
    {
        comp.selectedNodeId.clear();
        comp.syncAudioRoutes();
        comp.dragMode = MainComponent::DragMode::PanCanvas;
        comp.dragStartMouse = pt;
        comp.dragStartOffset = comp.canvasOffset;
        comp.repaint();
        return;
    }

    // 1. Gestione click sulle tendine aperte di selezione Webcam / Microfono nel Canvas
    if (comp.camDropdownOpen || comp.micDropdownOpen)
    {
        for (const auto& n : comp.nodes)
        {
            if (n.type != NodeType::HardwareModule)
                continue;

            const bool isMicNode = (n.isIntegratedMic || n.id == "hw-mic");
            const bool isCamNode = (n.isIntegratedCamera || n.id == "hw-webcam" || n.id == "hw-eye");
            if (isMicNode && !comp.micDropdownOpen) continue;
            if (isCamNode && !comp.camDropdownOpen) continue;
            if (!isMicNode && !isCamNode) continue;

            const juce::Rectangle<float> box(n.pos.x, n.pos.y, n.size.x, n.size.y);
            const auto devRow = MainComponent::getIntegratedDeviceRowBounds(box);
            const auto options = isMicNode ? comp.getMicDropdownOptions() : comp.getCameraDropdownOptions();
            const float itemH = 22.0f;
            const float menuH = static_cast<float>(options.size()) * itemH + 6.0f;
            const juce::Rectangle<float> menuBox(devRow.getX(), devRow.getBottom() + 2.0f, devRow.getWidth(), menuH);

            if (menuBox.contains(worldPt))
            {
                const int clickedIdx = juce::jlimit(0, options.size() - 1,
                    static_cast<int>((worldPt.y - (menuBox.getY() + 3.0f)) / itemH));

                if (isMicNode)
                {
                    comp.micDeviceIndex.store(clickedIdx);
                    {
                        const juce::ScopedLock sl(comp.micInfoLock);
                        if (clickedIdx < comp.micDeviceList.size())
                            comp.micDeviceName = comp.micDeviceList[clickedIdx];
                    }
                    if (comp.micWorker != nullptr && comp.isMicRecording)
                        comp.micWorker->requestReopen();
                    comp.micDropdownOpen = false;
                }
                else
                {
                    const auto items = comp.getVideoSourceItems();
                    if (clickedIdx >= 0 && clickedIdx < static_cast<int>(items.size()))
                    {
                        const auto& it = items[static_cast<size_t>(clickedIdx)];
                        comp.selectVideoSource(it.isSmartphone, it.pcDeviceIdx, it.label);
                        if (it.isSmartphone)
                        {
                            comp.eyeDrawerOpen = true;
                            comp.eyeDrawerTab = 1;
                        }
                    }
                    comp.camDropdownOpen = false;
                }
                comp.repaint();
                return;
            }
        }

        bool clickedOnDevRow = false;
        for (const auto& n : comp.nodes)
        {
            if (n.type == NodeType::HardwareModule && (n.isIntegratedMic || n.isIntegratedCamera || n.id == "hw-mic" || n.id == "hw-webcam" || n.id == "hw-eye"))
            {
                const juce::Rectangle<float> box(n.pos.x, n.pos.y, n.size.x, n.size.y);
                if (MainComponent::getIntegratedDeviceRowBounds(box).contains(worldPt))
                    clickedOnDevRow = true;
            }
        }
        if (!clickedOnDevRow)
        {
            comp.camDropdownOpen = false;
            comp.micDropdownOpen = false;
            comp.repaint();
        }
    }

    // 2. Click sul pulsante [QR], [VID], [X] di rimozione, tendina dispositivo o sugli slider dei moduli nel Canvas
    for (auto& n : comp.nodes)
    {
        if (n.type == NodeType::HardwareModule)
        {
            const juce::Rectangle<float> box(n.pos.x, n.pos.y, n.size.x, n.size.y);

            if (n.isIntegratedCamera || n.id == "hw-webcam" || n.id == "hw-eye")
            {
                const auto cfgBtn = MiMOEyeDrawer::getEyeCardConfigButtonBounds(box);
                if (cfgBtn.contains(worldPt))
                {
                    comp.eyeDrawerOpen = true;
                    comp.eyeDrawerTab = 0;
                    comp.repaint();
                    return;
                }

                const auto vidBtn = MiMOEyeDrawer::getEyeCardViewToggleButtonBounds(box);
                if (vidBtn.contains(worldPt))
                {
                    comp.eyeShowVideo = !comp.eyeShowVideo;
                    comp.repaint();
                    return;
                }
            }

            if (n.isIntegratedMic || n.isIntegratedCamera || n.id == "hw-mic" || n.id == "hw-webcam" || n.id == "hw-eye")
            {
                const auto devRow = MainComponent::getIntegratedDeviceRowBounds(box);
                if (devRow.contains(worldPt))
                {
                    if (n.isIntegratedMic || n.id == "hw-mic")
                    {
                        comp.micDropdownOpen = !comp.micDropdownOpen;
                        comp.camDropdownOpen = false;
                    }
                    else
                    {
                        comp.camDropdownOpen = !comp.camDropdownOpen;
                        comp.micDropdownOpen = false;
                    }
                    comp.repaint();
                    return;
                }
            }

            if (n.isIntegratedMic || n.id == "hw-mic")
            {
                // Task 4.1: Drag soglia direttamente su VU Meter
                juce::Rectangle<float> vuBox(box.getX() + 12.0f, box.getY() + 46.0f, box.getWidth() - 24.0f, 22.0f);
                if (vuBox.expanded(0.0f, 4.0f).contains(worldPt))
                {
                    comp.dragMode = MainComponent::DragMode::DragCanvasMicSensitivity;
                    const float th = juce::jlimit(0.05f, 0.95f, (worldPt.x - (vuBox.getX() + 2.0f)) / (vuBox.getWidth() - 4.0f));
                    comp.setMicThresholdDirect(th);
                    comp.repaint();
                    return;
                }

                // Task 4.2: Toggle Modalità Clock / Colpo
                juce::Rectangle<float> modeBtn(box.getX() + 12.0f, box.getY() + 72.0f, 108.0f, 20.0f);
                if (modeBtn.contains(worldPt))
                {
                    comp.micContinuousRetrigger.store(!comp.micContinuousRetrigger.load());
                    comp.repaint();
                    return;
                }

                // Tasto Test Mic
                juce::Rectangle<float> trigRow(box.getX() + 12.0f, box.getY() + 96.0f, box.getWidth() - 24.0f, 24.0f);
                juce::Rectangle<float> testBtn(trigRow.getRight() - 50.0f, trigRow.getY() + 2.0f, 44.0f, 20.0f);
                if (testBtn.contains(worldPt))
                {
                    comp.lastTriggerSourceCode.store(2);
                    comp.triggerPulseAlpha.store(1.0f);
                    comp.realMicTriggered.store(true);
                    comp.audioEngine.triggerFromSource("hw-mic", 0, 0.85f);
                    comp.synthHitVelocity.store(0.85f);
                    comp.synthTriggerPending.store(true);
                    comp.repaint();
                    return;
                }
            }
            else if (n.id == "hw-drum")
            {
                // Fase 12.2.1: Selettore Pad Piezo [1]..[N] e [+]
                juce::Rectangle<float> selRow(box.getX() + 12.0f, box.getY() + 46.0f, box.getWidth() - 24.0f, 20.0f);
                const float padBtnW = 20.0f;
                float bx = selRow.getX() + 72.0f;
                for (int p = 0; p < comp.activePiezoCount; ++p)
                {
                    juce::Rectangle<float> pBtn(bx, selRow.getY() + 1.0f, padBtnW, selRow.getHeight() - 2.0f);
                    if (pBtn.contains(worldPt))
                    {
                        if (comp.activePiezoCount > 1)
                        {
                            comp.pushUndoSnapshot();
                            comp.activePiezoCount--;
                            if (p < static_cast<int>(n.outputGroups.size()))
                                n.outputGroups.erase(n.outputGroups.begin() + p);
                            n.size.y = CanvasGeometry::getNodeCalculatedHeight(n);
                            comp.syncAudioRoutes();
                            comp.repaint();
                            return;
                        }
                    }
                    bx += padBtnW + 4.0f;
                }

                if (comp.activePiezoCount < 5)
                {
                    juce::Rectangle<float> addBtn(bx, selRow.getY() + 1.0f, padBtnW, selRow.getHeight() - 2.0f);
                    if (addBtn.contains(worldPt))
                    {
                        comp.pushUndoSnapshot();
                        comp.activePiezoCount++;
                        NodeOutputGroup newGrp;
                        newGrp.id = "piezo_pad_" + juce::String(comp.activePiezoCount);
                        newGrp.name = "Pad " + juce::String(comp.activePiezoCount);
                        newGrp.isExpanded = false;
                        newGrp.items = {
                            { "mod:piezo_vel_" + juce::String(comp.activePiezoCount), "Velocità Dinamica", MiMOLookAndFeel::crayonCherry, false, "(verso manopola)" },
                            { "audio:piezo_raw_" + juce::String(comp.activePiezoCount), "Audio RAW", MiMOLookAndFeel::crayonSage, false, "(audio puro piezo)" }
                        };
                        n.outputGroups.push_back(newGrp);
                        n.size.y = CanvasGeometry::getNodeCalculatedHeight(n);
                        comp.syncAudioRoutes();
                        comp.repaint();
                        return;
                    }
                }

                float py = box.getY() + 72.0f;
                for (int i = 0; i < comp.activePiezoCount; ++i)
                {
                    juce::Rectangle<float> padRow(box.getX() + 12.0f, py, box.getWidth() - 24.0f, 26.0f);
                    juce::Rectangle<float> testBtn(padRow.getRight() - 50.0f, padRow.getY() + 3.0f, 44.0f, 20.0f);
                    if (testBtn.contains(worldPt))
                    {
                        comp.triggerPiezoPad(i, 0.88f);
                        return;
                    }
                    if (padRow.contains(worldPt))
                    {
                        comp.piezoPadExpanded[i] = !comp.piezoPadExpanded[i];
                        if (i < static_cast<int>(n.outputGroups.size()))
                            n.outputGroups[static_cast<size_t>(i)].isExpanded = comp.piezoPadExpanded[i];
                        n.size.y = CanvasGeometry::getNodeCalculatedHeight(n);
                        comp.repaint();
                        return;
                    }
                    py += 28.0f;
                    if (comp.piezoPadExpanded[i])
                        py += 50.0f;
                }
            }
            else if (n.id.startsWith("hw-midi-keyboard"))
            {
                const float kbdX = box.getX() + 14.0f;
                const float kbdY = box.getY() + 74.0f;
                const float kbdW = box.getWidth() - 28.0f;
                const float kbdH = 50.0f;
                if (juce::Rectangle<float>(kbdX, kbdY, kbdW, kbdH).contains(worldPt))
                {
                    comp.audioEngine.triggerFromSource(n.id, 0, 0.85f);
                    comp.triggerPulseAlpha.store(1.0f);
                    comp.lastTriggerSourceCode.store(4);
                    comp.repaint();
                    return;
                }
            }
            else if (n.id.startsWith("hw-midi-controller"))
            {
                float fy = box.getY() + 48.0f;
                for (int i = 0; i < 4; ++i)
                {
                    juce::Rectangle<float> fRow(box.getX() + 12.0f, fy, box.getWidth() - 24.0f, 22.0f);
                    if (fRow.contains(worldPt))
                    {
                        const float val = juce::jlimit(0.0f, 1.0f, (worldPt.x - (fRow.getX() + 2.0f)) / (fRow.getWidth() - 4.0f));
                        if (i < static_cast<int>(n.directParams.size()))
                            n.directParams[static_cast<size_t>(i)].setFromNormalized(val);
                        comp.audioEngine.setModulation(n.id, "cc" + juce::String(i + 1), val);
                        comp.repaint();
                        return;
                    }
                    fy += 26.0f;
                }
            }
            else if (n.id.startsWith("util-circle-sequencer"))
            {
                const juce::Point<float> center(box.getCentreX() - 16.0f, box.getY() + 160.0f);
                static const float radii[] = { 90.0f, 68.0f, 48.0f, 28.0f };
                for (const auto& gn : comp.audioEngine.getGraphNodesSnapshot())
                {
                    if (gn->id == n.id)
                    {
                        if (auto* cs = dynamic_cast<dsp::CircleSequencerNode*>(gn->processor.get()))
                        {
                            for (int r = 0; r < 4; ++r)
                            {
                                const float rad = radii[r];
                                const int numSteps = cs->getRingSteps(r);
                                for (int s = 0; s < numSteps; ++s)
                                {
                                    const float a = (static_cast<float>(s) / static_cast<float>(numSteps)) * juce::MathConstants<float>::twoPi - juce::MathConstants<float>::halfPi;
                                    const float dotX = center.x + std::cos(a) * rad;
                                    const float dotY = center.y + std::sin(a) * rad;
                                    if (std::hypot(worldPt.x - dotX, worldPt.y - dotY) <= 8.0f)
                                    {
                                        cs->toggleStep(r, s);
                                        comp.repaint();
                                        return;
                                    }
                                }
                            }
                        }
                        break;
                    }
                }
            }
            else if (n.id.startsWith("util-drum-grid-sequencer"))
            {
                const float startX = box.getX() + 52.0f;
                const float startY = box.getY() + 48.0f;
                const float cellW = (box.getWidth() - 95.0f) / 16.0f;
                const float cellH = 24.0f;
                for (int t = 0; t < 4; ++t)
                {
                    const float cy = startY + static_cast<float>(t) * (cellH + 5.0f);
                    for (int s = 0; s < 16; ++s)
                    {
                        const float cx = startX + static_cast<float>(s) * cellW;
                        juce::Rectangle<float> pad(cx + 1.0f, cy, cellW - 2.0f, cellH);
                        if (pad.contains(worldPt))
                        {
                            for (const auto& gn : comp.audioEngine.getGraphNodesSnapshot())
                            {
                                if (gn->id == n.id)
                                {
                                    if (auto* ds = dynamic_cast<dsp::DrumGridSequencerNode*>(gn->processor.get()))
                                    {
                                        ds->toggleStep(t, s);
                                        comp.repaint();
                                        return;
                                    }
                                    break;
                                }
                            }
                        }
                    }
                }
            }
            else if (n.id.startsWith("util-piano-roll"))
            {
                const float startX = box.getX() + 34.0f;
                const float startY = box.getY() + 46.0f;
                const float gridW = box.getWidth() - 65.0f;
                const float cellW = gridW / 16.0f;
                const float cellH = 11.5f;
                for (int r = 0; r < 12; ++r)
                {
                    const int noteIdx = 11 - r;
                    const float ny = startY + static_cast<float>(r) * cellH;
                    for (int s = 0; s < 16; ++s)
                    {
                        const float nx = startX + static_cast<float>(s) * cellW;
                        juce::Rectangle<float> cell(nx + 0.5f, ny + 0.5f, cellW - 1.0f, cellH - 1.0f);
                        if (cell.contains(worldPt))
                        {
                            for (const auto& gn : comp.audioEngine.getGraphNodesSnapshot())
                            {
                                if (gn->id == n.id)
                                {
                                    if (auto* pr = dynamic_cast<dsp::PianoRollNode*>(gn->processor.get()))
                                    {
                                        pr->toggleNote(noteIdx, s);
                                        comp.repaint();
                                        return;
                                    }
                                    break;
                                }
                            }
                        }
                    }
                }
            }
            else if (n.id.startsWithIgnoreCase("track-node"))
            {
                // Fase 7.3: Traccia Canzone / Pattern (Play/Stop, Mute, Rinomina, 8-Step Sequencer)
                const float rowY = box.getY() + 44.0f;
                juce::Rectangle<float> playBtn(box.getX() + 12.0f, rowY, 72.0f, 20.0f);
                if (playBtn.contains(worldPt)) { comp.audioEngine.triggerInstrument(n.id, 1, 1.0f); comp.repaint(); return; }

                juce::Rectangle<float> muteBtn(playBtn.getRight() + 6.0f, rowY, 54.0f, 20.0f);
                if (muteBtn.contains(worldPt)) { n.isBypassed = !n.isBypassed; comp.syncAudioRoutes(); comp.repaint(); return; }

                juce::Rectangle<float> renBtn(muteBtn.getRight() + 6.0f, rowY, box.getRight() - 12.0f - (muteBtn.getRight() + 6.0f), 20.0f);
                if (renBtn.contains(worldPt))
                {
                    static int renameCycle = 1;
                    static const char* trackPresetNames[] = { "Traccia Melodia", "Traccia Bassline", "Traccia Ritmica", "Traccia Accordi", "Traccia Lead", "Traccia Arpeggio" };
                    n.label = juce::String(trackPresetNames[renameCycle % 6]) + " " + juce::String((renameCycle / 6) + 1);
                    ++renameCycle;
                    comp.repaint();
                    return;
                }

                const float stepsX = box.getX() + 12.0f, stepsY = box.getY() + 70.0f, stepsW = box.getWidth() - 24.0f, stepsH = 44.0f;
                const float barW = (stepsW - 7.0f * 4.0f) / 8.0f;
                for (int s = 0; s < 8; ++s)
                {
                    const float bx = stepsX + static_cast<float>(s) * (barW + 4.0f);
                    juce::Rectangle<float> barBg(bx, stepsY, barW, stepsH);
                    if (barBg.contains(worldPt))
                    {
                        const float normVal = juce::jlimit(0.05f, 1.0f, 1.0f - (worldPt.y - stepsY) / stepsH);
                        comp.audioEngine.setSequencerStepValue(n.id, s, normVal);
                        comp.repaint();
                        return;
                    }
                }
            }

            // Click su ON/OFF e freccette accordion delle uscite
            if (!n.outputGroups.empty())
            {
                float curY = box.getY() + 168.0f;
                for (auto& grp : n.outputGroups)
                {
                    if (!grp.parentGroup.isEmpty()) continue;
                    const bool hasSubgroups = grp.items.empty();
                    const juce::Rectangle<float> hdrBox(box.getX() + 8.0f, curY, box.getWidth() - 16.0f, 24.0f);
                    const juce::Rectangle<float> switchBox(hdrBox.getX() + 5.0f, hdrBox.getCentreY() - 7.0f, 29.0f, 14.0f);
                    if (switchBox.contains(worldPt)) { grp.isEnabled = !grp.isEnabled; comp.updateHardwareDeviceStates(); comp.repaint(); return; }

                    const juce::Rectangle<float> chevBox(switchBox.getRight() + 4.0f, hdrBox.getY(), 13.0f, hdrBox.getHeight());
                    if (chevBox.contains(worldPt) || (hdrBox.contains(worldPt) && !switchBox.contains(worldPt)))
                    { grp.isExpanded = !grp.isExpanded; n.size.y = CanvasGeometry::getNodeCalculatedHeight(n); comp.repaint(); return; }
                    curY += 26.0f;

                    if (hasSubgroups && grp.isExpanded)
                    {
                        for (auto& sub : n.outputGroups)
                        {
                            if (sub.parentGroup != grp.id) continue;
                            const juce::Rectangle<float> subHdrBox(box.getX() + 14.0f, curY, box.getWidth() - 28.0f, 22.0f);
                            const juce::Rectangle<float> subSwitchBox(subHdrBox.getX() + 4.0f, subHdrBox.getCentreY() - 6.0f, 25.0f, 12.0f);
                            if (subSwitchBox.contains(worldPt)) { sub.isEnabled = !sub.isEnabled; comp.updateHardwareDeviceStates(); comp.repaint(); return; }
                            if (subHdrBox.contains(worldPt)) { sub.isExpanded = !sub.isExpanded; n.size.y = CanvasGeometry::getNodeCalculatedHeight(n); comp.repaint(); return; }
                            curY += 23.0f;
                            if (sub.isExpanded)
                            {
                                for (const auto& item : sub.items)
                                {
                                    juce::Rectangle<float> row(box.getX() + 20.0f, curY, box.getWidth() - 36.0f, 22.0f);
                                    if (juce::Rectangle<float>(row.getRight() - 40.0f, row.getY() + 3.0f, 16.0f, 16.0f).contains(worldPt))
                                    {
                                        comp.cables.erase(std::remove_if(comp.cables.begin(), comp.cables.end(),
                                            [&](const CanvasCable& c) { return c.sourceNodeId == n.id && c.sourcePinId == item.pinId; }), comp.cables.end());
                                        comp.syncAudioRoutes(); comp.repaint(); return;
                                    }
                                    curY += 24.0f;
                                }
                            }
                        }
                    }
                    else if (!hasSubgroups && grp.isExpanded)
                    {
                        for (const auto& item : grp.items)
                        {
                            juce::Rectangle<float> row(box.getX() + 14.0f, curY, box.getWidth() - 28.0f, 22.0f);
                            if (juce::Rectangle<float>(row.getRight() - 40.0f, row.getY() + 3.0f, 16.0f, 16.0f).contains(worldPt))
                            {
                                comp.cables.erase(std::remove_if(comp.cables.begin(), comp.cables.end(),
                                    [&](const CanvasCable& c) { return c.sourceNodeId == n.id && c.sourcePinId == item.pinId; }), comp.cables.end());
                                comp.syncAudioRoutes(); comp.repaint(); return;
                            }
                            curY += 24.0f;
                        }
                    }
                }
            }

            // Click sul pulsante [X] di disconnessione sulle righe di modulazione standard
            float my = (n.isIntegratedMic || n.id == "hw-mic") ? (box.getY() + 134.0f) : (box.getY() + 46.0f);
            for (const auto& m : n.modOutputs)
            {
                juce::Rectangle<float> row(box.getX() + 12.0f, my, box.getWidth() - 24.0f, 26.0f);
                if (juce::Rectangle<float>(row.getRight() - 40.0f, row.getY() + 4.0f, 18.0f, 18.0f).contains(worldPt))
                {
                    comp.cables.erase(std::remove_if(comp.cables.begin(), comp.cables.end(),
                        [&](const CanvasCable& c) { return c.sourceNodeId == n.id && (c.sourcePinId == m.key || c.sourcePinId == "mod:" + m.key); }), comp.cables.end());
                    comp.syncAudioRoutes(); comp.repaint(); return;
                }
                my += 32.0f;
            }
        }
    }

    // 3. Click su un Pin per collegare, staccare o selezionare un Cavo
    const auto allPins = comp.collectAllPins();
    for (const auto& pin : allPins)
    {
        const float snapDist = (pin.shapeType == MiMOLookAndFeel::PinShapeType::TriggerDiamond) ? 14.0f : 12.0f;
        if (worldPt.getDistanceFrom(pin.worldPos) <= snapDist)
        {
            if (e.mods.isRightButtonDown())
            {
                comp.cables.erase(std::remove_if(comp.cables.begin(), comp.cables.end(),
                    [&](const CanvasCable& c) {
                        return (c.sourceNodeId == pin.nodeId && c.sourcePinId == pin.pinId) ||
                               (c.targetNodeId == pin.nodeId && c.targetPinId == pin.pinId);
                    }), comp.cables.end());
                comp.syncAudioRoutes(); comp.repaint(); return;
            }

            // Cerca se esiste un cavo connesso a questo pin
            for (auto it = comp.cables.begin(); it != comp.cables.end(); ++it)
            {
                if (it->targetNodeId == pin.nodeId && it->targetPinId == pin.pinId)
                {
                    comp.isUnhookingExistingCable = true;
                    comp.unhookedOriginalCable = *it;
                    comp.unhookDragStartWorld = worldPt;
                    comp.dragMode = MainComponent::DragMode::DrawCable;
                    comp.cableSourceNodeId = it->sourceNodeId;
                    comp.cableSourcePinId = it->sourcePinId;
                    comp.cableSourceIsOutput = true;
                    comp.cableSourceIsMod = it->isModulation;
                    comp.cableSourceIsTrigger = it->isTrigger;
                    comp.cableSourceColour = it->colour;
                    comp.cableStartWorld = comp.getPinWorldPos(it->sourceNodeId, it->sourcePinId);
                    comp.cableCurrentWorld = worldPt;
                    comp.cableFreehandWorld.clear();
                    comp.cables.erase(it);
                    comp.syncAudioRoutes(); comp.repaint(); return;
                }
            }

            // Nuovo cavo in uscita
            comp.isUnhookingExistingCable = false;
            comp.dragMode = MainComponent::DragMode::DrawCable;
            comp.cableSourceNodeId = pin.nodeId;
            comp.cableSourcePinId = pin.pinId;
            comp.cableSourceIsOutput = pin.isOutput;
            comp.cableSourceIsMod = pin.isMod;
            comp.cableSourceIsTrigger = (pin.shapeType == MiMOLookAndFeel::PinShapeType::TriggerDiamond || pin.pinId.startsWith("trigger:") || pin.pinId.startsWith("inst:"));
            comp.cableSourceShape = pin.shapeType;
            comp.cableSourceColour = pin.colour;
            comp.cableStartWorld = pin.worldPos;
            comp.cableCurrentWorld = worldPt;
            comp.cableFreehandWorld.clear();
            comp.cableFreehandWorld.push_back(pin.worldPos);
            comp.repaint();
            return;
        }
    }

    // 4. Click su un cavo (seleziona o elimina)
    const auto nearCableId = comp.findAudioCableNear(worldPt, 16.0f);
    if (nearCableId.isNotEmpty())
    {
        if (e.mods.isRightButtonDown())
        {
            comp.cables.erase(std::remove_if(comp.cables.begin(), comp.cables.end(),
                [&](const CanvasCable& c) { return c.id == nearCableId; }), comp.cables.end());
            if (comp.selectedCableId == nearCableId) comp.selectedCableId.clear();
            comp.syncAudioRoutes(); comp.repaint(); return;
        }
        comp.selectedCableId = nearCableId;
        comp.selectedNodeId.clear();
        comp.repaint();
        return;
    }

    // 5. Click su una Manopola Pastello per ruotarla
    for (const auto& kh : comp.collectCanvasKnobs())
    {
        if (kh.worldBounds.contains(worldPt))
        {
            for (const auto& n : comp.nodes)
            {
                if (n.id != kh.nodeId) continue;
                if (n.type == NodeType::NestedEffect)
                {
                    for (const auto& b : n.innerBlocks)
                    {
                        if (b.id != kh.blockId) continue;
                        for (const auto& p : b.params)
                            if (p.key == kh.paramKey)
                            {
                                comp.dragMode = MainComponent::DragMode::TurnKnob;
                                comp.draggedNodeId = n.id; comp.draggedBlockId = b.id; comp.draggedParamKey = p.key;
                                comp.dragStartMouse = pt; comp.dragStartKnobNorm = p.getNormalized();
                                comp.repaint(); return;
                            }
                    }
                }
                else
                {
                    for (const auto& p : n.directParams)
                        if (p.key == kh.paramKey)
                        {
                            comp.dragMode = MainComponent::DragMode::TurnKnob;
                            comp.draggedNodeId = n.id; comp.draggedBlockId = "direct"; comp.draggedParamKey = p.key;
                            comp.dragStartMouse = pt; comp.dragStartKnobNorm = p.getNormalized();
                            comp.repaint(); return;
                        }
                }
            }
            return;
        }
    }

    // 6. Click su un Nodo per selezionarlo, chiuderlo, testarlo o spostarlo
    for (auto it = comp.nodes.rbegin(); it != comp.nodes.rend(); ++it)
    {
        const auto box = juce::Rectangle<float>(it->pos.x, it->pos.y, it->size.x, it->size.y);
        if (box.contains(worldPt))
        {
            if (e.mods.isRightButtonDown())
            {
                comp.selectSingleNode(it->id);
                CanvasContextMenu::showContextMenu(comp, pt);
                return;
            }

            // Task 12.1.2: Click sul Pallino LED Mute/Bypass in testata (a sinistra del titolo)
            const float ledX = (it->type == NodeType::HardwareModule) ? (box.getX() + 48.0f) : (box.getX() + 8.0f);
            if (juce::Rectangle<float>(ledX, box.getY() + 9.0f, 16.0f, 16.0f).contains(worldPt))
            {
                it->isBypassed = !it->isBypassed;
                comp.syncAudioRoutes();
                comp.pushUndoSnapshot();
                comp.repaint();
                return;
            }

            // Tasto Elimina [X]
            if (juce::Rectangle<float>(box.getRight() - 25.0f, box.getY() + 8.0f, 18.0f, 18.0f).contains(worldPt))
            {
                comp.deleteNode(it->id);
                return;
            }

            // Tasto Bypass [PWR] e Sub-Canvas [TAB] per Effetti
            if (it->type == NodeType::NestedEffect)
            {
                if (juce::Rectangle<float>(box.getRight() - 48.0f, box.getY() + 8.0f, 18.0f, 18.0f).contains(worldPt))
                {
                    it->isBypassed = !it->isBypassed;
                    comp.syncAudioRoutes(); comp.repaint(); return;
                }
                if (juce::Rectangle<float>(box.getRight() - 79.0f, box.getY() + 8.0f, 27.0f, 18.0f).contains(worldPt))
                {
                    comp.expandedNodeId = it->id; comp.repaint(); return;
                }
            }

            // Tasti e Interazioni per InstrumentNode / Utility / Tape Looper / Sequencer
            if (it->type == NodeType::InstrumentNode)
            {
                const bool isLfo = it->id.containsIgnoreCase("lfo") || it->id.containsIgnoreCase("mod_lfo");
                if (isLfo && juce::Rectangle<float>(box.getRight() - 48.0f, box.getY() + 8.0f, 18.0f, 18.0f).contains(worldPt))
                {
                    it->isBypassed = !it->isBypassed;
                    comp.syncAudioRoutes(); comp.repaint(); return;
                }
                if (!isLfo && juce::Rectangle<float>(box.getRight() - 56.0f, box.getY() + 8.0f, 27.0f, 18.0f).contains(worldPt))
                {
                    comp.expandedNodeId = it->id; comp.repaint(); return;
                }

                if (it->id.containsIgnoreCase("looper") || it->id.containsIgnoreCase("tape_loop"))
                {
                    // Fase 8.1: 6 pulsanti trasporto (REC, PLAY, DUB, STOP, REV, 1/2x)
                    const float btnY = box.getY() + 120.0f;
                    const float btnW = (box.getWidth() - 24.0f - 5.0f * 4.0f) / 6.0f;
                    for (int b = 0; b < 6; ++b)
                    {
                        juce::Rectangle<float> br(box.getX() + 12.0f + static_cast<float>(b) * (btnW + 4.0f), btnY, btnW, 20.0f);
                        if (br.contains(worldPt))
                        {
                            comp.audioEngine.triggerInstrument(it->id, b + 1, 1.0f);
                            comp.repaint();
                            return;
                        }
                    }
                }
                else if (it->id.containsIgnoreCase("sequencer"))
                {
                    // Fase 8.2: Step Sequencer (PLAY/STOP + 8 barre step cliccabili)
                    if (juce::Rectangle<float>(box.getX() + 12.0f, box.getY() + 42.0f, 84.0f, 20.0f).contains(worldPt))
                    {
                        comp.audioEngine.triggerInstrument(it->id, 1, 1.0f);
                        comp.repaint();
                        return;
                    }
                    const float stepsX = box.getX() + 12.0f, stepsY = box.getY() + 66.0f, stepsW = box.getWidth() - 24.0f, stepsH = 48.0f;
                    const float barW = (stepsW - 7.0f * 4.0f) / 8.0f;
                    for (int s = 0; s < 8; ++s)
                    {
                        const float bx = stepsX + static_cast<float>(s) * (barW + 4.0f);
                        if (juce::Rectangle<float>(bx, stepsY, barW, stepsH).contains(worldPt))
                        {
                            const float normVal = juce::jlimit(0.05f, 1.0f, 1.0f - (worldPt.y - stepsY) / stepsH);
                            comp.audioEngine.setSequencerStepValue(it->id, s, normVal);
                            comp.repaint();
                            return;
                        }
                    }
                }
                else if (!isLfo)
                {
                    const bool isFullDrumKit = it->id.containsIgnoreCase("drum_analog") || it->id.containsIgnoreCase("drum-analog") ||
                                               (it->id.containsIgnoreCase("drum") && !it->id.containsIgnoreCase("drum_voice_") && !it->id.containsIgnoreCase("drum-voice-"));
                    const float btnX = isFullDrumKit ? (box.getX() + 52.0f) : (box.getX() + 38.0f);
                    const float btnW = isFullDrumKit ? (box.getWidth() - 84.0f) : (box.getWidth() - 70.0f);
                    if (juce::Rectangle<float>(btnX, box.getY() + 36.0f, btnW, 24.0f).contains(worldPt))
                    {
                        comp.selectedNodeId = it->id;
                        comp.lastTriggerSourceCode.store(4);
                        comp.triggerPulseAlpha.store(1.0f);

                        int voiceId = 0;
                        if (it->id.contains("melodic")) voiceId = 4;
                        else if (it->id.contains("pluck")) voiceId = 6;
                        else if (it->id.contains("drum")) voiceId = 0;
                        comp.audioEngine.triggerInstrument(it->id, voiceId, 0.90f);
                        comp.repaint();
                        return;
                    }
                }
            }

            // Selezione e Spostamento Nodo
            if (e.mods.isShiftDown()) comp.toggleNodeSelection(it->id);
            else if (!comp.isNodeSelected(it->id)) comp.selectSingleNode(it->id);

            comp.bringNodeToFront(it->id);
            comp.selectedCableId.clear();
            comp.syncAudioRoutes();

            if (it->type != NodeType::RockPiCentral)
            {
                comp.dragMode = MainComponent::DragMode::MoveNode;
                comp.draggedNodeId = it->id;
                comp.dragStartMouse = worldPt;
                comp.dragStartOffset = it->pos;
                comp.dragStartNodeOffsets.clear();
                for (const auto& n : comp.nodes)
                    if (comp.isNodeSelected(n.id))
                        comp.dragStartNodeOffsets[n.id] = n.pos;
            }
            comp.repaint();
            return;
        }
    }

    // 7. Click su spazio vuoto: Pan libero 360° (con Tasto Destro / Centrale / Spazio) o Selezione Lasso Pastello
    const bool isRightClick = e.mods.isRightButtonDown();
    const bool isPanAction = isRightClick || e.mods.isMiddleButtonDown() || e.mods.isAltDown() || juce::KeyPress::isKeyCurrentlyDown(juce::KeyPress::spaceKey);

    if (isPanAction)
    {
        comp.dragMode = MainComponent::DragMode::PanCanvas;
        comp.dragStartMouse = pt;
        comp.dragStartOffset = comp.canvasOffset;
        comp.panVelocity = { 0.0f, 0.0f };
        if (isRightClick) { comp.rightMouseDownPos = pt; comp.isRightClickPan = false; }
        comp.setMouseCursor(juce::MouseCursor::DraggingHandCursor);
        comp.repaint();
    }
    else
    {
        if (!e.mods.isShiftDown()) comp.clearNodeSelection();
        comp.selectedCableId.clear();
        comp.syncAudioRoutes();
        comp.dragMode = MainComponent::DragMode::LassoSelection;
        comp.lassoStartWorld = worldPt;
        comp.lassoCurrentWorld = worldPt;
        comp.setMouseCursor(juce::MouseCursor::CrosshairCursor);
        comp.repaint();
    }
}

void CanvasInteraction::handleMouseDoubleClick(MainComponent& comp, const juce::MouseEvent& e)
{
    const auto worldPt = comp.screenToWorld(e.position);
    for (const auto& n : comp.nodes)
    {
        const auto box = juce::Rectangle<float>(n.pos.x, n.pos.y, n.size.x, n.size.y);
        if (box.contains(worldPt) && (n.type == NodeType::NestedEffect || n.type == NodeType::InstrumentNode) && !n.innerBlocks.empty())
        {
            comp.expandedNodeId = n.id;
            comp.repaint();
            return;
        }
    }
}

namespace
{
    bool isCurrentEventFromTouchpadWin32() noexcept
    {
#if JUCE_WINDOWS
        struct WinInputMessageSource
        {
            unsigned int deviceType;
            unsigned int originId;
        };
        using GetCurrentInputMessageSourceFn = int (__stdcall*)(WinInputMessageSource*);
        static juce::DynamicLibrary user32("user32.dll");
        static auto fn = reinterpret_cast<GetCurrentInputMessageSourceFn>(user32.getFunction("GetCurrentInputMessageSource"));

        if (fn != nullptr)
        {
            WinInputMessageSource src { 0, 0 };
            if (fn(&src) != 0)
            {
                // IMDT_TOUCH = 0x04, IMDT_TOUCHPAD = 0x10
                if ((src.deviceType & 0x14u) != 0)
                    return true;
            }
        }
#endif
        return false;
    }
}

void CanvasInteraction::handleMouseWheelMove(MainComponent& comp, const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    const double nowMs = juce::Time::getMillisecondCounterHiRes();
    static double lastWheelEventMs = 0.0;
    static double lastTouchpadLatchMs = -10000.0;
    static int rapidStreamCount = 0;

    const double dtMs = nowMs - lastWheelEventMs;
    lastWheelEventMs = nowMs;

    if (dtMs < 42.0)
        ++rapidStreamCount;
    else
        rapidStreamCount = 0;

    // 1. Pinch-to-Zoom su Touchpad (Windows invia Ctrl + WM_MOUSEWHEEL durante il pinch) oppure Ctrl + Rotella
    if (e.mods.isCtrlDown() || e.mods.isCommandDown())
    {
        const auto pt = e.position;
        const auto worldBefore = comp.screenToWorld(pt);

        // Scala fluida proporzionale al delta (perfetta sia per pinch continuo su touchpad che per scatti Ctrl+rotella)
        const float rawDelta = (std::abs(wheel.deltaY) > 0.0001f) ? wheel.deltaY : wheel.deltaX;
        const float zoomFactor = std::pow(2.0f, juce::jlimit(-0.35f, 0.35f, rawDelta * 0.85f));
        const float newZoom = juce::jlimit(0.20f, 3.50f, comp.canvasZoom * zoomFactor);

        comp.canvasOffset = pt - worldBefore * newZoom;
        comp.canvasZoom = newZoom;
        comp.panVelocity = { 0.0f, 0.0f };
        comp.timeSinceLastWheel = 0.0f;
        comp.repaint();
        return;
    }

    // 2. Rilevamento accurato Touchpad 2-dita vs Rotella Mouse Fisico (Task 6.1 & 6.2)
    // Su Windows JUCE imposta wheel.isSmooth = false e invia X (WM_MOUSEHWHEEL) e Y (WM_MOUSEWHEEL) in eventi separati.
    const int rawHiwordY = static_cast<int>(std::round(std::abs(wheel.deltaY) * 512.0f));
    const bool hasHorizontal = std::abs(wheel.deltaX) > 0.0001f;
    const bool isFractionalVertical = (rawHiwordY > 0 && (rawHiwordY % 120 != 0));
    const bool isHighFreqTouchpadStream = (rapidStreamCount >= 2 && dtMs < 28.0);
    bool osTouchpad = false;
#if JUCE_WINDOWS
    osTouchpad = isCurrentEventFromTouchpadWin32();
#endif

    if (wheel.isSmooth || osTouchpad || hasHorizontal || isFractionalVertical || isHighFreqTouchpadStream || e.mods.isAltDown() || e.mods.isShiftDown())
    {
        lastTouchpadLatchMs = nowMs;
    }

    // Mantiene attivo il gesto di panning touchpad per l'intera strisciata continua (450 ms)
    const bool isTouchpadPan = (nowMs - lastTouchpadLatchMs < 450.0);

    if (isTouchpadPan)
    {
        const float panFactor = wheel.isSmooth ? 240.0f : 300.0f;
        float dx = wheel.deltaX * panFactor;
        float dy = wheel.deltaY * panFactor;

        // Se l'utente usa Shift + rotella fisica verticale, converte in scorrimento orizzontale
        if (e.mods.isShiftDown() && std::abs(dx) < 0.001f && !osTouchpad)
        {
            dx = dy;
            dy = 0.0f;
        }

        comp.canvasOffset.x += dx;
        comp.canvasOffset.y += dy;

        // Accumulo vettoriale 2D indipendente per ciascun asse:
        // poiché Windows invia WM_MOUSEHWHEEL (solo X) e WM_MOUSEWHEEL (solo Y) in messaggi alternati,
        // non azzeriamo mai l'altro asse, garantendo diagonali a 360° perfettamente fluide!
        if (std::abs(dx) > 0.001f)
            comp.panVelocity.x = comp.panVelocity.x * 0.45f + dx * 0.40f;
        if (std::abs(dy) > 0.001f)
            comp.panVelocity.y = comp.panVelocity.y * 0.45f + dy * 0.40f;

        comp.timeSinceLastWheel = 0.0f;
        comp.repaint();
        return;
    }

    // 3. Zoom diretto centrato sul cursore con rotella a scatti del mouse fisico
    const auto pt = e.position;
    const auto worldBefore = comp.screenToWorld(pt);

    const float zoomFactor = (wheel.deltaY > 0.0f) ? 1.08f : (1.0f / 1.08f);
    const float newZoom = juce::jlimit(0.20f, 3.50f, comp.canvasZoom * zoomFactor);

    comp.canvasOffset = pt - worldBefore * newZoom;
    comp.canvasZoom = newZoom;
    comp.timeSinceLastWheel = 0.0f;
    comp.repaint();
}

void CanvasInteraction::handleMouseMagnify(MainComponent& comp, const juce::MouseEvent& e, float scaleFactor)
{
    const auto pt = e.position;
    const auto worldBefore = comp.screenToWorld(pt);
    const float newZoom = juce::jlimit(0.20f, 3.50f, comp.canvasZoom * scaleFactor);

    comp.canvasOffset = pt - worldBefore * newZoom;
    comp.canvasZoom = newZoom;
    comp.repaint();
}

bool CanvasInteraction::handleKeyPressed(MainComponent& comp, const juce::KeyPress& key)
{
    if (comp.hasPendingPolaroid)
    {
        if (key == juce::KeyPress::returnKey || key == juce::KeyPress::escapeKey)
        {
            comp.commitPolaroidToAlbum(comp.pendingPolaroid);
            return true;
        }
        if (key == juce::KeyPress::backspaceKey)
        {
            if (!comp.polaroidHasTyped) { comp.polaroidHasTyped = true; comp.pendingPolaroid.title.clear(); }
            else comp.pendingPolaroid.title = comp.pendingPolaroid.title.dropLastCharacters(1);
            comp.repaint();
            return true;
        }
        const juce::juce_wchar ch = key.getTextCharacter();
        if (ch >= 32 && ch < 127)
        {
            if (!comp.polaroidHasTyped) { comp.polaroidHasTyped = true; comp.pendingPolaroid.title.clear(); }
            if (comp.pendingPolaroid.title.length() < 26) comp.pendingPolaroid.title += ch;
            comp.repaint();
            return true;
        }
    }

    // Scorciatoie da Tastiera con Modificatori (CTRL / CMD)
    if (key.getModifiers().isCtrlDown() || key.getModifiers().isCommandDown())
    {
        const int code = key.getKeyCode();
        if (code == 'C' || code == 'c') { comp.copySelectedNodes(); return true; }
        if (code == 'V' || code == 'v') { comp.pasteNodes(); return true; }
        if (code == 'Z' || code == 'z')
        {
            if (key.getModifiers().isShiftDown()) comp.redo();
            else comp.undo();
            return true;
        }
        if (code == 'Y' || code == 'y') { comp.redo(); return true; }
        if (code == 'A' || code == 'a')
        {
            comp.selectedNodeIds.clear();
            for (const auto& n : comp.nodes)
                if (n.type != NodeType::RockPiCentral)
                    comp.selectedNodeIds.push_back(n.id);
            if (!comp.selectedNodeIds.empty()) comp.selectedNodeId = comp.selectedNodeIds.back();
            comp.repaint();
            return true;
        }
    }

    // Task 12.1.2: Tasto Mute/Bypass con Shortcut Tastiera 'M' sui nodi selezionati
    if (!key.getModifiers().isCtrlDown() && !key.getModifiers().isCommandDown() && (key.getKeyCode() == 'M' || key.getKeyCode() == 'm'))
    {
        bool changed = false;
        for (auto& n : comp.nodes)
        {
            if (n.type != NodeType::RockPiCentral && (comp.isNodeSelected(n.id) || n.id == comp.selectedNodeId))
            {
                n.isBypassed = !n.isBypassed;
                changed = true;
            }
        }
        if (changed)
        {
            comp.syncAudioRoutes();
            comp.pushUndoSnapshot();
            comp.repaint();
            return true;
        }
    }

    // Quick-Add Menu (Shift + A)
    if (key.getModifiers().isShiftDown() && (key.getKeyCode() == 'A' || key.getKeyCode() == 'a'))
    {
        CanvasContextMenu::showQuickAddMenu(comp, comp.currentMousePos);
        return true;
    }

    // Ispezione Sub-Canvas con tasto TAB (Task 2.4 & Fase 9.1: Effetti + Strumenti)
    if (key == juce::KeyPress::tabKey)
    {
        if (comp.expandedNodeId.isNotEmpty())
        {
            comp.expandedNodeId.clear();
            comp.repaint();
            return true;
        }
        if (comp.selectedNodeId.isNotEmpty())
        {
            for (const auto& n : comp.nodes)
            {
                if (n.id == comp.selectedNodeId && (n.type == NodeType::NestedEffect || n.type == NodeType::InstrumentNode) && !n.innerBlocks.empty())
                {
                    comp.expandedNodeId = n.id;
                    comp.repaint();
                    return true;
                }
            }
        }
    }

    if (key.getTextCharacter() == 'n' || key.getTextCharacter() == 'N') { comp.toggleDarkMode(); return true; }

    // Tasti Hardware 1..5 (Selezione ed Esecuzione Scene o Assegnazione Rapida)
    const juce::juce_wchar kch = key.getTextCharacter();
    if (kch >= '1' && kch <= '5')
    {
        const int sIdx = kch - '1';
        if (comp.activeTab == MainComponent::ActiveTab::Live)
        {
            if (comp.selectedAlbumIndex >= 0 && comp.selectedAlbumIndex < static_cast<int>(comp.photoAlbum.size()))
            {
                comp.assignPolaroidToSlot(sIdx, comp.photoAlbum[static_cast<size_t>(comp.selectedAlbumIndex)]);
                comp.selectedAlbumIndex = -1;
            }
            else comp.triggerSceneSlot(sIdx);
            return true;
        }
        if (comp.activeTab == MainComponent::ActiveTab::Studio && comp.editingSlotIndex == sIdx)
        {
            comp.sceneSlots[comp.editingSlotIndex].snapshot = { comp.nodes, comp.cables };
            comp.editingSlotIndex = -1;
            comp.activeTab = MainComponent::ActiveTab::Live;
            comp.repaint();
            return true;
        }
    }

    if (key == juce::KeyPress::spaceKey && comp.activeTab == MainComponent::ActiveTab::Live) { comp.toggleLooper(); return true; }

    // Eliminazione nodo, cavo o pin con tasto CANC (Delete o Backspace)
    if (key == juce::KeyPress::deleteKey || key == juce::KeyPress::backspaceKey)
    {
        if (comp.selectedCableId.isNotEmpty())
        {
            comp.pushUndoSnapshot();
            comp.cables.erase(std::remove_if(comp.cables.begin(), comp.cables.end(),
                [&](const CanvasCable& c) { return c.id == comp.selectedCableId; }), comp.cables.end());
            comp.selectedCableId.clear();
            comp.syncAudioRoutes(); comp.repaint(); return true;
        }
        if (comp.selectedPinNodeId.isNotEmpty())
        {
            comp.pushUndoSnapshot();
            comp.cables.erase(std::remove_if(comp.cables.begin(), comp.cables.end(),
                [&](const CanvasCable& c) {
                    return (c.sourceNodeId == comp.selectedPinNodeId && c.sourcePinId == comp.selectedPinId) ||
                           (c.targetNodeId == comp.selectedPinNodeId && c.targetPinId == comp.selectedPinId);
                }), comp.cables.end());
            comp.selectedPinNodeId.clear(); comp.selectedPinId.clear();
            comp.syncAudioRoutes(); comp.repaint(); return true;
        }
        if (!comp.selectedNodeIds.empty())
        {
            comp.pushUndoSnapshot();
            for (const auto& nid : comp.selectedNodeIds) comp.deleteNode(nid);
            comp.clearNodeSelection(); comp.syncAudioRoutes(); comp.repaint(); return true;
        }
        if (comp.selectedNodeId.isNotEmpty())
        {
            comp.pushUndoSnapshot();
            comp.deleteNode(comp.selectedNodeId);
            return true;
        }
    }

    if (key == juce::KeyPress::escapeKey)
    {
        if (comp.shortcutsModalOpen) { comp.shortcutsModalOpen = false; comp.repaint(); return true; }
        if (comp.eyeDrawerOpen) { comp.eyeDrawerOpen = false; comp.repaint(); return true; }
        if (comp.editingSlotIndex >= 0)
        {
            comp.sceneSlots[comp.editingSlotIndex].snapshot = { comp.nodes, comp.cables };
            comp.editingSlotIndex = -1;
            comp.activeTab = MainComponent::ActiveTab::Live;
            comp.repaint(); return true;
        }
        if (comp.selectedAlbumIndex >= 0) { comp.selectedAlbumIndex = -1; comp.repaint(); return true; }
        if (comp.expandedNodeId.isNotEmpty()) { comp.expandedNodeId.clear(); comp.repaint(); return true; }
        if (comp.selectedNodeId.isNotEmpty() || comp.selectedCableId.isNotEmpty() || comp.selectedPinNodeId.isNotEmpty())
        {
            comp.selectedNodeId.clear(); comp.selectedCableId.clear();
            comp.selectedPinNodeId.clear(); comp.selectedPinId.clear();
            comp.syncAudioRoutes(); comp.repaint(); return true;
        }
    }

    return false;
}

} // namespace mimo
