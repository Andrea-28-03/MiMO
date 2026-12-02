#pragma once

#include "../../NodeAudioProcessor.h"
#include <array>
#include <atomic>
#include <cmath>
#include <algorithm>

namespace mimo::dsp
{

/**
 * ClockedMasterNode (Fase 14.6a - Impromptu Modular Clocked)
 * Generatore di clock master sample-accurate a jitter zero in doppia precisione:
 * - 3 canali divisori/moltiplicatori metrici indipendenti (/8../2, x1, x1.5, x2, terzine x3/x6, x4, x8, x12, x16)
 * - Swing/Shuffle campione-preciso sui suddivisioni pari/dispari
 * - Tap Tempo oppure Reset sample-accurate su trigger:in (con selettore IN: STP | RST)
 * - Broadcast continuo sync:bpm (Quadrato Ocra), 3 uscite Rombo Arancio (div1/div2/div3) + reset
 */
class ClockedMasterNode : public mimo::audio::NodeAudioProcessor
{
public:
    static constexpr int kNumRatios = 14;

    ClockedMasterNode()
    {
        channelRatioIdx[0].store(5);  // x1  (1/4)
        channelRatioIdx[1].store(7);  // x2  (1/8)
        channelRatioIdx[2].store(9);  // x4  (1/16)
        reset(48000.0);
    }

    void reset(double newSampleRate) noexcept override
    {
        sr = std::max(8000.0, newSampleRate);
        phase = 0.0;
        totalSamplesElapsed = 0;
        lastTapSample = 0;
        for (int i = 0; i < 3; ++i)
        {
            pulsePending[static_cast<size_t>(i)].store(false);
            channelLedGlow[static_cast<size_t>(i)].store(0.0f);
            lastStepIdx[static_cast<size_t>(i)] = -1;
        }
        resetPulsePending.store(false);
    }

    void trigger(int subVoice, float /*velocity*/) noexcept override
    {
        if (subVoice == 99 || isTriggerResetMode())
        {
            restartPhase();
            return;
        }

        // Tap Tempo preciso su campione hardware
        if (lastTapSample > 0 && totalSamplesElapsed > lastTapSample)
        {
            const double deltaSec = static_cast<double>(totalSamplesElapsed - lastTapSample) / sr;
            if (deltaSec >= 0.20 && deltaSec <= 2.0)
            {
                const float measured = static_cast<float>(60.0 / deltaSec);
                const float cur = bpm.load(std::memory_order_acquire);
                setBpm(juce::jlimit(30.0f, 300.0f, cur * 0.35f + measured * 0.65f));
            }
        }
        lastTapSample = totalSamplesElapsed;
    }

    void restartPhase() noexcept
    {
        phase = 0.0;
        for (int i = 0; i < 3; ++i)
            lastStepIdx[static_cast<size_t>(i)] = -1;
        resetPulsePending.store(true, std::memory_order_release);
    }

    void setBpm(float newBpm) override
    {
        const float clamped = juce::jlimit(30.0f, 300.0f, newBpm);
        if (std::abs(clamped - bpm.load(std::memory_order_acquire)) > 0.01f)
        {
            bpm.store(clamped, std::memory_order_release);
            bpmSyncDirty.store(true, std::memory_order_release);
        }
    }
    float getBpm() const noexcept override { return bpm.load(std::memory_order_acquire); }

    void setPlaying(bool play) noexcept
    {
        const bool was = playing.exchange(play, std::memory_order_acq_rel);
        if (play && !was)
            restartPhase();
    }
    bool isPlaying() const noexcept { return playing.load(std::memory_order_acquire); }
    void setTransportPlaying(bool isPlaying) noexcept override { setPlaying(isPlaying); }
    void rewindTransport() noexcept override { restartPhase(); }
    void syncToTransportBeat(double beatPos, float newBpm) noexcept override
    {
        setBpm(newBpm);
        const double wrapped = std::fmod(std::max(0.0, beatPos), 64.0);
        phase = wrapped;
        for (int ch = 0; ch < 3; ++ch)
        {
            const double mult = getRatioMultiplier(channelRatioIdx[static_cast<size_t>(ch)].load(std::memory_order_acquire));
            lastStepIdx[static_cast<size_t>(ch)] = static_cast<long long>(std::floor(wrapped * mult + 1e-9));
            pulsePending[static_cast<size_t>(ch)].store(false, std::memory_order_release);
        }
        resetPulsePending.store(false, std::memory_order_release);
    }

