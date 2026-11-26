#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>
#include "../../NodeAudioProcessor.h"
#include <array>
#include <atomic>
#include <vector>
#include <cmath>

namespace mimo::dsp
{

/**
 * @brief Equalizzatore a 3 bande Bi-quad (Low Shelf 120Hz, Mid Bell 1kHz, High Shelf 5kHz)
 * Real-time safe, privo di allocazioni dinamiche nel callback audio.
 */
class ChannelEQ
{
public:
    ChannelEQ() = default;

    void reset(double sampleRate) noexcept
    {
        sr = std::max(8000.0, sampleRate);
        low.reset();
        mid.reset();
        high.reset();
        updateCoeffs();
    }

    void setGains(float lowDb, float midDb, float highDb) noexcept
    {
        gainLow = juce::jlimit(-18.0f, 18.0f, lowDb);
        gainMid = juce::jlimit(-18.0f, 18.0f, midDb);
        gainHigh = juce::jlimit(-18.0f, 18.0f, highDb);
        updateCoeffs();
    }

    void process(float& sampleL, float& sampleR) noexcept
    {
        if (std::abs(gainLow) > 0.05f)  low.process(sampleL, sampleR);
        if (std::abs(gainMid) > 0.05f)  mid.process(sampleL, sampleR);
        if (std::abs(gainHigh) > 0.05f) high.process(sampleL, sampleR);
    }

private:
    struct Biquad
    {
        float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f;
        float x1L = 0.0f, x2L = 0.0f, y1L = 0.0f, y2L = 0.0f;
        float x1R = 0.0f, x2R = 0.0f, y1R = 0.0f, y2R = 0.0f;

        void reset() noexcept
        {
            x1L = x2L = y1L = y2L = 0.0f;
            x1R = x2R = y1R = y2R = 0.0f;
        }

        void process(float& sL, float& sR) noexcept
        {
            const float outL = b0 * sL + b1 * x1L + b2 * x2L - a1 * y1L - a2 * y2L;
            x2L = x1L; x1L = sL; y2L = y1L; y1L = outL;
            sL = outL;

            const float outR = b0 * sR + b1 * x1R + b2 * x2R - a1 * y1R - a2 * y2R;
            x2R = x1R; x1R = sR; y2R = y1R; y1R = outR;
            sR = outR;
        }
    };

    void updateCoeffs() noexcept
    {
        // 1. Low Shelf @ 120 Hz
        {
            const float A = std::pow(10.0f, gainLow / 40.0f);
            const float w0 = 2.0f * 3.14159265f * 120.0f / static_cast<float>(sr);
            const float cosw0 = std::cos(w0);
            const float sinw0 = std::sin(w0);
            const float alpha = sinw0 * 0.5f * std::sqrt(2.0f);
            const float twoSqrtAAlpha = 2.0f * std::sqrt(A) * alpha;
            const float a0 = (A + 1.0f) + (A - 1.0f) * cosw0 + twoSqrtAAlpha;
            low.b0 = (A * ((A + 1.0f) - (A - 1.0f) * cosw0 + twoSqrtAAlpha)) / a0;
            low.b1 = (2.0f * A * ((A - 1.0f) - (A + 1.0f) * cosw0)) / a0;
            low.b2 = (A * ((A + 1.0f) - (A - 1.0f) * cosw0 - twoSqrtAAlpha)) / a0;
            low.a1 = (-2.0f * ((A - 1.0f) + (A + 1.0f) * cosw0)) / a0;
            low.a2 = ((A + 1.0f) + (A - 1.0f) * cosw0 - twoSqrtAAlpha) / a0;
        }
        // 2. Mid Peaking @ 1000 Hz (Q = 1.0)
        {
            const float A = std::pow(10.0f, gainMid / 40.0f);
            const float w0 = 2.0f * 3.14159265f * 1000.0f / static_cast<float>(sr);
            const float cosw0 = std::cos(w0);
            const float alpha = std::sin(w0) / 2.0f;
            const float a0 = 1.0f + alpha / A;
            mid.b0 = (1.0f + alpha * A) / a0;
            mid.b1 = (-2.0f * cosw0) / a0;
            mid.b2 = (1.0f - alpha * A) / a0;
            mid.a1 = (-2.0f * cosw0) / a0;
            mid.a2 = (1.0f - alpha / A) / a0;
        }
        // 3. High Shelf @ 5000 Hz
        {
            const float A = std::pow(10.0f, gainHigh / 40.0f);
            const float w0 = 2.0f * 3.14159265f * 5000.0f / static_cast<float>(sr);
            const float cosw0 = std::cos(w0);
            const float sinw0 = std::sin(w0);
            const float alpha = sinw0 * 0.5f * std::sqrt(2.0f);
            const float twoSqrtAAlpha = 2.0f * std::sqrt(A) * alpha;
            const float a0 = (A + 1.0f) - (A - 1.0f) * cosw0 + twoSqrtAAlpha;
            high.b0 = (A * ((A + 1.0f) + (A - 1.0f) * cosw0 + twoSqrtAAlpha)) / a0;
            high.b1 = (-2.0f * A * ((A - 1.0f) + (A + 1.0f) * cosw0)) / a0;
            high.b2 = (A * ((A + 1.0f) + (A - 1.0f) * cosw0 - twoSqrtAAlpha)) / a0;
            high.a1 = (2.0f * ((A - 1.0f) - (A + 1.0f) * cosw0)) / a0;
            high.a2 = ((A + 1.0f) - (A - 1.0f) * cosw0 - twoSqrtAAlpha) / a0;
        }
    }

