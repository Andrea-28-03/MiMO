#pragma once

#include "../../NodeAudioProcessor.h"
#include "BuddyChordNode.h"
#include <array>
#include <atomic>
#include <cmath>
#include <algorithm>

namespace mimo::dsp
{

/**
 * HarmonicDirectorNode (Fase 14.5 - Helio Workstation Harmonic Intelligence & Scale Awareness)
 * - Traccia una memoria melodica scorrevole (ring buffer 32 note + istogramma pitch-class decaduto)
 * - Rileva in tempo reale Tonalita + Scala piu consonante tra 12 toniche x 7 scale modali (Krumhansl-Schmuckler)
 * - Calcola e suggerisce i 4 accordi diatonici/modali piu consonanti per la melodia corrente
 * - Emette sync:chord (Quadrato Verde), midi:out (Pentagono Lilla), trigger:out (Rombo Arancio),
 *   mod:out (CV quantizzato in scala) e mod:tension (indice di tensione armonica 0..1)
 * Zero allocazioni e zero mutex nel callback audio real-time.
 */
class HarmonicDirectorNode : public mimo::audio::NodeAudioProcessor
{
public:
    struct ChordSuggestion
    {
        int root = 0;          // 0..11 (C..B)
        int chordType = 0;     // 0..7 (Maj, Min, 7, Maj7, Min7, Sus4, Dim, Aug)
        int degreeIdx = 0;     // 0..7 (I..VII + V/V)
        int scorePct = 80;     // 0..100% consonanza con memoria melodica
    };

    HarmonicDirectorNode()
    {
        reset(48000.0);
    }

    void reset(double newSampleRate) noexcept override
    {
        sr = std::max(8000.0, newSampleRate);
        recentNotes.fill(-1);
        recentWriteIdx = 0;
        pitchWeights.fill(0.0f);
        // Peso iniziale neutro su C Maggiore per risposta immediata anche a memoria vuota
        pitchWeights[0] = 1.0f;
        pitchWeights[4] = 0.65f;
        pitchWeights[7] = 0.75f;

        activeRoot.store(0);
        activeScaleIdx.store(0);
        chordRoot.store(0);
        chordType.store(0);
        lastInputMidi.store(60);
        lastQuantizedMidi.store(60);
        quantizedCv.store(0.5f);
        harmonicTension.store(0.0f);
        confidencePct.store(88);
        lastEmittedCount.store(0);
        autoGateSamplesRemaining = 0;
        midiEmitDirty.store(false);
        midiReleasePending.store(false);
        triggerOutPending.store(false);
        chordSyncDirty.store(false);

        recomputeHarmonyLocked(false);
    }

    void processBlock(float* /*left*/, float* /*right*/, int numSamples) noexcept override
    {
        if (numSamples <= 0 || autoGateSamplesRemaining <= 0)
            return;

        autoGateSamplesRemaining -= numSamples;
        if (autoGateSamplesRemaining <= 0)
        {
            autoGateSamplesRemaining = 0;
            midiReleasePending.store(true, std::memory_order_release);
        }
    }

    // Riceve note MIDI in ingresso (da Tastiera MIDI, Marbles, Stochas, Piano Roll, Step Seq)
    void triggerMidiNote(int midiNote, float velocity) noexcept override
    {
        const int clamped = juce::jlimit(0, 127, midiNote);
        lastInputMidi.store(clamped, std::memory_order_release);
        lastInputVel = juce::jlimit(0.15f, 1.0f, velocity);

        recordPitchClass(clamped % 12, lastInputVel);

        // Quantizza la nota in scala in base al parametro Attrazione (quant)
        const int qMidi = quantizeMidiNoteToActiveScale(clamped, quantAmount.load());
        lastQuantizedMidi.store(qMidi, std::memory_order_release);
        quantizedCv.store(juce::jlimit(0.0f, 1.0f, static_cast<float>(qMidi - 36) / 48.0f), std::memory_order_release);

        // Calcola tensione armonica rispetto all'accordo attivo
        computeTensionForPitchClass(qMidi % 12);

        // Emette nota quantizzata verso midi:out se PASS attivo, oppure armonizza con l'accordo attivo
        if (emitMelodyPassThrough.load())
        {
            emittedNotes[0].store(qMidi, std::memory_order_release);
            lastEmittedCount.store(1, std::memory_order_release);
            midiEmitDirty.store(true, std::memory_order_release);
            triggerOutPending.store(true, std::memory_order_release);
        }
        else
        {
            emitActiveChordToMidi(lastInputVel);
        }
    }

