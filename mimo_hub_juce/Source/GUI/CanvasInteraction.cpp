#include "CanvasInteraction.h"
#include "AutoModuleRenderer.h"
#include "TrackCardGroupUi.h"
#include "RhythmSeqModuleUi.h"
#include "BuddyBandUi.h"
#include "WindModuleUi.h"
#include "CanvasContextMenu.h"
#include "CanvasStage14Modules.h"
#include "VocalSketchModuleUi.h"
#include "SamplerModuleUi.h"
#include "AudioTrackModuleUi.h"
#include "SamplerRackUi.h"
#include "LibraryDeckUi.h"
#include "MixingEffectsUi.h"
#include "VisualModuleUi.h"
#include "PluginBridgeUi.h"
#include "ScriptNodeUi.h"
#include "MainComponent.h"
#include "MiMOLookAndFeel.h"
#include "CanvasRenderer.h"
#include "MiMOEyeDrawer.h"
#include "OnboardingController.h"
#include "../Audio/Modules/Utilities/AdvancedSequencerUnits.h"
#include "../Audio/Modules/Instruments/MiMOSoundBank.h"
#include <algorithm>

namespace mimo
{

void CanvasInteraction::handleMouseMove(MainComponent& comp, const juce::MouseEvent& e)
{
    const auto worldPt = comp.screenToWorld(e.position);

    // 1. Hover sui pin di connessione (per snap magnetico, glow e cursore)
    const bool prevHasPin = comp.hasHoveredPin;
    const juce::String prevPinNode = comp.hoveredPinNodeId;
    const juce::String prevPinId = comp.hoveredPinId;
    comp.hasHoveredPin = false;
    const auto& allPins = comp.collectAllPins();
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
            if (!prevHasPin || prevPinNode != pin.nodeId || prevPinId != pin.pinId)
                comp.repaint();
            return;
        }
    }
    if (prevHasPin)
    {
        comp.hoveredPinNodeId.clear();
        comp.hoveredPinId.clear();
        comp.repaint();
    }

    // 2. Hover sulle manopole pastello (solo se il cursore e' dentro almeno un nodo visibile)
    bool insideAnyNode = false;
    for (const auto& n : comp.nodes)
    {
        if (TrackCardGroupUi::isNodeHiddenByCollapsedGroup(comp, n.id))
            continue;
        if (juce::Rectangle<float>(n.pos.x - 10.0f, n.pos.y, n.size.x + 20.0f, n.size.y).contains(worldPt))
        {
            insideAnyNode = true;
            break;
        }
    }
    if (insideAnyNode)
    {
        for (const auto& kh : comp.collectCanvasKnobs())
            if (kh.worldBounds.contains(worldPt))
            {
                comp.setMouseCursor(juce::MouseCursor::UpDownResizeCursor);
                return;
            }
    }

    // 3. Hover su un cavo audio o di modulazione
    if (comp.findAudioCableNear(worldPt, 18.0f).isNotEmpty())
    {
        comp.setMouseCursor(juce::MouseCursor::PointingHandCursor);
        return;
    }

    // 3b. Hover su Track Card collassata, bordi 8-way e header Pill di Gruppo
    if (TrackCardGroupUi::handleMouseMoveChrome(comp, worldPt))
        return;

    // 4. Hover su una card di nodo (o bordo destro ridimensionabile di Phrase-Seq)
    for (const auto& n : comp.nodes)
    {
        if (TrackCardGroupUi::isNodeHiddenByCollapsedGroup(comp, n.id))
            continue;
        const auto box = juce::Rectangle<float>(n.pos.x, n.pos.y, n.size.x, n.size.y);
        if (CanvasStage14Modules::isPhraseDirectorId(n.id))
        {
            const juce::Rectangle<float> rightGrip(box.getRight() - 10.0f, box.getY() + 34.0f, 16.0f, box.getHeight() - 34.0f);
            if (rightGrip.contains(worldPt))
            {
                comp.setMouseCursor(juce::MouseCursor::LeftRightResizeCursor);
                return;
            }
        }
        if (box.contains(worldPt))
        {
            comp.setMouseCursor(juce::MouseCursor::NormalCursor);
            return;
        }
    }

    // 4b. Hover sullo sfondo vuoto di un gruppo espanso
    if (TrackCardGroupUi::handleMouseMoveBody(comp, worldPt))
        return;

    // 5. Spazio vuoto del Canvas: cursore a manina di navigazione (Task 1.6)
    comp.setMouseCursor(juce::MouseCursor::DraggingHandCursor);
}

