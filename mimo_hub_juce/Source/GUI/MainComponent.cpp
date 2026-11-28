#include "MainComponent.h"
#include "StudioUiPrimitives.h"
#include "ProjectBarHud.h"
#include "AudioStudioModal.h"
#include "PianoRollDrawer.h"
#include "QwertyKeyboardController.h"
#include "../Data/SongProjectManager.h"
#include "PresetCatalog.h"
#include "TransportBarComponent.h"
#include "CanvasStage14Modules.h"
#include "SamplerModuleUi.h"
#include "LibraryDeckUi.h"
#include "PluginBridgeUi.h"
#include "ScriptNodeUi.h"
#include "VisualModuleUi.h"
#include "PluginEditorWindow.h"
#include "ShortcutsModal.h"
#include "ColorLegendModal.h"
#include "LibrarySettingsModal.h"
#include "../Data/LibraryManager.h"
#include "../Audio/SampleBufferCache.h"
#include "../Visual/VisualLightEngine.h"
#include "../Visual/VisualCameraInput.h"
#include "../Visual/StageOutputs.h"
#include "../Audio/Modules/Instruments/MiMOSoundBank.h"
#include "../Audio/Modules/Plugins/PluginHostManager.h"
#include <BinaryData.h>
#include <cmath>
#include <algorithm>

