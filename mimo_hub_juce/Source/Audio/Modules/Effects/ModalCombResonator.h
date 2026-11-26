#pragma once

#include "../../DSPUtils.h"
#include "../../NodeAudioProcessor.h"
#include <vector>
#include <cmath>

namespace mimo::dsp
{

// ============================================================================
// Tuned Comb / Modal Resonator (stile Mutable Instruments Rings / Karplus)
// Trasforma percussioni, rumore o audio in corde pizzicate e tubi accordati
// ============================================================================
class ModalCombResonatorNode : public mimo::audio::NodeAudioProcessor
{
public:
    void reset(double sampleRate) override
    {
        sr = std::max(8000.0, sampleRate);
        maxDelaySamples = static_cast<int>(sr / 20.0) + 16; // fino a 20 Hz
        for (int c = 0; c < 2; ++c)
        {
            bufA[c].assign(static_cast<size_t>(maxDelaySamples), 0.0f);
            bufB[c].assign(static_cast<size_t>(maxDelaySamples), 0.0f);
            writeIdx[c] = 0;
            lpStateA[c] = 0.0f;
            lpStateB[c] = 0.0f;
        }
        updateParams();
    }

    void setParameter(const juce::String& paramKey, float normalizedValue) override
    {
        const float v = juce::jlimit(0.0f, 1.0f, normalizedValue);
        if (paramKey == "pitch" || paramKey == "freq" || paramKey == "cutoff")
            basePitchHz = 55.0f * std::pow(16.0f, v); // 55 Hz (A1) .. 880 Hz (A5)
        else if (paramKey == "decay" || paramKey == "fb")
            decayAmt = v * 0.992f; // 0 .. 99.2%
        else if (paramKey == "damp")
            baseDamping = v; // 0 (brillante) .. 1 (scuro/smorzato)
        else if (paramKey == "mod_wheel" || paramKey == "mod")
            modWheel = v;
        else if (paramKey == "structure")
            structure = v; // 0 (unisono/corda) .. 1 (inarmonico/metallico)
        else if (paramKey == "mix" || paramKey == "drywet")
            setDryWet(v);
        else if (paramKey == "vol" || paramKey == "volume")
            setOutputGain(v * 1.5f);

        updateParams();
    }

    void processBlock(float* left, float* right, int numSamples) override
    {
        if (left == nullptr || numSamples <= 0 || maxDelaySamples <= 4)
            return;

        for (int i = 0; i < numSamples; ++i)
        {
            left[i] = processChannel(0, left[i], delaySamplesA, delaySamplesB);
            if (right != nullptr)
            {
                // Lieve offset stereo su B per ampiezza spaziale naturale
                right[i] = processChannel(1, right[i], delaySamplesA * 1.003f, delaySamplesB * 0.997f);
            }
        }
    }

private:
    float readInterpolated(const std::vector<float>& buf, int wIdx, float delaySamp) const noexcept
    {
        const float d = juce::jlimit(2.0f, static_cast<float>(maxDelaySamples - 3), delaySamp);
        float readPos = static_cast<float>(wIdx) - d;
        while (readPos < 0.0f)
            readPos += static_cast<float>(maxDelaySamples);

        const int i0 = static_cast<int>(readPos) % maxDelaySamples;
        const int i1 = (i0 + 1) % maxDelaySamples;
        const float frac = readPos - std::floor(readPos);
        return buf[static_cast<size_t>(i0)] * (1.0f - frac) + buf[static_cast<size_t>(i1)] * frac;
    }

    float processChannel(int c, float in, float dA, float dB) noexcept
    {
        const int w = writeIdx[c];
        const float tapA = readInterpolated(bufA[c], w, dA);
        const float tapB = readInterpolated(bufB[c], w, dB);

        // Filtro damping 1-polo nel loop di feedback
        const float dampCoeff = 0.12f + damping * 0.80f;
        lpStateA[c] = sanitizeSample(lpStateA[c] + (1.0f - dampCoeff) * (tapA - lpStateA[c]));
        lpStateB[c] = sanitizeSample(lpStateB[c] + (1.0f - dampCoeff) * (tapB - lpStateB[c]));

        const float nextA = std::tanh(in * 0.55f + lpStateA[c] * decayAmt);
        const float nextB = std::tanh(in * 0.55f + lpStateB[c] * (decayAmt * 0.96f));

        bufA[c][static_cast<size_t>(w)] = sanitizeSample(nextA);
        bufB[c][static_cast<size_t>(w)] = sanitizeSample(nextB);

        writeIdx[c] = (w + 1) % maxDelaySamples;

        const float resMix = tapA * (1.0f - structure * 0.45f) + tapB * (0.25f + structure * 0.55f);
        return sanitizeSample(std::tanh(resMix * 0.85f));
    }

    void updateParams() noexcept
    {
        pitchHz = basePitchHz * std::pow(2.0f, modWheel * 1.0f);
        damping = juce::jlimit(0.0f, 1.0f, baseDamping * (1.0f - modWheel * 0.55f));
        const float fA = juce::jlimit(30.0f, static_cast<float>(sr * 0.25), pitchHz);
        // Rapporto modale da quinta/ottava a intervallo metallico inarmonico (1.0 -> 1.414 / 2.756)
        const float ratioB = 1.0f + structure * 1.4142135f;
        delaySamplesA = static_cast<float>(sr) / fA;
        delaySamplesB = static_cast<float>(sr) / juce::jlimit(30.0f, static_cast<float>(sr * 0.25), fA * ratioB);
    }

    double sr = 48000.0;
    int maxDelaySamples = 2500;
    float basePitchHz = 110.0f;
    float baseDamping = 0.35f;
    float modWheel = 0.0f;
    float pitchHz = 110.0f;
    float decayAmt = 0.82f;
    float damping = 0.35f;
    float structure = 0.25f;

    float delaySamplesA = 436.0f;
    float delaySamplesB = 340.0f;

    std::vector<float> bufA[2];
    std::vector<float> bufB[2];
    int writeIdx[2] = { 0, 0 };
    float lpStateA[2] = { 0.0f, 0.0f };
    float lpStateB[2] = { 0.0f, 0.0f };
};

} // namespace mimo::dsp
