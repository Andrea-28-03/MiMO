#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_devices/juce_audio_devices.h>
#ifndef JUCE_USE_CAMERA
 #define JUCE_USE_CAMERA 1
#endif
#include <juce_video/juce_video.h>
#include <juce_opengl/juce_opengl.h>
#include "MiMOLookAndFeel.h"
#include "CanvasGraph.h"
#include "CanvasGraphEditor.h"
#include "CanvasAnimation.h"
#include "MiMOEyeDrawer.h"
#include "CanvasRenderer.h"
#include "SidebarComponent.h"
#include "BottomDock.h"
#include "LiveAlbumView.h"
#include "CommunityView.h"
#include "DesignWorkbenchView.h"
#include "CanvasInteraction.h"
#include "CanvasUndoManager.h"
#include "../Devices/HardwareWorkers.h"
#include "../Devices/HardwareManager.h"
#include "../Devices/MidiDeviceRouter.h"
#include "../Devices/RockPiMacroBridge.h"
#include "../Networking/MiMOEyeServer.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/PitchDetector.h"
#include "../Data/TimelineModel.h"
#include "../Data/BadgeProgressStore.h"
#include "ManifestoPosterView.h"
#include "OnboardingModel.h"
#include "BadgeShowcaseOverlay.h"
#include <vector>
#include <atomic>
#include <memory>

namespace mimo::data { class SongProjectManager; class SongExporter; }

