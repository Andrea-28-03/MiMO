#pragma once

#include "../../NodeAudioProcessor.h"
#include <array>
#include <atomic>
#include <vector>
#include <cmath>
#include <algorithm>

namespace mimo::dsp
{

/**
 * VocalAudioTrackNode (Fase V4.8.3)
 * Modulo lineare multi-take per registrare voce, chitarra, fiati o synth hardware
 * sincronizzati alle battute del brano, con Monitoring (Off/Auto/Direct),
 * Punch-in/Punch-out, Trim non distruttivo + Fade-in/out e switch rapido Take 1..4.
 */
class VocalAudioTrackNode : public mimo::audio::NodeAudioProcessor
{
public:
    static constexpr int kMaxTakes = 4;
    static constexpr int kMaxTakeSamples = 48000 * 30; // 30s stereo preallocati off-audio-thread

    VocalAudioTrackNode()
    {
        for (int t = 0; t < kMaxTakes; ++t)
        {
            takeL[t].assign(static_cast<size_t>(kMaxTakeSamples), 0.0f);
            takeR[t].assign(static_cast<size_t>(kMaxTakeSamples), 0.0f);
            takeLengthSamples[t].store(0, std::memory_order_relaxed);
        }
    }

    void reset(double sampleRate) noexcept override
    {
        sr = std::max(8000.0, sampleRate);
        playheadSample.store(0, std::memory_order_release);
        envGain = 0.0f;
    }

    void setBpm(float newBpm) override { bpm.store(juce::jlimit(30.0f, 300.0f, newBpm)); }
    float getBpm() const noexcept override { return bpm.load(); }

    void setTransportPlaying(bool isPlaying) noexcept override
    {
        transportPlaying.store(isPlaying, std::memory_order_release);
        if (!isPlaying)
            isRecordingNow.store(false, std::memory_order_release);
    }

    void rewindTransport() noexcept override
    {
        playheadSample.store(0, std::memory_order_release);
    }

    void setGlobalRecording(bool globalRec, int currentBar1Based) noexcept
    {
        currentBar.store(std::max(1, currentBar1Based), std::memory_order_relaxed);
        const bool armed = recArmed.load(std::memory_order_acquire);
        const bool playing = transportPlaying.load(std::memory_order_acquire);
        bool punchOk = true;
        if (punchEnabled.load(std::memory_order_acquire))
        {
            const int b = currentBar1Based;
            punchOk = (b >= punchStartBar.load() && b <= punchEndBar.load());
        }
        const bool shouldRec = armed && globalRec && playing && punchOk;
        const bool wasRec = isRecordingNow.exchange(shouldRec, std::memory_order_acq_rel);
        if (!wasRec && shouldRec)
        {
            // Inizio nuova registrazione sul take attivo: reset lunghezza se partiamo da 0
            const int t = juce::jlimit(0, kMaxTakes - 1, activeTake.load(std::memory_order_acquire));
            if (playheadSample.load(std::memory_order_acquire) == 0)
                takeLengthSamples[t].store(0, std::memory_order_release);
        }
    }

    void feedAudioInput(const float* inL, const float* inR, int numSamples) noexcept
    {
        if (numSamples <= 0 || inL == nullptr) return;
        int wr = inRingWrite.load(std::memory_order_relaxed);
        for (int i = 0; i < numSamples; ++i)
        {
            const size_t idx = static_cast<size_t>(wr % kInRingSize);
            inRingL[idx] = inL[i];
            inRingR[idx] = (inR != nullptr) ? inR[i] : inL[i];
            ++wr;
        }
        inRingWrite.store(wr, std::memory_order_release);
    }

