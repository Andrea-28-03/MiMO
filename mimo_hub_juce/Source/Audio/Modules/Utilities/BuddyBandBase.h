#pragma once

#include "../../NodeAudioProcessor.h"
#include "MusicStyleGrammar.h"
#include "MusicTheoryEngine.h"
#include <array>
#include <atomic>
#include <cmath>
#include <algorithm>
#include <cstdint>

namespace mimo::dsp
{

// ============================================================================
// BuddyBandCommon — Helper condivisi real-time safe (zero allocazioni, zero mutex)
// per tutti i Buddy Strumentisti (Drummer, Bassist, Piano, Guitarist, Melodist).
// ============================================================================
struct BuddyDelayedMidiQueue
{
    static constexpr int kQueueCap = 64;

    struct Slot
    {
        bool used = false;
        int delaySamples = 0;
        int midiNote = 60;
        float velocity = 0.0f;
        bool isNoteOn = true;
    };

    void clear() noexcept
    {
        for (auto& s : slots)
            s.used = false;
        readyHead = 0;
        readyTail = 0;
        sentActiveNotesLow = 0u;
        sentActiveNotesHigh = 0u;
    }

    void cancelDelayedNoteOff(int midiNote) noexcept
    {
        const int clamped = juce::jlimit(0, 127, midiNote);
        for (auto& s : slots)
        {
            if (s.used && !s.isNoteOn && s.midiNote == clamped)
                s.used = false;
        }
    }

    bool hasSentActiveNotes() const noexcept
    {
        return (sentActiveNotesLow | sentActiveNotesHigh) != 0u;
    }

    void flushAllActiveToNoteOff() noexcept
    {
        for (auto& s : slots)
            s.used = false;
        readyHead = 0;
        readyTail = 0;

        if (sentActiveNotesLow != 0u)
        {
            for (int n = 0; n < 64; ++n)
            {
                if ((sentActiveNotesLow & (uint64_t(1) << static_cast<uint32_t>(n))) != 0u)
                    pushReady(n, 0.0f, false);
            }
        }
        if (sentActiveNotesHigh != 0u)
        {
            for (int n = 64; n < 128; ++n)
            {
                if ((sentActiveNotesHigh & (uint64_t(1) << static_cast<uint32_t>(n - 64))) != 0u)
                    pushReady(n, 0.0f, false);
            }
        }
        sentActiveNotesLow = 0u;
        sentActiveNotesHigh = 0u;
    }

    void schedule(int delaySamples, int midiNote, float velocity, bool isNoteOn) noexcept
    {
        const int clamped = juce::jlimit(0, 127, midiNote);
        if (isNoteOn)
            cancelDelayedNoteOff(clamped);

        if (delaySamples <= 0)
        {
            pushReady(clamped, velocity, isNoteOn);
            return;
        }
        for (auto& s : slots)
        {
            if (!s.used)
            {
                s.used = true;
                s.delaySamples = delaySamples;
                s.midiNote = clamped;
                s.velocity = juce::jlimit(0.0f, 1.0f, velocity);
                s.isNoteOn = isNoteOn;
                return;
            }
        }
    }

    void advanceSamples(int numSamples) noexcept
    {
        for (auto& s : slots)
        {
            if (!s.used) continue;
            s.delaySamples -= numSamples;
            if (s.delaySamples <= 0)
            {
                pushReady(s.midiNote, s.velocity, s.isNoteOn);
                s.used = false;
            }
        }
    }

    bool pullReady(int& outNote, float& outVel, bool& outIsNoteOn) noexcept
    {
        if (readyHead == readyTail)
            return false;
        const auto& ev = readyRing[static_cast<size_t>(readyTail)];
        outNote = ev.midiNote;
        outVel = ev.velocity;
        outIsNoteOn = ev.isNoteOn;
        readyTail = (readyTail + 1) % kQueueCap;

        if (outNote >= 0 && outNote < 64)
        {
            const uint64_t bit = uint64_t(1) << static_cast<uint32_t>(outNote);
            if (outIsNoteOn) sentActiveNotesLow |= bit;
            else             sentActiveNotesLow &= ~bit;
        }
        else if (outNote >= 64 && outNote < 128)
        {
            const uint64_t bit = uint64_t(1) << static_cast<uint32_t>(outNote - 64);
            if (outIsNoteOn) sentActiveNotesHigh |= bit;
            else             sentActiveNotesHigh &= ~bit;
        }
        return true;
    }

private:
    void pushReady(int midiNote, float velocity, bool isNoteOn) noexcept
    {
        const int nextHead = (readyHead + 1) % kQueueCap;
        if (nextHead == readyTail)
            return;
        readyRing[static_cast<size_t>(readyHead)] = { true, 0, juce::jlimit(0, 127, midiNote), juce::jlimit(0.0f, 1.0f, velocity), isNoteOn };
        readyHead = nextHead;
    }