namespace mimo
{

MainComponent::MainComponent()
{
    setLookAndFeel(&lookAndFeel);
    setWantsKeyboardFocus(true);

    const bool sysDark = detectSystemDarkMode();
    setDarkMode(sysDark);
    juce::Desktop::getInstance().addDarkModeSettingListener(this);

    mimoImage = juce::ImageFileFormat::loadFrom(BinaryData::mimo_device_png, BinaryData::mimo_device_pngSize);
    if (mimoImage.isNull())
    {
        const juce::File searchList[] = {
            juce::File::getCurrentWorkingDirectory().getChildFile("Resources/mimo_device.png"),
            juce::File::getCurrentWorkingDirectory().getChildFile("mimo_hub_juce/Resources/mimo_device.png"),
            juce::File::getSpecialLocation(juce::File::currentApplicationFile).getParentDirectory().getChildFile("Resources/mimo_device.png"),
            juce::File("H:/Il mio Drive/5. Programmazione MIMO/MiMO_Project/mimo_hub_juce/Resources/mimo_device.png"),
            juce::File("H:/Il mio Drive/5. Programmazione MIMO/MiMO_Project/Immagini/MIMO.png")
        };
        for (const auto& f : searchList)
            if (f.existsAsFile() && (mimoImage = juce::ImageFileFormat::loadFrom(f)).isValid())
                break;
    }

    if (mimoImage.isValid() && mimoImage.getWidth() > 680)
        mimoImage = mimoImage.rescaled(640, 400, juce::Graphics::highResamplingQuality);

    lastObservedVst3CatalogVersion = dsp::PluginHostManager::instance().getScanVersion();
    initCatalogs();
    collapsedSubFolders.insert("SINTESI FISICA & DRUM DSP");

    initDefaultStudioGraph();
    initDefaultLivePresets();

    setSize(1280, 800);
    canvasOffset = { 500.0f, 320.0f };
    panVelocity = { 0.0f, 0.0f };
    timeSinceLastWheel = 1.0f;

    audioEngine.startAudio();
    loadSettings();
    setAppMasterVolume(appMasterVolume.load());
    if (!mimo::data::LibraryManager::instance().isFirstRunCompleted())
        libraryWizardOpen = true;

    micWorker = std::make_unique<MicWorker>(*this);
    micWorker->startThread();

    cameraWorker = std::make_unique<CameraWorker>(*this);
    cameraWorker->startThread();

    {
        const auto initialDevs = juce::CameraDevice::getAvailableDevices();
        const juce::ScopedLock sl(cameraInfoLock);
        cameraDeviceList = initialDevs;
        if (!initialDevs.isEmpty())
        {
            int chosenIdx = -1;
            if (preferredCameraName.isNotEmpty())
            {
                for (int i = 0; i < initialDevs.size(); ++i)
                {
                    if (initialDevs[i].equalsIgnoreCase(preferredCameraName))
                    {
                        chosenIdx = i;
                        break;
                    }
                }
            }
            if (chosenIdx < 0)
            {
                int bestScore = -9999;
                chosenIdx = 0;
                for (int i = 0; i < initialDevs.size(); ++i)
                {
                    const int sc = scoreCameraDeviceName(initialDevs[i]);
                    if (sc > bestScore)
                    {
                        bestScore = sc;
                        chosenIdx = i;
                    }
                }
            }
            cameraDeviceIndex.store(chosenIdx);
            cameraDeviceName = initialDevs[chosenIdx];
        }
        else
        {
            cameraDeviceIndex.store(-1);
            cameraDeviceName = "Nessuna videocamera";
        }
    }

    eyeServer = std::make_unique<mimo::MiMOEyeServer>(47810, 47830);
    eyeServer->onPinchTrigger = [this](int fingerIdx, float vel, bool isSecondary)
    {
        if (!eyeGesturePinchTrig || eyePhalanxDetail < 1)
            return;
        if (!isHandTriggersEnabled(isSecondary))
            return;
        static const char* kDxPinchPins[4] = { "trigger:dx_pinch_idx", "trigger:dx_pinch_mid", "trigger:dx_pinch_rng", "trigger:dx_pinch_pky" };
        static const char* kSxPinchPins[4] = { "trigger:sx_pinch_idx", "trigger:sx_pinch_mid", "trigger:sx_pinch_rng", "trigger:sx_pinch_pky" };
        const int idx = juce::jlimit(0, 3, fingerIdx);
        const juce::String pinId = isSecondary ? kSxPinchPins[idx] : kDxPinchPins[idx];
        if (!isPinEnabled("hw-eye", pinId))
            return;

        audioEngine.triggerFromSource("hw-eye", idx, vel, isSecondary, pinId);
        lastTriggerSourceCode.store(3);
        lastTriggerFingerIdx.store(idx);
        lastTriggerIsSecondary.store(isSecondary);
        setLastTriggerPin(pinId);
        triggerPulseAlpha.store(1.0f);
    };
    eyeServer->onVisionTrigger = [this](const juce::String& sourceNodeId, const juce::String& triggerPinId, int subVoice, float vel)
    {
        if (!isPinEnabled(sourceNodeId, triggerPinId))
            return;

        int srcCode = 0;
        if (sourceNodeId == "hw-brows") srcCode = 5;
        else if (sourceNodeId == "hw-eyes") srcCode = 6;
        else if (sourceNodeId == "hw-smile") srcCode = 7;
        else if (sourceNodeId == "hw-mustache") srcCode = 8;
        else if (sourceNodeId == "hw-gest-hands" || sourceNodeId == "hw-gest-face" ||
                 sourceNodeId == "hw-gest-body" || sourceNodeId == "hw-gest-social") srcCode = 9;

        const bool isSecondary = triggerPinId.contains("_sx");
        audioEngine.triggerFromSource(sourceNodeId, subVoice, vel, isSecondary, triggerPinId);
        lastTriggerSourceCode.store(srcCode);
        lastTriggerFingerIdx.store(subVoice);
        lastTriggerIsSecondary.store(isSecondary);
        setLastTriggerPin(triggerPinId);
        triggerPulseAlpha.store(1.0f);
    };
    eyeServer->startServer();
    syncVisionConfig();

    syncEyeNodeOutputsWithDetailSettings();
    lastAutoSaveTimeSec = juce::Time::getMillisecondCounterHiRes() * 0.001;
    lastKnownTransportRev = audioEngine.getGlobalTransport().getSyncRevision();
    projectDirty = false;

    juce::Component::SafePointer<MainComponent> safeThis(this);
    juce::MessageManager::callAsync([safeThis]()
    {
        if (auto* mc = safeThis.getComponent())
            mimo::data::SongProjectManager::checkCrashRecoveryOnStartup(*mc);
    });

    startTimerHz(60);
}

MainComponent::~MainComponent()
{
    saveSettings();
    juce::Desktop::getInstance().removeDarkModeSettingListener(this);
    stopTimer();
    PluginEditorWindowManager::instance().closeAllEditors();
    ScriptNodeUi::closeAllEditors();
    mimo::visual::VisualCameraInput::instance().stop();
    mimo::visual::StageOutputRouter::instance().shutdownAll();
    mimo::visual::VisualLightEngine::shutdown();
    disconnectMidiInputDevice();
    audioEngine.stopAudio();
    PluginEditorWindowManager::shutdown();
    if (eyeServer != nullptr)
        eyeServer->stopServer();
    eyeServer.reset();
    cameraWorker.reset();
    micWorker.reset();
    setLookAndFeel(nullptr);
}

void MainComponent::audioDeviceIOCallbackWithContext (const float* const* inputChannelData,
                                                      int numInputChannels,
                                                      float* const* outputChannelData,
                                                      int numOutputChannels,
                                                      int numSamples,
                                                      const juce::AudioIODeviceCallbackContext& /*context*/)
{
    if (outputChannelData != nullptr)
    {
        for (int ch = 0; ch < numOutputChannels; ++ch)
            if (outputChannelData[ch] != nullptr)
                juce::FloatVectorOperations::clear(outputChannelData[ch], numSamples);
    }

    if (inputChannelData == nullptr || numInputChannels < 1 || numSamples <= 0)
        return;

    float peak = 0.0f;
    const float* monoIn = nullptr;
    for (int ch = 0; ch < numInputChannels; ++ch)
    {
        const float* in = inputChannelData[ch];
        if (in == nullptr)
            continue;
        if (monoIn == nullptr)
            monoIn = in;
        const auto range = juce::FloatVectorOperations::findMinAndMax(in, numSamples);
        peak = std::max(peak, std::max(std::abs(range.getStart()), std::abs(range.getEnd())));
    }
    realMicPeakRaw.store(peak);

    const float db = juce::Decibels::gainToDecibels(peak, -80.0f);
    const float level = juce::jlimit(0.0f, 1.0f, (db + 58.0f) / 56.0f);

    const float current = realMicLevel.load();
    const float smoothed = (level > current) ? (current * 0.25f + level * 0.75f) : (current * 0.90f + level * 0.10f);
    realMicLevel.store(juce::jlimit(0.0f, 1.0f, smoothed));

    // Pitch Detection & Dynamic Envelope Follower (Task 4.3)
    if (monoIn != nullptr && numSamples > 0)
    {
        const auto pres = micPitchDetector.processBlock(monoIn, numSamples);
        micDetectedPitchHz.store(pres.frequencyHz);
        micDetectedMidiNote.store(pres.midiNote);
        micDetectedPitchCv.store(pres.normalizedCv);
        micDynamicEnvelope.store(pres.envelopeCv);
        micIsVoiced.store(pres.isVoiced);

        const bool micConsumerPresent = std::any_of(nodes.begin(), nodes.end(), [](const CanvasNode& n) {
            return n.id.startsWithIgnoreCase("buddy-vocal-sketch")
                || n.id.startsWithIgnoreCase("ins-single-sampler")
                || n.id.startsWithIgnoreCase("ins-beat-slicer")
                || n.id.startsWithIgnoreCase("ins-granular-cloud");
        });
        if (isMicInCanvas() || samplerRecordingActive.load(std::memory_order_relaxed) || micConsumerPresent)
        {
            audioEngine.pushMicrophoneAudio(monoIn, numSamples);
            if (isMicInCanvas())
            {
                audioEngine.setModulation("hw-mic", "pitch", pres.normalizedCv);
                audioEngine.setModulation("hw-mic", "env", pres.envelopeCv);
                audioEngine.setModulation("hw-mic", "gate", (level >= micThresholdAtomic.load()) ? 1.0f : 0.0f);
            }
        }
    }

    const float threshold = micThresholdAtomic.load();
    if (micHoldSamples > 0)
        micHoldSamples -= numSamples;

    // Modalità Continuous Retrigger / Clock (Task 4.2)
    const bool isClockMode = micContinuousRetrigger.load();
    if (level >= threshold)
    {
        bool shouldFire = false;
        if (isClockMode)
        {
            const int bpm = std::max(40, micClockBpm.load());
            const int intervalSamples = static_cast<int>(micSampleRate * (60.0 / bpm * 0.5)); // 1/8 note
            micClockSamplesElapsed += numSamples;
            if (micClockSamplesElapsed >= intervalSamples)
            {
                micClockSamplesElapsed = 0;
                shouldFire = true;
            }
        }
        else if (micArmed && micHoldSamples <= 0)
        {
            shouldFire = true;
            micArmed = false;
            micHoldSamples = static_cast<int>(micSampleRate * 0.075);
        }

        if (shouldFire && isMicInCanvas())
        {
            const float vel = juce::jlimit(0.25f, 1.0f, (level - threshold) / std::max(0.05f, 1.0f - threshold) * 0.75f + 0.25f);
            realMicVelocity.store(vel);
            realMicTriggered.store(true);
            audioEngine.triggerFromSource("hw-mic", 0, vel);
            lastTriggerSourceCode.store(2);
            triggerPulseAlpha.store(1.0f);
        }
    }
    else if (level < threshold - 0.06f)
    {
        micArmed = true;
        micClockSamplesElapsed = 0;
    }
}

void MainComponent::triggerPiezoPad(int padIndex, float velocity)
{
    if (padIndex < 0 || padIndex >= 5)
        return;

    piezoTriggerFired[padIndex] = true;
    piezoTriggerTicks[padIndex] = 8;
    lastTriggerSourceCode.store(1);
    triggerPulseAlpha.store(1.0f);
    audioEngine.triggerFromSource("hw-drum", padIndex, velocity);
    startTimerHz(60);
    repaint();
}

void MainComponent::audioDeviceAboutToStart (juce::AudioIODevice* device)
{
    if (device != nullptr && device->getCurrentSampleRate() > 0.0)
        micSampleRate = device->getCurrentSampleRate();
    micHoldSamples = 0;
    micArmed = true;
    micPitchDetector.prepare(micSampleRate);
}

void MainComponent::audioDeviceStopped() {}

bool MainComponent::isDrumInCanvas() const
{
    return std::any_of(nodes.begin(), nodes.end(), [](const CanvasNode& n) { return n.id == "hw-drum"; });
}

bool MainComponent::isMicInCanvas() const
{
    return std::any_of(nodes.begin(), nodes.end(), [](const CanvasNode& n) { return n.isIntegratedMic || n.id == "hw-mic"; });
}

bool MainComponent::isCameraInCanvas() const
{
    return std::any_of(nodes.begin(), nodes.end(), [](const CanvasNode& n) { return n.isAnyVisionNode(); });
}

static bool hasAnyEnabledItemInNode(const MainComponent::CanvasNode& n)
{
    for (const auto& grp : n.outputGroups)
    {
        if (!grp.isEnabled)
            continue;
        for (const auto& it : grp.items)
            if (it.isEnabled)
                return true;
    }
    return false;
}

bool MainComponent::isAnyHandModuleInCanvas() const
{
    return std::any_of(nodes.begin(), nodes.end(), [](const CanvasNode& n) {
        return n.isHandVisionNode() || ((n.id == "hw-gest-hands" || n.id == "hw-gest-social") && hasAnyEnabledItemInNode(n));
    });
}

bool MainComponent::isAnyFaceModuleInCanvas() const
{
    return std::any_of(nodes.begin(), nodes.end(), [](const CanvasNode& n) {
        return n.isFaceVisionNode() || (n.id == "hw-gest-face" && hasAnyEnabledItemInNode(n));
    });
}

bool MainComponent::isAnyBodyModuleInCanvas() const
{
    return std::any_of(nodes.begin(), nodes.end(), [](const CanvasNode& n) {
        return n.isBodyVisionNode() || ((n.id == "hw-gest-body" || n.id == "hw-gest-social") && hasAnyEnabledItemInNode(n));
    });
}

bool MainComponent::isHandEnabled(bool isSecondary) const
{
    const juce::String rootId = isSecondary ? "eye_sx" : "eye_dx";
    for (const auto& n : nodes)
        if (n.isHandVisionNode())
            for (const auto& grp : n.outputGroups)
                if (grp.id == rootId)
                    return grp.isEnabled;
    return true;
}

bool MainComponent::isHandTriggersEnabled(bool isSecondary) const
{
    if (!isHandEnabled(isSecondary))
        return false;

    const juce::String trigId = isSecondary ? "eye_sx_pinches" : "eye_dx_pinches";
    for (const auto& n : nodes)
        if (n.isHandVisionNode())
            for (const auto& grp : n.outputGroups)
                if (grp.id == trigId)
                    return grp.isEnabled;
    return true;
}

bool MainComponent::isGroupEnabled(const juce::String& groupId) const
{
    for (const auto& n : nodes)
    {
        if (n.isAnyVisionNode() || n.id == "hw-drum")
        {
            for (const auto& grp : n.outputGroups)
            {
                if (grp.id == groupId)
                {
                    if (!grp.parentGroup.isEmpty())
                    {
                        for (const auto& pGrp : n.outputGroups)
                            if (pGrp.id == grp.parentGroup && !pGrp.isEnabled)
                                return false;
                    }
                    return grp.isEnabled;
                }
            }
        }
    }
    return true;
}

bool MainComponent::isPinEnabled(const juce::String& nodeId, const juce::String& pinId) const
{
    for (const auto& n : nodes)
    {
        const bool matchNode = (n.id == nodeId) ||
                               ((nodeId == "hw-eye" || nodeId == "hw-webcam") && n.isHandVisionNode());
        if (!matchNode)
            continue;
        if (n.isBypassed)
            return false;

        for (const auto& grp : n.outputGroups)
        {
            for (const auto& item : grp.items)
            {
                if (item.pinId == pinId)
                {
                    if (!grp.isEnabled || !item.isEnabled)
                        return false;
                    if (!grp.parentGroup.isEmpty())
                    {
                        for (const auto& pGrp : n.outputGroups)
                            if (pGrp.id == grp.parentGroup && !pGrp.isEnabled)
                                return false;
                    }
                    return true;
                }
            }
        }
    }
    return true;
}

void MainComponent::timerCallback()
{
    mimo::visual::VisualLightEngine::instance().publishTelemetry(
        audioEngine.getMasterPeak(),
        static_cast<float>(micClockBpm.load()),
        0.0f,
        micDetectedPitchCv.load(),
        micIsVoiced.load(),
        latestEyeState.palmX,
        latestEyeState.palmY,
        latestEyeState.palmZ,
        latestEyeState.fist);

    VisualModuleUi::syncStageProjectorFromGraph(*this);

    bool needsRepaint = false;
    for (const auto& n : nodes)
    {
        if (CanvasGraphHelper::isVisualNodeId(n.id))
        {
            needsRepaint = true;
            break;
        }
    }
    if (hasNewExternalMidiNote.exchange(false))
    {
        const int mNote = juce::jlimit(0, 127, lastMidiNoteReceived.load());
        const float mVel = juce::jlimit(0.0f, 1.0f, lastMidiVelReceived.load());
        const float pitchCv = juce::jlimit(0.0f, 1.0f, static_cast<float>(mNote - 36) / 48.0f);
        for (auto& n : nodes)
        {
            if (n.id.startsWith("hw-midi-keyboard"))
            {
                if (n.directParams.size() >= 3)
                {
                    n.directParams[0].value = static_cast<float>(mNote);
                    n.directParams[1].value = pitchCv;
                    n.directParams[2].value = mVel;
                }
            }
        }
        triggerPulseAlpha.store(1.0f);
        lastTriggerSourceCode.store(4);
        needsRepaint = true;
    }
    if (hasNewExternalMidiPitchWheel.exchange(false))
    {
        const float pw = juce::jlimit(0.0f, 1.0f, lastMidiPitchWheel.load());
        for (auto& n : nodes)
        {
            bool hasPitchCable = false;
            for (const auto& c : cables)
            {
                if (c.targetNodeId == n.id && (c.targetPinId == "param:direct.pitch_bend" || c.targetPinId == "mod:pitch_bend"))
                {
                    hasPitchCable = true;
                    break;
                }
            }
            if (hasPitchCable)
                continue;
            for (auto& dp : n.directParams)
            {
                if (dp.key == "pitch_bend")
                {
                    dp.setFromNormalized(pw);
                    audioEngine.setModulation(n.id, "pitch_bend", pw);
                    needsRepaint = true;
                }
            }
        }
    }
    if (hasNewExternalMidiModWheel.exchange(false))
    {
        const float mw = juce::jlimit(0.0f, 1.0f, lastMidiModWheel.load());
        for (auto& n : nodes)
        {
            if (n.type != NodeType::NestedEffect)
                continue;
            bool hasModCable = false;
            for (const auto& c : cables)
            {
                if (c.targetNodeId == n.id && (c.targetPinId == "param:direct.mod_wheel" || c.targetPinId == "mod:mod_wheel"))
                {
                    hasModCable = true;
                    break;
                }
            }
            if (hasModCable)
                continue;
            for (auto& dp : n.directParams)
            {
                if (dp.key == "mod_wheel")
                {
                    dp.setFromNormalized(mw);
                    audioEngine.setModulation(n.id, "mod_wheel", mw);
                    needsRepaint = true;
                    break;
                }
            }
        }
    }
    PluginBridgeUi::pollVst3NodesUiSync(*this, needsRepaint);
    ScriptNodeUi::pollLuaNodesUiSync(*this, needsRepaint);
    const int curVstVer = dsp::PluginHostManager::instance().getScanVersion();
    if (curVstVer != lastObservedVst3CatalogVersion)
    {
        lastObservedVst3CatalogVersion = curVstVer;
        initCatalogs();
        communityState.marketplace.syncScannedVst3Plugins();
        needsRepaint = true;
    }
    const int curMktVer = communityState.marketplace.getCatalogVersion();
    if (curMktVer != lastObservedMarketplaceVersion)
    {
        lastObservedMarketplaceVersion = curMktVer;
        needsRepaint = true;
    }
    if (dsp::PluginHostManager::instance().isScanning() || communityState.marketplace.isRefreshing())
        needsRepaint = true;
    CanvasAnimation::updateTimerTick(*this, needsRepaint);
    if (needsRepaint)
        repaint();
}

void MainComponent::initCatalogs()
{
    PresetCatalog::initCatalogs(instrumentCatalog, effectCatalog, utilityCatalog);
}

void MainComponent::syncAudioRoutes()
{
    PluginEditorWindowManager::instance().closeOrphanedEditors(nodes);
    PluginBridgeUi::captureAllVst3NodeStates(*this);

    // Normalizza i cavi legacy e i collegamenti inst:in sugli strumenti
    for (auto& c : cables)
    {
        if (c.sourcePinId == "note:out")
            c.sourcePinId = "midi:out";

        for (const auto& n : nodes)
        {
            if (n.id == c.targetNodeId && n.type == NodeType::InstrumentNode && !CanvasGraphHelper::isUtilityNodeId(n.id))
            {
                if (c.targetPinId == "audio:in" || c.targetPinId == "inst:out")
                    c.targetPinId = "inst:in";
            }
        }
    }

    // Regola Ibrida Punto 1: aggiorna flag hasHardwareInstLink per ogni Strumento e rimuove eventuali cavi audio:out orfani
    for (auto& n : nodes)
    {
        const bool isUtilityNode = CanvasGraphHelper::isUtilityNodeId(n.id);
        n.hasHardwareInstLink = false;
        if (n.type == NodeType::InstrumentNode && !isUtilityNode)
        {
            for (const auto& c : cables)
            {
                if (c.targetNodeId == n.id && c.targetPinId == "inst:in")
                {
                    n.hasHardwareInstLink = true;
                    break;
                }
            }
        }
    }
    cables.erase(std::remove_if(cables.begin(), cables.end(),
        [&](const CanvasCable& c) {
            if (c.sourcePinId != "audio:out")
                return false;
            for (const auto& n : nodes)
                if (n.id == c.sourceNodeId && n.hasHardwareInstLink)
                    return true;
            return false;
        }), cables.end());

    // Raccogli tutti i moduli collegati a MiMO Core (rockpi) per creare/aggiornare le sezioni automatiche del Mixer
    struct MimoConn { juce::String sourceId; juce::String label; juce::String targetPin; };
    std::vector<MimoConn> mimoConns;
    for (const auto& c : cables)
    {
        if (c.targetNodeId == "rockpi" && !c.isModulation)
        {
            bool alreadyAdded = false;
            for (const auto& mc : mimoConns)
                if (mc.sourceId == c.sourceNodeId) { alreadyAdded = true; break; }
            if (!alreadyAdded)
            {
                juce::String srcLabel = c.sourceNodeId;
                for (const auto& sn : nodes)
                    if (sn.id == c.sourceNodeId) { srcLabel = sn.label; break; }
                mimoConns.push_back({ c.sourceNodeId, srcLabel, c.targetPinId });
            }
        }
    }
    std::sort(mimoConns.begin(), mimoConns.end(), [](const MimoConn& a, const MimoConn& b) {
        return a.targetPin < b.targetPin;
    });

    for (auto& n : nodes)
    {
        if (n.type == NodeType::SongMixer)
        {
            std::vector<MixerChannel> prevAuto;
            std::vector<MixerChannel> prevOpen;
            for (const auto& ch : n.mixerChannels)
            {
                if (ch.isAutoMimo) prevAuto.push_back(ch);
                else prevOpen.push_back(ch);
            }

            std::vector<MixerChannel> rebuilt;
            for (const auto& mc : mimoConns)
            {
                MixerChannel ch;
                bool foundPrev = false;
                for (const auto& pa : prevAuto)
                {
                    if (pa.boundSourceNodeId == mc.sourceId)
                    {
                        ch = pa;
                        foundPrev = true;
                        break;
                    }
                }
                ch.label = mc.label;
                ch.isAutoMimo = true;
                ch.boundSourceNodeId = mc.sourceId;
                ch.inputPinId = "";
                if (!foundPrev)
                {
                    ch.eqLow = 0.0f; ch.eqMid = 0.0f; ch.eqHigh = 0.0f;
                    ch.volume = 1.0f; ch.mute = false; ch.solo = false; ch.pan = 0.0f;
                }
                rebuilt.push_back(ch);
            }

            if (prevOpen.empty())
            {
                MixerChannel openCh;
                openCh.label = "Canale 1";
                openCh.isAutoMimo = false;
                openCh.inputPinId = "audio:ch1";
                rebuilt.push_back(openCh);
            }
            else
            {
                for (size_t i = 0; i < prevOpen.size(); ++i)
                {
                    auto openCh = prevOpen[i];
                    openCh.isAutoMimo = false;
                    openCh.boundSourceNodeId = "";
                    openCh.inputPinId = "audio:ch" + juce::String(static_cast<int>(i) + 1);
                    rebuilt.push_back(openCh);
                }
            }

            n.mixerChannels = std::move(rebuilt);
            const int numCh = static_cast<int>(n.mixerChannels.size());
            n.size = { 10.0f + static_cast<float>(numCh) * 92.0f + 4.0f + 86.0f + 12.0f, 496.0f };
        }
    }

    std::vector<mimo::audio::NodeAudioRoute> routes;
    routes.reserve(cables.size());
    for (const auto& c : cables)
        routes.push_back({ c.sourceNodeId, c.sourcePinId, c.targetNodeId, c.targetPinId, c.isModulation });

    std::vector<mimo::audio::NodeGraphDescriptor> descriptors;
    descriptors.reserve(nodes.size());
    for (const auto& n : nodes)
    {
        mimo::audio::NodeGraphDescriptor d;
        d.id = n.id;
        d.label = n.label;
        d.category = n.subtitle;
        d.engine = n.instrumentEngine;
        d.isUtility = CanvasGraphHelper::isUtilityNodeId(n.id);
        d.isEffect = (n.type == NodeType::NestedEffect);
        d.isHardware = (n.type == NodeType::HardwareModule);
        d.isInstrument = (n.type == NodeType::InstrumentNode && !d.isUtility);
        d.isBypassed = n.isBypassed;
        d.toneNumber = n.toneNumber;
        d.sf2FilePath = n.sf2FilePath;
        d.vst3PluginId = n.vst3PluginId;
        d.vst3PluginPath = n.vst3PluginPath;
        d.vst3StateBase64 = n.vst3StateBase64;
        d.vst3MacroCount = n.vst3MacroCount;
        d.vst3MacroParamIndices = n.vst3MacroParamIndices;
        d.luaScriptPath = n.luaScriptPath;
        d.luaScriptInline = n.luaScriptInline;
        d.sampleFilePath = n.sampleFilePath;
        if (SamplerModuleUi::isFolderSamplerId(n.id))
            d.folderSamplePaths = SamplerModuleUi::getFilteredSamplePaths(n);
        else if (LibraryDeckUi::isHandledId(n.id))
            d.folderSamplePaths = LibraryDeckUi::getFilteredPaths(n);
        d.samplerMode = n.samplerMode;
        d.samplerReverse = n.samplerReverse;
        d.samplerLoop = n.samplerLoop;
        d.samplerSliceCount = n.samplerSliceCount;
        d.granularFreeze = n.granularFreeze;
        d.padSamplePaths = n.padSamplePaths;
        if (n.type == NodeType::SongMixer)
        {
            d.mixerTotalChannels = static_cast<int>(n.mixerChannels.size());
            for (const auto& ch : n.mixerChannels)
                if (ch.isAutoMimo && ch.boundSourceNodeId.isNotEmpty())
                    d.mixerAutoMimoSourceIds.push_back(ch.boundSourceNodeId);
        }
        descriptors.push_back(d);
    }

    audioEngine.syncGraph(descriptors, routes);

    bool anyRec = false;
    for (const auto& n : nodes)
        if (n.samplerRecording) { anyRec = true; break; }
    samplerRecordingActive.store(anyRec, std::memory_order_relaxed);

    // Sincronizza tutti i parametri dei canali del Mixer sul DSP dopo il rebuild del grafo
    for (const auto& n : nodes)
    {
        if (n.type == NodeType::SongMixer)
        {
            for (size_t i = 0; i < n.mixerChannels.size(); ++i)
            {
                const auto& ch = n.mixerChannels[i];
                const juce::String p = "ch" + juce::String(static_cast<int>(i) + 1) + ".";
                audioEngine.setModulation(n.id, p + "low",  (ch.eqLow + 18.0f) / 36.0f);
                audioEngine.setModulation(n.id, p + "mid",  (ch.eqMid + 18.0f) / 36.0f);
                audioEngine.setModulation(n.id, p + "high", (ch.eqHigh + 18.0f) / 36.0f);
                audioEngine.setModulation(n.id, p + "pan",  (ch.pan + 1.0f) * 0.5f);
                audioEngine.setModulation(n.id, p + "vol",  ch.volume / 1.5f);
                audioEngine.setModulation(n.id, p + "mute", ch.mute ? 1.0f : 0.0f);
                audioEngine.setModulation(n.id, p + "solo", ch.solo ? 1.0f : 0.0f);
            }
            if (!n.directParams.empty())
                audioEngine.setModulation(n.id, "master", n.directParams[0].value / 1.5f);
        }
        else if (n.type == NodeType::InstrumentNode)
        {
            for (const auto& p : n.directParams)
            {
                if (p.key == "program" || p.key == "bank")
                    continue;

                bool isModulated = false;
                const juce::String paramPin = "param:direct." + p.key;
                const juce::String modPin = "mod:" + p.key;
                for (const auto& c : cables)
                {
                    if (c.targetNodeId == n.id && (c.targetPinId == paramPin || c.targetPinId == modPin))
                    {
                        isModulated = true;
                        break;
                    }
                }
                if (!isModulated)
                    audioEngine.setModulation(n.id, p.key, p.getNormalized());
            }
        }
        else if (n.type == NodeType::NestedEffect)
        {
            for (const auto& p : n.directParams)
            {
                bool isModulated = false;
                const juce::String paramPin = "param:direct." + p.key;
                const juce::String modPin = "mod:" + p.key;
                for (const auto& c : cables)
                {
                    if (c.targetNodeId == n.id && (c.targetPinId == paramPin || c.targetPinId == modPin))
                    {
                        isModulated = true;
                        break;
                    }
                }
                if (!isModulated)
                    audioEngine.setModulation(n.id, p.key, p.getNormalized());
            }
            for (const auto& blk : n.innerBlocks)
            {
                for (const auto& p : blk.params)
                {
                    bool isModulated = false;
                    const juce::String modPin = "mod:" + p.key;
                    for (const auto& c : cables)
                    {
                        if (c.targetNodeId == n.id && c.targetPinId == modPin)
                        {
                            isModulated = true;
                            break;
                        }
                    }
                    if (!isModulated)
                        audioEngine.setModulation(n.id, p.key, p.getNormalized());
                }
            }
        }
        else if (n.id.startsWithIgnoreCase("buddy-steps"))
        {
            for (const auto& p : n.directParams)
                if (p.key == "steps")
                    audioEngine.setNodeSteps(n.id, juce::jlimit(1, 64, juce::roundToInt(p.value)));
        }
        else if (n.id.startsWithIgnoreCase("buddy-bpm") || CanvasStage14Modules::isClockedMasterId(n.id) || CanvasStage14Modules::isPhraseDirectorId(n.id))
        {
            for (const auto& p : n.directParams)
                if (p.key == "bpm")
                    audioEngine.setNodeBpm(n.id, p.value);
        }
        else if (n.id.startsWithIgnoreCase("buddy-chord"))
        {
            int curRoot = 0, curType = 0;
            for (const auto& p : n.directParams)
            {
                if (p.key == "root") curRoot = juce::jlimit(0, 11, juce::roundToInt(p.value));
                else if (p.key == "type") curType = juce::jlimit(0, 7, juce::roundToInt(p.value));
            }
            audioEngine.setNodeChord(n.id, curRoot, curType);
        }
        else if (n.id.startsWithIgnoreCase("buddy-math"))
        {
            for (const auto& p : n.directParams)
                audioEngine.setModulation(n.id, p.key, p.value);
        }
        else if (n.id.startsWithIgnoreCase("buddy-invert"))
        {
            for (const auto& p : n.directParams)
                audioEngine.setModulation(n.id, p.key, p.value);
        }

        if (CanvasGraphHelper::supportsTriggerModeSelector(n.id))
            audioEngine.setNodeTriggerMode(n.id, n.triggerInResetMode);
    }

    for (auto& n : nodes)
    {
        if (n.id.containsIgnoreCase("drum-grid") || n.id.containsIgnoreCase("drum_grid") ||
            n.id.containsIgnoreCase("piano-roll") || n.id.containsIgnoreCase("piano_roll") ||
            (n.id.containsIgnoreCase("sequencer") && !n.id.containsIgnoreCase("circle") && !n.id.containsIgnoreCase("stochas")))
        {
            const int activeSteps = audioEngine.getSequencerStepCountForNode(n.id);
            CanvasGraphHelper::syncSequencerNodeWidthForSteps(n, activeSteps);
        }
        else if (CanvasStage14Modules::isPhraseDirectorId(n.id))
        {
            CanvasStage14Modules::syncPhraseNodeWidth(n, audioEngine.getPhraseUiState(n.id).activeBlocks);
        }
    }
}

void MainComponent::initDefaultStudioGraph()
{
    PresetCatalog::initDefaultStudioGraph(nodes, cables, effectCatalog);
    syncAudioRoutes();
}

void MainComponent::initDefaultLivePresets()
{
    PresetCatalog::initDefaultLivePresets(photoAlbum, sceneSlots, nodes, cables);
    activeSceneSlot = 0;
}

void MainComponent::toggleLooper()
{
    const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
    if (looperState == LooperState::Idle)
    {
        looperStartTime = now;
        looperState = LooperState::Recording;
    }
    else if (looperState == LooperState::Recording)
    {
        looperDurationSec = std::max(0.5, now - looperStartTime);
        looperStartTime = now;
        looperState = LooperState::Playing;
    }
    else if (looperState == LooperState::Playing)
    {
        looperState = LooperState::Overdubbing;
    }
    else if (looperState == LooperState::Overdubbing)
    {
        looperState = LooperState::Playing;
    }
    repaint();
}

void MainComponent::clearLooper()
{
    looperState = LooperState::Idle;
    looperSweepProgress = 0.0f;
    repaint();
}

void MainComponent::triggerSceneSlot(int slotIdx, bool preserveDirectors)
{
    if (slotIdx < 0 || slotIdx >= 5)
        return;

    const auto& slot = sceneSlots[static_cast<size_t>(slotIdx)];
    if (slot.isValid)
    {
        std::vector<CanvasNode> preservedNodes;
        std::vector<CanvasCable> preservedCables;

        if (preserveDirectors)
        {
            for (const auto& n : nodes)
            {
                if (CanvasStage14Modules::isClockedMasterId(n.id) ||
                    CanvasStage14Modules::isPhraseDirectorId(n.id))
                {
                    preservedNodes.push_back(n);
                }
            }
            for (const auto& c : cables)
            {
                const bool srcIsDir = CanvasStage14Modules::isClockedMasterId(c.sourceNodeId) ||
                                      CanvasStage14Modules::isPhraseDirectorId(c.sourceNodeId);
                const bool dstIsDir = CanvasStage14Modules::isClockedMasterId(c.targetNodeId) ||
                                      CanvasStage14Modules::isPhraseDirectorId(c.targetNodeId);
                if (srcIsDir || dstIsDir)
                    preservedCables.push_back(c);
            }
        }

        nodes = slot.snapshot.nodes;
        cables = slot.snapshot.cables;
        groups = slot.snapshot.groups;

        if (preserveDirectors && !preservedNodes.empty())
        {
            for (const auto& dn : preservedNodes)
            {
                auto it = std::find_if(nodes.begin(), nodes.end(),
                                       [&](const CanvasNode& x) { return x.id == dn.id; });
                if (it == nodes.end())
                    nodes.push_back(dn);
                else
                    *it = dn;
            }

            auto nodeExists = [&](const juce::String& nid) {
                return std::any_of(nodes.begin(), nodes.end(),
                                   [&](const CanvasNode& x) { return x.id == nid; });
            };

            for (const auto& pc : preservedCables)
            {
                if (!nodeExists(pc.sourceNodeId) || !nodeExists(pc.targetNodeId))
                    continue;
                const bool dup = std::any_of(cables.begin(), cables.end(), [&](const CanvasCable& existing) {
                    return existing.sourceNodeId == pc.sourceNodeId && existing.sourcePinId == pc.sourcePinId &&
                           existing.targetNodeId == pc.targetNodeId && existing.targetPinId == pc.targetPinId;
                });
                if (!dup)
                    cables.push_back(pc);
            }
        }

        selectedNodeIds.clear();
        selectedNodeId.clear();
        activeSceneSlot = slotIdx;
        syncAudioRoutes();
        updateHardwareDeviceStates();
        repaint();
        return;
    }

    activeSceneSlot = slotIdx;
    repaint();
}

juce::String MainComponent::getSoundNameForId(int soundId)
{
    switch (soundId)
    {
        case 0: return "Cassa";
        case 1: return "Rullante";
        case 2: return "Charleston";
        case 3: return "Percussione";
        case 4: return "Piano Do3";
        case 5: return "Piano Re3";
        case 6: return "Piano Mi3";
        case 7: return "Piano Sol3";
        case 8: return "Piano La3";
        case 9: return "Piano Do4";
        case 10: return "Synth Lead";
        case 11: return "Pad Gessetto";
        case 12: return "808 Sub";
        case 13: return "Latta Giocattolo";
        case 14: return "Carillon";
        default: return "Voce " + juce::String(soundId);
    }
}

void MainComponent::setAppMasterVolume(float newVolume)
{
    const float clamped = juce::jlimit(0.0f, 2.0f, newVolume);
    appMasterVolume.store(clamped);
    audioEngine.setMasterVolume(clamped);
    synthMasterGain.store(clamped);

    for (auto& n : nodes)
    {
        if (n.type == NodeType::MasterOut && !n.directParams.empty())
        {
            n.directParams[0].value = juce::jlimit(-48.0f, 6.0f, juce::Decibels::gainToDecibels(clamped, -48.0f));
            break;
        }
    }
    repaint();
}

void MainComponent::saveSettings()
{
    const auto dir = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("MiMOHub");
    dir.createDirectory();
    auto f = dir.getChildFile("settings.txt");
    juce::String txt;
    txt << "volume=" << juce::String(appMasterVolume.load(), 3) << "\n"
        << "darkMode=" << juce::String(isDarkMode ? 1 : 0) << "\n"
        << "preferredCameraName=" << preferredCameraName << "\n"
        << "cameraMirror=" << juce::String(cameraMirror ? 1 : 0) << "\n"
        << "cameraFovMode=" << juce::String(cameraFovMode) << "\n"
        << "visionFastRes=" << juce::String(visionFastRes ? 1 : 0) << "\n"
        << "eyeHandFilter=" << juce::String(eyeHandFilter) << "\n"
        << "eyeInvertSides=" << juce::String(eyeInvertSides ? 1 : 0) << "\n"
        << "eyePinchSensitivity=" << juce::String(eyePinchSensitivity, 2) << "\n"
        << "themeName=" << ThemeManager::instance().getActiveThemeId() << "\n"
        << "creatorMode=" << juce::String(creatorModeEnabled ? 1 : 0) << "\n";
    f.replaceWithText(txt);
}

void MainComponent::loadSettings()
{
    const auto f = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("MiMOHub").getChildFile("settings.txt");
    if (f.existsAsFile())
    {
        const auto lines = juce::StringArray::fromLines(f.loadFileAsString());
        for (const auto& l : lines)
        {
            if (l.startsWithIgnoreCase("volume="))
            {
                const float v = l.fromFirstOccurrenceOf("volume=", false, false).getFloatValue();
                if (v >= 0.05f && v <= 2.0f)
                    appMasterVolume.store(v);
            }
            else if (l.startsWithIgnoreCase("darkMode="))
            {
                isDarkMode = (l.fromFirstOccurrenceOf("darkMode=", false, false).getIntValue() != 0);
                MiMOLookAndFeel::setDarkMode(isDarkMode);
            }
            else if (l.startsWithIgnoreCase("preferredCameraName="))
            {
                preferredCameraName = l.fromFirstOccurrenceOf("preferredCameraName=", false, false).trim();
            }
            else if (l.startsWithIgnoreCase("cameraMirror="))
            {
                cameraMirror = (l.fromFirstOccurrenceOf("cameraMirror=", false, false).getIntValue() != 0);
            }
            else if (l.startsWithIgnoreCase("cameraFovMode="))
            {
                cameraFovMode = juce::jlimit(0, 3, l.fromFirstOccurrenceOf("cameraFovMode=", false, false).getIntValue());
            }
            else if (l.startsWithIgnoreCase("visionFastRes="))
            {
                visionFastRes = (l.fromFirstOccurrenceOf("visionFastRes=", false, false).getIntValue() != 0);
            }
            else if (l.startsWithIgnoreCase("eyeHandFilter="))
            {
                eyeHandFilter = juce::jlimit(0, 2, l.fromFirstOccurrenceOf("eyeHandFilter=", false, false).getIntValue());
            }
            else if (l.startsWithIgnoreCase("eyeInvertSides="))
            {
                eyeInvertSides = (l.fromFirstOccurrenceOf("eyeInvertSides=", false, false).getIntValue() != 0);
            }
            else if (l.startsWithIgnoreCase("eyePinchSensitivity="))
            {
                const float ps = l.fromFirstOccurrenceOf("eyePinchSensitivity=", false, false).getFloatValue();
                if (ps >= 0.60f && ps <= 1.60f)
                    eyePinchSensitivity = ps;
            }
            else if (l.startsWithIgnoreCase("themeName="))
            {
                const juce::String tn = l.fromFirstOccurrenceOf("themeName=", false, false).trim();
                if (tn.isNotEmpty())
                {
                    ThemeManager::instance().loadThemeByIdOrName(tn);
                    MiMOLookAndFeel::applyActiveTheme();
                }
            }
            else if (l.startsWithIgnoreCase("creatorMode="))
            {
                creatorModeEnabled = (l.fromFirstOccurrenceOf("creatorMode=", false, false).getIntValue() != 0);
            }
        }
    }
}

bool MainComponent::detectSystemDarkMode()
{
   #if JUCE_WINDOWS
    const juce::String regKey = "HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize\\AppsUseLightTheme";
    if (juce::WindowsRegistry::valueExists(regKey))
    {
        const juce::String val = juce::WindowsRegistry::getValue(regKey, "0");
        return (val.getIntValue() == 0);
    }
   #endif

    if (juce::Desktop::getInstance().isDarkModeActive())
        return true;

    return true;
}

void MainComponent::darkModeSettingChanged()
{
    setDarkMode(detectSystemDarkMode());
}

void MainComponent::setDarkMode(bool dark)
{
    isDarkMode = dark;
    MiMOLookAndFeel::setDarkMode(isDarkMode);
    paperTextureCache = juce::Image();
    repaint();
}

void MainComponent::toggleDarkMode()
{
    setDarkMode(!isDarkMode);
}

void MainComponent::paint(juce::Graphics& g)
{
    MiMOLookAndFeel::drawPaperTexture(g, getLocalBounds(), paperTextureCache);

    if (activeTab == ActiveTab::Studio)
    {
        CanvasRenderer::paintStudioCanvas(g, *this);
        SidebarComponent::paintRightSidebar(g, *this);
        ProjectBarHud::paint(g, *this);
    }
    else if (activeTab == ActiveTab::Live)
    {
        LiveAlbumView::paintLiveAlbumView(g, *this);
    }
    else if (activeTab == ActiveTab::Community)
    {
        CommunityView::paint(g, *this);
    }
    else
    {
        DesignWorkbenchView::paint(g, *this);
    }

    if (editingSlotIndex >= 0)
    {
        juce::Rectangle<float> saveBtn(static_cast<float>(getWidth()) * 0.5f - 195.0f, 16.0f, 390.0f, 44.0f);
        MiMOLookAndFeel::drawSketchBox(g, saveBtn, 99, MiMOLookAndFeel::crayonSage, 0.90f,
                                       MiMOLookAndFeel::fountainInk, 2.4f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(15.0f, juce::Font::bold));
        g.drawText("[OK] TORNA AL LIVE  //  Scena S" + juce::String(editingSlotIndex + 1) + " Salvata",
                   saveBtn.toNearestInt(), juce::Justification::centred);
    }

    if (expandedNodeId.isNotEmpty())
    {
        for (const auto& n : nodes)
        {
            if (n.id == expandedNodeId)
            {
                CanvasRenderer::paintNestedModal(g, *this, n);
                break;
            }
        }
    }

    if (hasPendingPolaroid)
        LiveAlbumView::paintPolaroidOverlay(g, *this);

    if (dragMode == DragMode::DragSidebarItem)
    {
        juce::Rectangle<float> ghost(currentMousePos.x - 85.0f, currentMousePos.y - 22.0f, 170.0f, 44.0f);
        MiMOLookAndFeel::drawSketchBox(g, ghost, 777, draggedCatalogItem.colour, 0.85f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(13.5f, juce::Font::bold));
        g.drawText(draggedCatalogItem.name, ghost.toNearestInt(), juce::Justification::centred);
    }
    else if (dragMode == DragMode::DragPolaroid)
    {
        const juce::Rectangle<float> ghost(currentMousePos.x - 58.0f, currentMousePos.y - 71.0f, 116.0f, 142.0f);
        juce::Graphics::ScopedSaveState gs(g);
        g.addTransform(juce::AffineTransform::rotation(-0.04f, ghost.getCentreX(), ghost.getCentreY()));
        ui::drawPolaroidPaper(g, ghost, 4.5f, MiMOLookAndFeel::familyTempo, 1.8f, 1.35f);
        ui::drawPolaroidPhotoWell(g, { ghost.getX() + 8.0f, ghost.getY() + 8.0f, 100.0f, 92.0f }, draggedPolaroid.previewImage);
        ui::drawMarkerHandwriting(g, { ghost.getX() + 6.0f, ghost.getY() + 104.0f, 104.0f, 30.0f },
                                  draggedPolaroid.title, 12.5f);
    }

    BottomDock::paintBottomDockAndSlots(g, *this);
    QwertyKeyboardController::paintFloatingHud(g, *this);

    if (visionFullMonitorOpen)
        MiMOEyeDrawer::drawFullCameraMonitor(g, *this);
    else if (eyeDrawerOpen)
        MiMOEyeDrawer::drawModernFlatEyeModal(g, *this);

    if (audioStudioModalOpen)
        AudioStudioModal::paint(g, *this);

    if (pianoRollDrawerNodeId.isNotEmpty())
        PianoRollDrawer::paint(g, *this);

    if (shortcutsModalOpen)
        ShortcutsModal::paint(g, *this);

    if (colorLegendModalOpen)
        ColorLegendModal::paint(g, *this);

    if (libraryModalOpen)
        LibrarySettingsModal::paintLibraryManager(g, *this);

    if (libraryWizardOpen)
        LibrarySettingsModal::paintOnboardingWizard(g, *this);
}

void MainComponent::resized() {}

void MainComponent::mouseDown(const juce::MouseEvent& e)
{
    currentMousePos = e.position;

    if (libraryWizardOpen)
    {
        if (LibrarySettingsModal::handleOnboardingWizardMouseDown(*this, e.position))
            return;
    }

    if (libraryModalOpen)
    {
        if (LibrarySettingsModal::handleLibraryManagerMouseDown(*this, e.position))
            return;
    }

    if (colorLegendModalOpen)
    {
        if (ColorLegendModal::handleMouseDown(*this, e.position))
            return;
    }

    if (shortcutsModalOpen)
    {
        if (ShortcutsModal::handleMouseDown(*this, e.position))
            return;
    }

    if (audioStudioModalOpen)
    {
        if (AudioStudioModal::handleMouseDown(*this, e.position))
            return;
    }

    if (pianoRollDrawerNodeId.isNotEmpty())
    {
        if (PianoRollDrawer::handleMouseDown(*this, e.position, e))
            return;
    }

    if (visionFullMonitorOpen)
    {
        if (MiMOEyeDrawer::handleFullMonitorMouseDown(*this, e.position))
            return;
    }

    if (eyeDrawerOpen)
    {
        if (MiMOEyeDrawer::handleMouseDown(*this, e.position))
            return;
    }

    if (expandedNodeId.isNotEmpty())
    {
        if (CanvasRenderer::handleNestedModalMouseDown(*this, e.position))
            return;
    }

    if (editingSlotIndex >= 0)
    {
        juce::Rectangle<float> saveBtn(static_cast<float>(getWidth()) * 0.5f - 195.0f, 16.0f, 390.0f, 44.0f);
        if (saveBtn.contains(e.position))
        {
            activeTab = ActiveTab::Live;
            editingSlotIndex = -1;
            repaint();
            return;
        }
    }

    if (e.position.y >= static_cast<float>(getHeight() - 136))
    {
        if (BottomDock::handleDockMouseDown(*this, e.position, e))
            return;
    }

    if (activeTab == ActiveTab::Live)
    {
        LiveAlbumView::handleLiveMouseDown(*this, e.position, e);
        return;
    }

    if (activeTab == ActiveTab::Community)
    {
        CommunityView::handleMouseDown(*this, e.position, e);
        return;
    }

    if (activeTab == ActiveTab::Design)
    {
        DesignWorkbenchView::handleMouseDown(*this, e.position, e);
        return;
    }

    if (activeTab == ActiveTab::Studio)
    {
        if (hasPendingPolaroid)
        {
            if (LiveAlbumView::handlePolaroidMouseDown(*this, e.position))
                return;
        }

        if (ProjectBarHud::handleMouseDown(*this, e.position))
            return;

        if (sidebarOpen)
        {
            if (SidebarComponent::handleMouseDown(*this, e.position, e))
                return;
            if (e.position.x >= static_cast<float>(getWidth() - 308))
                return;
        }
        else
        {
            if (SidebarComponent::getSidebarToggleBounds(getWidth(), getHeight(), false).contains(e.position))
            {
                if (SidebarComponent::handleMouseDown(*this, e.position, e))
                    return;
            }
        }

        CanvasInteraction::handleMouseDown(*this, e);
    }
}

void MainComponent::mouseMove(const juce::MouseEvent& e)
{
    currentMousePos = e.position;

    const bool modalOpen = libraryWizardOpen || libraryModalOpen || colorLegendModalOpen ||
                           shortcutsModalOpen || visionFullMonitorOpen || eyeDrawerOpen ||
                           expandedNodeId.isNotEmpty();
    if (!modalOpen && BottomDock::handleDockMouseMove(*this, e.position))
    {
        liveHoveredTip.clear();
        liveHoveredRect = {};
        communityState.hoveredTip.clear();
        communityState.hoveredTipRect = {};
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
        repaint();
        return;
    }
    if (dockHoveredTabIdx != -1 || dockHoveredKey.isNotEmpty())
    {
        dockHoveredTabIdx = -1;
        dockHoveredKey.clear();
        dockHoveredTip.clear();
        dockHoveredRect = {};
        repaint();
    }

    if (!modalOpen && activeTab == ActiveTab::Live)
    {
        LiveAlbumView::handleLiveMouseMove(*this, e.position);
        return;
    }
    if (!modalOpen && activeTab == ActiveTab::Community)
    {
        CommunityView::handleMouseMove(*this, e.position);
        return;
    }
    if (activeTab == ActiveTab::Design)
    {
        DesignWorkbenchView::handleMouseMove(*this, e.position);
        return;
    }
    if (activeTab == ActiveTab::Studio && ProjectBarHud::handleMouseMove(*this, e.position))
        return;
    if (activeTab == ActiveTab::Studio && (!sidebarOpen || e.position.x < static_cast<float>(getWidth() - 308)))
        CanvasInteraction::handleMouseMove(*this, e);
    else
        setMouseCursor(juce::MouseCursor::NormalCursor);
}

void MainComponent::mouseDrag(const juce::MouseEvent& e)
{
    currentMousePos = e.position;
    if (pianoRollDrawerNodeId.isNotEmpty() && PianoRollDrawer::handleMouseDrag(*this, e.position, e))
        return;
    if (TransportBarComponent::handleMouseDrag(*this, e.position, e))
        return;
    if (activeTab == ActiveTab::Design)
    {
        DesignWorkbenchView::handleMouseDrag(*this, e.position);
        return;
    }
    if (dragMode == DragMode::DragSidebarScroll || dragMode == DragMode::DragSettingsVolume)
        SidebarComponent::handleMouseDrag(*this, e.position);
    else if (activeTab == ActiveTab::Studio && sidebarOpen && dragMode == DragMode::None && e.position.x >= static_cast<float>(getWidth() - 308))
        SidebarComponent::handleMouseDrag(*this, e.position);
    else
        CanvasInteraction::handleMouseDrag(*this, e);
}

void MainComponent::mouseUp(const juce::MouseEvent& e)
{
    currentMousePos = e.position;
    if (pianoRollDrawerNodeId.isNotEmpty() && PianoRollDrawer::handleMouseUp(*this))
        return;
    if (TransportBarComponent::handleMouseUp(*this))
        return;
    if (activeTab == ActiveTab::Design)
    {
        DesignWorkbenchView::handleMouseUp(*this, e.position);
        return;
    }
    CanvasInteraction::handleMouseUp(*this, e);
}

void MainComponent::mouseDoubleClick(const juce::MouseEvent& e)
{
    if (activeTab == ActiveTab::Studio)
        CanvasInteraction::handleMouseDoubleClick(*this, e);
}

void MainComponent::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (pianoRollDrawerNodeId.isNotEmpty() && PianoRollDrawer::handleMouseWheel(*this, wheel))
        return;
    if (activeTab == ActiveTab::Studio && sidebarOpen && e.position.x >= static_cast<float>(getWidth() - 308))
        SidebarComponent::handleMouseWheel(*this, e, wheel);
    else if (activeTab == ActiveTab::Live)
        LiveAlbumView::handleLiveMouseWheel(*this, e.position, wheel.deltaY);
    else if (activeTab == ActiveTab::Community)
        CommunityView::handleMouseWheel(*this, e.position, wheel.deltaY);
    else if (activeTab == ActiveTab::Design)
        DesignWorkbenchView::handleMouseWheel(*this, e.position, wheel.deltaY);
    else
        CanvasInteraction::handleMouseWheelMove(*this, e, wheel);
}

