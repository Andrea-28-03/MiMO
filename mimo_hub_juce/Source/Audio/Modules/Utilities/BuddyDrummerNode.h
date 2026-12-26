#pragma once

#include "BuddyBandBase.h"

namespace mimo::dsp
{

// ============================================================================
// BuddyDrummerNode ("buddy-drummer") — Batterista & Percussionista Intelligente
// - 5 tracce: 0=Kick(36), 1=Snare(38), 2=Clap(39), 3=Hat(42), 4=Perc/Tom(48)
// - Fill automatici sulla battuta 4/8/16 o manuali ("FILL ORA!")
// - Layer percussivo euclideo modulare
// - Pin Lock per singolo step: i colpi modificati a mano non vengono sovrascritti
// - Zero allocazioni in processBlock
// ============================================================================
class BuddyDrummerNode : public BuddyBandPlayerBase
{
public:
    static constexpr int kNumTracks = 5;
    static constexpr int kNumSteps = 16;

    BuddyDrummerNode()
    {
        for (int t = 0; t < kNumTracks; ++t)
        {
            trackTriggerPending[static_cast<size_t>(t)].store(false);
            trackTriggerVel[static_cast<size_t>(t)].store(0.0f);
            for (int s = 0; s < kNumSteps; ++s)
            {
                stepGrid[static_cast<size_t>(t)][static_cast<size_t>(s)].store(0, std::memory_order_relaxed);
                stepVel[static_cast<size_t>(t)][static_cast<size_t>(s)].store(0.85f, std::memory_order_relaxed);
            }
            stepLockMask[static_cast<size_t>(t)].store(0u);
        }
        onStyleSwitched(0);
        rebuildPattern();
    }

    void reset(double sampleRate) noexcept override
    {
        sr = std::max(8000.0, sampleRate);
        clock.reset(sr);
        midiQueue.clear();
        for (int t = 0; t < kNumTracks; ++t)
            trackTriggerPending[static_cast<size_t>(t)].store(false);
        rebuildPattern();
    }

    void trigger(int voiceIndex, float /*velocity*/) noexcept override
    {
        if (voiceIndex == 99 || isTriggerResetMode())
        {
            rewindTransport();
            return;
        }
        triggerFillNow();
    }

    void triggerFillNow() noexcept
    {
        manualFillPending.store(true, std::memory_order_release);
        markConfigChanged(3);
    }

    void toggleStep(int track, int step) noexcept
    {
        if (track < 0 || track >= kNumTracks || step < 0 || step >= kNumSteps)
            return;
        const uint16_t bit = static_cast<uint16_t>(1u << step);
        const bool nextOn = (stepGrid[static_cast<size_t>(track)][static_cast<size_t>(step)].load(std::memory_order_acquire) == 0);
        stepGrid[static_cast<size_t>(track)][static_cast<size_t>(step)].store(nextOn ? 1 : 0, std::memory_order_release);
        stepVel[static_cast<size_t>(track)][static_cast<size_t>(step)].store(nextOn ? 0.90f : 0.0f, std::memory_order_release);
        const uint16_t curLock = stepLockMask[static_cast<size_t>(track)].load(std::memory_order_acquire);
        stepLockMask[static_cast<size_t>(track)].store(static_cast<uint16_t>(curLock | bit), std::memory_order_release);
        changedStepMask.store(static_cast<uint32_t>(bit), std::memory_order_release);
        uiChangeRevision.fetch_add(1u, std::memory_order_acq_rel);
        lastChangeReason.store(4, std::memory_order_release);
    }

    void toggleStepLock(int track, int step) noexcept
    {
        if (track < 0 || track >= kNumTracks || step < 0 || step >= kNumSteps)
            return;
        const uint16_t bit = static_cast<uint16_t>(1u << step);
        const uint16_t cur = stepLockMask[static_cast<size_t>(track)].load(std::memory_order_acquire);
        stepLockMask[static_cast<size_t>(track)].store(static_cast<uint16_t>(cur ^ bit), std::memory_order_release);
        markConfigChanged(4);
    }

    void clearUserOverrides() noexcept
    {
        for (auto& m : stepLockMask)
            m.store(0u, std::memory_order_release);
        markConfigChanged(5);
    }