    std::array<Slot, kQueueCap> slots {};
    std::array<Slot, kQueueCap> readyRing {};
    int readyHead = 0;
    int readyTail = 0;
    uint64_t sentActiveNotesLow = 0u;
    uint64_t sentActiveNotesHigh = 0u;
};

struct BuddyStepClock
{
    double sr = 48000.0;
    double stepFloatAcc = 0.0;
    int currentStep = 0;
    int pendingSwungStep = -1;
    int swingDelayRemaining = 0;

    void reset(double sampleRate) noexcept
    {
        sr = std::max(8000.0, sampleRate);
        stepFloatAcc = 0.0;
        currentStep = 0;
        pendingSwungStep = -1;
        swingDelayRemaining = 0;
    }

    void syncToBeat(double beatPos) noexcept
    {
        const double totalSixteenths = std::max(0.0, beatPos) * 4.0;
        currentStep = static_cast<int>(static_cast<long long>(std::floor(totalSixteenths + 1.0e-7)) % 16);
        stepFloatAcc = totalSixteenths - std::floor(totalSixteenths);
        pendingSwungStep = -1;
        swingDelayRemaining = 0;
    }

    // Restituisce lo step triggered [0..15] oppure -1 se nessun nuovo step in questo blocco
    int advanceBlock(int numSamples, float bpm, float swingNorm, int totalSteps = 16) noexcept
    {
        const int nSteps = std::clamp(totalSteps, 1, 16);
        if (pendingSwungStep >= 0)
        {
            swingDelayRemaining -= numSamples;
            if (swingDelayRemaining <= 0)
            {
                const int fired = pendingSwungStep % nSteps;
                pendingSwungStep = -1;
                swingDelayRemaining = 0;
                return fired;
            }
        }

        const double sixteenthsPerSample = (static_cast<double>(std::clamp(bpm, 30.0f, 300.0f)) / 60.0) * 4.0 / sr;
        const double oldAcc = stepFloatAcc;
        stepFloatAcc += sixteenthsPerSample * static_cast<double>(numSamples);

        if (stepFloatAcc >= 1.0 && oldAcc < 1.0)
        {
            stepFloatAcc = std::fmod(stepFloatAcc, 1.0);
            currentStep = (currentStep + 1) % nSteps;

            if ((currentStep & 1) == 1 && swingNorm > 0.01f)
            {
                const double stepSamples = 1.0 / std::max(1.0e-9, sixteenthsPerSample);
                const int delaySamp = static_cast<int>(stepSamples * static_cast<double>(std::clamp(swingNorm, 0.0f, 0.45f)));
                if (delaySamp > numSamples)
                {
                    pendingSwungStep = currentStep;
                    swingDelayRemaining = delaySamp - numSamples;
                    return -1;
                }
            }
            return currentStep;
        }
        return -1;
    }
};

inline float buddyHash01(uint32_t seed, int a, int b) noexcept
{
    uint32_t h = seed ^ (static_cast<uint32_t>(a + 17) * 0x9E3779B9u) ^ (static_cast<uint32_t>(b + 53) * 0x85EBCA6Bu);
    h ^= h >> 16;
    h *= 0x7FEB352Du;
    h ^= h >> 15;
    return static_cast<float>(h & 0x00FFFFFFu) / static_cast<float>(0x01000000u);
}

// Classe base comune per i 5 Buddy Band Strumentisti
class BuddyBandPlayerBase : public mimo::audio::NodeAudioProcessor
{
public:
    bool isStyleFollower() const noexcept override { return followStyle.load(std::memory_order_acquire); }