void MainComponent::mouseMagnify(const juce::MouseEvent& e, float scaleFactor)
{
    if (activeTab == ActiveTab::Studio)
        CanvasInteraction::handleMouseMagnify(*this, e, scaleFactor);
}

bool MainComponent::keyPressed(const juce::KeyPress& key)
{
    if (key.getModifiers().isCommandDown() || key.getModifiers().isCtrlDown())
    {
        const auto ch = juce::CharacterFunctions::toLowerCase(key.getTextCharacter());
        if (ch == 's' || key.getKeyCode() == 'S' || key.getKeyCode() == 's')
        {
            const bool saveAs = key.getModifiers().isShiftDown();
            mimo::data::SongProjectManager::saveCurrentOrPrompt(*this, saveAs);
            return true;
        }
        if (ch == 'o' || key.getKeyCode() == 'O' || key.getKeyCode() == 'o')
        {
            mimo::data::SongProjectManager::promptOpenSong(*this);
            return true;
        }
        if (ch == 'n' || key.getKeyCode() == 'N' || key.getKeyCode() == 'n')
        {
            mimo::data::SongProjectManager::promptNewSong(*this);
            return true;
        }
    }

    if (QwertyKeyboardController::handleKeyPressed(*this, key))
        return true;

    if (activeTab == ActiveTab::Community && CommunityView::handleKeyPressed(*this, key))
        return true;
    if (activeTab == ActiveTab::Design && DesignWorkbenchView::handleKeyPressed(*this, key))
        return true;
    if (TransportBarComponent::handleKeyPressed(*this, key))
        return true;
    if (activeTab == ActiveTab::Studio && sidebarOpen && SidebarComponent::handleKeyPressed(*this, key))
        return true;
    return CanvasInteraction::handleKeyPressed(*this, key);
}

