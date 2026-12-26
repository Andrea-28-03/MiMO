#pragma once

#include "../../NodeAudioProcessor.h"
#include "MusicStyleGrammar.h"
#include "MusicStylePresets.h"
#include "MusicTheoryEngine.h"
#include <array>
#include <atomic>
#include <algorithm>
#include <cmath>

namespace mimo::dsp
{

// ============================================================================
// BuddyStyleDirectorNode ("buddy-style-director") — 2.0 Band & Hand Director
// Regia Musicale Estensibile per Stile, Battute, Song Map & Movimento Mani 3D:
// - 10 stili estensibili di base (StyleRegistry) + scale + swing + seed
// - 3 modalita: 0=AUTO BAR (avanza sulle battute), 1=SONG MAP, 2=MANO 3D (CV)
// - Progressione 4/8/16 battute con blocchi accordo editabili + Turnaround
// - Trasmette sync:style (StyleContextSnapshot completo), sync:chord, sync:bpm,
//   sync:steps, mod:var, mod:energy (100% lock-free nel callback audio)
// ============================================================================
class BuddyStyleDirectorNode : public mimo::audio::NodeAudioProcessor
{
public:
    enum class DirectorMode
    {
        AutoBar = 0,
        SongMap = 1,
        Hand3D = 2
    };

    BuddyStyleDirectorNode()
    {
        loadStyleDefaults(0, true);
        recalculate();
    }

    void reset(double newSampleRate) noexcept override
    {
        sr = std::max(8000.0, newSampleRate);
        beatAccum = 0.0;
        recalculate();
    }

    // Avanza automaticamente sulle battute in modalita AUTO BAR
    void processBlock(float* /*left*/, float* /*right*/, int numSamples) noexcept override
    {
        if (numSamples <= 0)
            return;

        if (static_cast<DirectorMode>(modeIdx.load(std::memory_order_acquire)) != DirectorMode::AutoBar
            || !transportPlaying.load(std::memory_order_acquire)
            || isSequencerClockSuppressed())
        {
            return;
        }

        const double curBpm = static_cast<double>(juce::jlimit(30.0f, 300.0f, targetBpm.load(std::memory_order_acquire)));
        const int bpb = std::max(1, beatsPerBar.load(std::memory_order_acquire));
        const double beatsPerSample = (curBpm / 60.0) / sr;
        const double prevBeats = beatAccum;
        beatAccum += beatsPerSample * static_cast<double>(numSamples);

        const int prevBar = static_cast<int>(std::floor(prevBeats / static_cast<double>(bpb)));
        const int nextBar = static_cast<int>(std::floor(beatAccum / static_cast<double>(bpb)));
        const int totalBars = std::max(4, phraseBars.load(std::memory_order_acquire));

        const double barFrac = std::fmod(beatAccum, static_cast<double>(bpb)) / static_cast<double>(bpb);
        const bool inLastHalfOfBar = (barFrac >= 0.5);
        const bool prevLastHalf = (std::fmod(prevBeats, static_cast<double>(bpb)) / static_cast<double>(bpb)) >= 0.5;

        if (nextBar != prevBar || (turnaroundEnabled.load(std::memory_order_acquire) && inLastHalfOfBar != prevLastHalf))
        {
            const int wrappedBar = ((nextBar % totalBars) + totalBars) % totalBars;
            barInPhrase.store(wrappedBar, std::memory_order_release);
            turnaroundActiveNow.store(inLastHalfOfBar && wrappedBar == totalBars - 1, std::memory_order_release);
            recalculate();
        }
    }

    void setBpm(float newBpm) override
    {
        const float b = juce::jlimit(30.0f, 300.0f, newBpm);
        targetBpm.store(b, std::memory_order_release);
        recalculate();
    }
    float getBpm() const noexcept override { return targetBpm.load(std::memory_order_acquire); }

    void setTransportPlaying(bool isPlaying) noexcept override
    {
        transportPlaying.store(isPlaying, std::memory_order_release);
    }