    void processBlock(float* left, float* right, int numSamples) noexcept override
    {
        if (left == nullptr || numSamples <= 0) return;
        const int n = std::min(numSamples, kScratchMax);
        const int wr = inRingWrite.load(std::memory_order_acquire);
        int rd = inRingRead.load(std::memory_order_relaxed);
        if (wr - rd > kInRingSize)
            rd = wr - kInRingSize;
        const int avail = std::max(0, wr - rd);
        const int takeIn = std::min(n, avail);
        for (int i = 0; i < takeIn; ++i)
        {
            const size_t idx = static_cast<size_t>((rd + i) % kInRingSize);
            scratchInL[static_cast<size_t>(i)] = inRingL[idx];
            scratchInR[static_cast<size_t>(i)] = inRingR[idx];
        }
        if (takeIn > 0)
        {
            for (int i = takeIn; i < n; ++i)
            {
                scratchInL[static_cast<size_t>(i)] = 0.0f;
                scratchInR[static_cast<size_t>(i)] = 0.0f;
            }
            inRingRead.store(rd + takeIn, std::memory_order_release);
            hasFreshInput = n;
        }
        else
        {
            hasFreshInput = 0;
        }
        const int t = juce::jlimit(0, kMaxTakes - 1, activeTake.load(std::memory_order_acquire));
        const bool rec = isRecordingNow.load(std::memory_order_acquire);
        const bool suppressed = isSequencerClockSuppressed();
        const bool play = transportPlaying.load(std::memory_order_acquire) && !suppressed;
        const bool muted = isMuted.load(std::memory_order_acquire);
        const int mon = suppressed ? 0 : monitorMode.load(std::memory_order_acquire); // 0=Off, 1=Auto, 2=Direct
        const float g = gain.load(std::memory_order_acquire);

        int pos = playheadSample.load(std::memory_order_acquire);
        int takeLen = takeLengthSamples[t].load(std::memory_order_acquire);

        // 1. Registrazione lineare nel Take attivo
        if (rec && hasFreshInput > 0)
        {
            const int writable = std::min(n, kMaxTakeSamples - pos);
            if (writable > 0)
            {
                std::copy_n(scratchInL.data(), writable, takeL[t].data() + pos);
                std::copy_n(scratchInR.data(), writable, takeR[t].data() + pos);
                takeLen = std::max(takeLen, pos + writable);
                takeLengthSamples[t].store(takeLen, std::memory_order_release);
            }
        }

        // 2. Playback non-distruttivo con Trim + Fade-In / Fade-Out
        if (play && !rec && !muted && takeLen > 0)
        {
            const int trimS = juce::jlimit(0, takeLen - 1, juce::roundToInt(trimStartNorm.load() * static_cast<float>(takeLen)));
            const int trimE = juce::jlimit(trimS + 1, takeLen, juce::roundToInt(trimEndNorm.load() * static_cast<float>(takeLen)));
            const int span = std::max(1, trimE - trimS);
            const int fadeInSamp = std::max(16, juce::roundToInt(fadeInNorm.load() * static_cast<float>(span)));
            const int fadeOutSamp = std::max(16, juce::roundToInt(fadeOutNorm.load() * static_cast<float>(span)));

            for (int i = 0; i < numSamples; ++i)
            {
                const int idx = pos + i;
                if (idx >= trimS && idx < trimE)
                {
                    float fade = 1.0f;
                    const int rel = idx - trimS;
                    const int rem = trimE - 1 - idx;
                    if (rel < fadeInSamp)
                        fade = std::min(fade, static_cast<float>(rel) / static_cast<float>(fadeInSamp));
                    if (rem < fadeOutSamp)
                        fade = std::min(fade, static_cast<float>(rem) / static_cast<float>(fadeOutSamp));

                    left[i] += takeL[t][static_cast<size_t>(idx)] * g * fade;
                    if (right != nullptr)
                        right[i] += takeR[t][static_cast<size_t>(idx)] * g * fade;
                }
            }
        }

        // 3. Monitoring (Direct o Auto quando armato)
        const bool monActive = (mon == 2) || (mon == 1 && (rec || recArmed.load(std::memory_order_acquire)));
        if (monActive && hasFreshInput > 0 && !muted)
        {
            for (int i = 0; i < n; ++i)
            {
                left[i] += scratchInL[static_cast<size_t>(i)] * g;
                if (right != nullptr)
                    right[i] += scratchInR[static_cast<size_t>(i)] * g;
            }
        }

        if (play)
        {
            pos += numSamples;
            if (pos >= kMaxTakeSamples)
                pos = 0;
            playheadSample.store(pos, std::memory_order_release);
        }
        hasFreshInput = 0;
    }

    void loadFromRetroBuffer(const float* srcL, const float* srcR, int numSamples) noexcept
    {
        if (srcL == nullptr || numSamples <= 0) return;
        const int t = juce::jlimit(0, kMaxTakes - 1, activeTake.load(std::memory_order_acquire));
        const int count = std::min(numSamples, kMaxTakeSamples);
        std::copy_n(srcL, count, takeL[t].data());
        if (srcR != nullptr)
            std::copy_n(srcR, count, takeR[t].data());
        else
            std::copy_n(srcL, count, takeR[t].data());
        takeLengthSamples[t].store(count, std::memory_order_release);
        trimStartNorm.store(0.0f);
        trimEndNorm.store(1.0f);
        playheadSample.store(0, std::memory_order_release);
    }

    void getWaveformPreview(float* outPeaks, int numBins) const noexcept
    {
        if (outPeaks == nullptr || numBins <= 0) return;
        const int t = juce::jlimit(0, kMaxTakes - 1, activeTake.load(std::memory_order_acquire));
        const int len = takeLengthSamples[t].load(std::memory_order_acquire);
        if (len <= 0)
        {
            std::fill_n(outPeaks, numBins, 0.0f);
            return;
        }
        const int binSize = std::max(1, len / numBins);
        for (int b = 0; b < numBins; ++b)
        {
            const int s0 = std::min(len - 1, b * binSize);
            const int s1 = std::min(len, s0 + binSize);
            float pk = 0.0f;
            for (int i = s0; i < s1; i += std::max(1, binSize / 8))
                pk = std::max(pk, std::abs(takeL[t][static_cast<size_t>(i)]));
            outPeaks[b] = juce::jlimit(0.0f, 1.0f, pk);
        }
    }