    void setChannelRatioIndex(int ch, int idx) noexcept
    {
        if (ch < 0 || ch >= 3) return;
        channelRatioIdx[static_cast<size_t>(ch)].store((idx % kNumRatios + kNumRatios) % kNumRatios, std::memory_order_release);
    }
    void stepChannelRatio(int ch, int delta) noexcept
    {
        if (ch < 0 || ch >= 3) return;
        setChannelRatioIndex(ch, channelRatioIdx[static_cast<size_t>(ch)].load(std::memory_order_acquire) + delta);
    }
    int getChannelRatioIndex(int ch) const noexcept
    {
        if (ch < 0 || ch >= 3) return 5;
        return channelRatioIdx[static_cast<size_t>(ch)].load(std::memory_order_acquire);
    }
    float getChannelLedGlow(int ch) const noexcept
    {
        if (ch < 0 || ch >= 3) return 0.0f;
        return channelLedGlow[static_cast<size_t>(ch)].load(std::memory_order_acquire);
    }

    static double getRatioMultiplier(int idx) noexcept
    {
        static constexpr double kMults[kNumRatios] = {
            0.125, 0.25, 1.0 / 3.0, 0.5, 2.0 / 3.0,
            1.0, 1.5, 2.0, 3.0, 4.0, 6.0, 8.0, 12.0, 16.0
        };
        return kMults[juce::jlimit(0, kNumRatios - 1, idx)];
    }

    static const char* getRatioLabel(int idx) noexcept
    {
        static const char* kLabels[kNumRatios] = {
            "/8", "/4", "/3", "/2", "/1.5",
            "x1 (1/4)", "x1.5 (.)", "x2 (1/8)", "x3 (1/8T)",
            "x4 (1/16)", "x6 (16T)", "x8 (1/32)", "x12", "x16"
        };
        return kLabels[juce::jlimit(0, kNumRatios - 1, idx)];
    }

    static const char* getShortRatioLabel(int idx) noexcept
    {
        static const char* kShort[kNumRatios] = {
            "/8", "/4", "/3", "/2", "/1.5",
            "1/4", "1/4.", "1/8", "1/8T",
            "1/16", "16T", "1/32", "32T", "1/64"
        };
        return kShort[juce::jlimit(0, kNumRatios - 1, idx)];
    }

    void setParameter(const juce::String& paramKey, float normalizedValue) override
    {
        const float v = juce::jlimit(0.0f, 1.0f, normalizedValue);
        if (paramKey == "bpm" || paramKey == "rate")
            setBpm(30.0f + v * 270.0f);
        else if (paramKey == "swing" || paramKey == "shuffle")
            swing.store(v * 0.75f, std::memory_order_release);
        else if (paramKey == "div1" || paramKey == "ratio1")
            setChannelRatioIndex(0, juce::roundToInt(v * static_cast<float>(kNumRatios - 1)));
        else if (paramKey == "div2" || paramKey == "ratio2")
            setChannelRatioIndex(1, juce::roundToInt(v * static_cast<float>(kNumRatios - 1)));
        else if (paramKey == "div3" || paramKey == "ratio3")
            setChannelRatioIndex(2, juce::roundToInt(v * static_cast<float>(kNumRatios - 1)));
        else if (paramKey == "play" || paramKey == "run")
            setPlaying(v >= 0.5f);
    }

