#pragma once

#include "../../DSPUtils.h"
#include "../../NodeAudioProcessor.h"
#include "SVFFilter.h"
#include <cmath>

namespace mimo::dsp
{

// ============================================================================
// Formant / Vocal Vowel Filter (3 Banchi Risonanti Paralleli A-E-I-O-U)
// Trasforma qualsiasi synth, basso o percussione in formanti vocali cantate
// ============================================================================
class FormantVowelFilterNode : public mimo::audio::NodeAudioProcessor
{
public:
    void reset(double sampleRate) override
    {
        sr = std::max(8000.0, sampleRate);
        for (int c = 0; c < 2; ++c)
            for (int f = 0; f < 3; ++f)
                formants[c][f].reset(sr);
        updateFormants();
    }

    void setParameter(const juce::String& paramKey, float normalizedValue) override
    {
        const float v = juce::jlimit(0.0f, 1.0f, normalizedValue);
        if (paramKey == "vowel")
            baseVowelMorph = v; // 0=A, 0.25=E, 0.5=I, 0.75=O, 1.0=U
        else if (paramKey == "shift")
            baseShiftSemitones = -12.0f + v * 24.0f; // -12 .. +12 semitoni
        else if (paramKey == "mod_wheel" || paramKey == "mod")
            modWheel = v;
        else if (paramKey == "res" || paramKey == "resonance")
            formantQ = 2.0f + v * 23.0f; // Q 2 .. 25
        else if (paramKey == "drive")
            driveGain = std::pow(10.0f, (v * 18.0f) / 20.0f); // 0 .. +18 dB
        else if (paramKey == "mix" || paramKey == "drywet")
            setDryWet(v);
        else if (paramKey == "vol" || paramKey == "volume")
            setOutputGain(v * 1.5f);

        updateFormants();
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
        const float x = std::tanh(in * driveGain);
        const float f1 = formants[c][0].process(x) * 1.00f;
        const float f2 = formants[c][1].process(x) * 0.78f;
        const float f3 = formants[c][2].process(x) * 0.45f;

        // Compensazione guadagno in base a Q per mantenere volume musicale costante
        const float qComp = 1.0f + std::sqrt(formantQ) * 0.35f;
        return sanitizeSample(std::tanh((f1 + f2 + f3) * qComp * 0.65f));
    }

    void updateFormants() noexcept
    {
        vowelMorph = juce::jlimit(0.0f, 1.0f, baseVowelMorph + modWheel * (1.0f - baseVowelMorph * 0.35f));
        shiftSemitones = juce::jlimit(-12.0f, 18.0f, baseShiftSemitones + modWheel * 5.0f);

        // Tabella formanti vocali (F1, F2, F3 in Hz): A, E, I, O, U
        static constexpr float kTable[5][3] = {
            { 730.0f, 1090.0f, 2440.0f }, // A
            { 530.0f, 1840.0f, 2480.0f }, // E
            { 270.0f, 2290.0f, 3010.0f }, // I
            { 570.0f,  840.0f, 2410.0f }, // O
            { 300.0f,  870.0f, 2240.0f }  // U
        };

        const float scaled = vowelMorph * 4.0f;
        const int idx0 = juce::jlimit(0, 3, static_cast<int>(scaled));
        const int idx1 = idx0 + 1;
        const float frac = scaled - static_cast<float>(idx0);

        const float shiftRatio = std::pow(2.0f, shiftSemitones / 12.0f);
        const float maxF = static_cast<float>(sr * 0.43);

        for (int f = 0; f < 3; ++f)
        {
            const float baseHz = kTable[idx0][f] * (1.0f - frac) + kTable[idx1][f] * frac;
            const float freq = juce::jlimit(60.0f, maxF, baseHz * shiftRatio);
            const float q = (f == 0) ? formantQ : (f == 1 ? formantQ * 1.15f : formantQ * 1.35f);
            formants[0][f].setParameters(freq, q, SVF_ZDF::Mode::BandPass);
            formants[1][f].setParameters(freq, q, SVF_ZDF::Mode::BandPass);
        }
    }

    double sr = 48000.0;
    float baseVowelMorph = 0.25f;
    float baseShiftSemitones = 0.0f;
    float modWheel = 0.0f;
    float vowelMorph = 0.25f;
    float shiftSemitones = 0.0f;
    float formantQ = 10.0f;
    float driveGain = 1.58f;

    SVF_ZDF formants[2][3];
};

} // namespace mimo::dsp
