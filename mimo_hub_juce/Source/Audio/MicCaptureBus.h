#pragma once

#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <atomic>
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace mimo::audio
{

/**
 * MicCaptureBus
 * Lock-free Single-Producer Multi-Consumer audio ring buffer for microphone capture.
 * - Zero mutexes, zero heap allocations on push/read.
 * - Supports multi-channel selection (Auto / Ch1 / Ch2 / MonoMix), software gain,
 *   gentle 20 Hz DC-blocker, and clipping telemetry.
 * - Provides both raw native-rate reads (for VocalSketch analysis/playback)
 *   and adaptive cubic-Hermite clock-drift-compensated resampling consumers
 *   (for hw-mic, TimelineRecorder, VocalAudioTrackNode, Windscape/Harp).
 */
class MicCaptureBus
{
public:
    static constexpr int kCapacity = 65536; // ~1.36s @ 48 kHz
    static constexpr uint64_t kMask = static_cast<uint64_t>(kCapacity - 1);

    enum class ChannelMode : int
    {
        Auto = 0,
        Ch1 = 1,
        Ch2 = 2,
        MonoMix = 3
    };

    struct Consumer
    {
        uint64_t readPos = 0;
        double fracPos = 0.0;
        bool primed = false;
        float lastSample = 0.0f;

        void reset() noexcept
        {
            readPos = 0;
            fracPos = 0.0;
            primed = false;
            lastSample = 0.0f;
        }

        void snapToLatest(const MicCaptureBus& bus, double targetSampleRate = 48000.0) noexcept
        {
            const uint64_t wr = bus.getWritePos();
            const double srcSr = bus.getSourceSampleRate();
            const uint64_t lead = static_cast<uint64_t>(std::clamp(static_cast<int>(std::max(srcSr, targetSampleRate) * 0.012), 128, 2048));
            readPos = (wr > lead) ? (wr - lead) : 0;
            fracPos = 0.0;
            primed = true;
            lastSample = 0.0f;
        }

        int readResampled(const MicCaptureBus& bus, float* outMono, int outSamples, double targetSampleRate) noexcept
        {
            if (outMono == nullptr || outSamples <= 0)
                return 0;

            const uint64_t wr = bus.getWritePos();
            const double srcSr = std::max(8000.0, bus.getSourceSampleRate());
            const double dstSr = std::max(8000.0, targetSampleRate);
            const double targetLead = static_cast<double>(std::clamp(static_cast<int>(srcSr * 0.014), 192, 2048));

            if (wr < 8)
            {
                juce::FloatVectorOperations::clear(outMono, outSamples);
                return 0;
            }

            if (!primed || wr < readPos || (wr - readPos) > static_cast<uint64_t>(kCapacity - 2048))
            {
                const uint64_t lead = static_cast<uint64_t>(targetLead);
                readPos = (wr > lead) ? (wr - lead) : 0;
                fracPos = 0.0;
                primed = true;
            }

            const double avail = static_cast<double>(wr - readPos) - fracPos;
            if (avail < 4.0)
            {
                for (int i = 0; i < outSamples; ++i)
                {
                    lastSample *= 0.90f;
                    outMono[i] = lastSample;
                }
                return 0;
            }

            const double errNorm = std::clamp((avail - targetLead) / targetLead, -1.0, 1.0);
            const double driftTrim = 1.0 + errNorm * 0.004; // +-0.4% max (< 7 cents)
            const double stepRatio = (srcSr / dstSr) * driftTrim;

            int produced = 0;
            for (int i = 0; i < outSamples; ++i)
            {
                while (fracPos >= 1.0)
                {
                    fracPos -= 1.0;
                    ++readPos;
                }

                if (readPos + 2 >= wr)
                {
                    lastSample *= 0.90f;
                    outMono[i] = lastSample;
                    continue;
                }

                const uint64_t idxM1 = (readPos > 0) ? (readPos - 1) : 0;
                const float ym1 = bus.readSampleAt(idxM1);
                const float y0  = bus.readSampleAt(readPos);
                const float y1  = bus.readSampleAt(readPos + 1);
                const float y2  = bus.readSampleAt(readPos + 2);

                const float t = static_cast<float>(fracPos);
                const float c0 = y0;
                const float c1 = 0.5f * (y1 - ym1);
                const float c2 = ym1 - 2.5f * y0 + 2.0f * y1 - 0.5f * y2;
                const float c3 = 0.5f * (y2 - ym1) + 1.5f * (y0 - y1);
                const float s = juce::jlimit(-1.0f, 1.0f, ((c3 * t + c2) * t + c1) * t + c0);

                lastSample = s;
                outMono[i] = s;
                fracPos += stepRatio;
                ++produced;
            }

            return produced;
        }
    };

    MicCaptureBus()
    {
        ring.fill(0.0f);
        chSmoothedPeak.fill(0.0f);
    }

    void reset() noexcept
    {
        writePos.store(0, std::memory_order_release);
        dcPrevIn = 0.0f;
        dcPrevOut = 0.0f;
        chSmoothedPeak.fill(0.0f);
        latestPeak.store(0.0f, std::memory_order_relaxed);
        latestRms.store(0.0f, std::memory_order_relaxed);
        clippingWarning.store(false, std::memory_order_relaxed);
    }

    void setChannelMode(int mode) noexcept
    {
        channelMode.store(juce::jlimit(0, 3, mode), std::memory_order_relaxed);
    }

    int getChannelMode() const noexcept
    {
        return channelMode.load(std::memory_order_relaxed);
    }

    void setInputGainDb(float db) noexcept
    {
        const float clamped = juce::jlimit(-12.0f, 24.0f, db);
        inputGainDb.store(clamped, std::memory_order_relaxed);
        inputGainLinear.store(std::pow(10.0f, clamped / 20.0f), std::memory_order_relaxed);
    }

    float getInputGainDb() const noexcept
    {
        return inputGainDb.load(std::memory_order_relaxed);
    }

    void setPhysicalEngineInputActive(bool active) noexcept
    {
        physicalEngineInputActive.store(active, std::memory_order_release);
    }

    bool isPhysicalEngineInputActive() const noexcept
    {
        return physicalEngineInputActive.load(std::memory_order_acquire);
    }

    int pushBlock(const float* const* channels,
                  int numChannels,
                  int numSamples,
                  double sourceSr,
                  float* outMonoScratch = nullptr,
                  int scratchCap = 0) noexcept
    {
        if (channels == nullptr || numChannels <= 0 || numSamples <= 0)
            return 0;

        if (sourceSr > 1000.0)
        {
            sourceSampleRate.store(sourceSr, std::memory_order_release);
            lowBandwidthSuspected.store(sourceSr <= 22050.0, std::memory_order_relaxed);
        }

        const int chCount = std::min(4, numChannels);
        int validChannels[4] {};
        int numValid = 0;
        for (int c = 0; c < chCount; ++c)
        {
            if (channels[c] == nullptr)
                continue;
            validChannels[numValid++] = c;
            const auto rng = juce::FloatVectorOperations::findMinAndMax(channels[c], numSamples);
            const float pk = std::max(std::abs(rng.getStart()), std::abs(rng.getEnd()));
            chSmoothedPeak[static_cast<size_t>(c)] = std::max(pk, chSmoothedPeak[static_cast<size_t>(c)] * 0.96f);
        }

        if (numValid == 0)
            return 0;

        const auto mode = static_cast<ChannelMode>(channelMode.load(std::memory_order_relaxed));
        int chA = validChannels[0];
        int chB = -1;

        if (mode == ChannelMode::Ch1)
        {
            chA = validChannels[0];
        }
        else if (mode == ChannelMode::Ch2)
        {
            chA = (numChannels > 1 && channels[1] != nullptr) ? 1 : validChannels[0];
        }
        else if (mode == ChannelMode::MonoMix)
        {
            chA = -1; // special flag: average all valid channels
        }
        else // Auto: pick active channel, or average stereo if both active within ~6 dB
        {
            int bestC = validChannels[0];
            float bestPk = chSmoothedPeak[static_cast<size_t>(bestC)];
            for (int k = 1; k < numValid; ++k)
            {
                const int c = validChannels[k];
                if (chSmoothedPeak[static_cast<size_t>(c)] > bestPk)
                {
                    bestPk = chSmoothedPeak[static_cast<size_t>(c)];
                    bestC = c;
                }
            }
            chA = bestC;
            if (numValid >= 2 && channels[0] != nullptr && channels[1] != nullptr)
            {
                const float p0 = chSmoothedPeak[0];
                const float p1 = chSmoothedPeak[1];
                if (p0 > 0.002f && p1 > 0.002f && std::min(p0, p1) >= std::max(p0, p1) * 0.45f)
                {
                    chA = 0;
                    chB = 1;
                }
            }
        }

        const float gain = inputGainLinear.load(std::memory_order_relaxed);
        const float invValid = 1.0f / static_cast<float>(numValid);
        uint64_t wr = writePos.load(std::memory_order_relaxed);

        float peakOut = 0.0f;
        double sumSq = 0.0;
        bool clipped = false;

        for (int i = 0; i < numSamples; ++i)
        {
            float raw = 0.0f;
            if (chA == -1)
            {
                for (int k = 0; k < numValid; ++k)
                    raw += channels[validChannels[k]][i];
                raw *= invValid;
            }
            else if (chB >= 0)
            {
                raw = 0.5f * (channels[chA][i] + channels[chB][i]);
            }
            else
            {
                raw = channels[chA][i];
            }

            if (!std::isfinite(raw))
                raw = 0.0f;

            // Gentle 1st-order DC-blocker (~20 Hz @ 48 kHz) — zero impact on voice/bass/whistle
            float dc = raw - dcPrevIn + 0.997f * dcPrevOut;
            if (std::abs(dc) < 1.0e-18f)
                dc = 0.0f;
            dcPrevIn = raw;
            dcPrevOut = dc;

            float s = dc * gain;
            const float absS = std::abs(s);
            if (absS >= 0.98f)
                clipped = true;
            if (absS > 0.95f)
            {
                const float sign = (s >= 0.0f) ? 1.0f : -1.0f;
                s = sign * (0.95f + 0.05f * std::tanh((absS - 0.95f) * 20.0f));
            }
            s = juce::jlimit(-1.0f, 1.0f, s);

            ring[static_cast<size_t>(wr & kMask)] = s;
            ++wr;

            if (outMonoScratch != nullptr && i < scratchCap)
                outMonoScratch[i] = s;

            peakOut = std::max(peakOut, std::abs(s));
            sumSq += static_cast<double>(s) * static_cast<double>(s);
        }

        writePos.store(wr, std::memory_order_release);
        const float rms = static_cast<float>(std::sqrt(sumSq / static_cast<double>(numSamples)));
        latestPeak.store(peakOut, std::memory_order_relaxed);
        latestRms.store(rms, std::memory_order_relaxed);
        if (clipped)
            clippingWarning.store(true, std::memory_order_relaxed);
        else if (peakOut < 0.85f)
            clippingWarning.store(false, std::memory_order_relaxed);
        pushCounter.fetch_add(1, std::memory_order_relaxed);

        return numSamples;
    }

    int readRaw(uint64_t& cursor, float* outMono, int maxSamples, double& outSourceSr) const noexcept
    {
        outSourceSr = sourceSampleRate.load(std::memory_order_acquire);
        if (outMono == nullptr || maxSamples <= 0)
            return 0;

        const uint64_t wr = writePos.load(std::memory_order_acquire);
        if (wr <= cursor)
            return 0;

        uint64_t avail = wr - cursor;
        if (avail > static_cast<uint64_t>(kCapacity - 1024))
        {
            cursor = wr - static_cast<uint64_t>(kCapacity - 1024);
            avail = wr - cursor;
        }

        const int count = static_cast<int>(std::min<uint64_t>(avail, static_cast<uint64_t>(maxSamples)));
        for (int i = 0; i < count; ++i)
            outMono[i] = ring[static_cast<size_t>((cursor + static_cast<uint64_t>(i)) & kMask)];

        cursor += static_cast<uint64_t>(count);
        return count;
    }

    float readSampleAt(uint64_t pos) const noexcept
    {
        return ring[static_cast<size_t>(pos & kMask)];
    }

    uint64_t getWritePos() const noexcept { return writePos.load(std::memory_order_acquire); }
    double getSourceSampleRate() const noexcept { return sourceSampleRate.load(std::memory_order_acquire); }
    float getLatestPeak() const noexcept { return latestPeak.load(std::memory_order_relaxed); }
    float getLatestRms() const noexcept { return latestRms.load(std::memory_order_relaxed); }
    bool isLowBandwidthSuspected() const noexcept { return lowBandwidthSuspected.load(std::memory_order_relaxed); }
    bool isClipping() const noexcept { return clippingWarning.load(std::memory_order_relaxed); }
    uint64_t getPushCounter() const noexcept { return pushCounter.load(std::memory_order_relaxed); }

    // Lock-free hw-mic modulation & trigger handoff (Mic thread -> AudioEngine thread)
    void setRealtimeModulation(float pitchCv, float envCv, float gate, bool triggered, float trigVel) noexcept
    {
        modPitchCv.store(juce::jlimit(0.0f, 1.0f, pitchCv), std::memory_order_relaxed);
        modEnvCv.store(juce::jlimit(0.0f, 1.0f, envCv), std::memory_order_relaxed);
        modGate.store(juce::jlimit(0.0f, 1.0f, gate), std::memory_order_relaxed);
        if (triggered)
        {
            modTriggerVel.store(juce::jlimit(0.05f, 1.0f, trigVel), std::memory_order_relaxed);
            modTriggerPending.store(true, std::memory_order_release);
        }
    }

    void pullRealtimeModulation(float& outPitch, float& outEnv, float& outGate, bool& outTriggered, float& outTrigVel) noexcept
    {
        outPitch = modPitchCv.load(std::memory_order_relaxed);
        outEnv = modEnvCv.load(std::memory_order_relaxed);
        outGate = modGate.load(std::memory_order_relaxed);
        outTriggered = modTriggerPending.exchange(false, std::memory_order_acq_rel);
        outTrigVel = modTriggerVel.load(std::memory_order_relaxed);
    }

private:
    std::array<float, kCapacity> ring {};
    std::atomic<uint64_t> writePos { 0 };
    std::atomic<double> sourceSampleRate { 48000.0 };
    std::atomic<int> channelMode { 0 };
    std::atomic<float> inputGainDb { 0.0f };
    std::atomic<float> inputGainLinear { 1.0f };
    std::atomic<bool> physicalEngineInputActive { false };
    std::atomic<bool> lowBandwidthSuspected { false };
    std::atomic<bool> clippingWarning { false };
    std::atomic<float> latestPeak { 0.0f };
    std::atomic<float> latestRms { 0.0f };
    std::atomic<uint64_t> pushCounter { 0 };

    std::array<float, 4> chSmoothedPeak {};
    float dcPrevIn = 0.0f;
    float dcPrevOut = 0.0f;

    std::atomic<float> modPitchCv { 0.0f };
    std::atomic<float> modEnvCv { 0.0f };
    std::atomic<float> modGate { 0.0f };
    std::atomic<float> modTriggerVel { 0.0f };
    std::atomic<bool> modTriggerPending { false };
};

} // namespace mimo::audio