    void releaseMidiNote(int /*midiNote*/) noexcept override
    {
        midiReleasePending.store(true, std::memory_order_release);
    }

    // Riceve impulsi trigger:in (STP = emette accordo suggerito #1 / armonizza, RST = pulisce memoria melodica)
    void trigger(int subVoice, float velocity) noexcept override
    {
        if (subVoice == 99 || isTriggerResetMode())
        {
            clearMelodicMemory();
            return;
        }
        emitActiveChordToMidi(juce::jlimit(0.25f, 1.0f, velocity));
    }

    // Riceve accordo da pin sync:chord esterno (es. Buddy Accordo o Phrase-Seq)
    void setChord(int rootNote, int typeIdx) override
    {
        const int r = (rootNote % 12 + 12) % 12;
        const int t = juce::jlimit(0, 7, typeIdx);
        mimo::audio::NodeAudioProcessor::setChord(r, t);
        activeRoot.store(r, std::memory_order_release);
        // Adatta la scala modale se l'accordo e' minore / settima / blues
        if (t == 1 || t == 4 || t == 6)
            activeScaleIdx.store(1, std::memory_order_release);
        else if (t == 2)
            activeScaleIdx.store(3, std::memory_order_release);
        else if (t == 5)
            activeScaleIdx.store(4, std::memory_order_release);
        else
            activeScaleIdx.store(0, std::memory_order_release);

        updateBitmasksAndSuggestions(r, activeScaleIdx.load(), r, t);
    }

    void setParameter(const juce::String& paramKey, float normalizedValue) override
    {
        const float v = juce::jlimit(0.0f, 1.0f, normalizedValue);
        if (paramKey == "sens" || paramKey == "memory")
        {
            memoryDecay.store(0.60f + v * 0.36f, std::memory_order_release);
        }
        else if (paramKey == "harm" || paramKey == "voicing")
        {
            const int vMode = juce::jlimit(0, 3, juce::roundToInt(v * 3.0f));
            voicingMode.store(vMode, std::memory_order_release);
        }
        else if (paramKey == "quant" || paramKey == "attract")
        {
            quantAmount.store(v, std::memory_order_release);
        }
        else if (paramKey == "mod:in" || paramKey == "in" || paramKey == "pitch" || paramKey == "cv:pitch")
        {
            const int rawMidi = 36 + juce::roundToInt(v * 48.0f);
            const int prevRaw = lastCvRawMidi;
            lastCvRawMidi = rawMidi;
            const int qMidi = quantizeMidiNoteToActiveScale(rawMidi, quantAmount.load());
            lastQuantizedMidi.store(qMidi, std::memory_order_release);
            quantizedCv.store(juce::jlimit(0.0f, 1.0f, static_cast<float>(qMidi - 36) / 48.0f), std::memory_order_release);
            if (rawMidi != prevRaw)
            {
                recordPitchClass(qMidi % 12, 0.75f);
                computeTensionForPitchClass(qMidi % 12);
                triggerOutPending.store(true, std::memory_order_release);
                if (emitMelodyPassThrough.load())
                {
                    emittedNotes[0].store(qMidi, std::memory_order_release);
                    lastEmittedCount.store(1, std::memory_order_release);
                    autoGateSamplesRemaining = static_cast<int>(sr * 0.25);
                    midiEmitDirty.store(true, std::memory_order_release);
                }
            }
        }
    }

