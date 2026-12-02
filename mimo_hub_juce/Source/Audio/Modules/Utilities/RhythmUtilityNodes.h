#pragma once

#include "../../NodeAudioProcessor.h"
#include <array>
#include <atomic>
#include <cmath>

namespace mimo::dsp
{

/**
 * Euclidean Trigger Generator ("buddy-euclidean")
 * Genera pattern ritmici euclidei E(k, n, rot) sincronizzati a BPM o trigger:in.
 */
class EuclideanTriggerNode : public mimo::audio::NodeAudioProcessor
{
public:
    EuclideanTriggerNode() { recomputePattern(); }

    void reset(double sampleRate) noexcept override
    {
        sr = std::max(8000.0, sampleRate);
        samplesElapsed = 0.0;
        currentStep.store(0);
        triggerFired.store(false);
    }

    void trigger(int subVoice, float /*velocity*/) noexcept override
    {
        samplesElapsed = 0.0;
        if (subVoice == 99 || isTriggerResetMode())
            currentStep.store(0);
        else
            currentStep.store((currentStep.load() + 1) % std::max(1, steps.load()));

        if (pattern[static_cast<size_t>(currentStep.load())].load())
            triggerFired.store(true);
    }

    bool pullTrigger() noexcept { return triggerFired.exchange(false); }
    int getCurrentStep() const noexcept { return currentStep.load(); }
    int getPulses() const noexcept { return pulses.load(); }
    int getRotation() const noexcept { return rotation.load(); }
    int getSteps() const noexcept override { return steps.load(); }
    bool isStepHit(int idx) const noexcept { return (idx >= 0 && idx < 32) ? pattern[static_cast<size_t>(idx)].load() : false; }

    void setEuclidean(int k, int n, int rot) noexcept
    {
        const int nn = juce::jlimit(1, 32, n);
        const int kk = juce::jlimit(0, nn, k);
        const int rr = ((rot % nn) + nn) % nn;
        steps.store(nn);
        pulses.store(kk);
        rotation.store(rr);
        recomputePattern();
    }

    void setSteps(int newSteps) override
    {
        setEuclidean(pulses.load(), newSteps, rotation.load());
    }

    void setBpm(float newBpm) override { bpm.store(juce::jlimit(30.0f, 300.0f, newBpm)); }
    float getBpm() const noexcept override { return bpm.load(); }
    void setTransportPlaying(bool on) noexcept override { running.store(on); }
    void rewindTransport() noexcept override { samplesElapsed = 0.0; currentStep.store(0); triggerFired.store(false); }
    void syncToTransportBeat(double beatPos, float newBpm) noexcept override
    {
        const float clampedBpm = juce::jlimit(30.0f, 300.0f, newBpm);
        bpm.store(clampedBpm);
        const int n = std::max(1, steps.load());
        const double stepFloat = std::max(0.0, beatPos) * 4.0;
        const long long stIdx = static_cast<long long>(std::floor(stepFloat + 1e-9));
        currentStep.store(static_cast<int>(stIdx % n));
        const double stepSamples = sr * (60.0 / static_cast<double>(clampedBpm)) * 0.25;
        samplesElapsed = (stepFloat - std::floor(stepFloat)) * stepSamples;
        triggerFired.store(false);
    }

    void setParameter(const juce::String& key, float norm) override
    {
        const float v = juce::jlimit(0.0f, 1.0f, norm);
        if (key == "pulses")      setEuclidean(juce::roundToInt(v * static_cast<float>(steps.load())), steps.load(), rotation.load());
        else if (key == "steps")  setEuclidean(pulses.load(), 1 + juce::roundToInt(v * 31.0f), rotation.load());
        else if (key == "rot")    setEuclidean(pulses.load(), steps.load(), juce::roundToInt(v * static_cast<float>(std::max(1, steps.load() - 1))));
        else if (key == "bpm")    bpm.store(30.0f + v * 270.0f);
    }

    void processBlock(float* /*l*/, float* /*r*/, int numSamples) noexcept override
    {
        if (!running.load() || numSamples <= 0)
            return;
        const double stepSamples = sr * (60.0 / static_cast<double>(juce::jlimit(30.0f, 300.0f, bpm.load()))) * 0.25;
        samplesElapsed += static_cast<double>(numSamples);
        if (samplesElapsed >= stepSamples)
        {
            samplesElapsed -= stepSamples;
            trigger(0, 0.9f);
        }
    }

private:
    void recomputePattern() noexcept
    {
        const int n = std::max(1, steps.load());
        const int k = juce::jlimit(0, n, pulses.load());
        const int r = rotation.load();
        for (int i = 0; i < 32; ++i)
        {
            if (i >= n) { pattern[static_cast<size_t>(i)].store(false); continue; }
            const int idx = ((i - r) % n + n) % n;
            pattern[static_cast<size_t>(i)].store((k > 0) && (((idx * k) % n) < k));
        }
    }

