#pragma once

#include "../../NodeAudioProcessor.h"
#include "../../DSPUtils.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstring>

namespace mimo::dsp
{

/**
 * ParametricEqNode (fx-parametric-eq - Fase V4.10.2)
 * Equalizzatore parametrico a 5 bande (Low-Cut 12/24dB + Low Shelf + 2 Peak + High Shelf)
 * con buffer lock-free per Spettro RTA live e sovrapposizione Anti-Mascheramento (audio:ref).
 */
class ParametricEqNode : public mimo::audio::NodeAudioProcessor
{
public:
    static constexpr int kSpectrumSize = 1024;
    static constexpr int kNumBands = 5; // 0: LowCut, 1: LowShelf, 2: LowMid, 3: HighMid, 4: HighShelf

    ParametricEqNode()
    {
        setOutputGain(1.0f);
        setDryWet(1.0f);
        resetBandDefaults();
        updateAllCoeffs();
    }

    void resetBandDefaults() noexcept
    {
        bandFreq[0].store(28.0f, std::memory_order_relaxed);
        bandGain[0].store(0.0f, std::memory_order_relaxed);
        bandQ[0].store(0.707f, std::memory_order_relaxed);
        lowCutSlope.store(0, std::memory_order_relaxed); // 0=Off, 1=12dB, 2=24dB

        bandFreq[1].store(100.0f, std::memory_order_relaxed);
        bandGain[1].store(0.0f, std::memory_order_relaxed);
        bandQ[1].store(0.71f, std::memory_order_relaxed);

        bandFreq[2].store(380.0f, std::memory_order_relaxed);
        bandGain[2].store(0.0f, std::memory_order_relaxed);
        bandQ[2].store(1.1f, std::memory_order_relaxed);

        bandFreq[3].store(2200.0f, std::memory_order_relaxed);
        bandGain[3].store(0.0f, std::memory_order_relaxed);
        bandQ[3].store(1.1f, std::memory_order_relaxed);

        bandFreq[4].store(8500.0f, std::memory_order_relaxed);
        bandGain[4].store(0.0f, std::memory_order_relaxed);
        bandQ[4].store(0.71f, std::memory_order_relaxed);

        coeffsDirty.store(true, std::memory_order_release);
    }

    void reset(double newSampleRate) noexcept override
    {
        sr = std::max(8000.0, newSampleRate);
        for (auto& st : stages)
            st.reset();
        lcStage2.reset();
        mainRing.fill(0.0f);
        refRing.fill(0.0f);
        ringWritePos.store(0, std::memory_order_release);
        refActive.store(false, std::memory_order_relaxed);
        refBlockL = nullptr;
        refBlockR = nullptr;
        refBlockSamples = 0;
        hasRefBlock = false;
        coeffsDirty.store(true, std::memory_order_release);
        updateAllCoeffs();
    }

    void setSidechainBlock(const float* scL, const float* scR, int numSamples, bool hasSidechain) noexcept override
    {
        refBlockL = scL;
        refBlockR = scR;
        refBlockSamples = numSamples;
        hasRefBlock = hasSidechain && (scL != nullptr);
        refActive.store(hasRefBlock, std::memory_order_relaxed);
    }

    void setReferenceNodeId(const juce::String& nodeId) noexcept
    {
        const uint32_t seq = refSeq.load(std::memory_order_relaxed);
        refSeq.store(seq + 1, std::memory_order_release);
        std::memset(refNodeIdBuf, 0, sizeof(refNodeIdBuf));
        const auto utf8 = nodeId.toRawUTF8();
        const size_t len = std::min(sizeof(refNodeIdBuf) - 1, std::strlen(utf8));
        if (len > 0)
            std::memcpy(refNodeIdBuf, utf8, len);
        refSeq.store(seq + 2, std::memory_order_release);
    }

