#include "VisualLightEngine.h"
#include <juce_graphics/juce_graphics.h>
#include <algorithm>
#include <cmath>

namespace mimo::visual
{

namespace
{
VisualLightEngine* gVisualEngineInstance = nullptr;
std::mutex gVisualEngineInitMutex;
} // namespace

VisualLightEngine& VisualLightEngine::instance()
{
    std::lock_guard<std::mutex> lock(gVisualEngineInitMutex);
    if (gVisualEngineInstance == nullptr)
        gVisualEngineInstance = new VisualLightEngine();
    return *gVisualEngineInstance;
}

void VisualLightEngine::shutdown()
{
    std::lock_guard<std::mutex> lock(gVisualEngineInitMutex);
    if (gVisualEngineInstance != nullptr)
    {
        delete gVisualEngineInstance;
        gVisualEngineInstance = nullptr;
    }
}

VisualLightEngine::VisualLightEngine()
    : juce::Thread("MiMO-VisualLight-60FPS")
{
    startThread(juce::Thread::Priority::normal);
}

VisualLightEngine::~VisualLightEngine()
{
    stopping.store(true, std::memory_order_release);
    signalThreadShouldExit();
    notify();
    stopThread(1500);
}

void VisualLightEngine::publishTelemetry(float masterPeak,
                                         float bpm,
                                         float beatPhase,
                                         float pitchNorm,
                                         bool gateActive,
                                         float handX,
                                         float handY,
                                         float handZ,
                                         float handPinch) noexcept
{
    telPeak.store(juce::jlimit(0.0f, 1.5f, masterPeak), std::memory_order_relaxed);
    telBpm.store(juce::jlimit(30.0f, 300.0f, bpm), std::memory_order_relaxed);
    telBeatPhase.store(juce::jlimit(0.0f, 1.0f, beatPhase), std::memory_order_relaxed);
    telPitch.store(juce::jlimit(0.0f, 1.0f, pitchNorm), std::memory_order_relaxed);
    telGate.store(gateActive, std::memory_order_relaxed);
    telHandX.store(juce::jlimit(0.0f, 1.0f, handX), std::memory_order_relaxed);
    telHandY.store(juce::jlimit(0.0f, 1.0f, handY), std::memory_order_relaxed);
    telHandZ.store(juce::jlimit(0.0f, 1.0f, handZ), std::memory_order_relaxed);
    telPinch.store(juce::jlimit(0.0f, 1.0f, handPinch), std::memory_order_relaxed);
}

VisualTelemetrySnapshot VisualLightEngine::getTelemetry() const noexcept
{
    VisualTelemetrySnapshot s;
    s.masterPeak = telPeak.load(std::memory_order_relaxed);
    s.bpm        = telBpm.load(std::memory_order_relaxed);
    s.beatPhase  = telBeatPhase.load(std::memory_order_relaxed);
    s.pitchNorm  = telPitch.load(std::memory_order_relaxed);
    s.gateActive = telGate.load(std::memory_order_relaxed);
    s.handX      = telHandX.load(std::memory_order_relaxed);
    s.handY      = telHandY.load(std::memory_order_relaxed);
    s.handZ      = telHandZ.load(std::memory_order_relaxed);
    s.handPinch  = telPinch.load(std::memory_order_relaxed);
    return s;
}

VisualOutputFrame VisualLightEngine::getLatestFrame() const noexcept
{
    std::lock_guard<std::mutex> lock(frameMutex);
    return latestFrame;
}

void VisualLightEngine::setOutputListener(int slotId, FrameListener cb)
{
    std::lock_guard<std::mutex> lock(listenersMutex);
    for (auto& entry : outputListeners)
    {
        if (entry.first == slotId)
        {
            entry.second = std::move(cb);
            return;
        }
    }
    outputListeners.push_back({ slotId, std::move(cb) });
}

void VisualLightEngine::clearOutputListener(int slotId)
{
    std::lock_guard<std::mutex> lock(listenersMutex);
    outputListeners.erase(std::remove_if(outputListeners.begin(), outputListeners.end(),
        [slotId](const auto& e) { return e.first == slotId; }), outputListeners.end());
}

void VisualLightEngine::run()
{
    double lastTimeMs = juce::Time::getMillisecondCounterHiRes();
    float accumTime = 0.0f;
    uint64_t count = 0;

    while (!threadShouldExit() && !stopping.load(std::memory_order_acquire))
    {
        const double nowMs = juce::Time::getMillisecondCounterHiRes();
        const float dt = static_cast<float>(juce::jlimit(0.001, 0.1, (nowMs - lastTimeMs) * 0.001));
        lastTimeMs = nowMs;
        accumTime += dt;
        measuredFps.store(1.0f / std::max(0.005f, dt), std::memory_order_release);

        const auto tel = getTelemetry();
        const float beatRate = tel.bpm / 60.0f;
        const float beatPhase = std::fmod(accumTime * beatRate, 1.0f);
        const float pulse = std::exp(-beatPhase * 4.2f);
        const float energy = juce::jlimit(0.0f, 1.0f, tel.masterPeak * 0.85f + pulse * 0.25f);
        const float hue = std::fmod(0.84f + tel.handX * 0.28f + tel.pitchNorm * 0.14f, 1.0f);
        const auto hsvCol = juce::Colour::fromHSV(hue, 0.78f + 0.18f * tel.handPinch,
                                                  juce::jlimit(0.22f, 1.0f, 0.42f + energy * 0.58f), 1.0f);

        VisualOutputFrame nextFrame;
        nextFrame.r = hsvCol.getFloatRed();
        nextFrame.g = hsvCol.getFloatGreen();
        nextFrame.b = hsvCol.getFloatBlue();
        nextFrame.brightness = hsvCol.getBrightness();
        nextFrame.energy = energy;
        nextFrame.beatPulse = pulse;
        nextFrame.hue = hue;
        nextFrame.shaderTime = accumTime;
        nextFrame.strobe = (tel.handPinch > 0.72f) || (tel.masterPeak > 0.88f && beatPhase < 0.18f);
        nextFrame.frameCount = ++count;

        {
            std::lock_guard<std::mutex> lock(frameMutex);
            latestFrame = nextFrame;
        }

        std::vector<FrameListener> cbs;
        {
            std::lock_guard<std::mutex> lock(listenersMutex);
            cbs.reserve(outputListeners.size());
            for (const auto& entry : outputListeners)
                if (entry.second)
                    cbs.push_back(entry.second);
        }
        for (const auto& cb : cbs)
            cb(nextFrame);

        wait(16);
    }
}

namespace
{
inline uint64_t hashNodeId64(const juce::String& nodeId) noexcept
{
    uint64_t h = 14695981039346656037ULL;
    const auto utf = nodeId.toRawUTF8();
    for (const char* p = utf; *p != '\0'; ++p)
    {
        h ^= static_cast<uint8_t>(*p);
        h *= 1099511628211ULL;
    }
    return h != 0 ? h : 1ULL;
}
} // namespace

VisualLightEngine::NodePulseSlot* VisualLightEngine::findOrAllocPulseSlot(const juce::String& nodeId) noexcept
{
    const uint64_t target = hashNodeId64(nodeId);
    for (auto& slot : nodePulseSlots)
    {
        uint64_t cur = slot.hash.load(std::memory_order_acquire);
        if (cur == target)
            return &slot;
        if (cur == 0 && slot.hash.compare_exchange_strong(cur, target, std::memory_order_acq_rel))
            return &slot;
    }
    return nullptr;
}

const VisualLightEngine::NodePulseSlot* VisualLightEngine::findPulseSlot(const juce::String& nodeId) const noexcept
{
    const uint64_t target = hashNodeId64(nodeId);
    for (const auto& slot : nodePulseSlots)
    {
        const uint64_t cur = slot.hash.load(std::memory_order_acquire);
        if (cur == target)
            return &slot;
        if (cur == 0)
            break;
    }
    return nullptr;
}

void VisualLightEngine::pushNodeTrigger(const juce::String& nodeId, float velocity) noexcept
{
    if (auto* slot = findOrAllocPulseSlot(nodeId))
        slot->pulse.store(juce::jlimit(0.1f, 1.0f, velocity), std::memory_order_release);
}

void VisualLightEngine::pushNodeBpm(const juce::String& nodeId, float bpm) noexcept
{
    if (auto* slot = findOrAllocPulseSlot(nodeId))
        slot->bpm.store(juce::jlimit(30.0f, 300.0f, bpm), std::memory_order_release);
}

float VisualLightEngine::peekNodePulse(const juce::String& nodeId) const noexcept
{
    if (const auto* slot = findPulseSlot(nodeId))
        return slot->pulse.load(std::memory_order_acquire);
    return 0.0f;
}

float VisualLightEngine::consumeNodePulse(const juce::String& nodeId, float decayStep) noexcept
{
    if (auto* slot = findOrAllocPulseSlot(nodeId))
    {
        const float cur = slot->pulse.load(std::memory_order_acquire);
        const float next = std::max(0.0f, cur - juce::jlimit(0.01f, 0.5f, decayStep));
        slot->pulse.store(next, std::memory_order_release);
        return cur;
    }
    return 0.0f;
}

float VisualLightEngine::getNodeBpm(const juce::String& nodeId, float fallbackBpm) const noexcept
{
    if (const auto* slot = findPulseSlot(nodeId))
    {
        const float b = slot->bpm.load(std::memory_order_acquire);
        if (b >= 30.0f)
            return b;
    }
    return fallbackBpm;
}

} // namespace mimo::visual
