#pragma once

#include "../../DSPUtils.h"
#include "../../NodeAudioProcessor.h"
#include "MusicStylePresets.h"
#include <atomic>
#include <cmath>
#include <array>

namespace mimo::dsp
{

// ============================================================================
// Sequencer Circolare Poliritmico (util-circle-sequencer) - Fase 12.3.1
// Fino a 8 anelli concentrici con scansione radiale continua e trigger out indipendenti.
// Supporta aggiunta/rimozione dinamica di anelli e punti fino a 32 step per anello.
// Zero allocazioni nel thread audio.
// ============================================================================
class CircleSequencerNode : public mimo::audio::NodeAudioProcessor
{
public:
    static constexpr int kMaxRings = 8;
    static constexpr int kMaxRingSteps = 32;

    CircleSequencerNode()
    {
        static constexpr int kDefaultSteps[kMaxRings] = { 4, 3, 5, 7, 6, 8, 9, 11 };
        for (int r = 0; r < kMaxRings; ++r)
        {
            ringSteps[static_cast<size_t>(r)].store(kDefaultSteps[r]);
            ringTriggers[static_cast<size_t>(r)].store(false);
            ringMute[static_cast<size_t>(r)].store(false);
            for (int s = 0; s < kMaxRingSteps; ++s)
                stepActive[static_cast<size_t>(r)][static_cast<size_t>(s)].store(s == 0);
        }
        // Attiva qualche step ritmico per default
        stepActive[0][2].store(true);
        stepActive[1][1].store(true);
        stepActive[2][2].store(true);
        stepActive[3][4].store(true);
        applyEuclideanToRing(4, 3, 6, 0);
        applyEuclideanToRing(5, 5, 8, 0);
        applyEuclideanToRing(6, 4, 9, 0);
        applyEuclideanToRing(7, 5, 11, 0);
    }

    void reset(double sampleRate) noexcept override
    {
        sr = std::max(8000.0, sampleRate);
        phase = 0.0;
        for (int r = 0; r < kMaxRings; ++r)
        {
            lastStepIdx[r] = -1;
            ringTriggers[static_cast<size_t>(r)].store(false);
        }
    }

    int getActiveRings() const noexcept { return activeRings.load(); }
    void setActiveRings(int count) noexcept { activeRings.store(juce::jlimit(1, kMaxRings, count)); }
    void addRing() noexcept { activeRings.store(juce::jlimit(1, kMaxRings, activeRings.load() + 1)); }
    void removeRing() noexcept { activeRings.store(juce::jlimit(1, kMaxRings, activeRings.load() - 1)); }

    void trigger(int subVoice, float /*vel*/) noexcept override
    {
        const int numR = activeRings.load();
        if (subVoice == 99 || isTriggerResetMode())
        {
            phase = 0.0;
            scanAngleNorm.store(0.0f);
            for (int r = 0; r < numR; ++r)
            {
                lastStepIdx[r] = 0;
                if (!ringMute[static_cast<size_t>(r)].load() && stepActive[static_cast<size_t>(r)][0].load())
                    ringTriggers[static_cast<size_t>(r)].store(true);
            }
            return;
        }
        const int mainSteps = std::max(1, ringSteps[0].load());
        phase += 1.0 / static_cast<double>(mainSteps);
        if (phase >= 1.0)
            phase -= std::floor(phase);
        scanAngleNorm.store(static_cast<float>(phase));
        for (int r = 0; r < numR; ++r)
        {
            const int total = ringSteps[static_cast<size_t>(r)].load();
            if (total <= 0) continue;
            const int currentStep = static_cast<int>(phase * static_cast<double>(total)) % total;
            if (currentStep != lastStepIdx[r])
            {
                lastStepIdx[r] = currentStep;
                if (!ringMute[static_cast<size_t>(r)].load() && stepActive[static_cast<size_t>(r)][static_cast<size_t>(currentStep)].load())
                    ringTriggers[static_cast<size_t>(r)].store(true);
            }
        }
    }

    bool pullRingTrigger(int ringIdx) noexcept
    {
        if (ringIdx >= 0 && ringIdx < kMaxRings)
            return ringTriggers[static_cast<size_t>(ringIdx)].exchange(false);
        return false;
    }

    float getScanAngle() const noexcept { return static_cast<float>(scanAngleNorm.load()); }

    int getRingSteps(int r) const noexcept { return (r >= 0 && r < kMaxRings) ? ringSteps[static_cast<size_t>(r)].load() : 4; }
    void setRingSteps(int r, int count) noexcept { if (r >= 0 && r < kMaxRings) ringSteps[static_cast<size_t>(r)].store(juce::jlimit(1, kMaxRingSteps, count)); }

    bool isRingMuted(int r) const noexcept { return (r >= 0 && r < kMaxRings) ? ringMute[static_cast<size_t>(r)].load() : false; }
    void setRingMuted(int r, bool muted) noexcept { if (r >= 0 && r < kMaxRings) ringMute[static_cast<size_t>(r)].store(muted); }