    void processBlock(float* /*left*/, float* /*right*/, int numSamples) noexcept override
    {
        if (numSamples <= 0)
            return;

        totalSamplesElapsed += static_cast<uint64_t>(numSamples);

        const float ledDecay = std::exp(-static_cast<float>(numSamples) / static_cast<float>(sr * 0.08));
        for (int c = 0; c < 3; ++c)
            channelLedGlow[static_cast<size_t>(c)].store(
                channelLedGlow[static_cast<size_t>(c)].load(std::memory_order_acquire) * ledDecay,
                std::memory_order_release);

        if (!playing.load(std::memory_order_acquire))
            return;

        const double curBpm = static_cast<double>(juce::jlimit(30.0f, 300.0f, bpm.load(std::memory_order_acquire)));
        const double beatsPerSample = (curBpm / 60.0) / sr;
        const double sw = static_cast<double>(juce::jlimit(0.0f, 0.75f, swing.load(std::memory_order_acquire))) * 0.45;

        double prevPhase = phase;
        double nextPhase = phase + beatsPerSample * static_cast<double>(numSamples);

        for (int ch = 0; ch < 3; ++ch)
        {
            const double mult = getRatioMultiplier(channelRatioIdx[static_cast<size_t>(ch)].load(std::memory_order_acquire));
            const double p0 = prevPhase * mult;
            const double p1 = nextPhase * mult;

            const long long kStart = static_cast<long long>(std::floor(p0)) - 1;
            const long long kEnd   = static_cast<long long>(std::floor(p1)) + 1;
            for (long long k = kStart; k <= kEnd; ++k)
            {
                if (k < 0) continue;
                const double threshold = static_cast<double>(k) + ((k & 1) != 0 ? sw : 0.0);
                if (threshold > p0 && threshold <= p1 && k != lastStepIdx[static_cast<size_t>(ch)])
                {
                    lastStepIdx[static_cast<size_t>(ch)] = k;
                    pulsePending[static_cast<size_t>(ch)].store(true, std::memory_order_release);
                    channelLedGlow[static_cast<size_t>(ch)].store(1.0f, std::memory_order_release);
                }
                else if (prevPhase == 0.0 && k == 0 && lastStepIdx[static_cast<size_t>(ch)] != 0)
                {
                    lastStepIdx[static_cast<size_t>(ch)] = 0;
                    pulsePending[static_cast<size_t>(ch)].store(true, std::memory_order_release);
                    channelLedGlow[static_cast<size_t>(ch)].store(1.0f, std::memory_order_release);
                }
            }
        }

        phase = nextPhase;
        // Wrap ogni 64 battiti per evitare perdita di precisione dopo ore di esecuzione continua
        if (phase >= 64.0)
        {
            phase -= 64.0;
            for (int ch = 0; ch < 3; ++ch)
                lastStepIdx[static_cast<size_t>(ch)] -= static_cast<long long>(std::llround(64.0 * getRatioMultiplier(channelRatioIdx[static_cast<size_t>(ch)].load())));
        }
    }

    float getModulationValue(const juce::String& /*pinId*/) const noexcept override
    {
        return static_cast<float>(std::fmod(phase, 1.0));
    }

    bool pullPulseDiv(int ch) noexcept
    {
        if (ch < 0 || ch >= 3) return false;
        return pulsePending[static_cast<size_t>(ch)].exchange(false, std::memory_order_acq_rel);
    }
    bool pullResetPulse() noexcept { return resetPulsePending.exchange(false, std::memory_order_acq_rel); }
    bool pullBpmSyncDirty() noexcept { return bpmSyncDirty.exchange(false, std::memory_order_acq_rel); }

private:
    double sr = 48000.0;
    double phase = 0.0;
    uint64_t totalSamplesElapsed = 0;
    uint64_t lastTapSample = 0;
    std::array<long long, 3> lastStepIdx { -1, -1, -1 };

