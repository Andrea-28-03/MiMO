#pragma once

#include "BuddyBandBase.h"

namespace mimo::dsp
{

// ============================================================================
// BuddyBassistNode ("buddy-bass") — Bassista Intelligente
// - 7 stili di linea indipendenti dallo stile generale (libera combinazione):
//   0=Root Pulse, 1=Root-Fifth, 2=Octave Bounce, 3=Syncopated Funk,
//   4=Walking Jazz, 5=808 Glide, 6=Pedal
// - Kick-Lock reale via trigger:kick opzionale o maschera cassa dello stile
// - Approach Note automatica verso ctx.nextChordRoot al cambio accordo
// - Griglia 16 step con grado modificabile e Pin Lock per step
// ============================================================================
class BuddyBassistNode : public BuddyBandPlayerBase
{
public:
    static constexpr int kNumSteps = 16;

    // 0=Rest, 1=Root, 2=5th, 3=Octave(+12), 4=3rd, 5=7th, 6=ApproachToNext
    BuddyBassistNode()
    {
        for (int s = 0; s < kNumSteps; ++s)
        {
            stepDegrees[static_cast<size_t>(s)].store(0, std::memory_order_relaxed);
            stepMidiNotes[static_cast<size_t>(s)].store(-1, std::memory_order_relaxed);
        }
        onStyleSwitched(0);
        rebuildPattern();
    }

    void reset(double sampleRate) noexcept override
    {
        sr = std::max(8000.0, sampleRate);
        clock.reset(sr);
        midiQueue.clear();
        activeNote.store(-1, std::memory_order_release);
        gateActive.store(false, std::memory_order_release);
        externalKickMask.store(0u, std::memory_order_release);
        rebuildPattern();
    }

    // Riceve trigger:kick opzionale da Drummer / Sequencer per Kick-Lock reale!
    void trigger(int voiceIndex, float /*velocity*/) noexcept override
    {
        if (voiceIndex == 99 || isTriggerResetMode())
        {
            rewindTransport();
            return;
        }
        const int cur = juce::jlimit(0, kNumSteps - 1, clock.currentStep);
        const uint16_t prev = externalKickMask.load(std::memory_order_acquire);
        const uint16_t updated = static_cast<uint16_t>(prev | (1u << cur));
        externalKickMask.store(updated, std::memory_order_release);
        hasExternalKick.store(true, std::memory_order_release);
        if (prev != updated)
            patternDirty.store(true, std::memory_order_release);
    }

    void cycleStepDegree(int step) noexcept
    {
        if (step < 0 || step >= kNumSteps) return;
        const int nextDeg = (stepDegrees[static_cast<size_t>(step)].load(std::memory_order_acquire) + 1) % 7;
        stepDegrees[static_cast<size_t>(step)].store(nextDeg, std::memory_order_release);
        const uint16_t bit = static_cast<uint16_t>(1u << step);
        stepLockMask.store(static_cast<uint16_t>(stepLockMask.load(std::memory_order_acquire) | bit), std::memory_order_release);
        changedStepMask.store(static_cast<uint32_t>(bit), std::memory_order_release);
        uiChangeRevision.fetch_add(1u, std::memory_order_acq_rel);
        lastChangeReason.store(4, std::memory_order_release);
        rebuildMidiArrayOnly();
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
        hasExternalKick.store(false, std::memory_order_release);
        externalKickMask.store(0u, std::memory_order_release);
        markConfigChanged(5);
    }

    void allNotesOffPanic() noexcept override
    {
        midiQueue.flushAllActiveToNoteOff();
        const int cur = activeNote.exchange(-1, std::memory_order_acq_rel);
        if (cur >= 0)
            midiQueue.schedule(0, cur, 0.0f, false);
        gateActive.store(false, std::memory_order_release);
    }