namespace mimo
{

struct MiMOEyeDrawerAccess;

class MainComponent : public juce::Component,
                      private juce::Timer,
                      public juce::AudioIODeviceCallback,
                      public juce::CameraDevice::Listener,
                      public juce::MidiInputCallback,
                      public juce::DarkModeSettingListener,
                      public juce::FileDragAndDropTarget
{
public:
    friend class MicWorker;
    friend class CameraWorker;
    friend class HardwareManager;
    friend class PresetCatalog;
    friend class CanvasGraphEditor;
    friend class CanvasAnimation;
    friend class CanvasRenderer;
    friend class AutoModuleRenderer;
    friend class CanvasNodeRenderer_Advanced;
    friend class CanvasStage14Modules;
    friend class SamplerModuleUi;
    friend class SamplerRackUi;
    friend class LibraryDeckUi;
    friend class MixingEffectsUi;
    friend class VisualModuleUi;
    friend class RhythmSeqModuleUi;
    friend class WindModuleUi;
    friend class BuddyBandUi;
friend class VocalSketchModuleUi;
    friend class RockPiMacroBridge;
    friend class HardwareConsoleController;
    friend class PluginBridgeUi;
    friend class ScriptNodeUi;
    friend class SidebarComponent;
    friend class BottomDock;
    friend class TransportBarComponent;
    friend class TimelineView;
    friend class TimelineToolbar;
    friend class TimelineInspectorDock;
    friend class TimelineMixerDrawer;
    friend class TimelineGestureEditor;
    friend class TimelinePickerDock;
    friend class TimelinePianoRoll;
    friend class StudioGhostOverlay;
    friend class LiveAlbumView;
    friend class CommunityView;
    friend class DesignWorkbenchView;
    friend class DesignWorkbenchLogic;
    friend class CanvasInteraction;
    friend class CanvasContextMenu;
    friend class ShortcutsModal;
    friend class ColorLegendModal;
    friend class LibrarySettingsModal;
    friend class ProjectBarHud;
    friend class AudioStudioModal;
    friend class PianoRollDrawer;
    friend class TrackCardGroupUi;
    friend class AudioTrackModuleUi;
    friend class InputChipWidget;
    friend class QwertyKeyboardController;
    friend class ManifestoPosterView;
    friend class OnboardingController;
    friend class OnboardingOverlay;
    friend class BadgeShowcaseOverlay;
    friend class CanvasLayoutSolver;
    friend class MimeHandCompanion;
    friend class mimo::data::SongProjectManager;
    friend class mimo::data::SongExporter;
    friend struct MiMOEyeDrawerAccess;
    friend void MiMOEyeDrawer::paintCanvasDropdowns(juce::Graphics& g, MainComponent& comp);
    friend void MiMOEyeDrawer::drawModernFlatEyeModal(juce::Graphics& g, MainComponent& comp);
    friend bool MiMOEyeDrawer::handleMouseDown(MainComponent& comp, const juce::Point<float>& pt);
    friend void MiMOEyeDrawer::drawFullCameraMonitor(juce::Graphics& g, MainComponent& comp);
    friend bool MiMOEyeDrawer::handleFullMonitorMouseDown(MainComponent& comp, const juce::Point<float>& pt);

    // Type aliases per compatibilità retroattiva
    using VideoSourceItem = mimo::VideoSourceItem;
    using KnobParam = mimo::KnobParam;
    using InnerFaustBlock = mimo::InnerFaustBlock;
    using ModOutputDef = mimo::ModOutputDef;
    using NodeOutputDef = mimo::NodeOutputDef;
    using NodeOutputGroup = mimo::NodeOutputGroup;
    using NodeType = mimo::NodeType;
    using CanvasNode = mimo::CanvasNode;
    using CanvasCable = mimo::CanvasCable;
    using GraphSnapshot = mimo::GraphSnapshot;
    using CatalogItem = mimo::CatalogItem;
    using PolaroidItem = mimo::PolaroidItem;
    using PinHit = mimo::PinHit;
    using KnobHit = mimo::KnobHit;
    using ActiveTab = mimo::ActiveTab;
    using LooperState = mimo::LooperState;
    using DragMode = mimo::DragMode;
    using HwState = mimo::HwState;
    using CameraTrackingMode = mimo::CameraTrackingMode;

    MainComponent();
    ~MainComponent() override;

    void paint(juce::Graphics& g) override;
    void resized() override;

    // DarkModeSettingListener
    void darkModeSettingChanged() override;

    // AudioIODeviceCallback
    void audioDeviceIOCallbackWithContext (const float* const* inputChannelData,
                                           int numInputChannels,
                                           float* const* outputChannelData,
                                           int numOutputChannels,
                                           int numSamples,
                                           const juce::AudioIODeviceCallbackContext& context) override;
    void audioDeviceAboutToStart (juce::AudioIODevice* device) override;
    void audioDeviceStopped() override;

    // CameraDevice::Listener
    void imageReceived (const juce::Image& image) override { HardwareManager::processWebcamImage(*this, image); }

    // FileDragAndDropTarget (Drop file audio su Canvas -> Single Sampler V4.4.2)
    bool isInterestedInFileDrag(const juce::StringArray& files) override;
    void filesDropped(const juce::StringArray& files, int x, int y) override;
    std::atomic<bool> samplerRecordingActive { false };

    // Interazioni Mouse & Tastiera Nativa JUCE
    void mouseMove(const juce::MouseEvent& e) override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;
    void mouseDoubleClick(const juce::MouseEvent& e) override;
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override;
    void mouseMagnify(const juce::MouseEvent& e, float scaleFactor) override;
    bool keyPressed(const juce::KeyPress& key) override;
    void visibilityChanged() override;

private:
    void timerCallback() override;

    MiMOLookAndFeel lookAndFeel;
    juce::OpenGLContext openGLContext;
    juce::Image paperTextureCache;
    juce::File cachedTakesDir;
    juce::String lastTakesProjPath;
    juce::String lastTakesProjName;
    size_t lastTimelineSyncNodes = 0;
    size_t lastTimelineSyncCables = 0;
    size_t lastTimelineSyncGroups = 0;
    bool timelineTracksDirty = true;
    mutable std::vector<PinHit> cachedAllPins;
    mutable uint64_t cachedPinsSig = 0;

    // Stato Attivo dell'Applicazione
    ActiveTab activeTab = ActiveTab::Studio;

    // Pan & Zoom liberi sul Canvas Infinito
    juce::Point<float> canvasOffset { 540.0f, 360.0f };
    juce::Point<float> panVelocity { 0.0f, 0.0f };
    float timeSinceLastWheel = 1.0f;
    float canvasZoom = 1.0f;
    int boilTick = 0;
    int frameCounter = 0;

    // Grafo corrente nel Workspace STUDIO
    std::vector<CanvasNode> nodes;
    std::vector<CanvasCable> cables;
    std::vector<CanvasGroup> groups; // Gruppi visivi stile Miro/Figma (P.9)

    // Sidebar destra a scomparsa
    bool sidebarOpen = true;
    bool integratedSectionOpen = true;
    bool instrumentsSectionOpen = true;
    bool drumVoicesDropdownOpen = false;
    bool effectsSectionOpen = false;
    bool utilitiesSectionOpen = false;
    bool visualSectionOpen = false;
    bool settingsOpen = false;
    bool shortcutsModalOpen = false;
    bool colorLegendModalOpen = false;
    bool audioStudioModalOpen = false;
    juce::String pianoRollDrawerNodeId;
    mimo::data::TimelineProject timeline;
    int lastSyncTimelineBeat = -1;
    bool wasTimelineRecording = false;
    ActiveTab lastObservedTab = ActiveTab::Studio;
    void syncTimelineTracksWithStudio();
    void pushTrackMixToSongMixer(const mimo::data::TimelineTrack& trk);
    void swapInstrumentOnCanvasNode(const juce::String& instNodeId, const CatalogItem& item);
    void addEffectToTimelineTrack(const juce::String& trackId, const CatalogItem& fx);
    void removeEffectFromTimelineTrack(const juce::String& fxNodeId);
    void applyCatalogModuleToTimelineTrack(int targetTrackIdx, const CatalogItem& item, bool isEffect);
    void switchNodePatternVariant(const juce::String& nodeId, int targetVariant);
    void recordAutomationForNodeParam(const juce::String& nodeId, const juce::String& paramKey, float normVal,
                                      const juce::String& sourceLabel = {});
    void applyAutomationPlayback(double beatPos, bool& needsRepaint);
    int settingsModalTab = 0; // 0: Audio & Motore, 1: Dispositivi & Cam, 2: Librerie & Plugin, 3: Aspetto & Design, 4: Aiuto & Sistema
    bool returnToSettingsOnClose = false;
    int uiTargetFps = 60;
    bool settingsVolumeDragging = false;
    bool settingsResetArmed = false;
    juce::Point<float> settingsMousePos { -1.0f, -1.0f };
    bool qwertyKeyboardEnabled = false;
    int qwertyOctave = 3;
    bool sidebarAuditionEnabled = true;
    juce::String qwertyTargetNodeId;
    int qwertyActiveNotes[16] = { -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 };
    int pendingOnboardingNoteEvents = 0;
    mimo::data::BadgeProgressStore badgeStore;
    ManifestoPosterState manifestoPoster;
    OnboardingState onboarding;
    BadgeShowcaseState badgeShowcase;
    bool libraryModalOpen = false;
    bool libraryWizardOpen = false;
    int selectedLibraryKindIdx = 0;
    std::set<juce::String> collapsedSubFolders;
    bool isSubFolderOpen(const juce::String& subCat) const { return collapsedSubFolders.find(subCat) == collapsedSubFolders.end(); }
    void toggleSubFolder(const juce::String& subCat)
    {
        if (isSubFolderOpen(subCat))
            collapsedSubFolders.insert(subCat);
        else
            collapsedSubFolders.erase(subCat);
    }
    std::vector<CatalogItem> instrumentCatalog;
    std::vector<CatalogItem> effectCatalog;
    std::vector<CatalogItem> utilityCatalog;
    std::vector<CatalogItem> visualCatalog;
    float sidebarScrollY = 0.0f;
    juce::String sidebarSearchQuery;
    bool sidebarSearchFocused = false;

    // Moduli Integrati
    float micSensitivity = 0.65f;
    bool micTriggerFired = false;
    int micTriggerTicks = 0;

    bool cameraSettingsOpen = false;
    float cameraSensitivity = 0.70f;
    bool cameraMirror = true;
    CameraTrackingMode cameraTrackingMode = CameraTrackingMode::Motion;

    // Microfono + Sintesi Audio
    std::unique_ptr<MicWorker> micWorker;
    std::atomic<int> micStateAtomic { 0 };
    juce::CriticalSection micInfoLock;
    juce::String micStatusText;
    juce::String micDeviceName;
    juce::String preferredMicName;
    juce::StringArray micDeviceList;
    std::atomic<int> micDeviceIndex { -1 };
    std::atomic<int> micInputChannelMode { 0 }; // 0=Auto, 1=Ch1, 2=Ch2, 3=Mix
    std::atomic<float> micInputGainDb { 0.0f }; // -12 .. +24 dB
    std::atomic<bool> micInCanvasAtomic { false };
    std::atomic<bool> micConsumerPresentAtomic { false };
    std::atomic<bool> inTimelineTabAtomic { false };
    std::atomic<uint64_t> micCallbackCounter { 0 };
    std::atomic<bool> micSilentWarning { false };
    std::atomic<bool> micLowQualityWarning { false };
    std::array<float, 3> beatboxCalibCentroids { 320.0f, 1850.0f, 5200.0f };
    bool isMicRecording = false;
    float lastDrawnMicLevel = -1.0f;
    std::atomic<float> realMicLevel { 0.0f };
    std::atomic<float> realMicPeakRaw { 0.0f };
    std::atomic<float> realMicVelocity { 0.0f };
    std::atomic<bool> realMicTriggered { false };
    std::atomic<float> micThresholdAtomic { 0.45f };
    double micSampleRate = 48000.0;
    int micHoldSamples = 0;
    bool micArmed = true;
    float getMicThreshold() const noexcept { return juce::jlimit(0.05f, 0.95f, 0.96f - micSensitivity * 0.86f); }
    void setMicThresholdDirect(float th) noexcept { micSensitivity = juce::jlimit(0.05f, 0.95f, (0.96f - th) / 0.86f); }

    // Pitch & Clock Detection per Microfono (Fase 4)
    PitchDetector micPitchDetector;
    std::atomic<float> micDetectedPitchHz { 0.0f };
    std::atomic<int> micDetectedMidiNote { 0 };
    std::atomic<float> micDetectedPitchCv { 0.0f };
    std::atomic<float> micDynamicEnvelope { 0.0f };
    std::atomic<bool> micIsVoiced { false };
    std::atomic<bool> micContinuousRetrigger { false };
    std::atomic<int> micClockBpm { 120 };
    int micClockSamplesElapsed = 0;
    juce::String micCurrentNoteName = "--";

    // Modulo Percussioni Piezo (da 1 a 5 sensori a contatto, Fase 4 & Fase 12.2.1)
    int activePiezoCount = 4;
    bool piezoPadExpanded[5] = { false, false, false, false, false };
    float piezoSensitivity[5] = { 0.70f, 0.70f, 0.70f, 0.70f, 0.70f };
    bool piezoTriggerFired[5] = { false, false, false, false, false };
    int piezoTriggerTicks[5] = { 0, 0, 0, 0, 0 };
    std::atomic<bool> piezoPadPendingVisual[5] { false, false, false, false, false };
    void triggerPiezoPad(int padIndex, float velocity = 0.85f);

    // Motore Audio Modulare DSP
    mimo::audio::AudioEngine audioEngine;
    std::atomic<float> triggerPulseAlpha { 0.0f };
    std::atomic<int> lastTriggerSourceCode { 0 };
    std::atomic<int> lastTriggerFingerIdx { -1 };
    std::atomic<bool> lastTriggerIsSecondary { false };
    juce::SpinLock triggerPinLock;
    juce::String lastTriggerPinId;
    void setLastTriggerPin(const juce::String& pinId)
    {
        const juce::SpinLock::ScopedLockType sl(triggerPinLock);
        lastTriggerPinId = pinId;
    }
    juce::String getLastTriggerPin()
    {
        const juce::SpinLock::ScopedLockType sl(triggerPinLock);
        return lastTriggerPinId;
    }
    static juce::String getSoundNameForId(int soundId);

    // Sintetizzatore percussivo / sonoro interno
    std::atomic<bool> synthTriggerPending { false };
    std::atomic<float> synthHitVelocity { 0.8f };
    std::atomic<int> synthInstrumentType { 0 };
    std::atomic<float> synthFilterCutoffHz { 2400.0f };
    std::atomic<float> synthFilterReso { 0.3f };
    std::atomic<float> synthMasterGain { 1.20f };
    std::atomic<float> appMasterVolume { 1.20f };
    void setAppMasterVolume(float newVolume);
    float getAppMasterVolume() const noexcept { return appMasterVolume.load(); }
    void saveSettings();
    void loadSettings();
    void setUiTargetFps(int fps);
    void resetSettingsToDefaults();
    double synthSampleRate = 48000.0;
    float synthEnv = 0.0f;
    float synthPitchEnv = 0.0f;
    float synthPhase = 0.0f;
    float synthFilterLp = 0.0f;
    float synthFilterBp = 0.0f;
    uint32_t synthRng = 22222u;

    void setMicStatus(HwState st, const juce::String& text) { HardwareManager::setMicStatus(*this, st, text); }
    juce::String getMicStatusText() const { return HardwareManager::getMicStatusText(*this); }
    juce::String getMicDeviceLabel() const { return HardwareManager::getMicDeviceLabel(*this); }

    // Webcam
    std::unique_ptr<CameraWorker> cameraWorker;
    std::atomic<int> cameraState { 0 };
    juce::CriticalSection cameraInfoLock;
    juce::String cameraStatusText;
    juce::String cameraDeviceName;
    juce::String cameraCaptureFormatDesc;
    juce::StringArray cameraDeviceList;
    std::atomic<int> cameraDeviceIndex { -1 };
    std::atomic<int> cameraFrameCounter { 0 };
    std::atomic<float> cameraCaptureFps { 0.0f };
    std::atomic<juce::int64> lastCameraFrameMs { 0 };
    bool isCameraRecording = false;
    juce::CriticalSection cameraLock;
    juce::Image latestWebcamImage;
    juce::Image prevWebcamImage;
    std::atomic<float> realCameraMotion { 0.0f };
    std::atomic<float> realCameraBrightness { 0.0f };
    std::atomic<float> realCameraCentroidX { 0.0f };
    std::atomic<float> realCameraCentroidY { 0.0f };
    std::atomic<bool> hasNewWebcamFrame { false };

    void setCameraStatus(HwState st, const juce::String& text) { HardwareManager::setCameraStatus(*this, st, text); }
    juce::String getCameraStatusText() const { return HardwareManager::getCameraStatusText(*this); }
    juce::String getCameraDeviceLabel() const { return HardwareManager::getCameraDeviceLabel(*this); }

    bool isDrumInCanvas() const;
    bool isMicInCanvas() const;
    bool isCameraInCanvas() const;
    bool isAnyHandModuleInCanvas() const;
    bool isAnyFaceModuleInCanvas() const;
    bool isAnyBodyModuleInCanvas() const;
    bool isAnyCrowdModuleInCanvas() const;
    bool isHandEnabled(bool isSecondary) const;
    bool isHandTriggersEnabled(bool isSecondary) const;
    bool isGroupEnabled(const juce::String& groupId) const;
    bool isPinEnabled(const juce::String& nodeId, const juce::String& pinId) const;
    void updateHardwareDeviceStates() { HardwareManager::updateHardwareDeviceStates(*this); }
    void startRealMicrophone() { HardwareManager::startRealMicrophone(*this); }
    void stopRealMicrophone() { HardwareManager::stopRealMicrophone(*this); }
    void startRealCamera() { HardwareManager::startRealCamera(*this); }
    void stopRealCamera() { HardwareManager::stopRealCamera(*this); }
    void refreshCameraDevices() { HardwareManager::refreshCameraDevices(*this); }
    void syncVisionConfig() { HardwareManager::syncVisionConfig(*this); }
    void cycleMicDevice() { HardwareManager::cycleMicDevice(*this); }
    void cycleCameraDevice() { HardwareManager::cycleCameraDevice(*this); }
    void toggleDrumInCanvas() { CanvasGraphEditor::toggleDrumInCanvas(*this); }
    void toggleMicInCanvas() { CanvasGraphEditor::toggleMicInCanvas(*this); }
    void toggleCameraInCanvas() { CanvasGraphEditor::toggleCameraInCanvas(*this); }
    void toggleVisionModuleInCanvas(const juce::String& moduleId) { CanvasGraphEditor::toggleVisionModuleInCanvas(*this, moduleId); }
    static juce::Rectangle<float> getIntegratedDeviceRowBounds(const juce::Rectangle<float>& nodeBox)
    {
        return { nodeBox.getX() + 12.0f, nodeBox.getBottom() - 26.0f, nodeBox.getWidth() - 24.0f, 19.0f };
    }

    // MiMO Vision AI Server & Drawer
    std::unique_ptr<mimo::MiMOEyeServer> eyeServer;
    bool eyeDrawerOpen = false;
    bool visionFullMonitorOpen = false;
    int eyeModalTab = 0; // 0 = Setup & Camera, 1 = Categorie Gesture ON/OFF
    bool camDropdownOpen = false;
    bool micDropdownOpen = false;
    bool eyeShowVideo = true;
    int cameraFovMode = 0; // 0 = Auto Intera (FOV Max), 1 = 4:3 Alta (Corpo), 2 = 16:9 Wide, 3 = Verticale Telefono
    bool visionFastRes = true; // true = 480px max edge (ultra-rapida), false = 640px dettaglio
    juce::String preferredCameraName;
    mimo::HandTrackingState latestEyeState;
    mimo::FaceTrackingState latestFaceState;
    mimo::BodyTrackingState latestBodyState;
    mimo::GestureTrackingState latestGestureState;

    int eyeHandFilter = 0;
    int eyePhalanxDetail = 2;
    bool eyeInvertSides = false;
    bool eyeSpatialZoneMode = false;
    bool cameraFastShutter = false;
    float eyePinchSensitivity = 1.0f;
    bool eyeGesturePos3D = true;
    bool eyeGestureFistTilt = true;
    bool eyeGestureFingerFlex = false;
    bool eyeGesturePinchTrig = true;

    void syncEyeNodeOutputsWithDetailSettings() { HardwareManager::syncEyeNodeOutputsWithDetailSettings(*this); }
    std::vector<VideoSourceItem> getVideoSourceItems() const { return HardwareManager::getVideoSourceItems(*this); }
    void selectVideoSource(int pcDeviceIdx = -1, const juce::String& pcDeviceName = {})
    {
        HardwareManager::selectVideoSource(*this, pcDeviceIdx, pcDeviceName);
    }
    juce::StringArray getCameraDropdownOptions() { return HardwareManager::getCameraDropdownOptions(*this); }
    juce::StringArray getMicDropdownOptions() { return HardwareManager::getMicDropdownOptions(*this); }

    // Editor Nodi Nested a tutto schermo e Selezione Nodi (Multipla)
    juce::String expandedNodeId;
    juce::String selectedNodeId;
    std::vector<juce::String> selectedNodeIds;
    std::map<juce::String, juce::Point<float>> dragStartNodeOffsets;
    juce::Point<float> lassoStartWorld;
    juce::Point<float> lassoCurrentWorld;
    juce::Point<float> rightMouseDownPos;
    bool isRightClickPan = false;

    bool isNodeSelected(const juce::String& id) const
    {
        return std::find(selectedNodeIds.begin(), selectedNodeIds.end(), id) != selectedNodeIds.end() || (selectedNodeId == id);
    }
    void selectSingleNode(const juce::String& id)
    {
        selectedNodeIds.clear();
        if (id.isNotEmpty())
            selectedNodeIds.push_back(id);
        selectedNodeId = id;
    }
    void toggleNodeSelection(const juce::String& id)
    {
        auto it = std::find(selectedNodeIds.begin(), selectedNodeIds.end(), id);
        if (it != selectedNodeIds.end())
        {
            selectedNodeIds.erase(it);
            selectedNodeId = selectedNodeIds.empty() ? juce::String() : selectedNodeIds.back();
        }
        else
        {
            selectedNodeIds.push_back(id);
            selectedNodeId = id;
        }
    }
    void clearNodeSelection()
    {
        selectedNodeIds.clear();
        selectedNodeId.clear();
    }
    void bringNodeToFront(const juce::String& id)
    {
        auto it = std::find_if(nodes.begin(), nodes.end(), [&](const CanvasNode& n) { return n.id == id; });
        if (it != nodes.end() && it != nodes.end() - 1)
        {
            CanvasNode nodeCopy = *it;
            nodes.erase(it);
            nodes.push_back(nodeCopy);
        }
    }
    juce::Rectangle<float> getLassoWorldRect() const
    {
        const float x1 = std::min(lassoStartWorld.x, lassoCurrentWorld.x);
        const float y1 = std::min(lassoStartWorld.y, lassoCurrentWorld.y);
        const float x2 = std::max(lassoStartWorld.x, lassoCurrentWorld.x);
        const float y2 = std::max(lassoStartWorld.y, lassoCurrentWorld.y);
        return { x1, y1, std::max(1.0f, x2 - x1), std::max(1.0f, y2 - y1) };
    }

    // Gestione Cronologia Undo/Redo e Clipboard Copia/Incolla
    CanvasUndoManager undoManager;
    void pushUndoSnapshot()
    {
        undoManager.pushSnapshot(nodes, cables, groups);
        markProjectDirty();
    }

    // Stato Progetto Canzone (.mimosong, Auto-Save & Collect All - Fase V4.7.3)
    bool projectDirty = false;
    juce::File currentProjectFile;
    juce::String currentProjectName = "Nuova Canzone";
    int projectVersionCounter = 1;
    double lastAutoSaveTimeSec = 0.0;
    uint64_t lastKnownTransportRev = 0;
    bool projectPillHovered = false;
    bool projectSaveHovered = false;
    juce::String projectToastText;
    double projectToastExpireSec = 0.0;
    std::unique_ptr<juce::FileChooser> projectFileChooser;
    void markProjectDirty() noexcept { projectDirty = true; timeline.bumpRevision(); }
    void showProjectToast(const juce::String& msg) noexcept
    {
        projectToastText = msg;
        projectToastExpireSec = juce::Time::getMillisecondCounterHiRes() * 0.001 + 4.0;
    }
    void undo();
    void redo();
    void copySelectedNodes();
    void pasteNodes();

    // Sistema Polaroid, Album e 5 Slot Scena + 1-Button Looper
    bool hasPendingPolaroid = false;
    PolaroidItem pendingPolaroid;
    bool polaroidHasTyped = false;
    int polaroidCountdownTicks = 18;
    std::vector<PolaroidItem> photoAlbum;
    PolaroidItem sceneSlots[5];
    int activeSceneSlot = 0;
    int editingSlotIndex = -1;

    // Stato Workspace LIVE
    int selectedAlbumIndex = -1;
    juce::String filterEngine = "ALL";
    int hoveredSlotIndex = -1;
    int holdSlotIndex = -1;
    float holdProgress = 0.0f;
    int snappedSlotIndex = -1;
    float snapAnimScale = 1.0f;
    float looperSweepProgress = 0.0f;
    double looperStartTime = 0.0;
    double looperDurationSec = 4.0;
    LooperState looperState = LooperState::Idle;

    // Stato Animazioni & Hover Workspace LIVE (V4.7 Studio Console)
    int liveHoveredAlbumIndex = -1;
    int liveHoveredFilterIndex = -1;
    bool liveHoveredLooper = false;
    bool liveHoveredEmptyReset = false;
    juce::String liveHoveredTip;
    juce::Rectangle<float> liveHoveredRect;
    float liveSlotHoverAnim[5] = { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };
    float liveFilterAnimX = 0.0f;
    float liveFilterAnimW = 0.0f;
    bool liveFilterAnimInit = false;
    float liveAlbumScrollY = 0.0f;
    float liveAlbumTargetScrollY = 0.0f;
    float livePulsePhase = 0.0f;

    void initDefaultLivePresets();
    void toggleLooper();
    void clearLooper();
    void triggerSceneSlot(int slotIdx, bool preserveDirectors = false);

    // Drag & Drop
    DragMode dragMode = DragMode::None;
    juce::Point<float> dragStartMouse;
    juce::Point<float> dragStartOffset;
    juce::String draggedNodeId;
    juce::String draggedBlockId;
    juce::String draggedParamKey;
    float dragStartKnobNorm = 0.0f;

    // Disegno Cavo a Mano Libera
    juce::String cableSourceNodeId;
    juce::String cableSourcePinId;
    bool cableSourceIsOutput = true;
    bool cableSourceIsMod = false;
    bool cableSourceIsTrigger = false;
    bool cableSourceIsSync = false;
    MiMOLookAndFeel::PinShapeType cableSourceShape = MiMOLookAndFeel::PinShapeType::AudioCircle;
    juce::Colour cableSourceColour;
    juce::Point<float> cableStartWorld;
    juce::Point<float> cableCurrentWorld;
    std::vector<juce::Point<float>> cableFreehandWorld;

    // Modifica Diretta BPM & Steps da Tastiera
    juce::String editingBpmNodeId;
    juce::String editingBpmText;
    bool isEditingBpm() const noexcept { return editingBpmNodeId.isNotEmpty(); }

    juce::String editingStepsNodeId;
    juce::String editingStepsText;
    bool isEditingSteps() const noexcept { return editingStepsNodeId.isNotEmpty(); }

    // Modifica Nome Gruppo o Canale Mixer
    juce::String editingGroupId;
    juce::String editingGroupText;
    bool isEditingGroup() const noexcept { return editingGroupId.isNotEmpty(); }

    juce::String editingMixerNodeId;
    int editingMixerChannelIdx = -1;
    juce::String editingMixerText;
    bool isEditingMixerChannel() const noexcept { return editingMixerNodeId.isNotEmpty() && editingMixerChannelIdx >= 0; }
    bool isEditingAnyText() const noexcept { return isEditingBpm() || isEditingSteps() || isEditingGroup() || isEditingMixerChannel(); }

    // Stato Barra Trasporto Globale & Console Dock Inferiore Unificata (V4.7.1)
    bool transportBpmEditing = false;
    juce::String transportBpmEditText;
    bool transportBpmDragging = false;
    float transportBpmDragStartY = 0.0f;
    float transportBpmDragStartVal = 120.0f;
    float dockAnimTabX = 0.0f;
    float dockAnimTabW = 0.0f;
    bool dockAnimInitialized = false;
    int dockHoveredTabIdx = -1;
    juce::String dockHoveredKey;
    juce::String dockHoveredTip;
    juce::Rectangle<float> dockHoveredRect;
    float dockTapFlash = 0.0f;

    juce::String draggedGroupId;
    juce::String selectedGroupId;
    juce::String hoveredGroupId;
    juce::String dropTargetGroupId;
    int groupResizeEdgeMask = 0; // 1=L, 2=R, 4=T, 8=B
    int hoveredGroupEdgeMask = 0;
    juce::Point<float> dragStartGroupMouse;
    juce::Rectangle<float> dragStartGroupBounds;
    std::unordered_map<juce::String, juce::Rectangle<float>> dragStartGroupBoundsMap;
    std::unordered_map<juce::String, juce::Point<float>> dragStartGroupNodeOffsets;
    bool isResizingGroup = false;

    // Selezione Cavi e Pin
    juce::String selectedCableId;
    std::vector<juce::String> selectedCableIds;
    bool isCableSelected(const juce::String& id) const
    {
        return id == selectedCableId || std::find(selectedCableIds.begin(), selectedCableIds.end(), id) != selectedCableIds.end();
    }
    juce::String selectedPinNodeId;
    juce::String selectedPinId;

    bool isUnhookingExistingCable = false;
    CanvasCable unhookedOriginalCable;
    juce::Point<float> unhookDragStartWorld;

    juce::String hoveredPinNodeId;
    juce::String hoveredPinId;
    juce::Point<float> hoveredPinPos;
    bool hasHoveredPin = false;

    CatalogItem draggedCatalogItem;
    PolaroidItem draggedPolaroid;
    juce::Point<float> currentMousePos;
    juce::String hoveredHwNodeId;
    juce::String hoveredAudioCableId;

    // Stato Router Multi-MIDI USB / DIN (Casio + Pico Piezo simultanei)
    enum class MidiConnState { Disconnected, Connecting, Connected, Error };
    juce::Array<juce::MidiDeviceInfo> availableMidiInputs;
    MidiDeviceRouter midiRouter;
    std::unique_ptr<HardwareConsoleController> consoleController;
    juce::String selectedMidiDeviceId;
    juce::String selectedMidiDeviceName;
    MidiConnState midiConnState = MidiConnState::Disconnected;
    juce::String midiStatusText = "Disconnessa";
    std::atomic<int> lastMidiNoteReceived { 48 };
    std::atomic<float> lastMidiVelReceived { 0.85f };
    std::atomic<bool> hasNewExternalMidiNote { false };
    std::atomic<float> lastMidiModWheel { 0.0f };
    std::atomic<bool> hasNewExternalMidiModWheel { false };
    std::atomic<float> lastMidiPitchWheel { 0.5f };
    std::atomic<bool> hasNewExternalMidiPitchWheel { false };
    std::atomic<int> midiBankMsb { 0 };
    std::atomic<int> midiBankLsb { 0 };
    std::atomic<int> lastProgramChangeTone { 0 };
    std::atomic<bool> hasNewMidiProgramChange { false };
    std::unique_ptr<juce::FileChooser> activeFileChooser;
    juce::String virtualKeyboardActiveNodeId;
    int virtualKeyboardActiveNote = -1;

    void applyCt200ToneToNode(const juce::String& nodeId, int newToneNumber, bool syncDefaultKnobs = true, bool recordUndo = true);
    void openSoundFontPickerForNode(const juce::String& nodeId);

    int lastObservedVst3CatalogVersion = 0;
    int lastObservedMarketplaceVersion = 0;
    CommunityViewState communityState;
    bool creatorModeEnabled = true;
    DesignWorkbenchState designState;
    std::unique_ptr<juce::FileChooser> settingsFolderChooser;
    std::unique_ptr<juce::FileChooser> libraryFolderChooser;
    std::unique_ptr<juce::FileChooser> luaScriptChooser;
    void openVst3PickerForNode(const juce::String& nodeId);
    void assignVst3PluginToNode(const juce::String& nodeId, const dsp::ExternalPluginDescriptor& desc, bool recordUndo = true);
    void clearVst3PluginFromNode(const juce::String& nodeId);
    void openVst3EditorWindowForNode(const juce::String& nodeId);
    void setVst3NodeMacroCount(const juce::String& nodeId, int count);
    void toggleVst3NodeLearnSlot(const juce::String& nodeId, int slot);
    void assignVst3NodeMacroParam(const juce::String& nodeId, int macroSlot, int paramIndex);
    void addVst3MacroControlAndLearn(const juce::String& nodeId, KnobParam::ControlStyle style, bool startLearn);
    void setVst3MacroControlStyle(const juce::String& nodeId, const juce::String& paramKey, KnobParam::ControlStyle style);

    void refreshMidiInputDevices();
    void connectMidiInputDevice(const juce::String& deviceId, const juce::String& deviceName);
    void disconnectMidiInputDevice();
    void syncMidiStatusSummary();
    void showMidiDeviceDropdown(const juce::Rectangle<float>& screenRect, const juce::String& targetNodeId = {});
    void routeIncomingMidi(MidiDeviceRole role, const juce::MidiMessage& message);
    void handleIncomingMidiMessage(juce::MidiInput* source, const juce::MidiMessage& message) override;

    // Inizializzazione, Layout, Hit-Testing e Rendering
    void initCatalogs();
    void initDefaultStudioGraph();
    CanvasNode createFxNodeFromCatalog(const CatalogItem& fx, juce::Point<float> worldPos, int uniqueSeed, bool isVertical = false)
    {
        return CanvasGraphHelper::createFxNodeFromCatalog(fx, worldPos, uniqueSeed, isVertical);
    }
    CanvasNode createInstrumentNodeFromCatalog(const CatalogItem& item, juce::Point<float> worldPos, int uniqueSeed = 1)
    {
        return CanvasGraphHelper::createInstrumentNodeFromCatalog(item, worldPos, uniqueSeed);
    }
    void syncAudioRoutes();
    juce::String addChannelToSongMixer(CanvasNode& mixerNode, const juce::String& name, float volume = 1.0f, float pan = 0.0f);

    juce::Point<float> screenToWorld(juce::Point<float> screenPt) const noexcept
    {
        return CanvasGeometry::screenToWorld(screenPt, canvasOffset, canvasZoom);
    }
    juce::Point<float> worldToScreen(juce::Point<float> worldPt) const noexcept
    {
        return CanvasGeometry::worldToScreen(worldPt, canvasOffset, canvasZoom);
    }
    juce::Rectangle<float> worldToScreenRect(juce::Rectangle<float> worldRect) const noexcept
    {
        return CanvasGeometry::worldToScreenRect(worldRect, canvasOffset, canvasZoom);
    }

    float getNodeCalculatedHeight(const CanvasNode& node) const
    {
        return CanvasGeometry::getNodeCalculatedHeight(node);
    }
    const std::vector<PinHit>& collectAllPins() const
    {
        uint64_t sig = static_cast<uint64_t>(nodes.size()) * 14695981039346656037ULL;
        for (const auto& n : nodes)
        {
            auto mix = [&](uint64_t v) noexcept { sig ^= v; sig *= 1099511628211ULL; };
            mix(static_cast<uint64_t>(n.id.hashCode()));
            mix(static_cast<uint64_t>(juce::roundToInt(n.pos.x * 2.0f)));
            mix(static_cast<uint64_t>(juce::roundToInt(n.pos.y * 2.0f)));
            mix(static_cast<uint64_t>(juce::roundToInt(n.size.x * 2.0f)));
            mix(static_cast<uint64_t>(juce::roundToInt(n.size.y * 2.0f)));
            mix(static_cast<uint64_t>(n.mixerChannels.size()));
            mix(static_cast<uint64_t>(n.innerBlocks.size()));
            mix(static_cast<uint64_t>(n.hasHardwareInstLink ? 1 : 0) |
                (static_cast<uint64_t>(n.outputGroups.size()) << 2));
            for (const auto& og : n.outputGroups)
                mix(static_cast<uint64_t>(og.isExpanded ? 1 : 0));
        }
        if (sig != cachedPinsSig || cachedAllPins.empty())
        {
            cachedAllPins = CanvasGeometry::collectAllPins(nodes);
            cachedPinsSig = sig;
        }
        return cachedAllPins;
    }
    juce::Point<float> getPinWorldPos(const juce::String& nodeId, const juce::String& pinId) const
    {
        return CanvasGeometry::getPinWorldPos(nodes, nodeId, pinId);
    }
    juce::Point<float> getPinNormal(const juce::String& nodeId, const juce::String& pinId) const
    {
        return CanvasGeometry::getPinNormal(nodes, nodeId, pinId);
    }
    std::vector<KnobHit> collectCanvasKnobs() const
    {
        if (designState.renderPreviewNodeOverride && designState.hasPreviewNode)
            return CanvasGeometry::collectCanvasKnobs(std::vector<CanvasNode>{ designState.previewNode });
        return CanvasGeometry::collectCanvasKnobs(nodes);
    }

    juce::String findAudioCableNear(juce::Point<float> worldPt, float maxDist = 20.0f) const
    {
        return CanvasGeometry::findAudioCableNear(cables, nodes, worldPt, maxDist);
    }
    juce::String findHwModuleAt(juce::Point<float> worldPt) const
    {
        return CanvasGeometry::findHwModuleAt(nodes, worldPt);
    }
    void insertEffectOnCable(const CatalogItem& fx, const juce::String& cableId, juce::Point<float> worldPos)
    {
        CanvasGraphEditor::insertEffectOnCable(*this, fx, cableId, worldPos);
    }
    void assignInstrumentToHardware(const juce::String& hwNodeId, const CatalogItem& instrument)
    {
        CanvasGraphEditor::assignInstrumentToHardware(*this, hwNodeId, instrument);
    }
    void autoConnectEffectFromLibrary(const CatalogItem& fx)
    {
        CanvasGraphEditor::autoConnectEffectFromLibrary(*this, fx);
    }
    void deleteSelectedEffect()
    {
        CanvasGraphEditor::deleteSelectedEffect(*this);
    }
    void deleteNode(const juce::String& nodeId)
    {
        CanvasGraphEditor::deleteNode(*this, nodeId);
    }

    // Azioni Polaroid
    void triggerSnapPolaroid() { LiveAlbumView::triggerSnapPolaroid(*this); }
    void commitPolaroidToAlbum(const PolaroidItem& item) { LiveAlbumView::commitPolaroidToAlbum(*this, item); }
    void assignPolaroidToSlot(int slotIdx, const PolaroidItem& item) { LiveAlbumView::assignPolaroidToSlot(*this, slotIdx, item); }

    // Inoltro Layout e Bounds
    juce::Rectangle<float> getLooperBounds() const { return BottomDock::getLooperBounds(getWidth(), getHeight(), activeTab); }
    juce::Rectangle<float> getDockTabBounds(int tabIdx) const { return BottomDock::getDockTabBounds(tabIdx, getWidth(), getHeight()); }
    juce::Rectangle<float> getSlotBounds(int slotIdx) const { return BottomDock::getSlotBounds(slotIdx, getWidth(), getHeight(), activeTab); }
    juce::Rectangle<float> getSidebarToggleBounds() const { return SidebarComponent::getSidebarToggleBounds(getWidth(), getHeight(), sidebarOpen); }
    juce::Rectangle<float> getCameraButtonBounds() const { return SidebarComponent::getCameraButtonBounds(getWidth(), getHeight(), sidebarOpen); }
    juce::Rectangle<float> getSettingsButtonBounds() const { return SidebarComponent::getSettingsButtonBounds(getWidth(), getHeight(), sidebarOpen); }
    juce::Rectangle<float> getSettingsPanelBounds() const { return SidebarComponent::getSettingsPanelBounds(getWidth(), getHeight()); }
    juce::Rectangle<float> getSettingsVolumeTrackBounds() const { return SidebarComponent::getSettingsVolumeTrackBounds(getWidth(), getHeight()); }
    juce::Rectangle<float> getSettingsVolDownBtnBounds() const { return SidebarComponent::getSettingsVolDownBtnBounds(getWidth(), getHeight()); }
    juce::Rectangle<float> getSettingsVol100BtnBounds() const { return SidebarComponent::getSettingsVol100BtnBounds(getWidth(), getHeight()); }
    juce::Rectangle<float> getSettingsVol150BtnBounds() const { return SidebarComponent::getSettingsVol150BtnBounds(getWidth(), getHeight()); }
    juce::Rectangle<float> getSettingsVolUpBtnBounds() const { return SidebarComponent::getSettingsVolUpBtnBounds(getWidth(), getHeight()); }
    juce::Rectangle<float> getIntegratedHeaderBounds() const { return SidebarComponent::getIntegratedHeaderBounds(*this); }
    juce::Rectangle<float> getIntegratedBodyBounds() const { return SidebarComponent::getIntegratedBodyBounds(getWidth(), getHeight(), sidebarScrollY, cameraSettingsOpen); }
    juce::Rectangle<float> getDrumSwitchBounds() const { return SidebarComponent::getDrumSwitchBounds(getWidth(), getHeight(), sidebarScrollY, cameraSettingsOpen); }
    juce::Rectangle<float> getMicSwitchBounds() const { return SidebarComponent::getMicSwitchBounds(getWidth(), getHeight(), sidebarScrollY, cameraSettingsOpen); }
    juce::Rectangle<float> getMicSliderBounds() const { return {}; }
    juce::Rectangle<float> getCameraSwitchBounds() const { return SidebarComponent::getCameraSwitchBounds(getWidth(), getHeight(), sidebarScrollY, cameraSettingsOpen); }
    juce::Rectangle<float> getCameraSettingsButtonBounds() const { return SidebarComponent::getCameraSettingsButtonBounds(getWidth(), getHeight(), sidebarScrollY, cameraSettingsOpen); }
    juce::Rectangle<float> getCameraSliderBounds() const { return {}; }
    juce::Rectangle<float> getCameraModePillBounds(int modeIdx) const { return SidebarComponent::getCameraModePillBounds(getWidth(), getHeight(), sidebarScrollY, modeIdx); }
    juce::Rectangle<float> getCameraMirrorCheckboxBounds() const { return SidebarComponent::getCameraMirrorCheckboxBounds(getWidth(), getHeight(), sidebarScrollY); }
    juce::Rectangle<float> getInstrumentsHeaderBounds() const { return SidebarComponent::getInstrumentsHeaderBounds(*this); }
    juce::Rectangle<float> getInstrumentsBodyBounds() const { return SidebarComponent::getInstrumentsBodyBounds(*this); }
    juce::Rectangle<float> getEffectsHeaderBounds() const { return SidebarComponent::getEffectsHeaderBounds(*this); }
    juce::Rectangle<float> getEffectsBodyBounds() const { return SidebarComponent::getEffectsBodyBounds(*this); }
    juce::Rectangle<float> getUtilitiesHeaderBounds() const { return SidebarComponent::getUtilitiesHeaderBounds(*this); }
    juce::Rectangle<float> getUtilitiesBodyBounds() const { return SidebarComponent::getUtilitiesBodyBounds(*this); }
    juce::Rectangle<float> getVisualHeaderBounds() const { return SidebarComponent::getVisualHeaderBounds(*this); }
    juce::Rectangle<float> getVisualBodyBounds() const { return SidebarComponent::getVisualBodyBounds(*this); }
    float getSidebarContentHeight() const { return SidebarComponent::getSidebarContentHeight(*this); }
    float getSidebarMaxScroll() const { return SidebarComponent::getSidebarMaxScroll(getHeight(), getSidebarContentHeight()); }
    juce::Rectangle<float> getSidebarViewportBounds() const { return SidebarComponent::getSidebarViewportBounds(getWidth(), getHeight()); }
    juce::Rectangle<float> getPolaroidCardBounds() const { return { static_cast<float>(getWidth()) * 0.5f - 168.0f, static_cast<float>(getHeight()) * 0.5f - 208.0f, 336.0f, 412.0f }; }

    // Gestione Modalità Notte, Stile Tema & Accelerazione GPU OpenGL
    bool isDarkMode = true;
    bool userChoseVisualStyle = false;
    bool openGlEnabled = true;
    static bool detectSystemDarkMode();
    void setDarkMode(bool dark);
    void toggleDarkMode();
    void setVisualThemeId(const juce::String& themeId, bool markUserChoice = true);
    void setOpenGlEnabled(bool enabled, bool persist = true);
    void syncOpenGlAttachment();

    int fxCounter = 2;
    juce::Image mimoImage;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MainComponent)
};

} // namespace mimo