    void rotateRing(int r, int delta) noexcept
    {
        if (r < 0 || r >= kMaxRings) return;
        const int n = juce::jlimit(1, kMaxRingSteps, ringSteps[static_cast<size_t>(r)].load());
        if (n <= 1) return;
        bool tmp[kMaxRingSteps] {};
        for (int s = 0; s < n; ++s)
            tmp[s] = stepActive[static_cast<size_t>(r)][static_cast<size_t>(s)].load();
        const int shift = ((delta % n) + n) % n;
        for (int s = 0; s < n; ++s)
            stepActive[static_cast<size_t>(r)][static_cast<size_t>((s + shift) % n)].store(tmp[s]);
    }

    void setSteps(int newSteps) override
    {
        const int s = juce::jlimit(1, kMaxRingSteps, newSteps);
        for (int r = 0; r < kMaxRings; ++r)
            ringSteps[static_cast<size_t>(r)].store(s);
    }
    int getSteps() const noexcept override { return ringSteps[0].load(); }

    void addStep(int r, int preferredStepIdx = -1) noexcept
    {
        if (r < 0 || r >= kMaxRings) return;
        const int cur = ringSteps[static_cast<size_t>(r)].load();
        if (cur < kMaxRingSteps)
        {
            const int next = cur + 1;
            ringSteps[static_cast<size_t>(r)].store(next);
            const int target = (preferredStepIdx >= 0 && preferredStepIdx < next) ? preferredStepIdx : (next - 1);
            stepActive[static_cast<size_t>(r)][static_cast<size_t>(target)].store(true);
        }
    }

    void removeStep(int r) noexcept
    {
        if (r < 0 || r >= kMaxRings) return;
        const int cur = ringSteps[static_cast<size_t>(r)].load();
        if (cur > 1)
            ringSteps[static_cast<size_t>(r)].store(cur - 1);
    }

    bool isStepActive(int r, int s) const noexcept
    {
        if (r >= 0 && r < kMaxRings && s >= 0 && s < kMaxRingSteps)
            return stepActive[static_cast<size_t>(r)][static_cast<size_t>(s)].load();
        return false;
    }

    void setStepActive(int r, int s, bool active) noexcept
    {
        if (r >= 0 && r < kMaxRings && s >= 0 && s < kMaxRingSteps)
            stepActive[static_cast<size_t>(r)][static_cast<size_t>(s)].store(active);
    }

    void toggleStep(int r, int s) noexcept
    {
        if (r >= 0 && r < kMaxRings && s >= 0 && s < kMaxRingSteps)
            stepActive[static_cast<size_t>(r)][static_cast<size_t>(s)].store(!stepActive[static_cast<size_t>(r)][static_cast<size_t>(s)].load());
    }

    void clearRing(int r) noexcept
    {
        if (r >= 0 && r < kMaxRings)
        {
            for (int s = 0; s < kMaxRingSteps; ++s)
                stepActive[static_cast<size_t>(r)][static_cast<size_t>(s)].store(false);
        }
    }

    void fillRing(int r) noexcept
    {
        if (r >= 0 && r < kMaxRings)
        {
            const int n = ringSteps[static_cast<size_t>(r)].load();
            for (int s = 0; s < n; ++s)
                stepActive[static_cast<size_t>(r)][static_cast<size_t>(s)].store(true);
        }
    }

    void applyEuclideanToRing(int r, int pulses, int steps, int rot = 0) noexcept
    {
        if (r < 0 || r >= kMaxRings) return;
        const int n = juce::jlimit(1, kMaxRingSteps, steps);
        const int k = juce::jlimit(0, n, pulses);
        ringSteps[static_cast<size_t>(r)].store(n);
        for (int s = 0; s < kMaxRingSteps; ++s)
        {
            if (s >= n) { stepActive[static_cast<size_t>(r)][static_cast<size_t>(s)].store(false); continue; }
            const int idx = ((s - rot) % n + n) % n;
            stepActive[static_cast<size_t>(r)][static_cast<size_t>(s)].store((k > 0) && (((idx * k) % n) < k));
        }
    }

    int getDirectionMode() const noexcept { return directionMode.load(); }
    void setDirectionMode(int m) noexcept { directionMode.store(juce::jlimit(0, 2, m)); }

    void setBpm(float newBpm) override { bpm.store(juce::jlimit(30.0f, 300.0f, newBpm)); }
    float getBpm() const noexcept override { return bpm.load(); }

    void setTransportPlaying(bool isPlaying) noexcept override { running.store(isPlaying); }
    void rewindTransport() noexcept override
    {
        phase = 0.0;
        scanAngleNorm.store(0.0f);
        for (int r = 0; r < kMaxRings; ++r)
        {
            lastStepIdx[r] = -1;
            ringTriggers[static_cast<size_t>(r)].store(false);
        }
    }

    void setParameter(const juce::String& paramKey, float normalizedValue) override
    {
        const float v = juce::jlimit(0.0f, 1.0f, normalizedValue);
        if (paramKey == "bpm" || paramKey == "rate")
            bpm.store(40.0f + v * 200.0f);
        else if (paramKey.startsWith("ring"))
        {
            const int r = paramKey.substring(4, 5).getIntValue() - 1;
            if (r >= 0 && r < kMaxRings)
                ringSteps[static_cast<size_t>(r)].store(1 + juce::roundToInt(v * static_cast<float>(kMaxRingSteps - 1)));
        }
    }

