#include "CanvasAnimation.h"
#include "BuddyBandUi.h"
#include "CanvasLayoutSolver.h"
#include "MainComponent.h"
#include "MiMOLookAndFeel.h"
#include "QwertyKeyboardController.h"
#include "../Data/SongProjectManager.h"
#include "../Audio/Modules/Instruments/MiMOSoundBank.h"
#include <cmath>
#include <algorithm>
#include <unordered_map>

namespace mimo
{

namespace
{
juce::String describeModSource(const CanvasNode* srcNode, const juce::String& pinId)
{
    if (srcNode == nullptr)
        return {};
    if (srcNode->isHandVisionNode())
    {
        if (pinId == "mod:dx_x" || pinId == "mod:x") return "Mano DX (X)";
        if (pinId == "mod:dx_y" || pinId == "mod:y") return "Mano DX (Y)";
        if (pinId == "mod:dx_z" || pinId == "mod:z" || pinId == "mod:mot") return "Mano DX (Z)";
        if (pinId == "mod:dx_fist" || pinId == "mod:fist") return "Mano DX (Pugno)";
        if (pinId == "mod:dx_tilt" || pinId == "mod:tilt") return "Mano DX (Tilt)";
        if (pinId == "mod:sx_x") return "Mano SX (X)";
        if (pinId == "mod:sx_y") return "Mano SX (Y)";
        if (pinId == "mod:sx_z") return "Mano SX (Z)";
        if (pinId == "mod:sx_fist") return "Mano SX (Pugno)";
        if (pinId == "mod:sx_tilt") return "Mano SX (Tilt)";
        if (pinId.startsWith("mod:sx_")) return "Mano SX (" + pinId.substring(7) + ")";
        if (pinId.startsWith("mod:dx_")) return "Mano DX (" + pinId.substring(7) + ")";
        return "Mani 3D";
    }
    return srcNode->label.isNotEmpty() ? srcNode->label : srcNode->id;
}
} // namespace

void CanvasAnimation::updateModulations(MainComponent& comp, bool& needsRepaint)
{
    if (comp.dragMode == MainComponent::DragMode::TurnKnob || comp.dragMode == MainComponent::DragMode::TurnInnerKnob)
        return;
    if (comp.activeTab == MainComponent::ActiveTab::Timeline && !comp.audioEngine.getGlobalTransport().isRecording())
        return;

    bool anyModCable = false;
    for (const auto& c : comp.cables)
    {
        if (c.isModulation)
        {
            anyModCable = true;
            break;
        }
    }
    if (!anyModCable)
    {
        if (comp.eyeServer != nullptr)
        {
            const bool allowDirect3D = !(comp.activeTab == MainComponent::ActiveTab::Timeline
                                         && !comp.audioEngine.getGlobalTransport().getSnapshot().recording);
            comp.eyeServer->configureDirectAudioModHost(&comp.audioEngine, &comp.synthFilterCutoffHz);
            comp.eyeServer->updateDirectAudioModRoutes(
                {}, allowDirect3D && comp.isHandEnabled(false),
                comp.isGroupEnabled("eye_dx_palm"), comp.isGroupEnabled("eye_dx_fingers"),
                comp.isGroupEnabled("eye_sx_palm"), comp.isGroupEnabled("eye_sx_fingers"));
        }
        return;
    }

    std::vector<DirectVisionModRoute> directModRoutes;
    const auto trDirectSnap = comp.audioEngine.getGlobalTransport().getSnapshot();
    const bool timelineGhostActive = (comp.activeTab == MainComponent::ActiveTab::Timeline || comp.timeline.ghostHandsEnabled)
                                     && trDirectSnap.playing && !trDirectSnap.recording;

    auto mapHandModPin = [](const juce::String& pin, DirectVisionModRoute::SourceKind& outKind) -> bool
    {
        using K = DirectVisionModRoute::SourceKind;
        if      (pin == "mod:dx_x" || pin == "mod:x")                          { outKind = K::DxPalmX;  return true; }
        else if (pin == "mod:dx_y" || pin == "mod:y")                          { outKind = K::DxPalmY;  return true; }
        else if (pin == "mod:dx_z" || pin == "mod:z" || pin == "mod:mot")      { outKind = K::DxPalmZ;  return true; }
        else if (pin == "mod:dx_fist" || pin == "mod:fist")                    { outKind = K::DxFist;   return true; }
        else if (pin == "mod:dx_tilt" || pin == "mod:tilt")                    { outKind = K::DxTilt;   return true; }
        else if (pin == "mod:dx_thumb" || pin == "mod:thumb")                  { outKind = K::DxFlex0;  return true; }
        else if (pin == "mod:dx_idx" || pin == "mod:idx")                      { outKind = K::DxFlex1;  return true; }
        else if (pin == "mod:dx_mid" || pin == "mod:mid")                      { outKind = K::DxFlex2;  return true; }
        else if (pin == "mod:dx_rng" || pin == "mod:rng")                      { outKind = K::DxFlex3;  return true; }
        else if (pin == "mod:dx_pky" || pin == "mod:pky")                      { outKind = K::DxFlex4;  return true; }
        else if (pin == "mod:pinch_idx" || pin == "mod:dx_pinch_idx")          { outKind = K::DxPinch0; return true; }
        else if (pin == "mod:pinch_mid" || pin == "mod:dx_pinch_mid")          { outKind = K::DxPinch1; return true; }
        else if (pin == "mod:pinch_rng" || pin == "mod:dx_pinch_rng")          { outKind = K::DxPinch2; return true; }
        else if (pin == "mod:pinch_pky" || pin == "mod:dx_pinch_pky")          { outKind = K::DxPinch3; return true; }
        else if (pin == "mod:sx_x")                                            { outKind = K::SxPalmX;  return true; }
        else if (pin == "mod:sx_y")                                            { outKind = K::SxPalmY;  return true; }
        else if (pin == "mod:sx_z")                                            { outKind = K::SxPalmZ;  return true; }
        else if (pin == "mod:sx_fist")                                         { outKind = K::SxFist;   return true; }
        else if (pin == "mod:sx_tilt")                                         { outKind = K::SxTilt;   return true; }
        else if (pin == "mod:sx_thumb")                                        { outKind = K::SxFlex0;  return true; }
        else if (pin == "mod:sx_idx")                                          { outKind = K::SxFlex1;  return true; }
        else if (pin == "mod:sx_mid")                                          { outKind = K::SxFlex2;  return true; }
        else if (pin == "mod:sx_rng")                                          { outKind = K::SxFlex3;  return true; }
        else if (pin == "mod:sx_pky")                                          { outKind = K::SxFlex4;  return true; }
        else if (pin == "mod:sx_pinch_idx")                                    { outKind = K::SxPinch0; return true; }
        else if (pin == "mod:sx_pinch_mid")                                    { outKind = K::SxPinch1; return true; }
        else if (pin == "mod:sx_pinch_rng")                                    { outKind = K::SxPinch2; return true; }
        else if (pin == "mod:sx_pinch_pky")                                    { outKind = K::SxPinch3; return true; }
        return false;
    };

    // 3 quick passes so chained CV nodes (e.g. Eye -> Buddy Math -> Buddy Invert -> Synth) propagate with zero lag
    for (int pass = 0; pass < 3; ++pass)
    {

    for (const auto& c : comp.cables)
    {
        const bool isValidModTarget = c.targetPinId.startsWith("param:") ||
                                      c.targetPinId == "inst:tone" ||
                                      c.targetPinId.startsWith("mod:") ||
                                      c.targetPinId.startsWith("cv:");
        if (!c.isModulation || !isValidModTarget)
            continue;

        float modVal = -1.0f;
        float dspMod = -1.0f;

        const CanvasNode* srcNode = nullptr;
        for (const auto& n : comp.nodes)
        {
            if (n.id == c.sourceNodeId)
            {
                srcNode = &n;
                break;
            }
        }

        // Registra la rotta continua mani sul thread real-time 250 Hz (zero blocco da carico GUI!)
        if (pass == 0 && srcNode != nullptr && srcNode->isHandVisionNode() && comp.isPinEnabled(srcNode->id, c.sourcePinId))
        {
            DirectVisionModRoute::SourceKind kind {};
            if (mapHandModPin(c.sourcePinId, kind))
            {
                const bool isSxPin = (static_cast<uint8_t>(kind) >= static_cast<uint8_t>(DirectVisionModRoute::SourceKind::SxPalmX));
                if (comp.isHandEnabled(isSxPin))
                {
                    DirectVisionModRoute route;
                    route.source = kind;
                    route.targetNodeId = c.targetNodeId;
                    if (c.targetPinId == "inst:tone")
                    {
                        const bool ghosted = timelineGhostActive && comp.timeline.ghostVisualStates.count(
                            mimo::data::TimelineProject::makeGhostKey(c.targetNodeId, "tone")) > 0;
                        if (!ghosted)
                        {
                            route.isDirectToneCutoff = true;
                            directModRoutes.push_back(std::move(route));
                        }
                    }
                    else if (c.targetPinId == "mod:in" || c.targetPinId == "mod:var" || c.targetPinId == "mod:swing" || c.targetPinId == "mod:style")
                    {
                        route.targetParamKey = c.targetPinId;
                        directModRoutes.push_back(std::move(route));
                    }
                    else if (c.targetPinId == "mod:a" || c.targetPinId == "mod:b" || c.targetPinId == "mod:c"
                             || c.targetPinId == "mod:hand1" || c.targetPinId == "mod:hand2")
                    {
                        route.targetParamKey = c.targetPinId.fromFirstOccurrenceOf("mod:", false, false);
                        directModRoutes.push_back(std::move(route));
                    }
                    else if (c.targetPinId == "midi:in" || c.targetPinId == "cv:pitch")
                    {
                        route.targetParamKey = "pitch";
                        directModRoutes.push_back(std::move(route));
                    }
                    else if (c.targetPinId.startsWith("param:"))
                    {
                        const auto pSpec = c.targetPinId.fromFirstOccurrenceOf("param:", false, false);
                        const juce::String pKey = pSpec.contains(".") ? pSpec.fromFirstOccurrenceOf(".", false, false) : pSpec;
                        const bool isDiscreteUi = (pKey == "steps" || pKey == "bpm" || pKey == "root" || pKey == "type" || pKey == "program" || pKey == "bank");
                        const bool ghosted = timelineGhostActive && comp.timeline.ghostVisualStates.count(
                            mimo::data::TimelineProject::makeGhostKey(c.targetNodeId, pKey)) > 0;
                        if (!isDiscreteUi && !ghosted && pKey.isNotEmpty())
                        {
                            route.targetParamKey = pKey;
                            directModRoutes.push_back(std::move(route));
                        }
                    }
                }
            }
        }

        if (srcNode != nullptr && (srcNode->isAnyVisionNode() ||
                                   srcNode->isIntegratedMic || srcNode->id == "hw-mic" || srcNode->id == "hw-drum" ||
                                   srcNode->id.startsWith("hw-midi-keyboard") || srcNode->id.startsWith("hw-midi-controller")))
        {
            if ((srcNode->isIntegratedMic || srcNode->id == "hw-mic") && comp.isMicRecording)
            {
                if (c.sourcePinId == "mod:vel")
                    modVal = comp.realMicVelocity.load();
                else if (c.sourcePinId == "mod:press")
                    modVal = comp.realMicLevel.load();
                else if (c.sourcePinId == "mod:pitch" || c.sourcePinId == "cv:pitch")
                    modVal = comp.micDetectedPitchCv.load();
                else if (c.sourcePinId == "mod:env" || c.sourcePinId == "mod:envelope")
                    modVal = comp.micDynamicEnvelope.load();
                else if (c.sourcePinId == "mod:gate")
                    modVal = (comp.realMicLevel.load() >= comp.micThresholdAtomic.load()) ? 1.0f : 0.0f;
            }
            else if (srcNode->id == "hw-drum")
            {
                if (c.sourcePinId == "mod:vel" || c.sourcePinId.startsWith("mod:piezo_vel_"))
                    modVal = comp.synthHitVelocity.load();
            }
            else if (srcNode->id.startsWith("hw-midi-keyboard"))
            {
                const float kbdPitch = (srcNode->directParams.size() >= 2) ? srcNode->directParams[1].value : 0.50f;
                const float kbdVel   = (srcNode->directParams.size() >= 3) ? srcNode->directParams[2].value : 0.85f;
                if (c.sourcePinId == "cv:pitch" || c.sourcePinId == "mod:pitch" || c.sourcePinId == "note:out")
                    modVal = kbdPitch;
                else if (c.sourcePinId == "mod:vel")
                    modVal = kbdVel;
                else if (c.sourcePinId == "mod:gate")
                {
                    const float dspGate = comp.audioEngine.getNodeModulationValue(srcNode->id, "mod:gate");
                    modVal = (dspGate >= 0.0f) ? dspGate : 0.0f;
                }
            }
            else if (srcNode->id.startsWith("hw-midi-controller"))
            {
                for (int i = 0; i < 4; ++i)
                {
                    if (c.sourcePinId == "mod:cc" + juce::String(i + 1))
                    {
                        if (i < static_cast<int>(srcNode->directParams.size()))
                            modVal = srcNode->directParams[static_cast<size_t>(i)].getNormalized();
                        break;
                    }
                }
            }
            else if (srcNode->isAnyVisionNode() && !comp.isPinEnabled(srcNode->id, c.sourcePinId))
            {
                modVal = -1.0f;
            }
            else if (srcNode->isHandVisionNode())
            {
                const bool dxOn = comp.isHandEnabled(false);
                const bool sxOn = comp.isHandEnabled(true);

                // Strict DX/SX identity lock: DX pins read exclusively hasHand (Right slot),
                // SX pins read exclusively hasSecondaryHand (Left slot) with zero cross-hand substitution.
                const bool hasDx = comp.latestEyeState.hasHand;
                const bool hasSx = comp.latestEyeState.hasSecondaryHand;
                const bool handsAiReady = (comp.eyeServer != nullptr && comp.eyeServer->isHandsModelReady());

                if (hasDx || hasSx)
                {
                    if (dxOn && hasDx)
                    {
                        if (c.sourcePinId == "mod:dx_x" || c.sourcePinId == "mod:x")
                            modVal = comp.isGroupEnabled("eye_dx_palm") ? comp.latestEyeState.palmX : -1.0f;
                        else if (c.sourcePinId == "mod:dx_y" || c.sourcePinId == "mod:y")
                            modVal = comp.isGroupEnabled("eye_dx_palm") ? comp.latestEyeState.palmY : -1.0f;
                        else if (c.sourcePinId == "mod:dx_z" || c.sourcePinId == "mod:z" || c.sourcePinId == "mod:mot")
                            modVal = comp.isGroupEnabled("eye_dx_palm") ? comp.latestEyeState.palmZ : -1.0f;
                        else if (c.sourcePinId == "mod:dx_fist" || c.sourcePinId == "mod:fist")
                            modVal = comp.isGroupEnabled("eye_dx_palm") ? comp.latestEyeState.fist : -1.0f;
                        else if (c.sourcePinId == "mod:dx_tilt" || c.sourcePinId == "mod:tilt")
                            modVal = comp.isGroupEnabled("eye_dx_palm") ? comp.latestEyeState.handTilt : -1.0f;
                        else if (c.sourcePinId == "mod:dx_thumb" || c.sourcePinId == "mod:thumb")
                            modVal = comp.isGroupEnabled("eye_dx_fingers") ? comp.latestEyeState.fingerFlex[0] : -1.0f;
                        else if (c.sourcePinId == "mod:dx_idx" || c.sourcePinId == "mod:idx")
                            modVal = comp.isGroupEnabled("eye_dx_fingers") ? comp.latestEyeState.fingerFlex[1] : -1.0f;
                        else if (c.sourcePinId == "mod:dx_mid" || c.sourcePinId == "mod:mid")
                            modVal = comp.isGroupEnabled("eye_dx_fingers") ? comp.latestEyeState.fingerFlex[2] : -1.0f;
                        else if (c.sourcePinId == "mod:dx_rng" || c.sourcePinId == "mod:rng")
                            modVal = comp.isGroupEnabled("eye_dx_fingers") ? comp.latestEyeState.fingerFlex[3] : -1.0f;
                        else if (c.sourcePinId == "mod:dx_pky" || c.sourcePinId == "mod:pky")
                            modVal = comp.isGroupEnabled("eye_dx_fingers") ? comp.latestEyeState.fingerFlex[4] : -1.0f;
                        else if (c.sourcePinId == "mod:pinch_idx" || c.sourcePinId == "mod:dx_pinch_idx")
                            modVal = comp.isGroupEnabled("eye_dx_fingers") ? comp.latestEyeState.pinches[0] : -1.0f;
                        else if (c.sourcePinId == "mod:pinch_mid" || c.sourcePinId == "mod:dx_pinch_mid")
                            modVal = comp.isGroupEnabled("eye_dx_fingers") ? comp.latestEyeState.pinches[1] : -1.0f;
                        else if (c.sourcePinId == "mod:pinch_rng" || c.sourcePinId == "mod:dx_pinch_rng")
                            modVal = comp.isGroupEnabled("eye_dx_fingers") ? comp.latestEyeState.pinches[2] : -1.0f;
                        else if (c.sourcePinId == "mod:pinch_pky" || c.sourcePinId == "mod:dx_pinch_pky")
                            modVal = comp.isGroupEnabled("eye_dx_fingers") ? comp.latestEyeState.pinches[3] : -1.0f;
                    }

                    if (sxOn && hasSx && modVal < 0.0f)
                    {
                        if (c.sourcePinId == "mod:sx_x")
                            modVal = comp.isGroupEnabled("eye_sx_palm") ? comp.latestEyeState.secondaryPalmX : -1.0f;
                        else if (c.sourcePinId == "mod:sx_y")
                            modVal = comp.isGroupEnabled("eye_sx_palm") ? comp.latestEyeState.secondaryPalmY : -1.0f;
                        else if (c.sourcePinId == "mod:sx_z")
                            modVal = comp.isGroupEnabled("eye_sx_palm") ? comp.latestEyeState.secondaryPalmZ : -1.0f;
                        else if (c.sourcePinId == "mod:sx_fist")
                            modVal = comp.isGroupEnabled("eye_sx_palm") ? comp.latestEyeState.secondaryFist : -1.0f;
                        else if (c.sourcePinId == "mod:sx_tilt")
                            modVal = comp.isGroupEnabled("eye_sx_palm") ? comp.latestEyeState.secondaryHandTilt : -1.0f;
                        else if (c.sourcePinId == "mod:sx_thumb")
                            modVal = comp.isGroupEnabled("eye_sx_fingers") ? comp.latestEyeState.secondaryFingerFlex[0] : -1.0f;
                        else if (c.sourcePinId == "mod:sx_idx")
                            modVal = comp.isGroupEnabled("eye_sx_fingers") ? comp.latestEyeState.secondaryFingerFlex[1] : -1.0f;
                        else if (c.sourcePinId == "mod:sx_mid")
                            modVal = comp.isGroupEnabled("eye_sx_fingers") ? comp.latestEyeState.secondaryFingerFlex[2] : -1.0f;
                        else if (c.sourcePinId == "mod:sx_rng")
                            modVal = comp.isGroupEnabled("eye_sx_fingers") ? comp.latestEyeState.secondaryFingerFlex[3] : -1.0f;
                        else if (c.sourcePinId == "mod:sx_pky")
                            modVal = comp.isGroupEnabled("eye_sx_fingers") ? comp.latestEyeState.secondaryFingerFlex[4] : -1.0f;
                        else if (c.sourcePinId == "mod:sx_pinch_idx")
                            modVal = comp.isGroupEnabled("eye_sx_fingers") ? comp.latestEyeState.secondaryPinches[0] : -1.0f;
                        else if (c.sourcePinId == "mod:sx_pinch_mid")
                            modVal = comp.isGroupEnabled("eye_sx_fingers") ? comp.latestEyeState.secondaryPinches[1] : -1.0f;
                        else if (c.sourcePinId == "mod:sx_pinch_rng")
                            modVal = comp.isGroupEnabled("eye_sx_fingers") ? comp.latestEyeState.secondaryPinches[2] : -1.0f;
                        else if (c.sourcePinId == "mod:sx_pinch_pky")
                            modVal = comp.isGroupEnabled("eye_sx_fingers") ? comp.latestEyeState.secondaryPinches[3] : -1.0f;
                    }
                }
                else if (comp.isCameraRecording && !handsAiReady)
                {
                    // Optical pixel fallback only when AI worker is not ready
                    const float optX = juce::jlimit(0.0f, 1.0f, (comp.realCameraCentroidX.load() + 1.0f) * 0.5f);
                    const float optY = juce::jlimit(0.0f, 1.0f, 1.0f - (comp.realCameraCentroidY.load() + 1.0f) * 0.5f);
                    float optZ = comp.realCameraMotion.load();
                    if (comp.cameraTrackingMode == CameraTrackingMode::Light)
                        optZ = comp.realCameraBrightness.load();
                    else if (comp.cameraTrackingMode == CameraTrackingMode::Presence)
                        optZ = juce::jlimit(0.0f, 1.0f, 1.0f - std::hypot(comp.realCameraCentroidX.load(), comp.realCameraCentroidY.load()) * 0.65f);

                    if (dxOn && c.sourcePinId.startsWith("mod:dx_"))
                    {
                        if (c.sourcePinId == "mod:dx_x") modVal = optX;
                        else if (c.sourcePinId == "mod:dx_y") modVal = optY;
                        else if (c.sourcePinId == "mod:dx_z") modVal = optZ;
                    }
                }
            }
            else if (srcNode->isFaceVisionNode() && comp.latestFaceState.detected)
            {
                const auto& f = comp.latestFaceState;
                if (srcNode->id == "hw-brows")
                {
                    if (c.sourcePinId == "mod:brow_dx_lift")        modVal = comp.isGroupEnabled("brows_dx") ? f.browDxLift : -1.0f;
                    else if (c.sourcePinId == "mod:brow_dx_furrow") modVal = comp.isGroupEnabled("brows_dx") ? f.browDxFurrow : -1.0f;
                    else if (c.sourcePinId == "mod:brow_sx_lift")   modVal = comp.isGroupEnabled("brows_sx") ? f.browSxLift : -1.0f;
                    else if (c.sourcePinId == "mod:brow_sx_furrow") modVal = comp.isGroupEnabled("brows_sx") ? f.browSxFurrow : -1.0f;
                    else if (c.sourcePinId == "mod:brows_tilt")     modVal = comp.isGroupEnabled("brows_sync") ? f.browsTilt : -1.0f;
                }
                else if (srcNode->id == "hw-eyes")
                {
                    if (c.sourcePinId == "mod:eye_dx_open")         modVal = comp.isGroupEnabled("eyes_dx") ? f.eyeDxOpen : -1.0f;
                    else if (c.sourcePinId == "mod:eye_dx_blink")   modVal = comp.isGroupEnabled("eyes_dx") ? f.eyeDxBlink : -1.0f;
                    else if (c.sourcePinId == "mod:eye_sx_open")    modVal = comp.isGroupEnabled("eyes_sx") ? f.eyeSxOpen : -1.0f;
                    else if (c.sourcePinId == "mod:eye_sx_blink")   modVal = comp.isGroupEnabled("eyes_sx") ? f.eyeSxBlink : -1.0f;
                    else if (c.sourcePinId == "mod:gaze_x")         modVal = comp.isGroupEnabled("eyes_gaze") ? f.gazeX : -1.0f;
                    else if (c.sourcePinId == "mod:gaze_y")         modVal = comp.isGroupEnabled("eyes_gaze") ? f.gazeY : -1.0f;
                    else if (c.sourcePinId == "mod:eyes_wide")      modVal = comp.isGroupEnabled("eyes_gaze") ? f.eyesWide : -1.0f;
                }
                else if (srcNode->id == "hw-smile")
                {
                    if (c.sourcePinId == "mod:smile_amount")        modVal = comp.isGroupEnabled("smile_main") ? f.smileAmount : -1.0f;
                    else if (c.sourcePinId == "mod:smile_width")    modVal = comp.isGroupEnabled("smile_main") ? f.smileWidth : -1.0f;
                    else if (c.sourcePinId == "mod:mouth_open")     modVal = comp.isGroupEnabled("smile_main") ? f.mouthOpen : -1.0f;
                    else if (c.sourcePinId == "mod:smile_dx")       modVal = comp.isGroupEnabled("smile_sides") ? f.smileDx : -1.0f;
                    else if (c.sourcePinId == "mod:smile_sx")       modVal = comp.isGroupEnabled("smile_sides") ? f.smileSx : -1.0f;
                }
                else if (srcNode->id == "hw-mustache")
                {
                    if (c.sourcePinId == "mod:baffi_curl")          modVal = comp.isGroupEnabled("baffi_curl") ? f.baffiCurl : -1.0f;
                    else if (c.sourcePinId == "mod:baffi_wiggle")   modVal = comp.isGroupEnabled("baffi_curl") ? f.baffiWiggle : -1.0f;
                    else if (c.sourcePinId == "mod:baffi_dx")       modVal = comp.isGroupEnabled("baffi_sides") ? f.baffiDx : -1.0f;
                    else if (c.sourcePinId == "mod:baffi_sx")       modVal = comp.isGroupEnabled("baffi_sides") ? f.baffiSx : -1.0f;
                }
            }
            else if (srcNode->isBodyVisionNode() && comp.latestBodyState.detected)
            {
                const auto& b = comp.latestBodyState;
                if      (c.sourcePinId == "mod:body_x")      modVal = b.bodyX;
                else if (c.sourcePinId == "mod:body_y")      modVal = b.bodyY;
                else if (c.sourcePinId == "mod:body_z")      modVal = b.bodyZ;
                else if (c.sourcePinId == "mod:head_x")      modVal = b.headX;
                else if (c.sourcePinId == "mod:head_y")      modVal = b.headY;
                else if (c.sourcePinId == "mod:torso_lean")  modVal = b.torsoLean;
                else if (c.sourcePinId == "mod:arm_dx_x")    modVal = b.armDxX;
                else if (c.sourcePinId == "mod:arm_dx_y")    modVal = b.armDxY;
                else if (c.sourcePinId == "mod:elbow_dx_x")  modVal = b.elbowDxX;
                else if (c.sourcePinId == "mod:elbow_dx_y")  modVal = b.elbowDxY;
                else if (c.sourcePinId == "mod:arm_dx_bend") modVal = b.armDxBend;
                else if (c.sourcePinId == "mod:arm_dx_raise")modVal = b.armDxRaise;
                else if (c.sourcePinId == "mod:arm_sx_x")    modVal = b.armSxX;
                else if (c.sourcePinId == "mod:arm_sx_y")    modVal = b.armSxY;
                else if (c.sourcePinId == "mod:elbow_sx_x")  modVal = b.elbowSxX;
                else if (c.sourcePinId == "mod:elbow_sx_y")  modVal = b.elbowSxY;
                else if (c.sourcePinId == "mod:arm_sx_bend") modVal = b.armSxBend;
                else if (c.sourcePinId == "mod:arm_sx_raise")modVal = b.armSxRaise;
                else if (c.sourcePinId == "mod:hip_dx_y")    modVal = b.hipDxY;
                else if (c.sourcePinId == "mod:knee_dx_x")   modVal = b.kneeDxX;
                else if (c.sourcePinId == "mod:knee_dx_y")   modVal = b.kneeDxY;
                else if (c.sourcePinId == "mod:ankle_dx_x")  modVal = b.ankleDxX;
                else if (c.sourcePinId == "mod:ankle_dx_y")  modVal = b.ankleDxY;
                else if (c.sourcePinId == "mod:hip_sx_y")    modVal = b.hipSxY;
                else if (c.sourcePinId == "mod:knee_sx_x")   modVal = b.kneeSxX;
                else if (c.sourcePinId == "mod:knee_sx_y")   modVal = b.kneeSxY;
                else if (c.sourcePinId == "mod:ankle_sx_x")  modVal = b.ankleSxX;
                else if (c.sourcePinId == "mod:ankle_sx_y")  modVal = b.ankleSxY;
            }
            else if (srcNode->isGestureVisionNode())
            {
                const auto& gs = comp.latestGestureState;
                if      (c.sourcePinId == "mod:g_dx_conf")     modVal = gs.gDxConf;
                else if (c.sourcePinId == "mod:g_sx_conf")     modVal = gs.gSxConf;
                else if (c.sourcePinId == "mod:g_hands_speed") modVal = gs.gHandsSpeed;
                else if (c.sourcePinId == "mod:g_rub_energy")  modVal = gs.gRubEnergy;
                else if (c.sourcePinId == "mod:g_air_knob_dx") modVal = gs.gAirKnobDx;
                else if (c.sourcePinId == "mod:g_air_knob_sx") modVal = gs.gAirKnobSx;
                else if (c.sourcePinId == "mod:gf_head_tilt")  modVal = gs.gfHeadTilt;
                else if (c.sourcePinId == "mod:gf_head_yaw")   modVal = gs.gfHeadYaw;
                else if (c.sourcePinId == "mod:gf_head_pitch") modVal = gs.gfHeadPitch;
                else if (c.sourcePinId == "mod:gb_lean_x")     modVal = gs.gbLeanX;
                else if (c.sourcePinId == "mod:gb_energy")     modVal = gs.gbEnergy;
                else if (c.sourcePinId == "mod:sc_hands_dist") modVal = gs.scHandsDist;
                else if (c.sourcePinId == "mod:sc_people_dist") modVal = gs.scPeopleDist;
                else if (c.sourcePinId == "mod:sc_people_count") modVal = gs.scPeopleCount;
                else if (c.sourcePinId == "mod:cr_energy")     modVal = gs.crEnergy;
                else if (c.sourcePinId == "mod:cr_density")    modVal = gs.crDensity;
                else if (c.sourcePinId == "mod:cr_flow_x")     modVal = gs.crFlowX;
                else if (c.sourcePinId == "mod:cr_flow_y")     modVal = gs.crFlowY;
                else if (c.sourcePinId == "mod:cr_sync")       modVal = gs.crSync;
                else if (c.sourcePinId == "mod:cr_z1")         modVal = gs.crZones[0];
                else if (c.sourcePinId == "mod:cr_z2")         modVal = gs.crZones[1];
                else if (c.sourcePinId == "mod:cr_z3")         modVal = gs.crZones[2];
                else if (c.sourcePinId == "mod:cr_z4")         modVal = gs.crZones[3];
            }
        }
        else
        {
            dspMod = comp.audioEngine.getNodeModulationValue(c.sourceNodeId, c.sourcePinId);
            if (dspMod >= 0.0f)
                modVal = dspMod;
        }

        if (modVal >= 0.0f)
        {
            const auto trModSnap = comp.audioEngine.getGlobalTransport().getSnapshot();
            const bool timelinePlayingNoRec = (comp.activeTab == MainComponent::ActiveTab::Timeline || comp.timeline.ghostHandsEnabled) &&
                                              trModSnap.playing && !trModSnap.recording;
            auto isDrivenByTimelineGhost = [&](const juce::String& targetId, const juce::String& pKey) -> bool
            {
                if (!timelinePlayingNoRec) return false;
                const auto it = comp.timeline.ghostVisualStates.find(
                    mimo::data::TimelineProject::makeGhostKey(targetId, pKey));
                return it != comp.timeline.ghostVisualStates.end() && it->second.hasAutomation && !it->second.overridden;
            };

            const juce::String srcHumanLabel = describeModSource(srcNode, c.sourcePinId);
            modVal = juce::jlimit(0.0f, 1.0f, modVal);

            // One-Pole smoother (tau ~8ms @ 60Hz) sulle modulazioni continue da videocamera: elimina zipper-noise
            if (srcNode != nullptr && srcNode->isAnyVisionNode())
            {
                static std::unordered_map<std::string, float> sVisionModSmooth;
                const std::string key = (c.sourceNodeId + "|" + c.sourcePinId + "->" + c.targetNodeId + "|" + c.targetPinId).toStdString();
                auto itSm = sVisionModSmooth.find(key);
                if (itSm != sVisionModSmooth.end() && std::abs(modVal - itSm->second) < 0.35f)
                {
                    itSm->second = itSm->second + 0.88f * (modVal - itSm->second);
                    modVal = itSm->second;
                }
                else
                {
                    sVisionModSmooth[key] = modVal;
                }
            }
            if (c.targetPinId == "inst:tone")
            {
                if (!isDrivenByTimelineGhost(c.targetNodeId, "tone"))
                {
                    const float targetHz = 120.0f + modVal * 6800.0f;
                    comp.synthFilterCutoffHz.store(targetHz);
                }
            }
            else if (c.targetPinId == "mod:in")
            {
                comp.audioEngine.setModulation(c.targetNodeId, "mod:in", modVal);
            }
            else if (c.targetPinId == "mod:a")
            {
                comp.audioEngine.setModulation(c.targetNodeId, "a", modVal);
            }
            else if (c.targetPinId == "mod:b")
            {
                comp.audioEngine.setModulation(c.targetNodeId, "b", modVal);
            }
            else if (c.targetPinId == "mod:c")
            {
                comp.audioEngine.setModulation(c.targetNodeId, "c", modVal);
            }
            else if (c.targetPinId == "mod:hand1")
            {
                comp.audioEngine.setModulation(c.targetNodeId, "hand1", modVal);
            }
            else if (c.targetPinId == "mod:hand2")
            {
                comp.audioEngine.setModulation(c.targetNodeId, "hand2", modVal);
            }
            else if (c.targetPinId == "mod:var" || c.targetPinId == "mod:swing" || c.targetPinId == "mod:style")
            {
                comp.audioEngine.setModulation(c.targetNodeId, c.targetPinId, modVal);
            }
            else if (c.targetPinId == "midi:in" || c.targetPinId == "cv:pitch")
            {
                comp.audioEngine.setModulation(c.targetNodeId, "pitch", modVal);
            }
            else
            {
                const auto paramSpec = c.targetPinId.fromFirstOccurrenceOf("param:", false, false);
                juce::String blockId;
                juce::String paramKey;
                if (paramSpec.contains("."))
                {
                    blockId = paramSpec.upToFirstOccurrenceOf(".", false, false);
                    paramKey = paramSpec.fromFirstOccurrenceOf(".", false, false);
                }
                else
                {
                    blockId = "";
                    paramKey = paramSpec;
                }

                for (auto& dst : comp.nodes)
                {
                    if (dst.id != c.targetNodeId)
                        continue;

                    if (dst.type == NodeType::SongMixer && blockId == "mixer")
                    {
                        if (paramKey == "master")
                        {
                            float curNorm = !dst.directParams.empty() ? dst.directParams[0].getNormalized() : (1.0f / 1.5f);
                            const float nextNorm = (dspMod >= 0.0f) ? modVal : (curNorm * 0.12f + modVal * 0.88f);
                            if (std::abs(nextNorm - curNorm) > 0.0005f)
                            {
                                if (!dst.directParams.empty()) dst.directParams[0].setFromNormalized(nextNorm);
                                comp.audioEngine.setModulation(dst.id, "master", nextNorm);
                                comp.recordAutomationForNodeParam(dst.id, "master", nextNorm, srcHumanLabel);
                                needsRepaint = true;
                            }
                        }
                        else if (paramKey.startsWith("ch"))
                        {
                            const int chIdx = paramKey.substring(2).upToFirstOccurrenceOf(".", false, false).getIntValue() - 1;
                            const juce::String sub = paramKey.fromFirstOccurrenceOf(".", false, false);
                            if (chIdx >= 0 && chIdx < static_cast<int>(dst.mixerChannels.size()))
                            {
                                auto& ch = dst.mixerChannels[static_cast<size_t>(chIdx)];
                                float curNorm = 0.5f;
                                if (sub == "low")       curNorm = juce::jlimit(0.0f, 1.0f, (ch.eqLow + 18.0f) / 36.0f);
                                else if (sub == "mid")  curNorm = juce::jlimit(0.0f, 1.0f, (ch.eqMid + 18.0f) / 36.0f);
                                else if (sub == "high") curNorm = juce::jlimit(0.0f, 1.0f, (ch.eqHigh + 18.0f) / 36.0f);
                                else if (sub == "pan")  curNorm = juce::jlimit(0.0f, 1.0f, (ch.pan + 1.0f) * 0.5f);
                                else if (sub == "vol")  curNorm = juce::jlimit(0.0f, 1.0f, ch.volume / 1.5f);

                                const float nextNorm = (dspMod >= 0.0f) ? modVal : (curNorm * 0.12f + modVal * 0.88f);
                                if (std::abs(nextNorm - curNorm) > 0.0005f)
                                {
                                    if (sub == "low")       ch.eqLow  = -18.0f + nextNorm * 36.0f;
                                    else if (sub == "mid")  ch.eqMid  = -18.0f + nextNorm * 36.0f;
                                    else if (sub == "high") ch.eqHigh = -18.0f + nextNorm * 36.0f;
                                    else if (sub == "pan")  ch.pan    = -1.0f  + nextNorm * 2.0f;
                                    else if (sub == "vol")  ch.volume = nextNorm * 1.5f;
                                    comp.audioEngine.setModulation(dst.id, paramKey, nextNorm);
                                    comp.recordAutomationForNodeParam(dst.id, paramKey, nextNorm, srcHumanLabel);
                                    needsRepaint = true;
                                }
                            }
                        }
                        continue;
                    }

                    for (auto& dp : dst.directParams)
                    {
                        if (dp.key == paramKey)
                        {
                            if (isDrivenByTimelineGhost(dst.id, dp.key))
                                continue;
                            const float curNorm = dp.getNormalized();
                            const float nextNorm = (dspMod >= 0.0f) ? modVal : (curNorm * 0.12f + modVal * 0.88f);
                            if (std::abs(nextNorm - curNorm) > 0.0005f)
                            {
                                dp.setFromNormalized(nextNorm);
                                comp.audioEngine.setModulation(dst.id, dp.key, nextNorm);
                                comp.recordAutomationForNodeParam(dst.id, dp.key, nextNorm, srcHumanLabel);
                                if (dst.id.startsWithIgnoreCase("buddy-steps") && dp.key == "steps")
                                {
                                    const int ns = juce::jlimit(1, 64, juce::roundToInt(dp.value));
                                    comp.audioEngine.setNodeSteps(dst.id, ns);
                                    for (const auto& sc : comp.cables)
                                    {
                                        if (sc.sourceNodeId == dst.id && sc.sourcePinId.startsWith("sync:step"))
                                        {
                                            comp.audioEngine.setNodeSteps(sc.targetNodeId, ns);
                                            for (auto& tn : comp.nodes)
                                            {
                                                if (tn.id == sc.targetNodeId)
                                                {
                                                    for (auto& tp : tn.directParams) if (tp.key == "steps" || tp.key == "length") tp.value = static_cast<float>(ns);
                                                    for (auto& tb : tn.innerBlocks) for (auto& tp : tb.params) if (tp.key == "steps" || tp.key == "length") tp.value = static_cast<float>(ns);
                                                    if (ns <= 32) tn.drumPage = 0;
                                                    CanvasGraphHelper::syncSequencerNodeWidthForSteps(tn, ns);
                                                    break;
                                                }
                                            }
                                        }
                                    }
                                }
                                else if (dst.id.startsWithIgnoreCase("buddy-bpm") && dp.key == "bpm")
                                {
                                    comp.audioEngine.setNodeBpm(dst.id, dp.value);
                                    for (const auto& sc : comp.cables)
                                        if (sc.sourceNodeId == dst.id && sc.sourcePinId.startsWith("sync:bpm"))
                                            comp.audioEngine.setNodeBpm(sc.targetNodeId, dp.value);
                                }
                                else if (dst.id.startsWithIgnoreCase("buddy-chord") && (dp.key == "root" || dp.key == "type"))
                                {
                                    int cr = 0, ct = 0;
                                    for (const auto& cp : dst.directParams)
                                    {
                                        if (cp.key == "root") cr = juce::jlimit(0, 11, juce::roundToInt(cp.value));
                                        else if (cp.key == "type") ct = juce::jlimit(0, 7, juce::roundToInt(cp.value));
                                    }
                                    comp.audioEngine.setNodeChord(dst.id, cr, ct);
                                }
                                if (CanvasGraphHelper::supportsCt200ToneSelector(dst))
                                {
                                    auto& bank = mimo::dsp::MiMOSoundBank::instance();
                                    if (dp.key == "program")
                                    {
                                        const int maxP = juce::jmax(1, juce::roundToInt(dp.maxVal));
                                        const int mappedTone = juce::jlimit(1, maxP, juce::roundToInt(dp.value));
                                        if (mappedTone != dst.toneNumber)
                                            comp.applyCt200ToneToNode(dst.id, mappedTone, false, false);
                                    }
                                    else if (dp.key == "bank" && CanvasGraphHelper::getLockedCategoryId(dst) == 0)
                                    {
                                        if (bank.isAvailable())
                                        {
                                            const int maxCat = juce::jmax(1, bank.getCategoryCount());
                                            const int catId = juce::jlimit(1, maxCat, juce::roundToInt(dp.value));
                                            if (catId - 1 != dst.bankIndex)
                                            {
                                                if (const auto* cat = bank.findCategory(catId))
                                                {
                                                    const int curLocal = bank.toLocalIndex(dst.bankIndex + 1, dst.toneNumber > 0 ? dst.toneNumber : 1);
                                                    const int clampedLocal = juce::jlimit(0, juce::jmax(0, static_cast<int>(cat->presets.size()) - 1), curLocal);
                                                    comp.applyCt200ToneToNode(dst.id, cat->firstGlobalIndex + clampedLocal, false, false);
                                                }
                                            }
                                        }
                                        else
                                        {
                                            const int catId = juce::jlimit(1, 17, juce::roundToInt(dp.value));
                                            if (catId - 1 != dst.bankIndex)
                                                comp.applyCt200ToneToNode(dst.id, mimo::dsp::ct200::getCategoryInfo(catId).rangeStart, false, false);
                                        }
                                    }
                                }
                                needsRepaint = true;
                            }
                        }
                    }

                    for (auto& b : dst.innerBlocks)
                    {
                        if (!blockId.isEmpty() && blockId != "direct" && b.id != blockId)
                            continue;
                        for (auto& p : b.params)
                        {
                            if (p.key == paramKey)
                            {
                                if (isDrivenByTimelineGhost(dst.id, p.key))
                                    continue;
                                const float curNorm = p.getNormalized();
                                const float nextNorm = (dspMod >= 0.0f) ? modVal : (curNorm * 0.12f + modVal * 0.88f);
                                if (std::abs(nextNorm - curNorm) > 0.0005f)
                                {
                                    p.setFromNormalized(nextNorm);
                                    comp.audioEngine.setModulation(dst.id, p.key, nextNorm);
                                    comp.recordAutomationForNodeParam(dst.id, p.key, nextNorm, srcHumanLabel);
                                    needsRepaint = true;
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    } // end 2-pass CV propagation

    if (comp.eyeServer != nullptr)
    {
        const bool allowDirectHand3D = !(comp.activeTab == MainComponent::ActiveTab::Timeline && !trDirectSnap.recording);
        comp.eyeServer->configureDirectAudioModHost(&comp.audioEngine, &comp.synthFilterCutoffHz);
        comp.eyeServer->updateDirectAudioModRoutes(
            directModRoutes,
            allowDirectHand3D && comp.isHandEnabled(false),
            comp.isGroupEnabled("eye_dx_palm"),
            comp.isGroupEnabled("eye_dx_fingers"),
            comp.isGroupEnabled("eye_sx_palm"),
            comp.isGroupEnabled("eye_sx_fingers"));
    }
}

void CanvasAnimation::updateTimerTick(MainComponent& comp, bool& needsRepaint)
{
    ++comp.frameCounter;

    // 0. Decelerazione cinetica e inerzia fisica a 60 FPS al rilascio del touchpad/rotellina
    comp.timeSinceLastWheel += 1.0f / 60.0f;
    if (comp.timeSinceLastWheel > 0.032f)
    {
        const float currentSpeed = std::hypot(comp.panVelocity.x, comp.panVelocity.y);
        if (currentSpeed > 0.12f)
        {
            comp.canvasOffset.x += comp.panVelocity.x;
            comp.canvasOffset.y += comp.panVelocity.y;
            comp.panVelocity *= 0.90f;
            needsRepaint = true;
        }
        else if (!comp.panVelocity.isOrigin())
        {
            comp.panVelocity = { 0.0f, 0.0f };
        }
    }

    // 1. Ridimensionamento dinamico e animazione allargamento fluido dei nodi (Spring / LERP a 60 FPS)
    CanvasLayoutSolver::checkDynamicNodeResizes(comp);
    bool anyNodeAnimating = false;
    for (auto& n : comp.nodes)
    {
        if (n.isAnimatingPos)
        {
            const float nDiffX = n.targetPos.x - n.pos.x;
            const float nDiffY = n.targetPos.y - n.pos.y;
            if (std::abs(nDiffX) > 0.8f || std::abs(nDiffY) > 0.8f)
            {
                n.pos.x += nDiffX * 0.32f;
                n.pos.y += nDiffY * 0.32f;
                anyNodeAnimating = true;
            }
            else
            {
                n.pos = n.targetPos;
                n.isAnimatingPos = false;
            }
        }
    }
    if (anyNodeAnimating)
        needsRepaint = true;

    // 2. Countdown Polaroid nello Studio
    if (comp.hasPendingPolaroid && !comp.polaroidHasTyped)
    {
        if (comp.frameCounter % 10 == 0)
        {
            --comp.polaroidCountdownTicks;
            if (comp.polaroidCountdownTicks <= 0)
                comp.commitPolaroidToAlbum(comp.pendingPolaroid);
            needsRepaint = true;
        }
    }

    // 3. Line-boil leggero dei cavi: calmi in pausa, animati dolcemente durante Play o impulsi audio
    if (comp.activeTab == MainComponent::ActiveTab::Studio && !comp.cables.empty())
    {
        const auto trBoil = comp.audioEngine.getGlobalTransport().getSnapshot();
        const bool cableMotionActive = trBoil.playing || trBoil.recording
                                    || comp.triggerPulseAlpha.load() > 0.04f
                                    || comp.audioEngine.getMasterPeak() > 0.015f;
        if (cableMotionActive && (comp.frameCounter % 10 == 0))
        {
            comp.boilTick = (comp.boilTick + 1) % 12;
            needsRepaint = true;
        }
    }

    // 4. Animazioni Workspace LIVE
    if (comp.activeTab == MainComponent::ActiveTab::Live)
    {
        if (comp.looperState != MainComponent::LooperState::Idle)
        {
            const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
            const double elapsed = now - comp.looperStartTime;
            comp.looperSweepProgress = static_cast<float>(std::fmod(elapsed, comp.looperDurationSec) / comp.looperDurationSec);
            needsRepaint = true;
        }

        if (comp.holdSlotIndex >= 0)
        {
            comp.holdProgress += 1.0f / 60.0f;
            if (comp.holdProgress >= 1.0f)
            {
                if (comp.selectedAlbumIndex >= 0 && comp.selectedAlbumIndex < static_cast<int>(comp.photoAlbum.size()))
                {
                    comp.assignPolaroidToSlot(comp.holdSlotIndex, comp.photoAlbum[static_cast<size_t>(comp.selectedAlbumIndex)]);
                    comp.selectedAlbumIndex = -1;
                }
                else
                {
                    comp.triggerSceneSlot(comp.holdSlotIndex);
                }
                comp.holdSlotIndex = -1;
                comp.holdProgress = 0.0f;
            }
            needsRepaint = true;
        }

        if (comp.snapAnimScale > 1.002f)
        {
            comp.snapAnimScale += (1.0f - comp.snapAnimScale) * 0.16f;
            needsRepaint = true;
        }

        // Hover lift fluido sui 5 Slot Scena, scroll inerziale Album & filtro scorrevole 60 FPS
        comp.livePulsePhase += 0.11f;
        if (comp.livePulsePhase > juce::MathConstants<float>::twoPi * 4.0f)
            comp.livePulsePhase -= juce::MathConstants<float>::twoPi * 4.0f;

        for (int si = 0; si < 5; ++si)
        {
            const float targetH = (comp.hoveredSlotIndex == si) ? 1.0f : 0.0f;
            const float dh = targetH - comp.liveSlotHoverAnim[si];
            if (std::abs(dh) > 0.01f)
            {
                comp.liveSlotHoverAnim[si] += dh * 0.25f;
                needsRepaint = true;
            }
            else
            {
                comp.liveSlotHoverAnim[si] = targetH;
            }
        }

        const float dScroll = comp.liveAlbumTargetScrollY - comp.liveAlbumScrollY;
        if (std::abs(dScroll) > 0.35f)
        {
            comp.liveAlbumScrollY += dScroll * 0.26f;
            needsRepaint = true;
        }
        else
        {
            comp.liveAlbumScrollY = comp.liveAlbumTargetScrollY;
        }

        const int liveFi = (comp.filterEngine == "sfizz") ? 1 : ((comp.filterEngine == "faust") ? 2 : 0);
        const auto liveTargetPill = LiveAlbumView::getFilterPillBounds(comp, liveFi);
        if (comp.liveFilterAnimInit)
        {
            const float dx = liveTargetPill.getX() - comp.liveFilterAnimX;
            const float dw = liveTargetPill.getWidth() - comp.liveFilterAnimW;
            if (std::abs(dx) > 0.35f || std::abs(dw) > 0.35f)
            {
                comp.liveFilterAnimX += dx * 0.28f;
                comp.liveFilterAnimW += dw * 0.28f;
                needsRepaint = true;
            }
            else
            {
                comp.liveFilterAnimX = liveTargetPill.getX();
                comp.liveFilterAnimW = liveTargetPill.getWidth();
            }
        }

        if (comp.activeSceneSlot >= 0 && comp.sceneSlots[comp.activeSceneSlot].isValid)
            needsRepaint = true;
    }
    else if (comp.activeTab == MainComponent::ActiveTab::Community)
    {
        auto& st = comp.communityState;
        const float dScroll = st.targetListScrollY - st.listScrollY;
        if (std::abs(dScroll) > 0.35f)
        {
            st.listScrollY += dScroll * 0.28f;
            needsRepaint = true;
        }
        else
        {
            st.listScrollY = st.targetListScrollY;
        }

        const int activeFi = juce::jlimit(0, 5, static_cast<int>(st.filter));
        const auto chipTarget = CommunityView::getFilterChipBounds(comp, activeFi);
        if (st.filterAnimInit && !chipTarget.isEmpty())
        {
            const float dx = chipTarget.getX() - st.filterAnimX;
            const float dw = chipTarget.getWidth() - st.filterAnimW;
            if (std::abs(dx) > 0.35f || std::abs(dw) > 0.35f)
            {
                st.filterAnimX += dx * 0.28f;
                st.filterAnimW += dw * 0.28f;
                needsRepaint = true;
            }
            else
            {
                st.filterAnimX = chipTarget.getX();
                st.filterAnimW = chipTarget.getWidth();
            }
        }

        if (mimo::dsp::PluginHostManager::instance().isScanning() || st.marketplace.isRefreshing())
        {
            st.uiPulsePhase += 0.12f;
            if (st.uiPulsePhase > juce::MathConstants<float>::twoPi * 4.0f)
                st.uiPulsePhase -= juce::MathConstants<float>::twoPi * 4.0f;
            needsRepaint = true;
        }
    }

    // 5. Hardware & Parametri Synth (check hardware periodico a ~4 Hz; i drop/delete chiamano subito)
    if (comp.frameCounter % 15 == 1)
        comp.updateHardwareDeviceStates();
    comp.micThresholdAtomic.store(comp.getMicThreshold());

    for (const auto& n : comp.nodes)
    {
        if (n.isIntegratedMic || n.id == "hw-mic" || n.id == "hw-drum")
        {
            if (n.instrumentName.containsIgnoreCase("Giocattolo"))
                comp.synthInstrumentType.store(1);
            else if (n.instrumentName.containsIgnoreCase("Piano") || n.instrumentName.containsIgnoreCase("Carillon"))
                comp.synthInstrumentType.store(2);
            else if (n.instrumentName.containsIgnoreCase("Theremin") || n.instrumentName.containsIgnoreCase("Pad"))
                comp.synthInstrumentType.store(3);
            else
                comp.synthInstrumentType.store(0);
        }
        else if (n.type == NodeType::NestedEffect)
        {
            for (const auto& b : n.innerBlocks)
            {
                for (const auto& p : b.params)
                {
                    if (p.key == "cutoff" || p.unit.containsIgnoreCase("Hz"))
                        comp.synthFilterCutoffHz.store(p.value);
                    else if (p.key == "res" || p.key == "q")
                        comp.synthFilterReso.store(p.getNormalized());
                }
            }
        }
        else if (n.type == NodeType::MasterOut && !n.directParams.empty())
        {
            comp.synthMasterGain.store(juce::Decibels::decibelsToGain(n.directParams[0].value, -48.0f));
        }
    }

    {
        static int lastMicSt = -1;
        const int ms = comp.micStateAtomic.load();
        if (ms != lastMicSt)
        {
            lastMicSt = ms;
            needsRepaint = true;
        }
    }

    if (comp.isMicRecording)
    {
        bool micChanged = false;
        if (comp.realMicTriggered.load())
        {
            comp.micTriggerFired = true;
            comp.micTriggerTicks = 8;
            comp.realMicTriggered.store(false);
            micChanged = true;
        }
        else if (comp.micTriggerTicks > 0)
        {
            --comp.micTriggerTicks;
            if (comp.micTriggerTicks == 0)
            {
                comp.micTriggerFired = false;
                micChanged = true;
            }
        }

        if (comp.micIsVoiced.load())
        {
            const int midi = comp.micDetectedMidiNote.load();
            static const char* noteNames[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
            const int noteIdx = (midi % 12 + 12) % 12;
            const int octave = (midi / 12) - 1;
            comp.micCurrentNoteName = juce::String(noteNames[noteIdx]) + juce::String(octave);
        }
        else
        {
            comp.micCurrentNoteName = "--";
        }

        if (micChanged)
        {
            for (auto& n : comp.nodes)
                if (n.isIntegratedMic || n.id == "hw-mic")
                    n.crayonColour = comp.micTriggerFired ? MiMOLookAndFeel::crayonCherry : MiMOLookAndFeel::crayonOchre;
        }

        const float lvl = comp.realMicLevel.load();
        if (micChanged || std::abs(lvl - comp.lastDrawnMicLevel) > 0.010f)
        {
            comp.lastDrawnMicLevel = lvl;
            needsRepaint = true;
        }
    }
    else
    {
        comp.micTriggerFired = false;
        comp.micTriggerTicks = 0;
        comp.micCurrentNoteName = "--";
    }

    for (int p = 0; p < 5; ++p)
    {
        if (comp.piezoPadPendingVisual[p].exchange(false, std::memory_order_relaxed))
        {
            comp.piezoTriggerFired[p] = true;
            comp.piezoTriggerTicks[p] = 8;
            needsRepaint = true;
        }
        if (comp.piezoTriggerTicks[p] > 0)
        {
            --comp.piezoTriggerTicks[p];
            if (comp.piezoTriggerTicks[p] == 0)
            {
                comp.piezoTriggerFired[p] = false;
                needsRepaint = true;
            }
        }
    }

    {
        static int lastCamState = -1;
        const int cs = comp.cameraState.load();
        if (cs != lastCamState)
        {
            lastCamState = cs;
            needsRepaint = true;
        }
    }

    if (comp.isCameraRecording && comp.hasNewWebcamFrame.load())
    {
        comp.hasNewWebcamFrame.store(false);
        needsRepaint = true;
    }

    if (comp.eyeServer != nullptr)
    {
        comp.latestEyeState = comp.eyeServer->getLatestState();
        comp.latestFaceState = comp.eyeServer->getLatestFaceState();
        comp.latestBodyState = comp.eyeServer->getLatestBodyState();
        comp.latestGestureState = comp.eyeServer->getLatestGestureState();

        auto pinchTrigs = comp.eyeServer->consumePinchTriggers();
        auto visionTrigs = comp.eyeServer->consumeVisionTriggers();
        if ((comp.eyeGesturePinchTrig && !pinchTrigs.empty()) || !visionTrigs.empty())
        {
            const int trigCount = (comp.eyeGesturePinchTrig ? static_cast<int>(pinchTrigs.size()) : 0)
                                + static_cast<int>(visionTrigs.size());
            comp.pendingOnboardingNoteEvents += trigCount;
            needsRepaint = true;
        }

        if (((comp.latestEyeState.hasHand || comp.latestEyeState.hasSecondaryHand || comp.latestFaceState.detected || comp.latestBodyState.detected) && comp.isCameraInCanvas())
            || (comp.isCameraRecording && comp.isCameraInCanvas())
            || comp.visionFullMonitorOpen
            || comp.eyeDrawerOpen)
        {
            needsRepaint = true;
        }

        if (comp.isMicInCanvas() && comp.isMicRecording && (comp.realMicLevel.load() > 0.005f || comp.realMicVelocity.load() > 0.005f))
            needsRepaint = true;
    }

    comp.audioEngine.pollInstrumentBankCaches();
    updateModulations(comp, needsRepaint);

    if (comp.hasNewMidiProgramChange.exchange(false))
    {
        const int pcTone = juce::jmax(1, comp.lastProgramChangeTone.load());
        for (size_t idx = 0; idx < comp.nodes.size(); ++idx)
        {
            const auto nodeId = comp.nodes[idx].id;
            if (!CanvasGraphHelper::supportsCt200ToneSelector(comp.nodes[idx]))
                continue;
            bool linkedToKeyboard = false;
            for (const auto& c : comp.cables)
            {
                if (c.targetNodeId == nodeId && (c.sourceNodeId.startsWith("hw-midi-keyboard") || c.sourceNodeId == "rockpi"))
                {
                    linkedToKeyboard = true;
                    break;
                }
            }
            if (linkedToKeyboard)
                comp.applyCt200ToneToNode(nodeId, pcTone, false, false);
        }
        needsRepaint = true;
    }

    const auto recSnap = comp.audioEngine.getGlobalTransport().getSnapshot();
    const bool audioActiveOrTail = recSnap.playing || recSnap.recording
                                || (comp.audioEngine.getMasterPeak() > 0.002f)
                                || (comp.triggerPulseAlpha.load() > 0.02f);
    bool anyResidualNodePeak = false;
    for (const auto& n : comp.nodes)
        if (n.peakLevel > 0.004f) { anyResidualNodePeak = true; break; }

    if (audioActiveOrTail || anyResidualNodePeak)
    {
        for (auto& n : comp.nodes)
        {
            const float pk = audioActiveOrTail ? comp.audioEngine.getNodePeak(n.id) : 0.0f;
            const float prev = n.peakLevel;
            n.peakLevel = std::max(pk, prev * 0.82f);
            if (n.peakLevel < 0.003f) n.peakLevel = 0.0f;
            if (std::abs(n.peakLevel - prev) > 0.012f)
                needsRepaint = true;
        }
    }
    bool timelineDrivingHand = false;
    if (recSnap.playing && (comp.activeTab == MainComponent::ActiveTab::Timeline || comp.timeline.ghostHandsEnabled))
    {
        for (const auto& trk : comp.timeline.tracks)
        {
            if (trk.mute) continue;
            for (const auto& lane : trk.automationLanes)
            {
                if (!lane.bypassed && !lane.ghostOverridden && !lane.points.empty() &&
                    (lane.paramKey == "hand_x" || lane.paramKey == "hand_y" || lane.paramKey == "hand_z"))
                {
                    timelineDrivingHand = true;
                    break;
                }
            }
            if (timelineDrivingHand) break;
        }
    }

    static bool sHandWasActive = false;
    if (comp.latestEyeState.hasHand)
    {
        const bool suppressLiveHandInTimeline = (comp.activeTab == MainComponent::ActiveTab::Timeline && !recSnap.recording);
        if (!suppressLiveHandInTimeline)
        {
            comp.audioEngine.setHand3D(comp.latestEyeState.palmX, comp.latestEyeState.palmY, comp.latestEyeState.palmZ, true);
            comp.audioEngine.setHandFingers(comp.latestEyeState.fingerFlex,
                                            comp.latestEyeState.fist,
                                            comp.latestEyeState.handTilt,
                                            true);
            sHandWasActive = true;
        }
        else if (!timelineDrivingHand && sHandWasActive)
        {
            comp.audioEngine.setHand3D(0.5f, 0.5f, 0.5f, false);
            comp.audioEngine.setHandFingers({ 0.0f, 0.0f, 0.0f, 0.0f, 0.0f }, 0.0f, 0.5f, false);
            sHandWasActive = false;
        }

        if (recSnap.playing && recSnap.recording)
        {
            bool anyArmedTrack = false;
            for (const auto& t : comp.timeline.tracks)
                if (!t.disconnectedFromMixer && t.recordArmed) { anyArmedTrack = true; break; }

            auto isThereminNodeId = [&](const juce::String& nid) -> bool
            {
                for (const auto& sn : comp.nodes)
                    if (sn.id == nid && (sn.instrumentEngine.containsIgnoreCase("Theremin") || sn.id.containsIgnoreCase("theremin")))
                        return true;
                return false;
            };

            for (const auto& trk : comp.timeline.tracks)
            {
                if (trk.disconnectedFromMixer) continue;
                if (anyArmedTrack && !trk.recordArmed) continue;

                juce::String thereminTargetId;
                if (isThereminNodeId(trk.nodeId))
                    thereminTargetId = trk.nodeId;
                else
                {
                    for (const auto& instId : trk.attachedInstrumentIds)
                    {
                        if (isThereminNodeId(instId)) { thereminTargetId = instId; break; }
                    }
                }
                if (thereminTargetId.isNotEmpty())
                {
                    comp.recordAutomationForNodeParam(thereminTargetId, "hand_x", comp.latestEyeState.palmX, "Mano DX (X)");
                    comp.recordAutomationForNodeParam(thereminTargetId, "hand_y", comp.latestEyeState.palmY, "Mano DX (Y)");
                    comp.recordAutomationForNodeParam(thereminTargetId, "hand_z", comp.latestEyeState.palmZ, "Mano DX (Z)");
                }
            }
        }
    }
    else if (!timelineDrivingHand && sHandWasActive)
    {
        comp.audioEngine.setHand3D(0.5f, 0.5f, 0.5f, false);
        comp.audioEngine.setHandFingers({ 0.0f, 0.0f, 0.0f, 0.0f, 0.0f }, 0.0f, 0.5f, false);
        sHandWasActive = false;
    }

    if (comp.audioEngine.pollAnyActiveDirectorOrClock() && comp.activeTab == ActiveTab::Studio)
        needsRepaint = true;

    QwertyKeyboardController::pollKeyReleases(comp);

    const int reqSceneSlot = comp.audioEngine.pollPendingSceneSwitchSlot();
    if (reqSceneSlot >= 0 && reqSceneSlot < 5)
    {
        comp.triggerSceneSlot(reqSceneSlot, true);
        needsRepaint = true;
    }

    const auto tSnap = comp.audioEngine.getGlobalTransport().getSnapshot();
    if (tSnap.syncRevision != comp.lastKnownTransportRev)
    {
        comp.lastKnownTransportRev = tSnap.syncRevision;
        comp.markProjectDirty();
    }

    // Auto-Save periodico ogni 30s (Fase V4.7.3) & Sync Console MiMO Core (ESP32-S3)
    {
        const double nowSec = juce::Time::getMillisecondCounterHiRes() * 0.001;
        if (comp.consoleController != nullptr)
            comp.consoleController->processInboundAndSyncDisplay(comp, nowSec);
        if (comp.projectDirty && (nowSec - comp.lastAutoSaveTimeSec) >= 30.0)
        {
            comp.lastAutoSaveTimeSec = nowSec;
            juce::String autoErr;
            mimo::data::SongProjectManager::saveSong(comp, mimo::data::SongProjectManager::getAutoSaveFile(), autoErr, true);
        }
        if (comp.projectToastText.isNotEmpty() && nowSec >= comp.projectToastExpireSec)
        {
            comp.projectToastText.clear();
            needsRepaint = true;
        }
    }
    const int tabCount = comp.creatorModeEnabled ? 5 : 4;
    const int activeTabIdx = juce::jlimit(0, tabCount - 1, static_cast<int>(comp.activeTab));
    const auto targetTabRect = BottomDock::getDockTabBounds(comp, activeTabIdx);
    if (!comp.dockAnimInitialized)
    {
        comp.dockAnimTabX = targetTabRect.getX();
        comp.dockAnimTabW = targetTabRect.getWidth();
        comp.dockAnimInitialized = true;
    }
    else
    {
        const float dx = targetTabRect.getX() - comp.dockAnimTabX;
        const float dw = targetTabRect.getWidth() - comp.dockAnimTabW;
        if (std::abs(dx) > 0.35f || std::abs(dw) > 0.35f)
        {
            comp.dockAnimTabX += dx * 0.28f;
            comp.dockAnimTabW += dw * 0.28f;
            needsRepaint = true;
        }
        else
        {
            comp.dockAnimTabX = targetTabRect.getX();
            comp.dockAnimTabW = targetTabRect.getWidth();
        }
    }

    if (comp.dockTapFlash > 0.02f)
    {
        comp.dockTapFlash *= 0.84f;
        if (comp.dockTapFlash <= 0.02f) comp.dockTapFlash = 0.0f;
        needsRepaint = true;
    }

    if (tSnap.playing || tSnap.recording || tSnap.countInBeatsRemaining > 0 ||
        tSnap.panicFlash > 0.02f || comp.audioEngine.getMasterPeak() > 0.01f)
    {
        needsRepaint = true;
    }

    if (!needsRepaint && comp.activeTab == MainComponent::ActiveTab::Studio &&
        (tSnap.playing || tSnap.recording || comp.audioEngine.getMasterPeak() > 0.005f))
    {
        for (const auto& n : comp.nodes)
        {
            if ((n.id.startsWithIgnoreCase("ins-wind-theremin")
                 || n.id.startsWithIgnoreCase("ins-aeolian-harp")
                 || n.id.startsWithIgnoreCase("ins-wind-hybrid")
                 || BuddyBandUi::isHandledId(n.id))
                && !n.isBypassed)
            {
                needsRepaint = true;
                break;
            }
        }
    }

    if (!comp.timeline.sections.empty() && (tSnap.playing || (comp.frameCounter % 30 == 0)))
    {
        const double beatPos = comp.audioEngine.getGlobalTransport().getContinuousBeatPos();
        const double bpb = static_cast<double>(std::max(1, tSnap.timeSigNum));
        const auto* curSec = comp.timeline.findSectionAtBeat(beatPos);
        if (curSec == nullptr) curSec = &comp.timeline.sections.front();

        const mimo::data::TimelineSection* nextSec = curSec;
        for (size_t i = 0; i < comp.timeline.sections.size(); ++i)
        {
            if (&comp.timeline.sections[i] == curSec)
            {
                nextSec = &comp.timeline.sections[(i + 1) % comp.timeline.sections.size()];
                break;
            }
        }

        const int barInSec = std::max(0, static_cast<int>(std::floor((beatPos - curSec->startBeat) / bpb)));
        const int secBars  = std::max(1, static_cast<int>(std::lround(curSec->lengthBeats / bpb)));
        int secType = 1;
        if (curSec->name.containsIgnoreCase("intro")) secType = 0;
        else if (curSec->name.containsIgnoreCase("pre")) secType = 2;
        else if (curSec->name.containsIgnoreCase("rit") || curSec->name.containsIgnoreCase("chorus")) secType = 3;
        else if (curSec->name.containsIgnoreCase("bridge")) secType = 4;
        else if (curSec->name.containsIgnoreCase("solo")) secType = 5;
        else if (curSec->name.containsIgnoreCase("break")) secType = 6;
        else if (curSec->name.containsIgnoreCase("outro")) secType = 7;

        static int sLastBarInSec = -1, sLastSecType = -1, sLastChordRoot = -1, sLastChordType = -1;
        if (barInSec != sLastBarInSec || secType != sLastSecType ||
            curSec->chordRoot != sLastChordRoot || curSec->chordType != sLastChordType)
        {
            sLastBarInSec = barInSec;
            sLastSecType = secType;
            sLastChordRoot = curSec->chordRoot;
            sLastChordType = curSec->chordType;
            for (const auto& gn : comp.audioEngine.getGraphNodesSnapshot())
            {
                if (auto* sd = dynamic_cast<dsp::BuddyStyleDirectorNode*>(gn->processor.get()))
                {
                    sd->setSongMapState(barInSec, secBars, secType,
                                        curSec->chordRoot, curSec->chordType,
                                        nextSec->chordRoot, nextSec->chordType);
                }
            }
        }
    }

    const float pulse = comp.triggerPulseAlpha.load();
    if (pulse > 0.02f)
    {
        comp.triggerPulseAlpha.store(pulse * 0.88f);
        needsRepaint = true;
    }
}

} // namespace mimo
