#pragma once

#include "BuddyBandBase.h"

namespace mimo::dsp
{

// ============================================================================
// BuddyPianoNode ("buddy-piano") — Pianista / Tastierista Intelligente
// - 7 pattern di comping: Pad, Pop Block, House Stab, Lazy Lo-Fi, Broken Arp, Montuno, Jazz Comp
// - 6 voicing: Triad, 7th, 9th, Shell (3-7), Drop-2, Open
// - Voice leading continuo (0..100%) + strum umano + Mano Sinistra Bass opzionale
// - Griglia 16 step editabile + Pin Lock + telemetria tasti vivi per tastiera UI
// ============================================================================
class BuddyPianoNode : public BuddyBandPlayerBase
{
public:
    static constexpr int kNumSteps = 16;

    BuddyPianoNode()
    {
        for (int s = 0; s < kNumSteps; ++s)
            rhythmSteps[static_cast<size_t>(s)].store(0, std::memory_order_relaxed);
        for (int i = 0; i < 6; ++i)
        {
            soundingNotes[static_cast<size_t>(i)].store(-1, std::memory_order_relaxed);
            voicingNotes[static_cast<size_t>(i)].store(-1, std::memory_order_relaxed);
            voicingRoles[static_cast<size_t>(i)].store(1, std::memory_order_relaxed);
        }
        prevVoicingNotes.fill(-1);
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

    void trigger(int voiceIndex, float /*velocity*/) noexcept override
    {
        if (voiceIndex == 99 || isTriggerResetMode())
        {
            rewindTransport();
            return;
        }
        triggerChordStepNow(0.86f);
    }

    void toggleRhythmStep(int step) noexcept
    {
        if (step < 0 || step >= kNumSteps) return;
        const int nextVal = (rhythmSteps[static_cast<size_t>(step)].load(std::memory_order_acquire) == 0) ? 1 : 0;
        rhythmSteps[static_cast<size_t>(step)].store(nextVal, std::memory_order_release);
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

    void cycleLhBassMode() noexcept
    {
        lhBassParam.store((lhBassParam.load(std::memory_order_acquire) + 1) % 3, std::memory_order_release);
        markConfigChanged(35);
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
    }

    void setParameter(const juce::String& paramKey, float normalizedValue) override
    {
        const float v = juce::jlimit(0.0f, 1.0f, normalizedValue);
        if (paramKey == "comping" || paramKey == "technique")
        {
            const int m = (normalizedValue > 1.0f) ? juce::jlimit(0, 6, juce::roundToInt(normalizedValue))
                                                   : juce::jlimit(0, 6, juce::roundToInt(v * 6.0f));
            compingParam.store(m, std::memory_order_release);
            markConfigChanged(30);
        }
        else if (paramKey == "voicing")
        {
            const int m = (normalizedValue > 1.0f) ? juce::jlimit(0, 5, juce::roundToInt(normalizedValue))
                                                   : juce::jlimit(0, 5, juce::roundToInt(v * 5.0f));
            voicingParam.store(m, std::memory_order_release);
            markConfigChanged(31);
        }
        else if (paramKey == "voice_lead")
        {
            voiceLeadParam.store(v, std::memory_order_release);
            markConfigChanged(32);
        }
        else if (paramKey == "strum")
        {
            strumParam.store(v, std::memory_order_release);
            markConfigChanged(33);
        }
        else if (paramKey == "octave")
        {
            const int o = (normalizedValue >= 2.0f && normalizedValue <= 5.0f)
                ? juce::roundToInt(normalizedValue)
                : (2 + juce::roundToInt(v * 3.0f));
            octaveParam.store(juce::jlimit(2, 5, o), std::memory_order_release);
            markConfigChanged(34);
        }
        else if (paramKey == "lh_bass")
        {
            const int b = (normalizedValue > 1.0f) ? juce::jlimit(0, 2, juce::roundToInt(normalizedValue))
                                                   : juce::jlimit(0, 2, juce::roundToInt(v * 2.0f));
            lhBassParam.store(b, std::memory_order_release);
            markConfigChanged(35);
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
        const float effSwing = followStyle.load(std::memory_order_acquire) ? ctxSwing.load(std::memory_order_acquire) : 0.0f;
        const int firedStep = clock.advanceBlock(numSamples, effBpm, effSwing, kNumSteps);
        if (firedStep < 0)
            return;

        activeStepAtomic.store(firedStep, std::memory_order_release);
        const int stepType = rhythmSteps[static_cast<size_t>(firedStep)].load(std::memory_order_acquire);
        if (stepType <= 0)
            return;

        const float eng = followStyle.load(std::memory_order_acquire) ? ctxEnergy.load(std::memory_order_acquire) : 0.65f;
        const float vel = juce::jlimit(0.30f, 1.0f, 0.55f + eng * 0.35f + ((firedStep % 4 == 0) ? 0.08f : 0.0f));

        if (compingParam.load(std::memory_order_acquire) == 4) // Broken Arp
            triggerBrokenArpNote(firedStep, vel);
        else
            triggerChordStepNow(vel);
    }

    // Telemetria GUI 60 FPS
    bool getStepOn(int step) const noexcept
    {
        if (step < 0 || step >= kNumSteps) return false;
        return rhythmSteps[static_cast<size_t>(step)].load(std::memory_order_relaxed) > 0;
    }
    bool isStepLocked(int step) const noexcept
    {
        if (step < 0 || step >= kNumSteps) return false;
        return (stepLockMask.load(std::memory_order_relaxed) & (1u << step)) != 0u;
    }
    int getVoicingCount() const noexcept { return voicingCount.load(std::memory_order_relaxed); }
    int getVoicingNote(int i) const noexcept
    {
        if (i < 0 || i >= 6) return -1;
        return voicingNotes[static_cast<size_t>(i)].load(std::memory_order_relaxed);
    }
    int getVoicingRole(int i) const noexcept
    {
        if (i < 0 || i >= 6) return 1;
        return voicingRoles[static_cast<size_t>(i)].load(std::memory_order_relaxed);
    }
    int getCompingMode() const noexcept { return compingParam.load(std::memory_order_relaxed); }
    int getVoicingMode() const noexcept { return voicingParam.load(std::memory_order_relaxed); }
    float getVoiceLead() const noexcept { return voiceLeadParam.load(std::memory_order_relaxed); }
    float getStrum() const noexcept { return strumParam.load(std::memory_order_relaxed); }
    int getOctave() const noexcept { return octaveParam.load(std::memory_order_relaxed); }
    int getLhBassMode() const noexcept { return lhBassParam.load(std::memory_order_relaxed); }

    uint16_t getRhythmMask() const noexcept
    {
        uint16_t m = 0u;
        for (int s = 0; s < kNumSteps; ++s)
            if (getStepOn(s)) m |= static_cast<uint16_t>(1u << s);
        return m;
    }
    uint16_t getStepLockMask() const noexcept { return stepLockMask.load(std::memory_order_relaxed); }
    void restoreUserStepsAndLocks(uint16_t gridMask, uint16_t lockMask) noexcept
    {
        stepLockMask.store(lockMask, std::memory_order_release);
        for (int s = 0; s < kNumSteps; ++s)
            if ((lockMask & (1u << s)) != 0u)
                rhythmSteps[static_cast<size_t>(s)].store((gridMask & (1u << s)) ? 1 : 0, std::memory_order_release);
        rebuildPattern();
    }

protected:
    void onStyleSwitched(int newStyleIdx) noexcept override
    {
        const auto& desc = styles::getStyleDescriptor(newStyleIdx);
        compingParam.store(desc.defaultPianoComping, std::memory_order_release);
        voicingParam.store(desc.defaultPianoVoicing, std::memory_order_release);
        strumParam.store(desc.defaultPianoStrum, std::memory_order_release);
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

    void triggerChordStepNow(float vel) noexcept
    {
        releaseAllSounding();

        const int count = juce::jlimit(0, 6, voicingCount.load(std::memory_order_acquire));
        const float strumSec = strumParam.load(std::memory_order_acquire) * 0.045f;
        const int compMode = compingParam.load(std::memory_order_acquire);
        const float stepSec = 60.0f / (std::max(30.0f, getBpm()) * 4.0f);
        const float holdSteps = (compMode == 0) ? 14.0f : (compMode == 2 ? 1.4f : (compMode == 3 ? 6.0f : 3.2f));
        const int gateBaseSamples = static_cast<int>(sr * stepSec * holdSteps);

        for (int i = 0; i < count; ++i)
        {
            const int note = voicingNotes[static_cast<size_t>(i)].load(std::memory_order_acquire);
            if (note < 0) continue;
            const int role = voicingRoles[static_cast<size_t>(i)].load(std::memory_order_acquire);
            const float voiceVel = juce::jlimit(0.25f, 1.0f, vel * ((role == 0) ? 0.92f : (role == 2 ? 0.86f : 0.78f)));
            const int delaySmp = static_cast<int>(sr * strumSec * static_cast<float>(i) / 4.0f);
            midiQueue.schedule(delaySmp, note, voiceVel, true);
            midiQueue.schedule(delaySmp + gateBaseSamples, note, 0.0f, false);
            soundingNotes[static_cast<size_t>(i)].store(note, std::memory_order_release);
        }
    }

    void triggerBrokenArpNote(int step, float vel) noexcept
    {
        const int count = juce::jlimit(1, 6, voicingCount.load(std::memory_order_acquire));
        const int idx = (step / 2) % count;
        const int note = voicingNotes[static_cast<size_t>(idx)].load(std::memory_order_acquire);
        if (note < 0) return;
        releaseAllSounding();
        const float stepSec = 60.0f / (std::max(30.0f, getBpm()) * 4.0f);
        const int gateSamples = static_cast<int>(sr * stepSec * 1.6f);
        midiQueue.schedule(0, note, vel, true);
        midiQueue.schedule(gateSamples, note, 0.0f, false);
        soundingNotes[0].store(note, std::memory_order_release);
    }

    void rebuildPattern() noexcept
    {
        if (patternLocked.load(std::memory_order_acquire))
            return;

        // 1. Calcola voicing & voice leading
        std::array<int, 6> prevArr {};
        for (int i = 0; i < 6; ++i)
            prevArr[static_cast<size_t>(i)] = prevVoicingNotes[static_cast<size_t>(i)];

        std::array<int, 6> nextNotes {};
        std::array<int, 6> nextRoles {};
        const int cnt = theory::computePianoVoicing(
            ctxChordRoot.load(std::memory_order_acquire),
            ctxChordType.load(std::memory_order_acquire),
            static_cast<theory::PianoVoicingMode>(voicingParam.load(std::memory_order_acquire)),
            octaveParam.load(std::memory_order_acquire),
            lhBassParam.load(std::memory_order_acquire),
            voiceLeadParam.load(std::memory_order_acquire),
            prevArr,
            prevVoicingCount,
            nextNotes,
            nextRoles);

        for (int i = 0; i < 6; ++i)
        {
            const int n = (i < cnt) ? nextNotes[static_cast<size_t>(i)] : -1;
            const int r = (i < cnt) ? nextRoles[static_cast<size_t>(i)] : 1;
            voicingNotes[static_cast<size_t>(i)].store(n, std::memory_order_release);
            voicingRoles[static_cast<size_t>(i)].store(r, std::memory_order_release);
            prevVoicingNotes[static_cast<size_t>(i)] = n;
        }
        voicingCount.store(cnt, std::memory_order_release);
        prevVoicingCount = cnt;

        // 2. Compila maschera ritmica comping (rispettando stepLockMask)
        static constexpr std::array<uint16_t, 7> kCompMasks {{
            0x0001u, // 0: Pad sostenuto
            0x1111u, // 1: Pop Block (quarti)
            0x4444u, // 2: House Offbeat Stab
            0x0201u, // 3: Lazy Lo-Fi (1 + 2.5)
            0x5555u, // 4: Broken Arp (ottavi)
            0x4949u, // 5: Afro Montuno
            0x2841u  // 6: Jazz Conversazionale
        }};
        const int cm = juce::jlimit(0, 6, compingParam.load(std::memory_order_acquire));
        uint16_t mask = kCompMasks[static_cast<size_t>(cm)];

        if (followStyle.load(std::memory_order_acquire) && ctxEnergy.load(std::memory_order_acquire) > 0.72f && cm != 0)
            mask |= 0x0400u;

        const uint16_t locks = stepLockMask.load(std::memory_order_acquire);
        uint32_t diffBits = 0u;
        for (int s = 0; s < kNumSteps; ++s)
        {
            const uint16_t bit = static_cast<uint16_t>(1u << s);
            if ((locks & bit) != 0u)
                continue;
            const int val = ((mask & bit) != 0u) ? 1 : 0;
            const int prev = rhythmSteps[static_cast<size_t>(s)].exchange(val, std::memory_order_acq_rel);
            if (prev != val)
                diffBits |= static_cast<uint32_t>(bit);
        }

        if (diffBits != 0u)
        {
            changedStepMask.store(diffBits, std::memory_order_release);
            uiChangeRevision.fetch_add(1u, std::memory_order_acq_rel);
        }
    }

    std::atomic<int> compingParam { 1 };
    std::atomic<int> voicingParam { 1 };
    std::atomic<float> voiceLeadParam { 0.80f };
    std::atomic<float> strumParam { 0.25f };
    std::atomic<int> octaveParam { 3 };
    std::atomic<int> lhBassParam { 1 };

    std::atomic<uint16_t> stepLockMask { 0u };
    std::array<std::atomic<int>, kNumSteps> rhythmSteps {};
    std::atomic<int> voicingCount { 4 };
    std::array<std::atomic<int>, 6> voicingNotes {};
    std::array<std::atomic<int>, 6> voicingRoles {};
    std::array<std::atomic<int>, 6> soundingNotes {};
    std::array<int, 6> prevVoicingNotes {};
    int prevVoicingCount = 0;
};

} // namespace mimo::dsp