    void processBlock(float* /*left*/, float* /*right*/, int numSamples) noexcept override
    {
        if (!running.load() || numSamples <= 0)
            return;

        const double curBpm = static_cast<double>(juce::jlimit(30.0f, 300.0f, bpm.load()));
        const double cycleSamples = sr * (60.0 / curBpm) * 4.0;
        const double phaseInc = static_cast<double>(numSamples) / cycleSamples;

        const int dir = directionMode.load();
        if (dir == 1) // CCW
        {
            phase -= phaseInc;
            if (phase < 0.0) phase += std::ceil(-phase);
        }
        else if (dir == 2) // Pendulum
        {
            phase += phaseInc * static_cast<double>(pendulumDir);
            if (phase >= 1.0) { phase = 1.0 - (phase - 1.0); pendulumDir = -1; }
            else if (phase < 0.0) { phase = -phase; pendulumDir = 1; }
        }
        else
        {
            phase += phaseInc;
            if (phase >= 1.0)
                phase -= std::floor(phase);
        }

        scanAngleNorm.store(static_cast<float>(phase));

        const int numR = activeRings.load();
        for (int r = 0; r < numR; ++r)
        {
            const int total = ringSteps[static_cast<size_t>(r)].load();
            if (total <= 0) continue;
            const int currentStep = static_cast<int>(phase * static_cast<double>(total)) % total;
            if (currentStep != lastStepIdx[r])
            {
                lastStepIdx[r] = currentStep;
                if (!ringMute[static_cast<size_t>(r)].load() && stepActive[static_cast<size_t>(r)][static_cast<size_t>(currentStep)].load())
                    ringTriggers[static_cast<size_t>(r)].store(true);
            }
        }
    }

private:
    double sr = 48000.0;
    double phase = 0.0;
    int pendulumDir = 1;
    std::atomic<int> activeRings { 4 };
    std::atomic<int> directionMode { 0 };
    std::atomic<float> bpm { 120.0f };
    std::atomic<float> scanAngleNorm { 0.0f };
    std::atomic<bool> running { true };
    std::array<std::atomic<int>, kMaxRings> ringSteps;
    std::array<std::atomic<bool>, kMaxRings> ringMute;
    std::array<std::array<std::atomic<bool>, kMaxRingSteps>, kMaxRings> stepActive;
    std::array<std::atomic<bool>, kMaxRings> ringTriggers;
    int lastStepIdx[kMaxRings] = { -1, -1, -1, -1, -1, -1, -1, -1 };
};

// ============================================================================
// Drum Sequencer a Griglia (util-drum-grid-sequencer) - Fase 12.3.2
// 16 step x 4 tracce (Kick, Snare, Clap, Hat) con testina sincrona al clock.
// ============================================================================
class DrumGridSequencerNode : public mimo::audio::NodeAudioProcessor
{
public:
    DrumGridSequencerNode()
    {
        for (int t = 0; t < 4; ++t)
        {
            trackTriggers[t].store(false);
            trackTriggerVel[t].store(0.92f);
            trackSteps[t].store(16);
            trackCurrentStep[t].store(0);
            trackMute[t].store(false);
            trackSolo[t].store(false);
            ratchetRemaining[t] = 0;
            ratchetIntervalSamples[t] = 0.0;
            ratchetAccSamples[t] = 0.0;
            ratchetVel[t] = 0.85f;
            for (int s = 0; s < 64; ++s)
            {
                grid[t][s].store(false);
                stepVel[t][s].store(0.90f);
                stepProb[t][s].store(1.0f);
                stepRatchet[t][s].store(1);
            }
        }
        // Pattern standard di fabbrica ripetuto fino a 64 step
        for (int base = 0; base < 64; base += 16)
        {
            grid[0][base + 0].store(true); grid[0][base + 4].store(true); grid[0][base + 8].store(true); grid[0][base + 12].store(true);
            grid[1][base + 4].store(true); grid[1][base + 12].store(true);
            grid[2][base + 12].store(true);
            for (int s = 0; s < 16; s += 2)
            {
                grid[3][base + s].store(true);
                stepVel[3][base + s].store((s % 4 == 0) ? 0.90f : 0.62f);
            }
        }
    }

    void reset(double sampleRate) noexcept override
    {
        sr = std::max(8000.0, sampleRate);
        samplesElapsed = 0.0;
        currentStep.store(0);
        for (int t = 0; t < 4; ++t)
        {
            trackTriggers[t].store(false);
            trackCurrentStep[t].store(0);
            ratchetRemaining[t] = 0;
            ratchetAccSamples[t] = 0.0;
        }
    }

    void trigger(int subVoice, float /*vel*/) noexcept override
    {
        samplesElapsed = 0.0;
        advanceGridStep((subVoice == 99 || isTriggerResetMode()) ? 0 : -1);
    }

