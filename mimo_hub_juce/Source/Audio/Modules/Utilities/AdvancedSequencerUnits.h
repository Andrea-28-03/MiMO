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
    void syncToTransportBeat(double beatPos, float newBpm) noexcept override
    {
        bpm.store(juce::jlimit(30.0f, 300.0f, newBpm));
        const double barNorm = std::fmod(std::max(0.0, beatPos) * 0.25, 1.0);
        phase = barNorm;
        scanAngleNorm.store(static_cast<float>(barNorm));
        for (int r = 0; r < kMaxRings; ++r)
        {
            const int n = std::max(1, ringSteps[static_cast<size_t>(r)].load());
            lastStepIdx[r] = static_cast<int>(std::floor(barNorm * static_cast<double>(n))) % n;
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
    void setTrackSteps(int t, int n) noexcept { if (t >= 0 && t < 4) trackSteps[t].store(juce::jlimit(1, 64, n)); }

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
        const int n = juce::jlimit(1, 64, trackSteps[t].load());
        if (n <= 1) return;
        bool gTmp[64] {};
        float vTmp[64] {};
        float pTmp[64] {};
        int rTmp[64] {};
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
        const int n = juce::jlimit(1, 64, steps);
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
    void syncToTransportBeat(double beatPos, float newBpm) noexcept override
    {
        const float clampedBpm = juce::jlimit(30.0f, 300.0f, newBpm);
        bpm.store(clampedBpm);
        const double stepFloat = std::max(0.0, beatPos) * 4.0;
        const long long totalSteps = static_cast<long long>(std::floor(stepFloat + 1e-9));
        const int sc = std::max(1, stepCount.load());
        currentStep.store(static_cast<int>(totalSteps % sc));
        const double baseStep = sr * (60.0 / static_cast<double>(clampedBpm)) * 0.25;
        samplesElapsed = (stepFloat - std::floor(stepFloat)) * baseStep;
        for (int t = 0; t < 4; ++t)
        {
            const int ts = std::max(1, trackSteps[t].load());
            trackCurrentStep[t].store(static_cast<int>(totalSteps % ts));
            trackTriggers[t].store(false);
            ratchetRemaining[t] = 0;
            ratchetAccSamples[t] = 0.0;
        }
    }

    void setSteps(int newSteps) override
    {
        const int s = juce::jlimit(1, 64, newSteps);
        stepCount.store(s);
        for (int t = 0; t < 4; ++t)
            trackSteps[t].store(s);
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
            setSteps(normalizedValue > 1.0f ? juce::jlimit(1, 64, juce::roundToInt(normalizedValue)) : (1 + juce::roundToInt(v * 63.0f)));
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
// Note Canvas / Piano Roll Polifonico Multi-Ottava (util-piano-roll) - V4.8.1
// Griglia melodica polifonica 3 ottave x 64 step con Scale Lock, durata & vel.
// ============================================================================
class PianoRollNode : public mimo::audio::NodeAudioProcessor
{
public:
    static constexpr int kNumPitches = 36; // 3 ottave complete (C2..B4 base + octaveOffset)
    static constexpr int kMaxSteps = 64;
    static constexpr int kMaxPolyOut = 12;

    PianoRollNode()
    {
        for (int s = 0; s < kMaxSteps; ++s)
            stepVel[s].store(0.88f);
        for (int p = 0; p < kNumPitches; ++p)
        {
            activeSustain[p] = 0;
            for (int s = 0; s < kMaxSteps; ++s)
            {
                notes[p][s].store(false);
                noteLength[p][s].store(1);
                noteVel[p][s].store(0.88f);
                noteMicro[p][s].store(0.0f);
            }
        }

        // Pattern melodico pentatonico di default sull'ottava centrale (pitch 12..23)
        for (int base = 0; base < kMaxSteps; base += 16)
        {
            notes[12 + 0][base + 0].store(true);  // C
            notes[12 + 4][base + 2].store(true);  // E
            notes[12 + 7][base + 4].store(true);  // G
            notes[12 + 9][base + 6].store(true);  // A
            notes[12 + 7][base + 8].store(true);  // G
            notes[12 + 4][base + 10].store(true); // E
            notes[12 + 2][base + 12].store(true); // D
            notes[12 + 0][base + 14].store(true); // C
        }
    }

    void reset(double sampleRate) noexcept override
    {
        sr = std::max(8000.0, sampleRate);
        samplesElapsed = 0.0;
        currentStep.store(0);
        currentMidiNote.store(60);
        triggerFired.store(false);
        polyTriggerReady.store(false);
        polyOutCount.store(0);
        for (int p = 0; p < kNumPitches; ++p)
            activeSustain[p] = 0;
    }

    void trigger(int subVoice, float /*velocity*/) noexcept override
    {
        samplesElapsed = 0.0;
        advanceRollStep((subVoice == 99 || isTriggerResetMode()) ? 0 : -1);
    }

    int snapPitchToScale(int pitch36) const noexcept
    {
        static constexpr int kScaleIntervals[8][7] = {
            { 0, 2, 4, 5, 7, 9, 11 }, // Major
            { 0, 2, 3, 5, 7, 8, 10 }, // Minor
            { 0, 2, 4, 5, 7, 9, 10 }, // Mixolydian
            { 0, 2, 4, 5, 7, 9, 11 }, // Lydian-ish
            { 0, 2, 3, 5, 7, 9, 10 }, // Dorian
            { 0, 2, 5, 7, 9, 10, 0 }, // Pentatonic
            { 0, 3, 6, 9, 0, 3, 6 },  // Dim
            { 0, 4, 8, 0, 4, 8, 0 }   // Aug
        };
        const int root = chordRoot.load(std::memory_order_acquire) % 12;
        const int type = juce::jlimit(0, 7, chordType.load(std::memory_order_acquire));
        const int pc = ((pitch36 % 12) + 12) % 12;
        int bestDist = 99;
        int bestPc = pc;
        for (int deg : kScaleIntervals[type])
        {
            const int targetPc = (root + deg) % 12;
            const int d = std::min(std::abs(pc - targetPc), 12 - std::abs(pc - targetPc));
            if (d < bestDist)
            {
                bestDist = d;
                bestPc = targetPc;
            }
        }
        const int octave = pitch36 / 12;
        return juce::jlimit(0, kNumPitches - 1, octave * 12 + bestPc);
    }

    void advanceRollStep(int forcedStep = -1) noexcept
    {
        const int sc = std::max(1, stepCount.load());
        const int next = (forcedStep >= 0) ? (forcedStep % sc) : ((currentStep.load() + 1) % sc);
        currentStep.store(next);

        bool anySustain = false;
        for (int p = 0; p < kNumPitches; ++p)
        {
            if (activeSustain[p] > 0)
            {
                --activeSustain[p];
                if (activeSustain[p] > 0)
                    anySustain = true;
            }
        }

        const int rootShift = chordRoot.load(std::memory_order_acquire) % 12;
        const int baseOct = octaveOffset.load(std::memory_order_acquire);
        const bool lock = scaleLock.load(std::memory_order_acquire);
        const float hum = humanize.load(std::memory_order_acquire);

        int count = 0;
        int leadMidi = 60;
        float leadVel = 0.88f;
        float leadCv = 0.25f;

        for (int p = 0; p < kNumPitches; ++p)
        {
            if (notes[p][next].load(std::memory_order_relaxed))
            {
                const int effPitch = lock ? snapPitchToScale(p) : p;
                const int len = juce::jlimit(1, 16, noteLength[p][next].load(std::memory_order_relaxed));
                float vel = noteVel[p][next].load(std::memory_order_relaxed);
                if (hum > 0.01f)
                {
                    rng = rng * 1664525u + 1013904223u;
                    const float jitter = (static_cast<float>(rng & 0xFFFFu) / 65535.0f - 0.5f) * 0.30f * hum;
                    vel = juce::jlimit(0.15f, 1.0f, vel + jitter);
                }

                const int midiN = juce::jlimit(0, 127, 24 + baseOct * 12 + effPitch + rootShift);
                const float cv = static_cast<float>(midiN - 36) / 48.0f;

                if (count < kMaxPolyOut)
                {
                    polyOutNotes[count].store(midiN, std::memory_order_relaxed);
                    polyOutVels[count].store(vel, std::memory_order_relaxed);
                    ++count;
                }
                leadMidi = midiN;
                leadVel = vel;
                leadCv = juce::jlimit(0.0f, 1.0f, cv);
                activeSustain[effPitch] = std::max(activeSustain[effPitch], len);
                anySustain = true;
            }
        }

        if (count > 0)
        {
            currentPitchCv.store(leadCv);
            currentMidiNote.store(leadMidi, std::memory_order_release);
            currentVel.store(leadVel, std::memory_order_release);
            polyOutCount.store(count, std::memory_order_release);
            polyTriggerReady.store(true, std::memory_order_release);
            triggerFired.store(true, std::memory_order_release);
            gateActive.store(true, std::memory_order_release);
        }
        else
        {
            gateActive.store(anySustain, std::memory_order_release);
        }
    }

    void auditionNote(int noteIdx) noexcept
    {
        auditionPolyPitch(juce::jlimit(0, kNumPitches - 1, scrollPitch.load() + noteIdx));
    }

    void auditionPolyPitch(int pitch36) noexcept
    {
        if (pitch36 < 0 || pitch36 >= kNumPitches) return;
        const int effPitch = scaleLock.load() ? snapPitchToScale(pitch36) : pitch36;
        const int rootShift = chordRoot.load(std::memory_order_acquire) % 12;
        const int midiN = juce::jlimit(0, 127, 24 + octaveOffset.load() * 12 + effPitch + rootShift);
        const float cv = static_cast<float>(midiN - 36) / 48.0f;
        currentPitchCv.store(juce::jlimit(0.0f, 1.0f, cv));
        currentMidiNote.store(midiN, std::memory_order_release);
        currentVel.store(0.90f, std::memory_order_release);
        polyOutNotes[0].store(midiN, std::memory_order_relaxed);
        polyOutVels[0].store(0.90f, std::memory_order_relaxed);
        polyOutCount.store(1, std::memory_order_release);
        polyTriggerReady.store(true, std::memory_order_release);
        gateActive.store(true);
        triggerFired.store(true);
    }

    void recordLiveNote(int midiNote, float velocity, int durationSteps = 1) noexcept
    {
        const int step = juce::jlimit(0, std::max(1, stepCount.load()) - 1, currentStep.load());
        const int rootShift = chordRoot.load(std::memory_order_acquire) % 12;
        int pitch36 = midiNote - (24 + octaveOffset.load() * 12 + rootShift);
        while (pitch36 < 0) pitch36 += 12;
        while (pitch36 >= kNumPitches) pitch36 -= 12;
        if (scaleLock.load())
            pitch36 = snapPitchToScale(pitch36);
        notes[pitch36][step].store(true, std::memory_order_relaxed);
        noteLength[pitch36][step].store(juce::jlimit(1, 16, durationSteps), std::memory_order_relaxed);
        noteVel[pitch36][step].store(juce::jlimit(0.15f, 1.0f, velocity), std::memory_order_relaxed);
        stepVel[step].store(juce::jlimit(0.15f, 1.0f, velocity), std::memory_order_relaxed);
    }

    bool pullPolyTrigger(int* outNotes, float* outVels, int& outCount, int maxOut) noexcept
    {
        if (!polyTriggerReady.exchange(false, std::memory_order_acq_rel))
            return false;
        const int cnt = juce::jlimit(0, std::min(maxOut, kMaxPolyOut), polyOutCount.load(std::memory_order_acquire));
        for (int i = 0; i < cnt; ++i)
        {
            outNotes[i] = polyOutNotes[i].load(std::memory_order_relaxed);
            outVels[i] = polyOutVels[i].load(std::memory_order_relaxed);
        }
        outCount = cnt;
        triggerFired.store(false, std::memory_order_relaxed);
        return cnt > 0;
    }

    int getCurrentMidiNote() const noexcept { return currentMidiNote.load(std::memory_order_acquire); }
    float getCurrentVel() const noexcept { return currentVel.load(std::memory_order_acquire); }
    bool pullTrigger() noexcept { return triggerFired.exchange(false); }
    int getCurrentStep() const noexcept { return currentStep.load(); }
    float getCurrentPitchCv() const noexcept { return currentPitchCv.load(); }
    bool isGateActive() const noexcept { return gateActive.load(); }

    // Legacy 12-note window accessors (mapped via scrollPitch)
    bool isNoteActive(int noteIdx, int step) const noexcept
    {
        return isPolyNoteActive(scrollPitch.load() + noteIdx, step);
    }
    void toggleNote(int noteIdx, int step) noexcept
    {
        const int p = scrollPitch.load() + noteIdx;
        setPolyNoteActive(p, step, !isPolyNoteActive(p, step));
    }
    void setNoteActive(int noteIdx, int step, bool active) noexcept
    {
        setPolyNoteActive(scrollPitch.load() + noteIdx, step, active);
    }
    int getNoteLength(int noteIdx, int step) const noexcept
    {
        return getPolyNoteLength(scrollPitch.load() + noteIdx, step);
    }
    void setNoteLength(int noteIdx, int step, int len) noexcept
    {
        setPolyNoteLength(scrollPitch.load() + noteIdx, step, len);
    }

    // Full 36-pitch polyphonic accessors
    bool isPolyNoteActive(int pitch36, int step) const noexcept
    {
        if (pitch36 >= 0 && pitch36 < kNumPitches && step >= 0 && step < kMaxSteps)
            return notes[pitch36][step].load(std::memory_order_relaxed);
        return false;
    }
    void setPolyNoteActive(int pitch36, int step, bool active) noexcept
    {
        if (pitch36 >= 0 && pitch36 < kNumPitches && step >= 0 && step < kMaxSteps)
            notes[pitch36][step].store(active, std::memory_order_relaxed);
    }
    int getPolyNoteLength(int pitch36, int step) const noexcept
    {
        if (pitch36 >= 0 && pitch36 < kNumPitches && step >= 0 && step < kMaxSteps)
            return noteLength[pitch36][step].load(std::memory_order_relaxed);
        return 1;
    }
    void setPolyNoteLength(int pitch36, int step, int len) noexcept
    {
        if (pitch36 >= 0 && pitch36 < kNumPitches && step >= 0 && step < kMaxSteps)
            noteLength[pitch36][step].store(juce::jlimit(1, 16, len), std::memory_order_relaxed);
    }
    float getPolyNoteVelocity(int pitch36, int step) const noexcept
    {
        if (pitch36 >= 0 && pitch36 < kNumPitches && step >= 0 && step < kMaxSteps)
            return noteVel[pitch36][step].load(std::memory_order_relaxed);
        return 0.88f;
    }
    void setPolyNoteVelocity(int pitch36, int step, float vel) noexcept
    {
        if (pitch36 >= 0 && pitch36 < kNumPitches && step >= 0 && step < kMaxSteps)
            noteVel[pitch36][step].store(juce::jlimit(0.15f, 1.0f, vel), std::memory_order_relaxed);
    }
    float getPolyNoteMicro(int pitch36, int step) const noexcept
    {
        if (pitch36 >= 0 && pitch36 < kNumPitches && step >= 0 && step < kMaxSteps)
            return noteMicro[pitch36][step].load(std::memory_order_relaxed);
        return 0.0f;
    }
    void setPolyNoteMicro(int pitch36, int step, float micro) noexcept
    {
        if (pitch36 >= 0 && pitch36 < kNumPitches && step >= 0 && step < kMaxSteps)
            noteMicro[pitch36][step].store(juce::jlimit(-0.4f, 0.4f, micro), std::memory_order_relaxed);
    }

    float getStepVelocity(int step) const noexcept
    {
        return (step >= 0 && step < kMaxSteps) ? stepVel[step].load() : 0.88f;
    }
    void setStepVelocity(int step, float vel) noexcept
    {
        const float v = juce::jlimit(0.15f, 1.0f, vel);
        if (step >= 0 && step < kMaxSteps)
        {
            stepVel[step].store(v);
            for (int p = 0; p < kNumPitches; ++p)
                if (notes[p][step].load(std::memory_order_relaxed))
                    noteVel[p][step].store(v, std::memory_order_relaxed);
        }
    }

    void clearAllNotes() noexcept
    {
        for (int p = 0; p < kNumPitches; ++p)
            for (int s = 0; s < kMaxSteps; ++s)
            {
                notes[p][s].store(false);
                noteLength[p][s].store(1);
                noteVel[p][s].store(0.88f);
                noteMicro[p][s].store(0.0f);
            }
    }

    int getOctaveOffset() const noexcept { return octaveOffset.load(); }
    void setOctaveOffset(int oct) noexcept { octaveOffset.store(juce::jlimit(0, 3, oct)); }
    int getScrollPitch() const noexcept { return scrollPitch.load(); }
    void setScrollPitch(int sp) noexcept { scrollPitch.store(juce::jlimit(0, kNumPitches - 12, sp)); }
    bool isScaleLock() const noexcept { return scaleLock.load(); }
    void setScaleLock(bool l) noexcept { scaleLock.store(l); }
    float getHumanize() const noexcept { return humanize.load(); }
    void setHumanize(float h) noexcept { humanize.store(juce::jlimit(0.0f, 1.0f, h)); }
    float getElasticQuantize() const noexcept { return elasticQuantize.load(); }
    void setElasticQuantize(float q) noexcept { elasticQuantize.store(juce::jlimit(0.0f, 1.0f, q)); }
    bool isRecArmed() const noexcept { return recArmed.load(); }
    void setRecArmed(bool armed) noexcept { recArmed.store(armed); }
    void setStepCount(int sc) noexcept { stepCount.store(juce::jlimit(1, kMaxSteps, sc)); }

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
        polyTriggerReady.store(false);
        for (int p = 0; p < kNumPitches; ++p)
            activeSustain[p] = 0;
    }
    void syncToTransportBeat(double beatPos, float newBpm) noexcept override
    {
        const float clampedBpm = juce::jlimit(30.0f, 300.0f, newBpm);
        bpm.store(clampedBpm);
        const int sc = std::max(1, stepCount.load());
        const double stepFloat = std::max(0.0, beatPos) * 4.0;
        const long long totalSteps = static_cast<long long>(std::floor(stepFloat + 1e-9));
        currentStep.store(static_cast<int>(totalSteps % sc));
        const double stepSamples = sr * (60.0 / static_cast<double>(clampedBpm)) * 0.25;
        samplesElapsed = (stepFloat - std::floor(stepFloat)) * stepSamples;
        triggerFired.store(false);
        polyTriggerReady.store(false);
    }

    void setSteps(int newSteps) override { stepCount.store(juce::jlimit(1, kMaxSteps, newSteps)); }
    int getSteps() const noexcept override { return stepCount.load(); }

    void setParameter(const juce::String& paramKey, float normalizedValue) override
    {
        const float v = juce::jlimit(0.0f, 1.0f, normalizedValue);
        if (paramKey == "bpm" || paramKey == "rate")
            bpm.store(40.0f + v * 200.0f);
        else if (paramKey == "steps")
            stepCount.store(1 + juce::roundToInt(v * 63.0f));
        else if (paramKey == "octave")
            octaveOffset.store(juce::roundToInt(v * 3.0f));
        else if (paramKey == "humanize")
            humanize.store(v);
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
        else
        {
            bool anyLongSustain = false;
            for (int p = 0; p < kNumPitches; ++p)
                if (activeSustain[p] > 1) { anyLongSustain = true; break; }
            if (!anyLongSustain && samplesElapsed >= stepSamples * 0.72)
                gateActive.store(false);
        }
    }

private:
    double sr = 48000.0;
    double samplesElapsed = 0.0;
    uint32_t rng = 0x51A9011u;
    int activeSustain[kNumPitches] {};
    std::atomic<float> bpm { 120.0f };
    std::atomic<int> octaveOffset { 1 };
    std::atomic<int> scrollPitch { 12 };
    std::atomic<bool> scaleLock { false };
    std::atomic<float> humanize { 0.0f };
    std::atomic<float> elasticQuantize { 1.0f };
    std::atomic<bool> recArmed { false };
    std::atomic<int> currentStep { 0 };
    std::atomic<int> stepCount { 16 };
    std::atomic<float> currentPitchCv { 0.25f };
    std::atomic<float> currentVel { 0.88f };
    std::atomic<int> currentMidiNote { 60 };
    std::atomic<bool> gateActive { false };
    std::atomic<bool> triggerFired { false };
    std::atomic<bool> polyTriggerReady { false };
    std::atomic<int> polyOutCount { 0 };
    std::array<std::atomic<int>, kMaxPolyOut> polyOutNotes {};
    std::array<std::atomic<float>, kMaxPolyOut> polyOutVels {};
    std::atomic<bool> running { true };
    std::array<std::atomic<float>, kMaxSteps> stepVel;
    std::array<std::array<std::atomic<bool>, kMaxSteps>, kNumPitches> notes;
    std::array<std::array<std::atomic<int>, kMaxSteps>, kNumPitches> noteLength;
    std::array<std::array<std::atomic<float>, kMaxSteps>, kNumPitches> noteVel;
    std::array<std::array<std::atomic<float>, kMaxSteps>, kNumPitches> noteMicro;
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