    void rewindTransport() noexcept override
    {
        beatAccum = 0.0;
        barInPhrase.store(0, std::memory_order_release);
        turnaroundActiveNow.store(false, std::memory_order_release);
        recalculate();
    }

    void syncToTransportBeat(double beatPos, float newBpm) noexcept override
    {
        const float b = juce::jlimit(30.0f, 300.0f, newBpm);
        const bool bpmChanged = std::abs(b - targetBpm.load(std::memory_order_relaxed)) > 0.05f;
        targetBpm.store(b, std::memory_order_release);
        beatAccum = std::max(0.0, beatPos);

        if (static_cast<DirectorMode>(modeIdx.load(std::memory_order_acquire)) == DirectorMode::AutoBar)
        {
            const int bpb = std::max(1, beatsPerBar.load(std::memory_order_acquire));
            const int totalBars = std::max(4, phraseBars.load(std::memory_order_acquire));
            const int barIdx = static_cast<int>(std::floor(beatAccum / static_cast<double>(bpb) + 1.0e-7));
            const int wrapped = ((barIdx % totalBars) + totalBars) % totalBars;
            const double barFrac = std::fmod(beatAccum, static_cast<double>(bpb)) / static_cast<double>(bpb);
            const bool lastHalfTurn = turnaroundEnabled.load(std::memory_order_acquire)
                                   && (wrapped == totalBars - 1) && (barFrac >= 0.5);

            const int prevBar = barInPhrase.exchange(wrapped, std::memory_order_acq_rel);
            const bool prevTurn = turnaroundActiveNow.exchange(lastHalfTurn, std::memory_order_acq_rel);
            if (prevBar != wrapped || prevTurn != lastHalfTurn || bpmChanged)
                recalculate();
        }
        else if (bpmChanged)
        {
            recalculate();
        }
    }

    // ------------------------------------------------------------------------
    // Style, Scale, Mode & Progression Controls
    // ------------------------------------------------------------------------
    int getStyleIdx() const noexcept { return styleIdx.load(std::memory_order_acquire); }

    void setStyleIdx(int idx, bool syncTempo = true) noexcept
    {
        const int count = std::max(1, styles::getStyleCount());
        const int s = juce::jlimit(0, count - 1, idx);
        const bool changed = (s != styleIdx.load(std::memory_order_acquire));
        if (changed)
            loadStyleDefaults(s, syncTempo);
        else if (syncTempo)
            triggerStyleTempoSync();
        recalculate();
    }

    int getBaseRoot() const noexcept { return baseRoot.load(std::memory_order_acquire); }
    void setBaseRoot(int r) noexcept
    {
        baseRoot.store(((r % 12) + 12) % 12, std::memory_order_release);
        chordDirty.store(true, std::memory_order_release);
        recalculate();
    }

    int getScaleIdx() const noexcept { return scaleIdx.load(std::memory_order_acquire); }
    void setScaleIdx(int sIdx) noexcept
    {
        scaleIdx.store(juce::jlimit(0, theory::kNumScales - 1, sIdx), std::memory_order_release);
        recalculate();
    }

    int getModeIdx() const noexcept { return modeIdx.load(std::memory_order_acquire); }
    void setModeIdx(int m) noexcept
    {
        modeIdx.store(juce::jlimit(0, 2, m), std::memory_order_release);
        recalculate();
    }

    int getPhraseBars() const noexcept { return phraseBars.load(std::memory_order_acquire); }
    void setPhraseBars(int bars) noexcept
    {
        const int clamped = (bars >= 12) ? 16 : (bars >= 6 ? 8 : 4);
        phraseBars.store(clamped, std::memory_order_release);
        barInPhrase.store(barInPhrase.load(std::memory_order_acquire) % clamped, std::memory_order_release);
        recalculate();
    }

    bool isTurnaroundEnabled() const noexcept { return turnaroundEnabled.load(std::memory_order_acquire); }
    void setTurnaroundEnabled(bool en) noexcept
    {
        turnaroundEnabled.store(en, std::memory_order_release);
        recalculate();
    }