    void advanceGridStep(int forcedStep = -1, double stepDurationSamples = 0.0) noexcept
    {
        const int sc = std::max(1, stepCount.load());
        const int nextGlobal = (forcedStep >= 0) ? (forcedStep % sc) : ((currentStep.load() + 1) % sc);
        currentStep.store(nextGlobal);

        bool anySolo = false;
        for (int t = 0; t < 4; ++t)
            if (trackSolo[t].load()) { anySolo = true; break; }

        const bool fillOn = fillMode.load();
        const double curBpm = static_cast<double>(juce::jlimit(30.0f, 300.0f, bpm.load()));
        const double effectiveStep = (stepDurationSamples > 64.0) ? stepDurationSamples : (sr * (60.0 / curBpm) * 0.25);

        for (int t = 0; t < 4; ++t)
        {
            const int tsc = juce::jlimit(1, 64, trackSteps[t].load());
            const int tStep = (forcedStep >= 0) ? (forcedStep % tsc) : ((trackCurrentStep[t].load() + 1) % tsc);
            trackCurrentStep[t].store(tStep);
            ratchetRemaining[t] = 0;
            ratchetAccSamples[t] = 0.0;

            if (trackMute[t].load() || (anySolo && !trackSolo[t].load()))
                continue;

            bool activeHit = grid[t][tStep].load();
            float hitVel = stepVel[t][tStep].load();
            int ratchet = stepRatchet[t][tStep].load();

            if (fillOn)
            {
                if (t == 1 && (tStep % 2 == 0)) { activeHit = true; hitVel = 0.85f; ratchet = std::max(ratchet, 2); }
                else if (t == 3) { activeHit = true; hitVel = (tStep % 2 == 0) ? 0.92f : 0.72f; }
                else if (t == 2 && (tStep % 4 == 3)) { activeHit = true; hitVel = 0.95f; }
            }

            if (activeHit)
            {
                const float prob = stepProb[t][tStep].load();
                bool fire = (prob >= 0.99f) || fillOn;
                if (!fire && prob > 0.01f)
                {
                    rng = rng * 1664525u + 1013904223u;
                    const float r = static_cast<float>(rng & 0xFFFFu) / 65535.0f;
                    fire = (r <= prob);
                }
                if (fire)
                {
                    trackTriggerVel[t].store(hitVel);
                    trackTriggers[t].store(true);
                    if (ratchet > 1)
                    {
                        ratchetRemaining[t] = ratchet - 1;
                        ratchetIntervalSamples[t] = std::max(32.0, effectiveStep / static_cast<double>(ratchet));
                        ratchetVel[t] = std::max(0.25f, hitVel * 0.82f);
                    }
                }
            }
        }
    }

    bool pullTrackTrigger(int trackIdx) noexcept
    {
        if (trackIdx >= 0 && trackIdx < 4)
            return trackTriggers[trackIdx].exchange(false);
        return false;
    }

    bool pullTrackTriggerVel(int trackIdx, float& outVel) noexcept
    {
        if (trackIdx >= 0 && trackIdx < 4 && trackTriggers[trackIdx].exchange(false))
        {
            outVel = juce::jlimit(0.1f, 1.0f, trackTriggerVel[trackIdx].load());
            return true;
        }
        return false;
    }

    int getCurrentStep() const noexcept { return currentStep.load(); }
    int getTrackCurrentStep(int t) const noexcept { return (t >= 0 && t < 4) ? trackCurrentStep[t].load() : 0; }
    int getTrackSteps(int t) const noexcept { return (t >= 0 && t < 4) ? trackSteps[t].load() : stepCount.load(); }
    void setTrackSteps(int t, int n) noexcept { if (t >= 0 && t < 4) trackSteps[t].store(juce::jlimit(1, 32, n)); }

    bool isTrackMuted(int t) const noexcept { return (t >= 0 && t < 4) ? trackMute[t].load() : false; }
    void setTrackMuted(int t, bool m) noexcept { if (t >= 0 && t < 4) trackMute[t].store(m); }
    bool isTrackSolo(int t) const noexcept { return (t >= 0 && t < 4) ? trackSolo[t].load() : false; }
    void setTrackSolo(int t, bool s) noexcept { if (t >= 0 && t < 4) trackSolo[t].store(s); }

    bool isFillMode() const noexcept { return fillMode.load(); }
    void setFillMode(bool f) noexcept { fillMode.store(f); }

    void auditionTrack(int t) noexcept
    {
        if (t >= 0 && t < 4)
        {
            trackTriggerVel[t].store(0.92f);
            trackTriggers[t].store(true);
        }
    }

    void shiftTrack(int t, int delta) noexcept
    {
        if (t < 0 || t >= 4) return;
        const int n = juce::jlimit(1, 32, trackSteps[t].load());
        if (n <= 1) return;
        bool gTmp[32] {};
        float vTmp[32] {};
        float pTmp[32] {};
        int rTmp[32] {};
        for (int s = 0; s < n; ++s)
        {
            gTmp[s] = grid[t][s].load();
            vTmp[s] = stepVel[t][s].load();
            pTmp[s] = stepProb[t][s].load();
            rTmp[s] = stepRatchet[t][s].load();
        }
        const int sh = ((delta % n) + n) % n;
        for (int s = 0; s < n; ++s)
        {
            const int dst = (s + sh) % n;
            grid[t][dst].store(gTmp[s]);
            stepVel[t][dst].store(vTmp[s]);
            stepProb[t][dst].store(pTmp[s]);
            stepRatchet[t][dst].store(rTmp[s]);
        }
    }

