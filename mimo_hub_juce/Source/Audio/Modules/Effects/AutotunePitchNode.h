#pragma once

#include "../../NodeAudioProcessor.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <vector>
#include <cmath>
#include <algorithm>

namespace mimo::dsp
{

/**
 * AutotunePitchNode - Real-time Vocal Pitch Correction & Hard-Tune
 * Implementazione leggera e real-time safe di correzione dell'intonazione vocale
 * basata su time-domain delay overlap-add con quantizzazione su scale modali.
 */
class AutotunePitchNode : public mimo::audio::NodeAudioProcessor
{
public:
    AutotunePitchNode()
    {
        ringBufferL.resize(ringBufferSize, 0.0f);
        ringBufferR.resize(ringBufferSize, 0.0f);
        detectBuffer.resize(detectBufferSize, 0.0f);
    }

    ~AutotunePitchNode() override = default;

    void reset(double newSampleRate) noexcept override
    {
        sampleRate = (newSampleRate > 1000.0) ? newSampleRate : 48000.0;
        std::fill(ringBufferL.begin(), ringBufferL.end(), 0.0f);
        std::fill(ringBufferR.begin(), ringBufferR.end(), 0.0f);
        std::fill(detectBuffer.begin(), detectBuffer.end(), 0.0f);
        writeIndex = 0;
        readPhase = 0.0f;
        detectWriteIdx = 0;
        currentShift = 1.0f;
        targetShift = 1.0f;
        setOutputGain(1.0f);
        setDryWet(1.0f);
    }