    float getModulationValue(const juce::String& pinId) const noexcept override
    {
        if (pinId == "mod:tension" || pinId == "tension")
            return harmonicTension.load(std::memory_order_acquire);
        return quantizedCv.load(std::memory_order_acquire);
    }

    // ---- Interazioni UI / Controlli su Card ----
    void setAutoKeyMode(bool enabled) noexcept
    {
        autoKeyMode.store(enabled, std::memory_order_release);
        if (enabled)
            recomputeHarmonyLocked(true);
    }
    bool isAutoKeyMode() const noexcept { return autoKeyMode.load(std::memory_order_acquire); }

    void setMelodyPassThrough(bool enabled) noexcept
    {
        emitMelodyPassThrough.store(enabled, std::memory_order_release);
    }
    bool isMelodyPassThrough() const noexcept { return emitMelodyPassThrough.load(std::memory_order_acquire); }

    void stepManualScale(int delta) noexcept
    {
        autoKeyMode.store(false, std::memory_order_release);
        const int next = (activeScaleIdx.load(std::memory_order_acquire) + delta % 7 + 7) % 7;
        activeScaleIdx.store(next, std::memory_order_release);
        updateBitmasksAndSuggestions(activeRoot.load(), next, chordRoot.load(), chordType.load());
    }

    void stepManualRoot(int delta) noexcept
    {
        autoKeyMode.store(false, std::memory_order_release);
        const int nextR = (activeRoot.load(std::memory_order_acquire) + delta % 12 + 12) % 12;
        activeRoot.store(nextR, std::memory_order_release);
        chordRoot.store(nextR, std::memory_order_release);
        updateBitmasksAndSuggestions(nextR, activeScaleIdx.load(), nextR, chordType.load());
        chordSyncDirty.store(true, std::memory_order_release);
    }

    void auditionPitchClass(int pitchClass) noexcept
    {
        const int pc = (pitchClass % 12 + 12) % 12;
        const int midiNote = 60 + pc;
        recordPitchClass(pc, 0.95f);
        lastInputMidi.store(midiNote, std::memory_order_release);
        const int qMidi = quantizeMidiNoteToActiveScale(midiNote, quantAmount.load());
        lastQuantizedMidi.store(qMidi, std::memory_order_release);
        quantizedCv.store(juce::jlimit(0.0f, 1.0f, static_cast<float>(qMidi - 36) / 48.0f), std::memory_order_release);
        computeTensionForPitchClass(qMidi % 12);

        emittedNotes[0].store(qMidi, std::memory_order_release);
        lastEmittedCount.store(1, std::memory_order_release);
        autoGateSamplesRemaining = static_cast<int>(sr * 0.35);
        midiEmitDirty.store(true, std::memory_order_release);
        triggerOutPending.store(true, std::memory_order_release);
    }

    void applySuggestionAndEmit(int suggestionIdx) noexcept
    {
        if (suggestionIdx < 0 || suggestionIdx >= 4)
            return;
        const auto s = getSuggestion(suggestionIdx);
        chordRoot.store(s.root, std::memory_order_release);
        chordType.store(s.chordType, std::memory_order_release);
        // Mantieni root/scale coerenza se in Auto Key
        updateChordBitmask(s.root, s.chordType);
        chordSyncDirty.store(true, std::memory_order_release);
        emitActiveChordToMidi(0.88f);
    }

    void clearMelodicMemory() noexcept
    {
        recentNotes.fill(-1);
        pitchWeights.fill(0.0f);
        const int r = activeRoot.load(std::memory_order_acquire);
        pitchWeights[static_cast<size_t>(r)] = 1.0f;
        pitchWeights[static_cast<size_t>((r + 7) % 12)] = 0.65f;
        updateBitmasksAndSuggestions(r, activeScaleIdx.load(), chordRoot.load(), chordType.load());
    }