    bool isStepActive(int track, int step) const noexcept
    {
        if (track >= 0 && track < 4 && step >= 0 && step < 64)
            return grid[track][step].load();
        return false;
    }

    void toggleStep(int track, int step) noexcept
    {
        if (track >= 0 && track < 4 && step >= 0 && step < 64)
            grid[track][step].store(!grid[track][step].load());
    }

    void setStepActive(int track, int step, bool on) noexcept
    {
        if (track >= 0 && track < 4 && step >= 0 && step < 64)
            grid[track][step].store(on);
    }

    float getStepVelocity(int track, int step) const noexcept
    {
        return (track >= 0 && track < 4 && step >= 0 && step < 64) ? stepVel[track][step].load() : 0.9f;
    }
    void setStepVelocity(int track, int step, float vel) noexcept
    {
        if (track >= 0 && track < 4 && step >= 0 && step < 64)
            stepVel[track][step].store(juce::jlimit(0.15f, 1.0f, vel));
    }

    float getStepProbability(int track, int step) const noexcept
    {
        return (track >= 0 && track < 4 && step >= 0 && step < 64) ? stepProb[track][step].load() : 1.0f;
    }
    void setStepProbability(int track, int step, float p) noexcept
    {
        if (track >= 0 && track < 4 && step >= 0 && step < 64)
            stepProb[track][step].store(juce::jlimit(0.0f, 1.0f, p));
    }

    int getStepRatchet(int track, int step) const noexcept
    {
        return (track >= 0 && track < 4 && step >= 0 && step < 64) ? stepRatchet[track][step].load() : 1;
    }
    void setStepRatchet(int track, int step, int ratchet) noexcept
    {
        if (track >= 0 && track < 4 && step >= 0 && step < 64)
            stepRatchet[track][step].store(juce::jlimit(1, 4, ratchet));
    }

    void applyEuclideanToTrack(int track, int pulses, int steps, int rot = 0) noexcept
    {
        if (track < 0 || track >= 4) return;
        const int n = juce::jlimit(1, 32, steps);
        const int k = juce::jlimit(0, n, pulses);
        trackSteps[track].store(n);
        for (int s = 0; s < n; ++s)
        {
            const int idx = ((s - rot) % n + n) % n;
            const bool hit = (k > 0) && (((idx * k) % n) < k);
            grid[track][s].store(hit);
            if (hit)
            {
                stepVel[track][s].store((s == 0) ? 0.98f : 0.82f);
                stepProb[track][s].store(1.0f);
                stepRatchet[track][s].store(1);
            }
        }
    }

    void setBpm(float newBpm) override { bpm.store(juce::jlimit(30.0f, 300.0f, newBpm)); }
    float getBpm() const noexcept override { return bpm.load(); }

    void setTransportPlaying(bool isPlaying) noexcept override { running.store(isPlaying); }
    void rewindTransport() noexcept override
    {
        samplesElapsed = 0.0;
        currentStep.store(0);
        for (int t = 0; t < 4; ++t)
        {
            trackTriggers[t].store(false);
            trackCurrentStep[t].store(0);
            ratchetRemaining[t] = 0;
            ratchetAccSamples[t] = 0.0;
        }
    }

    void setSteps(int newSteps) override
    {
        const int s = juce::jlimit(1, 64, newSteps);
        stepCount.store(s);
        for (int t = 0; t < 4; ++t)
            trackSteps[t].store(juce::jlimit(1, 32, s));
    }
    int getSteps() const noexcept override { return stepCount.load(); }

    int getStyleIdx() const noexcept { return styleIdx.load(); }
    float getVariation() const noexcept { return variationNorm.load(); }

    void applyStylePattern(int newStyle, float varNorm, bool updateSwingAndBpm = false) noexcept
    {
        const int sIdx = juce::jlimit(0, styles::kNumStyles - 1, newStyle);
        const float v = juce::jlimit(0.0f, 1.0f, varNorm);
        styleIdx.store(sIdx);
        variationNorm.store(v);

        const auto& def = styles::getStyleDef(sIdx);
        const int level = juce::jlimit(0, 3, static_cast<int>(v * 3.99f));
        const auto& layer = def.drumLevels[static_cast<size_t>(level)];

        if (updateSwingAndBpm)
        {
            bpm.store(def.defaultBpm);
            swing.store(def.defaultSwing);
        }

        for (int t = 0; t < 4; ++t)
            trackSteps[t].store(16);
        stepCount.store(16);

        for (int step = 0; step < 16; ++step)
        {
            const uint16_t bit = static_cast<uint16_t>(1u << step);
            grid[0][step].store((layer.kickMask & bit) != 0);
            grid[1][step].store((layer.snareMask & bit) != 0);
            grid[2][step].store((layer.clapMask & bit) != 0);
            grid[3][step].store((layer.hatMask & bit) != 0);

            stepVel[0][step].store((step % 4 == 0) ? 0.96f : 0.84f);
            stepVel[1][step].store((step == 4 || step == 12) ? 0.94f : 0.72f);
            stepVel[2][step].store(0.86f);
            stepVel[3][step].store((step % 2 == 0) ? 0.86f : 0.62f);

            stepRatchet[3][step].store(((layer.hatRollMask & bit) != 0) ? (level >= 3 ? 3 : 2) : 1);
            for (int t = 0; t < 3; ++t)
                stepRatchet[t][step].store(1);
        }
    }

