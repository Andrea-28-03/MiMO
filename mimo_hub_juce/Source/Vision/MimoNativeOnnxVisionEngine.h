#pragma once

#include <juce_core/juce_core.h>
#include <juce_graphics/juce_graphics.h>
#include "../Networking/MiMOEyeServer.h"
#include <array>
#include <atomic>
#include <functional>
#include <memory>
#include <vector>

namespace mimo
{

struct NativeHandOutput
{
    bool active = false;
    float confidence = 0.0f;
    float palmX = 0.5f;
    float palmY = 0.5f;
    float palmZ = 0.5f;
    float vx = 0.0f;
    float vy = 0.0f;
    float fist = 0.0f;
    float tilt = 0.5f;
    std::array<float, 5> fingerFlex {};
    std::array<float, 4> pinches {};
    std::array<bool, 4> pinchActive {};
    std::array<float, 4> pinchVel { 0.8f, 0.8f, 0.8f, 0.8f };
    std::array<HandLandmark, 21> landmarks {};
};

struct NativeVisionOutput
{
    NativeHandOutput rightHand; // DX
    NativeHandOutput leftHand;  // SX
    bool wantPose = false;
    bool poseDetected = false;
    std::array<FacePoint, 17> poseJoints {};
    std::array<float, 17> poseVis {};
    float inferenceMs = 0.0f;
    float fps = 0.0f;
    bool isGpu = false;
};

/**
 * Motore Vision C++20 nativo in-process (ONNX Runtime DirectML + YOLOX-tiny + RTMW WholeBody 133pt).
 * Zero python.exe esterno, zero IPC, zero JSON: caricamento dinamico di onnxruntime.dll su Windows
 * (licenze 100% commercial-safe: ONNX Runtime MIT, OpenMMLab RTMW/YOLOX Apache-2.0).
 */
class MimoNativeOnnxVisionEngine : public juce::Thread
{
public:
    using ResultCallback = std::function<void(const NativeVisionOutput&)>;

    explicit MimoNativeOnnxVisionEngine(ResultCallback cb);
    ~MimoNativeOnnxVisionEngine() override;

    void startEngine();
    void stopEngine();

    bool isReady() const noexcept { return ready.load(std::memory_order_acquire); }
    bool isInitializing() const noexcept { return isThreadRunning() && !initFinished.load(std::memory_order_acquire); }
    bool isUsingGpu() const noexcept { return usingGpu.load(std::memory_order_acquire); }
    juce::String getBackendLabel() const;
    juce::String getLastError() const;

    // Copia non-bloccante RGB -> coda doppia per il thread inferenza dedicato
    void submitFrame(const juce::Image& frame,
                     bool mirror,
                     bool invertSides,
                     float pinchSens,
                     bool wantPose);

    void resetTracker();

private:
    void run() override;

    struct FrameSlot
    {
        std::vector<uint8_t> rgb;
        int w = 0;
        int h = 0;
        bool mirror = true;
        bool invertSides = false;
        float pinchSens = 1.0f;
        bool wantPose = false;
        uint64_t seq = 0;
    };

    ResultCallback onResult;
    juce::CriticalSection frameLock;
    FrameSlot pendingFrame;
    juce::WaitableEvent frameEvent;
    std::atomic<uint64_t> submittedSeq { 0 };
    std::atomic<bool> resetRequested { false };

    std::atomic<bool> ready { false };
    std::atomic<bool> initFinished { false };
    std::atomic<bool> usingGpu { false };
    mutable juce::CriticalSection infoLock;
    juce::String backendLabel { "ONNX Nativo (Init...)" };
    juce::String lastError;

    struct Impl;
    std::unique_ptr<Impl> impl;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MimoNativeOnnxVisionEngine)
};

} // namespace mimo