    void setParameter(const juce::String& paramKey, float normalizedValue) override
    {
        const float v = juce::jlimit(0.0f, 1.0f, normalizedValue);
        if (paramKey == "line_style" || paramKey == "technique")
        {
            const int m = (normalizedValue > 1.0f) ? juce::jlimit(0, 6, juce::roundToInt(normalizedValue))
                                                   : juce::jlimit(0, 6, juce::roundToInt(v * 6.0f));
            lineStyleParam.store(m, std::memory_order_release);
            markConfigChanged(20);
        }
        else if (paramKey == "kick_lock")
        {
            kickLockParam.store(v, std::memory_order_release);
            markConfigChanged(21);
        }
        else if (paramKey == "density")
        {
            densityParam.store(v, std::memory_order_release);
            markConfigChanged(22);
        }
        else if (paramKey == "approach")
        {
            const int a = (normalizedValue > 1.0f) ? juce::jlimit(0, 3, juce::roundToInt(normalizedValue))
                                                   : juce::jlimit(0, 3, juce::roundToInt(v * 3.0f));
            approachParam.store(a, std::memory_order_release);
            markConfigChanged(23);
        }
        else if (paramKey == "octave")
        {
            const int o = (normalizedValue >= 1.0f && normalizedValue <= 3.0f)
                ? juce::roundToInt(normalizedValue)
                : (1 + juce::roundToInt(v * 2.0f));
            octaveParam.store(juce::jlimit(1, 3, o), std::memory_order_release);
            markConfigChanged(24);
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
        const int note = stepMidiNotes[static_cast<size_t>(firedStep)].load(std::memory_order_acquire);

        if (note >= 0)
        {
            const int prevNote = activeNote.exchange(note, std::memory_order_acq_rel);
            if (prevNote >= 0)
            {
                midiQueue.cancelDelayedNoteOff(prevNote);
                midiQueue.schedule(0, prevNote, 0.0f, false);
            }

            const float stepSec = 60.0f / (std::max(30.0f, effBpm) * 4.0f);
            const bool isLong = (lineStyleParam.load(std::memory_order_acquire) == 5 || lineStyleParam.load(std::memory_order_acquire) == 6);
            const int gateSamples = static_cast<int>(sr * stepSec * (isLong ? 1.85f : 0.85f));
            const float eng = followStyle.load(std::memory_order_acquire) ? ctxEnergy.load(std::memory_order_acquire) : 0.65f;
            const float vel = juce::jlimit(0.35f, 1.0f, 0.65f + eng * 0.30f + ((firedStep % 4 == 0) ? 0.08f : 0.0f));

            midiQueue.schedule(0, note, vel, true);
            midiQueue.schedule(gateSamples, note, 0.0f, false);
            gateActive.store(true, std::memory_order_release);
            pitchCv.store(juce::jlimit(0.0f, 1.0f, static_cast<float>(note - 24) / 48.0f), std::memory_order_release);
        }
    }

    float getModulationValue(const juce::String& /*pinId*/) const noexcept override
    {
        return pitchCv.load(std::memory_order_acquire);
    }

    int getStepDegree(int step) const noexcept
    {
        if (step < 0 || step >= kNumSteps) return 0;
        return stepDegrees[static_cast<size_t>(step)].load(std::memory_order_relaxed);
    }
    int getStepMidi(int step) const noexcept
    {
        if (step < 0 || step >= kNumSteps) return -1;
        return stepMidiNotes[static_cast<size_t>(step)].load(std::memory_order_relaxed);
    }
    bool isStepLocked(int step) const noexcept
    {
        if (step < 0 || step >= kNumSteps) return false;
        return (stepLockMask.load(std::memory_order_relaxed) & (1u << step)) != 0u;
    }
    uint16_t getStepLockMask() const noexcept { return stepLockMask.load(std::memory_order_relaxed); }
    int getLineStyle() const noexcept { return lineStyleParam.load(std::memory_order_relaxed); }
    float getKickLock() const noexcept { return kickLockParam.load(std::memory_order_relaxed); }
    float getDensity() const noexcept { return densityParam.load(std::memory_order_relaxed); }
    int getApproachMode() const noexcept { return approachParam.load(std::memory_order_relaxed); }
    int getOctave() const noexcept { return octaveParam.load(std::memory_order_relaxed); }

    std::array<int, kNumSteps> getStepDegreesSnapshot() const noexcept
    {
        std::array<int, kNumSteps> out {};
        for (int i = 0; i < kNumSteps; ++i)
            out[static_cast<size_t>(i)] = getStepDegree(i);
        return out;
    }
    void restoreUserStepsAndLocks(const std::array<int, kNumSteps>& degs, uint16_t lockMask) noexcept
    {
        stepLockMask.store(lockMask, std::memory_order_release);
        for (int i = 0; i < kNumSteps; ++i)
            if ((lockMask & (1u << i)) != 0u)
                stepDegrees[static_cast<size_t>(i)].store(juce::jlimit(0, 6, degs[static_cast<size_t>(i)]), std::memory_order_release);
        rebuildPattern();
    }

protected:
    void onStyleSwitched(int newStyleIdx) noexcept override
    {
        const auto& desc = styles::getStyleDescriptor(newStyleIdx);
        lineStyleParam.store(desc.defaultBassStyle, std::memory_order_release);
        kickLockParam.store(desc.defaultKickLock, std::memory_order_release);
        approachParam.store(desc.defaultBassApproach, std::memory_order_release);
    }

private:
    void rebuildPattern() noexcept
    {
        if (patternLocked.load(std::memory_order_acquire))
            return;

        const int sIdx = getEffectiveStyleIdx();
        const auto& desc = styles::getStyleDescriptor(sIdx);
        const int lineStyle = lineStyleParam.load(std::memory_order_acquire);
        const float dens = densityParam.load(std::memory_order_acquire);
        const float lockAmt = kickLockParam.load(std::memory_order_acquire);
        const int appMode = approachParam.load(std::memory_order_acquire);
        const uint16_t kickMask = hasExternalKick.load(std::memory_order_acquire)
            ? externalKickMask.load(std::memory_order_acquire)
            : desc.drumLevels[1].kickMask;

        const int bar = ctxBarInPhrase.load(std::memory_order_acquire);
        const int pBars = std::max(4, ctxPhraseBars.load(std::memory_order_acquire));
        const int curSlot = (bar * 4) / pBars;
        const int nextBarSlot = (((bar + 1) % pBars) * 4) / pBars;
        const bool isPreChangeBar = (curSlot != nextBarSlot) || (ctxChordRoot.load(std::memory_order_acquire) != ctxNextRoot.load(std::memory_order_acquire));

        const uint16_t locks = stepLockMask.load(std::memory_order_acquire);
        uint32_t diffBits = 0u;

        for (int s = 0; s < kNumSteps; ++s)
        {
            const uint16_t bit = static_cast<uint16_t>(1u << s);
            if ((locks & bit) != 0u)
                continue;

            int deg = 0; // Rest
            const bool isKick = (kickMask & bit) != 0u;

            switch (lineStyle)
            {
                case 0: // Root Pulse
                    if (s % 4 == 0) deg = 1;
                    else if (dens > 0.45f && s % 2 == 0) deg = 1;
                    else if (dens > 0.80f) deg = 1;
                    break;
                case 1: // Root-Fifth
                    if (s == 0 || s == 8) deg = 1;
                    else if (s == 12 && dens > 0.3f) deg = 2;
                    else if ((s == 4 || s == 6) && dens > 0.65f) deg = 2;
                    break;
                case 2: // Octave Bounce (House/Disco)
                    if (s % 4 == 0) deg = 1;
                    else if (s % 4 == 2 && dens > 0.25f) deg = 3;
                    break;
                case 3: // Syncopated Funk/Afro
                    if (s == 0) deg = 1;
                    else if (s == 3 || s == 6) deg = (dens > 0.35f) ? 1 : 0;
                    else if (s == 10) deg = (dens > 0.4f) ? 5 : 0;
                    else if (s == 14 && dens > 0.55f) deg = 3;
                    break;
                case 4: // Walking Jazz (1, 5, 9, 13 -> beat 1..4)
                    if (s == 0) deg = 1;
                    else if (s == 4) deg = 4;
                    else if (s == 8) deg = 2;
                    else if (s == 12) deg = (appMode > 0) ? 6 : 5;
                    else if (dens > 0.75f && s == 14) deg = 6;
                    break;
                case 5: // 808 Glide
                    if (s == 0 || s == 10) deg = 1;
                    else if (s == 14 && dens > 0.45f) deg = (appMode == 3) ? 3 : 6;
                    break;
                case 6: // Pedal
                default:
                    if (s == 0) deg = 1;
                    else if (s == 8 && dens > 0.6f) deg = 1;
                    break;
            }

            if (isKick && lockAmt > 0.35f && (deg == 0 || lockAmt > 0.72f))
                deg = (s == 0) ? 1 : ((lineStyle == 2 && (s % 4 == 2)) ? 3 : 1);

            if (appMode > 0 && isPreChangeBar && (s == 14 || (lineStyle == 4 && s == 12)))
                deg = 6;

            const int prev = stepDegrees[static_cast<size_t>(s)].exchange(deg, std::memory_order_acq_rel);
            if (prev != deg)
                diffBits |= static_cast<uint32_t>(bit);
        }

        if (diffBits != 0u)
        {
            changedStepMask.store(diffBits, std::memory_order_release);
            uiChangeRevision.fetch_add(1u, std::memory_order_acq_rel);
        }
        rebuildMidiArrayOnly();
    }

    void rebuildMidiArrayOnly() noexcept
    {
        const int root = ctxChordRoot.load(std::memory_order_acquire);
        const int type = ctxChordType.load(std::memory_order_acquire);
        const int nextRoot = ctxNextRoot.load(std::memory_order_acquire);
        const int key = ctxKeyRoot.load(std::memory_order_acquire);
        const int sc = ctxScaleIdx.load(std::memory_order_acquire);
        const int oct = octaveParam.load(std::memory_order_acquire);
        const int baseMidi = (oct + 1) * 12 + root;
        const auto appMode = static_cast<theory::BassApproachMode>(approachParam.load(std::memory_order_acquire));

        std::array<int, 5> ivs {};
        theory::getChordIntervals(type, ivs);

        for (int s = 0; s < kNumSteps; ++s)
        {
            const int deg = stepDegrees[static_cast<size_t>(s)].load(std::memory_order_acquire);
            int note = -1;
            switch (deg)
            {
                case 1: note = baseMidi; break;
                case 2: note = baseMidi + ivs[2]; break;
                case 3: note = baseMidi + 12; break;
                case 4: note = baseMidi + ivs[1]; break;
                case 5: note = baseMidi + ((type == 0 || type == 3) ? 11 : 10); break;
                case 6: note = theory::computeBassApproachNote(root, nextRoot, key, sc, oct, appMode); break;
                case 0:
                default: note = -1; break;
            }
            if (note >= 0)
                note = theory::clampMidi(note, 28, 64);
            stepMidiNotes[static_cast<size_t>(s)].store(note, std::memory_order_release);
        }
    }

    std::atomic<int> lineStyleParam { 0 };
    std::atomic<float> kickLockParam { 0.70f };
    std::atomic<float> densityParam { 0.55f };
    std::atomic<int> approachParam { 1 };
    std::atomic<int> octaveParam { 2 };

    std::atomic<bool> hasExternalKick { false };
    std::atomic<uint16_t> externalKickMask { 0u };
    std::atomic<uint16_t> stepLockMask { 0u };
    std::array<std::atomic<int>, kNumSteps> stepDegrees {};
    std::array<std::atomic<int>, kNumSteps> stepMidiNotes {};

    std::atomic<int> activeNote { -1 };
    std::atomic<bool> gateActive { false };
    std::atomic<float> pitchCv { 0.35f };
};

} // namespace mimo::dsp