    void allNotesOffPanic() noexcept override
    {
        midiQueue.flushAllActiveToNoteOff();
        for (int t = 0; t < kNumTracks; ++t)
            trackTriggerPending[static_cast<size_t>(t)].store(false, std::memory_order_release);
    }

    void setParameter(const juce::String& paramKey, float normalizedValue) override
    {
        const float v = juce::jlimit(0.0f, 1.0f, normalizedValue);
        if (paramKey == "complexity")
        {
            complexityParam.store(v, std::memory_order_release);
            markConfigChanged(10);
        }
        else if (paramKey == "energy")
        {
            energyParam.store(v, std::memory_order_release);
            markConfigChanged(11);
        }
        else if (paramKey == "fill_mode")
        {
            const int m = (normalizedValue > 1.0f) ? juce::jlimit(0, 3, juce::roundToInt(normalizedValue))
                                                   : juce::jlimit(0, 3, juce::roundToInt(v * 3.0f));
            fillModeParam.store(m, std::memory_order_release);
            markConfigChanged(12);
        }
        else if (paramKey == "swing")
        {
            swingParam.store(v * 0.45f, std::memory_order_release);
            markConfigChanged(13);
        }
        else if (paramKey == "perc")
        {
            percAmountParam.store(v, std::memory_order_release);
            markConfigChanged(14);
        }
        else if (paramKey == "style")
        {
            const int maxS = std::max(0, styles::getStyleCount() - 1);
            const int s = (normalizedValue > 1.0f) ? juce::jlimit(0, maxS, juce::roundToInt(normalizedValue))
                                                   : juce::jlimit(0, maxS, juce::roundToInt(v * static_cast<float>(maxS)));
            setLocalStyleIdx(s);
        }
        else if (paramKey == "bpm")
        {
            setBpm(30.0f + v * 270.0f);
        }
    }

    void processBlock(float* /*left*/, float* /*right*/, int numSamples) noexcept override
    {
        if (numSamples <= 0)
            return;

        if (patternDirty.exchange(false, std::memory_order_acq_rel))
            rebuildPattern();

        if (!transportRunning.load(std::memory_order_acquire) || isSequencerClockSuppressed())
            return;

        midiQueue.advanceSamples(numSamples);

        const float effBpm = getBpm();
        const float effSwing = followStyle.load(std::memory_order_acquire)
            ? std::max(ctxSwing.load(std::memory_order_acquire), swingParam.load(std::memory_order_acquire))
            : swingParam.load(std::memory_order_acquire);

        const int firedStep = clock.advanceBlock(numSamples, effBpm, effSwing, kNumSteps);
        if (firedStep < 0)
            return;

        activeStepAtomic.store(firedStep, std::memory_order_release);

        if (firedStep == 0 && manualFillPending.load(std::memory_order_acquire))
        {
            // Se era stato richiesto un fill manuale per la battuta appena conclusa, disattivalo ora
            if (isFillActiveNow.load(std::memory_order_acquire))
            {
                manualFillPending.store(false, std::memory_order_release);
                rebuildPattern();
            }
        }

        static constexpr int kDrumMidiNotes[kNumTracks] = { 36, 38, 39, 42, 48 };
        const int noteLenSamples = static_cast<int>(sr * 0.09);

        for (int t = 0; t < kNumTracks; ++t)
        {
            if (stepGrid[static_cast<size_t>(t)][static_cast<size_t>(firedStep)].load(std::memory_order_acquire) != 0)
            {
                const float vel = juce::jlimit(0.15f, 1.0f, stepVel[static_cast<size_t>(t)][static_cast<size_t>(firedStep)].load(std::memory_order_acquire));
                trackTriggerVel[static_cast<size_t>(t)].store(vel, std::memory_order_release);
                trackTriggerPending[static_cast<size_t>(t)].store(true, std::memory_order_release);

                const int pitch = kDrumMidiNotes[t];
                midiQueue.schedule(0, pitch, vel, true);
                midiQueue.schedule(noteLenSamples, pitch, 0.0f, false);
            }
        }
    }

