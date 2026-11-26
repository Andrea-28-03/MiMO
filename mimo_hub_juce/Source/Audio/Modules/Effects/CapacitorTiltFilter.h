#pragma once

#include "../../DSPUtils.h"
#include "../../NodeAudioProcessor.h"
#include "SVFFilter.h"
#include <cmath>

namespace mimo::dsp
{

// ============================================================================
// DJ Analog Tilt / Capacitor2 Isolator
// Sweep bipolare istantaneo: Passa-Basso <- Neutro (0%) -> Passa-Alto
// Con saturazione dielettrica calda a condensatore analogico
// ============================================================================
class CapacitorTiltFilterNode : public mimo::audio::NodeAudioProcessor
{
public:
    void reset(double sampleRate) override
    {
        sr = std::max(8000.0, sampleRate);
        for (int c = 0; c < 2; ++c)
        {
            svfA[c].reset(sr);
            svfB[c].reset(sr);
        }
        updateFilter();
    }

    void setParameter(const juce::String& paramKey, float normalizedValue) override
    {
        const float v = juce::jlimit(0.0f, 1.0f, normalizedValue);
        if (paramKey == "tilt" || paramKey == "cutoff")
            baseTiltNorm = v; // 0..0.48 = LP, 0.50 = Flat, 0.52..1.0 = HP
        else if (paramKey == "res" || paramKey == "resonance")
            baseResoQ = 0.65f + v * 5.85f; // 0.65 .. 6.5
        else if (paramKey == "mod_wheel" || paramKey == "mod")
            modWheel = v;
        else if (paramKey == "drive")
            driveGain = std::pow(10.0f, (v * 18.0f) / 20.0f); // 0 .. +18 dB
        else if (paramKey == "mix" || paramKey == "drywet")
            setDryWet(v);
        else if (paramKey == "vol" || paramKey == "volume")
            setOutputGain(v * 1.5f);

        updateFilter();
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
    float processChannel(int c, float in) noexcept
    {
        // Calore dielettrico analogico (Airwindows Capacitor2-style soft hysteresis)
        const float warmed = std::tanh(in * driveGain) / std::max(1.0f, driveGain * 0.55f);

        // Zona morta centrale [0.47 .. 0.53] per bypass neutro pulito in posizione DJ 12 o'clock
        if (tiltNorm >= 0.47f && tiltNorm <= 0.53f)
            return sanitizeSample(warmed);

        const float stage1 = svfA[c].process(warmed);
        const float stage2 = svfB[c].process(stage1);

        // Crossfade morbido vicino al centro per evitare click di transizione
        float wetAmount = 1.0f;
        if (tiltNorm < 0.47f)
            wetAmount = juce::jlimit(0.0f, 1.0f, (0.47f - tiltNorm) / 0.08f);
        else
            wetAmount = juce::jlimit(0.0f, 1.0f, (tiltNorm - 0.53f) / 0.08f);

        return sanitizeSample(warmed * (1.0f - wetAmount) + stage2 * wetAmount);
    }

    void updateFilter() noexcept
    {
        tiltNorm = juce::jlimit(0.0f, 1.0f, baseTiltNorm + modWheel * 0.48f);
        resoQ = juce::jlimit(0.65f, 7.5f, baseResoQ + modWheel * 1.8f);
        const float maxF = static_cast<float>(sr * 0.43);
        if (tiltNorm < 0.5f)
        {
            // Sweep LP da 18000 Hz (vicino al centro) giù fino a 35 Hz (tutto a sinistra)
            const float t = juce::jlimit(0.0f, 1.0f, tiltNorm / 0.47f);
            const float lpHz = juce::jlimit(35.0f, maxF, 35.0f * std::pow(500.0f, t));
            svfA[0].setParameters(lpHz, resoQ, SVF_ZDF::Mode::LowPass);
            svfA[1].setParameters(lpHz, resoQ, SVF_ZDF::Mode::LowPass);
            svfB[0].setParameters(lpHz, 0.707f, SVF_ZDF::Mode::LowPass);
            svfB[1].setParameters(lpHz, 0.707f, SVF_ZDF::Mode::LowPass);
        }
        else
        {
            // Sweep HP da 25 Hz (vicino al centro) su fino a 12000 Hz (tutto a destra)
            const float t = juce::jlimit(0.0f, 1.0f, (tiltNorm - 0.53f) / 0.47f);
            const float hpHz = juce::jlimit(25.0f, maxF * 0.85f, 25.0f * std::pow(480.0f, t));
            svfA[0].setParameters(hpHz, resoQ, SVF_ZDF::Mode::HighPass);
            svfA[1].setParameters(hpHz, resoQ, SVF_ZDF::Mode::HighPass);
            svfB[0].setParameters(hpHz, 0.707f, SVF_ZDF::Mode::HighPass);
            svfB[1].setParameters(hpHz, 0.707f, SVF_ZDF::Mode::HighPass);
        }
    }

    double sr = 48000.0;
    float baseTiltNorm = 0.5f;
    float baseResoQ = 1.6f;
    float modWheel = 0.0f;
    float tiltNorm = 0.5f;
    float resoQ = 1.6f;
    float driveGain = 1.58f;

    SVF_ZDF svfA[2];
    SVF_ZDF svfB[2];
};

} // namespace mimo::dsp