    double sr = 48000.0;
    float gainLow = 0.0f;
    float gainMid = 0.0f;
    float gainHigh = 0.0f;
    Biquad low, mid, high;
};

/**
 * @brief Canale Stereo del Song Part Mixer
 */
struct MixerChannelDSP
{
    std::atomic<float> volume { 1.0f };   // 0.0 a 1.5 (100% nominale)
    std::atomic<float> pan { 0.0f };      // -1.0 (L) a +1.0 (R)
    std::atomic<float> eqLow { 0.0f };    // -18 a +18 dB
    std::atomic<float> eqMid { 0.0f };    // -18 a +18 dB
    std::atomic<float> eqHigh { 0.0f };   // -18 a +18 dB
    std::atomic<bool> mute { false };
    std::atomic<bool> solo { false };
    std::atomic<float> peakMeter { 0.0f };

    std::vector<float> inBufferL;
    std::vector<float> inBufferR;
    ChannelEQ eq;

    void reset(double sampleRate)
    {
        inBufferL.assign(2048, 0.0f);
        inBufferR.assign(2048, 0.0f);
        eq.reset(sampleRate);
    }
};

/**
 * @brief SongPartMixerProcessor (P.8)
 * Mixer multi-canale espandibile a strip verticali per parti di canzone.
 * Supporta fino a 16 canali stereo indipendenti con Volume, Pan a potenza costante,
 * EQ a 3 bande, Mute, Solo bus e Master Out.
 */
class SongPartMixerProcessor : public mimo::audio::NodeAudioProcessor
{
public:
    static constexpr int maxChannels = 32;

    SongPartMixerProcessor()
    {
        for (int i = 0; i < maxChannels; ++i)
        {
            channels[static_cast<size_t>(i)].reset(sampleRate);
        }
        activeChannelCount.store(4); // Default 4 tracce (Batteria, Basso, Lead, Chords)
    }

    void reset(double newSampleRate) override
    {
        sampleRate = std::max(8000.0, newSampleRate);
        for (auto& ch : channels)
        {
            ch.reset(sampleRate);
        }
        peakAccumulator.store(0.0f);
    }

    void setActiveChannels(int count) noexcept
    {
        activeChannelCount.store(juce::jlimit(1, maxChannels, count));
    }

    int getActiveChannels() const noexcept
    {
        return activeChannelCount.load();
    }

    void setChannelVolume(int chIdx, float vol) noexcept
    {
        if (chIdx >= 0 && chIdx < maxChannels)
            channels[static_cast<size_t>(chIdx)].volume.store(juce::jlimit(0.0f, 2.0f, vol));
    }

    float getChannelVolume(int chIdx) const noexcept
    {
        if (chIdx >= 0 && chIdx < maxChannels)
            return channels[static_cast<size_t>(chIdx)].volume.load();
        return 1.0f;
    }