    float getSwing() const noexcept { return swingAmount.load(std::memory_order_acquire); }
    void setSwing(float sw) noexcept
    {
        swingAmount.store(juce::jlimit(0.0f, 0.45f, sw), std::memory_order_release);
        recalculate();
    }

    int getProgBank() const noexcept { return progBankIdx.load(std::memory_order_acquire); }
    void cycleProgBank() noexcept
    {
        const int nextBank = 1 - progBankIdx.load(std::memory_order_acquire);
        progBankIdx.store(nextBank, std::memory_order_release);
        const auto& desc = styles::getStyleDescriptor(styleIdx.load(std::memory_order_acquire));
        for (int i = 0; i < 4; ++i)
        {
            progOffsets[static_cast<size_t>(i)].store(desc.progressions[static_cast<size_t>(nextBank)][static_cast<size_t>(i)].semitoneOffset, std::memory_order_release);
            progTypes[static_cast<size_t>(i)].store(desc.progressions[static_cast<size_t>(nextBank)][static_cast<size_t>(i)].chordType, std::memory_order_release);
        }
        recalculate();
    }

    void setProgSlot(int slot, int semitoneOffset, int chordType) noexcept
    {
        if (slot < 0 || slot >= 4) return;
        progOffsets[static_cast<size_t>(slot)].store(((semitoneOffset % 12) + 12) % 12, std::memory_order_release);
        progTypes[static_cast<size_t>(slot)].store(juce::jlimit(0, 7, chordType), std::memory_order_release);
        recalculate();
    }

    void cycleProgSlotType(int slot) noexcept
    {
        if (slot < 0 || slot >= 4) return;
        const int nextT = (progTypes[static_cast<size_t>(slot)].load(std::memory_order_acquire) + 1) % 8;
        progTypes[static_cast<size_t>(slot)].store(nextT, std::memory_order_release);
        recalculate();
    }

    int getProgSlotOffset(int slot) const noexcept
    {
        if (slot < 0 || slot >= 4) return 0;
        return progOffsets[static_cast<size_t>(slot)].load(std::memory_order_acquire);
    }

    int getProgSlotType(int slot) const noexcept
    {
        if (slot < 0 || slot >= 4) return 0;
        return progTypes[static_cast<size_t>(slot)].load(std::memory_order_acquire);
    }

    void bumpSeed() noexcept
    {
        seedCounter.fetch_add(1u, std::memory_order_acq_rel);
        recalculate();
    }

    uint32_t getSeed() const noexcept { return seedCounter.load(std::memory_order_acquire); }

    // Song Map feed (chiamabile dal thread UI/Audio quando SongMap cambia battuta/sezione)
    void setSongMapState(int secBar, int secTotalBars, int secType,
                         int chordRootIn, int chordTypeIn,
                         int nextRootIn, int nextTypeIn) noexcept
    {
        songBarInSection.store(std::max(0, secBar), std::memory_order_release);
        songSectionBars.store(std::max(1, secTotalBars), std::memory_order_release);
        songSectionType.store(juce::jlimit(0, 7, secType), std::memory_order_release);
        songChordRoot.store(((chordRootIn % 12) + 12) % 12, std::memory_order_release);
        songChordType.store(juce::jlimit(0, 7, chordTypeIn), std::memory_order_release);
        songNextRoot.store(((nextRootIn % 12) + 12) % 12, std::memory_order_release);
        songNextType.store(juce::jlimit(0, 7, nextTypeIn), std::memory_order_release);

        if (static_cast<DirectorMode>(modeIdx.load(std::memory_order_acquire)) == DirectorMode::SongMap)
            recalculate();
    }