    bool pullTrackHit(int track, float& outVel) noexcept
    {
        if (track < 0 || track >= kNumTracks)
            return false;
        if (!trackTriggerPending[static_cast<size_t>(track)].exchange(false, std::memory_order_acq_rel))
            return false;
        outVel = trackTriggerVel[static_cast<size_t>(track)].load(std::memory_order_acquire);
        return true;
    }

    // Telemetria GUI
    bool getStepOn(int track, int step) const noexcept
    {
        if (track < 0 || track >= kNumTracks || step < 0 || step >= kNumSteps) return false;
        return stepGrid[static_cast<size_t>(track)][static_cast<size_t>(step)].load(std::memory_order_relaxed) != 0;
    }
    bool isStepLocked(int track, int step) const noexcept
    {
        if (track < 0 || track >= kNumTracks || step < 0 || step >= kNumSteps) return false;
        return (stepLockMask[static_cast<size_t>(track)].load(std::memory_order_relaxed) & (1u << step)) != 0;
    }
    bool isFillBarActive() const noexcept { return isFillActiveNow.load(std::memory_order_relaxed); }
    float getComplexity() const noexcept { return complexityParam.load(std::memory_order_relaxed); }
    float getEnergy() const noexcept { return energyParam.load(std::memory_order_relaxed); }
    int getFillMode() const noexcept { return fillModeParam.load(std::memory_order_relaxed); }
    float getPercAmount() const noexcept { return percAmountParam.load(std::memory_order_relaxed); }