    void setParameter(const juce::String& paramKey, float normalizedValue) override
    {
        const float v = juce::jlimit(0.0f, 1.0f, normalizedValue);
        if (paramKey == "gain" || paramKey == "vol")
            gain.store(v * 2.0f);
        else if (paramKey == "trim_start")
            trimStartNorm.store(std::min(v, trimEndNorm.load() - 0.02f));
        else if (paramKey == "trim_end")
            trimEndNorm.store(std::max(v, trimStartNorm.load() + 0.02f));
        else if (paramKey == "fade_in")
            fadeInNorm.store(v * 0.4f);
        else if (paramKey == "fade_out")
            fadeOutNorm.store(v * 0.4f);
    }

    // Accessors UI
    int getActiveTake() const noexcept { return activeTake.load(std::memory_order_acquire); }
    void setActiveTake(int t) noexcept { activeTake.store(juce::jlimit(0, kMaxTakes - 1, t), std::memory_order_release); }
    int getTakeLengthSamples(int t) const noexcept { return (t >= 0 && t < kMaxTakes) ? takeLengthSamples[t].load(std::memory_order_acquire) : 0; }
    void clearActiveTake() noexcept
    {
        const int t = juce::jlimit(0, kMaxTakes - 1, activeTake.load());
        takeLengthSamples[t].store(0, std::memory_order_release);
        playheadSample.store(0, std::memory_order_release);
    }

    bool isRecArmed() const noexcept { return recArmed.load(std::memory_order_acquire); }
    void setRecArmed(bool a) noexcept { recArmed.store(a, std::memory_order_release); }
    bool isCurrentlyRecording() const noexcept { return isRecordingNow.load(std::memory_order_acquire); }
    int getMonitorMode() const noexcept { return monitorMode.load(std::memory_order_acquire); }
    void cycleMonitorMode() noexcept { monitorMode.store((monitorMode.load() + 1) % 3, std::memory_order_release); }
    bool isPunchEnabled() const noexcept { return punchEnabled.load(std::memory_order_acquire); }
    void setPunchEnabled(bool p) noexcept { punchEnabled.store(p, std::memory_order_release); }
    int getPunchStartBar() const noexcept { return punchStartBar.load(); }
    int getPunchEndBar() const noexcept { return punchEndBar.load(); }
    void setPunchRange(int sBar, int eBar) noexcept
    {
        punchStartBar.store(juce::jlimit(1, 32, sBar));
        punchEndBar.store(juce::jlimit(punchStartBar.load(), 32, eBar));
    }
    bool getMuted() const noexcept { return isMuted.load(); }
    void setMuted(bool m) noexcept { isMuted.store(m); }
    float getTrimStart() const noexcept { return trimStartNorm.load(); }
    float getTrimEnd() const noexcept { return trimEndNorm.load(); }
    float getFadeIn() const noexcept { return fadeInNorm.load(); }
    float getFadeOut() const noexcept { return fadeOutNorm.load(); }
    float getPlayheadNorm() const noexcept
    {
        const int t = juce::jlimit(0, kMaxTakes - 1, activeTake.load());
        const int len = takeLengthSamples[t].load();
        return (len > 0) ? juce::jlimit(0.0f, 1.0f, static_cast<float>(playheadSample.load()) / static_cast<float>(len)) : 0.0f;
    }

private:
    static constexpr int kScratchMax = 2048;
    static constexpr int kInRingSize = 16384;
    double sr = 48000.0;
    float envGain = 0.0f;
    int hasFreshInput = 0;

    std::array<std::vector<float>, kMaxTakes> takeL;
    std::array<std::vector<float>, kMaxTakes> takeR;
    std::array<std::atomic<int>, kMaxTakes> takeLengthSamples {};
    std::array<float, kInRingSize> inRingL {};
    std::array<float, kInRingSize> inRingR {};
    std::atomic<int> inRingWrite { 0 };
    std::atomic<int> inRingRead { 0 };
    std::array<float, kScratchMax> scratchInL {};
    std::array<float, kScratchMax> scratchInR {};

    std::atomic<int> activeTake { 0 };
    std::atomic<int> playheadSample { 0 };
    std::atomic<int> currentBar { 1 };
    std::atomic<bool> transportPlaying { true };
    std::atomic<bool> recArmed { true };
    std::atomic<bool> isRecordingNow { false };
    std::atomic<int> monitorMode { 1 }; // 0=Off, 1=Auto, 2=Direct
    std::atomic<bool> punchEnabled { false };
    std::atomic<int> punchStartBar { 1 };
    std::atomic<int> punchEndBar { 5 };
    std::atomic<bool> isMuted { false };
    std::atomic<float> gain { 1.0f };
    std::atomic<float> bpm { 120.0f };
    std::atomic<float> trimStartNorm { 0.0f };
    std::atomic<float> trimEndNorm { 1.0f };
    std::atomic<float> fadeInNorm { 0.01f };
    std::atomic<float> fadeOutNorm { 0.01f };
};

} // namespace mimo::dsp
