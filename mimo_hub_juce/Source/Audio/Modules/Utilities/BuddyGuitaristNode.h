#pragma once

#include "BuddyBandBase.h"

namespace mimo::dsp
{

// ============================================================================
// BuddyGuitaristNode ("buddy-guitar") — Chitarrista Intelligente 6 Corde
// - 6 tecniche: 0=Acoustic Strum, 1=Funk Skank, 2=Reggae Offbeat,
//   3=Rock Power, 4=Fingerpick Arp, 5=Mute Pulse
// - 5 posizioni voicing reali su 6 corde (E2-E4): Open, Barre, Power5, FunkHigh, Arp
// - Pennata reale bidirezionale: D=Down (basso->acuto), U=Up (acuto->basso),
//   X=Chuck / Palm Mute percussivo, A=Arpeggio corda singola
// - Griglia strum 16 step editabile + Pin Lock + telemetria 6 corde & tasti
// ============================================================================
class BuddyGuitaristNode : public BuddyBandPlayerBase
{
public:
    static constexpr int kNumSteps = 16;

    // Step types: 0=Rest, 1=Down, 2=Up, 3=Chuck/Mute, 4=ArpSingle
    BuddyGuitaristNode()
    {
        for (int s = 0; s < kNumSteps; ++s)
            strumSteps[static_cast<size_t>(s)].store(0, std::memory_order_relaxed);
        for (int i = 0; i < 6; ++i)
        {
            stringMidi[static_cast<size_t>(i)].store(-1, std::memory_order_relaxed);
            stringFrets[static_cast<size_t>(i)].store(-1, std::memory_order_relaxed);
            soundingNotes[static_cast<size_t>(i)].store(-1, std::memory_order_relaxed);
            stringGlow[static_cast<size_t>(i)].store(0.0f, std::memory_order_relaxed);
        }
        onStyleSwitched(0);
        rebuildPattern();
    }

    void reset(double sampleRate) noexcept override
    {
        sr = std::max(8000.0, sampleRate);
        clock.reset(sr);
        midiQueue.clear();
        releaseAllSounding();
        rebuildPattern();
    }

    void trigger(int voiceIndex, float velocity) noexcept override
    {
        if (voiceIndex == 99 || isTriggerResetMode())
        {
            rewindTransport();
            return;
        }
        executeStrum(1, juce::jlimit(0.25f, 1.0f, velocity), 0);
    }

    void cycleStrumStep(int step) noexcept
    {
        if (step < 0 || step >= kNumSteps) return;
        const int nextVal = (strumSteps[static_cast<size_t>(step)].load(std::memory_order_acquire) + 1) % 5;
        strumSteps[static_cast<size_t>(step)].store(nextVal, std::memory_order_release);
        const uint16_t bit = static_cast<uint16_t>(1u << step);
        stepLockMask.store(static_cast<uint16_t>(stepLockMask.load(std::memory_order_acquire) | bit), std::memory_order_release);
        changedStepMask.store(static_cast<uint32_t>(bit), std::memory_order_release);
        uiChangeRevision.fetch_add(1u, std::memory_order_acq_rel);
        lastChangeReason.store(4, std::memory_order_release);
    }

    void toggleStepLock(int step) noexcept
    {
        if (step < 0 || step >= kNumSteps) return;
        const uint16_t bit = static_cast<uint16_t>(1u << step);
        stepLockMask.store(static_cast<uint16_t>(stepLockMask.load(std::memory_order_acquire) ^ bit), std::memory_order_release);
        markConfigChanged(4);
    }

    void clearUserOverrides() noexcept
    {
        stepLockMask.store(0u, std::memory_order_release);
        markConfigChanged(5);
    }

    void allNotesOffPanic() noexcept override
    {
        midiQueue.flushAllActiveToNoteOff();
        releaseAllSounding();
        lastStrumDir.store(0, std::memory_order_release);
    }

