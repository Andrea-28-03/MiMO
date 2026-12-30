#pragma once

#include <juce_core/juce_core.h>
#include <juce_graphics/juce_graphics.h>
#include <juce_osc/juce_osc.h>
#include <array>
#include <atomic>
#include <memory>
#include <vector>

namespace mimo
{

namespace audio { class AudioEngine; }
class MimoNativeOnnxVisionEngine;
struct NativeVisionOutput;

struct DirectVisionModRoute
{
    enum class SourceKind : uint8_t
    {
        DxPalmX, DxPalmY, DxPalmZ, DxFist, DxTilt,
        DxFlex0, DxFlex1, DxFlex2, DxFlex3, DxFlex4,
        DxPinch0, DxPinch1, DxPinch2, DxPinch3,
        SxPalmX, SxPalmY, SxPalmZ, SxFist, SxTilt,
        SxFlex0, SxFlex1, SxFlex2, SxFlex3, SxFlex4,
        SxPinch0, SxPinch1, SxPinch2, SxPinch3
    };
    SourceKind source = SourceKind::DxPalmX;
    bool isDirectToneCutoff = false;
    juce::String targetNodeId;
    juce::String targetParamKey;
    float smoothedVal = -1.0f;
};

struct HandLandmark
{
    float x = 0.5f;
    float y = 0.5f;
    float z = 0.0f;
};

struct FacePoint
{
    float x = 0.5f;
    float y = 0.5f;
};

#pragma pack(push, 1)
struct MimoVisionBinaryHandSlot
{
    uint8_t  active = 0;
    uint8_t  lostFrames = 0;
    uint8_t  pinchActiveMask = 0;
    uint8_t  pad = 0;
    float    confidence = 0.0f;
    float    palmX = 0.5f;
    float    palmY = 0.5f;
    float    palmZ = 0.5f;
    float    vx = 0.0f;
    float    vy = 0.0f;
    float    fist = 0.0f;
    float    tilt = 0.5f;
    float    fingerFlex[5] {};
    float    pinches[4] {};
    float    pinchVel[4] {};
    float    landmarks[21 * 3] {};
};

struct MimoVisionBinaryPacket
{
    uint32_t magic = 0x4D495242u; // "MIRB"
    uint32_t seqlock = 0;         // odd = writing, even = stable
    uint16_t version = 1;
    uint16_t flags = 0;           // bit0=handsReady, bit1=faceReady, bit2=poseReady, bit3=gpuActive
    uint64_t timestampUs = 0;
    float    fps = 0.0f;
    float    inferenceMs = 0.0f;
    uint8_t  backendId = 0;       // 0=MP, 1=RTMW-GPU, 2=Maxine
    uint8_t  pad[3] {};
    MimoVisionBinaryHandSlot hands[2]; // [0]=Right/DX, [1]=Left/SX
};
#pragma pack(pop)

static_assert(sizeof(MimoVisionBinaryHandSlot) == 340, "MimoVisionBinaryHandSlot layout mismatch");
static_assert(sizeof(MimoVisionBinaryPacket) == 712, "MimoVisionBinaryPacket layout mismatch");

struct ExtraHandOverlay
{
    juce::String handedness = "Right";
    float confidence = 0.0f;
    float palmX = 0.5f;
    float palmY = 0.5f;
    std::array<HandLandmark, 21> landmarks {};
};

struct HandTrackingState
{
    // Mano Destra (DX — STRICTLY Right, mai scambiata con SX)
    bool hasHand = false;
    float dxConfidence = 0.0f;
    juce::String handedness = "Right";
    std::array<HandLandmark, 21> landmarks {};
    float palmX = 0.5f;
    float palmY = 0.5f;
    float palmZ = 0.5f;
    float fist = 0.0f;
    float handTilt = 0.5f;

    // Flessione individuale delle 5 dita (0.0 = esteso, 1.0 = piegato):
    // [0]=Pollice, [1]=Indice, [2]=Medio, [3]=Anulare, [4]=Mignolo
    std::array<float, 5> fingerFlex { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };

    // 4 Pinch indipendenti: [0]=Indice, [1]=Medio, [2]=Anulare, [3]=Mignolo
    std::array<float, 4> pinches { 0.0f, 0.0f, 0.0f, 0.0f };
    std::array<bool, 4>  pinchActive { false, false, false, false };
    std::array<bool, 4>  pinchTrigger { false, false, false, false };
    std::array<float, 4> pinchVelocity { 0.8f, 0.8f, 0.8f, 0.8f };

    // Mano Sinistra (SX — STRICTLY Left, mai scambiata con DX)
    bool hasSecondaryHand = false;
    float sxConfidence = 0.0f;
    juce::String secondaryHandedness = "Left";
    std::array<HandLandmark, 21> secondaryLandmarks {};
    float secondaryPalmX = 0.5f;
    float secondaryPalmY = 0.5f;
    float secondaryPalmZ = 0.5f;
    float secondaryFist = 0.0f;
    float secondaryHandTilt = 0.5f;
    std::array<float, 5> secondaryFingerFlex { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };
    std::array<float, 4> secondaryPinches { 0.0f, 0.0f, 0.0f, 0.0f };
    std::array<bool, 4>  secondaryPinchActive { false, false, false, false };
    std::array<bool, 4>  secondaryPinchTrigger { false, false, false, false };
    std::array<float, 4> secondaryPinchVelocity { 0.8f, 0.8f, 0.8f, 0.8f };

    // Mani extra (persone 2+ quando num_hands >= 4)
    std::vector<ExtraHandOverlay> extraHands;

    float fps = 0.0f;
    uint32_t frameCount = 0;
    juce::int64 lastTimestamp = 0;
};

struct FaceTrackingState
{
    bool detected = false;
    bool faceReady = false;

    // Sopracciglia (DX / SX + Asimmetria)
    float browDxLift = 0.0f;
    float browDxFurrow = 0.0f;
    float browSxLift = 0.0f;
    float browSxFurrow = 0.0f;
    float browsTilt = 0.5f;

    // Occhi (DX / SX + Sguardo + Spalancamento)
    float eyeDxOpen = 1.0f;
    float eyeDxBlink = 0.0f;
    float eyeSxOpen = 1.0f;
    float eyeSxBlink = 0.0f;
    float gazeX = 0.5f;
    float gazeY = 0.5f;
    float eyesWide = 0.0f;

    // Sorriso & Bocca
    float smileAmount = 0.0f;
    float smileWidth = 0.0f;
    float mouthOpen = 0.0f;
    float smileDx = 0.0f;
    float smileSx = 0.0f;

    // Baffi (Arricciamento & micro-movimenti DX / SX / Centro)
    float baffiCurl = 0.0f;
    float baffiWiggle = 0.5f;
    float baffiDx = 0.0f;
    float baffiSx = 0.0f;

    // Stati trigger correnti
    bool trigBrowDxRaise = false;
    bool trigBrowDxFurrow = false;
    bool trigBrowSxRaise = false;
    bool trigBrowSxFurrow = false;
    bool trigBrowsBoth = false;
    bool trigEyeDxBlink = false;
    bool trigEyeSxBlink = false;
    bool trigEyesDoubleBlink = false;
    bool trigSmileSnap = false;
    bool trigMouthPop = false;
    bool trigBaffiTwitch = false;
    bool trigBaffiDxSnap = false;
    bool trigBaffiSxSnap = false;

    // Punti compatti normalizzati [0..1] per anteprima modulare Canvas
    bool hasOverlay = false;
    std::array<FacePoint, 5> browDxPts {};
    std::array<FacePoint, 5> browSxPts {};
    std::array<FacePoint, 6> eyeDxPts {};
    std::array<FacePoint, 6> eyeSxPts {};
    FacePoint irisDx { 0.6f, 0.4f };
    FacePoint irisSx { 0.4f, 0.4f };
    std::array<FacePoint, 8> mouthPts {};
    std::array<FacePoint, 9> mustachePts {};
    FacePoint subnasale { 0.5f, 0.55f };

    juce::int64 lastTimestamp = 0;
};

struct BodyTrackingState
{
    bool detected = false;
    bool bodyReady = false;