    // Legacy & Telemetry Getters (preservati 100%)
    float getMinLimit() const noexcept { return minLimit.load(std::memory_order_acquire); }
    float getMaxLimit() const noexcept { return maxLimit.load(std::memory_order_acquire); }
    float getHand1Raw() const noexcept { return hand1Raw.load(std::memory_order_acquire); }
    float getHand2Raw() const noexcept { return hand2Raw.load(std::memory_order_acquire); }
    float getVarCv() const noexcept { return outVarCv.load(std::memory_order_acquire); }
    float getEnergyCv() const noexcept { return outEnergyCv.load(std::memory_order_acquire); }
    int getActiveProgStep() const noexcept { return activeProgStep.load(std::memory_order_acquire); }
    int getOutChordRoot() const noexcept { return outChordRoot.load(std::memory_order_acquire); }
    int getOutChordType() const noexcept { return outChordType.load(std::memory_order_acquire); }
    int getNextChordRoot() const noexcept { return outNextRoot.load(std::memory_order_acquire); }
    int getNextChordType() const noexcept { return outNextType.load(std::memory_order_acquire); }
    int getBarInPhrase() const noexcept { return barInPhrase.load(std::memory_order_acquire); }
    float getTargetBpm() const noexcept { return targetBpm.load(std::memory_order_acquire); }
    int getTargetSteps() const noexcept { return targetSteps.load(std::memory_order_acquire); }
    int getSteps() const noexcept override { return getTargetSteps(); }
    void setSteps(int newSteps) override
    {
        targetSteps.store(juce::jlimit(4, 64, newSteps), std::memory_order_release);
        stepsDirty.store(true, std::memory_order_release);
    }

    styles::StyleContextSnapshot getStyleContextSnapshot() const noexcept
    {
        styles::StyleContextSnapshot snap;
        snap.styleIdx      = styleIdx.load(std::memory_order_acquire);
        snap.keyRoot       = baseRoot.load(std::memory_order_acquire);
        snap.scaleIdx      = scaleIdx.load(std::memory_order_acquire);
        snap.chordRoot     = outChordRoot.load(std::memory_order_acquire);
        snap.chordType     = outChordType.load(std::memory_order_acquire);
        snap.nextChordRoot = outNextRoot.load(std::memory_order_acquire);
        snap.nextChordType = outNextType.load(std::memory_order_acquire);
        snap.barInPhrase   = barInPhrase.load(std::memory_order_acquire);
        snap.phraseBars    = phraseBars.load(std::memory_order_acquire);
        snap.sectionType   = (getModeIdx() == 1) ? songSectionType.load(std::memory_order_acquire) : 1;
        snap.timeSigNum    = beatsPerBar.load(std::memory_order_acquire);
        snap.bpm           = targetBpm.load(std::memory_order_acquire);
        snap.swing         = swingAmount.load(std::memory_order_acquire);
        snap.energy        = outEnergyCv.load(std::memory_order_acquire);
        snap.variation     = outVarCv.load(std::memory_order_acquire);
        snap.seed          = seedCounter.load(std::memory_order_acquire);
        snap.revision      = contextRevision.load(std::memory_order_acquire);
        return snap;
    }

    bool pullChordSyncDirty(int& outRoot, int& outType) noexcept
    {
        if (!chordDirty.exchange(false, std::memory_order_acq_rel))
            return false;
        outRoot = outChordRoot.load(std::memory_order_acquire);
        outType = outChordType.load(std::memory_order_acquire);
        return true;
    }

    bool pullBpmSyncDirty(float& outBpm) noexcept
    {
        if (!bpmDirty.exchange(false, std::memory_order_acq_rel))
            return false;
        outBpm = targetBpm.load(std::memory_order_acquire);
        return true;
    }

    bool pullStepsSyncDirty(int& outSteps) noexcept
    {
        if (!stepsDirty.exchange(false, std::memory_order_acq_rel))
            return false;
        outSteps = targetSteps.load(std::memory_order_acquire);
        return true;
    }

    bool pullStyleSyncDirty(styles::StyleContextSnapshot& outCtx) noexcept
    {
        if (!styleDirty.exchange(false, std::memory_order_acq_rel))
            return false;
        outCtx = getStyleContextSnapshot();
        return true;
    }

