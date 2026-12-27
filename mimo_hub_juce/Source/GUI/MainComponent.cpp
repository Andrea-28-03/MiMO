#include "MainComponent.h"
#include "StudioUiPrimitives.h"
#include "ProjectBarHud.h"
#include "AudioStudioModal.h"
#include "PianoRollDrawer.h"
#include "TrackCardGroupUi.h"
#include "CanvasLayoutSolver.h"
#include "QwertyKeyboardController.h"
#include "ManifestoPosterView.h"
#include "OnboardingController.h"
#include "OnboardingOverlay.h"
#include "BadgeShowcaseOverlay.h"
#include "../Data/SongProjectManager.h"
#include "PresetCatalog.h"
#include "TransportBarComponent.h"
#include "TimelineView.h"
#include "TimelineInspectorDock.h"
#include "StudioGhostOverlay.h"
#include "CanvasStage14Modules.h"
#include "SamplerModuleUi.h"
#include "LibraryDeckUi.h"
#include "PluginBridgeUi.h"
#include "ScriptNodeUi.h"
#include "VisualModuleUi.h"
#include "BuddyBandUi.h"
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
    collapsedSubFolders.insert("Libreria Suoni (14 Categorie)");
    collapsedSubFolders.insert("Espressioni Volto (Camera)");
    collapsedSubFolders.insert("Gesture & Pubblico (Camera)");
    collapsedSubFolders.insert("Script & Estensioni");
    collapsedSubFolders.insert("Plugin Esterni");

    initDefaultStudioGraph();
    initDefaultLivePresets();

    setSize(1280, 800);
    canvasOffset = { 500.0f, 320.0f };
    panVelocity = { 0.0f, 0.0f };
    timeSinceLastWheel = 1.0f;

    audioEngine.startAudio();
    loadSettings();
    badgeStore.load();
    TimelineView::loadLayoutPreferences(*this);
    setAppMasterVolume(appMasterVolume.load());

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
        if (activeTab == ActiveTab::Timeline && !audioEngine.getGlobalTransport().isRecording())
            return;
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
        if (activeTab == ActiveTab::Timeline && !audioEngine.getGlobalTransport().isRecording())
            return;
        if (!isPinEnabled(sourceNodeId, triggerPinId))
            return;

        int srcCode = 0;
        if (sourceNodeId == "hw-brows") srcCode = 5;
        else if (sourceNodeId == "hw-eyes") srcCode = 6;
        else if (sourceNodeId == "hw-smile") srcCode = 7;
        else if (sourceNodeId == "hw-mustache") srcCode = 8;
        else if (sourceNodeId == "hw-gest-hands" || sourceNodeId == "hw-gest-face" ||
                 sourceNodeId == "hw-gest-body" || sourceNodeId == "hw-gest-social") srcCode = 9;
        else if (sourceNodeId == "hw-crowd-space") srcCode = 10;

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
    updateHardwareDeviceStates();
    if (!badgeStore.isOnboardingDismissed())
        OnboardingController::openFirstLaunchFlow(*this);
    midiRouter.setMessageCallback([this](const juce::String& /*deviceId*/,
                                         const juce::String& /*deviceName*/,
                                         MidiDeviceRole role,
                                         const juce::MidiMessage& message)
    {
        routeIncomingMidi(role, message);
    });
    consoleController = std::make_unique<HardwareConsoleController>();
    consoleController->start();
    lastAutoSaveTimeSec = juce::Time::getMillisecondCounterHiRes() * 0.001;
    lastKnownTransportRev = audioEngine.getGlobalTransport().getSyncRevision();
    projectDirty = false;

    juce::Component::SafePointer<MainComponent> safeThis(this);
    juce::MessageManager::callAsync([safeThis]()
    {
        if (auto* mc = safeThis.getComponent())
            mimo::data::SongProjectManager::checkCrashRecoveryOnStartup(*mc);
    });

    startTimerHz(uiTargetFps);
}

MainComponent::~MainComponent()
{
    openGLContext.detach();
    saveSettings();
    TimelineView::saveLayoutPreferences(*this);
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
    if (consoleController != nullptr)
        consoleController->stop();
    consoleController.reset();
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

    micCallbackCounter.fetch_add(1, std::memory_order_relaxed);

    if (inputChannelData == nullptr || numInputChannels < 1 || numSamples <= 0)
        return;

    // Se AudioEngine ha gia ingressi fisici attivi (es. ASIO / Studio I/O 4ch), evita doppio push
    if (audioEngine.getMicBus().isPhysicalEngineInputActive())
        return;

    std::array<float, 4096> monoScratch {};
    const int nSafe = std::min(numSamples, static_cast<int>(monoScratch.size()));
    const double sr = (micSampleRate > 1000.0) ? micSampleRate : 48000.0;
    const int pushed = audioEngine.pushMicrophoneChannels(inputChannelData, numInputChannels, nSafe, sr, monoScratch.data(), nSafe);
    if (pushed <= 0)
        return;

    const float peak = audioEngine.getMicBus().getLatestPeak();
    realMicPeakRaw.store(peak, std::memory_order_relaxed);
    if (peak > 0.0001f)
        micSilentWarning.store(false, std::memory_order_relaxed);

    const float db = juce::Decibels::gainToDecibels(peak, -80.0f);
    const float level = juce::jlimit(0.0f, 1.0f, (db + 58.0f) / 56.0f);

    const float current = realMicLevel.load(std::memory_order_relaxed);
    const float smoothed = (level > current) ? (current * 0.25f + level * 0.75f) : (current * 0.90f + level * 0.10f);
    realMicLevel.store(juce::jlimit(0.0f, 1.0f, smoothed), std::memory_order_relaxed);

    // Pitch Detection & Dynamic Envelope Follower (100% Lock-Free: zero mutex e zero accesso a vector GUI)
    const auto pres = micPitchDetector.processBlock(monoScratch.data(), pushed);
    micDetectedPitchHz.store(pres.frequencyHz, std::memory_order_relaxed);
    micDetectedMidiNote.store(pres.midiNote, std::memory_order_relaxed);
    micDetectedPitchCv.store(pres.normalizedCv, std::memory_order_relaxed);
    micDynamicEnvelope.store(pres.envelopeCv, std::memory_order_relaxed);
    micIsVoiced.store(pres.isVoiced, std::memory_order_relaxed);

    const float threshold = micThresholdAtomic.load(std::memory_order_relaxed);
    if (micHoldSamples > 0)
        micHoldSamples -= pushed;

    bool shouldFire = false;
    const bool isClockMode = micContinuousRetrigger.load(std::memory_order_relaxed);
    if (level >= threshold)
    {
        if (isClockMode)
        {
            const int bpm = std::max(40, micClockBpm.load(std::memory_order_relaxed));
            const int intervalSamples = static_cast<int>(sr * (60.0 / bpm * 0.5));
            micClockSamplesElapsed += pushed;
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
            micHoldSamples = static_cast<int>(sr * 0.075);
        }
    }
    else if (level < threshold - 0.06f)
    {
        micArmed = true;
        micClockSamplesElapsed = 0;
    }

    const float vel = shouldFire
        ? juce::jlimit(0.25f, 1.0f, (level - threshold) / std::max(0.05f, 1.0f - threshold) * 0.75f + 0.25f)
        : 0.0f;

    if (shouldFire && micInCanvasAtomic.load(std::memory_order_acquire))
    {
        realMicVelocity.store(vel, std::memory_order_relaxed);
        realMicTriggered.store(true, std::memory_order_relaxed);
        lastTriggerSourceCode.store(2, std::memory_order_relaxed);
        triggerPulseAlpha.store(1.0f, std::memory_order_relaxed);
    }

    audioEngine.setMicRealtimeStateLockFree(pres.normalizedCv, pres.envelopeCv, (level >= threshold) ? 1.0f : 0.0f, shouldFire, vel);
}

