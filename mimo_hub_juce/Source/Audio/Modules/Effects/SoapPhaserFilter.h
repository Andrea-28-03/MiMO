#pragma once

#include "../../DSPUtils.h"
#include "../../NodeAudioProcessor.h"
#include "Filters/soap.h"
#include <cmath>

namespace mimo::dsp
{

// ============================================================================
// Resonant Allpass Phaser (DaisySP Soap Sweep)
// Phaser stereo risonante a tacche mobili con LFO in quadratura e feedback
// ============================================================================
class SoapPhaserFilterNode : public mimo::audio::NodeAudioProcessor
{
public:
    void reset(double sampleRate) override
    {
        sr = std::max(8000.0, sampleRate);
        for (int c = 0; c < 2; ++c)
        {
            for (int s = 0; s < 2; ++s)
                stages[c][s].Init(static_cast<float>(sr));
            fbState[c] = 0.0f;
        }
        lfoPhase = 0.0f;
    }

    void setParameter(const juce::String& paramKey, float normalizedValue) override
    {
        const float v = juce::jlimit(0.0f, 1.0f, normalizedValue);
        if (paramKey == "freq" || paramKey == "cutoff")
            centerFreqHz = 80.0f * std::pow(75.0f, v); // 80 Hz .. 6000 Hz
        else if (paramKey == "bw" || paramKey == "res")
            bandwidthHz = 40.0f + v * 1960.0f; // 40 Hz .. 2000 Hz
        else if (paramKey == "rate")
            lfoRateHz = 0.05f + v * 7.95f; // 0.05 .. 8.0 Hz
        else if (paramKey == "depth")
            lfoDepth = v; // 0 .. 100%
        else if (paramKey == "fb" || paramKey == "feedback")
            feedback = v * 0.90f; // 0 .. 90%
        else if (paramKey == "mix" || paramKey == "drywet")
            setDryWet(v);
        else if (paramKey == "vol" || paramKey == "volume")
            setOutputGain(v * 1.5f);
    }

    void processBlock(float* left, float* right, int numSamples) override
    {
        if (left == nullptr || numSamples <= 0)
            return;

        const float phaseInc = lfoRateHz / static_cast<float>(sr);
        const float maxF = static_cast<float>(sr * 0.40);

        for (int i = 0; i < numSamples; ++i)
        {
            const float modL = 0.5f + 0.5f * std::sin(juce::MathConstants<float>::twoPi * lfoPhase);
            const float modR = 0.5f + 0.5f * std::cos(juce::MathConstants<float>::twoPi * lfoPhase);

            lfoPhase += phaseInc;
            if (lfoPhase >= 1.0f)
                lfoPhase -= 1.0f;

            const float sweepSpan = 1.0f + lfoDepth * 3.2f;
            const float freqL = juce::jlimit(60.0f, maxF, centerFreqHz * std::pow(sweepSpan, modL - 0.5f));
            const float freqR = juce::jlimit(60.0f, maxF, centerFreqHz * std::pow(sweepSpan, modR - 0.5f));

            left[i] = processChannel(0, left[i], freqL);
            if (right != nullptr)
                right[i] = processChannel(1, right[i], freqR);
        }
    }

private:
    float processChannel(int c, float in, float freqHz) noexcept
    {
        const float x = std::tanh(in + fbState[c] * feedback);

        stages[c][0].SetCenterFreq(freqHz);
        stages[c][0].SetFilterBandwidth(bandwidthHz);
        stages[c][0].Process(x);
        const float notch1 = stages[c][0].Bandreject();

        stages[c][1].SetCenterFreq(juce::jlimit(60.0f, static_cast<float>(sr * 0.40), freqHz * 1.65f));
        stages[c][1].SetFilterBandwidth(bandwidthHz * 1.2f);
        stages[c][1].Process(notch1);
        const float notch2 = stages[c][1].Bandreject();

        fbState[c] = sanitizeSample(notch2);
        return sanitizeSample(notch2);
    }

    double sr = 48000.0;
    float centerFreqHz = 850.0f;
    float bandwidthHz = 350.0f;
    float lfoRateHz = 0.6f;
    float lfoDepth = 0.75f;
    float feedback = 0.45f;
    float lfoPhase = 0.0f;

    daisysp::Soap stages[2][2];
    float fbState[2] = { 0.0f, 0.0f };
};

} // namespace mimo::dsp