    void getReferenceNodeId(char* outBuf, size_t maxLen) const noexcept override
    {
        if (outBuf == nullptr || maxLen == 0)
            return;
        outBuf[0] = '\0';
        const uint32_t s1 = refSeq.load(std::memory_order_acquire);
        if ((s1 & 1u) != 0u)
            return;
        char tmp[64] {};
        std::memcpy(tmp, refNodeIdBuf, sizeof(tmp));
        const uint32_t s2 = refSeq.load(std::memory_order_acquire);
        if (s1 != s2)
            return;
        const size_t copyLen = std::min(maxLen - 1, sizeof(tmp) - 1);
        std::memcpy(outBuf, tmp, copyLen);
        outBuf[copyLen] = '\0';
    }

    juce::String getReferenceNodeIdString() const
    {
        char buf[64] {};
        getReferenceNodeId(buf, sizeof(buf));
        return juce::String::fromUTF8(buf);
    }

    void processBlock(float* left, float* right, int numSamples) noexcept override
    {
        if (left == nullptr || numSamples <= 0)
            return;

        if (coeffsDirty.exchange(false, std::memory_order_acq_rel))
            updateAllCoeffs();

        const int slope = lowCutSlope.load(std::memory_order_relaxed);
        const bool b1On = std::abs(bandGain[1].load(std::memory_order_relaxed)) > 0.05f;
        const bool b2On = std::abs(bandGain[2].load(std::memory_order_relaxed)) > 0.05f;
        const bool b3On = std::abs(bandGain[3].load(std::memory_order_relaxed)) > 0.05f;
        const bool b4On = std::abs(bandGain[4].load(std::memory_order_relaxed)) > 0.05f;

        uint32_t wp = ringWritePos.load(std::memory_order_relaxed);

        for (int i = 0; i < numSamples; ++i)
        {
            float sL = left[i];
            float sR = (right != nullptr) ? right[i] : sL;

            if (slope >= 1)
            {
                stages[0].process(sL, sR);
                if (slope >= 2)
                    lcStage2.process(sL, sR);
            }
            if (b1On) stages[1].process(sL, sR);
            if (b2On) stages[2].process(sL, sR);
            if (b3On) stages[3].process(sL, sR);
            if (b4On) stages[4].process(sL, sR);

            sL = sanitizeSample(sL);
            sR = sanitizeSample(sR);
            left[i] = sL;
            if (right != nullptr)
                right[i] = sR;

            const uint32_t idx = wp & static_cast<uint32_t>(kSpectrumSize - 1);
            mainRing[idx] = 0.5f * (sL + sR);
            if (hasRefBlock && i < refBlockSamples && refBlockL != nullptr)
            {
                const float rL = refBlockL[i];
                const float rR = (refBlockR != nullptr) ? refBlockR[i] : rL;
                refRing[idx] = 0.5f * (rL + rR);
            }
            else
            {
                refRing[idx] = 0.0f;
            }
            ++wp;
        }

        ringWritePos.store(wp, std::memory_order_release);
    }

    void copySpectrumTimeBuffers(std::array<float, kSpectrumSize>& outMain,
                                 std::array<float, kSpectrumSize>& outRef,
                                 bool& outHasRef) const noexcept
    {
        const uint32_t wp = ringWritePos.load(std::memory_order_acquire);
        for (int i = 0; i < kSpectrumSize; ++i)
        {
            const uint32_t idx = (wp + static_cast<uint32_t>(i)) & static_cast<uint32_t>(kSpectrumSize - 1);
            outMain[static_cast<size_t>(i)] = mainRing[idx];
            outRef[static_cast<size_t>(i)] = refRing[idx];
        }
        outHasRef = refActive.load(std::memory_order_relaxed);
    }

    void setBandFreqGainQ(int bandIdx, float freqHz, float gainDb, float qVal) noexcept
    {
        if (bandIdx < 0 || bandIdx >= kNumBands)
            return;
        const float clampedFreq = (bandIdx == 0)
            ? juce::jlimit(20.0f, 400.0f, freqHz)
            : juce::jlimit(25.0f, 18000.0f, freqHz);
        bandFreq[static_cast<size_t>(bandIdx)].store(clampedFreq, std::memory_order_relaxed);
        bandGain[static_cast<size_t>(bandIdx)].store(juce::jlimit(-15.0f, 15.0f, gainDb), std::memory_order_relaxed);
        bandQ[static_cast<size_t>(bandIdx)].store(juce::jlimit(0.35f, 8.0f, qVal), std::memory_order_relaxed);
        coeffsDirty.store(true, std::memory_order_release);
    }