void MainComponent::undo()
{
    if (undoManager.undo(nodes, cables, groups))
    {
        selectedNodeIds.clear(); selectedNodeId.clear();
        syncAudioRoutes(); updateHardwareDeviceStates(); repaint();
    }
}

void MainComponent::redo()
{
    if (undoManager.redo(nodes, cables, groups))
    {
        selectedNodeIds.clear(); selectedNodeId.clear();
        syncAudioRoutes(); updateHardwareDeviceStates(); repaint();
    }
}

void MainComponent::copySelectedNodes() { undoManager.copy(nodes, cables, selectedNodeIds); }

void MainComponent::pasteNodes()
{
    if (undoManager.hasClipboard())
    {
        pushUndoSnapshot();
        std::vector<juce::String> newIds;
        if (undoManager.paste(nodes, cables, newIds, fxCounter))
        {
            selectedNodeIds = newIds;
            selectedNodeId = newIds.empty() ? juce::String() : newIds.back();
            syncAudioRoutes(); updateHardwareDeviceStates(); repaint();
        }
    }
}

void MainComponent::refreshMidiInputDevices()
{
    availableMidiInputs = juce::MidiInput::getAvailableDevices();
}

void MainComponent::disconnectMidiInputDevice()
{
    if (activeMidiInput != nullptr)
    {
        activeMidiInput->stop();
        activeMidiInput.reset();
    }
    selectedMidiDeviceId.clear();
    selectedMidiDeviceName.clear();
    midiConnState = MidiConnState::Disconnected;
    midiStatusText = "Disconnessa";
}

