#pragma once

#include "../../NodeAudioProcessor.h"
#include "../../DSPUtils.h"
#include <algorithm>
#include <atomic>
#include <cmath>

namespace mimo::dsp
{

/**
 * CompressorSidechainNode (fx-compressor - Fase V4.10.1)
 * Compressore RMS/Peak con Soft Knee, Auto-Makeup, Mix parallelo (Dry/Wet)
 * e ingresso Sidechain dedicato (audio:sidechain). Zero allocazioni in processBlock.
 */
class CompressorSidechainNode : public mimo::audio::NodeAudioProcessor
{
public:
    CompressorSidechainNode()
    {
        setOutputGain(1.0f);
        setDryWet(1.0f);
    }

    void reset(double newSampleRate) noexcept override
    {
        sr = std::max(8000.0, newSampleRate);
        envDb = -96.0f;
        gainReductionDb.store(0.0f, std::memory_order_relaxed);
        inputLevel.store(0.0f, std::memory_order_relaxed);
        outputLevel.store(0.0f, std::memory_order_relaxed);
        sidechainActive.store(false, std::memory_order_relaxed);
        sidechainBlockL = nullptr;
        sidechainBlockR = nullptr;
        sidechainBlockSamples = 0;
        hasExternalSidechain = false;
    }

    void setSidechainBlock(const float* scL, const float* scR, int numSamples, bool hasSidechain) noexcept override
    {
        sidechainBlockL = scL;
        sidechainBlockR = scR;
        sidechainBlockSamples = numSamples;
        hasExternalSidechain = hasSidechain && (scL != nullptr);
        sidechainActive.store(hasExternalSidechain, std::memory_order_relaxed);
    }

    void processBlock(float* left, float* right, int numSamples) noexcept override
    {
        if (left == nullptr || numSamples <= 0)
            return;

        const float threshDb = thresholdDb.load(std::memory_order_relaxed);
        const float ratioVal = std::max(1.0f, ratio.load(std::memory_order_relaxed));
        const float attMs = std::max(0.2f, attackMs.load(std::memory_order_relaxed));
        const float relMs = std::max(5.0f, releaseMs.load(std::memory_order_relaxed));
        const float kneeDb = std::max(0.0f, kneeWidthDb.load(std::memory_order_relaxed));
        const float manualMakeup = makeupDb.load(std::memory_order_relaxed);
        const bool autoMk = autoMakeup.load(std::memory_order_relaxed);

        const float attCoeff = std::exp(-1.0f / (0.001f * attMs * static_cast<float>(sr)));
        const float relCoeff = std::exp(-1.0f / (0.001f * relMs * static_cast<float>(sr)));

        float autoGainDb = 0.0f;
        if (autoMk && ratioVal > 1.01f)
            autoGainDb = std::clamp((-threshDb) * (1.0f - 1.0f / ratioVal) * 0.35f, 0.0f, 12.0f);
        const float makeupLin = std::pow(10.0f, (manualMakeup + autoGainDb) / 20.0f);

        float maxIn = 0.0f;
        float maxOut = 0.0f;
        float maxGrDb = 0.0f;

        for (int i = 0; i < numSamples; ++i)
        {
            const float inL = left[i];
            const float inR = (right != nullptr) ? right[i] : inL;
            maxIn = std::max(maxIn, std::max(std::abs(inL), std::abs(inR)));

            float detL = inL;
            float detR = inR;
            if (hasExternalSidechain && i < sidechainBlockSamples && sidechainBlockL != nullptr)
            {
                detL = sidechainBlockL[i];
                detR = (sidechainBlockR != nullptr) ? sidechainBlockR[i] : detL;
            }

            const float detLin = std::max(std::abs(detL), std::abs(detR));
            const float detDb = 20.0f * std::log10(std::max(1.0e-5f, detLin));

            if (detDb > envDb)
                envDb = attCoeff * envDb + (1.0f - attCoeff) * detDb;
            else
                envDb = relCoeff * envDb + (1.0f - relCoeff) * detDb;

            float overDb = 0.0f;
            if (kneeDb > 0.1f)
            {
                const float diff = envDb - threshDb;
                if (2.0f * diff < -kneeDb)
                    overDb = 0.0f;
                else if (2.0f * std::abs(diff) <= kneeDb)
                {
                    const float x = diff + kneeDb * 0.5f;
                    overDb = (x * x) / (2.0f * kneeDb);
                }
                else
                    overDb = diff;
            }
            else
            {
                overDb = std::max(0.0f, envDb - threshDb);
            }

            const float grDb = overDb * (1.0f - 1.0f / ratioVal);
            const float compGain = std::pow(10.0f, -grDb / 20.0f) * makeupLin;
            maxGrDb = std::max(maxGrDb, grDb);

            const float outL = sanitizeSample(inL * compGain);
            const float outR = sanitizeSample(inR * compGain);
            left[i] = outL;
            if (right != nullptr)
                right[i] = outR;
            maxOut = std::max(maxOut, std::max(std::abs(outL), std::abs(outR)));
        }

        gainReductionDb.store(maxGrDb, std::memory_order_relaxed);
        const float prevIn = inputLevel.load(std::memory_order_relaxed);
        const float prevOut = outputLevel.load(std::memory_order_relaxed);
        inputLevel.store(std::max(maxIn, prevIn * 0.85f), std::memory_order_relaxed);
        outputLevel.store(std::max(maxOut, prevOut * 0.85f), std::memory_order_relaxed);
    }

