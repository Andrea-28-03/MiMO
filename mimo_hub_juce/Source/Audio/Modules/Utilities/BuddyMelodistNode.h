#pragma once

#include "BuddyBandBase.h"

namespace mimo::dsp
{

// ============================================================================
// BuddyMelodistNode ("buddy-melody") — Compositore di Melodie & Hook
// - 5 contorni: 0=Arco, 1=Ascendente, 2=Discendente, 3=Onda, 4=Call&Response
// - Struttura a frasi A - A' - B - A su 4 battute
// - Legge di gravita tonale (tempi forti sull'accordo, compensazione dei salti)
// - Respiro (spazio tra le note) + DejaVu (coerenza motivo)
// - Storico 5 idee (< NUOVA >) + Mini Piano Roll 16 step editabile + Pin Lock
// ============================================================================
class BuddyMelodistNode : public BuddyBandPlayerBase
{
public:
    static constexpr int kNumSteps = 16;
    static constexpr int kHistoryCap = 5;

    BuddyMelodistNode()
    {
        for (int s = 0; s < kNumSteps; ++s)
        {
            stepMidi[static_cast<size_t>(s)].store(-1, std::memory_order_relaxed);
            stepRole[static_cast<size_t>(s)].store(0, std::memory_order_relaxed); // 0=Rest, 1=ChordTone, 2=ScaleTone, 3=Tension/Passing
        }
        stepUserOffsets.fill(0);
        static constexpr uint32_t kInitSeeds[kHistoryCap] = { 101u, 207u, 319u, 443u, 587u };
        for (int i = 0; i < kHistoryCap; ++i)
            historySeeds[static_cast<size_t>(i)].store(kInitSeeds[i], std::memory_order_relaxed);
        onStyleSwitched(0);
        rebuildPattern();
    }

    void reset(double sampleRate) noexcept override
    {
        sr = std::max(8000.0, sampleRate);
        clock.reset(sr);
        midiQueue.clear();
        const int cur = activeNote.exchange(-1, std::memory_order_acq_rel);
        if (cur >= 0) midiQueue.schedule(0, cur, 0.0f, false);
        rebuildPattern();
    }

    void trigger(int voiceIndex, float /*velocity*/) noexcept override
    {
        if (voiceIndex == 99 || isTriggerResetMode())
        {
            rewindTransport();
            return;
        }
        generateNewIdea();
    }

    void generateNewIdea() noexcept
    {
        const int nextPos = (historyIdx.load(std::memory_order_acquire) + 1) % kHistoryCap;
        const uint32_t nextSeed = localSeedCounter.fetch_add(137u, std::memory_order_acq_rel) * 2654435761u + 97u;
        historySeeds[static_cast<size_t>(nextPos)].store(nextSeed, std::memory_order_release);
        historyIdx.store(nextPos, std::memory_order_release);
        markConfigChanged(55);
    }

    void prevIdea() noexcept
    {
        const int cur = historyIdx.load(std::memory_order_acquire);
        historyIdx.store((cur + kHistoryCap - 1) % kHistoryCap, std::memory_order_release);
        markConfigChanged(56);
    }

    void nextIdea() noexcept
    {
        const int cur = historyIdx.load(std::memory_order_acquire);
        historyIdx.store((cur + 1) % kHistoryCap, std::memory_order_release);
        markConfigChanged(57);
    }

    void nudgeStepNote(int step, int semitoneDelta) noexcept
    {
        if (step < 0 || step >= kNumSteps) return;
        const uint16_t bit = static_cast<uint16_t>(1u << step);
        const int curM = stepMidi[static_cast<size_t>(step)].load(std::memory_order_acquire);
        if (curM < 0)
        {
            const int q = theory::quantizeToScale(72 + ctxChordRoot.load(std::memory_order_acquire),
                                                  ctxKeyRoot.load(std::memory_order_acquire),
                                                  ctxScaleIdx.load(std::memory_order_acquire));
            stepMidi[static_cast<size_t>(step)].store(q, std::memory_order_release);
            stepRole[static_cast<size_t>(step)].store(2, std::memory_order_release);
        }
        else
        {
            const int shifted = theory::clampMidi(curM + semitoneDelta, 52, 92);
            const int q = theory::quantizeToScale(shifted,
                                                  ctxKeyRoot.load(std::memory_order_acquire),
                                                  ctxScaleIdx.load(std::memory_order_acquire));
            stepMidi[static_cast<size_t>(step)].store(q, std::memory_order_release);
            stepRole[static_cast<size_t>(step)].store(
                theory::isNoteInChord(q, ctxChordRoot.load(std::memory_order_acquire), ctxChordType.load(std::memory_order_acquire)) ? 1 : 2,
                std::memory_order_release);
        }
        stepLockMask.store(static_cast<uint16_t>(stepLockMask.load(std::memory_order_acquire) | bit), std::memory_order_release);
        changedStepMask.store(static_cast<uint32_t>(bit), std::memory_order_release);
        uiChangeRevision.fetch_add(1u, std::memory_order_acq_rel);
        lastChangeReason.store(4, std::memory_order_release);
    }