    void setParameter(const juce::String& paramKey, float normalizedValue) override
    {
        const float v = juce::jlimit(0.0f, 1.0f, normalizedValue);
        if (paramKey == "bpm" || paramKey == "rate")
            bpm.store(40.0f + v * 200.0f);
        else if (paramKey == "steps")
            setSteps(1 + juce::roundToInt(v * 31.0f));
        else if (paramKey == "swing" || paramKey == "mod:swing")
            swing.store(v * 0.40f);
        else if (paramKey == "style" || paramKey == "mod:style")
        {
            const int sIdx = (normalizedValue > 1.0f)
                ? juce::jlimit(0, styles::kNumStyles - 1, juce::roundToInt(normalizedValue))
                : juce::jlimit(0, styles::kNumStyles - 1, juce::roundToInt(v * static_cast<float>(styles::kNumStyles - 1)));
            if (sIdx != styleIdx.load())
                applyStylePattern(sIdx, variationNorm.load(), false);
        }
        else if (paramKey == "var" || paramKey == "mod:var")
        {
            const int prevLvl = juce::jlimit(0, 3, static_cast<int>(variationNorm.load() * 3.99f));
            const int nextLvl = juce::jlimit(0, 3, static_cast<int>(v * 3.99f));
            variationNorm.store(v);
            if (nextLvl != prevLvl)
                applyStylePattern(styleIdx.load(), v, false);
        }
    }

    void processBlock(float* /*left*/, float* /*right*/, int numSamples) noexcept override
    {
        if (!running.load() || numSamples <= 0)
            return;

        for (int t = 0; t < 4; ++t)
        {
            if (ratchetRemaining[t] > 0 && ratchetIntervalSamples[t] > 16.0)
            {
                ratchetAccSamples[t] += static_cast<double>(numSamples);
                if (ratchetAccSamples[t] >= ratchetIntervalSamples[t])
                {
                    ratchetAccSamples[t] -= ratchetIntervalSamples[t];
                    --ratchetRemaining[t];
                    trackTriggerVel[t].store(ratchetVel[t]);
                    trackTriggers[t].store(true);
                    ratchetVel[t] = std::max(0.20f, ratchetVel[t] * 0.88f);
                }
            }
        }

        const double curBpm = static_cast<double>(juce::jlimit(30.0f, 300.0f, bpm.load()));
        const double baseStep = sr * (60.0 / curBpm) * 0.25;
        const bool isOdd = (currentStep.load() % 2) != 0;
        const double swingMul = isOdd ? (1.0 - static_cast<double>(swing.load()) * 0.5)
                                      : (1.0 + static_cast<double>(swing.load()) * 0.5);
        const double stepSamples = std::max(64.0, baseStep * swingMul);

        samplesElapsed += static_cast<double>(numSamples);
        if (samplesElapsed >= stepSamples)
        {
            samplesElapsed -= stepSamples;
            advanceGridStep(-1, stepSamples);
        }
    }

private:
    double sr = 48000.0;
    double samplesElapsed = 0.0;
    uint32_t rng = 135792468u;
    std::atomic<float> bpm { 120.0f };
    std::atomic<float> swing { 0.0f };
    std::atomic<int> styleIdx { 0 };
    std::atomic<float> variationNorm { 0.35f };
    std::atomic<int> currentStep { 0 };
    std::atomic<int> stepCount { 16 };
    std::atomic<bool> running { true };
    std::atomic<bool> fillMode { false };
    std::array<std::atomic<int>, 4> trackSteps;
    std::array<std::atomic<int>, 4> trackCurrentStep;
    std::array<std::atomic<bool>, 4> trackMute;
    std::array<std::atomic<bool>, 4> trackSolo;
    std::array<std::array<std::atomic<bool>, 64>, 4> grid;
    std::array<std::array<std::atomic<float>, 64>, 4> stepVel;
    std::array<std::array<std::atomic<float>, 64>, 4> stepProb;
    std::array<std::array<std::atomic<int>, 64>, 4> stepRatchet;
    std::array<std::atomic<bool>, 4> trackTriggers;
    std::array<std::atomic<float>, 4> trackTriggerVel;
    int ratchetRemaining[4] = { 0, 0, 0, 0 };
    double ratchetIntervalSamples[4] = { 0.0, 0.0, 0.0, 0.0 };
    double ratchetAccSamples[4] = { 0.0, 0.0, 0.0, 0.0 };
    float ratchetVel[4] = { 0.85f, 0.85f, 0.85f, 0.85f };
};

// ============================================================================
// Note Canvas / Piano Roll Libero (util-piano-roll) - Fase 12.3.3
// Griglia melodica interattiva a 16 step con uscite Pitch CV e Gate/Trigger.
// ============================================================================
class PianoRollNode : public mimo::audio::NodeAudioProcessor
{
public:
    PianoRollNode()
    {
        for (int s = 0; s < 64; ++s)
            stepVel[s].store(0.88f);
        for (int n = 0; n < 12; ++n)
            for (int s = 0; s < 64; ++s)
            {
                notes[n][s].store(false);
                noteLength[n][s].store(1);
            }

        // Pattern melodico pentatonico di default
        for (int base = 0; base < 64; base += 16)
        {
            notes[0][base + 0].store(true);  // C
            notes[4][base + 2].store(true);  // E
            notes[7][base + 4].store(true);  // G
            notes[9][base + 6].store(true);  // A
            notes[7][base + 8].store(true);  // G
            notes[4][base + 10].store(true); // E
            notes[2][base + 12].store(true); // D
            notes[0][base + 14].store(true); // C
        }
    }

