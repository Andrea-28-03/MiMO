#pragma once

#include "../../DSPUtils.h"
#include "../../NodeAudioProcessor.h"
#include <cmath>

namespace mimo::dsp
{

// ============================================================================
// Korg MS-20 Sallen-Key / Diode Acid Filter (Dual HP+LP + Asymmetric Diode Clip)
// Ispirato a ChowDSP WDF & topologia Sallen-Key MS-20 (Rev 2)
// ============================================================================
class MS20AcidFilterNode : public mimo::audio::NodeAudioProcessor
{
public:
    void reset(double sampleRate) override
    {
        sr = std::max(8000.0, sampleRate);
        for (int c = 0; c < 2; ++c)
        {
            lpS1[c] = lpS2[c] = 0.0f;
            hpS1[c] = hpS2[c] = 0.0f;
        }
        updateCoeffs();
    }

    void setParameter(const juce::String& paramKey, float normalizedValue) override
    {
        const float v = juce::jlimit(0.0f, 1.0f, normalizedValue);
        if (paramKey == "cutoff_lp" || paramKey == "cutoff")
            baseCutoffLpHz = 40.0f * std::pow(450.0f, v); // 40 Hz .. 18000 Hz
        else if (paramKey == "cutoff_hp")
            cutoffHpHz = 20.0f * std::pow(200.0f, v); // 20 Hz .. 4000 Hz
        else if (paramKey == "res" || paramKey == "resonance")
            basePeakRes = v; // 0 .. 1 (auto-oscillazione a diodi sopra ~0.75)
        else if (paramKey == "mod_wheel" || paramKey == "mod")
            modWheel = v;
        else if (paramKey == "drive")
            driveGain = std::pow(10.0f, (v * 24.0f) / 20.0f); // 0 .. +24 dB
        else if (paramKey == "mix" || paramKey == "drywet")
            setDryWet(v);
        else if (paramKey == "vol" || paramKey == "volume")
            setOutputGain(v * 1.5f);

        updateCoeffs();
    }

    void processBlock(float* left, float* right, int numSamples) override
    {
        if (left == nullptr || numSamples <= 0)
            return;

        for (int i = 0; i < numSamples; ++i)
        {
            left[i] = processChannel(0, left[i]);
            if (right != nullptr)
                right[i] = processChannel(1, right[i]);
        }
    }

private:
    static inline float diodeClip(float x) noexcept
    {
        // Saturazione asimmetrica tipica dei diodi al silicio nel feedback MS-20
        if (x > 0.0f)
            return std::tanh(x * 1.35f) * 0.85f;
        return std::tanh(x * 0.95f);
    }

    float processChannel(int c, float in) noexcept
    {
        const float driven = std::tanh(in * driveGain);

        // 1. Stadio High-Pass Sallen-Key (2-poli con feedback risonante)
        const float hpFb = diodeClip(hpK * (hpS1[c] - hpS2[c]));
        const float hpIn = driven + hpFb;
        const float hpV1 = (hpIn - hpS1[c]) * gHp;
        const float hpLp1 = hpV1 + hpS1[c];
        hpS1[c] = sanitizeSample(hpLp1 + hpV1);

        const float hpV2 = (hpLp1 - hpS2[c]) * gHp;
        const float hpLp2 = hpV2 + hpS2[c];
        hpS2[c] = sanitizeSample(hpLp2 + hpV2);

        const float hpOut = hpIn - 2.0f * hpLp1 + hpLp2;

        // 2. Stadio Low-Pass Sallen-Key (2-poli con feedback a diodi auto-oscillante)
        const float fbSignal = diodeClip(lpK * (lpS1[c] - lpS2[c]));
        const float lpIn = hpOut + fbSignal;

        const float v1 = (lpIn - lpS1[c]) * gLp;
        const float y1 = v1 + lpS1[c];
        lpS1[c] = sanitizeSample(y1 + v1);

        const float v2 = (y1 - lpS2[c]) * gLp;
        const float y2 = v2 + lpS2[c];
        lpS2[c] = sanitizeSample(y2 + v2);

        return sanitizeSample(std::tanh(y2 * 1.1f));
    }

    void updateCoeffs() noexcept
    {
        cutoffLpHz = baseCutoffLpHz * std::pow(2.0f, modWheel * 4.0f);
        peakRes = juce::jlimit(0.0f, 1.0f, basePeakRes + modWheel * 0.25f);
        const float maxF = static_cast<float>(sr * 0.43);
        const float fLp = juce::jlimit(30.0f, maxF, cutoffLpHz);
        const float fHp = juce::jlimit(20.0f, maxF * 0.6f, cutoffHpHz);

        const float wdLp = juce::MathConstants<float>::pi * fLp / static_cast<float>(sr);
        const float waLp = std::tan(wdLp);
        gLp = waLp / (1.0f + waLp);

        const float wdHp = juce::MathConstants<float>::pi * fHp / static_cast<float>(sr);
        const float waHp = std::tan(wdHp);
        gHp = waHp / (1.0f + waHp);

        // K fino a ~2.15 per auto-oscillazione MS-20 controllata dal diodeClip
        lpK = peakRes * 2.15f;
        hpK = peakRes * 1.45f;
    }

    double sr = 48000.0;
    float baseCutoffLpHz = 2200.0f;
    float basePeakRes = 0.55f;
    float modWheel = 0.0f;
    float cutoffLpHz = 2200.0f;
    float cutoffHpHz = 80.0f;
    float peakRes = 0.55f;
    float driveGain = 2.51f;

    float gLp = 0.1f, gHp = 0.01f;
    float lpK = 1.1f, hpK = 0.7f;
    float lpS1[2] = { 0.0f, 0.0f };
    float lpS2[2] = { 0.0f, 0.0f };
    float hpS1[2] = { 0.0f, 0.0f };
    float hpS2[2] = { 0.0f, 0.0f };
};

} // namespace mimo::dsp