    void setChord(int rootNote, int typeIdx) override
    {
        mimo::audio::NodeAudioProcessor::setChord(rootNote, typeIdx);
        rootNoteParam.store(((rootNote % 12) + 12) % 12, std::memory_order_release);
        const int t = juce::jlimit(0, 7, typeIdx);
        if (t == 1 || t == 3)      scaleParam.store(2, std::memory_order_release); // Min
        else if (t == 4)           scaleParam.store(5, std::memory_order_release); // Dor
        else if (t == 2)           scaleParam.store(4, std::memory_order_release); // Blues/7
        else                       scaleParam.store(1, std::memory_order_release); // Maj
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
        else if (paramKey == "speed")
        {
            speedParam.store(normalizedValue > 1.0f ? juce::jlimit(0.0f, 100.0f, normalizedValue)
                                                    : juce::jlimit(0.0f, 1.0f, normalizedValue) * 100.0f);
        }
        else if (paramKey == "scale")
        {
            const float scaled = (normalizedValue > 1.0f)
                ? juce::jlimit(0.0f, 5.0f, normalizedValue)
                : juce::jlimit(0.0f, 1.0f, normalizedValue) * 5.0f;
            scaleParam.store(static_cast<int>(std::round(scaled)));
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
        if (key == "vol")   return volParam.load();
        if (key == "speed") return speedParam.load();
        if (key == "scale") return static_cast<float>(scaleParam.load());
        if (key == "mix")   return mixParam.load() * 100.0f;
        return 0.0f;
    }

    void processBlock(float* left, float* right, int numSamples) noexcept override
    {
        if (numSamples <= 0 || left == nullptr)
            return;

        const float vol = volParam.load();
        const float speed = speedParam.load() * 0.01f;
        const int scaleType = scaleParam.load();
        const float mix = mixParam.load();

        // Velocità di convergenza verso l'intonazione corretta:
        // Se speed è 1.0 -> 0.15 per sample (~snap immediato); se 0.05 -> ~0.0005 per sample (naturale)
        const float alpha = juce::jlimit(0.0005f, 0.15f, 0.0005f + speed * speed * 0.1495f);

        for (int i = 0; i < numSamples; ++i)
        {
            const float inL = left[i];
            const float inR = right ? right[i] : inL;

            // 1. Buffer di analisi pitch su canale mono mixato
            const float monoIn = 0.5f * (inL + inR);
            detectBuffer[static_cast<size_t>(detectWriteIdx)] = monoIn;
            detectWriteIdx = (detectWriteIdx + 1) % detectBufferSize;

            // Periodicamente calcola la frequenza fondamentale (ogni 512 campioni)
            if (detectWriteIdx == 0)
            {
                float detectedHz = detectPitchAutocorrelation();
                if (detectedHz >= 60.0f && detectedHz <= 1200.0f)
                {
                    float targetHz = quantizeToScale(detectedHz, scaleType);
                    if (targetHz > 40.0f)
                    {
                        targetShift = juce::jlimit(0.5f, 2.0f, targetHz / detectedHz);
                    }
                }
                else
                {
                    targetShift = 1.0f; // Nessun pitch chiaro (rumore o silenzio) -> shift neutro
                }
            }

            // 2. Smooth shift ratio
            currentShift += alpha * (targetShift - currentShift);

            // 3. Scrivi nel ring buffer
            ringBufferL[static_cast<size_t>(writeIndex)] = inL;
            ringBufferR[static_cast<size_t>(writeIndex)] = inR;

            // 4. Dual-head windowed pitch shifter (pitch shift in frequenza)
            // Head 1 e Head 2 sono sfalsate di mezzo periodo della finestra (windowSize = 2048)
            const float windowSize = 2048.0f;
            readPhase += (1.0f - currentShift);
            if (readPhase >= windowSize) readPhase -= windowSize;
            if (readPhase < 0.0f)        readPhase += windowSize;

            const float phase1 = readPhase;
            float phase2 = readPhase + (windowSize * 0.5f);
            if (phase2 >= windowSize) phase2 -= windowSize;

            // Finestra Hann triangolare/sinusoidale
            const float w1 = 0.5f * (1.0f - std::cos(phase1 * (juce::MathConstants<float>::twoPi / windowSize)));
            const float w2 = 0.5f * (1.0f - std::cos(phase2 * (juce::MathConstants<float>::twoPi / windowSize)));

            auto sampleAtDelay = [&](const std::vector<float>& buf, float delay) -> float {
                float rPos = static_cast<float>(writeIndex) - delay;
                while (rPos < 0.0f) rPos += static_cast<float>(ringBufferSize);
                int idx0 = static_cast<int>(rPos);
                int idx1 = (idx0 + 1) % ringBufferSize;
                float frac = rPos - static_cast<float>(idx0);
                return buf[static_cast<size_t>(idx0)] * (1.0f - frac) + buf[static_cast<size_t>(idx1)] * frac;
            };

            const float wetL = sampleAtDelay(ringBufferL, phase1) * w1 + sampleAtDelay(ringBufferL, phase2) * w2;
            const float wetR = sampleAtDelay(ringBufferR, phase1) * w1 + sampleAtDelay(ringBufferR, phase2) * w2;

            writeIndex = (writeIndex + 1) % ringBufferSize;

            // 5. Dry/Wet e Volume Master
            left[i] = (inL * (1.0f - mix) + wetL * mix) * vol;
            if (right)
                right[i] = (inR * (1.0f - mix) + wetR * mix) * vol;
        }
    }

private:
    float detectPitchAutocorrelation()
    {
        const int minLag = static_cast<int>(sampleRate / 1000.0); // 1000 Hz max
        const int maxLag = static_cast<int>(sampleRate / 60.0);   // 60 Hz min
        if (maxLag >= detectBufferSize / 2) return 0.0f;

        float bestCorr = 0.0f;
        int bestLag = -1;

        for (int lag = minLag; lag < maxLag; ++lag)
        {
            float corr = 0.0f;
            float norm = 0.0f;
            for (int j = 0; j < detectBufferSize / 2; ++j)
            {
                float s0 = detectBuffer[static_cast<size_t>(j)];
                float s1 = detectBuffer[static_cast<size_t>(j + lag)];
                corr += s0 * s1;
                norm += s0 * s0;
            }
            if (norm > 0.0001f)
            {
                float nCorr = corr / norm;
                if (nCorr > bestCorr && nCorr > 0.65f)
                {
                    bestCorr = nCorr;
                    bestLag = lag;
                }
            }
        }

        if (bestLag > 0)
            return static_cast<float>(sampleRate / static_cast<double>(bestLag));
        return 0.0f;
    }

    float quantizeToScale(float hz, int scaleType)
    {
        if (hz <= 20.0f) return hz;
        // Converti Hz in MIDI note frazionaria
        float midiNote = 69.0f + 12.0f * std::log2(hz / 440.0f);
        int nearestMidi = static_cast<int>(std::round(midiNote));

        // Note permesse nelle varie scale (relative a Do/C)
        // 0: Chromatic (tutte e 12)
        // 1: Major (0, 2, 4, 5, 7, 9, 11)
        // 2: Minor (0, 2, 3, 5, 7, 8, 10)
        // 3: Pentatonic (0, 2, 4, 7, 9)
        // 4: Blues (0, 3, 5, 6, 7, 10)
        // 5: Dorian (0, 2, 3, 5, 7, 9, 10)
        static const bool scales[6][12] = {
            { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 }, // Cromatico
            { 1, 0, 1, 0, 1, 1, 0, 1, 0, 1, 0, 1 }, // Maggiore
            { 1, 0, 1, 1, 0, 1, 0, 1, 1, 0, 1, 0 }, // Minore
            { 1, 0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 0 }, // Pentatonica
            { 1, 0, 0, 1, 0, 1, 1, 1, 0, 0, 1, 0 }, // Blues
            { 1, 0, 1, 1, 0, 1, 0, 1, 0, 1, 1, 0 }  // Dorian
        };

        const auto& scaleMask = scales[juce::jlimit(0, 5, scaleType)];
        const int root = rootNoteParam.load(std::memory_order_acquire) % 12;

        int bestNote = nearestMidi;
        int minDistance = 999;

        for (int offset = -6; offset <= 6; ++offset)
        {
            int testNote = nearestMidi + offset;
            int pitchClass = ((testNote - root) % 12 + 12) % 12;
            if (scaleMask[pitchClass])
            {
                int dist = std::abs(offset);
                if (dist < minDistance)
                {
                    minDistance = dist;
                    bestNote = testNote;
                }
            }
        }

        // Ritorna frequenza target
        return 440.0f * std::pow(2.0f, (static_cast<float>(bestNote) - 69.0f) / 12.0f);
    }

    double sampleRate = 48000.0;
    static constexpr int ringBufferSize = 8192;
    static constexpr int detectBufferSize = 1024;
    std::vector<float> ringBufferL;
    std::vector<float> ringBufferR;
    std::vector<float> detectBuffer;
    int writeIndex = 0;
    int detectWriteIdx = 0;
    float readPhase = 0.0f;
    float currentShift = 1.0f;
    float targetShift = 1.0f;

    std::atomic<float> volParam { 1.0f };
    std::atomic<float> speedParam { 85.0f };
    std::atomic<int>   scaleParam { 0 }; // 0 = Cromatico di default
    std::atomic<int>   rootNoteParam { 0 }; // 0 = C di default
    std::atomic<float> mixParam { 1.0f }; // 100% wet di default
};

} // namespace mimo::dsp