void MainComponent::connectMidiInputDevice(const juce::String& deviceId, const juce::String& deviceName)
{
    disconnectMidiInputDevice();
    if (deviceId.isEmpty())
    {
        repaint();
        return;
    }

    midiConnState = MidiConnState::Connecting;
    midiStatusText = "Collegamento in corso...";
    selectedMidiDeviceId = deviceId;
    selectedMidiDeviceName = deviceName;
    repaint();

    auto opened = juce::MidiInput::openDevice(deviceId, this);
    if (opened != nullptr)
    {
        activeMidiInput = std::move(opened);
        activeMidiInput->start();
        midiConnState = MidiConnState::Connected;
        midiStatusText = "Collegato: " + deviceName;
    }
    else
    {
        midiConnState = MidiConnState::Error;
        midiStatusText = "Errore connessione";
        selectedMidiDeviceId.clear();
    }
    repaint();
}

void MainComponent::showMidiDeviceDropdown(const juce::Rectangle<float>& screenRect)
{
    refreshMidiInputDevices();

    juce::PopupMenu menu;
    menu.addSectionHeader("Dispositivi MIDI Disponibili");

    if (availableMidiInputs.isEmpty())
    {
        menu.addItem(-1, "Nessun dispositivo MIDI rilevato", false, false);
    }
    else
    {
        for (int i = 0; i < availableMidiInputs.size(); ++i)
        {
            const auto& dev = availableMidiInputs.getReference(i);
            const bool isCurrent = (dev.identifier == selectedMidiDeviceId && midiConnState == MidiConnState::Connected);
            menu.addItem(100 + i, dev.name, true, isCurrent);
        }
    }

    menu.addSeparator();
    menu.addItem(2, "Aggiorna lista MIDI", true, false);
    if (midiConnState == MidiConnState::Connected || midiConnState == MidiConnState::Connecting)
        menu.addItem(1, "Disconnetti tastiera", true, false);

    auto targetArea = getScreenBounds().getTopLeft() + screenRect.toNearestInt().getBottomLeft();
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(
        juce::Rectangle<int>(targetArea.x, targetArea.y, juce::jmax(180, static_cast<int>(screenRect.getWidth())), 1)),
        [this](int result)
        {
            if (result == 1)
            {
                disconnectMidiInputDevice();
                repaint();
            }
            else if (result == 2)
            {
                refreshMidiInputDevices();
                repaint();
            }
            else if (result >= 100)
            {
                const int idx = result - 100;
                if (idx >= 0 && idx < availableMidiInputs.size())
                {
                    const auto& dev = availableMidiInputs.getReference(idx);
                    connectMidiInputDevice(dev.identifier, dev.name);
                }
            }
        });
}