    void setLowCut(float freqHz, int slopeMode) noexcept
    {
        bandFreq[0].store(juce::jlimit(20.0f, 400.0f, freqHz), std::memory_order_relaxed);
        lowCutSlope.store(juce::jlimit(0, 2, slopeMode), std::memory_order_relaxed);
        coeffsDirty.store(true, std::memory_order_release);
    }

    int getLowCutSlope() const noexcept { return lowCutSlope.load(std::memory_order_relaxed); }
    float getBandFreq(int idx) const noexcept { return (idx >= 0 && idx < kNumBands) ? bandFreq[static_cast<size_t>(idx)].load(std::memory_order_relaxed) : 1000.0f; }
    float getBandGain(int idx) const noexcept { return (idx >= 0 && idx < kNumBands) ? bandGain[static_cast<size_t>(idx)].load(std::memory_order_relaxed) : 0.0f; }
    float getBandQ(int idx) const noexcept { return (idx >= 0 && idx < kNumBands) ? bandQ[static_cast<size_t>(idx)].load(std::memory_order_relaxed) : 1.0f; }

    float getMagnitudeDbAtFreq(float hz) const noexcept
    {
        const float w = 2.0f * 3.14159265f * juce::jlimit(18.0f, 20000.0f, hz) / static_cast<float>(sr);
        const float cosW = std::cos(w);
        const float sinW = std::sin(w);
        const float cos2W = std::cos(2.0f * w);
        const float sin2W = std::sin(2.0f * w);

        auto stageMagSq = [&](const BiquadCoeffs& c) -> float
        {
            const float numRe = c.b0 + c.b1 * cosW + c.b2 * cos2W;
            const float numIm = -(c.b1 * sinW + c.b2 * sin2W);
            const float denRe = 1.0f + c.a1 * cosW + c.a2 * cos2W;
            const float denIm = -(c.a1 * sinW + c.a2 * sin2W);
            const float numSq = numRe * numRe + numIm * numIm;
            const float denSq = std::max(1.0e-10f, denRe * denRe + denIm * denIm);
            return numSq / denSq;
        };

        float totalMagSq = 1.0f;
        const int slope = lowCutSlope.load(std::memory_order_relaxed);
        if (slope >= 1)
        {
            const BiquadCoeffs lc = computeHighPass(bandFreq[0].load(std::memory_order_relaxed), 0.707f);
            const float m = stageMagSq(lc);
            totalMagSq *= m;
            if (slope >= 2)
                totalMagSq *= m;
        }
        if (std::abs(bandGain[1].load(std::memory_order_relaxed)) > 0.05f)
            totalMagSq *= stageMagSq(computeLowShelf(bandFreq[1].load(), bandGain[1].load(), bandQ[1].load()));
        if (std::abs(bandGain[2].load(std::memory_order_relaxed)) > 0.05f)
            totalMagSq *= stageMagSq(computePeak(bandFreq[2].load(), bandGain[2].load(), bandQ[2].load()));
        if (std::abs(bandGain[3].load(std::memory_order_relaxed)) > 0.05f)
            totalMagSq *= stageMagSq(computePeak(bandFreq[3].load(), bandGain[3].load(), bandQ[3].load()));
        if (std::abs(bandGain[4].load(std::memory_order_relaxed)) > 0.05f)
            totalMagSq *= stageMagSq(computeHighShelf(bandFreq[4].load(), bandGain[4].load(), bandQ[4].load()));

        return 10.0f * std::log10(std::max(1.0e-6f, totalMagSq));
    }