    void reset(double sampleRate) noexcept override
    {
        sr = std::max(8000.0, sampleRate);
        samplesElapsed = 0.0;
        currentStep.store(0);
        currentMidiNote.store(60);
        triggerFired.store(false);
        gateSustainSteps = 0;
    }

    void trigger(int subVoice, float /*velocity*/) noexcept override
    {
        samplesElapsed = 0.0;
        advanceRollStep((subVoice == 99 || isTriggerResetMode()) ? 0 : -1);
    }

    void advanceRollStep(int forcedStep = -1) noexcept
    {
        const int sc = std::max(1, stepCount.load());
        const int next = (forcedStep >= 0) ? (forcedStep % sc) : ((currentStep.load() + 1) % sc);
        currentStep.store(next);

        bool found = false;
        for (int n = 0; n < 12; ++n)
        {
            if (notes[n][next].load())
            {
                const int rootShift = chordRoot.load(std::memory_order_acquire) % 12;
                const float cv = (static_cast<float>(n + rootShift) + static_cast<float>(octaveOffset.load() * 12)) / 48.0f;
                currentPitchCv.store(juce::jlimit(0.0f, 1.0f, cv));
                const int midiN = juce::jlimit(0, 127, 36 + octaveOffset.load() * 12 + n + rootShift);
                currentMidiNote.store(midiN, std::memory_order_release);
                currentVel.store(stepVel[next].load(), std::memory_order_release);
                gateSustainSteps = std::max(0, noteLength[n][next].load() - 1);
                triggerFired.store(true);
                gateActive.store(true);
                found = true;
                break;
            }
        }
        if (!found)
        {
            if (gateSustainSteps > 0)
            {
                --gateSustainSteps;
                gateActive.store(true);
            }
            else
            {
                gateActive.store(false);
            }
        }
    }

    void auditionNote(int noteIdx) noexcept
    {
        if (noteIdx < 0 || noteIdx >= 12) return;
        const int rootShift = chordRoot.load(std::memory_order_acquire) % 12;
        const int midiN = juce::jlimit(0, 127, 36 + octaveOffset.load() * 12 + noteIdx + rootShift);
        const float cv = (static_cast<float>(noteIdx + rootShift) + static_cast<float>(octaveOffset.load() * 12)) / 48.0f;
        currentPitchCv.store(juce::jlimit(0.0f, 1.0f, cv));
        currentMidiNote.store(midiN, std::memory_order_release);
        currentVel.store(0.90f, std::memory_order_release);
        gateActive.store(true);
        triggerFired.store(true);
    }

    int getCurrentMidiNote() const noexcept { return currentMidiNote.load(std::memory_order_acquire); }
    float getCurrentVel() const noexcept { return currentVel.load(std::memory_order_acquire); }
    bool pullTrigger() noexcept { return triggerFired.exchange(false); }
    int getCurrentStep() const noexcept { return currentStep.load(); }
    float getCurrentPitchCv() const noexcept { return currentPitchCv.load(); }
    bool isGateActive() const noexcept { return gateActive.load(); }

    bool isNoteActive(int noteIdx, int step) const noexcept
    {
        if (noteIdx >= 0 && noteIdx < 12 && step >= 0 && step < 64)
            return notes[noteIdx][step].load();
        return false;
    }

    void toggleNote(int noteIdx, int step) noexcept
    {
        if (noteIdx >= 0 && noteIdx < 12 && step >= 0 && step < 64)
            notes[noteIdx][step].store(!notes[noteIdx][step].load());
    }

    void setNoteActive(int noteIdx, int step, bool active) noexcept
    {
        if (noteIdx >= 0 && noteIdx < 12 && step >= 0 && step < 64)
            notes[noteIdx][step].store(active);
    }

    int getNoteLength(int noteIdx, int step) const noexcept
    {
        return (noteIdx >= 0 && noteIdx < 12 && step >= 0 && step < 64) ? noteLength[noteIdx][step].load() : 1;
    }
    void setNoteLength(int noteIdx, int step, int len) noexcept
    {
        if (noteIdx >= 0 && noteIdx < 12 && step >= 0 && step < 64)
            noteLength[noteIdx][step].store(juce::jlimit(1, 4, len));
    }

    float getStepVelocity(int step) const noexcept
    {
        return (step >= 0 && step < 64) ? stepVel[step].load() : 0.88f;
    }
    void setStepVelocity(int step, float vel) noexcept
    {
        if (step >= 0 && step < 64)
            stepVel[step].store(juce::jlimit(0.15f, 1.0f, vel));
    }