    void triggerStyleTempoSync() noexcept
    {
        const auto& desc = styles::getStyleDescriptor(styleIdx.load(std::memory_order_acquire));
        targetBpm.store(desc.defaultBpm, std::memory_order_release);
        targetSteps.store(desc.defaultSteps, std::memory_order_release);
        swingAmount.store(desc.defaultSwing, std::memory_order_release);
        bpmDirty.store(true, std::memory_order_release);
        stepsDirty.store(true, std::memory_order_release);
        chordDirty.store(true, std::memory_order_release);
        styleDirty.store(true, std::memory_order_release);
    }

    void setParameter(const juce::String& paramKey, float value) override
    {
        const float v = juce::jlimit(0.0f, 1.0f, value);
        const int maxStyle = std::max(0, styles::getStyleCount() - 1);

        if (paramKey == "style")
        {
            const int s = (value > 1.0f)
                ? juce::jlimit(0, maxStyle, juce::roundToInt(value))
                : juce::jlimit(0, maxStyle, juce::roundToInt(v * static_cast<float>(maxStyle)));
            setStyleIdx(s, false);
        }
        else if (paramKey == "root")
        {
            const int r = (value > 1.0f)
                ? (juce::roundToInt(value) % 12)
                : juce::roundToInt(v * 11.0f);
            setBaseRoot(r);
        }
        else if (paramKey == "min_lim")
        {
            minLimit.store(juce::jlimit(0.0f, 0.90f, v), std::memory_order_release);
            if (maxLimit.load(std::memory_order_acquire) < minLimit.load(std::memory_order_acquire) + 0.05f)
                maxLimit.store(std::min(1.0f, minLimit.load(std::memory_order_acquire) + 0.05f), std::memory_order_release);
            recalculate();
        }
        else if (paramKey == "max_lim")
        {
            maxLimit.store(juce::jlimit(0.10f, 1.0f, v), std::memory_order_release);
            if (minLimit.load(std::memory_order_acquire) > maxLimit.load(std::memory_order_acquire) - 0.05f)
                minLimit.store(std::max(0.0f, maxLimit.load(std::memory_order_acquire) - 0.05f), std::memory_order_release);
            recalculate();
        }
        else if (paramKey == "hand1" || paramKey == "mod:hand1" || paramKey == "mod:in")
        {
            hand1Raw.store(v, std::memory_order_release);
            recalculate();
        }
        else if (paramKey == "hand2" || paramKey == "mod:hand2")
        {
            hand2Raw.store(v, std::memory_order_release);
            recalculate();
        }
        else if (paramKey == "scale")
        {
            const int s = (value > 1.0f) ? juce::roundToInt(value) : juce::roundToInt(v * static_cast<float>(theory::kNumScales - 1));
            setScaleIdx(s);
        }
        else if (paramKey == "swing")
        {
            setSwing(v * 0.45f);
        }
        else if (paramKey == "mode")
        {
            setModeIdx(value > 1.0f ? juce::roundToInt(value) : juce::roundToInt(v * 2.0f));
        }
        else if (paramKey == "phrase_bars")
        {
            setPhraseBars(value > 1.0f ? juce::roundToInt(value) : (v > 0.66f ? 16 : (v > 0.33f ? 8 : 4)));
        }
        else if (paramKey == "turnaround")
        {
            setTurnaroundEnabled(v >= 0.5f);
        }
    }

    float getModulationValue(const juce::String& pinId) const noexcept override
    {
        if (pinId == "mod:energy" || pinId == "energy")
            return outEnergyCv.load(std::memory_order_acquire);
        return outVarCv.load(std::memory_order_acquire);
    }