    void setFollowStyle(bool en) noexcept
    {
        followStyle.store(en, std::memory_order_release);
        markConfigChanged(1);
    }
    bool getFollowStyle() const noexcept { return followStyle.load(std::memory_order_acquire); }

    void setPatternLocked(bool locked) noexcept { patternLocked.store(locked, std::memory_order_release); }
    bool isPatternLocked() const noexcept { return patternLocked.load(std::memory_order_acquire); }

    void setLocalStyleIdx(int idx) noexcept
    {
        const int maxS = std::max(0, styles::getStyleCount() - 1);
        const int clamped = juce::jlimit(0, maxS, idx);
        localStyleIdx.store(clamped, std::memory_order_release);
        if (!followStyle.load(std::memory_order_acquire))
            applyLocalStyleDefaults(clamped);
        markConfigChanged(2);
    }

    int getEffectiveStyleIdx() const noexcept
    {
        return followStyle.load(std::memory_order_acquire)
            ? ctxStyleIdx.load(std::memory_order_acquire)
            : localStyleIdx.load(std::memory_order_acquire);
    }

    void setBpm(float newBpm) override { localBpm.store(juce::jlimit(30.0f, 300.0f, newBpm), std::memory_order_release); }
    float getBpm() const noexcept override
    {
        return followStyle.load(std::memory_order_acquire)
            ? ctxBpm.load(std::memory_order_acquire)
            : localBpm.load(std::memory_order_acquire);
    }

    void setTransportPlaying(bool isPlaying) noexcept override
    {
        const bool wasRunning = transportRunning.exchange(isPlaying, std::memory_order_acq_rel);
        if (wasRunning && !isPlaying)
            flushActiveNotesSafe();
    }

    void rewindTransport() noexcept override
    {
        clock.currentStep = 0;
        clock.stepFloatAcc = 0.0;
        activeStepAtomic.store(0, std::memory_order_release);
        flushActiveNotesSafe();
    }

    void flushActiveNotesSafe() noexcept
    {
        if (midiQueue.hasSentActiveNotes())
            midiQueue.flushAllActiveToNoteOff();
        else
            midiQueue.clear();
    }

    bool hasSentActiveNotes() const noexcept { return midiQueue.hasSentActiveNotes(); }

    void syncToTransportBeat(double beatPos, float newBpm) noexcept override
    {
        localBpm.store(juce::jlimit(30.0f, 300.0f, newBpm), std::memory_order_release);
        ctxBpm.store(juce::jlimit(30.0f, 300.0f, newBpm), std::memory_order_release);
        clock.syncToBeat(beatPos);
        activeStepAtomic.store(clock.currentStep, std::memory_order_release);
    }

    void setStyleContext(const styles::StyleContextSnapshot& ctx) noexcept override
    {
        if (!followStyle.load(std::memory_order_acquire))
            return;

        const uint32_t prevRev = lastCtxRevision.exchange(ctx.revision, std::memory_order_acq_rel);
        const int prevStyle = ctxStyleIdx.exchange(ctx.styleIdx, std::memory_order_acq_rel);
        const int prevRoot  = ctxChordRoot.exchange(ctx.chordRoot, std::memory_order_acq_rel);
        const int prevType  = ctxChordType.exchange(ctx.chordType, std::memory_order_acq_rel);
        const int prevBar   = ctxBarInPhrase.exchange(ctx.barInPhrase, std::memory_order_acq_rel);
        const int prevNextR = ctxNextRoot.exchange(ctx.nextChordRoot, std::memory_order_acq_rel);

        ctxKeyRoot.store(ctx.keyRoot, std::memory_order_release);
        ctxScaleIdx.store(ctx.scaleIdx, std::memory_order_release);
        ctxNextType.store(ctx.nextChordType, std::memory_order_release);
        ctxPhraseBars.store(ctx.phraseBars, std::memory_order_release);
        ctxSectionType.store(ctx.sectionType, std::memory_order_release);
        ctxBpm.store(ctx.bpm, std::memory_order_release);
        ctxSwing.store(ctx.swing, std::memory_order_release);
        ctxEnergy.store(ctx.energy, std::memory_order_release);
        ctxSeed.store(ctx.seed, std::memory_order_release);

        if (prevStyle != ctx.styleIdx)
            onStyleSwitched(ctx.styleIdx);

        if (prevRev != ctx.revision || prevRoot != ctx.chordRoot || prevType != ctx.chordType
            || prevBar != ctx.barInPhrase || prevNextR != ctx.nextChordRoot)
        {
            patternDirty.store(true, std::memory_order_release);
        }
    }

