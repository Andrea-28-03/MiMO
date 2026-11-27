#pragma once

#include <juce_core/juce_core.h>
#include <array>
#include <atomic>
#include <functional>
#include <mutex>
#include <vector>

namespace mimo::visual
{

struct VisualTelemetrySnapshot
{
    float masterPeak = 0.0f;
    float bpm = 120.0f;
    float beatPhase = 0.0f;
    float pitchNorm = 0.5f;
    bool gateActive = false;
    float handX = 0.5f;
    float handY = 0.5f;
    float handZ = 0.5f;
    float handPinch = 0.0f;
};

struct VisualOutputFrame
{
    float r = 0.95f;
    float g = 0.45f;
    float b = 0.71f;
    float brightness = 0.75f;
    float energy = 0.0f;
    float beatPulse = 0.0f;
    float hue = 0.88f;
    float shaderTime = 0.0f;
    bool strobe = false;
    uint64_t frameCount = 0;
};

/**
 * Binario 3 Disaccoppiato (V4.6.1): Thread grafico/rete dedicato a 60 FPS.
 * Legge solo telemetria atomica dall'audio/sensori, a zero impatto sulla latenza audio.
 */
class VisualLightEngine : private juce::Thread
{
public:
    using FrameListener = std::function<void(const VisualOutputFrame&)>;

    static VisualLightEngine& instance();
    static void shutdown();

    void publishTelemetry(float masterPeak,
                          float bpm,
                          float beatPhase,
                          float pitchNorm,
                          bool gateActive,
                          float handX,
                          float handY,
                          float handZ,
                          float handPinch) noexcept;

    VisualTelemetrySnapshot getTelemetry() const noexcept;
    VisualOutputFrame getLatestFrame() const noexcept;
    float getVisualFps() const noexcept { return measuredFps.load(std::memory_order_acquire); }

    void setOutputListener(int slotId, FrameListener cb);
    void clearOutputListener(int slotId);

    void pushNodeTrigger(const juce::String& nodeId, float velocity = 1.0f) noexcept;
    void pushNodeBpm(const juce::String& nodeId, float bpm) noexcept;
    float peekNodePulse(const juce::String& nodeId) const noexcept;
    float consumeNodePulse(const juce::String& nodeId, float decayStep = 0.08f) noexcept;
    float getNodeBpm(const juce::String& nodeId, float fallbackBpm = 120.0f) const noexcept;

private:
    VisualLightEngine();
    ~VisualLightEngine() override;

    void run() override;

    struct NodePulseSlot
    {
        std::atomic<uint64_t> hash { 0 };
        std::atomic<float> pulse { 0.0f };
        std::atomic<float> bpm { 0.0f };
    };
    static constexpr int kMaxNodePulseSlots = 32;
    std::array<NodePulseSlot, kMaxNodePulseSlots> nodePulseSlots;
    NodePulseSlot* findOrAllocPulseSlot(const juce::String& nodeId) noexcept;
    const NodePulseSlot* findPulseSlot(const juce::String& nodeId) const noexcept;

    std::atomic<float> telPeak { 0.0f };
    std::atomic<float> telBpm { 120.0f };
    std::atomic<float> telBeatPhase { 0.0f };
    std::atomic<float> telPitch { 0.5f };
    std::atomic<bool>  telGate { false };
    std::atomic<float> telHandX { 0.5f };
    std::atomic<float> telHandY { 0.5f };
    std::atomic<float> telHandZ { 0.5f };
    std::atomic<float> telPinch { 0.0f };

    mutable std::mutex frameMutex;
    VisualOutputFrame latestFrame;
    std::atomic<float> measuredFps { 60.0f };

    std::mutex listenersMutex;
    std::vector<std::pair<int, FrameListener>> outputListeners;
    std::atomic<bool> stopping { false };
};

} // namespace mimo::visual