    void setChannelPan(int chIdx, float pan) noexcept
    {
        if (chIdx >= 0 && chIdx < maxChannels)
            channels[static_cast<size_t>(chIdx)].pan.store(juce::jlimit(-1.0f, 1.0f, pan));
    }

    float getChannelPan(int chIdx) const noexcept
    {
        if (chIdx >= 0 && chIdx < maxChannels)
            return channels[static_cast<size_t>(chIdx)].pan.load();
        return 0.0f;
    }

    void setChannelMute(int chIdx, bool mute) noexcept
    {
        if (chIdx >= 0 && chIdx < maxChannels)
            channels[static_cast<size_t>(chIdx)].mute.store(mute);
    }

    bool getChannelMute(int chIdx) const noexcept
    {
        if (chIdx >= 0 && chIdx < maxChannels)
            return channels[static_cast<size_t>(chIdx)].mute.load();
        return false;
    }

    void setChannelSolo(int chIdx, bool solo) noexcept
    {
        if (chIdx >= 0 && chIdx < maxChannels)
            channels[static_cast<size_t>(chIdx)].solo.store(solo);
    }

    bool getChannelSolo(int chIdx) const noexcept
    {
        if (chIdx >= 0 && chIdx < maxChannels)
            return channels[static_cast<size_t>(chIdx)].solo.load();
        return false;
    }

    void setChannelEQ(int chIdx, float lowDb, float midDb, float highDb) noexcept
    {
        if (chIdx >= 0 && chIdx < maxChannels)
        {
            auto& ch = channels[static_cast<size_t>(chIdx)];
            ch.eqLow.store(lowDb);
            ch.eqMid.store(midDb);
            ch.eqHigh.store(highDb);
            ch.eq.setGains(lowDb, midDb, highDb);
        }
    }

    float getChannelPeak(int chIdx) const noexcept
    {
        if (chIdx >= 0 && chIdx < maxChannels)
            return channels[static_cast<size_t>(chIdx)].peakMeter.load();
        return 0.0f;
    }

    /**
     * @brief Pulisce i buffer di ingresso prima di raccogliere l'audio dai cavi attivi
     */
    void clearChannelInputs(int numSamples) noexcept
    {
        const int count = std::min(numSamples, 2048);
        for (auto& ch : channels)
        {
            juce::FloatVectorOperations::clear(ch.inBufferL.data(), count);
            juce::FloatVectorOperations::clear(ch.inBufferR.data(), count);
        }
    }

    /**
     * @brief Aggiunge campioni al buffer di un canale specifico
     */
    void addChannelInput(int chIdx, const float* inL, const float* inR, int numSamples) noexcept
    {
        if (chIdx < 0 || chIdx >= maxChannels || inL == nullptr) return;
        const int count = std::min(numSamples, 2048);
        auto& ch = channels[static_cast<size_t>(chIdx)];
        juce::FloatVectorOperations::add(ch.inBufferL.data(), inL, count);
        if (inR != nullptr)
            juce::FloatVectorOperations::add(ch.inBufferR.data(), inR, count);
        else
            juce::FloatVectorOperations::add(ch.inBufferR.data(), inL, count);
    }

