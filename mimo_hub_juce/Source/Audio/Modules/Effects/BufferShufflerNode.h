#pragma once

#include "../../NodeAudioProcessor.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <vector>
#include <cmath>
#include <random>
#include <algorithm>

namespace mimo::dsp
{

/**
 * BufferShufflerNode - Tempo-Synced Beat Repeat & Buffer Glitch (Bespoke-style)
 * Mantiene un buffer circolare di registrazione e attiva ripetizioni ritmiche,
 * micro-stutter e shuffle probabilistico sincronizzato ai BPM.
 */
class BufferShufflerNode : public mimo::audio::NodeAudioProcessor
{
public:
    BufferShufflerNode()
    {
        bufferSize = 131072; // ~2.73s a 48kHz
        bufL.resize(static_cast<size_t>(bufferSize), 0.0f);
        bufR.resize(static_cast<size_t>(bufferSize), 0.0f);
    }

    ~BufferShufflerNode() override = default;

    void reset(double newSampleRate) noexcept override
    {
        sampleRate = (newSampleRate > 1000.0) ? newSampleRate : 48000.0;
        std::fill(bufL.begin(), bufL.end(), 0.0f);
        std::fill(bufR.begin(), bufR.end(), 0.0f);
        writePos = 0;
        stutterReadPos = 0.0f;
        isStuttering = false;
        stutterRemainingSamples = 0;
        stutterSliceLen = 2400;
        fadeGain = 1.0f;
        setOutputGain(1.0f);
        setDryWet(1.0f);
    }

    void setParameter(const juce::String& paramKey, float normalizedValue) override
    {
        if (paramKey == "vol" || paramKey == "volume")
        {
            const float vol = (normalizedValue > 1.0f)
                ? juce::jlimit(0.0f, 1.5f, normalizedValue)
                : juce::jlimit(0.0f, 1.5f, normalizedValue * 1.5f);
            volParam.store(vol);
            setOutputGain(vol);
        }
        else if (paramKey == "grid")
        {
            const float scaled = (normalizedValue > 1.0f)
                ? juce::jlimit(0.0f, 3.0f, normalizedValue)
                : juce::jlimit(0.0f, 1.0f, normalizedValue) * 3.0f;
            gridParam.store(static_cast<int>(std::round(scaled))); // 0: 1/4, 1: 1/8, 2: 1/16, 3: 1/32
        }
        else if (paramKey == "repeats")
        {
            repeatsParam.store(static_cast<int>(std::round(normalizedValue > 1.0f ? juce::jlimit(1.0f, 8.0f, normalizedValue)
                                                                                  : 1.0f + normalizedValue * 7.0f)));
        }
        else if (paramKey == "chance")
        {
            chanceParam.store(normalizedValue > 1.0f ? juce::jlimit(0.0f, 100.0f, normalizedValue) * 0.01f
                                                     : juce::jlimit(0.0f, 1.0f, normalizedValue));
        }
        else if (paramKey == "mix")
        {
            mixParam.store(normalizedValue > 1.0f ? juce::jlimit(0.0f, 100.0f, normalizedValue) * 0.01f
                                                  : juce::jlimit(0.0f, 1.0f, normalizedValue));
            setDryWet(mixParam.load());
        }
    }

    float getParam(const juce::String& key) const
    {
        if (key == "vol")     return volParam.load();
        if (key == "grid")    return static_cast<float>(gridParam.load());
        if (key == "repeats") return static_cast<float>(repeatsParam.load());
        if (key == "chance")  return chanceParam.load() * 100.0f;
        if (key == "mix")     return mixParam.load() * 100.0f;
        return 0.0f;
    }

    void setBpm(float newBpm) override
    {
        if (newBpm >= 30.0f && newBpm <= 300.0f)
            bpm.store(newBpm, std::memory_order_release);
    }
    float getBpm() const noexcept override { return bpm.load(std::memory_order_acquire); }