    // AUTO-TIMBRO: i timbri Casiotone collegati seguono lo stile (gestito dal thread UI)
    bool isAutoTimbreEnabled() const noexcept { return autoTimbreEnabled.load(std::memory_order_acquire); }
    void setAutoTimbreEnabled(bool on) noexcept { autoTimbreEnabled.store(on, std::memory_order_release); }
    uint32_t getStyleChangeSerial() const noexcept { return styleChangeSerial.load(std::memory_order_acquire); }

private:
    void loadStyleDefaults(int idx, bool syncTempo) noexcept
    {
        const auto& desc = styles::getStyleDescriptor(idx);
        if (styleIdx.load(std::memory_order_acquire) != idx)
            styleChangeSerial.fetch_add(1u, std::memory_order_acq_rel);
        styleIdx.store(idx, std::memory_order_release);
        scaleIdx.store(desc.defaultScaleIdx, std::memory_order_release);
        phraseBars.store(desc.defaultPhraseBars, std::memory_order_release);
        turnaroundEnabled.store(desc.defaultTurnaround, std::memory_order_release);
        swingAmount.store(desc.defaultSwing, std::memory_order_release);
        progBankIdx.store(0, std::memory_order_release);

        for (int i = 0; i < 4; ++i)
        {
            progOffsets[static_cast<size_t>(i)].store(desc.progressions[0][static_cast<size_t>(i)].semitoneOffset, std::memory_order_release);
            progTypes[static_cast<size_t>(i)].store(desc.progressions[0][static_cast<size_t>(i)].chordType, std::memory_order_release);
        }

        if (syncTempo)
        {
            targetBpm.store(desc.defaultBpm, std::memory_order_release);
            targetSteps.store(desc.defaultSteps, std::memory_order_release);
            bpmDirty.store(true, std::memory_order_release);
            stepsDirty.store(true, std::memory_order_release);
        }
        chordDirty.store(true, std::memory_order_release);
        styleDirty.store(true, std::memory_order_release);
    }

    void recalculate() noexcept
    {
        const float lo = minLimit.load(std::memory_order_acquire);
        const float hi = std::max(lo + 0.05f, maxLimit.load(std::memory_order_acquire));
        const float span = hi - lo;

        const float h1 = hand1Raw.load(std::memory_order_acquire);
        const float h2 = hand2Raw.load(std::memory_order_acquire);

        const float clampedVar = juce::jlimit(0.0f, 1.0f, lo + h1 * span);
        const float clampedEng = juce::jlimit(0.0f, 1.0f, lo + h2 * span);
        outVarCv.store(clampedVar, std::memory_order_release);
        outEnergyCv.store(clampedEng, std::memory_order_release);

        const auto mode = static_cast<DirectorMode>(modeIdx.load(std::memory_order_acquire));
        const int root = baseRoot.load(std::memory_order_acquire);
        int newRoot = root;
        int newType = 0;
        int nextRoot = root;
        int nextType = 0;

        if (mode == DirectorMode::SongMap)
        {
            newRoot = songChordRoot.load(std::memory_order_acquire);
            newType = songChordType.load(std::memory_order_acquire);
            nextRoot = songNextRoot.load(std::memory_order_acquire);
            nextType = songNextType.load(std::memory_order_acquire);
            const int sBar = songBarInSection.load(std::memory_order_acquire);
            const int sLen = std::max(1, songSectionBars.load(std::memory_order_acquire));
            barInPhrase.store(sBar % sLen, std::memory_order_release);
            activeProgStep.store(sBar % 4, std::memory_order_release);
        }
        else
        {
            int progIdx = 0;
            if (mode == DirectorMode::Hand3D)
            {
                progIdx = juce::jlimit(0, 3, static_cast<int>(clampedVar * 3.99f));
            }
            else
            {
                const int pBars = std::max(4, phraseBars.load(std::memory_order_acquire));
                const int b = juce::jlimit(0, pBars - 1, barInPhrase.load(std::memory_order_acquire));
                progIdx = juce::jlimit(0, 3, (b * 4) / pBars);
            }

            activeProgStep.store(progIdx, std::memory_order_release);
            const int nextSlot = (progIdx + 1) % 4;
            newRoot  = (root + progOffsets[static_cast<size_t>(progIdx)].load(std::memory_order_acquire)) % 12;
            newType  = progTypes[static_cast<size_t>(progIdx)].load(std::memory_order_acquire);
            nextRoot = (root + progOffsets[static_cast<size_t>(nextSlot)].load(std::memory_order_acquire)) % 12;
            nextType = progTypes[static_cast<size_t>(nextSlot)].load(std::memory_order_acquire);

            // Turnaround automatico negli ultimi 2 beat dell'ultima battuta: V7 (o Sus4) che riporta al grado 0
            if (mode == DirectorMode::AutoBar && turnaroundActiveNow.load(std::memory_order_acquire))
            {
                const int firstRoot = (root + progOffsets[0].load(std::memory_order_acquire)) % 12;
                newRoot = (firstRoot + 7) % 12;
                newType = 2; // Dominant 7 resolving cleanly to slot 0
                nextRoot = firstRoot;
                nextType = progTypes[0].load(std::memory_order_acquire);
            }
        }

        const int prevR = outChordRoot.exchange(newRoot, std::memory_order_acq_rel);
        const int prevT = outChordType.exchange(newType, std::memory_order_acq_rel);
        outNextRoot.store(nextRoot, std::memory_order_release);
        outNextType.store(nextType, std::memory_order_release);

        if (prevR != newRoot || prevT != newType)
            chordDirty.store(true, std::memory_order_release);

        contextRevision.fetch_add(1u, std::memory_order_acq_rel);
        styleDirty.store(true, std::memory_order_release);
    }