    void setChord(int rootNote, int typeIdx) override
    {
        mimo::audio::NodeAudioProcessor::setChord(rootNote, typeIdx);
        ctxChordRoot.store(((rootNote % 12) + 12) % 12, std::memory_order_release);
        ctxChordType.store(juce::jlimit(0, 7, typeIdx), std::memory_order_release);
        patternDirty.store(true, std::memory_order_release);
    }

    bool pullPendingMidiEvent(int& outNote, float& outVel, bool& outIsNoteOn) noexcept
    {
        return midiQueue.pullReady(outNote, outVel, outIsNoteOn);
    }

    // Telemetria GUI 60 FPS (lock-free)
    int getActiveStep() const noexcept { return activeStepAtomic.load(std::memory_order_relaxed); }
    int getBarInPhrase() const noexcept { return ctxBarInPhrase.load(std::memory_order_relaxed); }
    int getPhraseBars() const noexcept { return ctxPhraseBars.load(std::memory_order_relaxed); }
    int getActiveChordRoot() const noexcept { return ctxChordRoot.load(std::memory_order_relaxed); }
    int getActiveChordType() const noexcept { return ctxChordType.load(std::memory_order_relaxed); }
    int getActiveKeyRoot() const noexcept { return ctxKeyRoot.load(std::memory_order_relaxed); }
    int getActiveScaleIdx() const noexcept { return ctxScaleIdx.load(std::memory_order_relaxed); }
    uint32_t getUiChangeRevision() const noexcept { return uiChangeRevision.load(std::memory_order_relaxed); }
    int getLastChangeReasonCode() const noexcept { return lastChangeReason.load(std::memory_order_relaxed); }
    uint32_t getChangedStepMask() const noexcept { return changedStepMask.load(std::memory_order_relaxed); }

protected:
    virtual void onStyleSwitched(int /*newStyleIdx*/) noexcept {}
    virtual void applyLocalStyleDefaults(int newStyleIdx) noexcept { onStyleSwitched(newStyleIdx); }

    void markConfigChanged(int reasonCode) noexcept
    {
        lastChangeReason.store(reasonCode, std::memory_order_release);
        patternDirty.store(true, std::memory_order_release);
    }

    double sr = 48000.0;
    BuddyStepClock clock;
    BuddyDelayedMidiQueue midiQueue;

    std::atomic<bool> transportRunning { true };
    std::atomic<bool> followStyle { true };
    std::atomic<bool> patternLocked { false };
    std::atomic<bool> patternDirty { true };

    std::atomic<int> localStyleIdx { 0 };
    std::atomic<float> localBpm { 120.0f };

    std::atomic<uint32_t> lastCtxRevision { 0 };
    std::atomic<int> ctxStyleIdx { 0 };
    std::atomic<int> ctxKeyRoot { 0 };
    std::atomic<int> ctxScaleIdx { 3 };
    std::atomic<int> ctxChordRoot { 0 };
    std::atomic<int> ctxChordType { 4 };
    std::atomic<int> ctxNextRoot { 8 };
    std::atomic<int> ctxNextType { 3 };
    std::atomic<int> ctxBarInPhrase { 0 };
    std::atomic<int> ctxPhraseBars { 4 };
    std::atomic<int> ctxSectionType { 1 };
    std::atomic<float> ctxBpm { 122.0f };
    std::atomic<float> ctxSwing { 0.08f };
    std::atomic<float> ctxEnergy { 0.55f };
    std::atomic<uint32_t> ctxSeed { 1u };

    std::atomic<int> activeStepAtomic { 0 };
    std::atomic<uint32_t> changedStepMask { 0u };
    std::atomic<uint32_t> uiChangeRevision { 1u };
    std::atomic<int> lastChangeReason { 0 };
};

} // namespace mimo::dsp