    void processBlock(float* left, float* right, int numSamples) noexcept override
    {
        if (numSamples <= 0 || left == nullptr)
            return;

        const float vol = volParam.load();
        const int gridIdx = gridParam.load();
        const int maxRepeats = repeatsParam.load();
        const float chance = chanceParam.load();
        const float mix = mixParam.load();

        // Divisioni di griglia ritmica (in frazioni di quarto a 120 bpm default)
        // 0: 1/4 (1 beat), 1: 1/8 (0.5 beat), 2: 1/16 (0.25 beat), 3: 1/32 (0.125 beat)
        static constexpr float gridFractions[4] = { 1.0f, 0.5f, 0.25f, 0.125f };
        const float curBpm = juce::jlimit(30.0f, 300.0f, bpm.load(std::memory_order_acquire));
        const float beatDurationSamples = static_cast<float>(sampleRate * 60.0 / static_cast<double>(curBpm));
        const int sliceSamples = std::max(128, static_cast<int>(beatDurationSamples * gridFractions[juce::jlimit(0, 3, gridIdx)]));

        for (int i = 0; i < numSamples; ++i)
        {
            const float inL = left[i];
            const float inR = right ? right[i] : inL;

            // Registra nel buffer circolare continuo
            bufL[static_cast<size_t>(writePos)] = inL;
            bufR[static_cast<size_t>(writePos)] = inR;

            // Controllo del ciclo di griglia per eventuale attivazione dello stutter
            sampleCountInGrid++;
            if (sampleCountInGrid >= sliceSamples)
            {
                sampleCountInGrid = 0;

                if (!isStuttering)
                {
                    // Valuta probabilità di attivazione stutter
                    const float r = static_cast<float>(rand()) / static_cast<float>(RAND_MAX);
                    if (r < chance)
                    {
                        isStuttering = true;
                        stutterSliceLen = sliceSamples;
                        stutterTotalRepeats = maxRepeats;
                        stutterCurRepeat = 0;
                        stutterRemainingSamples = stutterSliceLen * stutterTotalRepeats;
                        // Il loop riproduce l'ultima fetta registrata
                        stutterStartPos = writePos - stutterSliceLen;
                        while (stutterStartPos < 0) stutterStartPos += bufferSize;
                        stutterReadPos = static_cast<float>(stutterStartPos);
                    }
                }
            }

            float wetL = inL;
            float wetR = inR;

            if (isStuttering)
            {
                // Lettura con interpolazione lineare dal punto di stutter
                int rIdx0 = static_cast<int>(stutterReadPos);
                int rIdx1 = (rIdx0 + 1) % bufferSize;
                float frac = stutterReadPos - static_cast<float>(rIdx0);

                wetL = bufL[static_cast<size_t>(rIdx0)] * (1.0f - frac) + bufL[static_cast<size_t>(rIdx1)] * frac;
                wetR = bufR[static_cast<size_t>(rIdx0)] * (1.0f - frac) + bufR[static_cast<size_t>(rIdx1)] * frac;

                // Micro de-click crossfade ai bordi del slice
                int posInSlice = static_cast<int>(stutterReadPos - static_cast<float>(stutterStartPos));
                if (posInSlice < 0) posInSlice += bufferSize;
                if (posInSlice < 64)
                    fadeGain = static_cast<float>(posInSlice) / 64.0f;
                else if (posInSlice > stutterSliceLen - 64)
                    fadeGain = static_cast<float>(stutterSliceLen - posInSlice) / 64.0f;
                else
                    fadeGain = 1.0f;

                wetL *= fadeGain;
                wetR *= fadeGain;

                stutterReadPos += 1.0f;
                if (stutterReadPos >= static_cast<float>(bufferSize))
                    stutterReadPos -= static_cast<float>(bufferSize);

                // Ripetizione del slice
                if (posInSlice >= stutterSliceLen)
                {
                    stutterReadPos = static_cast<float>(stutterStartPos);
                    stutterCurRepeat++;
                }

                stutterRemainingSamples--;
                if (stutterRemainingSamples <= 0 || stutterCurRepeat >= stutterTotalRepeats)
                {
                    isStuttering = false;
                }
            }

            writePos = (writePos + 1) % bufferSize;

            left[i] = (inL * (1.0f - mix) + wetL * mix) * vol;
            if (right)
                right[i] = (inR * (1.0f - mix) + wetR * mix) * vol;
        }
    }

private:
    double sampleRate = 48000.0;
    std::atomic<float> bpm { 120.0f };
    int bufferSize = 131072;
    std::vector<float> bufL;
    std::vector<float> bufR;

    int writePos = 0;
    bool isStuttering = false;
    int sampleCountInGrid = 0;
    int stutterStartPos = 0;
    float stutterReadPos = 0.0f;
    int stutterSliceLen = 2400;
    int stutterRemainingSamples = 0;
    int stutterTotalRepeats = 2;
    int stutterCurRepeat = 0;
    float fadeGain = 1.0f;

    std::atomic<float> volParam { 1.0f };
    std::atomic<int>   gridParam { 2 }; // 1/16 default
    std::atomic<int>   repeatsParam { 4 };
    std::atomic<float> chanceParam { 0.40f }; // 40% di default
    std::atomic<float> mixParam { 1.0f };
};

} // namespace mimo::dsp