    double sr = 48000.0;
    double beatAccum = 0.0;

    std::atomic<bool> transportPlaying { true };
    std::atomic<int> beatsPerBar { 4 };
    std::atomic<int> modeIdx { 0 }; // 0=AutoBar, 1=SongMap, 2=Hand3D
    std::atomic<int> styleIdx { 0 };
    std::atomic<bool> autoTimbreEnabled { true };
    std::atomic<uint32_t> styleChangeSerial { 0u };
    std::atomic<int> baseRoot { 0 };
    std::atomic<int> scaleIdx { 3 };
    std::atomic<int> phraseBars { 4 };
    std::atomic<int> barInPhrase { 0 };
    std::atomic<bool> turnaroundEnabled { true };
    std::atomic<bool> turnaroundActiveNow { false };
    std::atomic<float> swingAmount { 0.08f };
    std::atomic<int> progBankIdx { 0 };
    std::array<std::atomic<int>, 4> progOffsets {{ 0, 8, 3, 10 }};
    std::array<std::atomic<int>, 4> progTypes {{ 4, 3, 3, 0 }};

    std::atomic<float> minLimit { 0.15f };
    std::atomic<float> maxLimit { 0.85f };
    std::atomic<float> hand1Raw { 0.35f };
    std::atomic<float> hand2Raw { 0.50f };
    std::atomic<float> outVarCv { 0.40f };
    std::atomic<float> outEnergyCv { 0.50f };
    std::atomic<int> activeProgStep { 0 };
    std::atomic<int> outChordRoot { 0 };
    std::atomic<int> outChordType { 4 };
    std::atomic<int> outNextRoot { 8 };
    std::atomic<int> outNextType { 3 };

    std::atomic<int> songBarInSection { 0 };
    std::atomic<int> songSectionBars { 4 };
    std::atomic<int> songSectionType { 1 };
    std::atomic<int> songChordRoot { 0 };
    std::atomic<int> songChordType { 0 };
    std::atomic<int> songNextRoot { 0 };
    std::atomic<int> songNextType { 0 };

    std::atomic<float> targetBpm { 124.0f };
    std::atomic<int> targetSteps { 16 };
    std::atomic<uint32_t> seedCounter { 1u };
    std::atomic<uint32_t> contextRevision { 1u };

    std::atomic<bool> chordDirty { false };
    std::atomic<bool> bpmDirty { false };
    std::atomic<bool> stepsDirty { false };
    std::atomic<bool> styleDirty { false };
};

} // namespace mimo::dsp