    void setParameter(const juce::String& paramKey, float normalizedValue) override
    {
        const float v = juce::jlimit(0.0f, 1.0f, normalizedValue);
        if (paramKey == "vol")
            setOutputGain(v * 1.5f);
        else if (paramKey == "mix")
            setDryWet(v);
        else if (paramKey == "thresh")
            thresholdDb.store(-48.0f + v * 48.0f, std::memory_order_relaxed);
        else if (paramKey == "ratio")
            ratio.store(1.0f + v * 11.0f, std::memory_order_relaxed);
        else if (paramKey == "attack")
            attackMs.store(0.5f + std::pow(v, 1.8f) * 79.5f, std::memory_order_relaxed);
        else if (paramKey == "release")
            releaseMs.store(20.0f + std::pow(v, 1.6f) * 580.0f, std::memory_order_relaxed);
        else if (paramKey == "knee")
            kneeWidthDb.store(v * 18.0f, std::memory_order_relaxed);
        else if (paramKey == "makeup")
            makeupDb.store(v * 18.0f, std::memory_order_relaxed);
        else if (paramKey == "automakeup")
            autoMakeup.store(v >= 0.5f, std::memory_order_relaxed);
    }

    float getGainReductionDb() const noexcept { return gainReductionDb.load(std::memory_order_relaxed); }
    bool isSidechainActive() const noexcept { return sidechainActive.load(std::memory_order_relaxed); }
    bool isAutoMakeup() const noexcept { return autoMakeup.load(std::memory_order_relaxed); }
    float getInputLevel() const noexcept { return inputLevel.load(std::memory_order_relaxed); }
    float getOutputLevel() const noexcept { return outputLevel.load(std::memory_order_relaxed); }

private:
    double sr = 48000.0;
    float envDb = -96.0f;

    const float* sidechainBlockL = nullptr;
    const float* sidechainBlockR = nullptr;
    int sidechainBlockSamples = 0;
    bool hasExternalSidechain = false;

    std::atomic<float> thresholdDb { -18.0f };
    std::atomic<float> ratio { 4.0f };
    std::atomic<float> attackMs { 10.0f };
    std::atomic<float> releaseMs { 140.0f };
    std::atomic<float> kneeWidthDb { 6.0f };
    std::atomic<float> makeupDb { 0.0f };
    std::atomic<bool> autoMakeup { true };

    std::atomic<float> gainReductionDb { 0.0f };
    std::atomic<float> inputLevel { 0.0f };
    std::atomic<float> outputLevel { 0.0f };
    std::atomic<bool> sidechainActive { false };
};

} // namespace mimo::dsp