    std::atomic<float> bpm { 120.0f };
    std::atomic<float> swing { 0.0f };
    std::atomic<bool> playing { true };
    std::array<std::atomic<int>, 3> channelRatioIdx {};
    std::array<std::atomic<bool>, 3> pulsePending {};
    std::array<std::atomic<float>, 3> channelLedGlow {};
    std::atomic<bool> resetPulsePending { false };
    std::atomic<bool> bpmSyncDirty { false };
};

/**
 * PhraseDirectorNode (Fase 14.6b - Impromptu Modular Phrase-Seq Song Director)
 * Sequencer strutturale a blocchi di brano (Intro -> Strofa -> Ritornello -> Bridge -> Outro):
 * - Fino a 8 blocchi configurabili (tipo sezione, battute 1..16, Slot Scena S1..S5, accordo sezione)
 * - Scambia automaticamente gli Slot Scena del canvas MiMO via atomic lock-free polling al cambio blocco
 * - Emette trigger:section, trigger:bar, sync:chord (Verde), sync:bpm (Ocra) e mod:progress (0..1)
 */
class PhraseDirectorNode : public mimo::audio::NodeAudioProcessor
{
public:
    static constexpr int kMaxBlocks = 32;

    struct SongBlock
    {
        int sectionType = 0;   // 0:INTRO, 1:STROFA, 2:PRE-RIT, 3:RITORN., 4:BRIDGE, 5:SOLO, 6:BREAK, 7:OUTRO
        int bars = 4;          // 1, 2, 4, 8, 16
        int sceneSlot = 0;     // -1 = Mantieni Scena, 0..4 = Scena S1..S5
        int chordRoot = 0;     // 0..11
        int chordType = 0;     // 0..7
    };

    PhraseDirectorNode()
    {
        initDefaultSong();
        reset(48000.0);
    }

    void initDefaultSong() noexcept
    {
        activeBlocks.store(4, std::memory_order_release);
        setBlockData(0, { 0, 2,  0, 0, 0 }); // INTRO   (2 bar) -> S1 (C Maj)
        setBlockData(1, { 1, 4,  1, 9, 1 }); // STROFA  (4 bar) -> S2 (A Min)
        setBlockData(2, { 3, 4,  2, 5, 0 }); // RITORN. (4 bar) -> S3 (F Maj)
        setBlockData(3, { 7, 2,  0, 7, 2 }); // OUTRO   (2 bar) -> S1 (G 7)
        setBlockData(4, { 4, 4,  1, 2, 4 }); // BRIDGE
        setBlockData(5, { 5, 4,  2, 4, 1 }); // SOLO
        setBlockData(6, { 6, 2, -1, 0, 5 }); // BREAK
        setBlockData(7, { 3, 4,  2, 0, 0 }); // FINAL
    }

    void reset(double newSampleRate) noexcept override
    {
        sr = std::max(8000.0, newSampleRate);
        beatAccum = 0.0;
        currentBlockIdx.store(0, std::memory_order_release);
        currentBarIdx.store(0, std::memory_order_release);
        currentBeatIdx.store(0, std::memory_order_release);
        barTriggerPending.store(false);
        sectionTriggerPending.store(false);
        chordSyncDirty.store(false);
        pendingSceneSlot.store(-1);
        overallProgress.store(0.0f);
    }

    void trigger(int subVoice, float /*velocity*/) noexcept override
    {
        if (subVoice == 99 || isTriggerResetMode())
        {
            jumpToBlock(0, true);
            return;
        }
        advanceOneBeat();
    }

    void setBpm(float newBpm) override
    {
        bpm.store(juce::jlimit(30.0f, 300.0f, newBpm), std::memory_order_release);
    }
    float getBpm() const noexcept override { return bpm.load(std::memory_order_acquire); }

    void setParameter(const juce::String& paramKey, float normalizedValue) override
    {
        const float v = juce::jlimit(0.0f, 1.0f, normalizedValue);
        if (paramKey == "bpm" || paramKey == "rate")
            setBpm(30.0f + v * 270.0f);
        else if (paramKey == "play")
            setPlaying(v >= 0.5f);
        else if (paramKey == "bpb" || paramKey == "meter")
            beatsPerBar.store(v >= 0.5f ? 3 : 4, std::memory_order_release);
    }