    void setParameter(const juce::String& paramKey, float normalizedValue) override
    {
        const float v = juce::jlimit(0.0f, 1.0f, normalizedValue);
        if (paramKey == "vol")
            setOutputGain(v * 1.5f);
        else if (paramKey == "mix")
            setDryWet(v);
        else if (paramKey == "lc_freq")
        {
            bandFreq[0].store(20.0f * std::pow(20.0f, v), std::memory_order_relaxed);
            coeffsDirty.store(true, std::memory_order_release);
        }
        else if (paramKey == "lc_slope")
        {
            lowCutSlope.store(juce::jlimit(0, 2, juce::roundToInt(v * 2.0f)), std::memory_order_relaxed);
            coeffsDirty.store(true, std::memory_order_release);
        }
        else if (paramKey.startsWith("b") && paramKey.length() >= 4)
        {
            const int bIdx = paramKey[1] - '0';
            if (bIdx >= 1 && bIdx <= 4)
            {
                if (paramKey.endsWith("_freq"))
                    bandFreq[static_cast<size_t>(bIdx)].store(25.0f * std::pow(720.0f, v), std::memory_order_relaxed);
                else if (paramKey.endsWith("_gain"))
                    bandGain[static_cast<size_t>(bIdx)].store((v * 2.0f - 1.0f) * 15.0f, std::memory_order_relaxed);
                else if (paramKey.endsWith("_q"))
                    bandQ[static_cast<size_t>(bIdx)].store(0.4f + v * 7.6f, std::memory_order_relaxed);
                coeffsDirty.store(true, std::memory_order_release);
            }
        }
    }

private:
    struct BiquadCoeffs
    {
        float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f;
    };

    struct BiquadStage
    {
        BiquadCoeffs c;
        float x1L = 0.0f, x2L = 0.0f, y1L = 0.0f, y2L = 0.0f;
        float x1R = 0.0f, x2R = 0.0f, y1R = 0.0f, y2R = 0.0f;

        void reset() noexcept
        {
            x1L = x2L = y1L = y2L = 0.0f;
            x1R = x2R = y1R = y2R = 0.0f;
        }

        void process(float& sL, float& sR) noexcept
        {
            const float outL = c.b0 * sL + c.b1 * x1L + c.b2 * x2L - c.a1 * y1L - c.a2 * y2L;
            x2L = x1L; x1L = sL; y2L = y1L; y1L = outL;
            sL = outL;

            const float outR = c.b0 * sR + c.b1 * x1R + c.b2 * x2R - c.a1 * y1R - c.a2 * y2R;
            x2R = x1R; x1R = sR; y2R = y1R; y1R = outR;
            sR = outR;
        }
    };

    BiquadCoeffs computeHighPass(float freq, float q) const noexcept
    {
        const float w0 = 2.0f * 3.14159265f * juce::jlimit(20.0f, static_cast<float>(sr) * 0.45f, freq) / static_cast<float>(sr);
        const float cosW = std::cos(w0);
        const float alpha = std::sin(w0) / (2.0f * std::max(0.2f, q));
        const float a0 = 1.0f + alpha;
        return { (1.0f + cosW) * 0.5f / a0, -(1.0f + cosW) / a0, (1.0f + cosW) * 0.5f / a0,
                 (-2.0f * cosW) / a0, (1.0f - alpha) / a0 };
    }

    BiquadCoeffs computeLowShelf(float freq, float gainDb, float q) const noexcept
    {
        const float A = std::pow(10.0f, gainDb / 40.0f);
        const float w0 = 2.0f * 3.14159265f * juce::jlimit(20.0f, static_cast<float>(sr) * 0.45f, freq) / static_cast<float>(sr);
        const float cosW = std::cos(w0);
        const float sinW = std::sin(w0);
        const float alpha = sinW / (2.0f * std::max(0.3f, q));
        const float twoSqrtAAlpha = 2.0f * std::sqrt(A) * alpha;
        const float a0 = (A + 1.0f) + (A - 1.0f) * cosW + twoSqrtAAlpha;
        return { (A * ((A + 1.0f) - (A - 1.0f) * cosW + twoSqrtAAlpha)) / a0,
                 (2.0f * A * ((A - 1.0f) - (A + 1.0f) * cosW)) / a0,
                 (A * ((A + 1.0f) - (A - 1.0f) * cosW - twoSqrtAAlpha)) / a0,
                 (-2.0f * ((A - 1.0f) + (A + 1.0f) * cosW)) / a0,
                 ((A + 1.0f) + (A - 1.0f) * cosW - twoSqrtAAlpha) / a0 };
    }