    // ---- AudioEngine Real-time Polling (Lock-Free) ----
    bool pullMidiEmit(int outNotes[4], int& outCount) noexcept
    {
        if (!midiEmitDirty.exchange(false, std::memory_order_acq_rel))
            return false;
        outCount = juce::jlimit(0, 4, lastEmittedCount.load(std::memory_order_acquire));
        for (int i = 0; i < outCount; ++i)
            outNotes[i] = emittedNotes[static_cast<size_t>(i)].load(std::memory_order_acquire);
        return outCount > 0;
    }

    bool pullMidiRelease() noexcept { return midiReleasePending.exchange(false, std::memory_order_acq_rel); }
    bool pullTriggerOut() noexcept { return triggerOutPending.exchange(false, std::memory_order_acq_rel); }

    bool pullChordSync(int& outRoot, int& outType) noexcept
    {
        if (!chordSyncDirty.exchange(false, std::memory_order_acq_rel))
            return false;
        outRoot = chordRoot.load(std::memory_order_acquire);
        outType = chordType.load(std::memory_order_acquire);
        return true;
    }

    // ---- Lock-Free UI Readouts ----
    int getActiveRoot() const noexcept { return activeRoot.load(std::memory_order_acquire); }
    int getActiveScaleIdx() const noexcept { return activeScaleIdx.load(std::memory_order_acquire); }
    int getConfidencePct() const noexcept { return confidencePct.load(std::memory_order_acquire); }
    int getLastInputPitchClass() const noexcept { return lastInputMidi.load(std::memory_order_acquire) % 12; }
    uint16_t getScaleMask() const noexcept { return scaleMaskBits.load(std::memory_order_acquire); }
    uint16_t getChordMask() const noexcept { return chordMaskBits.load(std::memory_order_acquire); }
    float getHarmonicTension() const noexcept { return harmonicTension.load(std::memory_order_acquire); }
    float getPitchHeat(int pc) const noexcept
    {
        if (pc < 0 || pc >= 12) return 0.0f;
        return atomicPitchHeat[static_cast<size_t>(pc)].load(std::memory_order_acquire);
    }

    ChordSuggestion getSuggestion(int idx) const noexcept
    {
        ChordSuggestion s;
        if (idx < 0 || idx >= 4) return s;
        const uint32_t packed = atomicSuggestions[static_cast<size_t>(idx)].load(std::memory_order_acquire);
        s.root      = static_cast<int>(packed & 0xFFu);
        s.chordType = static_cast<int>((packed >> 8) & 0xFFu);
        s.degreeIdx = static_cast<int>((packed >> 16) & 0xFFu);
        s.scorePct  = static_cast<int>((packed >> 24) & 0xFFu);
        return s;
    }

    static const char* getScaleName(int scaleIdx) noexcept
    {
        static const char* kNames[7] = { "Major", "Nat Min", "Dorian", "Mixolyd", "Pent Maj", "Pent Min", "Harm Min" };
        return kNames[juce::jlimit(0, 6, scaleIdx)];
    }

    static const char* getRomanDegreeLabel(int degreeIdx) noexcept
    {
        static const char* kDegs[8] = { "I", "II", "III", "IV", "V", "VI", "VII", "V/V" };
        return kDegs[juce::jlimit(0, 7, degreeIdx)];
    }