    void setParameter(const juce::String& paramKey, float normalizedValue) override
    {
        const float v = juce::jlimit(0.0f, 1.0f, normalizedValue);
        if (paramKey == "technique" || paramKey == "comping")
        {
            const int t = (normalizedValue > 1.0f) ? juce::jlimit(0, 5, juce::roundToInt(normalizedValue))
                                                   : juce::jlimit(0, 5, juce::roundToInt(v * 5.0f));
            techniqueParam.store(t, std::memory_order_release);
            markConfigChanged(40);
        }
        else if (paramKey == "voicing")
        {
            const int m = (normalizedValue > 1.0f) ? juce::jlimit(0, 4, juce::roundToInt(normalizedValue))
                                                   : juce::jlimit(0, 4, juce::roundToInt(v * 4.0f));
            voicingParam.store(m, std::memory_order_release);
            markConfigChanged(41);
        }
        else if (paramKey == "strum_spd" || paramKey == "strum")
        {
            strumSpeedParam.store(v, std::memory_order_release);
            markConfigChanged(42);
        }
        else if (paramKey == "palm_mute")
        {
            palmMuteParam.store(v, std::memory_order_release);
            markConfigChanged(43);
        }
        else if (paramKey == "humanize")
        {
            humanizeParam.store(v, std::memory_order_release);
            markConfigChanged(44);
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

        for (auto& g : stringGlow)
        {
            const float cur = g.load(std::memory_order_relaxed);
            if (cur > 0.005f)
                g.store(cur * 0.90f, std::memory_order_relaxed);
        }

        const float effBpm = getBpm();
        const float effSwing = followStyle.load(std::memory_order_acquire) ? ctxSwing.load(std::memory_order_acquire) : 0.0f;
        const int firedStep = clock.advanceBlock(numSamples, effBpm, effSwing, kNumSteps);
        if (firedStep < 0)
            return;

        activeStepAtomic.store(firedStep, std::memory_order_release);
        const int action = strumSteps[static_cast<size_t>(firedStep)].load(std::memory_order_acquire);
        if (action <= 0)
            return;

        const float eng = followStyle.load(std::memory_order_acquire) ? ctxEnergy.load(std::memory_order_acquire) : 0.65f;
        const float hum = (buddyHash01(ctxSeed.load(std::memory_order_acquire), firedStep, 7) - 0.5f)
                        * 0.16f * humanizeParam.load(std::memory_order_acquire);
        const float vel = juce::jlimit(0.25f, 1.0f, 0.58f + eng * 0.34f + hum);
        executeStrum(action, vel, firedStep);
    }

    int getStrumStep(int step) const noexcept
    {
        if (step < 0 || step >= kNumSteps) return 0;
        return strumSteps[static_cast<size_t>(step)].load(std::memory_order_relaxed);
    }
    bool isStepLocked(int step) const noexcept
    {
        if (step < 0 || step >= kNumSteps) return false;
        return (stepLockMask.load(std::memory_order_relaxed) & (1u << step)) != 0u;
    }
    int getStringMidi(int s) const noexcept { return (s >= 0 && s < 6) ? stringMidi[static_cast<size_t>(s)].load(std::memory_order_relaxed) : -1; }
    int getStringFret(int s) const noexcept { return (s >= 0 && s < 6) ? stringFrets[static_cast<size_t>(s)].load(std::memory_order_relaxed) : -1; }
    float getStringGlow(int s) const noexcept { return (s >= 0 && s < 6) ? stringGlow[static_cast<size_t>(s)].load(std::memory_order_relaxed) : 0.0f; }
    int getLastStrumDir() const noexcept { return lastStrumDir.load(std::memory_order_relaxed); }
    int getTechnique() const noexcept { return techniqueParam.load(std::memory_order_relaxed); }
    int getVoicingMode() const noexcept { return voicingParam.load(std::memory_order_relaxed); }
    float getStrumSpeed() const noexcept { return strumSpeedParam.load(std::memory_order_relaxed); }
    float getPalmMute() const noexcept { return palmMuteParam.load(std::memory_order_relaxed); }
    float getHumanize() const noexcept { return humanizeParam.load(std::memory_order_relaxed); }

    std::array<int, kNumSteps> getStepsSnapshot() const noexcept
    {
        std::array<int, kNumSteps> out {};
        for (int s = 0; s < kNumSteps; ++s) out[static_cast<size_t>(s)] = getStrumStep(s);
        return out;
    }
    uint16_t getStepLockMask() const noexcept { return stepLockMask.load(std::memory_order_relaxed); }
    void restoreUserStepsAndLocks(const std::array<int, kNumSteps>& steps, uint16_t lockMask) noexcept
    {
        stepLockMask.store(lockMask, std::memory_order_release);
        for (int s = 0; s < kNumSteps; ++s)
            if ((lockMask & (1u << s)) != 0u)
                strumSteps[static_cast<size_t>(s)].store(juce::jlimit(0, 4, steps[static_cast<size_t>(s)]), std::memory_order_release);
        rebuildPattern();
    }

protected:
    void onStyleSwitched(int newStyleIdx) noexcept override
    {
        const auto& desc = styles::getStyleDescriptor(newStyleIdx);
        techniqueParam.store(desc.defaultGuitarTech, std::memory_order_release);
        voicingParam.store(desc.defaultGuitarVoicing, std::memory_order_release);
        strumSpeedParam.store(desc.defaultGuitarStrum, std::memory_order_release);
        palmMuteParam.store(desc.defaultGuitarPalmMute, std::memory_order_release);
    }

private:
    void releaseAllSounding() noexcept
    {
        for (int i = 0; i < 6; ++i)
        {
            const int n = soundingNotes[static_cast<size_t>(i)].exchange(-1, std::memory_order_acq_rel);
            if (n >= 0)
                midiQueue.schedule(0, n, 0.0f, false);
        }
    }

    void executeStrum(int action, float vel, int step) noexcept
    {
        if (action == 4) // Arpeggio single string
        {
            int activeStrings[6] {};
            int count = 0;
            for (int s = 0; s < 6; ++s)
            {
                const int m = stringMidi[static_cast<size_t>(s)].load(std::memory_order_acquire);
                if (m >= 0) activeStrings[count++] = s;
            }
            if (count <= 0) return;
            const int pickedIdx = activeStrings[step % count];
            const int note = stringMidi[static_cast<size_t>(pickedIdx)].load(std::memory_order_acquire);
            if (note < 0) return;

            releaseAllSounding();
            const float stepSec = 60.0f / (std::max(30.0f, getBpm()) * 4.0f);
            const int gateSamples = static_cast<int>(sr * stepSec * (1.8f - palmMuteParam.load(std::memory_order_acquire) * 1.3f));
            midiQueue.schedule(0, note, vel, true);
            midiQueue.schedule(std::max(120, gateSamples), note, 0.0f, false);
            soundingNotes[static_cast<size_t>(pickedIdx)].store(note, std::memory_order_release);
            stringGlow[static_cast<size_t>(pickedIdx)].store(1.0f, std::memory_order_release);
            lastStrumDir.store(1, std::memory_order_release);
            return;
        }

        releaseAllSounding();

        const bool isUp = (action == 2);
        const bool isChuck = (action == 3);
        const float mute = isChuck ? 1.0f : palmMuteParam.load(std::memory_order_acquire);
        const float spdSec = 0.004f + strumSpeedParam.load(std::memory_order_acquire) * 0.040f;
        const float stepSec = 60.0f / (std::max(30.0f, getBpm()) * 4.0f);
        const int gateSamples = isChuck
            ? static_cast<int>(sr * 0.032f)
            : static_cast<int>(sr * stepSec * (3.2f - mute * 2.55f));
        const float effVel = isChuck ? (vel * 0.42f) : (vel * (1.0f - mute * 0.30f));

        lastStrumDir.store(isChuck ? 2 : (isUp ? -1 : 1), std::memory_order_release);

        int strumOrder = 0;
        for (int k = 0; k < 6; ++k)
        {
            const int s = isUp ? (5 - k) : k;
            const int note = stringMidi[static_cast<size_t>(s)].load(std::memory_order_acquire);
            if (note < 0) continue;

            // Up-strum colpisce soprattutto le 4 corde acute (D-G-B-e) per realismo chitarristico
            if (isUp && s < 2)
                continue;

            const int delaySmp = static_cast<int>(sr * spdSec * static_cast<float>(strumOrder++) / 5.0f);
            midiQueue.schedule(delaySmp, note, effVel, true);
            midiQueue.schedule(delaySmp + std::max(120, gateSamples), note, 0.0f, false);
            soundingNotes[static_cast<size_t>(s)].store(note, std::memory_order_release);
            stringGlow[static_cast<size_t>(s)].store(isChuck ? 0.45f : 1.0f, std::memory_order_release);
        }
    }

    void rebuildPattern() noexcept
    {
        if (patternLocked.load(std::memory_order_acquire))
            return;

        // 1. Calcola posizioni reali su 6 corde
        std::array<int, 6> mids {};
        std::array<int, 6> frets {};
        theory::computeGuitarVoicing(
            ctxChordRoot.load(std::memory_order_acquire),
            ctxChordType.load(std::memory_order_acquire),
            static_cast<theory::GuitarVoicingMode>(voicingParam.load(std::memory_order_acquire)),
            mids,
            frets);

        for (int s = 0; s < 6; ++s)
        {
            stringMidi[static_cast<size_t>(s)].store(mids[static_cast<size_t>(s)], std::memory_order_release);
            stringFrets[static_cast<size_t>(s)].store(frets[static_cast<size_t>(s)], std::memory_order_release);
        }

        // 2. Pattern ritmici chitarristici per tecnica (1=D, 2=U, 3=Chuck, 4=Arp)
        static constexpr std::array<std::array<int, kNumSteps>, 6> kTechPatterns {{
            { 1, 0, 0, 0, 1, 0, 2, 0, 0, 0, 2, 0, 1, 0, 2, 0 }, // 0: Acoustic Strum (D . . . D . U . . . U . D . U .)
            { 1, 0, 3, 2, 3, 0, 1, 0, 3, 0, 2, 3, 1, 0, 2, 3 }, // 1: Funk Skank (16ths con chuck)
            { 0, 0, 3, 0, 0, 0, 1, 0, 0, 0, 3, 0, 0, 0, 2, 0 }, // 2: Reggae Offbeat skank
            { 1, 0, 1, 0, 1, 0, 0, 0, 1, 0, 1, 0, 1, 0, 2, 0 }, // 3: Rock Power
            { 4, 0, 4, 0, 4, 0, 4, 0, 4, 0, 4, 0, 4, 0, 4, 0 }, // 4: Fingerpick Arp 8ths
            { 3, 0, 3, 0, 3, 0, 3, 0, 3, 0, 3, 0, 3, 0, 3, 0 }  // 5: Mute Pulse
        }};

        const int tech = juce::jlimit(0, 5, techniqueParam.load(std::memory_order_acquire));
        const uint16_t locks = stepLockMask.load(std::memory_order_acquire);
        uint32_t diffBits = 0u;

        for (int s = 0; s < kNumSteps; ++s)
        {
            const uint16_t bit = static_cast<uint16_t>(1u << s);
            if ((locks & bit) != 0u)
                continue;
            const int val = kTechPatterns[static_cast<size_t>(tech)][static_cast<size_t>(s)];
            const int prev = strumSteps[static_cast<size_t>(s)].exchange(val, std::memory_order_acq_rel);
            if (prev != val)
                diffBits |= static_cast<uint32_t>(bit);
        }

        if (diffBits != 0u)
        {
            changedStepMask.store(diffBits, std::memory_order_release);
            uiChangeRevision.fetch_add(1u, std::memory_order_acq_rel);
        }
    }

    std::atomic<int> techniqueParam { 0 };
    std::atomic<int> voicingParam { 0 };
    std::atomic<float> strumSpeedParam { 0.45f };
    std::atomic<float> palmMuteParam { 0.15f };
    std::atomic<float> humanizeParam { 0.30f };

    std::atomic<uint16_t> stepLockMask { 0u };
    std::array<std::atomic<int>, kNumSteps> strumSteps {};
    std::array<std::atomic<int>, 6> stringMidi {};
    std::array<std::atomic<int>, 6> stringFrets {};
    std::array<std::atomic<float>, 6> stringGlow {};
    std::array<std::atomic<int>, 6> soundingNotes {};
    std::atomic<int> lastStrumDir { 0 }; // -1=Up, 0=Idle, 1=Down, 2=Chuck
};

} // namespace mimo::dsp