void MainComponent::applyCt200ToneToNode(const juce::String& nodeId, int newToneNumber, bool syncDefaultKnobs, bool recordUndo)
{
    auto& bank = mimo::dsp::MiMOSoundBank::instance();
    int resolvedToneForDsp = juce::jmax(1, newToneNumber);

    for (auto& n : nodes)
    {
        if (n.id != nodeId)
            continue;

        if (recordUndo)
            pushUndoSnapshot();

        const int lockedCatId = CanvasGraphHelper::getLockedCategoryId(n);
        const bool hasCustomSf2 = audioEngine.isNodeUsingCustomSoundFont(n.id);

        if (hasCustomSf2)
        {
            const int maxC = juce::jmax(1, audioEngine.getNodeSoundFontPresetCount(n.id));
            const int clampedCustom = juce::jlimit(1, maxC, newToneNumber);
            resolvedToneForDsp = clampedCustom;
            n.toneNumber = clampedCustom;
            const juce::String customName = audioEngine.getNodeSoundFontName(n.id);
            n.subtitle = (customName.isNotEmpty() ? customName : juce::String("Custom SF2"))
                       + " • #" + juce::String(clampedCustom).paddedLeft('0', 2) + "/" + juce::String(maxC) + " (EXT)";
            for (auto& dp : n.directParams)
            {
                if (dp.key == "program")
                {
                    dp.maxVal = static_cast<float>(juce::jmax(2, maxC));
                    dp.value = static_cast<float>(clampedCustom);
                }
            }
        }
        else if (bank.isAvailable())
        {
            if (lockedCatId > 0)
            {
                const auto* cat = bank.findCategory(lockedCatId);
                const int catCount = (cat != nullptr) ? juce::jmax(1, static_cast<int>(cat->presets.size())) : 1;
                const int localNum = juce::jlimit(1, catCount, newToneNumber);
                const auto* pr = bank.findCategoryPreset(lockedCatId, localNum - 1);
                resolvedToneForDsp = localNum;

                n.toneNumber = localNum;
                n.bankIndex = lockedCatId - 1;
                if (pr != nullptr)
                    n.label = pr->displayName;
                n.subtitle = (cat != nullptr ? cat->shortName : juce::String("SF2"))
                           + " • #" + juce::String(localNum).paddedLeft('0', 2) + "/" + juce::String(catCount) + " (SF2)";

                for (auto& dp : n.directParams)
                {
                    if (dp.key == "program")
                    {
                        dp.maxVal = static_cast<float>(juce::jmax(2, catCount));
                        dp.value = static_cast<float>(localNum);
                    }
                    else if (syncDefaultKnobs && pr != nullptr && dp.key == "cutoff")
                        dp.value = pr->defaultCutoffHz;
                    else if (syncDefaultKnobs && pr != nullptr && dp.key == "decay")
                        dp.value = pr->defaultDecaySec;
                }
            }
            else
            {
                const int total = juce::jmax(1, bank.getTotalPresetCount());
                const int numCats = juce::jmax(1, bank.getCategoryCount());
                const int globalNum = juce::jlimit(1, total, newToneNumber);
                const auto* pr = bank.findGlobalPreset(globalNum);
                const auto* cat = (pr != nullptr) ? bank.findCategory(pr->categoryId) : bank.findCategory(1);
                resolvedToneForDsp = globalNum;

                n.toneNumber = globalNum;
                n.bankIndex = (cat != nullptr) ? (cat->id - 1) : 0;
                if (pr != nullptr)
                    n.label = pr->displayName;
                n.subtitle = (cat != nullptr ? cat->name : juce::String("ALL SOUND BANK"))
                           + " • #" + juce::String(globalNum).paddedLeft('0', 3) + "/" + juce::String(total) + " (SF2)";

                for (auto& dp : n.directParams)
                {
                    if (dp.key == "program")
                    {
                        dp.maxVal = static_cast<float>(juce::jmax(2, total));
                        dp.value = static_cast<float>(globalNum);
                    }
                    else if (dp.key == "bank")
                    {
                        dp.maxVal = static_cast<float>(juce::jmax(2, numCats));
                        dp.value = static_cast<float>(cat != nullptr ? cat->id : 1);
                    }
                    else if (syncDefaultKnobs && pr != nullptr && dp.key == "cutoff")
                        dp.value = pr->defaultCutoffHz;
                    else if (syncDefaultKnobs && pr != nullptr && dp.key == "decay")
                        dp.value = pr->defaultDecaySec;
                }
            }
        }
        else
        {
            const int clamped = juce::jlimit(1, mimo::dsp::ct200::kTotalTones, newToneNumber);
            const auto& entry = mimo::dsp::ct200::findTone(clamped);
            const auto& cat = mimo::dsp::ct200::getCategoryInfo(entry.categoryId);
            resolvedToneForDsp = entry.toneNumber;

            n.toneNumber = entry.toneNumber;
            n.bankIndex = entry.categoryId - 1;
            n.label = entry.name;
            const bool hasSf2 = audioEngine.isNodeUsingSoundFont(n.id);
            n.subtitle = "CT #" + mimo::dsp::ct200::formatToneCode(entry.toneNumber) + " " + juce::String(cat.name) + (hasSf2 ? " (SF2)" : "");

            for (auto& dp : n.directParams)
            {
                if (dp.key == "program")
                    dp.value = static_cast<float>(entry.toneNumber);
                else if (dp.key == "bank")
                    dp.value = static_cast<float>(entry.categoryId);
                else if (syncDefaultKnobs && dp.key == "cutoff")
                    dp.value = entry.defaultCutoffHz;
                else if (syncDefaultKnobs && dp.key == "decay")
                    dp.value = entry.defaultDecaySec;
            }
        }
        break;
    }

    audioEngine.setNodeToneNumber(nodeId, resolvedToneForDsp, syncDefaultKnobs);
    repaint();
}