    // Baricentro, Testa & Busto
    float bodyX = 0.5f;
    float bodyY = 0.5f;
    float bodyZ = 0.5f;
    float headX = 0.5f;
    float headY = 0.5f;
    float torsoLean = 0.5f;

    // Braccio Destro (DX — blocco identita' fisico)
    float armDxX = 0.62f;
    float armDxY = 0.50f;
    float elbowDxX = 0.58f;
    float elbowDxY = 0.55f;
    float armDxBend = 0.0f;
    float armDxRaise = 0.0f;
    float armDxVis = 0.0f;

    // Braccio Sinistro (SX — blocco identita' fisico)
    float armSxX = 0.38f;
    float armSxY = 0.50f;
    float elbowSxX = 0.42f;
    float elbowSxY = 0.55f;
    float armSxBend = 0.0f;
    float armSxRaise = 0.0f;
    float armSxVis = 0.0f;

    // Gambe DX / SX
    float hipDxY = 0.40f;
    float kneeDxX = 0.55f;
    float kneeDxY = 0.25f;
    float ankleDxX = 0.55f;
    float ankleDxY = 0.10f;
    float legDxVis = 0.0f;

    float hipSxY = 0.40f;
    float kneeSxX = 0.45f;
    float kneeSxY = 0.25f;
    float ankleSxX = 0.45f;
    float ankleSxY = 0.10f;
    float legSxVis = 0.0f;

    // 17 giunti canonici [0:nose, 1:r_sh, 2:l_sh, 3:r_elb, 4:l_elb, 5:r_wri, 6:l_wri,
    // 7:r_hip, 8:l_hip, 9:r_knee, 10:l_knee, 11:r_ank, 12:l_ank, 13:r_foot, 14:l_foot, 15:r_ear, 16:l_ear]
    std::array<FacePoint, 17> joints {};
    std::array<float, 17> jointVis {};

    // Corpi extra (persone 2..3 per interazioni Social Multi-Persona)
    struct ExtraPoseOverlay
    {
        std::array<FacePoint, 17> joints {};
        std::array<float, 17> jointVis {};
    };
    std::vector<ExtraPoseOverlay> extraPoses;

    juce::int64 lastTimestamp = 0;
};

struct GestureTriggerSpec
{
    const char* jsonKey;
    const char* sourceNodeId;
    const char* pinId;
    const char* label;
    int subVoice;
};

struct TouchLink
{
    float x1 = 0.5f;
    float y1 = 0.5f;
    float x2 = 0.5f;
    float y2 = 0.5f;
    juce::String kind;
};

struct GestureTrackingState
{
    static constexpr size_t kNumTriggers = 67;

    float gDxConf = 0.0f;
    float gSxConf = 0.0f;
    float gHandsSpeed = 0.0f;
    float gClapVel = 0.85f;
    float gRubEnergy = 0.0f;
    float gAirKnobDx = 0.5f;
    float gAirKnobSx = 0.5f;
    float gfHeadTilt = 0.5f;
    float gfHeadYaw = 0.5f;
    float gfHeadPitch = 0.5f;
    float gbLeanX = 0.5f;
    float gbEnergy = 0.0f;
    float scHandsDist = 0.0f;
    float scPeopleDist = 0.0f;
    float scPeopleCount = 0.0f;

    // Modulo Crowd / Spazio & Pubblico (hw-crowd-space)
    float crEnergy = 0.0f;
    float crDensity = 0.0f;
    float crFlowX = 0.5f;
    float crFlowY = 0.5f;
    float crSync = 0.0f;
    std::array<float, 4> crZones { 0.0f, 0.0f, 0.0f, 0.0f };

    // Telemetria Luce AI
    float lightMeanY = 120.0f;
    juce::String lightStatus = "OK";