    BiquadCoeffs computePeak(float freq, float gainDb, float q) const noexcept
    {
        const float A = std::pow(10.0f, gainDb / 40.0f);
        const float w0 = 2.0f * 3.14159265f * juce::jlimit(20.0f, static_cast<float>(sr) * 0.45f, freq) / static_cast<float>(sr);
        const float cosW = std::cos(w0);
        const float alpha = std::sin(w0) / (2.0f * std::max(0.3f, q));
        const float a0 = 1.0f + alpha / A;
        return { (1.0f + alpha * A) / a0, (-2.0f * cosW) / a0, (1.0f - alpha * A) / a0,
                 (-2.0f * cosW) / a0, (1.0f - alpha / A) / a0 };
    }

    BiquadCoeffs computeHighShelf(float freq, float gainDb, float q) const noexcept
    {
        const float A = std::pow(10.0f, gainDb / 40.0f);
        const float w0 = 2.0f * 3.14159265f * juce::jlimit(20.0f, static_cast<float>(sr) * 0.45f, freq) / static_cast<float>(sr);
        const float cosW = std::cos(w0);
        const float sinW = std::sin(w0);
        const float alpha = sinW / (2.0f * std::max(0.3f, q));
        const float twoSqrtAAlpha = 2.0f * std::sqrt(A) * alpha;
        const float a0 = (A + 1.0f) - (A - 1.0f) * cosW + twoSqrtAAlpha;
        return { (A * ((A + 1.0f) + (A - 1.0f) * cosW + twoSqrtAAlpha)) / a0,
                 (-2.0f * A * ((A - 1.0f) + (A + 1.0f) * cosW)) / a0,
                 (A * ((A + 1.0f) + (A - 1.0f) * cosW - twoSqrtAAlpha)) / a0,
                 (2.0f * ((A - 1.0f) - (A + 1.0f) * cosW)) / a0,
                 ((A + 1.0f) - (A - 1.0f) * cosW - twoSqrtAAlpha) / a0 };
    }

    void updateAllCoeffs() noexcept
    {
        stages[0].c = computeHighPass(bandFreq[0].load(std::memory_order_relaxed), 0.707f);
        lcStage2.c = stages[0].c;
        stages[1].c = computeLowShelf(bandFreq[1].load(std::memory_order_relaxed), bandGain[1].load(std::memory_order_relaxed), bandQ[1].load(std::memory_order_relaxed));
        stages[2].c = computePeak(bandFreq[2].load(std::memory_order_relaxed), bandGain[2].load(std::memory_order_relaxed), bandQ[2].load(std::memory_order_relaxed));
        stages[3].c = computePeak(bandFreq[3].load(std::memory_order_relaxed), bandGain[3].load(std::memory_order_relaxed), bandQ[3].load(std::memory_order_relaxed));
        stages[4].c = computeHighShelf(bandFreq[4].load(std::memory_order_relaxed), bandGain[4].load(std::memory_order_relaxed), bandQ[4].load(std::memory_order_relaxed));
    }

    double sr = 48000.0;
    std::array<BiquadStage, kNumBands> stages {};
    BiquadStage lcStage2 {};

    std::array<std::atomic<float>, kNumBands> bandFreq {};
    std::array<std::atomic<float>, kNumBands> bandGain {};
    std::array<std::atomic<float>, kNumBands> bandQ {};
    std::atomic<int> lowCutSlope { 0 };
    std::atomic<bool> coeffsDirty { false };

    const float* refBlockL = nullptr;
    const float* refBlockR = nullptr;
    int refBlockSamples = 0;
    bool hasRefBlock = false;
    std::atomic<bool> refActive { false };

    std::array<float, kSpectrumSize> mainRing {};
    std::array<float, kSpectrumSize> refRing {};
    std::atomic<uint32_t> ringWritePos { 0 };

    std::atomic<uint32_t> refSeq { 0 };
    char refNodeIdBuf[64] {};
};

} // namespace mimo::dsp