    void processBlock(float* left, float* right, int numSamples) override
    {
        if (left == nullptr || numSamples <= 0) return;
        const int count = std::min(numSamples, 2048);

        // Pulisci il buffer d'uscita
        juce::FloatVectorOperations::clear(left, count);
        if (right != nullptr)
            juce::FloatVectorOperations::clear(right, count);

        const int numCh = activeChannelCount.load(std::memory_order_relaxed);

        // Verifica se almeno un canale ha Solo attivo
        bool anySolo = false;
        for (int i = 0; i < numCh; ++i)
        {
            if (channels[static_cast<size_t>(i)].solo.load(std::memory_order_relaxed))
            {
                anySolo = true;
                break;
            }
        }

        float maxPeak = 0.0f;

        // Somma ogni canale con Volume, Pan, EQ, Mute e Solo
        for (int i = 0; i < numCh; ++i)
        {
            auto& ch = channels[static_cast<size_t>(i)];

            const bool isSolo = ch.solo.load(std::memory_order_relaxed);
            const bool isMute = ch.mute.load(std::memory_order_relaxed);

            // Logica Solo/Mute
            if (anySolo && !isSolo) continue;
            if (isMute) continue;

            const float vol = ch.volume.load(std::memory_order_relaxed);
            const float panVal = ch.pan.load(std::memory_order_relaxed);

            // Equal power panning (-1.0 = L, 0.0 = C, +1.0 = R)
            const float panAngle = (panVal + 1.0f) * 0.25f * 3.14159265f;
            const float gainL = std::cos(panAngle) * vol;
            const float gainR = std::sin(panAngle) * vol;

            float chPeak = 0.0f;

            for (int s = 0; s < count; ++s)
            {
                float sL = ch.inBufferL[static_cast<size_t>(s)];
                float sR = ch.inBufferR[static_cast<size_t>(s)];

                // Processa EQ
                ch.eq.process(sL, sR);

                const float outL = sL * gainL;
                const float outR = sR * gainR;

                left[s] += outL;
                if (right != nullptr)
                    right[s] += outR;

                chPeak = std::max(chPeak, std::max(std::abs(outL), std::abs(outR)));
            }

            ch.peakMeter.store(chPeak, std::memory_order_relaxed);
            maxPeak = std::max(maxPeak, chPeak);
        }

        // Master output gain
        const float mg = outputGain.load(std::memory_order_relaxed);
        if (std::abs(mg - 1.0f) > 0.001f)
        {
            juce::FloatVectorOperations::multiply(left, mg, count);
            if (right != nullptr)
                juce::FloatVectorOperations::multiply(right, mg, count);
        }

        peakAccumulator.store(maxPeak, std::memory_order_relaxed);
    }

    void setParameter(const juce::String& paramKey, float normalizedValue) override
    {
        // Supporta chiavi del tipo "ch1.vol", "ch2.pan", "ch3.mute", "ch1.low", "master"
        if (paramKey == "master" || paramKey == "vol" || paramKey == "volume")
        {
            outputGain.store(normalizedValue * 1.5f);
        }
        else if (paramKey.startsWith("ch"))
        {
            const int dotIdx = paramKey.indexOfChar('.');
            if (dotIdx > 2)
            {
                const int chNum = paramKey.substring(2, dotIdx).getIntValue() - 1;
                const juce::String subParam = paramKey.substring(dotIdx + 1);
                if (chNum >= 0 && chNum < maxChannels)
                {
                    if (subParam == "vol")
                        setChannelVolume(chNum, normalizedValue * 1.5f);
                    else if (subParam == "pan")
                        setChannelPan(chNum, (normalizedValue - 0.5f) * 2.0f);
                    else if (subParam == "low")
                    {
                        auto& ch = channels[static_cast<size_t>(chNum)];
                        ch.eqLow.store((normalizedValue - 0.5f) * 36.0f);
                        ch.eq.setGains(ch.eqLow.load(), ch.eqMid.load(), ch.eqHigh.load());
                    }
                    else if (subParam == "mid")
                    {
                        auto& ch = channels[static_cast<size_t>(chNum)];
                        ch.eqMid.store((normalizedValue - 0.5f) * 36.0f);
                        ch.eq.setGains(ch.eqLow.load(), ch.eqMid.load(), ch.eqHigh.load());
                    }
                    else if (subParam == "high")
                    {
                        auto& ch = channels[static_cast<size_t>(chNum)];
                        ch.eqHigh.store((normalizedValue - 0.5f) * 36.0f);
                        ch.eq.setGains(ch.eqLow.load(), ch.eqMid.load(), ch.eqHigh.load());
                    }
                    else if (subParam == "mute")
                        setChannelMute(chNum, normalizedValue > 0.5f);
                    else if (subParam == "solo")
                        setChannelSolo(chNum, normalizedValue > 0.5f);
                }
            }
        }
    }

private:
    double sampleRate = 44100.0;
    std::atomic<float> peakAccumulator { 0.0f };
    std::atomic<int> activeChannelCount { 4 };
    std::array<MixerChannelDSP, maxChannels> channels;
};

} // namespace mimo::dsp