    std::vector<TouchLink> touchLinks;
    std::array<bool, kNumTriggers> activeTriggers {};
    std::array<juce::int64, kNumTriggers> lastTriggerMs {};
    juce::int64 lastTimestamp = 0;
};

/**
 * Motore AI Locale MiMO Vision (HandLandmarker + FaceLandmarker + PoseLandmarker + Gestures).
 * Gestisce il ponte a bassa latenza (Win32 Shared Memory + fallback HTTP) con il worker Python MediaPipe,
 * mantiene lo stato separato tra DX e SX senza scambi d'identita' e segnala errori e latenza alla UI.
 */
class MiMOEyeServer : public juce::Thread,
                      public juce::OSCReceiver,
                      public juce::OSCReceiver::ListenerWithOSCAddress<juce::OSCReceiver::MessageLoopCallback>
{
public:
    enum class WorkerState
    {
        Idle = 0,
        Starting = 1,
        Ready = 2,
        Error = 3
    };

    explicit MiMOEyeServer(int httpPort = 47810, int oscPort = 47830);
    ~MiMOEyeServer() override;

    void startServer();
    void stopServer();
    void restartWorker();

    // Stato worker AI e diagnostica
    bool isClientConnected() const;
    int getClientFps() const;
    juce::String getClientTypeDescription() const;
    WorkerState getWorkerState() const;
    juce::String getWorkerStatusText() const;
    bool isHandsModelReady() const { return handsModelReady.load(); }
    bool isFaceModelReady() const { return faceModelReady.load(); }
    bool isPoseModelReady() const { return poseModelReady.load(); }
    bool isShmActive() const { return shmWorkerAttached.load(); }
    float getInferenceMs() const { return workerInferenceMs.load(); }
    bool isMediaPipeActive() const;
    int getHttpPort() const { return httpPort; }

    // Lettura istantanea thread-safe dello stato mani, volto, corpo e gesture
    HandTrackingState getLatestState();
    FaceTrackingState getLatestFaceState();
    BodyTrackingState getLatestBodyState();
    GestureTrackingState getLatestGestureState();
    void clearTrackingStates();

    static const std::array<GestureTriggerSpec, GestureTrackingState::kNumTriggers>& getGestureTriggerSpecs();

    struct PinchEvent
    {
        int fingerIndex = -1; // 0=Indice, 1=Medio, 2=Anulare, 3=Mignolo
        float velocity = 0.8f;
        bool isSecondary = false; // false = DX (Right), true = SX (Left)
    };
    std::vector<PinchEvent> consumePinchTriggers();

    struct VisionTriggerEvent
    {
        juce::String sourceNodeId; // "hw-brows", "hw-eyes", "hw-smile", "hw-mustache", "hw-gest-hands", "hw-gest-face", "hw-gest-body"
        juce::String triggerPinId; // es. "trigger:brow_dx_raise", "trigger:g_dx_fist", "trigger:gb_tpose"
        int subVoice = 0;
        float velocity = 0.85f;
    };
    std::vector<VisionTriggerEvent> consumeVisionTriggers();

    // Invio fotogramma video dalla videocamera nativa/virtuale (Camo, Phone Link, Webcam) al worker AI
    void pushVideoFrameForAnalysis(const juce::Image& frame, uint64_t captureTimestampUs = 0);

    // Percorso Single-Pass fuso (downscale + specchio + BGRA->RGB + LUT luce) direttamente in Ping-Pong SHM "MIM3"
    void pushRawBgraFrameFused(const uint8_t* bgraBytes, int srcW, int srcH, int srcStride,
                               int dstW, int dstH, bool mirror,
                               const std::array<uint8_t, 256>* lutR,
                               const std::array<uint8_t, 256>* lutG,
                               const std::array<uint8_t, 256>* lutB,
                               uint64_t captureTimestampUs);

    // Self-Healing & Musical Value Hold durante riconnessione USB/Wi-Fi
    void setCameraReconnecting(bool reconnecting);
    bool isCameraReconnecting() const noexcept { return cameraReconnecting.load(std::memory_order_acquire); }

    // Direct Audio Modulation Thread (250 Hz / 4 ms, MMCSS "Pro Audio") indipendente dalla GUI
    void configureDirectAudioModHost(audio::AudioEngine* engine, std::atomic<float>* synthCutoffHz);
    void updateDirectAudioModRoutes(const std::vector<DirectVisionModRoute>& routes,
                                    bool allowHand3D,
                                    bool dxPalmEnabled, bool dxFingersEnabled,
                                    bool sxPalmEnabled, bool sxFingersEnabled);

    // Configurazione dinamica inviata live via SharedMemory + header /frame.jpg
    void setVisionConfig(bool enableHands, bool enableFace, bool enablePose,
                         bool mirror, bool invertSides, float pinchSensitivity,
                         bool enableCrowd = false);
    void setLightConfig(bool autoMode, float gamma, float clahe, float denoise, float sharpen, float wbNeutralize);
    void setCrowdConfig(bool exhibitionMode, bool freezeHold, float sensitivity, bool excludeTopStrip);
    void triggerCrowdCaptureBg();

    bool isLightAutoMode() const { return lightAutoMode.load(); }
    float getLightGamma() const { return lightGamma.load(); }
    float getLightClahe() const { return lightClahe.load(); }
    float getLightDenoise() const { return lightDenoise.load(); }
    float getLightSharpen() const { return lightSharpen.load(); }
    float getLightWbNeutralize() const { return lightWbNeutralize.load(); }
    bool isCrowdExhibitionMode() const { return crowdExhibitionMode.load(); }
    bool isCrowdFreezeHold() const { return crowdFreezeHold.load(); }
    float getCrowdSensitivity() const { return crowdSensitivity.load(); }
    bool isCrowdExcludeTopStrip() const { return crowdExcludeTopStrip.load(); }
    void setHandFilter(int filterMode) { handFilterMode.store(juce::jlimit(0, 2, filterMode)); writeSharedMemoryHeaderOnly(); }
    int getHandFilter() const { return handFilterMode.load(); }
    void setSocialMultiPerson(bool enabled) { visionSocialMultiPerson.store(enabled); writeSharedMemoryHeaderOnly(); }
    bool isSocialMultiPerson() const { return visionSocialMultiPerson.load(); }
    void setSpatialZoneMode(bool enabled) { visionSpatialZoneMode.store(enabled); writeSharedMemoryHeaderOnly(); }
    bool isSpatialZoneMode() const { return visionSpatialZoneMode.load(); }
    void setWiredHandsMask(int mask) { wiredHandsMask.store(mask & 3); writeSharedMemoryHeaderOnly(); }
    int getWiredHandsMask() const { return wiredHandsMask.load(); }
    void triggerManualHandSwap() { manualSwapSeq.fetch_add(1); writeSharedMemoryHeaderOnly(); }
    void setUpperBodyAnchorEnabled(bool enabled) { visionUpperBodyAnchor.store(enabled); writeSharedMemoryHeaderOnly(); }
    bool isUpperBodyAnchorEnabled() const { return visionUpperBodyAnchor.load(); }
    void setHandsFreezeHold(bool freeze);
    bool isHandsFreezeHold() const { return handsFreezeHold.load(); }
    void startLearnCustomGesture();
    void clearCustomGesture();
    bool isLearningCustomGesture() const { return learningCustomGesture.load(); }
    float getLearnCustomGestureProgress() const;
    bool hasCustomGesture() const { return customGestureReady.load(); }
    float getCustomGestureSimilarity() const { return customGestureSim.load(); }
    bool isNativeOnnxActive() const;
    void setPinchTriggerEnabled(bool enabled) { pinchTriggerEnabled.store(enabled); }
    void setBackendMode(int mode);
    int getBackendMode() const { return visionBackendMode.load(); }
    void setKinematicLeadEnabled(bool enabled) { visionKinematicLead.store(enabled); writeSharedMemoryHeaderOnly(); }
    bool isKinematicLeadEnabled() const { return visionKinematicLead.load(); }
    bool isBidirectionalShmActive() const { return resShmActive.load(); }
    bool isBinarySeqlockActive() const { return binShmActive.load(); }
    juce::String getActiveBackendName() const;

    // Callback immediati trigger audio
    std::function<void(int fingerIdx, float velocity, bool isSecondary)> onPinchTrigger;
    std::function<void(const juce::String& sourceNodeId, const juce::String& triggerPinId, int subVoice, float velocity)> onVisionTrigger;

    // Test manuali dal pannello Setup/Debug
    void injectTestPinch(int fingerIdx, float velocity = 0.85f);
    void injectTestHandMove(float normX, float normY, float normZ);
    void injectTestFaceTrigger(const juce::String& sourceNodeId, const juce::String& triggerPinId,
                               int subVoice, float velocity = 0.85f);

    // Ricezione opzionale pacchetti OSC (/mimo/eye/...)
    void oscMessageReceived(const juce::OSCMessage& message) override;

private:
    void run() override;
    void handleIncomingConnection(std::unique_ptr<juce::StreamingSocket> client);
    void handleHttpRequest(juce::StreamingSocket& client, const juce::String& requestHeader);
    void parseIncomingVisionJson(const juce::String& jsonText);

    void initSharedMemory();
    void shutdownSharedMemory();
    void writeSharedMemoryHeaderOnly();
    void waitAndConsumeResultSharedMemory(unsigned long waitMs);
    bool consumeBinaryHandSeqlock();
    bool shouldUseNativeOnnx() const;
    void ensurePythonWorkerRunning();
    void handleNativeOnnxResult(const NativeVisionOutput& out);
    void evaluateCustomGestureLocked(const HandTrackingState& st, juce::int64 nowMs,
                                     std::vector<VisionTriggerEvent>& outEvents);

    void setWorkerHealth(WorkerState state, const juce::String& statusMsg);

    int httpPort = 47810;
    int oscPort = 47830;

    std::unique_ptr<juce::StreamingSocket> serverSocket;
    juce::ThreadPool httpPool { 4 };

    mutable juce::CriticalSection stateLock;
    HandTrackingState currentState;
    FaceTrackingState currentFaceState;
    BodyTrackingState currentBodyState;
    GestureTrackingState currentGestureState;
    std::vector<PinchEvent> pendingPinchEvents;
    std::vector<VisionTriggerEvent> pendingVisionEvents;
    std::array<bool, 4> prevPinchActiveState { false, false, false, false };
    std::array<bool, 4> prevSecondaryPinchActiveState { false, false, false, false };
    std::array<bool, 13> prevFaceTriggerState {};
    std::array<bool, GestureTrackingState::kNumTriggers> prevGestureTriggerState {};
    std::array<float, 2> prevAcceptedPalmX { 0.5f, 0.5f };
    std::array<float, 2> prevAcceptedPalmY { 0.5f, 0.5f };
    std::array<juce::int64, 2> prevAcceptedMs { 0, 0 };
    std::array<bool, 2> prevSlotHadHand { false, false };
    std::array<int, 2> pendingJumpFrames { 0, 0 };
    std::array<float, 2> pendingJumpX { 0.5f, 0.5f };
    std::array<float, 2> pendingJumpY { 0.5f, 0.5f };

    juce::CriticalSection frameLock;
    juce::MemoryBlock latestFrameJpeg;
    std::atomic<uint32_t> latestFrameSeq { 0 };
    std::atomic<juce::int64> lastMediaPipeDataMs { 0 };
    std::atomic<juce::int64> lastHttpFramePullMs { 0 };
    std::atomic<int> lastFrameW { 0 };
    std::atomic<int> lastFrameH { 0 };
    std::atomic<uint64_t> lastCaptureTsUs { 0 };
    std::atomic<uint32_t> activeShmSlot { 0 };
    std::atomic<bool> cameraReconnecting { false };
    std::atomic<juce::int64> cameraReconnectStartMs { 0 };

    // Stato Direct Audio Modulation Thread (250 Hz, indipendente dal thread GUI)
    audio::AudioEngine* directAudioEngine = nullptr;
    std::atomic<float>* directSynthCutoffHz = nullptr;
    juce::CriticalSection directModLock;
    std::vector<DirectVisionModRoute> directModRoutes;
    std::atomic<bool> directAllowHand3D { false };
    std::atomic<bool> directDxPalmOn { true };
    std::atomic<bool> directDxFingersOn { true };
    std::atomic<bool> directSxPalmOn { true };
    std::atomic<bool> directSxFingersOn { true };
    bool directHandWasActive = false;

    void* shmHandle = nullptr;
    void* shmPtr = nullptr;
    void* shmEvent = nullptr;
    void* resShmHandle = nullptr;
    void* resShmPtr = nullptr;
    void* resShmEvent = nullptr;
    uint32_t lastResShmSeq = 0;
    void* binShmHandle = nullptr;
    void* binShmPtr = nullptr;
    uint32_t lastBinShmSeq = 0;

    struct HandInterpMeta
    {
        double lastUpdateSec = 0.0;
        float vx = 0.0f;
        float vy = 0.0f;
        bool valid = false;
    };
    std::array<HandInterpMeta, 2> handInterp {};

    std::atomic<int> handFilterMode { 0 }; // 0 = Entrambe, 1 = Solo DX, 2 = Solo SX
    std::atomic<bool> pinchTriggerEnabled { true };
    std::atomic<bool> visionHandsEnabled { true };
    std::atomic<bool> visionFaceEnabled { false };
    std::atomic<bool> visionPoseEnabled { false };
    std::atomic<bool> visionCrowdEnabled { false };
    std::atomic<bool> visionMirror { true };
    std::atomic<bool> visionInvertSides { false };
    std::atomic<float> visionPinchSensitivity { 1.0f };
    std::atomic<int> visionBackendMode { 0 }; // 0 = Auto RTX/GPU, 1 = Maxine AR SDK, 2 = MediaPipe VIDEO
    std::atomic<bool> visionKinematicLead { true }; // Anticipo cinematico +14ms per pinch zero-latency
    std::atomic<bool> visionSocialMultiPerson { false };
    std::atomic<bool> visionSpatialZoneMode { false };
    std::atomic<int> wiredHandsMask { 0 }; // bit 0 = DX cablata, bit 1 = SX cablata
    std::atomic<uint32_t> manualSwapSeq { 0 };
    std::atomic<bool> visionUpperBodyAnchor { true };
    std::atomic<bool> handsFreezeHold { false };
    HandTrackingState frozenHandState;

    // 1-Shot Custom Gesture Learner (cosine embedding nel frame locale del palmo)
    std::atomic<bool> learningCustomGesture { false };
    std::atomic<juce::int64> learnCustomStartMs { 0 };
    std::atomic<bool> customGestureReady { false };
    std::atomic<float> customGestureSim { 0.0f };
    std::array<float, 63> customGestureAccum {};
    int customGestureSamples = 0;
    std::array<float, 63> customGestureTemplate {};
    bool prevCustomGestureTrig = false;
    juce::int64 lastCustomGestureFireMs = 0;

    // Controlli Luce & Pre-Processing AI (zero-copy SHM hdr[6]/hdr[7])
    std::atomic<bool> lightAutoMode { true };
    std::atomic<float> lightGamma { 1.0f };
    std::atomic<float> lightClahe { 0.0f };
    std::atomic<float> lightDenoise { 0.0f };
    std::atomic<float> lightSharpen { 0.0f };
    std::atomic<float> lightWbNeutralize { 0.0f };

    // Controlli Crowd / Spazio & Pubblico
    std::atomic<bool> crowdExhibitionMode { false };
    std::atomic<bool> crowdFreezeHold { false };
    std::atomic<float> crowdSensitivity { 0.5f };
    std::atomic<uint32_t> crowdBgCaptureSeq { 0 };
    std::atomic<bool> crowdExcludeTopStrip { false };

    std::atomic<bool> clientConnected { false };
    std::atomic<int> clientFps { 0 };
    std::atomic<float> workerInferenceMs { 0.0f };
    std::atomic<bool> shmWorkerAttached { false };
    std::atomic<bool> resShmActive { false };
    std::atomic<bool> binShmActive { false };
    std::atomic<bool> handsModelReady { false };
    std::atomic<bool> faceModelReady { false };
    std::atomic<bool> poseModelReady { false };
    std::atomic<int> workerStateInt { static_cast<int>(WorkerState::Idle) };
    mutable juce::CriticalSection healthLock;
    juce::String workerStatusText { "Motore AI fermo" };
    juce::String activeBackendName { "Auto GPU/VIDEO" };

    class LocalMediaPipeWorker;
    class DirectAudioModThread;
    std::unique_ptr<LocalMediaPipeWorker> mpWorker;
    std::unique_ptr<DirectAudioModThread> directModThread;
    std::unique_ptr<MimoNativeOnnxVisionEngine> nativeOnnx;
    juce::CriticalSection workerLifecycleLock;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MiMOEyeServer)
};

} // namespace mimo
