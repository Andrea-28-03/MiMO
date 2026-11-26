#pragma once

#include "../../NodeAudioProcessor.h"
#include "../../DSPUtils.h"
#include <cmath>
#include <algorithm>

namespace mimo::dsp
{

// ============================================================================
// BitcrushNode: Riduttore di Risoluzione e Downsampler Vintage Lofi (Bespoke/Daisy)
// Simula l'aliasing e la quantizzazione a bassa risoluzione (8-bit, 12-bit, ecc.)
// ============================================================================
class BitcrushNode : public mimo::audio::NodeAudioProcessor
{
public:
    BitcrushNode() = default;
    ~BitcrushNode() override = default;

    void reset(double sampleRate) noexcept override
    {
        sr = std::max(8000.0, sampleRate);
        sampleCounterL = 0;
        sampleCounterR = 0;
        heldSampleL = 0.0f;
        heldSampleR = 0.0f;
        setDryWet(1.0f);
        setOutputGain(1.0f);
    }

    void setParameter(const juce::String& paramKey, float normalizedValue) override
    {
        const float v = juce::jlimit(0.0f, 1.0f, normalizedValue);

        if (paramKey == "vol" || paramKey == "volume")
        {
            setOutputGain(v * 1.5f);
        }
        else if (paramKey == "crush" || paramKey == "bits" || paramKey == "resolution")
        {
            // Da 24 bit a 2 bit
            const float bits = 24.0f - v * 22.0f;
            bitDepth = std::pow(2.0f, bits);
            invBitDepth = 1.0f / bitDepth;
        }
        else if (paramKey == "downsample" || paramKey == "rate" || paramKey == "freq")
        {
            // Da 1 (nessun downsample) a 32 (downsample pesante)
            downsampleFactor = std::max(1, static_cast<int>(1.0f + v * 31.0f));
        }
        else if (paramKey == "mix" || paramKey == "drywet")
        {
            setDryWet(v);
        }
    }

    void processBlock(float* left, float* right, int numSamples) noexcept override
    {
        if (numSamples <= 0 || left == nullptr)
            return;

        const float depth = bitDepth;
        const float invDepth = invBitDepth;
        const int factor = downsampleFactor;

        for (int i = 0; i < numSamples; ++i)
        {
            // Canale Sinistro
            if (sampleCounterL < factor - 1)
            {
                ++sampleCounterL;
            }
            else
            {
                heldSampleL = left[i];
                sampleCounterL = 0;
            }
            left[i] = static_cast<float>(static_cast<int>(heldSampleL * depth)) * invDepth;

            // Canale Destro
            if (right != nullptr)
            {
                if (sampleCounterR < factor - 1)
                {
                    ++sampleCounterR;
                }
                else
                {
                    heldSampleR = right[i];
                    sampleCounterR = 0;
                }
                right[i] = static_cast<float>(static_cast<int>(heldSampleR * depth)) * invDepth;
            }
        }
    }

private:
    double sr { 44100.0 };
    float bitDepth { 65536.0f }; // 16 bit default
    float invBitDepth { 1.0f / 65536.0f };
    int downsampleFactor { 1 };

    int sampleCounterL { 0 };
    int sampleCounterR { 0 };
    float heldSampleL { 0.0f };
    float heldSampleR { 0.0f };
};

} // namespace mimo::dsp