void CanvasInteraction::handleMouseDown(MainComponent& comp, const juce::MouseEvent& e)
{
    const auto pt = e.position;
    const auto worldPt = comp.screenToWorld(pt);
    comp.panVelocity = { 0.0f, 0.0f };
    TrackCardGroupUi::commitGroupRenameIfActive(comp, worldPt);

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
            const bool isCamNode = n.isAnyVisionNode();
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
                        comp.selectVideoSource(it.pcDeviceIdx, it.deviceName);
                        comp.saveSettings();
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
            if (n.type == NodeType::HardwareModule && (n.isIntegratedMic || n.id == "hw-mic" || n.isAnyVisionNode()))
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

    // 2. Click su [CFG], [VID], [X], tendina dispositivo o slider dei moduli nel Canvas
    for (auto& n : comp.nodes)
    {
        if (n.type == NodeType::HardwareModule)
        {
            const juce::Rectangle<float> box(n.pos.x, n.pos.y, n.size.x, n.size.y);

            if (n.isAnyVisionNode())
            {
                const auto cfgBtn = MiMOEyeDrawer::getEyeCardConfigButtonBounds(box);
                if (cfgBtn.contains(worldPt))
                {
                    comp.eyeDrawerOpen = true;
                    comp.refreshCameraDevices();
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

                const auto fullBtn = MiMOEyeDrawer::getEyeCardFullMonitorButtonBounds(box);
                if (fullBtn.contains(worldPt))
                {
                    comp.visionFullMonitorOpen = true;
                    comp.eyeDrawerOpen = false;
                    comp.repaint();
                    return;
                }
            }

            if (n.isIntegratedMic || n.id == "hw-mic" || n.isAnyVisionNode())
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
                        if (comp.camDropdownOpen)
                            comp.refreshCameraDevices();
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
                            for (int k = p; k < 4; ++k)
                                comp.piezoPadExpanded[k] = comp.piezoPadExpanded[k + 1];
                            comp.piezoPadExpanded[4] = false;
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
                        static const char* padNames[] = { "Kick", "Snare", "Hi-Hat", "Tom", "Perc" };
                        const int newIdx = comp.activePiezoCount;
                        comp.activePiezoCount++;
                        comp.piezoPadExpanded[newIdx] = false;
                        NodeOutputGroup newGrp;
                        newGrp.id = "piezo_pad_" + juce::String(comp.activePiezoCount);
                        newGrp.name = "Pad " + juce::String(comp.activePiezoCount) + " (" + (newIdx < 5 ? padNames[newIdx] : "Perc") + ")";
                        newGrp.isExpanded = false;
                        newGrp.items = {
                            { "mod:piezo_vel_" + juce::String(comp.activePiezoCount), juce::CharPointer_UTF8("Velocità Dinamica"), MiMOLookAndFeel::crayonCherry, false, "(verso manopola)" },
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
                juce::Rectangle<float> dropdownBox(box.getX() + 12.0f, box.getY() + 64.0f, box.getWidth() - 52.0f, 22.0f);
                if (dropdownBox.contains(worldPt))
                {
                    comp.showMidiDeviceDropdown(comp.worldToScreenRect(dropdownBox), n.id);
                    return;
                }

                const float kbdX = box.getX() + 14.0f;
                const float kbdY = box.getY() + 116.0f;
                const float kbdW = box.getWidth() - 54.0f;
                const float kbdH = 56.0f;
                if (juce::Rectangle<float>(kbdX, kbdY, kbdW, kbdH).contains(worldPt))
                {
                    const float whiteW = kbdW / 7.0f;
                    const float blackW = whiteW * 0.65f;
                    const float blackH = kbdH * 0.60f;
                    static const int blackIndices[5] = { 0, 1, 3, 4, 5 };
                    static const int blackSemitones[5] = { 1, 3, 6, 8, 10 };
                    static const int whiteSemitones[7] = { 0, 2, 4, 5, 7, 9, 11 };

                    int semi = -1;
                    for (int bIdx = 0; bIdx < 5; ++bIdx)
                    {
                        const int bi = blackIndices[bIdx];
                        const float bx = kbdX + static_cast<float>(bi + 1) * whiteW - blackW * 0.5f;
                        if (juce::Rectangle<float>(bx, kbdY, blackW, blackH).contains(worldPt))
                        {
                            semi = blackSemitones[bIdx];
                            break;
                        }
                    }
                    if (semi < 0)
                    {
                        const int wIdx = juce::jlimit(0, 6, static_cast<int>((worldPt.x - kbdX) / whiteW));
                        semi = whiteSemitones[wIdx];
                    }

                    const int midiNote = 48 + semi;
                    const float pitchCv = juce::jlimit(0.0f, 1.0f, static_cast<float>(midiNote - 36) / 48.0f);
                    if (n.directParams.size() >= 2)
                    {
                        n.directParams[0].value = static_cast<float>(midiNote);
                        n.directParams[1].value = pitchCv;
                    }
                    else
                    {
                        n.directParams = {
                            { "note", "Nota MIDI", 0.0f, 127.0f, static_cast<float>(midiNote), 48.0f, "", false },
                            { "pitch_cv", "Pitch CV", 0.0f, 1.0f, pitchCv, 0.25f, "", false },
                            { "vel", "Velocity", 0.0f, 1.0f, 0.85f, 0.85f, "", false }
                        };
                    }

                    comp.virtualKeyboardActiveNodeId = n.id;
                    comp.virtualKeyboardActiveNote = midiNote;
                    comp.audioEngine.triggerMidiFromSource(n.id, midiNote, 0.85f, true);
                    comp.triggerPulseAlpha.store(1.0f);
                    comp.lastTriggerSourceCode.store(4);
                    comp.pendingOnboardingNoteEvents += 1;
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
                        OnboardingController::notifyParamOrSeqEdited(comp, n.id);
                        comp.repaint();
                        return;
                    }
                    fy += 26.0f;
                }
            }
            else if (n.id.startsWithIgnoreCase("track-node"))
            {
                // Fase 7.3: Traccia Canzone / Pattern (Play/Stop, Mute, Rinomina, 8-Step Sequencer)
                const float rowY = box.getY() + 44.0f;
                juce::Rectangle<float> playBtn(box.getX() + 12.0f, rowY, 72.0f, 20.0f);
                if (playBtn.contains(worldPt)) { comp.audioEngine.toggleSequencerPlay(n.id); comp.repaint(); return; }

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
                const bool isEye = n.isAnyVisionNode();
                const bool isMic = (n.isIntegratedMic || n.id == "hw-mic");
                float curY = isEye ? (box.getY() + CanvasNode::kVisionOutputsTopOffset)
                                   : (isMic ? (box.getY() + 104.0f) : (box.getY() + 96.0f));

                auto handleItemRowClick = [&](NodeOutputDef& item, juce::Rectangle<float> row) -> bool
                {
                    if (isEye)
                    {
                        const juce::Rectangle<float> swHit(row.getRight() - 68.0f, row.getY() + 1.0f, 28.0f, 20.0f);
                        if (swHit.contains(worldPt))
                        {
                            item.isEnabled = !item.isEnabled;
                            comp.syncVisionConfig();
                            comp.saveSettings();
                            comp.repaint();
                            return true;
                        }
                    }

                    if (juce::Rectangle<float>(row.getRight() - 40.0f, row.getY() + 2.0f, 20.0f, 18.0f).contains(worldPt))
                    {
                        comp.cables.erase(std::remove_if(comp.cables.begin(), comp.cables.end(),
                            [&](const CanvasCable& c) { return c.sourceNodeId == n.id && c.sourcePinId == item.pinId; }), comp.cables.end());
                        comp.syncAudioRoutes();
                        comp.repaint();
                        return true;
                    }
                    return false;
                };

                for (auto& grp : n.outputGroups)
                {
                    if (!grp.parentGroup.isEmpty()) continue;
                    const bool hasSubgroups = grp.items.empty();
                    const juce::Rectangle<float> hdrBox(box.getX() + 8.0f, curY, box.getWidth() - 16.0f, 24.0f);
                    const juce::Rectangle<float> switchBox(hdrBox.getX() + 5.0f, hdrBox.getCentreY() - 7.0f, 29.0f, 14.0f);
                    if (switchBox.contains(worldPt))
                    {
                        grp.isEnabled = !grp.isEnabled;
                        comp.syncVisionConfig();
                        comp.updateHardwareDeviceStates();
                        comp.repaint();
                        return;
                    }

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
                            if (subSwitchBox.contains(worldPt))
                            {
                                sub.isEnabled = !sub.isEnabled;
                                comp.syncVisionConfig();
                                comp.updateHardwareDeviceStates();
                                comp.repaint();
                                return;
                            }
                            if (subHdrBox.contains(worldPt)) { sub.isExpanded = !sub.isExpanded; n.size.y = CanvasGeometry::getNodeCalculatedHeight(n); comp.repaint(); return; }
                            curY += 23.0f;
                            if (sub.isExpanded)
                            {
                                for (auto& item : sub.items)
                                {
                                    juce::Rectangle<float> row(box.getX() + 20.0f, curY, box.getWidth() - 36.0f, 22.0f);
                                    if (handleItemRowClick(item, row))
                                        return;
                                    curY += 24.0f;
                                }
                            }
                        }
                    }
                    else if (!hasSubgroups && grp.isExpanded)
                    {
                        for (auto& item : grp.items)
                        {
                            juce::Rectangle<float> row(box.getX() + 14.0f, curY, box.getWidth() - 28.0f, 22.0f);
                            if (handleItemRowClick(item, row))
                                return;
                            curY += 24.0f;
                        }
                    }
                    curY += 4.0f;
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
    const auto& allPins = comp.collectAllPins();
    for (const auto& pin : allPins)
    {
        if (TrackCardGroupUi::isNodeHiddenByCollapsedGroup(comp, pin.nodeId))
            continue;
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
                    comp.cableSourcePinId = (it->sourcePinId == "note:out") ? "midi:out" : it->sourcePinId;
                    comp.cableSourceIsOutput = true;
                    comp.cableSourceIsMod = it->isModulation;
                    comp.cableSourceIsSync = (it->isSync || comp.cableSourcePinId.startsWith("sync:"));
                    const bool isMidiSrc = (comp.cableSourcePinId == "midi:out");
                    const bool isInstSrc = comp.cableSourcePinId.startsWith("inst:");
                    comp.cableSourceIsTrigger = (!isInstSrc && !isMidiSrc && !comp.cableSourceIsSync &&
                                                 (it->isTrigger || comp.cableSourcePinId.startsWith("trigger:")));
                    if (comp.cableSourceIsSync)
                    {
                        comp.cableSourceShape = MiMOLookAndFeel::PinShapeType::SyncSquare;
                        if (comp.cableSourcePinId.startsWith("sync:step")) comp.cableSourceColour = MiMOLookAndFeel::crayonLilac;
                        else if (comp.cableSourcePinId.startsWith("sync:chord")) comp.cableSourceColour = juce::Colour(0xFF34A853);
                        else comp.cableSourceColour = MiMOLookAndFeel::crayonOchre;
                    }
                    else if (isMidiSrc)
                    {
                        comp.cableSourceShape = MiMOLookAndFeel::PinShapeType::MidiPentagon;
                        comp.cableSourceColour = MiMOLookAndFeel::crayonLilac;
                    }
                    else if (isInstSrc)
                    {
                        comp.cableSourceShape = MiMOLookAndFeel::PinShapeType::AudioCircle;
                        comp.cableSourceColour = MiMOLookAndFeel::crayonCherry;
                    }
                    else if (comp.cableSourceIsTrigger)
                    {
                        comp.cableSourceShape = MiMOLookAndFeel::PinShapeType::TriggerDiamond;
                        comp.cableSourceColour = juce::Colour(0xFFFF7A18);
                    }
                    else if (it->isModulation)
                    {
                        comp.cableSourceShape = MiMOLookAndFeel::PinShapeType::ModulationTri;
                        comp.cableSourceColour = it->colour;
                    }
                    else
                    {
                        comp.cableSourceShape = MiMOLookAndFeel::PinShapeType::AudioCircle;
                        comp.cableSourceColour = MiMOLookAndFeel::fountainInk;
                    }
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
            comp.cableSourceIsTrigger = (!pin.pinId.startsWith("inst:") &&
                                         (pin.shapeType == MiMOLookAndFeel::PinShapeType::TriggerDiamond || pin.pinId.startsWith("trigger:")));
            comp.cableSourceShape = pin.shapeType;
            comp.cableSourceIsSync = (pin.shapeType == MiMOLookAndFeel::PinShapeType::SyncSquare || pin.pinId.startsWith("sync:"));
            comp.cableSourceColour = pin.colour;
            comp.cableStartWorld = pin.worldPos;
            comp.cableCurrentWorld = worldPt;
            comp.cableFreehandWorld.clear();
            comp.cableFreehandWorld.push_back(pin.worldPos);
            comp.repaint();
            return;
        }
    }

    // 4. Click su un cavo o Bus Wireless (seleziona o menu contestuale)
    const auto nearCableId = comp.findAudioCableNear(worldPt, 16.0f);
    if (nearCableId.isNotEmpty())
    {
        if (e.mods.isRightButtonDown())
        {
            CanvasContextMenu::showCableContextMenu(comp, pt, nearCableId);
            return;
        }
        comp.selectedCableId = nearCableId;
        comp.selectedCableIds.clear();
        if (nearCableId.isNotEmpty())
            comp.selectedCableIds.push_back(nearCableId);
        comp.selectedNodeId.clear();
        comp.repaint();
        return;
    }

    // 4b. Click su Track Card Collassate, Header Pill e Bordi 8-way dei Gruppi
    if (TrackCardGroupUi::handleCollapsedAndChromeMouseDown(comp, worldPt, e))
        return;

    // 5. Click su una Manopola Pastello per ruotarla
    for (const auto& kh : comp.collectCanvasKnobs())
    {
        if (TrackCardGroupUi::isNodeHiddenByCollapsedGroup(comp, kh.nodeId))
            continue;
        if (kh.worldBounds.contains(worldPt))
        {
            for (auto& n : comp.nodes)
            {
                if (n.id != kh.nodeId) continue;
                if (e.mods.isRightButtonDown() && CanvasGraphHelper::isVst3NodeId(n.id) && kh.paramKey.startsWithIgnoreCase("macro"))
                {
                    if (PluginBridgeUi::handleMouseDown(comp, n, { n.pos.x, n.pos.y, n.size.x, n.size.y }, worldPt, e))
                        return;
                }
                if (n.type == NodeType::NestedEffect)
                {
                    if (!n.directParams.empty() && kh.blockId == "direct")
                    {
                        for (auto& p : n.directParams)
                        {
                            if (p.key == kh.paramKey)
                            {
                                if (p.controlStyle == KnobParam::ControlStyle::ToggleButton && !e.mods.isRightButtonDown())
                                {
                                    const float nextNorm = (p.getNormalized() >= 0.5f) ? 0.0f : 1.0f;
                                    p.setFromNormalized(nextNorm);
                                    comp.audioEngine.setModulation(n.id, p.key, nextNorm);
                                    comp.pushUndoSnapshot();
                                    comp.repaint();
                                    return;
                                }
                                comp.dragMode = MainComponent::DragMode::TurnKnob;
                                comp.draggedNodeId = n.id; comp.draggedBlockId = "direct"; comp.draggedParamKey = p.key;
                                comp.dragStartMouse = pt; comp.dragStartKnobNorm = p.getNormalized();
                                comp.repaint(); return;
                            }
                        }
                    }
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
                else if (n.type == NodeType::SongMixer && kh.blockId == "mixer")
                {
                    float startNorm = 0.5f;
                    if (kh.paramKey == "master")
                    {
                        startNorm = (!n.directParams.empty()) ? n.directParams[0].getNormalized() : (1.0f / 1.5f);
                    }
                    else if (kh.paramKey.startsWith("ch"))
                    {
                        const int chIdx = kh.paramKey.substring(2).upToFirstOccurrenceOf(".", false, false).getIntValue() - 1;
                        const juce::String sub = kh.paramKey.fromFirstOccurrenceOf(".", false, false);
                        if (chIdx >= 0 && chIdx < static_cast<int>(n.mixerChannels.size()))
                        {
                            const auto& ch = n.mixerChannels[static_cast<size_t>(chIdx)];
                            if (sub == "low")       startNorm = juce::jlimit(0.0f, 1.0f, (ch.eqLow + 18.0f) / 36.0f);
                            else if (sub == "mid")  startNorm = juce::jlimit(0.0f, 1.0f, (ch.eqMid + 18.0f) / 36.0f);
                            else if (sub == "high") startNorm = juce::jlimit(0.0f, 1.0f, (ch.eqHigh + 18.0f) / 36.0f);
                            else if (sub == "pan")  startNorm = juce::jlimit(0.0f, 1.0f, (ch.pan + 1.0f) * 0.5f);
                            else if (sub == "vol")  startNorm = juce::jlimit(0.0f, 1.0f, ch.volume / 1.5f);
                        }
                    }
                    comp.dragMode = MainComponent::DragMode::TurnKnob;
                    comp.draggedNodeId = n.id;
                    comp.draggedBlockId = "mixer";
                    comp.draggedParamKey = kh.paramKey;
                    comp.dragStartMouse = pt;
                    comp.dragStartKnobNorm = startNorm;
                    comp.repaint();
                    return;
                }
                else
                {
                    for (auto& p : n.directParams)
                        if (p.key == kh.paramKey)
                        {
                            if (p.controlStyle == KnobParam::ControlStyle::ToggleButton && !e.mods.isRightButtonDown())
                            {
                                const float nextNorm = (p.getNormalized() >= 0.5f) ? 0.0f : 1.0f;
                                p.setFromNormalized(nextNorm);
                                comp.audioEngine.setModulation(n.id, p.key, nextNorm);
                                comp.pushUndoSnapshot();
                                comp.repaint();
                                return;
                            }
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
        if (TrackCardGroupUi::isNodeHiddenByCollapsedGroup(comp, it->id))
            continue;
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

            // V4.2.2: Interazioni Data-Driven per moduli .mimomod
            if (it->mimoModId.isNotEmpty())
            {
                if (AutoModuleRenderer::handleMouseDown(comp, *it, worldPt, e))
                    return;
            }

            // Tasto Bypass [PWR] e controlli VST3 per Effetti
            if (it->type == NodeType::NestedEffect)
            {
                if (juce::Rectangle<float>(box.getRight() - 48.0f, box.getY() + 8.0f, 18.0f, 18.0f).contains(worldPt))
                {
                    it->isBypassed = !it->isBypassed;
                    comp.syncAudioRoutes(); comp.repaint(); return;
                }
                if (PluginBridgeUi::isVst3Node(*it))
                {
                    if (PluginBridgeUi::handleMouseDown(comp, *it, box, worldPt, e))
                        return;
                }
            }

            // Tasti e Interazioni per SongMixer (P.8 & V4.11.1)
            if (it->type == NodeType::SongMixer)
            {
                const juce::Rectangle<float> monoBtn(box.getRight() - 154.0f, box.getY() + 8.0f, 36.0f, 18.0f);
                if (monoBtn.contains(worldPt))
                {
                    comp.audioEngine.setMasterMonoCheck(!comp.audioEngine.isMasterMonoCheck());
                    comp.repaint();
                    return;
                }
                const juce::Rectangle<float> limBtn(box.getRight() - 114.0f, box.getY() + 8.0f, 32.0f, 18.0f);
                if (limBtn.contains(worldPt))
                {
                    comp.audioEngine.setMasterLimiterEnabled(!comp.audioEngine.isMasterLimiterEnabled());
                    comp.repaint();
                    return;
                }
                // Pulsante Aggiungi Canale [+] (aggiunge un nuovo canale aperto con pin in basso, max 32 canali)
                const juce::Rectangle<float> addBtn(box.getRight() - 76.0f, box.getY() + 8.0f, 22.0f, 18.0f);
                if (addBtn.contains(worldPt))
                {
                    int openCount = 0;
                    for (const auto& ch : it->mixerChannels)
                        if (!ch.isAutoMimo) ++openCount;
                    const juce::String newPin = comp.addChannelToSongMixer(*it, "Canale " + juce::String(openCount + 1), 1.0f, 0.0f);
                    if (newPin.isNotEmpty())
                    {
                        comp.syncAudioRoutes();
                        comp.pushUndoSnapshot();
                    }
                    comp.repaint();
                    return;
                }

                // Pulsante Rimuovi Canale [-] (rimuove l'ultimo canale aperto, lasciandone sempre almeno 1)
                const juce::Rectangle<float> subBtn(box.getRight() - 50.0f, box.getY() + 8.0f, 22.0f, 18.0f);
                if (subBtn.contains(worldPt))
                {
                    int openCount = 0;
                    int lastOpenIdx = -1;
                    for (int idx = 0; idx < static_cast<int>(it->mixerChannels.size()); ++idx)
                    {
                        if (!it->mixerChannels[static_cast<size_t>(idx)].isAutoMimo)
                        {
                            ++openCount;
                            lastOpenIdx = idx;
                        }
                    }
                    if (openCount > 1 && lastOpenIdx >= 0)
                    {
                        const juce::String removedPin = it->mixerChannels[static_cast<size_t>(lastOpenIdx)].inputPinId;
                        if (removedPin.isNotEmpty())
                        {
                            comp.cables.erase(std::remove_if(comp.cables.begin(), comp.cables.end(),
                                [&](const CanvasCable& c) { return c.targetNodeId == it->id && c.targetPinId == removedPin; }),
                                comp.cables.end());
                        }
                        it->mixerChannels.erase(it->mixerChannels.begin() + lastOpenIdx);
                        it->size = { 10.0f + static_cast<float>(it->mixerChannels.size()) * 92.0f + 4.0f + 86.0f + 12.0f, 496.0f };
                        comp.syncAudioRoutes();
                        comp.pushUndoSnapshot();
                        comp.repaint();
                        return;
                    }
                }

                // Tasto Chiudi [X]
                const juce::Rectangle<float> closeBtn(box.getRight() - 24.0f, box.getY() + 8.0f, 18.0f, 18.0f);
                if (closeBtn.contains(worldPt))
                {
                    comp.deleteNode(it->id);
                    comp.pushUndoSnapshot();
                    comp.repaint();
                    return;
                }

                // Controlli interni sui singoli canali
                const int numChannels = static_cast<int>(it->mixerChannels.size());
                const float chW = 86.0f;
                dsp::SongPartMixerProcessor* mixerProc = nullptr;
                for (const auto& gn : comp.audioEngine.getGraphNodesSnapshot())
                {
                    if (gn->id == it->id)
                    {
                        mixerProc = dynamic_cast<dsp::SongPartMixerProcessor*>(gn->processor.get());
                        break;
                    }
                }

                for (int i = 0; i < numChannels; ++i)
                {
                    const float cx = box.getX() + 10.0f + static_cast<float>(i) * (chW + 6.0f);
                    auto& ch = it->mixerChannels[static_cast<size_t>(i)];

                    // Etichetta (Clic per rinominare)
                    const juce::Rectangle<float> lblBox(cx + 4.0f, box.getY() + 42.0f, chW - 8.0f, 18.0f);
                    if (lblBox.contains(worldPt))
                    {
                        comp.editingMixerNodeId = it->id;
                        comp.editingMixerChannelIdx = i;
                        comp.editingMixerText = ch.label;
                        comp.repaint();
                        return;
                    }

                    // Mute [M]
                    const float btnY = box.getY() + 370.0f;
                    const juce::Rectangle<float> muteBtn(cx + 8.0f, btnY, 32.0f, 18.0f);
                    if (muteBtn.contains(worldPt))
                    {
                        ch.mute = !ch.mute;
                        if (mixerProc != nullptr) mixerProc->setChannelMute(i, ch.mute);
                        comp.pushUndoSnapshot();
                        comp.repaint();
                        return;
                    }

                    // Solo [S]
                    const juce::Rectangle<float> soloBtn(cx + 46.0f, btnY, 32.0f, 18.0f);
                    if (soloBtn.contains(worldPt))
                    {
                        ch.solo = !ch.solo;
                        if (mixerProc != nullptr) mixerProc->setChannelSolo(i, ch.solo);
                        comp.pushUndoSnapshot();
                        comp.repaint();
                        return;
                    }
                }
            }

            // Tasti e Interazioni per InstrumentNode / Utility / Tape Looper / Sequencer
            if (it->type == NodeType::InstrumentNode)
            {
                if (CanvasStage14Modules::isPhraseDirectorId(it->id))
                {
                    const juce::Rectangle<float> rightGrip(box.getRight() - 10.0f, box.getY() + 34.0f, 16.0f, box.getHeight() - 34.0f);
                    if (rightGrip.contains(worldPt))
                    {
                        comp.dragMode = MainComponent::DragMode::ResizePhraseNode;
                        comp.draggedNodeId = it->id;
                        comp.repaint();
                        return;
                    }
                }
                if (CanvasStage14Modules::handleMouseDownIfHandled(comp, *it, box, worldPt, e))
                    return;
                if (VocalSketchModuleUi::handleMouseDownIfHandled(comp, *it, worldPt))
                    return;
                if (SamplerModuleUi::isSingleSamplerId(it->id) && SamplerModuleUi::handleMouseDown(comp, *it, worldPt))
                    return;
                if (AudioTrackModuleUi::isVocalTrackId(it->id) && AudioTrackModuleUi::handleMouseDown(comp, *it, worldPt, e))
                    return;
                if (SamplerModuleUi::isFolderSamplerId(it->id) && SamplerModuleUi::handleFolderMouseDown(comp, *it, worldPt))
                    return;
                if (SamplerRackUi::handleMouseDownIfHandled(comp, *it, worldPt))
                    return;
                if (LibraryDeckUi::handleMouseDownIfHandled(comp, *it, worldPt))
                    return;
                if (MixingEffectsUi::handleMouseDownIfHandled(comp, *it, worldPt))
                    return;
                if (VisualModuleUi::handleMouseDownIfHandled(comp, *it, worldPt))
                    return;
                const juce::String clickedNodeId = it->id;
                auto notifyIfAlive = [&comp, &clickedNodeId]()
                {
                    const bool alive = std::any_of(comp.nodes.begin(), comp.nodes.end(),
                                                   [&](const CanvasNode& n) { return n.id == clickedNodeId; });
                    if (alive)
                        OnboardingController::notifyParamOrSeqEdited(comp, clickedNodeId);
                };
                if (BuddyBandUi::handleMouseDownIfHandled(comp, *it, worldPt, e))
                {
                    notifyIfAlive();
                    return;
                }
                if (RhythmSeqModuleUi::handleMouseDownIfHandled(comp, *it, worldPt, e))
                {
                    notifyIfAlive();
                    return;
                }
                if (WindModuleUi::handleMouseDownIfHandled(comp, *it, worldPt, e))
                {
                    notifyIfAlive();
                    return;
                }

                const bool isLfo = it->id.containsIgnoreCase("lfo") || it->id.containsIgnoreCase("mod_lfo");
                const bool isCircleSeq = it->id.containsIgnoreCase("circle-sequencer") || it->id.containsIgnoreCase("circle_seq");
                const bool isDrumGrid = it->id.containsIgnoreCase("drum-grid") || it->id.containsIgnoreCase("drum_grid");
                const bool isPianoRoll = it->id.containsIgnoreCase("piano-roll") || it->id.containsIgnoreCase("piano_roll");
                const bool isStepSeq = it->id.containsIgnoreCase("sequencer") && !isCircleSeq && !isDrumGrid && !isPianoRoll;
                const bool isBuddyBpm = it->id.startsWithIgnoreCase("buddy-bpm");
                if (isBuddyBpm)
                {
                    if (juce::Rectangle<float>(box.getRight() - 25.0f, box.getY() + 8.0f, 18.0f, 18.0f).contains(worldPt))
                    {
                        comp.deleteNode(it->id);
                        return;
                    }
                    const juce::Rectangle<float> leftArrow(box.getX() + 98.0f, box.getY() + 50.0f, 26.0f, 40.0f);
                    const juce::Rectangle<float> lcdScreen(box.getX() + 128.0f, box.getY() + 50.0f, 82.0f, 40.0f);
                    const juce::Rectangle<float> rightArrow(box.getX() + 214.0f, box.getY() + 50.0f, 26.0f, 40.0f);
                    float curBpm = 120.0f;
                    for (const auto& p : it->directParams) if (p.key == "bpm") { curBpm = p.value; break; }
                    if (leftArrow.contains(worldPt))
                    {
                        comp.editingBpmNodeId.clear();
                        const float delta = e.mods.isShiftDown() ? -5.0f : -1.0f;
                        const float newBpm = juce::jlimit(30.0f, 300.0f, curBpm + delta);
                        for (auto& p : it->directParams) if (p.key == "bpm") p.value = newBpm;
                        comp.audioEngine.setNodeBpm(it->id, newBpm);
                        for (const auto& c : comp.cables)
                        {
                            if (c.sourceNodeId == it->id && c.sourcePinId.startsWith("sync:bpm"))
                            {
                                comp.audioEngine.setNodeBpm(c.targetNodeId, newBpm);
                                for (auto& tn : comp.nodes)
                                {
                                    if (tn.id == c.targetNodeId)
                                    {
                                        for (auto& tp : tn.directParams) if (tp.key == "bpm") tp.value = newBpm;
                                        for (auto& tb : tn.innerBlocks) for (auto& tp : tb.params) if (tp.key == "bpm") tp.value = newBpm;
                                        break;
                                    }
                                }
                            }
                        }
                        comp.pushUndoSnapshot(); comp.repaint(); return;
                    }
                    if (rightArrow.contains(worldPt))
                    {
                        comp.editingBpmNodeId.clear();
                        const float delta = e.mods.isShiftDown() ? 5.0f : 1.0f;
                        const float newBpm = juce::jlimit(30.0f, 300.0f, curBpm + delta);
                        for (auto& p : it->directParams) if (p.key == "bpm") p.value = newBpm;
                        comp.audioEngine.setNodeBpm(it->id, newBpm);
                        for (const auto& c : comp.cables)
                        {
                            if (c.sourceNodeId == it->id && c.sourcePinId.startsWith("sync:bpm"))
                            {
                                comp.audioEngine.setNodeBpm(c.targetNodeId, newBpm);
                                for (auto& tn : comp.nodes)
                                {
                                    if (tn.id == c.targetNodeId)
                                    {
                                        for (auto& tp : tn.directParams) if (tp.key == "bpm") tp.value = newBpm;
                                        for (auto& tb : tn.innerBlocks) for (auto& tp : tb.params) if (tp.key == "bpm") tp.value = newBpm;
                                        break;
                                    }
                                }
                            }
                        }
                        comp.pushUndoSnapshot(); comp.repaint(); return;
                    }
                    if (lcdScreen.contains(worldPt))
                    {
                        comp.editingBpmNodeId = it->id;
                        comp.editingBpmText = juce::String(juce::roundToInt(curBpm));
                        comp.repaint(); return;
                    }
                    const juce::Rectangle<float> playBtn(box.getX() + 98.0f, box.getY() + 118.0f, 44.0f, 20.0f);
                    const juce::Rectangle<float> tapBtn(playBtn.getRight() + 4.0f, box.getY() + 118.0f, 44.0f, 20.0f);
                    const juce::Rectangle<float> rstBtn(tapBtn.getRight() + 4.0f, box.getY() + 118.0f, 44.0f, 20.0f);
                    if (playBtn.contains(worldPt))
                    {
                        for (const auto& gn : comp.audioEngine.getGraphNodesSnapshot())
                            if (gn->id == it->id)
                                if (auto* bNode = dynamic_cast<dsp::BuddyBpmNode*>(gn->processor.get()))
                                    bNode->setRunning(!bNode->isRunning());
                        comp.repaint(); return;
                    }
                    if (tapBtn.contains(worldPt))
                    {
                        float tapped = curBpm;
                        for (const auto& gn : comp.audioEngine.getGraphNodesSnapshot())
                            if (gn->id == it->id)
                                if (auto* bNode = dynamic_cast<dsp::BuddyBpmNode*>(gn->processor.get()))
                                {
                                    bNode->tapTempoFromUi(juce::Time::getMillisecondCounterHiRes());
                                    tapped = bNode->getBpm();
                                }
                        for (auto& p : it->directParams) if (p.key == "bpm") p.value = tapped;
                        comp.audioEngine.setNodeBpm(it->id, tapped);
                        for (const auto& c : comp.cables)
                        {
                            if (c.sourceNodeId == it->id && c.sourcePinId.startsWith("sync:bpm"))
                            {
                                comp.audioEngine.setNodeBpm(c.targetNodeId, tapped);
                                for (auto& tn : comp.nodes)
                                {
                                    if (tn.id == c.targetNodeId)
                                    {
                                        for (auto& tp : tn.directParams) if (tp.key == "bpm") tp.value = tapped;
                                        for (auto& tb : tn.innerBlocks) for (auto& tp : tb.params) if (tp.key == "bpm") tp.value = tapped;
                                        break;
                                    }
                                }
                            }
                        }
                        comp.repaint(); return;
                    }
                    if (rstBtn.contains(worldPt))
                    {
                        const auto snap = comp.audioEngine.getGraphNodesSnapshot();
                        for (const auto& gn : snap)
                            if (gn->id == it->id && gn->processor != nullptr)
                                gn->processor->rewindTransport();
                        for (const auto& c : comp.cables)
                        {
                            if (c.sourceNodeId == it->id)
                            {
                                for (const auto& gn : snap)
                                    if (gn->id == c.targetNodeId && gn->processor != nullptr)
                                        gn->processor->rewindTransport();
                            }
                        }
                        comp.repaint(); return;
                    }
                }

                const bool isBuddySteps = it->id.startsWithIgnoreCase("buddy-steps");
                if (isBuddySteps)
                {
                    if (juce::Rectangle<float>(box.getRight() - 25.0f, box.getY() + 8.0f, 18.0f, 18.0f).contains(worldPt))
                    {
                        comp.deleteNode(it->id);
                        return;
                    }
                    const juce::Rectangle<float> leftArrow(box.getX() + 98.0f, box.getY() + 50.0f, 26.0f, 40.0f);
                    const juce::Rectangle<float> lcdScreen(box.getX() + 128.0f, box.getY() + 50.0f, 82.0f, 40.0f);
                    const juce::Rectangle<float> rightArrow(box.getX() + 214.0f, box.getY() + 50.0f, 26.0f, 40.0f);
                    int curSteps = 16;
                    for (const auto& p : it->directParams) if (p.key == "steps") { curSteps = juce::roundToInt(p.value); break; }

                    auto applyStepsAndSync = [&](int newSteps)
                    {
                        comp.editingStepsNodeId.clear();
                        const int clamped = juce::jlimit(1, 64, newSteps);
                        for (auto& p : it->directParams) if (p.key == "steps") p.value = static_cast<float>(clamped);
                        comp.audioEngine.setNodeSteps(it->id, clamped);
                        for (const auto& c : comp.cables)
                        {
                            if (c.sourceNodeId == it->id && (c.sourcePinId == "sync:steps" || c.sourcePinId.startsWith("sync:step")))
                            {
                                comp.audioEngine.setNodeSteps(c.targetNodeId, clamped);
                                for (auto& tn : comp.nodes)
                                {
                                    if (tn.id == c.targetNodeId)
                                    {
                                        for (auto& tp : tn.directParams) if (tp.key == "steps" || tp.key == "length") tp.value = static_cast<float>(clamped);
                                        for (auto& tb : tn.innerBlocks) for (auto& tp : tb.params) if (tp.key == "steps" || tp.key == "length") tp.value = static_cast<float>(clamped);
                                        if (clamped <= 32) tn.drumPage = 0;
                                        CanvasGraphHelper::syncSequencerNodeWidthForSteps(tn, clamped);
                                        break;
                                    }
                                }
                            }
                        }
                        comp.pushUndoSnapshot(); comp.repaint();
                    };

                    if (leftArrow.contains(worldPt))
                    {
                        applyStepsAndSync(curSteps + (e.mods.isShiftDown() ? -4 : -1));
                        return;
                    }
                    if (rightArrow.contains(worldPt))
                    {
                        applyStepsAndSync(curSteps + (e.mods.isShiftDown() ? 4 : 1));
                        return;
                    }
                    if (lcdScreen.contains(worldPt))
                    {
                        comp.editingStepsNodeId = it->id;
                        comp.editingStepsText = juce::String(curSteps);
                        comp.repaint(); return;
                    }
                    static constexpr int kStepPresets[5] = { 4, 8, 12, 16, 32 };
                    for (int i = 0; i < 5; ++i)
                    {
                        const juce::Rectangle<float> pb(box.getX() + 98.0f + static_cast<float>(i) * 29.0f, box.getY() + 118.0f, 26.0f, 20.0f);
                        if (pb.contains(worldPt))
                        {
                            applyStepsAndSync(kStepPresets[i]);
                            return;
                        }
                    }
                }

                const bool isBuddyChord = it->id.startsWithIgnoreCase("buddy-chord");
                if (isBuddyChord)
                {
                    if (juce::Rectangle<float>(box.getRight() - 25.0f, box.getY() + 8.0f, 18.0f, 18.0f).contains(worldPt))
                    {
                        comp.deleteNode(it->id);
                        return;
                    }
                    const juce::Rectangle<float> leftArrow(box.getX() + 98.0f, box.getY() + 50.0f, 26.0f, 40.0f);
                    const juce::Rectangle<float> rightArrow(box.getX() + 214.0f, box.getY() + 50.0f, 26.0f, 40.0f);
                    int curRoot = 0, curType = 0;
                    for (const auto& p : it->directParams)
                    {
                        if (p.key == "root") curRoot = juce::jlimit(0, 11, juce::roundToInt(p.value));
                        else if (p.key == "type") curType = juce::jlimit(0, 7, juce::roundToInt(p.value));
                    }
                    if (leftArrow.contains(worldPt) || rightArrow.contains(worldPt))
                    {
                        const int delta = leftArrow.contains(worldPt) ? -1 : 1;
                        const int newType = (curType + delta + 8) % 8;
                        for (auto& p : it->directParams) if (p.key == "type") p.value = static_cast<float>(newType);
                        comp.audioEngine.setNodeChord(it->id, curRoot, newType);
                        comp.pushUndoSnapshot(); comp.repaint(); return;
                    }
                }

                const bool isBuddyMath = it->id.startsWithIgnoreCase("buddy-math");
                if (isBuddyMath)
                {
                    if (juce::Rectangle<float>(box.getRight() - 25.0f, box.getY() + 8.0f, 18.0f, 18.0f).contains(worldPt))
                    {
                        comp.deleteNode(it->id);
                        return;
                    }
                    const juce::Rectangle<float> opDropdown(box.getX() + 28.0f, box.getY() + 44.0f, 145.0f, 28.0f);
                    int curOp = 0;
                    for (const auto& p : it->directParams)
                        if (p.key == "op") curOp = juce::jlimit(0, 9, juce::roundToInt(p.value));

                    if (opDropdown.contains(worldPt))
                    {
                        juce::PopupMenu menu;
                        menu.addItem(1, "Addizione (A + B)",       true, curOp == 0);
                        menu.addItem(2, "Sottrazione (A - B)",     true, curOp == 1);
                        menu.addItem(3, "Moltiplicazione (A * B)", true, curOp == 2);
                        menu.addItem(4, "Divisione (A / B)",       true, curOp == 3);

                        juce::Component::SafePointer<MainComponent> safeComp(&comp);
                        const juce::String targetNodeId = it->id;
                        menu.showMenuAsync(juce::PopupMenu::Options(), [safeComp, targetNodeId](int choice)
                        {
                            if (choice <= 0 || safeComp == nullptr)
                                return;
                            const int newOp = juce::jlimit(0, 3, choice - 1);
                            for (auto& n : safeComp->nodes)
                            {
                                if (n.id == targetNodeId)
                                {
                                    for (auto& p : n.directParams)
                                        if (p.key == "op") p.value = static_cast<float>(newOp);
                                    break;
                                }
                            }
                            safeComp->audioEngine.setModulation(targetNodeId, "op", static_cast<float>(newOp));
                            safeComp->pushUndoSnapshot();
                            safeComp->repaint();
                        });
                        return;
                    }
                }

                const bool isBuddyInvert = it->id.startsWithIgnoreCase("buddy-invert");
                if (isBuddyInvert)
                {
                    if (juce::Rectangle<float>(box.getRight() - 25.0f, box.getY() + 8.0f, 18.0f, 18.0f).contains(worldPt))
                    {
                        comp.deleteNode(it->id);
                        return;
                    }
                    const juce::Rectangle<float> switchBox(box.getX() + 24.0f, box.getY() + 54.0f, box.getWidth() - 48.0f, 46.0f);
                    if (switchBox.contains(worldPt))
                    {
                        int curMode = 0;
                        for (auto& p : it->directParams)
                        {
                            if (p.key == "mode")
                            {
                                curMode = (p.value > 0.5f) ? 0 : 1;
                                p.value = static_cast<float>(curMode);
                                break;
                            }
                        }
                        comp.audioEngine.setModulation(it->id, "mode", static_cast<float>(curMode));
                        comp.pushUndoSnapshot(); comp.repaint(); return;
                    }
                }



                if (isLfo && juce::Rectangle<float>(box.getRight() - 48.0f, box.getY() + 8.0f, 18.0f, 18.0f).contains(worldPt))
                {
                    it->isBypassed = !it->isBypassed;
                    comp.syncAudioRoutes(); comp.repaint(); return;
                }

                if (CanvasGraphHelper::supportsTriggerModeSelector(it->id) &&
                    CanvasGraphHelper::getTriggerModePillBounds(box).contains(worldPt))
                {
                    it->triggerInResetMode = !it->triggerInResetMode;
                    comp.audioEngine.setNodeTriggerMode(it->id, it->triggerInResetMode);
                    comp.pushUndoSnapshot();
                    comp.repaint();
                    return;
                }

                if (isCircleSeq)
                {
                    const juce::Point<float> center(box.getX() + 115.0f, box.getY() + 155.0f);
                    static const float radii[] = { 90.0f, 68.0f, 48.0f, 28.0f };
                    const float ctrlX = std::max(box.getX() + 215.0f, box.getRight() - 102.0f);

                    for (const auto& gn : comp.audioEngine.getGraphNodesSnapshot())
                    {
                        if (gn->id == it->id)
                        {
                            if (auto* cs = dynamic_cast<dsp::CircleSequencerNode*>(gn->processor.get()))
                            {
                                // 1. Click sui tasti a destra: [-], [n pt], [+]
                                for (int r = 0; r < 4; ++r)
                                {
                                    const float y0 = box.getY() + 54.0f + static_cast<float>(r) * 48.0f;
                                    const juce::Rectangle<float> minusBtn(ctrlX, y0 + 18.0f, 18.0f, 19.0f);
                                    const juce::Rectangle<float> countBadge(ctrlX + 21.0f, y0 + 18.0f, 38.0f, 19.0f);
                                    const juce::Rectangle<float> plusBtn(ctrlX + 62.0f, y0 + 18.0f, 18.0f, 19.0f);

                                    if (plusBtn.contains(worldPt))
                                    {
                                        cs->addStep(r);
                                        comp.repaint();
                                        return;
                                    }
                                    if (minusBtn.contains(worldPt))
                                    {
                                        cs->removeStep(r);
                                        comp.repaint();
                                        return;
                                    }
                                    if (countBadge.contains(worldPt))
                                    {
                                        // Ciclo rapido preset poliritmici musicali: 2 -> 3 -> 4 -> 5 -> 6 -> 7 -> 8 -> 12 -> 16 -> 24 -> 32
                                        static constexpr int presets[] = { 2, 3, 4, 5, 6, 7, 8, 12, 16, 24, 32 };
                                        const int cur = cs->getRingSteps(r);
                                        int nextSteps = 4;
                                        for (size_t k = 0; k < sizeof(presets) / sizeof(presets[0]); ++k)
                                        {
                                            if (presets[k] > cur)
                                            {
                                                nextSteps = presets[k];
                                                break;
                                            }
                                        }
                                        cs->setRingSteps(r, nextSteps);
                                        comp.repaint();
                                        return;
                                    }
                                }

                                // 2. Controllo click sui punti esistenti dell'anello
                                for (int r = 0; r < 4; ++r)
                                {
                                    const float rad = radii[r];
                                    const int numSteps = cs->getRingSteps(r);
                                    for (int s = 0; s < numSteps; ++s)
                                    {
                                        const float a = (static_cast<float>(s) / static_cast<float>(numSteps)) * juce::MathConstants<float>::twoPi - juce::MathConstants<float>::halfPi;
                                        const float dotX = center.x + std::cos(a) * rad;
                                        const float dotY = center.y + std::sin(a) * rad;
                                        if (std::hypot(worldPt.x - dotX, worldPt.y - dotY) <= 10.0f)
                                        {
                                            cs->toggleStep(r, s);
                                            comp.repaint();
                                            return;
                                        }
                                    }
                                }

                                // 3. Click DIRETTO sulla circonferenza del cerchio per aggiungere un punto!
                                const float dx = worldPt.x - center.x;
                                const float dy = worldPt.y - center.y;
                                const float dist = std::hypot(dx, dy);

                                for (int r = 0; r < 4; ++r)
                                {
                                    const float rad = radii[r];
                                    if (std::abs(dist - rad) <= 12.0f)
                                    {
                                        // Calcola angolo normalizzato del click
                                        float angleRad = std::atan2(dy, dx) + juce::MathConstants<float>::halfPi;
                                        while (angleRad < 0.0f) angleRad += juce::MathConstants<float>::twoPi;
                                        while (angleRad >= juce::MathConstants<float>::twoPi) angleRad -= juce::MathConstants<float>::twoPi;
                                        const float phi = angleRad / juce::MathConstants<float>::twoPi;

                                        const int curSteps = cs->getRingSteps(r);
                                        if (curSteps < dsp::CircleSequencerNode::kMaxRingSteps)
                                        {
                                            const int newSteps = curSteps + 1;
                                            const int targetStep = juce::jlimit(0, newSteps - 1, static_cast<int>(std::round(phi * static_cast<float>(newSteps))) % newSteps);
                                            cs->addStep(r, targetStep);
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
                else if (isDrumGrid)
                {
                    const int activeSteps = juce::jlimit(1, 64, comp.audioEngine.getSequencerStepCountForNode(it->id));
                    const float startX = box.getX() + 52.0f;
                    const float startY = box.getY() + 48.0f;
                    const float cellW = (box.getWidth() - 95.0f) / static_cast<float>(activeSteps);
                    const float cellH = 24.0f;
                    for (int t = 0; t < 4; ++t)
                    {
                        const float cy = startY + static_cast<float>(t) * (cellH + 5.0f);
                        for (int s = 0; s < activeSteps; ++s)
                        {
                            const float cx = startX + static_cast<float>(s) * cellW;
                            juce::Rectangle<float> pad(cx + 1.0f, cy, cellW - 2.0f, cellH);
                            if (pad.contains(worldPt))
                            {
                                for (const auto& gn : comp.audioEngine.getGraphNodesSnapshot())
                                {
                                    if (gn->id == it->id)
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
                else if (isPianoRoll)
                {
                    const int activeSteps = juce::jlimit(1, 64, comp.audioEngine.getSequencerStepCountForNode(it->id));
                    const float startX = box.getX() + 34.0f;
                    const float startY = box.getY() + 46.0f;
                    const float gridW = box.getWidth() - 65.0f;
                    const float cellW = gridW / static_cast<float>(activeSteps);
                    const float cellH = 11.5f;
                    for (int r = 0; r < 12; ++r)
                    {
                        const int noteIdx = 11 - r;
                        const float ny = startY + static_cast<float>(r) * cellH;
                        for (int s = 0; s < activeSteps; ++s)
                        {
                            const float nx = startX + static_cast<float>(s) * cellW;
                            juce::Rectangle<float> cell(nx + 0.5f, ny + 0.5f, cellW - 1.0f, cellH - 1.0f);
                            if (cell.contains(worldPt))
                            {
                                for (const auto& gn : comp.audioEngine.getGraphNodesSnapshot())
                                {
                                    if (gn->id == it->id)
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
                else if (it->id.containsIgnoreCase("looper") || it->id.containsIgnoreCase("tape_loop"))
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
                else if (isStepSeq)
                {
                    // Fase 8.2: Step Sequencer (PLAY/STOP + 8 barre step cliccabili)
                    if (juce::Rectangle<float>(box.getX() + 12.0f, box.getY() + 42.0f, 84.0f, 20.0f).contains(worldPt))
                    {
                        comp.audioEngine.toggleSequencerPlay(it->id);
                        comp.repaint();
                        return;
                    }
                    const int numSteps = juce::jlimit(1, 64, comp.audioEngine.getSequencerStepCountForNode(it->id));
                    const float stepsX = box.getX() + 12.0f, stepsY = box.getY() + 66.0f, stepsW = box.getWidth() - 24.0f, stepsH = 48.0f;
                    const float gap = (numSteps > 8) ? 2.0f : 4.0f;
                    const float barW = (stepsW - static_cast<float>(numSteps - 1) * gap) / static_cast<float>(numSteps);
                    for (int s = 0; s < numSteps; ++s)
                    {
                        const float bx = stepsX + static_cast<float>(s) * (barW + gap);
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
                    const bool isCtTone = CanvasGraphHelper::supportsCt200ToneSelector(*it);
                    if (isCtTone)
                    {
                        const auto prevB = CanvasGraphHelper::getTonePrevButtonBounds(box);
                        const auto lcdB  = CanvasGraphHelper::getToneLcdBounds(box);
                        const auto nextB = CanvasGraphHelper::getToneNextButtonBounds(box);
                        const auto sf2B  = CanvasGraphHelper::getSf2LoadButtonBounds(box);
                        const juce::String nodeId = it->id;
                        const int lockedCatId = CanvasGraphHelper::getLockedCategoryId(*it);
                        auto& bank = mimo::dsp::MiMOSoundBank::instance();
                        const bool hasCustomSf2 = comp.audioEngine.isNodeUsingCustomSoundFont(nodeId);

                        int maxCount = mimo::dsp::ct200::kTotalTones;
                        if (hasCustomSf2)
                            maxCount = juce::jmax(1, comp.audioEngine.getNodeSoundFontPresetCount(nodeId));
                        else if (bank.isAvailable())
                        {
                            if (lockedCatId > 0)
                            {
                                if (const auto* cat = bank.findCategory(lockedCatId))
                                    maxCount = juce::jmax(1, static_cast<int>(cat->presets.size()));
                            }
                            else
                            {
                                maxCount = juce::jmax(1, bank.getTotalPresetCount());
                            }
                        }

                        if (prevB.contains(worldPt))
                        {
                            const int step = e.mods.isShiftDown() ? (maxCount >= 40 ? 10 : 4) : 1;
                            const int cur = it->toneNumber > 0 ? it->toneNumber : 1;
                            int nextTone = cur - step;
                            while (nextTone < 1) nextTone += maxCount;
                            comp.applyCt200ToneToNode(nodeId, nextTone, true, true);
                            return;
                        }
                        if (nextB.contains(worldPt))
                        {
                            const int step = e.mods.isShiftDown() ? (maxCount >= 40 ? 10 : 4) : 1;
                            const int cur = it->toneNumber > 0 ? it->toneNumber : 1;
                            const int nextTone = ((cur - 1 + step) % maxCount) + 1;
                            comp.applyCt200ToneToNode(nodeId, nextTone, true, true);
                            return;
                        }
                        if (sf2B.contains(worldPt))
                        {
                            if (e.mods.isRightButtonDown())
                            {
                                comp.pushUndoSnapshot();
                                comp.audioEngine.clearNodeSoundFont(nodeId);
                                it->sf2FilePath.clear();
                                comp.applyCt200ToneToNode(nodeId, it->toneNumber > 0 ? it->toneNumber : 1, false, false);
                            }
                            else
                            {
                                comp.openSoundFontPickerForNode(nodeId);
                            }
                            return;
                        }
                        if (lcdB.contains(worldPt))
                        {
                            juce::PopupMenu menu;
                            const int activeTone = juce::jlimit(1, maxCount, it->toneNumber > 0 ? it->toneNumber : 1);

                            if (hasCustomSf2)
                            {
                                const int customCnt = juce::jmax(1, maxCount);
                                menu.addSectionHeader("SoundFont Esterno (" + comp.audioEngine.getNodeSoundFontName(nodeId) + ")");
                                const int limit = juce::jmin(128, customCnt);
                                for (int i = 1; i <= limit; ++i)
                                {
                                    menu.addItem(1000 + i, "Preset #" + juce::String(i).paddedLeft('0', 2), true, i == activeTone);
                                }
                            }
                            else if (bank.isAvailable())
                            {
                                if (lockedCatId > 0)
                                {
                                    if (const auto* cat = bank.findCategory(lockedCatId))
                                    {
                                        menu.addSectionHeader(cat->name + " (" + juce::String(static_cast<int>(cat->presets.size())) + " Suoni)");
                                        for (size_t i = 0; i < cat->presets.size(); ++i)
                                        {
                                            const auto& pr = cat->presets[i];
                                            const int localNum = static_cast<int>(i) + 1;
                                            const juce::String label = "[" + juce::String(localNum).paddedLeft('0', 2) + "] " + pr.displayName;
                                            menu.addItem(1000 + localNum, label, true, localNum == activeTone);
                                        }
                                    }
                                }
                                else
                                {
                                    menu.addSectionHeader("ALL SOUND BANK (" + juce::String(bank.getCategoryCount())
                                        + " Categorie • " + juce::String(bank.getTotalPresetCount()) + " Suoni)");
                                    for (const auto& cat : bank.getCategories())
                                    {
                                        juce::PopupMenu catMenu;
                                        for (size_t i = 0; i < cat.presets.size(); ++i)
                                        {
                                            const auto& pr = cat.presets[i];
                                            const juce::String label = "[" + juce::String(static_cast<int>(i) + 1).paddedLeft('0', 2)
                                                + "] " + pr.displayName;
                                            catMenu.addItem(1000 + pr.globalIndex, label, true, pr.globalIndex == activeTone);
                                        }
                                        const juce::String catTitle = juce::String(cat.id).paddedLeft('0', 2) + ". "
                                            + cat.name + " (" + juce::String(static_cast<int>(cat.presets.size())) + ")";
                                        menu.addSubMenu(catTitle, catMenu);
                                    }
                                }
                            }
                            else
                            {
                                menu.addSectionHeader("Casio CT-S200 Sound Bank");
                                const auto& allTones = mimo::dsp::ct200::getAllTones();
                                for (const auto& cat : mimo::dsp::ct200::getCategories())
                                {
                                    juce::PopupMenu catMenu;
                                    for (const auto& t : allTones)
                                    {
                                        if (t.categoryId != cat.id)
                                            continue;
                                        const juce::String label = "[" + mimo::dsp::ct200::formatToneCode(t.toneNumber) + "] " + juce::String(t.name);
                                        catMenu.addItem(1000 + t.toneNumber, label, true, t.toneNumber == activeTone);
                                    }
                                    const juce::String catTitle = juce::String(cat.id).paddedLeft('0', 2) + ". " + juce::String(cat.name)
                                        + " (" + mimo::dsp::ct200::formatToneCode(cat.rangeStart) + "-" + mimo::dsp::ct200::formatToneCode(cat.rangeEnd) + ")";
                                    menu.addSubMenu(catTitle, catMenu);
                                }
                            }

                            menu.addSeparator();
                            menu.addItem(9001, "Carica SoundFont (.sf2) Esterno...");
                            if (hasCustomSf2)
                                menu.addItem(9002, "Torna al Banco MiMO (.sf2 Integrato)");

                            const auto scr = comp.worldToScreenRect(lcdB).toNearestInt();
                            const auto targetArea = comp.getScreenBounds().getTopLeft() + scr.getBottomLeft();
                            menu.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(
                                juce::Rectangle<int>(targetArea.x, targetArea.y, std::max(180, scr.getWidth()), 1)),
                                [safeComp = juce::Component::SafePointer<MainComponent>(&comp), nodeId, maxCount](int res)
                                {
                                    auto* c = safeComp.getComponent();
                                    if (c == nullptr || res <= 0)
                                        return;
                                    if (res == 9001)
                                    {
                                        c->openSoundFontPickerForNode(nodeId);
                                    }
                                    else if (res == 9002)
                                    {
                                        c->pushUndoSnapshot();
                                        c->audioEngine.clearNodeSoundFont(nodeId);
                                        for (auto& n : c->nodes)
                                            if (n.id == nodeId) { n.sf2FilePath.clear(); c->applyCt200ToneToNode(nodeId, n.toneNumber > 0 ? n.toneNumber : 1, false, false); break; }
                                    }
                                    else if (res >= 1001 && res <= 1000 + maxCount)
                                    {
                                        c->applyCt200ToneToNode(nodeId, res - 1000, true, true);
                                    }
                                });
                            return;
                        }
                    }
                    else if (PluginBridgeUi::isVst3Node(*it))
                    {
                        if (PluginBridgeUi::handleMouseDown(comp, *it, box, worldPt, e))
                            return;
                    }
                    else if (ScriptNodeUi::isLuaNode(*it))
                    {
                        if (ScriptNodeUi::handleMouseDown(comp, *it, box, worldPt, e))
                            return;
                    }

                    const bool isFullDrumKit = it->id.containsIgnoreCase("drum_analog") || it->id.containsIgnoreCase("drum-analog") ||
                                               (it->id.containsIgnoreCase("drum") && !it->id.containsIgnoreCase("drum_voice_") && !it->id.containsIgnoreCase("drum-voice-"));
                    const bool isWideLeft = isCtTone || PluginBridgeUi::isVst3Node(*it);
                    const float btnX = isFullDrumKit ? (box.getX() + 52.0f) : (isWideLeft ? (box.getX() + 42.0f) : (box.getX() + 38.0f));
                    const float noteBadgeW = 38.0f;
                    const float btnW = (isFullDrumKit ? (box.getWidth() - 84.0f) : (isWideLeft ? (box.getWidth() - 74.0f) : (box.getWidth() - 70.0f))) - (noteBadgeW + 4.0f);
                    const juce::Rectangle<float> testBtn(btnX, box.getY() + 36.0f, btnW, 18.0f);
                    const juce::Rectangle<float> noteBadge(testBtn.getRight() + 4.0f, box.getY() + 36.0f, noteBadgeW, 18.0f);

                    if (!ScriptNodeUi::isLuaNode(*it) && noteBadge.contains(worldPt))
                    {
                        // P.10: Selezione Nota Musicale Precisa per trigger e test
                        if (e.mods.isRightButtonDown())
                            it->targetNote = std::max(24, it->targetNote - 1);
                        else
                            it->targetNote = std::min(96, it->targetNote + 1);

                        comp.audioEngine.setTargetMidiNote(it->id, it->targetNote);
                        comp.pushUndoSnapshot();
                        comp.repaint();
                        return;
                    }

                    if (testBtn.contains(worldPt))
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
            comp.selectedGroupId.clear();
            if (e.mods.isShiftDown()) comp.toggleNodeSelection(it->id);
            else if (!comp.isNodeSelected(it->id)) comp.selectSingleNode(it->id);

            comp.bringNodeToFront(it->id);
            comp.selectedCableId.clear();
            comp.selectedCableIds.clear();
            comp.syncAudioRoutes();

            if (it->type != NodeType::RockPiCentral)
            {
                comp.hoveredAudioCableId.clear();
                comp.dragMode = MainComponent::DragMode::MoveNode;
                comp.draggedNodeId = it->id;
                comp.dragStartMouse = worldPt;
                comp.dragStartOffset = it->pos;
                comp.dragStartNodeOffsets.clear();
                for (const auto& n : comp.nodes)
                    if (comp.isNodeSelected(n.id))
                        comp.dragStartNodeOffsets[n.id] = n.pos;
                comp.dragStartGroupBoundsMap.clear();
                for (const auto& g : comp.groups)
                    comp.dragStartGroupBoundsMap[g.id] = g.bounds;
            }
            comp.repaint();
            return;
        }
    }

    // 6b. Click sullo sfondo vuoto interno di un Gruppo Espanso (seleziona & trascina Gruppo + Membri)
    if (TrackCardGroupUi::handleExpandedBodyMouseDown(comp, worldPt, e))
        return;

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
        if (!e.mods.isShiftDown())
        {
            comp.clearNodeSelection();
            comp.selectedCableIds.clear();
            comp.selectedGroupId.clear();
        }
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

    // V4.2.2: Doppio click reset per manopole / slider dei moduli .mimomod + EQ bands
    for (auto it = comp.nodes.rbegin(); it != comp.nodes.rend(); ++it)
    {
        if (MixingEffectsUi::handleDoubleClickIfHandled(comp, *it, worldPt))
            return;
        if (WindModuleUi::handleDoubleClickIfHandled(comp, *it, worldPt))
            return;
        if (BuddyBandUi::handleDoubleClickIfHandled(comp, *it, worldPt))
            return;
        if (it->mimoModId.isNotEmpty() && AutoModuleRenderer::handleDoubleClick(comp, *it, worldPt))
            return;
    }

    // Doppio click su una manopola del Mixer per resettarla al valore predefinito
    for (const auto& kh : comp.collectCanvasKnobs())
    {
        if (kh.blockId == "mixer" && kh.worldBounds.contains(worldPt))
        {
            for (auto& n : comp.nodes)
            {
                if (n.id != kh.nodeId) continue;
                if (kh.blockId == "mixer")
                {
                    if (kh.paramKey == "master")
                    {
                        if (!n.directParams.empty()) n.directParams[0].value = 1.0f;
                        comp.audioEngine.setModulation(n.id, "master", 1.0f / 1.5f);
                    }
                    else if (kh.paramKey.startsWith("ch"))
                    {
                        const int chIdx = kh.paramKey.substring(2).upToFirstOccurrenceOf(".", false, false).getIntValue() - 1;
                        const juce::String sub = kh.paramKey.fromFirstOccurrenceOf(".", false, false);
                        if (chIdx >= 0 && chIdx < static_cast<int>(n.mixerChannels.size()))
                        {
                            auto& ch = n.mixerChannels[static_cast<size_t>(chIdx)];
                            if (sub == "low")       { ch.eqLow = 0.0f;  comp.audioEngine.setModulation(n.id, kh.paramKey, 0.5f); }
                            else if (sub == "mid")  { ch.eqMid = 0.0f;  comp.audioEngine.setModulation(n.id, kh.paramKey, 0.5f); }
                            else if (sub == "high") { ch.eqHigh = 0.0f; comp.audioEngine.setModulation(n.id, kh.paramKey, 0.5f); }
                            else if (sub == "pan")  { ch.pan = 0.0f;    comp.audioEngine.setModulation(n.id, kh.paramKey, 0.5f); }
                            else if (sub == "vol")  { ch.volume = 1.0f; comp.audioEngine.setModulation(n.id, kh.paramKey, 1.0f / 1.5f); }
                        }
                    }
                    comp.pushUndoSnapshot();
                    comp.repaint();
                    return;
                }
                else
                {
                    bool resetDone = false;
                    for (auto& dp : n.directParams)
                    {
                        if (dp.key == kh.paramKey)
                        {
                            dp.value = dp.defaultVal;
                            comp.audioEngine.setModulation(n.id, dp.key, dp.getNormalized());
                            resetDone = true;
                            break;
                        }
                    }
                    if (!resetDone)
                    {
                        for (auto& blk : n.innerBlocks)
                        {
                            if (blk.id != kh.blockId && kh.blockId != "direct") continue;
                            for (auto& prm : blk.params)
                            {
                                if (prm.key == kh.paramKey)
                                {
                                    prm.value = prm.defaultVal;
                                    comp.audioEngine.setModulation(n.id, prm.key, prm.getNormalized());
                                    resetDone = true;
                                    break;
                                }
                            }
                            if (resetDone) break;
                        }
                    }
                    if (resetDone)
                    {
                        if (e.mods.isShiftDown() || e.mods.isAltDown())
                        {
                            // Digitazione numerica diretta (V4.7.4)
                            auto* aw = new juce::AlertWindow("Valore Parametro",
                                                             "Inserisci il valore numerico per " + kh.paramKey + ":",
                                                             juce::MessageBoxIconType::NoIcon);
                            float curVal = 0.0f;
                            for (const auto& dp : n.directParams) if (dp.key == kh.paramKey) curVal = dp.value;
                            aw->addTextEditor("val", juce::String(curVal, 2), "Valore:");
                            aw->addButton("OK", 1, juce::KeyPress(juce::KeyPress::returnKey));
                            aw->addButton("Annulla", 0, juce::KeyPress(juce::KeyPress::escapeKey));
                            const juce::String nId = n.id, bId = kh.blockId, pKey = kh.paramKey;
                            aw->enterModalState(true, juce::ModalCallbackFunction::create([&comp, aw, nId, bId, pKey](int res)
                            {
                                if (res == 1)
                                {
                                    const float typed = aw->getTextEditorContents("val").getFloatValue();
                                    for (auto& nd : comp.nodes)
                                    {
                                        if (nd.id != nId) continue;
                                        for (auto& dp : nd.directParams)
                                        {
                                            if (dp.key == pKey)
                                            {
                                                dp.value = juce::jlimit(dp.minVal, dp.maxVal, typed);
                                                comp.audioEngine.setModulation(nd.id, dp.key, dp.getNormalized());
                                            }
                                        }
                                        for (auto& blk : nd.innerBlocks)
                                        {
                                            if (blk.id != bId && bId != "direct") continue;
                                            for (auto& prm : blk.params)
                                            {
                                                if (prm.key == pKey)
                                                {
                                                    prm.value = juce::jlimit(prm.minVal, prm.maxVal, typed);
                                                    comp.audioEngine.setModulation(nd.id, prm.key, prm.getNormalized());
                                                }
                                            }
                                        }
                                    }
                                    comp.pushUndoSnapshot();
                                    comp.repaint();
                                }
                                delete aw;
                            }), true);
                            return;
                        }
                        comp.pushUndoSnapshot();
                        comp.repaint();
                        return;
                    }
                }
            }
        }
    }

    for (auto it = comp.nodes.rbegin(); it != comp.nodes.rend(); ++it)
    {
        const juce::Rectangle<float> box(it->pos.x, it->pos.y, it->size.x, it->size.y);
        if (box.contains(worldPt))
        {
            if (PluginBridgeUi::isVst3Node(*it))
            {
                const auto snap = comp.audioEngine.getVst3StatusSnapshot(it->id);
                if (snap.state == dsp::PluginBridgeState::Active && snap.hasEditor)
                    comp.openVst3EditorWindowForNode(it->id);
                else if (snap.state == dsp::PluginBridgeState::Empty || snap.state == dsp::PluginBridgeState::Error)
                    comp.openVst3PickerForNode(it->id);
            }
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
    if (!e.mods.isCtrlDown() && !e.mods.isCommandDown()
        && MixingEffectsUi::handleMouseWheelIfHandled(comp, comp.screenToWorld(e.position), wheel.deltaY))
        return;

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
    if (comp.isEditingSteps())
    {
        if (key == juce::KeyPress::returnKey)
        {
            const int newSteps = juce::jlimit(1, 64, comp.editingStepsText.getIntValue());
            const auto targetId = comp.editingStepsNodeId;
            comp.editingStepsNodeId.clear();
            comp.editingStepsText.clear();
            for (auto& n : comp.nodes)
            {
                if (n.id == targetId)
                {
                    for (auto& p : n.directParams) if (p.key == "steps") p.value = static_cast<float>(newSteps);
                    break;
                }
            }
            comp.audioEngine.setNodeSteps(targetId, newSteps);
            for (const auto& c : comp.cables)
            {
                if (c.sourceNodeId == targetId && c.sourcePinId.startsWith("sync:step"))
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
            comp.pushUndoSnapshot(); comp.repaint(); return true;
        }
        if (key == juce::KeyPress::escapeKey)
        {
            comp.editingStepsNodeId.clear(); comp.editingStepsText.clear(); comp.repaint(); return true;
        }
        if (key == juce::KeyPress::backspaceKey)
        {
            comp.editingStepsText = comp.editingStepsText.dropLastCharacters(1); comp.repaint(); return true;
        }
        const juce::juce_wchar ch = key.getTextCharacter();
        if (ch >= '0' && ch <= '9')
        {
            if (comp.editingStepsText.length() < 3)
            {
                comp.editingStepsText += ch; comp.repaint(); return true;
            }
        }
        return true;
    }

    if (comp.isEditingMixerChannel())
    {
        if (key == juce::KeyPress::returnKey)
        {
            const auto targetId = comp.editingMixerNodeId;
            const int chIdx = comp.editingMixerChannelIdx;
            const juce::String newLbl = comp.editingMixerText.trim();
            comp.editingMixerNodeId.clear();
            comp.editingMixerChannelIdx = -1;
            comp.editingMixerText.clear();
            for (auto& n : comp.nodes)
            {
                if (n.id == targetId && chIdx >= 0 && chIdx < static_cast<int>(n.mixerChannels.size()))
                {
                    n.mixerChannels[static_cast<size_t>(chIdx)].label = newLbl;
                    break;
                }
            }
            comp.pushUndoSnapshot(); comp.repaint(); return true;
        }
        if (key == juce::KeyPress::escapeKey)
        {
            comp.editingMixerNodeId.clear(); comp.editingMixerChannelIdx = -1; comp.editingMixerText.clear(); comp.repaint(); return true;
        }
        if (key == juce::KeyPress::backspaceKey)
        {
            comp.editingMixerText = comp.editingMixerText.dropLastCharacters(1); comp.repaint(); return true;
        }
        const juce::juce_wchar ch = key.getTextCharacter();
        if (ch >= 32 && ch < 127 && comp.editingMixerText.length() < 24)
        {
            comp.editingMixerText += ch; comp.repaint(); return true;
        }
        return true;
    }

    if (comp.isEditingGroup())
    {
        if (key == juce::KeyPress::returnKey)
        {
            const auto gid = comp.editingGroupId;
            const juce::String newName = comp.editingGroupText.trim();
            comp.editingGroupId.clear();
            comp.editingGroupText.clear();
            for (auto& grp : comp.groups)
            {
                if (grp.id == gid)
                {
                    grp.name = newName.isNotEmpty() ? newName : "Gruppo";
                    break;
                }
            }
            comp.pushUndoSnapshot(); comp.repaint(); return true;
        }
        if (key == juce::KeyPress::escapeKey)
        {
            comp.editingGroupId.clear(); comp.editingGroupText.clear(); comp.repaint(); return true;
        }
        if (key == juce::KeyPress::backspaceKey)
        {
            comp.editingGroupText = comp.editingGroupText.dropLastCharacters(1); comp.repaint(); return true;
        }
        const juce::juce_wchar ch = key.getTextCharacter();
        if (ch >= 32 && ch < 127 && comp.editingGroupText.length() < 30)
        {
            comp.editingGroupText += ch; comp.repaint(); return true;
        }
        return true;
    }

    if (comp.editingBpmNodeId.isNotEmpty())
    {
        if (key == juce::KeyPress::returnKey)
        {
            const float newBpm = juce::jlimit(30.0f, 300.0f, comp.editingBpmText.getFloatValue());
            const auto targetId = comp.editingBpmNodeId;
            comp.editingBpmNodeId.clear();
            comp.editingBpmText.clear();
            for (auto& n : comp.nodes)
            {
                if (n.id == targetId)
                {
                    for (auto& p : n.directParams) if (p.key == "bpm") p.value = newBpm;
                    break;
                }
            }
            comp.audioEngine.setNodeBpm(targetId, newBpm);
            for (const auto& c : comp.cables)
            {
                if (c.sourceNodeId == targetId && c.sourcePinId.startsWith("sync:bpm"))
                {
                    comp.audioEngine.setNodeBpm(c.targetNodeId, newBpm);
                    for (auto& tn : comp.nodes)
                    {
                        if (tn.id == c.targetNodeId)
                        {
                            for (auto& tp : tn.directParams) if (tp.key == "bpm") tp.value = newBpm;
                            for (auto& tb : tn.innerBlocks) for (auto& tp : tb.params) if (tp.key == "bpm") tp.value = newBpm;
                            break;
                        }
                    }
                }
            }
            comp.pushUndoSnapshot(); comp.repaint(); return true;
        }
        if (key == juce::KeyPress::escapeKey)
        {
            comp.editingBpmNodeId.clear(); comp.editingBpmText.clear(); comp.repaint(); return true;
        }
        if (key == juce::KeyPress::backspaceKey)
        {
            comp.editingBpmText = comp.editingBpmText.dropLastCharacters(1); comp.repaint(); return true;
        }
        const juce::juce_wchar ch = key.getTextCharacter();
        if ((ch >= '0' && ch <= '9') || ch == '.')
        {
            if (comp.editingBpmText.length() < 5)
            {
                comp.editingBpmText += ch; comp.repaint(); return true;
            }
        }
        return true;
    }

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

    // Scorciatoie Studio-only (non mutare nodi se l'utente è nel tab Live)
    if (comp.activeTab == ActiveTab::Studio)
    {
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
        if (code == 'G' || code == 'g')
        {
            if (key.getModifiers().isShiftDown())
            {
                // Standard UX 1.7: Ctrl+Shift+G scioglie il gruppo in modo non distruttivo
                juce::String targetGrpId = comp.selectedGroupId;
                if (targetGrpId.isEmpty() && comp.selectedNodeId.isNotEmpty())
                    if (auto* g = TrackCardGroupUi::findGroupForNode(comp, comp.selectedNodeId))
                        targetGrpId = g->id;
                if (targetGrpId.isNotEmpty())
                {
                    TrackCardGroupUi::ungroup(comp, targetGrpId);
                    return true;
                }
                return false;
            }

            // P.9 + Standard UX 1.7: Shortcut Ctrl+G per raggruppare i nodi selezionati (senza duplicare membership)
            std::vector<juce::String> targetIds = comp.selectedNodeIds;
            if (targetIds.empty() && comp.selectedNodeId.isNotEmpty())
                targetIds.push_back(comp.selectedNodeId);

            if (!targetIds.empty())
            {
                float minX = 1e9f, minY = 1e9f, maxX = -1e9f, maxY = -1e9f;
                bool foundAny = false;
                for (const auto& nid : targetIds)
                {
                    for (const auto& n : comp.nodes)
                    {
                        if (n.id == nid)
                        {
                            minX = std::min(minX, n.pos.x);
                            minY = std::min(minY, n.pos.y);
                            maxX = std::max(maxX, n.pos.x + n.size.x);
                            maxY = std::max(maxY, n.pos.y + n.size.y);
                            foundAny = true;
                            break;
                        }
                    }
                }

                if (foundAny)
                {
                    for (const auto& nid : targetIds)
                        TrackCardGroupUi::removeNodeFromAllGroups(comp, nid);

                    CanvasGroup grp;
                    grp.id = "grp-" + juce::String(juce::Time::getMillisecondCounter()) + "-" + juce::String(rand() % 1000);
                    grp.name = "Gruppo " + juce::String(comp.groups.size() + 1);
                    grp.bounds = juce::Rectangle<float>(minX - 24.0f, minY - 36.0f, std::max(180.0f, (maxX - minX) + 48.0f), std::max(110.0f, (maxY - minY) + 60.0f));
                    grp.expandedBounds = grp.bounds;
                    static const juce::Colour grpCols[] = { MiMOLookAndFeel::crayonOchre, MiMOLookAndFeel::crayonLilac, MiMOLookAndFeel::crayonSage, MiMOLookAndFeel::crayonCyan };
                    grp.colour = grpCols[comp.groups.size() % 4];
                    grp.crayonColour = grp.colour;
                    grp.nodeIds = targetIds;
                    grp.memberNodeIds = targetIds;
                    comp.groups.push_back(grp);
                    comp.selectedGroupId = grp.id;
                    comp.pushUndoSnapshot();
                    comp.repaint();
                    return true;
                }
            }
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

    // V4.7.4: Confronto rapido A/B su Strumento o Effetto selezionato (tasto 'B')
    if (!key.getModifiers().isCtrlDown() && !key.getModifiers().isCommandDown() && (key.getKeyCode() == 'B' || key.getKeyCode() == 'b'))
    {
        for (auto& n : comp.nodes)
        {
            if ((n.id == comp.selectedNodeId || comp.isNodeSelected(n.id))
                && (n.type == NodeType::InstrumentNode || n.type == NodeType::NestedEffect))
            {
                if (!n.hasAbSnapshot)
                {
                    n.abAltDirectParams = n.directParams;
                    n.abAltInnerBlocks = n.innerBlocks;
                    n.hasAbSnapshot = true;
                    n.abSlotBActive = true;
                    comp.showProjectToast(n.label + ": Slot B salvato (Premi B per A/B)");
                }
                else
                {
                    std::swap(n.directParams, n.abAltDirectParams);
                    std::swap(n.innerBlocks, n.abAltInnerBlocks);
                    n.abSlotBActive = !n.abSlotBActive;
                    for (const auto& dp : n.directParams)
                        comp.audioEngine.setModulation(n.id, dp.key, dp.getNormalized());
                    for (const auto& blk : n.innerBlocks)
                        for (const auto& prm : blk.params)
                            comp.audioEngine.setModulation(n.id, prm.key, prm.getNormalized());
                    comp.showProjectToast(n.label + (n.abSlotBActive ? ": Confronto B" : ": Confronto A"));
                }
                comp.pushUndoSnapshot();
                comp.repaint();
                return true;
            }
        }
    }
    } // fine blocco Studio-only

    if (key.getTextCharacter() == 'l' || key.getTextCharacter() == 'L') { comp.colorLegendModalOpen = !comp.colorLegendModalOpen; comp.settingsOpen = false; comp.repaint(); return true; }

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

    if (key == juce::KeyPress::F2Key && comp.selectedGroupId.isNotEmpty())
    {
        for (const auto& g : comp.groups)
        {
            if (g.id == comp.selectedGroupId)
            {
                comp.editingGroupId = g.id;
                comp.editingGroupText = g.name;
                comp.repaint();
                return true;
            }
        }
    }

    // Eliminazione nodo, cavo o pin con tasto CANC (Delete o Backspace)
    if (comp.activeTab == ActiveTab::Studio && (key == juce::KeyPress::deleteKey || key == juce::KeyPress::backspaceKey))
    {
        const bool hasCables = comp.selectedCableId.isNotEmpty() || !comp.selectedCableIds.empty();
        const bool hasNodes  = !comp.selectedNodeIds.empty() || comp.selectedNodeId.isNotEmpty();

        if (!hasCables && !hasNodes && comp.selectedGroupId.isNotEmpty())
        {
            TrackCardGroupUi::ungroup(comp, comp.selectedGroupId);
            return true;
        }

        if (hasCables || hasNodes)
        {
            comp.pushUndoSnapshot();
            if (hasCables)
            {
                comp.cables.erase(std::remove_if(comp.cables.begin(), comp.cables.end(),
                    [&](const CanvasCable& c) { return comp.isCableSelected(c.id); }), comp.cables.end());
                comp.selectedCableId.clear();
                comp.selectedCableIds.clear();
            }
            if (!comp.selectedNodeIds.empty())
            {
                for (const auto& nid : comp.selectedNodeIds) comp.deleteNode(nid);
                comp.clearNodeSelection();
            }
            else if (comp.selectedNodeId.isNotEmpty())
            {
                comp.deleteNode(comp.selectedNodeId);
            }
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
    }

    if (key == juce::KeyPress::escapeKey)
    {
        if (comp.libraryWizardOpen) { comp.libraryWizardOpen = false; comp.repaint(); return true; }
        if (comp.libraryModalOpen) { comp.libraryModalOpen = false; comp.repaint(); return true; }
        if (comp.colorLegendModalOpen) { comp.colorLegendModalOpen = false; comp.repaint(); return true; }
        if (comp.shortcutsModalOpen) { comp.shortcutsModalOpen = false; comp.repaint(); return true; }
        if (comp.visionFullMonitorOpen) { comp.visionFullMonitorOpen = false; comp.repaint(); return true; }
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
        if (comp.selectedNodeId.isNotEmpty() || !comp.selectedNodeIds.empty() || comp.selectedCableId.isNotEmpty() || !comp.selectedCableIds.empty() || comp.selectedPinNodeId.isNotEmpty())
        {
            comp.clearNodeSelection();
            comp.selectedCableId.clear();
            comp.selectedCableIds.clear();
            comp.selectedPinNodeId.clear(); comp.selectedPinId.clear();
            comp.syncAudioRoutes(); comp.repaint(); return true;
        }
    }

    return false;
}

} // namespace mimo