void MainComponent::openSoundFontPickerForNode(const juce::String& nodeId)
{
    const auto& sfDir = mimo::dsp::MiMOSoundBank::instance().getSoundfontsDirectory();
    const juce::File initDir = sfDir.isDirectory()
                                   ? sfDir
                                   : juce::File::getSpecialLocation(juce::File::userHomeDirectory);
    activeFileChooser = std::make_unique<juce::FileChooser>("Seleziona SoundFont (.sf2)", initDir, "*.sf2");
    const auto flags = juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles;
    activeFileChooser->launchAsync(flags, [safeThis = juce::Component::SafePointer<MainComponent>(this), nodeId](const juce::FileChooser& chooser)
    {
        auto* self = safeThis.getComponent();
        if (self == nullptr)
            return;

        const juce::File chosen = chooser.getResult();
        if (!chosen.existsAsFile())
            return;

        juce::String summary;
        if (self->audioEngine.loadNodeSoundFont(nodeId, chosen, summary))
        {
            self->pushUndoSnapshot();
            for (auto& n : self->nodes)
            {
                if (n.id == nodeId)
                {
                    n.sf2FilePath = chosen.getFullPathName();
                    n.toneNumber = 1;
                    n.label = chosen.getFileNameWithoutExtension();
                    break;
                }
            }
            self->applyCt200ToneToNode(nodeId, 1, false, false);
            self->syncAudioRoutes();
            self->repaint();
        }
    });
}