    void clearAllNotes() noexcept
    {
        for (int n = 0; n < 12; ++n)
            for (int s = 0; s < 64; ++s)
            {
                notes[n][s].store(false);
                noteLength[n][s].store(1);
            }
    }

    int getOctaveOffset() const noexcept { return octaveOffset.load(); }
    void setOctaveOffset(int oct) noexcept { octaveOffset.store(juce::jlimit(0, 3, oct)); }
    void setStepCount(int sc) noexcept { stepCount.store(juce::jlimit(1, 64, sc)); }

    void setBpm(float newBpm) override { bpm.store(juce::jlimit(30.0f, 300.0f, newBpm)); }
    float getBpm() const noexcept override { return bpm.load(); }

    void setTransportPlaying(bool isPlaying) noexcept override
    {
        running.store(isPlaying);
        if (!isPlaying)
            gateActive.store(false);
    }
    void rewindTransport() noexcept override
    {
        samplesElapsed = 0.0;
        currentStep.store(0);
        gateActive.store(false);
        triggerFired.store(false);
        gateSustainSteps = 0;
    }

    void setSteps(int newSteps) override { stepCount.store(juce::jlimit(1, 64, newSteps)); }
    int getSteps() const noexcept override { return stepCount.load(); }

    void setParameter(const juce::String& paramKey, float normalizedValue) override
    {
        const float v = juce::jlimit(0.0f, 1.0f, normalizedValue);
        if (paramKey == "bpm" || paramKey == "rate")
            bpm.store(40.0f + v * 200.0f);
        else if (paramKey == "steps")
            stepCount.store(1 + juce::roundToInt(v * 15.0f));
        else if (paramKey == "octave")
            octaveOffset.store(juce::roundToInt(v * 3.0f));
    }

    float getModulationValue(const juce::String& pinId) const noexcept override
    {
        if (pinId == "mod:gate" || pinId == "gate")
            return gateActive.load() ? 1.0f : 0.0f;
        return currentPitchCv.load();
    }

    void processBlock(float* /*left*/, float* /*right*/, int numSamples) noexcept override
    {
        if (!running.load() || numSamples <= 0)
            return;

        const double curBpm = static_cast<double>(juce::jlimit(30.0f, 300.0f, bpm.load()));
        const double stepSamples = sr * (60.0 / curBpm) * 0.25;

        samplesElapsed += static_cast<double>(numSamples);
        if (samplesElapsed >= stepSamples)
        {
            samplesElapsed -= stepSamples;
            advanceRollStep(-1);
        }
        else if (gateSustainSteps == 0 && samplesElapsed >= stepSamples * 0.65)
        {
            gateActive.store(false);
        }
    }

private:
    double sr = 48000.0;
    double samplesElapsed = 0.0;
    int gateSustainSteps = 0;
    std::atomic<float> bpm { 120.0f };
    std::atomic<int> octaveOffset { 1 };
    std::atomic<int> currentStep { 0 };
    std::atomic<int> stepCount { 16 };
    std::atomic<float> currentPitchCv { 0.25f };
    std::atomic<float> currentVel { 0.88f };
    std::atomic<int> currentMidiNote { 60 };
    std::atomic<bool> gateActive { false };
    std::atomic<bool> triggerFired { false };
    std::atomic<bool> running { true };
    std::array<std::atomic<float>, 64> stepVel;
    std::array<std::array<std::atomic<bool>, 64>, 12> notes;
    std::array<std::array<std::atomic<int>, 64>, 12> noteLength;
};

// ============================================================================
// Sub-Master Canzone / Bus Stereo con Panning Equal-Power (node-submaster)
// ============================================================================
class SubMasterProcessor : public mimo::audio::NodeAudioProcessor
{
public:
    SubMasterProcessor() = default;

    void reset(double /*sampleRate*/) noexcept override {}

    void setParameter(const juce::String& paramKey, float normalizedValue) override
    {
        const float v = juce::jlimit(0.0f, 1.0f, normalizedValue);
        if (paramKey == "vol" || paramKey == "volume")
            volume.store(v * 1.35f);
        else if (paramKey == "pan")
            panNorm.store(v);
    }

    void processBlock(float* left, float* right, int numSamples) noexcept override
    {
        if (numSamples <= 0)
            return;

        const float vol = volume.load();
        const float pan = juce::jlimit(0.0f, 1.0f, panNorm.load());
        // Equal-power pan law (0.0 = Left, 0.5 = Center, 1.0 = Right)
        const float angle = pan * 1.57079632679f; // pi/2
        const float gainL = vol * std::cos(angle) * 1.41421356f;
        const float gainR = vol * std::sin(angle) * 1.41421356f;

        if (left != nullptr)
            juce::FloatVectorOperations::multiply(left, gainL, numSamples);
        if (right != nullptr)
            juce::FloatVectorOperations::multiply(right, gainR, numSamples);
    }

private:
    std::atomic<float> volume { 0.85f };
    std::atomic<float> panNorm { 0.5f };
};

} // namespace mimo::dsp