    void processBlock(float* /*left*/, float* /*right*/, int numSamples) noexcept override
    {
        if (numSamples <= 0 || !playing.load(std::memory_order_acquire))
            return;

        const double curBpm = static_cast<double>(juce::jlimit(30.0f, 300.0f, bpm.load(std::memory_order_acquire)));
        const double beatsPerSample = (curBpm / 60.0) / sr;
        beatAccum += beatsPerSample * static_cast<double>(numSamples);

        while (beatAccum >= 1.0)
        {
            beatAccum -= 1.0;
            advanceOneBeat();
            if (!playing.load(std::memory_order_acquire))
                break;
        }
    }

    float getModulationValue(const juce::String& /*pinId*/) const noexcept override
    {
        return overallProgress.load(std::memory_order_acquire);
    }

    // ---- Transport & Interactive Editing ----
    void setPlaying(bool on) noexcept
    {
        const bool was = playing.exchange(on, std::memory_order_acq_rel);
        if (on && !was)
        {
            beatAccum = 0.0;
            // All'avvio da fermo su Beat 1 Bar 1, sincronizza subito scena & accordo del blocco corrente
            if (currentBarIdx.load(std::memory_order_acquire) == 0 && currentBeatIdx.load(std::memory_order_acquire) == 0)
                applyBlockTransitionEffects(currentBlockIdx.load(std::memory_order_acquire), true);
        }
    }
    bool isPlaying() const noexcept { return playing.load(std::memory_order_acquire); }
    void setTransportPlaying(bool isPlaying) noexcept override { setPlaying(isPlaying); }
    void rewindTransport() noexcept override { jumpToBlock(0, false); }
    void syncToTransportBeat(double beatPos, float newBpm) noexcept override
    {
        setBpm(newBpm);
        const int count = getActiveBlockCount();
        const int bpb = std::max(1, getBeatsPerBar());
        long long totalSongBeats = 0;
        for (int i = 0; i < count; ++i)
            totalSongBeats += static_cast<long long>(getBlockData(i).bars) * bpb;
        if (totalSongBeats <= 0) totalSongBeats = 4;
        const double wholeBeat = std::max(0.0, beatPos);
        const long long beatInt = static_cast<long long>(std::floor(wholeBeat + 1e-9));
        long long rem = beatInt % totalSongBeats;
        beatAccum = wholeBeat - std::floor(wholeBeat);
        for (int i = 0; i < count; ++i)
        {
            const auto blk = getBlockData(i);
            const long long blkBeats = static_cast<long long>(std::max(1, blk.bars)) * bpb;
            if (rem < blkBeats || i == count - 1)
            {
                const int barIdx = static_cast<int>(rem / bpb);
                const int beatInBar = static_cast<int>(rem % bpb);
                const int prevBlk = currentBlockIdx.exchange(i, std::memory_order_release);
                currentBarIdx.store(barIdx, std::memory_order_release);
                currentBeatIdx.store(beatInBar, std::memory_order_release);
                if (prevBlk != i)
                {
                    chordRoot.store(blk.chordRoot, std::memory_order_release);
                    chordType.store(blk.chordType, std::memory_order_release);
                    chordSyncDirty.store(true, std::memory_order_release);
                }
                updateOverallProgress();
                break;
            }
            rem -= blkBeats;
        }
    }
    void setLoopEnabled(bool on) noexcept { loopSong.store(on, std::memory_order_release); }
    bool isLoopEnabled() const noexcept { return loopSong.load(std::memory_order_acquire); }
    void setActiveBlockCount(int count) noexcept { activeBlocks.store(juce::jlimit(2, kMaxBlocks, count), std::memory_order_release); }
    int getActiveBlockCount() const noexcept { return activeBlocks.load(std::memory_order_acquire); }
    int getBeatsPerBar() const noexcept { return beatsPerBar.load(std::memory_order_acquire); }
    void toggleMeter() noexcept { beatsPerBar.store(beatsPerBar.load() == 4 ? 3 : 4, std::memory_order_release); }