    static juce::String getNoteName(int pitchClass)
    {
        static const char* kNotes[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        return kNotes[(pitchClass % 12 + 12) % 12];
    }

private:
    static inline uint16_t getIntervalsMaskForScale(int scaleIdx) noexcept
    {
        static constexpr uint16_t masks[7] = {
            0b101010110101, // 0: Major      (0,2,4,5,7,9,11)
            0b010110101101, // 1: Nat Minor  (0,2,3,5,7,8,10)
            0b011010101101, // 2: Dorian     (0,2,3,5,7,9,10)
            0b011010110101, // 3: Mixolydian (0,2,4,5,7,9,10)
            0b001010010101, // 4: Pent Maj   (0,2,4,7,9)
            0b010010101001, // 5: Pent Min   (0,3,5,7,10)
            0b100110101101  // 6: Harm Minor (0,2,3,5,7,8,11)
        };
        return masks[juce::jlimit(0, 6, scaleIdx)];
    }

    static inline uint16_t getIntervalsMaskForChord(int chordTypeIdx) noexcept
    {
        // BuddyChord types: 0:Maj, 1:Min, 2:7, 3:Maj7, 4:Min7, 5:Sus4, 6:Dim, 7:Aug
        static constexpr uint16_t masks[8] = {
            (1u << 0) | (1u << 4) | (1u << 7),              // Maj
            (1u << 0) | (1u << 3) | (1u << 7),              // Min
            (1u << 0) | (1u << 4) | (1u << 7) | (1u << 10), // 7
            (1u << 0) | (1u << 4) | (1u << 7) | (1u << 11), // Maj7
            (1u << 0) | (1u << 3) | (1u << 7) | (1u << 10), // Min7
            (1u << 0) | (1u << 5) | (1u << 7),              // Sus4
            (1u << 0) | (1u << 3) | (1u << 6),              // Dim
            (1u << 0) | (1u << 4) | (1u << 8)               // Aug
        };
        return masks[juce::jlimit(0, 7, chordTypeIdx)];
    }

    void recordPitchClass(int pc, float weight) noexcept
    {
        const float decay = memoryDecay.load(std::memory_order_acquire);
        float maxW = 0.001f;
        for (int i = 0; i < 12; ++i)
        {
            pitchWeights[static_cast<size_t>(i)] *= decay;
            if (i == pc)
                pitchWeights[static_cast<size_t>(i)] += weight;
            maxW = std::max(maxW, pitchWeights[static_cast<size_t>(i)]);
        }
        recentNotes[static_cast<size_t>(recentWriteIdx)] = pc;
        recentWriteIdx = (recentWriteIdx + 1) % 32;

        for (int i = 0; i < 12; ++i)
            atomicPitchHeat[static_cast<size_t>(i)].store(
                juce::jlimit(0.0f, 1.0f, pitchWeights[static_cast<size_t>(i)] / maxW),
                std::memory_order_release);

        recomputeHarmonyLocked(autoKeyMode.load(std::memory_order_acquire));
    }

    void recomputeHarmonyLocked(bool allowKeyChange) noexcept
    {
        int bestRoot = activeRoot.load(std::memory_order_acquire);
        int bestScale = activeScaleIdx.load(std::memory_order_acquire);
        int bestConf = 78;

        if (allowKeyChange)
        {
            // Profili Krumhansl-Schmuckler semplificati (Maggiore vs Minore/Modale)
            static constexpr float majProf[12] = { 6.35f, 2.23f, 3.48f, 2.33f, 4.38f, 4.09f, 2.52f, 5.19f, 2.39f, 3.66f, 2.29f, 2.88f };
            static constexpr float minProf[12] = { 6.33f, 2.68f, 3.52f, 5.38f, 2.60f, 3.53f, 2.54f, 4.75f, 3.98f, 2.69f, 3.34f, 3.17f };

            float totalW = 0.001f;
            for (float w : pitchWeights) totalW += w;

            float bestScore = -1.0e9f;
            float secondScore = -1.0e9f;
            const int curRoot = activeRoot.load(std::memory_order_acquire);
            const int curScale = activeScaleIdx.load(std::memory_order_acquire);
            const int lastPc = lastInputMidi.load(std::memory_order_acquire) % 12;

            for (int r = 0; r < 12; ++r)
            {
                for (int sc = 0; sc < 7; ++sc)
                {
                    const uint16_t mask = getIntervalsMaskForScale(sc);
                    const bool minorish = (sc == 1 || sc == 2 || sc == 5 || sc == 6);
                    float score = 0.0f;
                    for (int pc = 0; pc < 12; ++pc)
                    {
                        const int iv = (pc - r + 12) % 12;
                        const bool inScale = (mask & (1u << iv)) != 0;
                        const float profW = minorish ? minProf[iv] : majProf[iv];
                        const float w = pitchWeights[static_cast<size_t>(pc)] / totalW;
                        score += w * (inScale ? (profW * 0.25f + 1.0f) : -1.25f);
                    }
                    // Isteresi leggera verso la tonalita attuale per evitare flickering
                    if (r == curRoot && sc == curScale) score += 0.08f;
                    if (r == lastPc) score += 0.04f;
                    // Preferisci leggermente Ionico / Eolico a parita di punteggio con pentatoniche
                    if (sc <= 1) score += 0.03f;

                    if (score > bestScore)
                    {
                        secondScore = bestScore;
                        bestScore = score;
                        bestRoot = r;
                        bestScale = sc;
                    }
                    else if (score > secondScore)
                    {
                        secondScore = score;
                    }
                }
            }
            const float margin = juce::jlimit(0.0f, 1.0f, (bestScore - secondScore) * 1.4f);
            bestConf = juce::jlimit(52, 99, juce::roundToInt(68.0f + margin * 31.0f));
        }

        const int prevRoot = activeRoot.exchange(bestRoot, std::memory_order_release);
        const int prevScale = activeScaleIdx.exchange(bestScale, std::memory_order_release);
        confidencePct.store(bestConf, std::memory_order_release);

        int cRoot = chordRoot.load(std::memory_order_acquire);
        int cType = chordType.load(std::memory_order_acquire);
        if (allowKeyChange && (prevRoot != bestRoot || prevScale != bestScale))
        {
            // Aggiorna automaticamente l'accordo sync:chord alla migliore scelta I della nuova tonalita
            cRoot = bestRoot;
            cType = (bestScale == 1 || bestScale == 2 || bestScale == 5 || bestScale == 6) ? 1 : 0;
            chordRoot.store(cRoot, std::memory_order_release);
            chordType.store(cType, std::memory_order_release);
            chordSyncDirty.store(true, std::memory_order_release);
        }

        updateBitmasksAndSuggestions(bestRoot, bestScale, cRoot, cType);
    }

    void updateChordBitmask(int cRoot, int cType) noexcept
    {
        const uint16_t raw = getIntervalsMaskForChord(cType);
        uint16_t rotated = 0;
        for (int iv = 0; iv < 12; ++iv)
            if (raw & (1u << iv))
                rotated |= static_cast<uint16_t>(1u << ((cRoot + iv) % 12));
        chordMaskBits.store(rotated, std::memory_order_release);
    }

    void updateBitmasksAndSuggestions(int keyRoot, int scaleIdx, int curChordRoot, int curChordType) noexcept
    {
        // Ruota bitmask della scala dalla tonica keyRoot
        const uint16_t rawScale = getIntervalsMaskForScale(scaleIdx);
        uint16_t absScale = 0;
        for (int iv = 0; iv < 12; ++iv)
            if (rawScale & (1u << iv))
                absScale |= static_cast<uint16_t>(1u << ((keyRoot + iv) % 12));
        scaleMaskBits.store(absScale, std::memory_order_release);
        updateChordBitmask(curChordRoot, curChordType);

        // Costruisce candidati diatonici + dominante secondaria V/V
        struct Cand { int root; int type; int deg; float score; };
        std::array<Cand, 8> cands {};
        static constexpr int majorIntervals[7] = { 0, 2, 4, 5, 7, 9, 11 };
        static constexpr int minorIntervals[7] = { 0, 2, 3, 5, 7, 8, 10 };
        static constexpr int majorChordTypes[7] = { 3, 4, 4, 3, 2, 4, 6 }; // Maj7, Min7, Min7, Maj7, 7, Min7, Dim
        static constexpr int minorChordTypes[7] = { 1, 6, 3, 1, 2, 3, 0 }; // Min, Dim, Maj7, Min, 7, Maj7, Maj

        const bool minorKey = (scaleIdx == 1 || scaleIdx == 2 || scaleIdx == 5 || scaleIdx == 6);
        const int lastPc = lastInputMidi.load(std::memory_order_acquire) % 12;
        float totalW = 0.001f;
        for (float w : pitchWeights) totalW += w;

        for (int d = 0; d < 7; ++d)
        {
            const int iv = minorKey ? minorIntervals[d] : majorIntervals[d];
            const int r = (keyRoot + iv) % 12;
            const int t = minorKey ? minorChordTypes[d] : majorChordTypes[d];
            cands[static_cast<size_t>(d)] = { r, t, d, 0.0f };
        }
        // Candidato 8: dominante secondaria V/V o bVII modale
        cands[7] = { (keyRoot + (minorKey ? 10 : 2)) % 12, 2, 7, 0.0f };

        for (size_t i = 0; i < 8; ++i)
        {
            const uint16_t cm = getIntervalsMaskForChord(cands[i].type);
            float fit = 0.0f;
            bool matchesLast = false;
            for (int iv = 0; iv < 12; ++iv)
            {
                if (cm & (1u << iv))
                {
                    const int pc = (cands[i].root + iv) % 12;
                    fit += pitchWeights[static_cast<size_t>(pc)] / totalW;
                    if (pc == lastPc) matchesLast = true;
                }
            }
            if (matchesLast) fit += 0.45f;
            // Gravita funzionale Helio (I, IV, V, vi naturali)
            if (cands[i].deg == 0 || cands[i].deg == 3 || cands[i].deg == 4 || cands[i].deg == 5)
                fit += 0.22f;
            // Favorisci movimento armonico rispetto all'accordo gia selezionato
            if (cands[i].root != curChordRoot)
                fit += 0.10f;
            cands[i].score = fit;
        }

        std::sort(cands.begin(), cands.end(), [](const Cand& a, const Cand& b) { return a.score > b.score; });

        for (int k = 0; k < 4; ++k)
        {
            const auto& c = cands[static_cast<size_t>(k)];
            const int pct = juce::jlimit(45, 99, juce::roundToInt(58.0f + std::min(1.0f, c.score * 0.55f) * 41.0f));
            const uint32_t packed = static_cast<uint32_t>(c.root & 0xFF)
                                  | (static_cast<uint32_t>(c.type & 0xFF) << 8)
                                  | (static_cast<uint32_t>(c.deg & 0xFF) << 16)
                                  | (static_cast<uint32_t>(pct & 0xFF) << 24);
            atomicSuggestions[static_cast<size_t>(k)].store(packed, std::memory_order_release);
        }
    }

    int quantizeMidiNoteToActiveScale(int rawMidi, float amount) const noexcept
    {
        if (amount < 0.05f)
            return rawMidi;
        const uint16_t absScale = scaleMaskBits.load(std::memory_order_acquire);
        const int basePc = (rawMidi % 12 + 12) % 12;
        if ((absScale & (1u << basePc)) != 0)
            return rawMidi;

        int bestDist = 99;
        int bestMidi = rawMidi;
        for (int d = -6; d <= 6; ++d)
        {
            const int cand = rawMidi + d;
            if (cand < 0 || cand > 127) continue;
            const int pc = (cand % 12 + 12) % 12;
            if ((absScale & (1u << pc)) != 0 && std::abs(d) < bestDist)
            {
                bestDist = std::abs(d);
                bestMidi = cand;
            }
        }
        if (amount >= 0.5f)
            return bestMidi;
        return rawMidi;
    }

    void computeTensionForPitchClass(int pc) noexcept
    {
        const uint16_t chordMask = chordMaskBits.load(std::memory_order_acquire);
        const uint16_t scaleMask = scaleMaskBits.load(std::memory_order_acquire);
        float t = 0.85f;
        if ((chordMask & (1u << pc)) != 0) t = 0.08f;
        else if ((scaleMask & (1u << pc)) != 0) t = 0.42f;
        harmonicTension.store(t, std::memory_order_release);
    }

    void emitActiveChordToMidi(float /*velocity*/) noexcept
    {
        const int r = chordRoot.load(std::memory_order_acquire);
        const int t = chordType.load(std::memory_order_acquire);
        const int vMode = voicingMode.load(std::memory_order_acquire);

        static constexpr int intervals[8][4] = {
            { 0, 4, 7, 12 }, // Maj
            { 0, 3, 7, 12 }, // Min
            { 0, 4, 7, 10 }, // 7
            { 0, 4, 7, 11 }, // Maj7
            { 0, 3, 7, 10 }, // Min7
            { 0, 5, 7, 12 }, // Sus4
            { 0, 3, 6, 12 }, // Dim
            { 0, 4, 8, 12 }  // Aug
        };
        const auto& ivs = intervals[juce::jlimit(0, 7, t)];
        const int base = 48 + r;
        int notes[4] = { base + ivs[0], base + ivs[1], base + ivs[2], base + ivs[3] };
        if (vMode == 0) notes[3] = base + ivs[0] + 12;       // Triad + oct
        else if (vMode == 2) notes[3] = base + ivs[1] + 14;  // Add9 color
        else if (vMode == 3) { notes[1] += 12; notes[3] += 12; } // Open voicing

        for (int i = 0; i < 4; ++i)
            emittedNotes[static_cast<size_t>(i)].store(juce::jlimit(24, 108, notes[i]), std::memory_order_release);
        lastEmittedCount.store(4, std::memory_order_release);
        autoGateSamplesRemaining = static_cast<int>(sr * 0.45);
        midiEmitDirty.store(true, std::memory_order_release);
        triggerOutPending.store(true, std::memory_order_release);
    }

    double sr = 48000.0;
    int autoGateSamplesRemaining = 0;
    std::array<int, 32> recentNotes {};
    int recentWriteIdx = 0;
    std::array<float, 12> pitchWeights {};
    float lastInputVel = 0.85f;
    int lastCvRawMidi = 60;

    std::atomic<int> activeRoot { 0 };
    std::atomic<int> activeScaleIdx { 0 };
    std::atomic<int> confidencePct { 88 };
    std::atomic<int> lastInputMidi { 60 };
    std::atomic<int> lastQuantizedMidi { 60 };
    std::atomic<float> quantizedCv { 0.5f };
    std::atomic<float> harmonicTension { 0.08f };
    std::atomic<float> memoryDecay { 0.86f };
    std::atomic<float> quantAmount { 1.0f };
    std::atomic<int> voicingMode { 1 };
    std::atomic<bool> autoKeyMode { true };
    std::atomic<bool> emitMelodyPassThrough { true };
    std::atomic<uint16_t> scaleMaskBits { 0b101010110101 };
    std::atomic<uint16_t> chordMaskBits { (1u << 0) | (1u << 4) | (1u << 7) };

    std::array<std::atomic<float>, 12> atomicPitchHeat {};
    std::array<std::atomic<uint32_t>, 4> atomicSuggestions {};
    std::array<std::atomic<int>, 4> emittedNotes {};
    std::atomic<int> lastEmittedCount { 0 };
    std::atomic<bool> midiEmitDirty { false };
    std::atomic<bool> midiReleasePending { false };
    std::atomic<bool> triggerOutPending { false };
    std::atomic<bool> chordSyncDirty { false };
};

} // namespace mimo::dsp