    void toggleStepRest(int step) noexcept
    {
        if (step < 0 || step >= kNumSteps) return;
        const uint16_t bit = static_cast<uint16_t>(1u << step);
        const int curM = stepMidi[static_cast<size_t>(step)].load(std::memory_order_acquire);
        if (curM >= 0)
        {
            stepMidi[static_cast<size_t>(step)].store(-1, std::memory_order_release);
            stepRole[static_cast<size_t>(step)].store(0, std::memory_order_release);
        }
        else
        {
            const int q = theory::quantizeToScale(72 + ctxChordRoot.load(std::memory_order_acquire),
                                                  ctxKeyRoot.load(std::memory_order_acquire),
                                                  ctxScaleIdx.load(std::memory_order_acquire));
            stepMidi[static_cast<size_t>(step)].store(q, std::memory_order_release);
            stepRole[static_cast<size_t>(step)].store(1, std::memory_order_release);
        }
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
        const int cur = activeNote.exchange(-1, std::memory_order_acq_rel);
        if (cur >= 0) midiQueue.schedule(0, cur, 0.0f, false);
    }

    void setParameter(const juce::String& paramKey, float normalizedValue) override
    {
        const float v = juce::jlimit(0.0f, 1.0f, normalizedValue);
        if (paramKey == "contour")
        {
            const int c = (normalizedValue > 1.0f) ? juce::jlimit(0, 4, juce::roundToInt(normalizedValue))
                                                   : juce::jlimit(0, 4, juce::roundToInt(v * 4.0f));
            contourParam.store(c, std::memory_order_release);
            markConfigChanged(50);
        }
        else if (paramKey == "density")
        {
            densityParam.store(v, std::memory_order_release);
            markConfigChanged(51);
        }
        else if (paramKey == "space")
        {
            spaceParam.store(v, std::memory_order_release);
            markConfigChanged(52);
        }
        else if (paramKey == "tension")
        {
            tensionParam.store(v, std::memory_order_release);
            markConfigChanged(53);
        }
        else if (paramKey == "dejavu")
        {
            dejavuParam.store(v, std::memory_order_release);
            markConfigChanged(54);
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
        const int note = stepMidi[static_cast<size_t>(firedStep)].load(std::memory_order_acquire);
        if (note < 0)
            return;

        const int prev = activeNote.exchange(note, std::memory_order_acq_rel);
        if (prev >= 0)
            midiQueue.schedule(0, prev, 0.0f, false);

        const float stepSec = 60.0f / (std::max(30.0f, effBpm) * 4.0f);
        const float gateSteps = 1.15f + spaceParam.load(std::memory_order_acquire) * 1.35f;
        const int gateSamples = static_cast<int>(sr * stepSec * gateSteps);
        const float eng = followStyle.load(std::memory_order_acquire) ? ctxEnergy.load(std::memory_order_acquire) : 0.65f;
        const int role = stepRole[static_cast<size_t>(firedStep)].load(std::memory_order_acquire);
        const float vel = juce::jlimit(0.32f, 1.0f, 0.58f + eng * 0.28f + (role == 1 ? 0.08f : 0.0f));

        midiQueue.schedule(0, note, vel, true);
        midiQueue.schedule(gateSamples, note, 0.0f, false);
        pitchCv.store(juce::jlimit(0.0f, 1.0f, static_cast<float>(note - 48) / 48.0f), std::memory_order_release);
    }

    float getModulationValue(const juce::String& /*pinId*/) const noexcept override
    {
        return pitchCv.load(std::memory_order_acquire);
    }

    int getStepMidi(int step) const noexcept
    {
        return (step >= 0 && step < kNumSteps) ? stepMidi[static_cast<size_t>(step)].load(std::memory_order_relaxed) : -1;
    }
    int getStepRole(int step) const noexcept
    {
        return (step >= 0 && step < kNumSteps) ? stepRole[static_cast<size_t>(step)].load(std::memory_order_relaxed) : 0;
    }
    bool isStepLocked(int step) const noexcept
    {
        return (step >= 0 && step < kNumSteps) && ((stepLockMask.load(std::memory_order_relaxed) & (1u << step)) != 0u);
    }
    int getContour() const noexcept { return contourParam.load(std::memory_order_relaxed); }
    float getDensity() const noexcept { return densityParam.load(std::memory_order_relaxed); }
    float getSpace() const noexcept { return spaceParam.load(std::memory_order_relaxed); }
    float getTension() const noexcept { return tensionParam.load(std::memory_order_relaxed); }
    float getDejaVu() const noexcept { return dejavuParam.load(std::memory_order_relaxed); }
    int getIdeaSlot() const noexcept { return historyIdx.load(std::memory_order_relaxed); }

    std::array<int, kNumSteps> getStepMidiSnapshot() const noexcept
    {
        std::array<int, kNumSteps> out {};
        for (int s = 0; s < kNumSteps; ++s) out[static_cast<size_t>(s)] = getStepMidi(s);
        return out;
    }
    uint16_t getStepLockMask() const noexcept { return stepLockMask.load(std::memory_order_relaxed); }
    void restoreUserStepsAndLocks(const std::array<int, kNumSteps>& notes, uint16_t lockMask) noexcept
    {
        stepLockMask.store(lockMask, std::memory_order_release);
        for (int s = 0; s < kNumSteps; ++s)
        {
            if ((lockMask & (1u << s)) != 0u)
            {
                const int m = notes[static_cast<size_t>(s)];
                stepMidi[static_cast<size_t>(s)].store(m, std::memory_order_release);
                stepRole[static_cast<size_t>(s)].store(m >= 0 ? 2 : 0, std::memory_order_release);
            }
        }
        rebuildPattern();
    }

protected:
    void onStyleSwitched(int newStyleIdx) noexcept override
    {
        const auto& desc = styles::getStyleDescriptor(newStyleIdx);
        contourParam.store(desc.defaultMelodyContour, std::memory_order_release);
        densityParam.store(desc.defaultMelodyDensity, std::memory_order_release);
        spaceParam.store(desc.defaultMelodySpace, std::memory_order_release);
        tensionParam.store(desc.defaultMelodyTension, std::memory_order_release);
    }

private:
    void rebuildPattern() noexcept
    {
        if (patternLocked.load(std::memory_order_acquire))
            return;

        const uint32_t ideaSeed = historySeeds[static_cast<size_t>(historyIdx.load(std::memory_order_acquire))].load(std::memory_order_acquire)
                                ^ ctxSeed.load(std::memory_order_acquire);
        const int keyRoot = ctxKeyRoot.load(std::memory_order_acquire);
        const int scaleIdx = ctxScaleIdx.load(std::memory_order_acquire);
        const int chordRoot = ctxChordRoot.load(std::memory_order_acquire);
        const int chordType = ctxChordType.load(std::memory_order_acquire);
        const int bar = ctxBarInPhrase.load(std::memory_order_acquire);

        const int contour = contourParam.load(std::memory_order_acquire);
        const float dens = densityParam.load(std::memory_order_acquire);
        const float space = spaceParam.load(std::memory_order_acquire);
        const float tens = tensionParam.load(std::memory_order_acquire);
        const float djv = dejavuParam.load(std::memory_order_acquire);

        // Struttura frase A - A' - B - A sulle battute
        const int phrasePart = bar % 4; // 0=A, 1=A', 2=B, 3=A
        const float mutProb = (phrasePart == 0 || phrasePart == 3) ? (1.0f - djv) * 0.25f : (phrasePart == 2 ? (0.45f * (1.0f - djv * 0.5f)) : 0.20f);

        const uint16_t locks = stepLockMask.load(std::memory_order_acquire);
        uint32_t diffBits = 0u;
        int prevMidi = theory::quantizeToScale(72 + chordRoot, keyRoot, scaleIdx);

        for (int s = 0; s < kNumSteps; ++s)
        {
            const uint16_t bit = static_cast<uint16_t>(1u << s);
            if ((locks & bit) != 0u)
            {
                const int m = stepMidi[static_cast<size_t>(s)].load(std::memory_order_acquire);
                if (m >= 0) prevMidi = m;
                continue;
            }

            // Respiro fisiologico: piu' probabile lasciare pause sugli ultimi step di ogni semifrase (6..7, 13..15)
            const bool isCadenceRest = (s == 7 || s == 14 || s == 15) && (space > 0.28f);
            const float stepHash = buddyHash01(ideaSeed, s, 11);
            const float barHash  = buddyHash01(ideaSeed ^ static_cast<uint32_t>(phrasePart * 313u), s, 19);
            const float activeR  = (barHash < mutProb) ? barHash : stepHash;

            // Tempi forti (0, 4, 8, 12) e ottavi (2, 6, 10) hanno probabilita' ritmica maggiore
            const float metricBias = (s % 4 == 0) ? 0.32f : ((s % 2 == 0) ? 0.14f : -0.10f);
            const float hitThresh = dens * 0.85f + metricBias - space * 0.35f;

            if (isCadenceRest || activeR > hitThresh)
            {
                const int prev = stepMidi[static_cast<size_t>(s)].exchange(-1, std::memory_order_acq_rel);
                stepRole[static_cast<size_t>(s)].store(0, std::memory_order_release);
                if (prev != -1) diffBits |= static_cast<uint32_t>(bit);
                continue;
            }

            // Contorno altezza 0..1 lungo la battuta
            const float u = static_cast<float>(s) / 15.0f;
            float targetNorm = 0.5f;
            switch (contour)
            {
                case 0: targetNorm = std::sin(u * juce::MathConstants<float>::pi); break; // Arco
                case 1: targetNorm = u; break; // Ascendente
                case 2: targetNorm = 1.0f - u; break; // Discendente
                case 3: targetNorm = 0.5f + 0.45f * std::sin(u * juce::MathConstants<float>::twoPi * 1.5f); break; // Onda
                case 4:
                default:
                    targetNorm = (s < 8) ? (0.35f + u * 0.8f) : (0.75f - (u - 0.5f) * 0.9f); // Call & Response
                    break;
            }
            if (phrasePart == 2) // Sezione B sale leggermente di registro
                targetNorm = juce::jlimit(0.0f, 1.0f, targetNorm + 0.22f);

            const int degOffset = juce::roundToInt((targetNorm - 0.3f) * 8.0f + (activeR - 0.5f) * 3.0f);
            int candidate = theory::getScaleDegreeMidi(keyRoot, scaleIdx, degOffset, 4);

            // Legge di gravita tonale: sui beat forti preferisci note dell'accordo
            const bool isStrongBeat = (s % 4 == 0) || (s % 8 == 0);
            int role = theory::isNoteInChord(candidate, chordRoot, chordType) ? 1 : 2;
            if (isStrongBeat && role != 1 && activeR > tens * 0.75f)
            {
                // Aggancia alla nota dell'accordo piu' vicina
                std::array<int, 5> ivs {};
                const int cnt = theory::getChordIntervals(chordType, ivs);
                int bestNote = 60 + chordRoot;
                int bestDist = 99;
                for (int oct = 3; oct <= 5; ++oct)
                {
                    for (int k = 0; k < cnt; ++k)
                    {
                        const int cNote = (oct + 1) * 12 + chordRoot + ivs[static_cast<size_t>(k)];
                        const int dist = std::abs(cNote - candidate);
                        if (dist < bestDist) { bestDist = dist; bestNote = cNote; }
                    }
                }
                candidate = theory::clampMidi(bestNote, 56, 86);
                role = 1;
            }
            else if (role != 1 && tens > 0.65f && (s % 2 == 1) && buddyHash01(ideaSeed, s, 29) < 0.35f)
            {
                // Nota cromatica di passaggio / tensione stilistica sui sedicesimi deboli
                candidate = theory::clampMidi(candidate + ((s < 8) ? 1 : -1), 56, 86);
                role = 3;
            }

            // Legge di compensazione dei salti (> 5 semitoni -> riavvicina)
            if (std::abs(candidate - prevMidi) > 7 && s > 0)
                candidate = theory::quantizeToScale((prevMidi + candidate) / 2, keyRoot, scaleIdx);

            candidate = theory::clampMidi(candidate, 55, 88);
            prevMidi = candidate;

            const int prev = stepMidi[static_cast<size_t>(s)].exchange(candidate, std::memory_order_acq_rel);
            stepRole[static_cast<size_t>(s)].store(role, std::memory_order_release);
            if (prev != candidate) diffBits |= static_cast<uint32_t>(bit);
        }

        if (diffBits != 0u)
        {
            changedStepMask.store(diffBits, std::memory_order_release);
            uiChangeRevision.fetch_add(1u, std::memory_order_acq_rel);
        }
    }

    std::atomic<int> contourParam { 0 };
    std::atomic<float> densityParam { 0.48f };
    std::atomic<float> spaceParam { 0.35f };
    std::atomic<float> tensionParam { 0.28f };
    std::atomic<float> dejavuParam { 0.72f };

    std::array<std::atomic<uint32_t>, kHistoryCap> historySeeds {};
    std::atomic<int> historyIdx { 0 };
    std::atomic<uint32_t> localSeedCounter { 1u };

    std::atomic<uint16_t> stepLockMask { 0u };
    std::array<std::atomic<int>, kNumSteps> stepMidi {};
    std::array<std::atomic<int>, kNumSteps> stepRole {};
    std::array<int, kNumSteps> stepUserOffsets {};
    std::atomic<int> activeNote { -1 };
    std::atomic<float> pitchCv { 0.5f };
};

} // namespace mimo::dsp