    double sr = 48000.0;
    double samplesElapsed = 0.0;
    std::atomic<float> bpm { 120.0f };
    std::atomic<int> steps { 16 };
    std::atomic<int> pulses { 5 };
    std::atomic<int> rotation { 0 };
    std::atomic<int> currentStep { 0 };
    std::atomic<bool> running { true };
    std::atomic<bool> triggerFired { false };
    std::array<std::atomic<bool>, 32> pattern {};
};

/**
 * Probability & Round-Robin Trigger Router ("util-trig-router")
 * Smista un ingresso trigger:in su 4 uscite (trigger:1..4) in modo Round-Robin, Random o Probabilita.
 */
class TriggerRouterNode : public mimo::audio::NodeAudioProcessor
{
public:
    TriggerRouterNode()
    {
        for (auto& o : outFired) o.store(false);
    }

    void reset(double /*sampleRate*/) noexcept override
    {
        rrIndex.store(0);
        lastOut.store(0);
        for (auto& o : outFired) o.store(false);
    }

    void trigger(int /*subVoice*/, float velocity) noexcept override
    {
        rng = rng * 1664525u + 1013904223u;
        const float rProb = static_cast<float>(rng & 0xFFFFu) / 65535.0f;
        const int m = mode.load(); // 0=RoundRobin, 1=Random, 2=Divider, 3=Bernoulli A/B
        int chosen = 0;
        if (m == 3)
        {
            // Mutable Branches style: bias 0..1 splits between OUT 1 (A) and OUT 2 (B)
            chosen = (rProb <= probability.load()) ? 0 : 1;
        }
        else
        {
            if (rProb > probability.load())
                return;
            if (m == 0)
            {
                chosen = rrIndex.load() % 4;
                rrIndex.store((chosen + 1) % 4);
            }
            else if (m == 1)
            {
                rng = rng * 1664525u + 1013904223u;
                chosen = static_cast<int>((rng >> 16) % 4u);
            }
            else
            {
                const int cnt = rrIndex.fetch_add(1) + 1;
                if (cnt % 8 == 0) chosen = 3;
                else if (cnt % 4 == 0) chosen = 2;
                else if (cnt % 2 == 0) chosen = 1;
                else chosen = 0;
            }
        }
        lastOut.store(chosen);
        lastVel.store(velocity);
        outFired[static_cast<size_t>(chosen)].store(true);
    }

    bool pullOutTrigger(int idx, float& outVel) noexcept
    {
        if (idx >= 0 && idx < 4 && outFired[static_cast<size_t>(idx)].exchange(false))
        {
            outVel = lastVel.load();
            return true;
        }
        return false;
    }

    int getLastOutput() const noexcept { return lastOut.load(); }
    int getMode() const noexcept { return mode.load(); }
    void setMode(int m) noexcept { mode.store(juce::jlimit(0, 3, m)); }
    float getProbability() const noexcept { return probability.load(); }

    void setParameter(const juce::String& key, float norm) override
    {
        const float v = juce::jlimit(0.0f, 1.0f, norm);
        if (key == "prob") probability.store(v);
        else if (key == "mode") setMode(juce::roundToInt(v * 3.0f));
    }

    void processBlock(float* /*l*/, float* /*r*/, int /*n*/) noexcept override {}

private:
    uint32_t rng = 246813579u;
    std::atomic<int> mode { 0 };
    std::atomic<float> probability { 1.0f };
    std::atomic<int> rrIndex { 0 };
    std::atomic<int> lastOut { 0 };
    std::atomic<float> lastVel { 0.9f };
    std::array<std::atomic<bool>, 4> outFired;
};

// ============================================================================
// TASTO TRIGGER MANUALE (util-trig-button)
// Pulsante tattile che al click del mouse invia un Trigger (trigger:out) e Gate (mod:gate).
// ============================================================================
class TriggerButtonNode : public mimo::audio::NodeAudioProcessor
{
public:
    void reset(double /*sampleRate*/) noexcept override
    {
        trigPending.store(false);
        held.store(false);
    }

    void fireManualTrigger(float velocity = 1.0f) noexcept
    {
        trigVel.store(juce::jlimit(0.05f, 1.0f, velocity), std::memory_order_relaxed);
        trigPending.store(true, std::memory_order_release);
    }

    void setHeld(bool isHeld) noexcept { held.store(isHeld, std::memory_order_release); }
    bool isHeld() const noexcept { return held.load(std::memory_order_acquire); }

    bool pullTrigger(float& outVel) noexcept
    {
        if (!trigPending.exchange(false, std::memory_order_acq_rel))
            return false;
        outVel = trigVel.load(std::memory_order_relaxed);
        return true;
    }

    float getModulationValue(const juce::String& /*pinId*/) const noexcept override
    {
        return held.load(std::memory_order_acquire) ? 1.0f : 0.0f;
    }

    void setParameter(const juce::String& paramKey, float normalizedValue) override
    {
        if (paramKey == "vel")
            trigVel.store(juce::jlimit(0.05f, 1.0f, normalizedValue), std::memory_order_relaxed);
    }

    void processBlock(float* /*left*/, float* /*right*/, int /*numSamples*/) noexcept override {}

private:
    std::atomic<bool> trigPending { false };
    std::atomic<bool> held { false };
    std::atomic<float> trigVel { 1.0f };
};

} // namespace mimo::dsp