void MainComponent::triggerPiezoPad(int padIndex, float velocity)
{
    if (padIndex < 0 || padIndex >= 5)
        return;
    if (activeTab == ActiveTab::Timeline && !audioEngine.getGlobalTransport().isRecording())
        return;

    piezoTriggerFired[padIndex] = true;
    piezoTriggerTicks[padIndex] = 8;
    lastTriggerSourceCode.store(1);
    triggerPulseAlpha.store(1.0f);
    audioEngine.triggerFromSource("hw-drum", padIndex, velocity);
    startTimerHz(uiTargetFps);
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

bool MainComponent::isAnyCrowdModuleInCanvas() const
{
    return std::any_of(nodes.begin(), nodes.end(), [](const CanvasNode& n) {
        return n.id == "hw-crowd-space" && hasAnyEnabledItemInNode(n);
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

    if ((frameCounter % 4) == 0)
    {
        VisualModuleUi::syncStageProjectorFromGraph(*this);
        BuddyBandUi::pollAutoTimbreUpdates(*this);
    }

    bool needsRepaint = false;
    if ((frameCounter % 3) == 0 || ((frameCounter & 1) == 0 && (latestEyeState.hasHand || latestEyeState.hasSecondaryHand)))
    {
        for (const auto& n : nodes)
        {
            if (CanvasGraphHelper::isVisualNodeId(n.id))
            {
                needsRepaint = true;
                break;
            }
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

    // Step 2: Unified Timeline Recording, Playback Sync & Ghost Automation (gated per zero I/O a riposo)
    {
        const auto trSnap = audioEngine.getGlobalTransport().getSnapshot();
        const bool inTimeline = (activeTab == ActiveTab::Timeline);
        const bool allowTimelinePlay = inTimeline || timeline.ghostHandsEnabled;
        if (timelineTracksDirty ||
            lastTimelineSyncNodes != nodes.size() ||
            lastTimelineSyncCables != cables.size() ||
            lastTimelineSyncGroups != groups.size() ||
            (inTimeline && (frameCounter % 30) == 0))
        {
            syncTimelineTracksWithStudio();
            lastTimelineSyncNodes = nodes.size();
            lastTimelineSyncCables = cables.size();
            lastTimelineSyncGroups = groups.size();
            timelineTracksDirty = false;
        }

        if (activeTab != lastObservedTab)
        {
            if (inTimeline && !trSnap.recording)
                audioEngine.silenceStudioLiveVoices();
            lastObservedTab = activeTab;
            OnboardingController::notifyTabChanged(*this, activeTab);
        }
        inTimelineTabAtomic.store(inTimeline, std::memory_order_release);
        audioEngine.setPlaybackContext(inTimeline, timeline.ghostHandsEnabled);

        const double contBeat = audioEngine.getGlobalTransport().getContinuousBeatPos();
        if (trSnap.recording || wasTimelineRecording)
        {
            const juce::String curPath = currentProjectFile.getFullPathName();
            if (cachedTakesDir == juce::File() || lastTakesProjPath != curPath || lastTakesProjName != currentProjectName)
            {
                lastTakesProjPath = curPath;
                lastTakesProjName = currentProjectName;
                const juce::File baseProjDir = currentProjectFile.existsAsFile()
                                                   ? currentProjectFile.getParentDirectory()
                                                   : mimo::data::SongProjectManager::getDefaultSongsDirectory().getChildFile(
                                                         currentProjectName.isNotEmpty() ? currentProjectName : "TempSession");
                cachedTakesDir = baseProjDir.getChildFile("Audio").getChildFile("Takes");
            }
        }

        if (audioEngine.getTimelineRecorder().pollAndCommit(
                timeline, contBeat, trSnap.playing, trSnap.recording,
                cachedTakesDir, audioEngine.getCurrentSampleRate(), selectedNodeId))
        {
            markProjectDirty();
            needsRepaint = true;
        }
        const juce::String recToast = audioEngine.getTimelineRecorder().consumeStatusToast();
        if (recToast.isNotEmpty())
            showProjectToast(recToast);

        const bool isRecNow = trSnap.playing && trSnap.recording;
        if (wasTimelineRecording && !isRecNow)
        {
            timeline.finalizeRecordedAutomation();
            markProjectDirty();
            needsRepaint = true;
        }
        wasTimelineRecording = isRecNow;

        if (trSnap.playing || trSnap.recording || (inTimeline && (frameCounter % 6) == 0))
            audioEngine.getTimelinePlaybackEngine().syncFromProject(timeline);

        if (trSnap.playing && allowTimelinePlay)
            applyAutomationPlayback(contBeat, needsRepaint);
        else if (timeline.hasAnyOverride())
        {
            timeline.clearAllOverrides();
            timeline.ghostVisualStates.clear();
            needsRepaint = true;
        }
        else if (!timeline.ghostVisualStates.empty())
        {
            timeline.ghostVisualStates.clear();
        }
    }

    CanvasAnimation::updateTimerTick(*this, needsRepaint);
    {
        const float tickDt = 1.0f / static_cast<float>(juce::jmax(30, uiTargetFps));
        if (ManifestoPosterView::tick(*this, tickDt))
            needsRepaint = true;
        if (OnboardingController::tick(*this, tickDt))
            needsRepaint = true;
        if (BadgeShowcaseOverlay::tick(*this, tickDt))
            needsRepaint = true;
    }
    if (needsRepaint)
        repaint();
}

void MainComponent::initCatalogs()
{
    PresetCatalog::initCatalogs(instrumentCatalog, effectCatalog, utilityCatalog, visualCatalog);
}

void MainComponent::syncAudioRoutes()
{
    timelineTracksDirty = true;
    cachedPinsSig = 0;
    micInCanvasAtomic.store(isMicInCanvas(), std::memory_order_release);
    micConsumerPresentAtomic.store(std::any_of(nodes.begin(), nodes.end(), [](const CanvasNode& n) {
        return n.id.startsWithIgnoreCase("buddy-vocal-sketch")
            || n.id.startsWithIgnoreCase("ins-single-sampler")
            || n.id.startsWithIgnoreCase("ins-beat-slicer")
            || n.id.startsWithIgnoreCase("ins-granular-cloud")
            || n.id.startsWithIgnoreCase("inst-vocal-track");
    }), std::memory_order_release);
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

            const float prevMixerW = n.size.x;
            n.mixerChannels = std::move(rebuilt);
            const int numCh = static_cast<int>(n.mixerChannels.size());
            n.size = { 10.0f + static_cast<float>(numCh) * 92.0f + 4.0f + 86.0f + 12.0f, 496.0f };
            if (std::abs(n.size.x - prevMixerW) > 1.0f)
                CanvasLayoutSolver::resolveOverlapsSmoothly(*this, n.id);
        }
    }

    std::vector<mimo::audio::NodeAudioRoute> routes;
    routes.reserve(cables.size());
    for (const auto& c : cables)
        routes.push_back({ c.sourceNodeId, c.sourcePinId, c.targetNodeId, c.targetPinId, c.isModulation });

    syncTimelineTracksWithStudio();
    auto isMemberOfActiveTimeline = [&](const CanvasNode& nodeRef) -> bool
    {
        if (nodeRef.type == NodeType::SongMixer || nodeRef.type == NodeType::RockPiCentral || nodeRef.type == NodeType::MasterOut)
            return true;
        for (const auto& t : timeline.tracks)
        {
            if (t.nodeId == nodeRef.id) return true;
            for (const auto& aid : t.attachedInstrumentIds)
                if (aid == nodeRef.id) return true;
            for (const auto& fid : t.fxNodeIds)
                if (fid == nodeRef.id) return true;
        }
        return false;
    };

    std::vector<mimo::audio::NodeGraphDescriptor> descriptors;
    descriptors.reserve(nodes.size());
    for (const auto& n : nodes)
    {
        mimo::audio::NodeGraphDescriptor d;
        d.id = n.id;
        d.label = n.label;
        d.category = n.subtitle;
        d.engine = n.instrumentEngine;
        d.catalogSourceId = n.catalogSourceId;
        d.isUtility = CanvasGraphHelper::isUtilityNodeId(n.id);
        d.isEffect = (n.type == NodeType::NestedEffect);
        d.isHardware = (n.type == NodeType::HardwareModule);
        d.isInstrument = (n.type == NodeType::InstrumentNode && !d.isUtility);
        d.isTimelineTrackMember = isMemberOfActiveTimeline(n);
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

juce::String MainComponent::addChannelToSongMixer(CanvasNode& mixerNode, const juce::String& name, float volume, float pan)
{
    if (mixerNode.type != NodeType::SongMixer)
        return {};

    if (static_cast<int>(mixerNode.mixerChannels.size()) >= dsp::SongPartMixerProcessor::maxChannels)
    {
        showProjectToast("Song Mixer al limite massimo (32 canali)");
        return {};
    }

    int openCount = 0;
    for (const auto& ch : mixerNode.mixerChannels)
    {
        if (!ch.isAutoMimo)
            ++openCount;
    }

    MixerChannel newCh(name, 0.0f, 0.0f, 0.0f,
                       juce::jlimit(0.0f, 1.5f, volume),
                       false, false,
                       juce::jlimit(-1.0f, 1.0f, pan));
    newCh.id = "ch_open_" + juce::String(openCount + 1);
    newCh.isAutoMimo = false;
    newCh.inputPinId = "audio:ch" + juce::String(openCount + 1);
    const juce::String pinId = newCh.inputPinId;

    mixerNode.mixerChannels.push_back(std::move(newCh));
    mixerNode.size = { 10.0f + static_cast<float>(mixerNode.mixerChannels.size()) * 92.0f + 4.0f + 86.0f + 12.0f, 496.0f };
    mixerNode.targetPos = mixerNode.pos;
    return pinId;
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
        << "eyeSpatialZoneMode=" << juce::String(eyeSpatialZoneMode ? 1 : 0) << "\n"
        << "cameraFastShutter=" << juce::String(cameraFastShutter ? 1 : 0) << "\n"
        << "eyePinchSensitivity=" << juce::String(eyePinchSensitivity, 2) << "\n"
        << "themeName=" << ThemeManager::instance().getActiveThemeId() << "\n"
        << "visualStyleChosen=" << juce::String(userChoseVisualStyle ? 1 : 0) << "\n"
        << "creatorMode=" << juce::String(creatorModeEnabled ? 1 : 0) << "\n"
        << "qwertyKeyboard=" << juce::String(qwertyKeyboardEnabled ? 1 : 0) << "\n"
        << "sidebarAudition=" << juce::String(sidebarAuditionEnabled ? 1 : 0) << "\n"
        << "uiTargetFps=" << juce::String(uiTargetFps) << "\n"
        << "openGlEnabled=" << juce::String(openGlEnabled ? 1 : 0) << "\n"
        << "preferredMicName=" << preferredMicName << "\n"
        << "micChannelMode=" << juce::String(micInputChannelMode.load()) << "\n"
        << "micGainDb=" << juce::String(micInputGainDb.load(), 1) << "\n"
        << "beatboxCalib=" << juce::String(beatboxCalibCentroids[0], 1) << ","
                           << juce::String(beatboxCalibCentroids[1], 1) << ","
                           << juce::String(beatboxCalibCentroids[2], 1) << "\n";
    f.replaceWithText(txt);
    badgeStore.save();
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
            else if (l.startsWithIgnoreCase("eyeSpatialZoneMode="))
            {
                eyeSpatialZoneMode = (l.fromFirstOccurrenceOf("eyeSpatialZoneMode=", false, false).getIntValue() != 0);
            }
            else if (l.startsWithIgnoreCase("cameraFastShutter="))
            {
                cameraFastShutter = (l.fromFirstOccurrenceOf("cameraFastShutter=", false, false).getIntValue() != 0);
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
            else if (l.startsWithIgnoreCase("visualStyleChosen="))
            {
                userChoseVisualStyle = (l.fromFirstOccurrenceOf("visualStyleChosen=", false, false).getIntValue() != 0);
            }
            else if (l.startsWithIgnoreCase("creatorMode="))
            {
                creatorModeEnabled = (l.fromFirstOccurrenceOf("creatorMode=", false, false).getIntValue() != 0);
            }
            else if (l.startsWithIgnoreCase("qwertyKeyboard="))
            {
                qwertyKeyboardEnabled = (l.fromFirstOccurrenceOf("qwertyKeyboard=", false, false).getIntValue() != 0);
            }
            else if (l.startsWithIgnoreCase("sidebarAudition="))
            {
                sidebarAuditionEnabled = (l.fromFirstOccurrenceOf("sidebarAudition=", false, false).getIntValue() != 0);
            }
            else if (l.startsWithIgnoreCase("uiTargetFps="))
            {
                const int fps = l.fromFirstOccurrenceOf("uiTargetFps=", false, false).getIntValue();
                uiTargetFps = (fps <= 35) ? 30 : 60;
            }
            else if (l.startsWithIgnoreCase("openGlEnabled="))
            {
                openGlEnabled = (l.fromFirstOccurrenceOf("openGlEnabled=", false, false).getIntValue() != 0);
            }
            else if (l.startsWithIgnoreCase("preferredMicName="))
            {
                preferredMicName = l.fromFirstOccurrenceOf("preferredMicName=", false, false).trim();
            }
            else if (l.startsWithIgnoreCase("micChannelMode="))
            {
                const int cm = juce::jlimit(0, 3, l.fromFirstOccurrenceOf("micChannelMode=", false, false).getIntValue());
                micInputChannelMode.store(cm);
                audioEngine.getMicBus().setChannelMode(cm);
            }
            else if (l.startsWithIgnoreCase("micGainDb="))
            {
                const float g = juce::jlimit(-12.0f, 24.0f, l.fromFirstOccurrenceOf("micGainDb=", false, false).getFloatValue());
                micInputGainDb.store(g);
                audioEngine.getMicBus().setInputGainDb(g);
            }
            else if (l.startsWithIgnoreCase("beatboxCalib="))
            {
                const auto parts = juce::StringArray::fromTokens(l.fromFirstOccurrenceOf("beatboxCalib=", false, false), ",", "");
                if (parts.size() == 3)
                {
                    beatboxCalibCentroids[0] = juce::jlimit(120.0f, 900.0f, parts[0].getFloatValue());
                    beatboxCalibCentroids[1] = juce::jlimit(700.0f, 3800.0f, parts[1].getFloatValue());
                    beatboxCalibCentroids[2] = juce::jlimit(2800.0f, 12000.0f, parts[2].getFloatValue());
                }
            }
        }
    }

    if (!userChoseVisualStyle)
        setVisualThemeId("mimo_comic_sketch", false);
    else
        paperTextureCache = juce::Image();
    syncOpenGlAttachment();
}

void MainComponent::setUiTargetFps(int fps)
{
    uiTargetFps = (fps <= 35) ? 30 : 60;
    startTimerHz(uiTargetFps);
    saveSettings();
    repaint();
}

void MainComponent::resetSettingsToDefaults()
{
    setAppMasterVolume(1.0f);
    userChoseVisualStyle = false;
    ThemeManager::instance().loadDefaultTheme();
    MiMOLookAndFeel::applyActiveTheme();
    paperTextureCache = juce::Image();
    if (isDarkMode)
        toggleDarkMode();
    creatorModeEnabled = true;
    qwertyKeyboardEnabled = false;
    sidebarAuditionEnabled = true;
    cameraMirror = true;
    cameraFovMode = 0;
    visionFastRes = false;
    eyeHandFilter = 0;
    eyeInvertSides = false;
    eyeSpatialZoneMode = false;
    cameraFastShutter = false;
    eyePinchSensitivity = 1.0f;
    setUiTargetFps(60);
    setOpenGlEnabled(true, false);
    settingsResetArmed = false;
    saveSettings();
    repaint();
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

void MainComponent::setVisualThemeId(const juce::String& themeId, bool markUserChoice)
{
    ThemeManager::instance().loadThemeByIdOrName(themeId);
    MiMOLookAndFeel::applyActiveTheme();
    paperTextureCache = juce::Image();
    if (markUserChoice)
    {
        userChoseVisualStyle = true;
        saveSettings();
    }
    repaint();
}

void MainComponent::visibilityChanged()
{
    syncOpenGlAttachment();
}

void MainComponent::syncOpenGlAttachment()
{
    if (openGlEnabled && isShowing())
    {
        if (!openGLContext.isAttached())
        {
            openGLContext.setComponentPaintingEnabled(true);
            openGLContext.setContinuousRepainting(false);
            openGLContext.setMultisamplingEnabled(false);
            openGLContext.attachTo(*this);
        }
    }
    else
    {
        if (openGLContext.isAttached())
            openGLContext.detach();
    }
}

void MainComponent::setOpenGlEnabled(bool enabled, bool persist)
{
    openGlEnabled = enabled;
    syncOpenGlAttachment();
    if (persist)
        saveSettings();
    repaint();
}

void MainComponent::paint(juce::Graphics& g)
{
    MiMOLookAndFeel::drawPaperTexture(g, getLocalBounds(), paperTextureCache);

    if (activeTab == ActiveTab::Studio)
    {
        CanvasRenderer::paintStudioCanvas(g, *this);
        SidebarComponent::paintRightSidebar(g, *this);
        ProjectBarHud::paint(g, *this);
        StudioGhostOverlay::paintHudBar(g, *this);
    }
    else if (activeTab == ActiveTab::Timeline)
    {
        TimelineView::paint(g, *this);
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

    OnboardingOverlay::paint(g, *this);
    BadgeShowcaseOverlay::paint(g, *this);
    ManifestoPosterView::paint(g, *this);
}

void MainComponent::resized() {}

void MainComponent::mouseDown(const juce::MouseEvent& e)
{
    currentMousePos = e.position;
    if (!hasKeyboardFocus(true))
        grabKeyboardFocus();

    if (manifestoPoster.isOpen)
    {
        ManifestoPosterView::handleMouseDown(*this, e.position);
        return;
    }

    if (badgeShowcase.isOpen)
    {
        BadgeShowcaseOverlay::handleMouseDown(*this, e.position);
        return;
    }

    if (OnboardingOverlay::handleMouseDown(*this, e.position))
        return;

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

    if (activeTab == ActiveTab::Timeline)
    {
        TimelineView::handleMouseDown(*this, e.position, e);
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

        if (StudioGhostOverlay::handleMouseDown(*this, e.position))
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

    if (manifestoPoster.isOpen)
    {
        ManifestoPosterView::handleMouseMove(*this, e.position);
        return;
    }
    if (badgeShowcase.isOpen)
    {
        BadgeShowcaseOverlay::handleMouseMove(*this, e.position);
        return;
    }
    OnboardingOverlay::handleMouseMove(*this, e.position);

    if (audioStudioModalOpen)
    {
        AudioStudioModal::handleMouseMove(*this, e.position);
        return;
    }

    const bool modalOpen = manifestoPoster.isOpen || badgeShowcase.isOpen ||
                           libraryWizardOpen || libraryModalOpen || colorLegendModalOpen ||
                           shortcutsModalOpen || visionFullMonitorOpen || eyeDrawerOpen ||
                           audioStudioModalOpen || expandedNodeId.isNotEmpty();
    if (!modalOpen)
    {
        const int prevTab = dockHoveredTabIdx;
        const juce::String prevKey = dockHoveredKey;
        const juce::String prevTip = dockHoveredTip;
        if (BottomDock::handleDockMouseMove(*this, e.position))
        {
            liveHoveredTip.clear();
            liveHoveredRect = {};
            communityState.hoveredTip.clear();
            communityState.hoveredTipRect = {};
            setMouseCursor(juce::MouseCursor::PointingHandCursor);
            if (dockHoveredTabIdx != prevTab || dockHoveredKey != prevKey || dockHoveredTip != prevTip)
                repaint();
            return;
        }
    }
    if (dockHoveredTabIdx != -1 || dockHoveredKey.isNotEmpty())
    {
        dockHoveredTabIdx = -1;
        dockHoveredKey.clear();
        dockHoveredTip.clear();
        dockHoveredRect = {};
        repaint();
    }

    if (!modalOpen && activeTab == ActiveTab::Timeline)
    {
        TimelineView::handleMouseMove(*this, e.position);
        return;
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
    if (audioStudioModalOpen && AudioStudioModal::handleMouseDrag(*this, e.position))
        return;
    if (pianoRollDrawerNodeId.isNotEmpty() && PianoRollDrawer::handleMouseDrag(*this, e.position, e))
        return;
    if (TransportBarComponent::handleMouseDrag(*this, e.position, e))
        return;
    if (activeTab == ActiveTab::Timeline)
    {
        TimelineView::handleMouseDrag(*this, e.position, e);
        return;
    }
    if (activeTab == ActiveTab::Design)
    {
        DesignWorkbenchView::handleMouseDrag(*this, e.position);
        return;
    }
    if (StudioGhostOverlay::handleMouseDrag(*this, e.position))
        return;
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
    if (audioStudioModalOpen && AudioStudioModal::handleMouseUp(*this))
        return;
    if (pianoRollDrawerNodeId.isNotEmpty() && PianoRollDrawer::handleMouseUp(*this))
        return;
    if (TransportBarComponent::handleMouseUp(*this))
        return;
    if (StudioGhostOverlay::handleMouseUp(*this))
        return;
    if (activeTab == ActiveTab::Timeline)
    {
        TimelineView::handleMouseUp(*this, e.position);
        return;
    }
    if (activeTab == ActiveTab::Design)
    {
        DesignWorkbenchView::handleMouseUp(*this, e.position);
        return;
    }
    CanvasInteraction::handleMouseUp(*this, e);
}

void MainComponent::mouseDoubleClick(const juce::MouseEvent& e)
{
    if (activeTab == ActiveTab::Timeline)
        TimelineView::handleMouseDoubleClick(*this, e.position, e);
    else if (activeTab == ActiveTab::Studio)
        CanvasInteraction::handleMouseDoubleClick(*this, e);
}

void MainComponent::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (pianoRollDrawerNodeId.isNotEmpty() && PianoRollDrawer::handleMouseWheel(*this, e, wheel))
        return;
    if (activeTab == ActiveTab::Timeline)
    {
        TimelineView::handleMouseWheel(*this, e.position, wheel,
                                       e.mods.isCtrlDown() || e.mods.isCommandDown(),
                                       e.mods.isShiftDown(),
                                       e.mods.isAltDown());
        return;
    }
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
    const bool ctrl = key.getModifiers().isCommandDown() || key.getModifiers().isCtrlDown();
    const auto ch = juce::CharacterFunctions::toLowerCase(key.getTextCharacter());

    if (ManifestoPosterView::handleKeyPressed(*this, key))
        return true;
    if (BadgeShowcaseOverlay::handleKeyPressed(*this, key))
        return true;

    if (ctrl)
    {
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
        const int code = key.getKeyCode();
        if (code >= '1' && code <= '5' && !isEditingAnyText() && !transportBpmEditing)
        {
            const int tabIdx = code - '1';
            const int maxIdx = creatorModeEnabled ? 4 : 3;
            if (tabIdx <= maxIdx)
            {
                if (editingSlotIndex >= 0 && static_cast<ActiveTab>(tabIdx) == ActiveTab::Live)
                {
                    sceneSlots[editingSlotIndex].snapshot = { nodes, cables };
                    editingSlotIndex = -1;
                }
                activeTab = static_cast<ActiveTab>(tabIdx);
                sidebarSearchFocused = false;
                transportBpmEditing = false;
                repaint();
                return true;
            }
        }
    }

    if (key == juce::KeyPress::F1Key && !isEditingAnyText() && !sidebarSearchFocused)
    {
        if (badgeShowcase.isOpen)
            BadgeShowcaseOverlay::close(*this);
        else
            BadgeShowcaseOverlay::open(*this);
        return true;
    }

    if (key == juce::KeyPress::escapeKey)
    {
        if (libraryWizardOpen)     { libraryWizardOpen = false; repaint(); return true; }
        if (libraryModalOpen)
        {
            libraryModalOpen = false;
            if (returnToSettingsOnClose) { audioStudioModalOpen = true; returnToSettingsOnClose = false; }
            repaint();
            return true;
        }
        if (colorLegendModalOpen)
        {
            colorLegendModalOpen = false;
            if (returnToSettingsOnClose) { audioStudioModalOpen = true; returnToSettingsOnClose = false; }
            repaint();
            return true;
        }
        if (shortcutsModalOpen)
        {
            shortcutsModalOpen = false;
            if (returnToSettingsOnClose) { audioStudioModalOpen = true; returnToSettingsOnClose = false; }
            repaint();
            return true;
        }
        if (OnboardingOverlay::handleKeyPressed(*this, key))
            return true;
        if (audioStudioModalOpen)
        {
            audioStudioModalOpen = false;
            settingsVolumeDragging = false;
            settingsResetArmed = false;
            HardwareManager::updateHardwareDeviceStates(*this);
            repaint();
            return true;
        }
        if (visionFullMonitorOpen) { visionFullMonitorOpen = false; repaint(); return true; }
        if (eyeDrawerOpen)         { eyeDrawerOpen = false; repaint(); return true; }
        if (pianoRollDrawerNodeId.isNotEmpty()) { pianoRollDrawerNodeId.clear(); repaint(); return true; }
        if (expandedNodeId.isNotEmpty())        { expandedNodeId.clear(); repaint(); return true; }
    }

    if (transportBpmEditing && TransportBarComponent::handleKeyPressed(*this, key))
        return true;

    if (QwertyKeyboardController::handleKeyPressed(*this, key))
        return true;

    if (TransportBarComponent::handleKeyPressed(*this, key))
        return true;

    if (activeTab == ActiveTab::Timeline)
        return TimelineView::handleKeyPressed(*this, key);
    if (activeTab == ActiveTab::Community)
        return CommunityView::handleKeyPressed(*this, key);
    if (activeTab == ActiveTab::Design)
        return DesignWorkbenchView::handleKeyPressed(*this, key);
    if (activeTab == ActiveTab::Studio && sidebarOpen && SidebarComponent::handleKeyPressed(*this, key))
        return true;
    if (activeTab == ActiveTab::Studio || activeTab == ActiveTab::Live)
        return CanvasInteraction::handleKeyPressed(*this, key);
    return false;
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
    availableMidiInputs = midiRouter.refreshAvailableDevices();
}

void MainComponent::syncMidiStatusSummary()
{
    const auto snaps = midiRouter.getConnectedSnapshots();
    if (snaps.empty())
    {
        selectedMidiDeviceId.clear();
        selectedMidiDeviceName.clear();
        midiConnState = MidiConnState::Disconnected;
        midiStatusText = "Disconnessa";
        return;
    }

    selectedMidiDeviceId = snaps.front().deviceId;
    selectedMidiDeviceName = midiRouter.getConnectedSummary();
    midiConnState = MidiConnState::Connected;
    midiStatusText = (snaps.size() == 1)
                         ? ("Collegato: " + snaps.front().deviceName)
                         : (juce::String(snaps.size()) + " porte MIDI attive");
}

void MainComponent::disconnectMidiInputDevice()
{
    midiRouter.closeAll();
    syncMidiStatusSummary();
}

void MainComponent::connectMidiInputDevice(const juce::String& deviceId, const juce::String& deviceName)
{
    if (deviceId.isEmpty())
    {
        disconnectMidiInputDevice();
        repaint();
        return;
    }

    midiConnState = MidiConnState::Connecting;
    midiStatusText = "Collegamento in corso...";
    repaint();

    if (midiRouter.openDeviceAutoRole(deviceId, deviceName))
    {
        syncMidiStatusSummary();
    }
    else
    {
        midiConnState = MidiConnState::Error;
        midiStatusText = "Errore connessione: " + deviceName;
    }
    repaint();
}

void MainComponent::showMidiDeviceDropdown(const juce::Rectangle<float>& screenRect, const juce::String& targetNodeId)
{
    refreshMidiInputDevices();

    bool currentPcKbdMode = true;
    for (const auto& n : nodes)
    {
        if (n.id.startsWith("hw-midi-keyboard") && (targetNodeId.isEmpty() || n.id == targetNodeId))
        {
            currentPcKbdMode = n.pcKeyboardMode;
            break;
        }
    }

    juce::PopupMenu menu;
    menu.addSectionHeader("Tastiera PC Integrata");
    menu.addItem(90, "Tastiera PC (QWERTY A-P)", true, currentPcKbdMode);
    menu.addSeparator();
    menu.addSectionHeader("Router Multi-MIDI (Tastiere + Piezo)");

    if (availableMidiInputs.isEmpty())
    {
        menu.addItem(-1, "Nessun dispositivo MIDI rilevato", false, false);
    }
    else
    {
        for (int i = 0; i < availableMidiInputs.size(); ++i)
        {
            const auto& dev = availableMidiInputs.getReference(i);
            const bool isConnected = midiRouter.isDeviceConnected(dev.identifier);
            const auto role = MidiDeviceRouter::inferRoleFromName(dev.name);
            menu.addItem(100 + i,
                         dev.name + "  [" + MidiDeviceRouter::roleToLabel(role) + "]",
                         true,
                         isConnected);
        }
    }

    menu.addSeparator();
    if (!availableMidiInputs.isEmpty())
        menu.addItem(3, "Collega tutti i dispositivi MIDI", true, false);
    menu.addItem(2, "Aggiorna lista MIDI", true, false);
    if (midiRouter.getConnectedCount() > 0)
        menu.addItem(1, "Disconnetti tutti", true, false);

    auto targetArea = getScreenBounds().getTopLeft() + screenRect.toNearestInt().getBottomLeft();
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(
        juce::Rectangle<int>(targetArea.x, targetArea.y, juce::jmax(220, static_cast<int>(screenRect.getWidth())), 1)),
        [this, targetNodeId](int result)
        {
            if (result == 90)
            {
                bool anyDisabled = false;
                for (auto& n : nodes)
                {
                    if (n.id.startsWith("hw-midi-keyboard") && (targetNodeId.isEmpty() || n.id == targetNodeId))
                    {
                        n.pcKeyboardMode = !n.pcKeyboardMode;
                        if (!n.pcKeyboardMode)
                            anyDisabled = true;
                    }
                }
                if (anyDisabled)
                    QwertyKeyboardController::releaseAllActiveNotes(*this);
                markProjectDirty();
                repaint();
            }
            else if (result == 1)
            {
                disconnectMidiInputDevice();
                repaint();
            }
            else if (result == 2)
            {
                refreshMidiInputDevices();
                repaint();
            }
            else if (result == 3)
            {
                midiRouter.autoConnectAllAvailable();
                syncMidiStatusSummary();
                repaint();
            }
            else if (result >= 100)
            {
                const int idx = result - 100;
                if (idx >= 0 && idx < availableMidiInputs.size())
                {
                    const auto& dev = availableMidiInputs.getReference(idx);
                    midiRouter.toggleDevice(dev.identifier, dev.name);
                    syncMidiStatusSummary();
                    repaint();
                }
            }
        });
}

void MainComponent::routeIncomingMidi(MidiDeviceRole role, const juce::MidiMessage& message)
{
    if (activeTab == ActiveTab::Timeline && !audioEngine.getGlobalTransport().isRecording())
        return;

    if (role == MidiDeviceRole::PiezoDrum)
    {
        if (message.isNoteOn())
        {
            const int padIdx = MidiDeviceRouter::mapPiezoNoteToPad(message.getNoteNumber());
            const float vel = juce::jlimit(0.05f, 1.0f, message.getFloatVelocity());
            audioEngine.triggerFromSource("hw-drum", padIdx, vel);
            lastTriggerSourceCode.store(1, std::memory_order_relaxed);
            triggerPulseAlpha.store(1.0f, std::memory_order_relaxed);
            piezoPadPendingVisual[padIdx].store(true, std::memory_order_relaxed);
        }
        return;
    }

    handleIncomingMidiMessage(nullptr, message);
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
    if (activeTab == ActiveTab::Timeline && !audioEngine.getGlobalTransport().isRecording())
        return;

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
    if (activeTab != ActiveTab::Studio && activeTab != ActiveTab::Timeline)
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
    if (activeTab == ActiveTab::Timeline)
    {
        TimelineView::handleFilesDropped(*this, files, { static_cast<float>(x), static_cast<float>(y) });
        return;
    }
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

void MainComponent::switchNodePatternVariant(const juce::String& nodeId, int targetVariant)
{
    const int nextVar = juce::jlimit(0, 3, targetVariant);
    for (auto& n : nodes)
    {
        if (n.id != nodeId) continue;

        const int curVar = juce::jlimit(0, 3, n.activePatternVariant);
        if (curVar != nextVar)
        {
            auto* curObj = new juce::DynamicObject();
            for (const auto& dp : n.directParams)
                curObj->setProperty(dp.key, dp.getNormalized());
            n.patternVariantSnapshots[static_cast<size_t>(curVar)] = juce::JSON::toString(juce::var(curObj), true);
        }

        n.activePatternVariant = nextVar;
        const juce::String snapJson = n.patternVariantSnapshots[static_cast<size_t>(nextVar)];
        if (snapJson.isNotEmpty())
        {
            const auto parsed = juce::JSON::parse(snapJson);
            if (auto* obj = parsed.getDynamicObject())
            {
                for (auto& dp : n.directParams)
                {
                    if (obj->hasProperty(dp.key))
                    {
                        const float norm = juce::jlimit(0.0f, 1.0f, static_cast<float>(obj->getProperty(dp.key)));
                        dp.setFromNormalized(norm);
                        audioEngine.setModulation(n.id, dp.key, norm);
                    }
                }
            }
        }
        break;
    }
}

void MainComponent::syncTimelineTracksWithStudio()
{
    std::vector<juce::String> validIds;
    validIds.reserve(nodes.size());

    auto findNodeConst = [&](const juce::String& nid) -> const CanvasNode*
    {
        for (const auto& n : nodes)
            if (n.id == nid) return &n;
        return nullptr;
    };

    auto findGroupForNode = [&](const juce::String& nid) -> juce::String
    {
        for (const auto& grp : groups)
        {
            for (const auto& mid : grp.memberNodeIds)
                if (mid == nid) return grp.id;
            for (const auto& mid : grp.nodeIds)
                if (mid == nid) return grp.id;
        }
        return {};
    };

    auto isAudioCable = [](const CanvasCable& c) -> bool
    {
        if (c.isModulation || c.isTrigger || c.isSync)
            return false;
        return c.sourcePinId.startsWith("audio:") || c.targetPinId.startsWith("audio:")
               || c.sourcePinId.isEmpty() || c.targetPinId.isEmpty();
    };

    auto isVocalOrAudioGenerator = [](const CanvasNode& n) -> bool
    {
        if (n.type == NodeType::HardwareModule && n.isIntegratedMic)
            return true;
        return n.id.startsWithIgnoreCase("inst-vocal")
               || n.instrumentEngine.containsIgnoreCase("AudioTrack")
               || n.instrumentEngine.containsIgnoreCase("Sampler")
               || n.instrumentEngine.containsIgnoreCase("VocalSketch");
    };

    auto collectInputSources = [&](const juce::String& rootId, const std::vector<juce::String>& fxIds) -> std::vector<juce::String>
    {
        std::vector<juce::String> sources;
        auto addUnique = [&](const juce::String& s)
        {
            if (s.isEmpty()) return;
            for (const auto& ex : sources)
                if (ex == s) return;
            sources.push_back(s);
        };
        auto isTargetInChain = [&](const juce::String& tid) -> bool
        {
            if (tid == rootId) return true;
            for (const auto& fx : fxIds)
                if (fx == tid) return true;
            return false;
        };

        for (const auto& c : cables)
        {
            if (!isTargetInChain(c.targetNodeId)) continue;
            if (isAudioCable(c) && c.targetPinId != "inst:in") continue;

            if (const auto* src = findNodeConst(c.sourceNodeId))
            {
                if (src->isAnyVisionNode())
                    addUnique("Mani 3D");
                else if (src->id.startsWithIgnoreCase("hw-midi-keyboard"))
                    addUnique("Tastiera MIDI");
                else if (src->isIntegratedMic || src->id.containsIgnoreCase("mic"))
                    addUnique("Mic");
                else if (src->id.containsIgnoreCase("drum") || src->id.containsIgnoreCase("piezo"))
                    addUnique("Piezo");
                else
                    addUnique(src->label.isNotEmpty() ? src->label : src->id);
            }
        }
        return sources;
    };

    struct ChainResult
    {
        const CanvasNode* root = nullptr;
        std::vector<juce::String> fxIds;
        std::vector<juce::String> fxLabels;
    };

    auto collectChainBackward = [&](const juce::String& startId) -> ChainResult
    {
        ChainResult res;
        std::vector<juce::String> visited;
        juce::String curId = startId;

        for (int hop = 0; hop < 16 && curId.isNotEmpty(); ++hop)
        {
            bool seen = false;
            for (const auto& v : visited)
                if (v == curId) { seen = true; break; }
            if (seen) break;
            visited.push_back(curId);

            const auto* cur = findNodeConst(curId);
            if (cur == nullptr) break;

            if (cur->type == NodeType::NestedEffect)
            {
                res.fxIds.push_back(cur->id);
                res.fxLabels.push_back(cur->label.isNotEmpty() ? cur->label : cur->id);

                juce::String prevId;
                for (const auto& c : cables)
                {
                    if (c.targetNodeId == cur->id && isAudioCable(c))
                    {
                        prevId = c.sourceNodeId;
                        break;
                    }
                }
                curId = prevId;
                continue;
            }

            if (cur->type == NodeType::SongMixer || cur->type == NodeType::MasterOut)
                break;

            res.root = cur;
            break;
        }

        std::reverse(res.fxIds.begin(), res.fxIds.end());
        std::reverse(res.fxLabels.begin(), res.fxLabels.end());
        return res;
    };

    const bool canPullMixerParams = (activeTab != ActiveTab::Timeline);
    std::vector<juce::String> orderedValidIds;

    for (const auto& mixer : nodes)
    {
        if (mixer.type != NodeType::SongMixer)
            continue;

        int numAutoMimo = 0;
        for (const auto& ch : mixer.mixerChannels)
            if (ch.isAutoMimo) ++numAutoMimo;

        for (int chIdx = 0; chIdx < static_cast<int>(mixer.mixerChannels.size()); ++chIdx)
        {
            const auto& ch = mixer.mixerChannels[static_cast<size_t>(chIdx)];
            std::vector<juce::String> entryNodeIds;

            if (ch.isAutoMimo && ch.boundSourceNodeId.isNotEmpty())
            {
                entryNodeIds.push_back(ch.boundSourceNodeId);
            }
            else if (!ch.isAutoMimo)
            {
                const juce::String expectedPin = ch.inputPinId.isNotEmpty()
                    ? ch.inputPinId
                    : ("audio:ch" + juce::String(std::max(1, chIdx - numAutoMimo + 1)));

                for (const auto& c : cables)
                {
                    if (c.targetNodeId == mixer.id && isAudioCable(c))
                    {
                        if (c.targetPinId == expectedPin ||
                            (chIdx == numAutoMimo && c.targetPinId == "audio:mimo" && c.sourceNodeId != "rockpi"))
                        {
                            entryNodeIds.push_back(c.sourceNodeId);
                        }
                    }
                }
            }

            for (const auto& entryId : entryNodeIds)
            {
                auto chain = collectChainBackward(entryId);
                if (chain.root == nullptr)
                    continue;

                const auto& root = *chain.root;

                mimo::data::TimelineTrack::Kind kind = mimo::data::TimelineTrack::Kind::MidiInstrument;
                if (isVocalOrAudioGenerator(root))
                    kind = mimo::data::TimelineTrack::Kind::AudioMic;
                else if (root.type == NodeType::HardwareModule)
                    kind = mimo::data::TimelineTrack::Kind::Hardware;

                auto collectAttachedInstruments = [&](const juce::String& hwId)
                {
                    std::vector<juce::String> ids;
                    std::vector<juce::String> labels;
                    auto matchesHw = [&](const juce::String& id) -> bool
                    {
                        return id == hwId ||
                               (hwId == "hw-eye" && id == "hw-webcam") ||
                               (hwId == "hw-webcam" && id == "hw-eye");
                    };
                    auto addUniqueInst = [&](const juce::String& candidateId)
                    {
                        const auto* instNode = findNodeConst(candidateId);
                        if (instNode == nullptr || instNode->type != NodeType::InstrumentNode ||
                            CanvasGraphHelper::isUtilityNodeId(instNode->id))
                            return;
                        for (const auto& ex : ids)
                            if (ex == instNode->id) return;
                        ids.push_back(instNode->id);
                        labels.push_back(instNode->label.isNotEmpty() ? instNode->label : instNode->id);
                    };
                    for (const auto& c : cables)
                    {
                        if (c.isModulation) continue;
                        const bool fwd = matchesHw(c.sourceNodeId) &&
                                         (c.targetPinId == "inst:in" || c.sourcePinId == "inst:dx" ||
                                          c.sourcePinId == "inst:sx" || c.sourcePinId == "inst:out" ||
                                          c.sourcePinId == "midi:out" || c.sourcePinId.startsWith("trigger:") ||
                                          c.targetPinId == "midi:in" || c.targetPinId == "note:in" ||
                                          c.targetPinId.startsWith("trigger:"));
                        const bool rev = matchesHw(c.targetNodeId) && c.sourcePinId == "inst:out";
                        if (!fwd && !rev) continue;
                        const juce::String candId = fwd ? c.targetNodeId : c.sourceNodeId;
                        addUniqueInst(candId);
                        if (const auto* mid = findNodeConst(candId); mid != nullptr && mid->type == NodeType::NestedEffect)
                        {
                            for (const auto& c2 : cables)
                            {
                                if (c2.isModulation) continue;
                                if (c2.sourceNodeId == mid->id) addUniqueInst(c2.targetNodeId);
                                if (c2.targetNodeId == mid->id) addUniqueInst(c2.sourceNodeId);
                            }
                        }
                    }
                    return std::make_pair(std::move(ids), std::move(labels));
                };

                std::vector<juce::String> attachedInstIds;
                std::vector<juce::String> attachedInstLabels;
                if (root.type == NodeType::HardwareModule || CanvasGraphHelper::isUtilityNodeId(root.id))
                    std::tie(attachedInstIds, attachedInstLabels) = collectAttachedInstruments(root.id);

                const juce::String baseLbl = root.label.isNotEmpty() ? root.label : root.id;
                juce::String trkLbl = "CH " + juce::String(chIdx + 1) + " · " + baseLbl;
                if (!attachedInstLabels.empty())
                {
                    juce::String joined = attachedInstLabels[0];
                    if (attachedInstLabels.size() > 1)
                        joined += " + " + attachedInstLabels[1];
                    trkLbl += " -> " + joined;
                }
                const juce::Colour col = !root.crayonColour.isTransparent() ? root.crayonColour : MiMOLookAndFeel::crayonOchre;
                const juce::String grpId = findGroupForNode(root.id);

                auto& trk = timeline.ensureTrackForNode(root.id, trkLbl, col, kind, grpId);
                const bool firstBind = (trk.mixerNodeId != mixer.id || trk.mixerChannelIndex != chIdx);
                const bool mixChanged = (firstBind || canPullMixerParams) &&
                    (std::abs(trk.volume - ch.volume) > 1e-4f || std::abs(trk.pan - ch.pan) > 1e-4f ||
                     trk.mute != ch.mute || trk.solo != ch.solo);
                const bool chainChanged = (trk.fxNodeIds != chain.fxIds ||
                                           trk.attachedInstrumentIds != attachedInstIds ||
                                           trk.disconnectedFromMixer);
                trk.mixerNodeId = mixer.id;
                trk.mixerChannelIndex = chIdx;
                trk.disconnectedFromMixer = false;
                trk.fxNodeIds = chain.fxIds;
                trk.fxNodeLabels = chain.fxLabels;
                trk.attachedInstrumentIds = std::move(attachedInstIds);
                trk.attachedInstrumentLabels = std::move(attachedInstLabels);
                trk.inputSources = collectInputSources(root.id, chain.fxIds);

                if (firstBind || canPullMixerParams)
                {
                    trk.volume = ch.volume;
                    trk.pan = ch.pan;
                    trk.mute = ch.mute;
                    trk.solo = ch.solo;
                }
                if (mixChanged || chainChanged)
                    timeline.bumpRevision();

                validIds.push_back(root.id);
                orderedValidIds.push_back(root.id);
            }
        }
    }

    timeline.removeOrphanTracks(validIds);

    // Riordino stabile: tracce collegate nell'ordine CH 1..N -> Master, seguite da eventuali tracce scollegate
    if (timeline.tracks.size() > 1 && !orderedValidIds.empty())
    {
        auto orderRank = [&](const mimo::data::TimelineTrack& t) -> int
        {
            if (t.disconnectedFromMixer)
                return static_cast<int>(orderedValidIds.size()) + 1000;
            for (int i = 0; i < static_cast<int>(orderedValidIds.size()); ++i)
                if (orderedValidIds[static_cast<size_t>(i)] == t.nodeId)
                    return i;
            return static_cast<int>(orderedValidIds.size()) + 500;
        };
        std::stable_sort(timeline.tracks.begin(), timeline.tracks.end(),
                         [&](const auto& a, const auto& b) { return orderRank(a) < orderRank(b); });
    }
}

void MainComponent::pushTrackMixToSongMixer(const mimo::data::TimelineTrack& trk)
{
    if (trk.mixerNodeId.isEmpty())
        return;

    for (auto& n : nodes)
    {
        if (n.id != trk.mixerNodeId || n.type != NodeType::SongMixer)
            continue;

        if (trk.kind == mimo::data::TimelineTrack::Kind::Master)
        {
            if (!n.directParams.empty())
            {
                n.directParams[0].value = juce::jlimit(0.0f, 1.5f, trk.volume);
                audioEngine.setModulation(n.id, "master", n.directParams[0].getNormalized());
            }
            break;
        }

        if (trk.mixerChannelIndex >= 0 && trk.mixerChannelIndex < static_cast<int>(n.mixerChannels.size()))
        {
            auto& ch = n.mixerChannels[static_cast<size_t>(trk.mixerChannelIndex)];
            ch.volume = juce::jlimit(0.0f, 1.5f, trk.volume);
            ch.pan    = juce::jlimit(-1.0f, 1.0f, trk.pan);
            ch.mute   = trk.mute;
            ch.solo   = trk.solo;

            const juce::String chPrefix = "ch" + juce::String(trk.mixerChannelIndex + 1);
            audioEngine.setModulation(n.id, chPrefix + ".vol", juce::jlimit(0.0f, 1.0f, ch.volume / 1.5f));
            audioEngine.setModulation(n.id, chPrefix + ".pan", juce::jlimit(0.0f, 1.0f, (ch.pan + 1.0f) * 0.5f));

            for (auto& gn : audioEngine.getGraphNodesSnapshot())
            {
                if (gn->id == n.id)
                {
                    if (auto* mixerProc = dynamic_cast<dsp::SongPartMixerProcessor*>(gn->processor.get()))
                    {
                        mixerProc->setChannelMute(trk.mixerChannelIndex, ch.mute);
                        mixerProc->setChannelSolo(trk.mixerChannelIndex, ch.solo);
                    }
                    break;
                }
            }
        }
        break;
    }
}

void MainComponent::swapInstrumentOnCanvasNode(const juce::String& instNodeId, const CatalogItem& item)
{
    int targetIdx = -1;
    for (int i = 0; i < static_cast<int>(nodes.size()); ++i)
        if (nodes[static_cast<size_t>(i)].id == instNodeId) { targetIdx = i; break; }
    if (targetIdx < 0)
        return;

    auto& target = nodes[static_cast<size_t>(targetIdx)];
    if (target.type != NodeType::InstrumentNode)
        return;

    pushUndoSnapshot();
    const juce::String oldId = target.id;
    const auto preservedPos = target.pos;
    const auto preservedTargetPos = target.targetPos;
    const bool preservedAnimating = target.isAnimatingPos;
    const bool preservedBypass = target.isBypassed;
    const bool preservedHwLink = target.hasHardwareInstLink;

    auto fresh = CanvasGraphHelper::createInstrumentNodeFromCatalog(item, preservedPos, fxCounter++);
    const juce::String newId = fresh.id;
    fresh.pos = preservedPos;
    fresh.targetPos = preservedTargetPos;
    fresh.isAnimatingPos = preservedAnimating;
    fresh.isBypassed = preservedBypass;
    fresh.hasHardwareInstLink = preservedHwLink;
    fresh.catalogSourceId = item.id;
    nodes[static_cast<size_t>(targetIdx)] = std::move(fresh);

    for (auto& c : cables)
    {
        if (c.sourceNodeId == oldId) c.sourceNodeId = newId;
        if (c.targetNodeId == oldId) c.targetNodeId = newId;
    }

    for (auto& g : groups)
    {
        for (auto& mid : g.memberNodeIds)
            if (mid == oldId) mid = newId;
        for (auto& nid : g.nodeIds)
            if (nid == oldId) nid = newId;
    }

    for (auto& n : nodes)
    {
        if (n.type == NodeType::SongMixer)
        {
            for (auto& ch : n.mixerChannels)
            {
                if (ch.boundSourceNodeId == oldId)
                {
                    ch.boundSourceNodeId = newId;
                    ch.label = item.name;
                }
            }
        }
        else if (n.type == NodeType::HardwareModule)
        {
            for (const auto& c : cables)
            {
                if ((c.sourceNodeId == n.id && c.targetNodeId == newId) ||
                    (c.targetNodeId == n.id && c.sourceNodeId == newId))
                {
                    n.hasInstrument = true;
                    n.instrumentName = item.name;
                    n.instrumentEngine = item.engine;
                    if (!item.colour.isTransparent())
                        n.crayonColour = item.colour;
                    break;
                }
            }
        }
    }

    for (auto& trk : timeline.tracks)
    {
        if (trk.nodeId == oldId) trk.nodeId = newId;
        for (auto& aid : trk.attachedInstrumentIds)
            if (aid == oldId) aid = newId;
        for (auto& lane : trk.automationLanes)
        {
            if (lane.targetNodeId == oldId) lane.targetNodeId = newId;
            if (lane.sourceLabel == oldId) lane.sourceLabel = item.name;
        }
    }

    if (selectedNodeId == oldId) selectedNodeId = newId;
    for (auto& sid : selectedNodeIds)
        if (sid == oldId) sid = newId;
    TimelineInspectorDock::onNodeIdSwapped(oldId, newId);

    syncAudioRoutes();
    syncTimelineTracksWithStudio();
    timeline.bumpRevision();
    markProjectDirty();
    showProjectToast("Strumento applicato al Canvas e alla Timeline: " + item.name);
    repaint();
}

void MainComponent::addEffectToTimelineTrack(const juce::String& trackId, const CatalogItem& fx)
{
    const auto* trk = timeline.findTrackById(trackId);
    if (trk == nullptr)
        return;

    const juce::String tailId = !trk->fxNodeIds.empty() ? trk->fxNodeIds.back() : trk->nodeId;
    juce::Point<float> tailPos { 0.0f, 0.0f };
    juce::Point<float> tailSize { 260.0f, 160.0f };
    juce::Colour tailCol = trk->colour;
    for (const auto& n : nodes)
    {
        if (n.id == tailId)
        {
            tailPos = n.pos;
            tailSize = n.size;
            if (!n.crayonColour.isTransparent()) tailCol = n.crayonColour;
            break;
        }
    }

    juce::String outgoingCableId;
    for (const auto& c : cables)
    {
        if (!c.isModulation && !c.isTrigger && !c.isSync && c.sourceNodeId == tailId
            && (c.sourcePinId.startsWith("audio:") || c.sourcePinId.isEmpty()))
        {
            outgoingCableId = c.id;
            break;
        }
    }

    if (outgoingCableId.isNotEmpty())
    {
        pushUndoSnapshot();
        insertEffectOnCable(fx, outgoingCableId, { tailPos.x + tailSize.x + 40.0f, tailPos.y });
    }
    else
    {
        pushUndoSnapshot();
        const juce::Point<float> insertPos { tailPos.x + tailSize.x + 48.0f, tailPos.y };
        auto newFx = CanvasGraphHelper::createFxNodeFromCatalog(fx, insertPos, fxCounter++, false);
        newFx.targetPos = insertPos;
        newFx.isAnimatingPos = false;
        const juce::String newFxId = newFx.id;
        nodes.push_back(std::move(newFx));
        cables.push_back({ "c-" + newFxId + "-in", tailId, "audio:out", newFxId, "audio:in", false, tailCol, {} });

        for (auto& mn : nodes)
        {
            if (mn.type == NodeType::SongMixer)
            {
                juce::String freePin;
                for (const auto& ch : mn.mixerChannels)
                {
                    if (ch.isAutoMimo || ch.inputPinId.isEmpty()) continue;
                    bool used = false;
                    for (const auto& c : cables)
                        if (c.targetNodeId == mn.id && c.targetPinId == ch.inputPinId) { used = true; break; }
                    if (!used) { freePin = ch.inputPinId; break; }
                }
                if (freePin.isEmpty())
                {
                    int openCount = 0;
                    for (const auto& ch : mn.mixerChannels)
                        if (!ch.isAutoMimo) ++openCount;
                    MixerChannel extra;
                    extra.id = "ch_open_" + juce::String(openCount + 1);
                    extra.label = "Canale " + juce::String(openCount + 1);
                    extra.isAutoMimo = false;
                    extra.inputPinId = "audio:ch" + juce::String(openCount + 1);
                    freePin = extra.inputPinId;
                    mn.mixerChannels.push_back(std::move(extra));
                }
                cables.push_back({ "c-" + newFxId + "-mix", newFxId, "audio:out", mn.id, freePin, false, tailCol, {} });
                break;
            }
        }
        syncAudioRoutes();
    }

    syncTimelineTracksWithStudio();
    timeline.bumpRevision();
    markProjectDirty();
    showProjectToast("Effetto aggiunto: " + fx.name);
    repaint();
}

void MainComponent::removeEffectFromTimelineTrack(const juce::String& fxNodeId)
{
    if (fxNodeId.isEmpty())
        return;
    pushUndoSnapshot();
    deleteNode(fxNodeId);
    syncTimelineTracksWithStudio();
    timeline.bumpRevision();
    markProjectDirty();
    showProjectToast("Effetto rimosso dalla catena");
    repaint();
}

void MainComponent::applyCatalogModuleToTimelineTrack(int targetTrackIdx, const CatalogItem& item, bool isEffect)
{
    if (isEffect)
    {
        juce::String trackId;
        if (targetTrackIdx >= 0 && targetTrackIdx < static_cast<int>(timeline.tracks.size()))
            trackId = timeline.tracks[static_cast<size_t>(targetTrackIdx)].id;
        else if (!timeline.tracks.empty())
            trackId = timeline.tracks.front().id;

        if (trackId.isNotEmpty())
            addEffectToTimelineTrack(trackId, item);
        else
            showProjectToast("Crea o seleziona prima una traccia nella Timeline");
        return;
    }

    auto findNonOverlappingCanvasPos = [&](juce::Point<float> preferred, juce::Point<float> sz) -> juce::Point<float>
    {
        juce::Point<float> p = preferred;
        for (int attempt = 0; attempt < 24; ++attempt)
        {
            const juce::Rectangle<float> cand(p.x - 16.0f, p.y - 16.0f, sz.x + 32.0f, sz.y + 32.0f);
            bool overlaps = false;
            for (const auto& existing : nodes)
            {
                const juce::Rectangle<float> er(existing.pos.x, existing.pos.y,
                                                std::max(180.0f, existing.size.x),
                                                std::max(140.0f, existing.size.y));
                if (cand.intersects(er))
                {
                    overlaps = true;
                    p.y = er.getBottom() + 28.0f;
                    break;
                }
            }
            if (!overlaps)
                break;
        }
        return p;
    };

    auto ensureSongMixerNode = [&](juce::Point<float> hintPos) -> CanvasNode*
    {
        for (auto& mn : nodes)
            if (mn.type == NodeType::SongMixer)
                return &mn;

        CanvasNode mixerNode;
        mixerNode.id = "song-mixer-1";
        mixerNode.type = NodeType::SongMixer;
        mixerNode.label = "Song Part Mixer";
        mixerNode.subtitle = "Arrangiamento Canzone & Sommatore";
        mixerNode.pos = findNonOverlappingCanvasPos({ hintPos.x + 380.0f, hintPos.y }, { 210.0f, 496.0f });
        mixerNode.targetPos = mixerNode.pos;
        mixerNode.isAnimatingPos = false;
        mixerNode.crayonColour = MiMOLookAndFeel::familyMix;
        mixerNode.hasInstrument = false;
        MixerChannel openCh("Canale 1", 0.0f, 0.0f, 0.0f, 1.0f, false, false, 0.0f);
        openCh.isAutoMimo = false;
        openCh.inputPinId = "audio:ch1";
        mixerNode.mixerChannels = { openCh };
        mixerNode.size = { 10.0f + 1.0f * 92.0f + 4.0f + 86.0f + 12.0f, 496.0f };
        mixerNode.directParams = { { "vol", "Master Vol", 0.0f, 1.5f, 1.0f, 1.0f, "", true } };
        nodes.push_back(std::move(mixerNode));
        return &nodes.back();
    };

    auto connectNodeToSongMixer = [&](const juce::String& srcNodeId, const juce::String& chLabel, juce::Colour col, juce::Point<float> hintPos)
    {
        if (auto* mn = ensureSongMixerNode(hintPos))
        {
            juce::String freePin;
            for (auto& ch : mn->mixerChannels)
            {
                if (ch.isAutoMimo || ch.inputPinId.isEmpty()) continue;
                bool used = false;
                for (const auto& c : cables)
                    if (c.targetNodeId == mn->id && c.targetPinId == ch.inputPinId) { used = true; break; }
                if (!used)
                {
                    freePin = ch.inputPinId;
                    ch.label = chLabel;
                    break;
                }
            }
            if (freePin.isEmpty())
            {
                int openCount = 0;
                for (const auto& ch : mn->mixerChannels)
                    if (!ch.isAutoMimo) ++openCount;
                MixerChannel extra;
                extra.id = "ch_open_" + juce::String(openCount + 1);
                extra.label = chLabel;
                extra.isAutoMimo = false;
                extra.inputPinId = "audio:ch" + juce::String(openCount + 1);
                freePin = extra.inputPinId;
                mn->mixerChannels.push_back(std::move(extra));
            }
            cables.push_back({ "c-" + srcNodeId + "-mix", srcNodeId, "audio:out", mn->id, freePin, false, col, {} });
        }
    };

    if (targetTrackIdx >= 0 && targetTrackIdx < static_cast<int>(timeline.tracks.size()))
    {
        const auto trkCopy = timeline.tracks[static_cast<size_t>(targetTrackIdx)];
        if (!trkCopy.attachedInstrumentIds.empty())
        {
            swapInstrumentOnCanvasNode(trkCopy.attachedInstrumentIds.front(), item);
            return;
        }
        if (trkCopy.kind == mimo::data::TimelineTrack::Kind::Hardware)
        {
            assignInstrumentToHardware(trkCopy.nodeId, item);
            syncTimelineTracksWithStudio();
            timeline.bumpRevision();
            markProjectDirty();
            showProjectToast("Strumento collegato a " + trkCopy.name + ": " + item.name);
            repaint();
            return;
        }
        if (trkCopy.kind == mimo::data::TimelineTrack::Kind::MidiInstrument)
        {
            if (CanvasGraphHelper::isUtilityNodeId(trkCopy.nodeId))
            {
                pushUndoSnapshot();
                juce::Point<float> utilPos { -120.0f, 160.0f };
                juce::Point<float> utilSz { 280.0f, 180.0f };
                for (const auto& n : nodes)
                {
                    if (n.id == trkCopy.nodeId)
                    {
                        utilPos = n.pos;
                        utilSz = n.size;
                        break;
                    }
                }
                const auto instPos = findNonOverlappingCanvasPos({ utilPos.x + utilSz.x + 44.0f, utilPos.y }, { 300.0f, 220.0f });
                auto inst = CanvasGraphHelper::createInstrumentNodeFromCatalog(item, instPos, fxCounter++);
                inst.targetPos = instPos;
                inst.isAnimatingPos = false;
                inst.catalogSourceId = item.id;
                const juce::String newInstId = inst.id;
                const juce::Colour instCol = inst.crayonColour;
                nodes.push_back(std::move(inst));

                const bool isTriggerOnly = trkCopy.nodeId.containsIgnoreCase("drum-grid") ||
                                           trkCopy.nodeId.containsIgnoreCase("grids") ||
                                           trkCopy.nodeId.containsIgnoreCase("euclidean");
                cables.push_back({ "c-" + trkCopy.nodeId + "-" + newInstId,
                                   trkCopy.nodeId, isTriggerOnly ? "trigger:out" : "midi:out",
                                   newInstId, isTriggerOnly ? "trigger:in" : "midi:in",
                                   false, instCol, {} });
                connectNodeToSongMixer(newInstId, item.name, instCol, instPos);
                selectSingleNode(newInstId);
                syncAudioRoutes();
                syncTimelineTracksWithStudio();
                if (auto* createdTrk = timeline.findTrackByNodeId(newInstId))
                    TimelineView::uiState().selectedTrackId = createdTrk->id;
                timeline.bumpRevision();
                markProjectDirty();
                showProjectToast("Strumento collegato sul Canvas a " + trkCopy.name + ": " + item.name);
                repaint();
                return;
            }
            swapInstrumentOnCanvasNode(trkCopy.nodeId, item);
            return;
        }
    }

    // Drop su area vuota o traccia audio: crea nuovo InstrumentNode visibile sul Canvas e collegato al SongMixer
    pushUndoSnapshot();
    juce::Point<float> preferred { -260.0f, 360.0f };
    for (const auto& n : nodes)
    {
        if (n.type == NodeType::SongMixer)
        {
            preferred.x = n.pos.x - 360.0f;
            preferred.y = std::max(preferred.y, n.pos.y + 180.0f);
            break;
        }
    }
    const juce::Point<float> spawnPos = findNonOverlappingCanvasPos(preferred, { 300.0f, 220.0f });
    auto inst = CanvasGraphHelper::createInstrumentNodeFromCatalog(item, spawnPos, fxCounter++);
    inst.targetPos = spawnPos;
    inst.isAnimatingPos = false;
    inst.catalogSourceId = item.id;
    const juce::String newInstId = inst.id;
    const juce::Colour instCol = inst.crayonColour;
    nodes.push_back(std::move(inst));

    connectNodeToSongMixer(newInstId, item.name, instCol, spawnPos);
    selectSingleNode(newInstId);
    syncAudioRoutes();
    syncTimelineTracksWithStudio();
    if (auto* createdTrk = timeline.findTrackByNodeId(newInstId))
        TimelineView::uiState().selectedTrackId = createdTrk->id;
    timeline.bumpRevision();
    markProjectDirty();
    showProjectToast("Nuovo strumento creato sul Canvas e in Timeline: " + item.name);
    repaint();
}

void MainComponent::recordAutomationForNodeParam(const juce::String& nodeId, const juce::String& paramKey,
                                                 float normVal, const juce::String& sourceLabel)
{
    auto& tr = audioEngine.getGlobalTransport();
    if (!tr.isPlaying())
        return;

    const double beatPos = tr.getContinuousBeatPos();
    if (!tr.isRecording())
    {
        // Touch-to-Override (Step 4): durante playback non-REC, toccare una manopola sospende Ghost su quel parametro
        timeline.setGhostOverride(nodeId, paramKey, normVal, beatPos);
        return;
    }

    juce::String pLabel = paramKey;
    juce::String nodeLabel = nodeId;
    juce::Colour col = MiMOLookAndFeel::crayonCyan;
    for (const auto& n : nodes)
    {
        if (n.id == nodeId)
        {
            nodeLabel = n.label.isNotEmpty() ? n.label : n.id;
            for (const auto& dp : n.directParams)
                if (dp.key == paramKey) { pLabel = dp.label.isNotEmpty() ? dp.label : dp.key; break; }
            for (const auto& b : n.innerBlocks)
                for (const auto& p : b.params)
                    if (p.key == paramKey) { pLabel = p.label.isNotEmpty() ? p.label : p.key; break; }
            if (!n.crayonColour.isTransparent()) col = n.crayonColour;
            break;
        }
    }

    if (paramKey == "hand_x") pLabel = "Asse X";
    else if (paramKey == "hand_y") pLabel = "Asse Y";
    else if (paramKey == "hand_z") pLabel = "Asse Z";

    const juce::String lbl = sourceLabel.isNotEmpty() ? (sourceLabel + " -> " + pLabel) : (nodeLabel + " : " + pLabel);
    timeline.recordAutomationPoint(nodeId, paramKey, lbl, col, beatPos, normVal, true, nodeId, sourceLabel);
    markProjectDirty();
}

void MainComponent::applyAutomationPlayback(double beatPos, bool& needsRepaint)
{
    timeline.ghostVisualStates.clear();
    const bool recOn = audioEngine.getGlobalTransport().isRecording();
    const bool draggingKnob = (dragMode == DragMode::TurnKnob || dragMode == DragMode::TurnInnerKnob);

    bool hasHandX = false, hasHandY = false, hasHandZ = false;
    float handX = latestEyeState.hasHand ? latestEyeState.palmX : 0.5f;
    float handY = latestEyeState.hasHand ? latestEyeState.palmY : 0.5f;
    float handZ = latestEyeState.hasHand ? latestEyeState.palmZ : 0.5f;

    for (const auto& trk : timeline.tracks)
    {
        if (trk.mute)
            continue;

        for (const auto& lane : trk.automationLanes)
        {
            if (lane.bypassed || lane.points.empty())
                continue;

            const juce::String targetId = lane.targetNodeId.isNotEmpty() ? lane.targetNodeId : trk.nodeId;
            const float ghostVal = lane.evaluate(beatPos);
            mimo::data::GhostParamVisualState st;
            st.ghostValue = ghostVal;
            st.hasAutomation = true;
            st.overridden = lane.ghostOverridden;
            st.writing = (recOn && lane.armedForWrite);
            st.activeValue = lane.ghostOverridden ? lane.liveOverrideValue : ghostVal;
            timeline.ghostVisualStates[mimo::data::TimelineProject::makeGhostKey(targetId, lane.paramKey)] = st;

            // Durante override, write attivo, o trascinamento utente, non sovrascrivere il valore reale del parametro
            if (lane.ghostOverridden || (recOn && lane.armedForWrite) || draggingKnob)
                continue;

            if (lane.paramKey == "hand_x") { handX = ghostVal; hasHandX = true; continue; }
            if (lane.paramKey == "hand_y") { handY = ghostVal; hasHandY = true; continue; }
            if (lane.paramKey == "hand_z") { handZ = ghostVal; hasHandZ = true; continue; }

            for (auto& n : nodes)
            {
                if (n.id != targetId) continue;

                if (n.type == NodeType::SongMixer)
                {
                    if (lane.paramKey == "master" && !n.directParams.empty())
                    {
                        if (std::abs(n.directParams[0].getNormalized() - ghostVal) > 0.002f)
                        {
                            n.directParams[0].setFromNormalized(ghostVal);
                            audioEngine.setModulation(n.id, "master", ghostVal);
                            needsRepaint = true;
                        }
                    }
                    else if (lane.paramKey.startsWith("ch"))
                    {
                        const int chIdx = lane.paramKey.substring(2).upToFirstOccurrenceOf(".", false, false).getIntValue() - 1;
                        const juce::String sub = lane.paramKey.fromFirstOccurrenceOf(".", false, false);
                        if (chIdx >= 0 && chIdx < static_cast<int>(n.mixerChannels.size()))
                        {
                            auto& ch = n.mixerChannels[static_cast<size_t>(chIdx)];
                            if (sub == "low")       ch.eqLow  = -18.0f + ghostVal * 36.0f;
                            else if (sub == "mid")  ch.eqMid  = -18.0f + ghostVal * 36.0f;
                            else if (sub == "high") ch.eqHigh = -18.0f + ghostVal * 36.0f;
                            else if (sub == "pan")  ch.pan    = -1.0f  + ghostVal * 2.0f;
                            else if (sub == "vol")  ch.volume = ghostVal * 1.5f;
                            audioEngine.setModulation(n.id, lane.paramKey, ghostVal);
                            needsRepaint = true;
                        }
                    }
                    break;
                }

                for (auto& dp : n.directParams)
                {
                    if (dp.key == lane.paramKey && std::abs(dp.getNormalized() - ghostVal) > 0.002f)
                    {
                        dp.setFromNormalized(ghostVal);
                        audioEngine.setModulation(n.id, dp.key, ghostVal);
                        needsRepaint = true;
                    }
                }
                for (auto& b : n.innerBlocks)
                {
                    for (auto& p : b.params)
                    {
                        if (p.key == lane.paramKey && std::abs(p.getNormalized() - ghostVal) > 0.002f)
                        {
                            p.setFromNormalized(ghostVal);
                            audioEngine.setModulation(n.id, p.key, ghostVal);
                            needsRepaint = true;
                        }
                    }
                }
                break;
            }
        }
    }

    const bool allowHandOverride = !latestEyeState.hasHand || (activeTab == ActiveTab::Timeline && !recOn);
    if ((hasHandX || hasHandY || hasHandZ) && allowHandOverride)
        audioEngine.setHand3D(handX, handY, handZ, true);
}

} // namespace mimo