void MainComponent::handleIncomingMidiMessage(juce::MidiInput* /*source*/, const juce::MidiMessage& message)
{
    if (message.isNoteOn())
    {
        const int note = message.getNoteNumber();
        const float vel = juce::jlimit(0.1f, 1.0f, message.getFloatVelocity());

        audioEngine.triggerMidiFromAllKeyboards(note, vel, true);

        lastMidiNoteReceived.store(note);
        lastMidiVelReceived.store(vel);
        hasNewExternalMidiNote.store(true);
    }
    else if (message.isNoteOff())
    {
        const int note = message.getNoteNumber();
        audioEngine.triggerMidiFromAllKeyboards(note, 0.0f, false);
    }
    else if (message.isController())
    {
        const int cc = message.getControllerNumber();
        if (cc == 0)
            midiBankMsb.store(message.getControllerValue());
        else if (cc == 1)
        {
            lastMidiModWheel.store(juce::jlimit(0.0f, 1.0f, static_cast<float>(message.getControllerValue()) / 127.0f));
            hasNewExternalMidiModWheel.store(true);
        }
        else if (cc == 32)
            midiBankLsb.store(message.getControllerValue());
    }
    else if (message.isPitchWheel())
    {
        const int pwVal = juce::jlimit(0, 16383, message.getPitchWheelValue());
        lastMidiPitchWheel.store(static_cast<float>(pwVal) / 16383.0f);
        hasNewExternalMidiPitchWheel.store(true);
    }
    else if (message.isProgramChange())
    {
        const int prog = message.getProgramChangeNumber();
        const int bank = midiBankMsb.load();
        const int mappedTone = audioEngine.sendProgramChangeFromAllKeyboards(bank, prog);
        if (mappedTone > 0)
        {
            lastProgramChangeTone.store(mappedTone);
            hasNewMidiProgramChange.store(true);
        }
    }
}

void MainComponent::openVst3PickerForNode(const juce::String& nodeId)
{
    PluginBridgeUi::openFilePickerForNode(*this, nodeId);
}

void MainComponent::assignVst3PluginToNode(const juce::String& nodeId, const dsp::ExternalPluginDescriptor& desc, bool recordUndo)
{
    if (recordUndo)
        pushUndoSnapshot();

    PluginEditorWindowManager::instance().closeEditorForNode(nodeId);
    for (auto& n : nodes)
    {
        if (n.id != nodeId)
            continue;
        n.vst3PluginId = desc.identifier;
        n.vst3PluginPath = desc.fileOrIdentifier;
        n.vst3StateBase64.clear();
        n.vst3MacroParamIndices.fill(-1);
        n.label = desc.name;
        n.subtitle = "Caricamento " + desc.name + "...";
        break;
    }
    audioEngine.loadVst3OnNode(nodeId, desc);
    syncAudioRoutes();
    repaint();
}

void MainComponent::clearVst3PluginFromNode(const juce::String& nodeId)
{
    pushUndoSnapshot();
    PluginEditorWindowManager::instance().closeEditorForNode(nodeId);
    audioEngine.unloadVst3OnNode(nodeId);
    for (auto& n : nodes)
    {
        if (n.id != nodeId)
            continue;
        n.vst3PluginId.clear();
        n.vst3PluginPath.clear();
        n.vst3StateBase64.clear();
        n.vst3MacroParamIndices.fill(-1);
        n.label = (n.type == NodeType::InstrumentNode) ? "VST3 Instrument Bridge" : "VST3 Effect Bridge";
        n.subtitle = "Plugin Bridge VST3 (vuoto)";
        for (auto& dp : n.directParams)
        {
            if (dp.key.startsWithIgnoreCase("macro"))
            {
                dp.label = "Macro " + dp.key.substring(5);
                dp.value = 0.5f;
            }
        }
        break;
    }
    syncAudioRoutes();
    repaint();
}

void MainComponent::openVst3EditorWindowForNode(const juce::String& nodeId)
{
    juce::String title = "VST3";
    for (const auto& n : nodes)
        if (n.id == nodeId) { title = n.label; break; }

    audioEngine.withVst3BridgeForNode(nodeId, [nodeId, title](dsp::Vst3BridgeProcessor& bridge)
    {
        PluginEditorWindowManager::instance().openOrFocusEditor(nodeId, title, &bridge);
    });
    repaint();
}

void MainComponent::setVst3NodeMacroCount(const juce::String& nodeId, int count)
{
    const int clamped = juce::jlimit(1, dsp::Vst3BridgeProcessor::kMaxMacros, count);
    pushUndoSnapshot();
    audioEngine.setVst3NodeMacroCount(nodeId, clamped);

    for (auto& n : nodes)
    {
        if (n.id != nodeId)
            continue;
        n.vst3MacroCount = clamped;

        std::vector<KnobParam> rebuilt;
        for (const auto& p : n.directParams)
            if (p.key == "vol" || p.key == "mix")
                rebuilt.push_back(p);

        for (int i = 0; i < clamped; ++i)
        {
            const juce::String k = "macro" + juce::String(i + 1);
            bool foundOld = false;
            for (const auto& p : n.directParams)
            {
                if (p.key == k)
                {
                    rebuilt.push_back(p);
                    foundOld = true;
                    break;
                }
            }
            if (!foundOld)
                rebuilt.push_back({ k, "Macro " + juce::String(i + 1), 0.0f, 1.0f, 0.5f, 0.5f, "", true });
        }
        n.directParams = std::move(rebuilt);
        n.size.x = (clamped <= 4) ? 420.0f : std::min(620.0f, 420.0f + static_cast<float>(clamped - 4) * 44.0f);
        break;
    }

    syncAudioRoutes();
    repaint();
}

void MainComponent::addVst3MacroControlAndLearn(const juce::String& nodeId, KnobParam::ControlStyle style, bool startLearn)
{
    int targetSlot = -1;
    int nextCount = 0;
    for (const auto& n : nodes)
    {
        if (n.id != nodeId)
            continue;
        if (n.vst3MacroCount < dsp::Vst3BridgeProcessor::kMaxMacros)
        {
            targetSlot = n.vst3MacroCount;
            nextCount = n.vst3MacroCount + 1;
        }
        else
        {
            targetSlot = 0;
            for (int i = 0; i < dsp::Vst3BridgeProcessor::kMaxMacros; ++i)
            {
                if (n.vst3MacroParamIndices[static_cast<size_t>(i)] < 0)
                {
                    targetSlot = i;
                    break;
                }
            }
            nextCount = n.vst3MacroCount;
        }
        break;
    }

    if (targetSlot < 0)
        return;

    if (nextCount > 0)
        setVst3NodeMacroCount(nodeId, nextCount);

    const juce::String key = "macro" + juce::String(targetSlot + 1);
    setVst3MacroControlStyle(nodeId, key, style);

    if (startLearn)
        toggleVst3NodeLearnSlot(nodeId, targetSlot);
}

void MainComponent::setVst3MacroControlStyle(const juce::String& nodeId, const juce::String& paramKey, KnobParam::ControlStyle style)
{
    for (auto& n : nodes)
    {
        if (n.id != nodeId)
            continue;
        for (auto& dp : n.directParams)
        {
            if (dp.key == paramKey)
            {
                dp.controlStyle = style;
                break;
            }
        }
        break;
    }
    repaint();
}

void MainComponent::toggleVst3NodeLearnSlot(const juce::String& nodeId, int slot)
{
    audioEngine.setVst3NodeLearnSlot(nodeId, slot);
    PluginEditorWindowManager::instance().refreshAllBanners();
    repaint();
}

void MainComponent::assignVst3NodeMacroParam(const juce::String& nodeId, int macroSlot, int paramIndex)
{
    pushUndoSnapshot();
    audioEngine.assignVst3NodeMacroParam(nodeId, macroSlot, paramIndex);
    bool dummy = false;
    PluginBridgeUi::pollVst3NodesUiSync(*this, dummy);
    repaint();
}

bool MainComponent::isInterestedInFileDrag(const juce::StringArray& files)
{
    if (activeTab != ActiveTab::Studio)
        return false;
    for (const auto& f : files)
    {
        const juce::String ext = juce::File(f).getFileExtension().toLowerCase();
        if (ext == ".wav" || ext == ".mp3" || ext == ".flac" || ext == ".ogg" || ext == ".aif" || ext == ".aiff")
            return true;
    }
    return false;
}

void MainComponent::filesDropped(const juce::StringArray& files, int x, int y)
{
    if (activeTab != ActiveTab::Studio)
        return;

    juce::String firstAudio;
    for (const auto& f : files)
    {
        const juce::String ext = juce::File(f).getFileExtension().toLowerCase();
        if (ext == ".wav" || ext == ".mp3" || ext == ".flac" || ext == ".ogg" || ext == ".aif" || ext == ".aiff")
        {
            firstAudio = f;
            break;
        }
    }
    if (firstAudio.isEmpty())
        return;

    pushUndoSnapshot();
    const auto worldPt = CanvasGeometry::screenToWorld({ static_cast<float>(x), static_cast<float>(y) }, canvasOffset, canvasZoom);
    CatalogItem smpItem {
        "ins-single-sampler", "Sampler & Audio", "Single Sampler", "MiMO Sampler",
        "Trascina file audio, Colpo/Melodia, Start/End & REC", MiMOLookAndFeel::crayonPeach, false, false, {}
    };
    auto node = createInstrumentNodeFromCatalog(smpItem, worldPt - juce::Point<float>{ 148.0f, 123.0f }, fxCounter++);
    node.sampleFilePath = firstAudio;
    mimo::audio::SampleBufferCache::instance().requestLoadAsync(firstAudio);
    nodes.push_back(std::move(node));
    syncAudioRoutes();
    repaint();
}

} // namespace mimo