    void jumpToBlock(int idx, bool triggerSceneSwitch = true) noexcept
    {
        const int count = getActiveBlockCount();
        const int safeIdx = juce::jlimit(0, std::max(0, count - 1), idx);
        beatAccum = 0.0;
        currentBlockIdx.store(safeIdx, std::memory_order_release);
        currentBarIdx.store(0, std::memory_order_release);
        currentBeatIdx.store(0, std::memory_order_release);
        applyBlockTransitionEffects(safeIdx, triggerSceneSwitch);
        updateOverallProgress();
    }

    SongBlock getBlockData(int idx) const noexcept
    {
        SongBlock b;
        if (idx < 0 || idx >= kMaxBlocks) return b;
        const uint32_t w0 = packedBlock0[static_cast<size_t>(idx)].load(std::memory_order_acquire);
        const uint32_t w1 = packedBlock1[static_cast<size_t>(idx)].load(std::memory_order_acquire);
        b.sectionType = static_cast<int>(w0 & 0xFFu);
        b.bars        = juce::jlimit(1, 16, static_cast<int>((w0 >> 8) & 0xFFu));
        b.sceneSlot   = static_cast<int>(static_cast<int8_t>((w0 >> 16) & 0xFFu));
        b.chordRoot   = static_cast<int>(w1 & 0xFFu);
        b.chordType   = static_cast<int>((w1 >> 8) & 0xFFu);
        return b;
    }

    void setBlockData(int idx, const SongBlock& b) noexcept
    {
        if (idx < 0 || idx >= kMaxBlocks) return;
        const uint32_t w0 = static_cast<uint32_t>(juce::jlimit(0, 7, b.sectionType) & 0xFF)
                          | (static_cast<uint32_t>(juce::jlimit(1, 16, b.bars) & 0xFF) << 8)
                          | (static_cast<uint32_t>(static_cast<uint8_t>(juce::jlimit(-1, 4, b.sceneSlot))) << 16);
        const uint32_t w1 = static_cast<uint32_t>(juce::jlimit(0, 11, b.chordRoot) & 0xFF)
                          | (static_cast<uint32_t>(juce::jlimit(0, 7, b.chordType) & 0xFF) << 8);
        packedBlock0[static_cast<size_t>(idx)].store(w0, std::memory_order_release);
        packedBlock1[static_cast<size_t>(idx)].store(w1, std::memory_order_release);
        updateOverallProgress();
    }

    int getCurrentBlock() const noexcept { return currentBlockIdx.load(std::memory_order_acquire); }
    int getCurrentBar() const noexcept { return currentBarIdx.load(std::memory_order_acquire); }
    int getCurrentBeat() const noexcept { return currentBeatIdx.load(std::memory_order_acquire); }

    bool pullBarTrigger() noexcept { return barTriggerPending.exchange(false, std::memory_order_acq_rel); }
    bool pullSectionTrigger() noexcept { return sectionTriggerPending.exchange(false, std::memory_order_acq_rel); }
    bool pullChordSync(int& outRoot, int& outType) noexcept
    {
        if (!chordSyncDirty.exchange(false, std::memory_order_acq_rel))
            return false;
        outRoot = chordRoot.load(std::memory_order_acquire);
        outType = chordType.load(std::memory_order_acquire);
        return true;
    }
    int pollPendingSceneSlot() noexcept
    {
        return pendingSceneSlot.exchange(-1, std::memory_order_acq_rel);
    }

    static const char* getSectionName(int typeIdx) noexcept
    {
        static const char* kNames[8] = { "INTRO", "STROFA", "PRE-RIT", "RITORN.", "BRIDGE", "SOLO", "BREAK", "OUTRO" };
        return kNames[juce::jlimit(0, 7, typeIdx)];
    }

