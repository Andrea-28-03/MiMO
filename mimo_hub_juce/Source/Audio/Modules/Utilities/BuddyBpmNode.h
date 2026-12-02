#pragma once

#include "../../DSPUtils.h"
#include "../../NodeAudioProcessor.h"
#include <atomic>
#include <cmath>

namespace mimo::dsp
{

// ============================================================================
// BuddyBpmNode ("buddy-bpm")
// Modulo Companion Master BPM & Clock Sync di MiMO Hub.
// Genera tempo da 30 a 300 BPM, impulsi 1/4 di battuta, e sincronizzazione
// real-time per tutti i moduli collegati tramite cavi gialli SyncSquare.
// Audio thread real-time safe (lock-free, zero allocazioni in memoria dinamica).
// ============================================================================
class BuddyBpmNode : public mimo::audio::NodeAudioProcessor
{
public:
    BuddyBpmNode()
    {
        bpm.store(120.0f);
        running.store(true);
        beatTriggered.store(false);
        beatPhase.store(0.0f);
    }

    void reset(double sampleRate) noexcept override
    {
        sr = std::max(8000.0, sampleRate);
        phaseAcc = 0.0;
        beatTriggered.store(false);
        beatPhase.store(0.0f);
    }

    void trigger(int /*voiceIndex*/, float /*velocity*/) noexcept override
    {
        // Tap Tempo / Reset di fase battito immediato
        phaseAcc = 0.0;
        beatPhase.store(0.0f);
        beatTriggered.store(true);
    }

    void setBpm(float newBpm) override
    {
        bpm.store(juce::jlimit(30.0f, 300.0f, newBpm));
        bpmSyncDirty.store(true);
    }

    float getBpm() const noexcept override
    {
        return bpm.load();
    }

    void incrementBpm(float delta = 1.0f) noexcept
    {
        const float current = bpm.load();
        bpm.store(juce::jlimit(30.0f, 300.0f, current + delta));
        bpmSyncDirty.store(true);
    }

    bool pullBpmSyncDirty() noexcept
    {
        return bpmSyncDirty.exchange(false);
    }

    bool isRunning() const noexcept { return running.load(); }
    void setRunning(bool on) noexcept { running.store(on); }
    void setTransportPlaying(bool isPlaying) noexcept override { running.store(isPlaying); }
    void rewindTransport() noexcept override
    {
        phaseAcc = 0.0;
        beatCounter = 0;
        beatPhase.store(0.0f);
        beatIndex.store(0);
        beatTriggered.store(false);
        barTriggered.store(false);
    }
    void syncToTransportBeat(double beatPos, float newBpm) noexcept override
    {
        bpm.store(juce::jlimit(30.0f, 300.0f, newBpm));
        const double b = std::max(0.0, beatPos);
        const double frac = b - std::floor(b);
        phaseAcc = frac;
        beatCounter = static_cast<int>(static_cast<long long>(std::floor(b + 1e-9)) % 4);
        beatIndex.store(beatCounter);
        beatPhase.store(static_cast<float>(frac));
        beatTriggered.store(false);
        barTriggered.store(false);
    }

    bool pullBeatTrigger() noexcept
    {
        return beatTriggered.exchange(false);
    }

    bool pullBarTrigger() noexcept
    {
        return barTriggered.exchange(false);
    }

    int getBeatIndex() const noexcept { return beatIndex.load(); }

    void tapTempoFromUi(double nowMs) noexcept
    {
        if (lastTapMs > 0.0)
        {
            const double delta = nowMs - lastTapMs;
            if (delta >= 200.0 && delta <= 2000.0)
            {
                const float tappedBpm = juce::jlimit(30.0f, 300.0f, static_cast<float>(60000.0 / delta));
                setBpm(tappedBpm);
            }
        }
        lastTapMs = nowMs;
        phaseAcc = 0.0;
        beatCounter = 0;
        beatIndex.store(0);
        beatPhase.store(0.0f);
        beatTriggered.store(true);
        barTriggered.store(true);
    }

    float getBeatPhase() const noexcept
    {
        return beatPhase.load();
    }

    void setParameter(const juce::String& paramKey, float normalizedValue) override
    {
        const float v = juce::jlimit(0.0f, 1.0f, normalizedValue);
        if (paramKey == "bpm" || paramKey == "tempo" || paramKey == "rate")
        {
            bpm.store(30.0f + v * 270.0f);
            bpmSyncDirty.store(true);
        }
        else if (paramKey == "run" || paramKey == "play")
        {
            running.store(v >= 0.5f);
        }
    }

    void processBlock(float* /*left*/, float* /*right*/, int numSamples) noexcept override
    {
        if (!running.load() || numSamples <= 0)
            return;

        const double curBpm = static_cast<double>(juce::jlimit(30.0f, 300.0f, bpm.load()));
        const double beatsPerSample = (curBpm / 60.0) / sr;
        const double oldPhase = phaseAcc;

        phaseAcc += beatsPerSample * static_cast<double>(numSamples);

        if (std::floor(phaseAcc) > std::floor(oldPhase))
        {
            beatTriggered.store(true);
            beatCounter = (beatCounter + 1) % 4;
            beatIndex.store(beatCounter);
            if (beatCounter == 0)
                barTriggered.store(true);
        }

        phaseAcc = std::fmod(phaseAcc, 1.0);
        beatPhase.store(static_cast<float>(phaseAcc));
    }

    float getModulationValue(const juce::String& pinId) const noexcept override
    {
        if (pinId == "sync:bpm" || pinId == "bpm")
            return (bpm.load() - 30.0f) / 270.0f;
        return beatPhase.load();
    }

private:
    double sr = 48000.0;
    double phaseAcc = 0.0;
    double lastTapMs = 0.0;
    int beatCounter = 0;
    std::atomic<float> bpm { 120.0f };
    std::atomic<bool> running { true };
    std::atomic<bool> beatTriggered { false };
    std::atomic<bool> barTriggered { false };
    std::atomic<bool> bpmSyncDirty { false };
    std::atomic<float> beatPhase { 0.0f };
    std::atomic<int> beatIndex { 0 };
};

} // namespace mimo::dsp