    uint16_t getTrackLockMask(int track) const noexcept
    {
        if (track < 0 || track >= kNumTracks) return 0u;
        return stepLockMask[static_cast<size_t>(track)].load(std::memory_order_relaxed);
    }
    uint16_t getTrackGridMask(int track) const noexcept
    {
        if (track < 0 || track >= kNumTracks) return 0u;
        uint16_t m = 0u;
        for (int s = 0; s < kNumSteps; ++s)
            if (getStepOn(track, s)) m |= static_cast<uint16_t>(1u << s);
        return m;
    }
    void restoreUserStepsAndLocks(int track, uint16_t gridMask, uint16_t lockMask) noexcept
    {
        if (track < 0 || track >= kNumTracks) return;
        stepLockMask[static_cast<size_t>(track)].store(lockMask, std::memory_order_release);
        for (int s = 0; s < kNumSteps; ++s)
        {
            if ((lockMask & (1u << s)) != 0u)
                stepGrid[static_cast<size_t>(track)][static_cast<size_t>(s)].store((gridMask & (1u << s)) ? 1 : 0, std::memory_order_release);
        }
        rebuildPattern();
    }

protected:
    void onStyleSwitched(int newStyleIdx) noexcept override
    {
        const auto& desc = styles::getStyleDescriptor(newStyleIdx);
        fillModeParam.store(desc.defaultFillMode, std::memory_order_release);
        swingParam.store(desc.defaultSwing, std::memory_order_release);
        percAmountParam.store(static_cast<float>(desc.defaultPercPulses) / 12.0f, std::memory_order_release);
    }

private:
    void rebuildPattern() noexcept
    {
        if (patternLocked.load(std::memory_order_acquire))
            return;

        const int sIdx = getEffectiveStyleIdx();
        const auto& desc = styles::getStyleDescriptor(sIdx);
        const float comp = complexityParam.load(std::memory_order_acquire);
        const float eng  = followStyle.load(std::memory_order_acquire)
            ? (energyParam.load(std::memory_order_acquire) * 0.65f + ctxEnergy.load(std::memory_order_acquire) * 0.35f)
            : energyParam.load(std::memory_order_acquire);

        const int level = juce::jlimit(0, 3, static_cast<int>(comp * 3.99f));
        const auto& layer = desc.drumLevels[static_cast<size_t>(level)];

        const int bar = ctxBarInPhrase.load(std::memory_order_acquire);
        const int pBars = std::max(4, ctxPhraseBars.load(std::memory_order_acquire));
        const int fillMode = fillModeParam.load(std::memory_order_acquire);
        const int secType = ctxSectionType.load(std::memory_order_acquire);

        bool fillNow = manualFillPending.load(std::memory_order_acquire);
        if (!fillNow)
        {
            if (fillMode == 1) fillNow = ((bar % 4) == 3);
            else if (fillMode == 2) fillNow = (bar == pBars - 1);
            else if (fillMode == 3) fillNow = (bar == pBars - 1) || (secType == 2 /*PreChorus*/);
        }
        isFillActiveNow.store(fillNow, std::memory_order_release);

        // Euclideo per traccia 4 (Perc/Tom) modulato da percAmountParam
        const float percAmt = percAmountParam.load(std::memory_order_acquire);
        const int percPulses = (percAmt < 0.05f) ? 0 : juce::jlimit(1, 13, juce::roundToInt(percAmt * 12.0f));
        const uint32_t eucMask = (percPulses > 0)
            ? theory::generateEuclideanMask(percPulses, 16, static_cast<int>(ctxSeed.load(std::memory_order_acquire) % 4))
            : 0u;

        std::array<uint16_t, kNumTracks> masks {
            layer.kickMask,
            layer.snareMask,
            layer.clapMask,
            layer.hatMask,
            static_cast<uint16_t>((layer.percMask | static_cast<uint16_t>(eucMask)) & (percAmt > 0.04f ? 0xFFFFu : 0x0000u))
        };

        // Fill procedurale nella seconda metà della battuta (step 8..15)
        if (fillNow)
        {
            masks[1] = static_cast<uint16_t>((masks[1] & 0x00FFu) | 0x5500u); // Snare 8ths/16ths build
            masks[4] = static_cast<uint16_t>((masks[4] & 0x00FFu) | 0xEA00u); // Tom/Perc roll
            if (comp > 0.55f)
                masks[1] = static_cast<uint16_t>(masks[1] | 0xF000u);
        }

        uint32_t diffBits = 0u;
        const uint32_t seed = ctxSeed.load(std::memory_order_acquire);

        for (int t = 0; t < kNumTracks; ++t)
        {
            const uint16_t locks = stepLockMask[static_cast<size_t>(t)].load(std::memory_order_acquire);
            for (int s = 0; s < kNumSteps; ++s)
            {
                const uint16_t bit = static_cast<uint16_t>(1u << s);
                if ((locks & bit) != 0u)
                    continue; // Protegge le modifiche manuali dell'utente!

                const bool nextOn = (masks[static_cast<size_t>(t)] & bit) != 0u;
                const int prev = stepGrid[static_cast<size_t>(t)][static_cast<size_t>(s)].exchange(nextOn ? 1 : 0, std::memory_order_acq_rel);
                if (prev != (nextOn ? 1 : 0))
                    diffBits |= static_cast<uint32_t>(bit);

                const float baseVel = (s % 4 == 0) ? 0.94f : ((s % 2 == 0) ? 0.80f : 0.62f);
                const float fillBoost = (fillNow && s >= 8) ? (0.06f * static_cast<float>(s - 7) / 8.0f) : 0.0f;
                const float jitter = (buddyHash01(seed, t, s) - 0.5f) * 0.12f;
                const float v = juce::jlimit(0.22f, 1.0f, (0.45f + eng * 0.55f) * baseVel + fillBoost + jitter);
                stepVel[static_cast<size_t>(t)][static_cast<size_t>(s)].store(v, std::memory_order_release);
            }
        }

        if (diffBits != 0u)
        {
            changedStepMask.store(diffBits, std::memory_order_release);
            uiChangeRevision.fetch_add(1u, std::memory_order_acq_rel);
        }
    }

    std::atomic<float> complexityParam { 0.45f };
    std::atomic<float> energyParam { 0.65f };
    std::atomic<int> fillModeParam { 1 }; // 0=Off, 1=Bar4, 2=Bar8, 3=AutoSection
    std::atomic<float> swingParam { 0.08f };
    std::atomic<float> percAmountParam { 0.42f };
    std::atomic<bool> manualFillPending { false };
    std::atomic<bool> isFillActiveNow { false };

    std::array<std::array<std::atomic<int>, kNumSteps>, kNumTracks> stepGrid {};
    std::array<std::array<std::atomic<float>, kNumSteps>, kNumTracks> stepVel {};
    std::array<std::atomic<uint16_t>, kNumTracks> stepLockMask {};
    std::array<std::atomic<bool>, kNumTracks> trackTriggerPending {};
    std::array<std::atomic<float>, kNumTracks> trackTriggerVel {};
};

} // namespace mimo::dsp