    static int cycleBarLength(int curBars) noexcept
    {
        static constexpr int kChoices[5] = { 1, 2, 4, 8, 16 };
        for (int i = 0; i < 5; ++i)
            if (kChoices[i] == curBars)
                return kChoices[(i + 1) % 5];
        return 4;
    }

private:
    void advanceOneBeat() noexcept
    {
        const int bpb = getBeatsPerBar();
        const int count = getActiveBlockCount();
        int blk = juce::jlimit(0, count - 1, currentBlockIdx.load(std::memory_order_acquire));
        int bar = currentBarIdx.load(std::memory_order_acquire);
        int beat = currentBeatIdx.load(std::memory_order_acquire) + 1;

        if (beat >= bpb)
        {
            beat = 0;
            bar++;
            const auto curData = getBlockData(blk);
            if (bar >= std::max(1, curData.bars))
            {
                bar = 0;
                if (blk + 1 >= count)
                {
                    if (loopSong.load(std::memory_order_acquire))
                    {
                        blk = 0;
                    }
                    else
                    {
                        playing.store(false, std::memory_order_release);
                        blk = 0;
                    }
                }
                else
                {
                    blk++;
                }
                currentBlockIdx.store(blk, std::memory_order_release);
                currentBarIdx.store(0, std::memory_order_release);
                currentBeatIdx.store(0, std::memory_order_release);
                applyBlockTransitionEffects(blk, true);
                updateOverallProgress();
                return;
            }
            barTriggerPending.store(true, std::memory_order_release);
        }

        currentBarIdx.store(bar, std::memory_order_release);
        currentBeatIdx.store(beat, std::memory_order_release);
        updateOverallProgress();
    }

    void applyBlockTransitionEffects(int blkIdx, bool triggerScene) noexcept
    {
        const auto blk = getBlockData(blkIdx);
        chordRoot.store(blk.chordRoot, std::memory_order_release);
        chordType.store(blk.chordType, std::memory_order_release);
        chordSyncDirty.store(true, std::memory_order_release);
        sectionTriggerPending.store(true, std::memory_order_release);
        barTriggerPending.store(true, std::memory_order_release);
        if (triggerScene && blk.sceneSlot >= 0 && blk.sceneSlot < 5)
            pendingSceneSlot.store(blk.sceneSlot, std::memory_order_release);
    }

    void updateOverallProgress() noexcept
    {
        const int count = getActiveBlockCount();
        const int curBlk = juce::jlimit(0, count - 1, currentBlockIdx.load(std::memory_order_acquire));
        const int curBar = currentBarIdx.load(std::memory_order_acquire);
        const int curBeat = currentBeatIdx.load(std::memory_order_acquire);
        const int bpb = getBeatsPerBar();

        int totalBeats = 0;
        int doneBeats = 0;
        for (int i = 0; i < count; ++i)
        {
            const int blkBeats = getBlockData(i).bars * bpb;
            if (i < curBlk) doneBeats += blkBeats;
            else if (i == curBlk) doneBeats += curBar * bpb + curBeat;
            totalBeats += blkBeats;
        }
        overallProgress.store(totalBeats > 0 ? juce::jlimit(0.0f, 1.0f, static_cast<float>(doneBeats) / static_cast<float>(totalBeats)) : 0.0f,
                              std::memory_order_release);
    }

    double sr = 48000.0;
    double beatAccum = 0.0;
    std::atomic<float> bpm { 120.0f };
    std::atomic<bool> playing { false };
    std::atomic<bool> loopSong { true };
    std::atomic<int> activeBlocks { 4 };
    std::atomic<int> beatsPerBar { 4 };
    std::atomic<int> currentBlockIdx { 0 };
    std::atomic<int> currentBarIdx { 0 };
    std::atomic<int> currentBeatIdx { 0 };
    std::atomic<float> overallProgress { 0.0f };
    std::atomic<int> pendingSceneSlot { -1 };
    std::atomic<bool> barTriggerPending { false };
    std::atomic<bool> sectionTriggerPending { false };
    std::atomic<bool> chordSyncDirty { false };

    std::array<std::atomic<uint32_t>, kMaxBlocks> packedBlock0 {};
    std::array<std::atomic<uint32_t>, kMaxBlocks> packedBlock1 {};
};

} // namespace mimo::dsp
