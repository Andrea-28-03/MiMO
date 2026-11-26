#pragma once

#include "../../NodeAudioProcessor.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <vector>
#include <cmath>
#include <array>
#include <algorithm>

namespace mimo::dsp
{

/**
 * ParsimoniousChordNode - Intelligent Voice-Leading Harmony Companion
 * Algoritmo di conduzione delle voci con parsimonia (Neo-Riemannian voice leading).
 * Mantiene note comuni e sposta le altre voci per minimi intervalli (semitono/tono),
 * garantendo transizioni armoniche fluide senza salti paralleli sgradevoli.
 */
class ParsimoniousChordNode : public mimo::audio::NodeAudioProcessor
{
public:
    ParsimoniousChordNode()
    {
        currentVoices = { 48, 55, 60, 64 }; // C Major
        targetVoices  = { 48, 55, 60, 64 };
        for (int v = 0; v < 4; ++v)
        {
            voiceOscPhase[v] = 0.0f;
            voiceEnvs[v] = 0.0f;
            atomicVoices[static_cast<size_t>(v)].store(currentVoices[static_cast<size_t>(v)]);
        }
    }

    ~ParsimoniousChordNode() override = default;

    void reset(double newSampleRate) noexcept override
    {
        sampleRate = (newSampleRate > 1000.0) ? newSampleRate : 48000.0;
        phase = 0.0;
        chordIndex = 0;
        chordTriggered.store(false);
        for (int v = 0; v < 4; ++v)
        {
            voiceOscPhase[v] = 0.0f;
            voiceEnvs[v] = 0.0f;
        }
        setOutputGain(1.0f);
    }

    void setBpm(float newBpm) override { bpmParam.store(juce::jlimit(30.0f, 300.0f, newBpm)); }
    float getBpm() const noexcept override { return bpmParam.load(); }

    void setChord(int newRootNote, int typeIdx) override
    {
        mimo::audio::NodeAudioProcessor::setChord(newRootNote, typeIdx);
        const int t = juce::jlimit(0, 7, typeIdx);
        int mappedStyle = 0; // Pop/Maj
        if (t == 1 || t == 3 || t == 4) mappedStyle = 1; // Jazz/Min7
        else if (t == 2 || t == 6 || t == 7) mappedStyle = 2; // Neo-Riemannian/7/Dim/Aug
        else if (t == 5) mappedStyle = 3; // Ambient/Sus4
        typeParam.store(mappedStyle);
        computeNextChord(mappedStyle, chordIndex);
    }

    void setParameter(const juce::String& paramKey, float normalizedValue) override
    {
        if (paramKey == "vol" || paramKey == "volume")
        {
            volParam.store(juce::jlimit(0.0f, 1.5f, normalizedValue * 1.5f));
            setOutputGain(volParam.load());
        }
        else if (paramKey == "bpm")
        {
            bpmParam.store(normalizedValue > 1.0f ? juce::jlimit(40.0f, 240.0f, normalizedValue)
                                                  : 40.0f + normalizedValue * 200.0f);
        }
        else if (paramKey == "motion" || paramKey == "smooth")
        {
            motionParam.store(normalizedValue > 1.0f ? juce::jlimit(0.0f, 100.0f, normalizedValue) * 0.01f
                                                     : juce::jlimit(0.0f, 1.0f, normalizedValue));
        }
        else if (paramKey == "type" || paramKey == "style")
        {
            const float scaled = (normalizedValue > 1.0f) ? juce::jlimit(0.0f, 3.0f, normalizedValue)
                                                          : juce::jlimit(0.0f, 1.0f, normalizedValue) * 3.0f;
            const int nextStyle = static_cast<int>(std::round(scaled));
            if (nextStyle != typeParam.load())
            {
                typeParam.store(nextStyle);
                computeNextChord(nextStyle, chordIndex);
            }
        }
        else if (paramKey == "spread" || paramKey == "voicing")
        {
            const float scaled = (normalizedValue > 1.0f) ? juce::jlimit(0.0f, 2.0f, normalizedValue)
                                                          : juce::jlimit(0.0f, 1.0f, normalizedValue) * 2.0f;
            const int nextSpread = static_cast<int>(std::round(scaled));
            if (nextSpread != spreadParam.load())
            {
                spreadParam.store(nextSpread);
                computeNextChord(typeParam.load(), chordIndex);
            }
        }
        else if (paramKey == "tone")
        {
            toneParam.store(normalizedValue > 1.0f ? juce::jlimit(0.0f, 100.0f, normalizedValue) * 0.01f
                                                   : juce::jlimit(0.0f, 1.0f, normalizedValue));
        }
    }

    float getParam(const juce::String& key) const
    {
        if (key == "vol")    return volParam.load();
        if (key == "motion") return motionParam.load() * 100.0f;
        if (key == "type")   return static_cast<float>(typeParam.load());
        if (key == "spread") return static_cast<float>(spreadParam.load());
        return 0.0f;
    }

    void trigger(int /*voiceIndex*/, float /*velocity*/) noexcept override
    {
        phase = 0.0;
        if (isTriggerResetMode())
        {
            chordIndex = 0;
            computeNextChord(typeParam.load(), chordIndex);
            return;
        }
        triggerNextChord();
    }

    void triggerNextChord()
    {
        const int style = typeParam.load();
        chordIndex = (chordIndex + 1) % 4;
        computeNextChord(style, chordIndex);
    }

    const std::array<int, 4>& getCurrentVoices() const noexcept { return currentVoices; }

    bool pullChordTrigger() noexcept { return chordTriggered.exchange(false); }

    void getChordMidiNotes(int outNotes[4]) const noexcept
    {
        for (int v = 0; v < 4; ++v)
            outNotes[v] = atomicVoices[static_cast<size_t>(v)].load(std::memory_order_acquire);
    }

    float getModulationValue(const juce::String& /*pinId*/ = "mod:out") const noexcept override
    {
        return static_cast<float>(chordIndex) / 3.0f;
    }

    void processBlock(float* left, float* right, int numSamples) noexcept override
    {
        if (numSamples <= 0)
            return;

        const float vol = volParam.load();
        const int style = typeParam.load();
        const float bpm = bpmParam.load();
        const float motion = motionParam.load();
        const float tone = toneParam.load();

        // Cambio accordo ogni 2 battiti a BPM
        const double chordDurationSamples = (60.0 / static_cast<double>(bpm)) * 2.0 * sampleRate;
        const double phaseInc = 1.0 / std::max(100.0, chordDurationSamples);
        const float glideAlpha = (motion > 0.05f) ? (0.002f / (0.1f + motion * 1.8f)) : 1.0f;

        for (int i = 0; i < numSamples; ++i)
        {
            phase += phaseInc;
            if (phase >= 1.0)
            {
                phase -= 1.0;
                chordIndex = (chordIndex + 1) % 4;
                computeNextChord(style, chordIndex);
            }

            // Sintesi polifonica delle 4 voci con glide fluido regolato da Fluidità (motion) e timbro da Colore (tone)
            float polySynth = 0.0f;
            for (int v = 0; v < 4; ++v)
            {
                const float midi = static_cast<float>(currentVoices[static_cast<size_t>(v)]);
                const float targetHz = 440.0f * std::pow(2.0f, (midi - 69.0f) / 12.0f);
                if (voiceCurrentHz[v] <= 1.0f) voiceCurrentHz[v] = targetHz;
                voiceCurrentHz[v] += glideAlpha * (targetHz - voiceCurrentHz[v]);

                voiceOscPhase[v] += voiceCurrentHz[v] * (juce::MathConstants<float>::twoPi / static_cast<float>(sampleRate));
                if (voiceOscPhase[v] >= juce::MathConstants<float>::twoPi)
                    voiceOscPhase[v] -= juce::MathConstants<float>::twoPi;

                const float osc = std::sin(voiceOscPhase[v])
                                + tone * 0.55f * std::sin(voiceOscPhase[v] * 2.0f)
                                + tone * 0.25f * std::sin(voiceOscPhase[v] * 3.0f);

                voiceEnvs[v] += 0.0008f * (1.0f - voiceEnvs[v]);
                polySynth += osc * voiceEnvs[v] * 0.20f;
            }

            const float sampleVal = polySynth * vol;
            if (left)  left[i] += sampleVal;
            if (right) right[i] += sampleVal;
        }
    }

private:
    void computeNextChord(int style, int idx)
    {
        // 4 stili di progressioni (4 accordi ciascuno):
        // 0: Pop I - V - vi - IV (C - G - Am - F)
        // 1: Neo-Soul ii7 - V7 - Imaj7 - vi7 (Dm7 - G7 - Cmaj7 - Am7)
        // 2: Ambient Modal I - bVII - IV - I (C - Bb - F - C)
        // 3: Cinematic i - VI - III - VII (Am - F - C - G)
        static constexpr int progressions[4][4][4] = {
            { { 48, 52, 55, 60 }, { 47, 50, 55, 59 }, { 45, 48, 52, 57 }, { 45, 48, 53, 57 } }, // Pop
            { { 50, 53, 57, 60 }, { 47, 50, 53, 59 }, { 48, 52, 55, 59 }, { 45, 48, 52, 55 } }, // Neo-Soul
            { { 48, 52, 55, 60 }, { 46, 50, 53, 58 }, { 45, 48, 53, 57 }, { 48, 52, 55, 60 } }, // Ambient
            { { 45, 48, 52, 57 }, { 45, 48, 53, 57 }, { 48, 52, 55, 60 }, { 47, 50, 55, 59 } }  // Cinematic
        };

        const int rootShift = chordRoot.load(std::memory_order_acquire) % 12;
        int rawTargets[4];
        for (int t = 0; t < 4; ++t)
            rawTargets[t] = progressions[juce::jlimit(0, 3, style)][juce::jlimit(0, 3, idx)][t] + rootShift;

        // Conduzione parsimoniosa (Parsimonious Voice Leading):
        // Per ciascuna voce attuale, trova la nota dell'accordo target che richiede lo spostamento MINIMO.
        std::array<int, 4> newVoices;
        std::array<bool, 4> noteUsed = { false, false, false, false };

        for (int v = 0; v < 4; ++v)
        {
            int bestTargetIdx = -1;
            int minDistance = 999;
            for (int t = 0; t < 4; ++t)
            {
                if (noteUsed[static_cast<size_t>(t)]) continue;
                int dist = std::abs(currentVoices[static_cast<size_t>(v)] - rawTargets[t]);
                if (dist < minDistance)
                {
                    minDistance = dist;
                    bestTargetIdx = t;
                }
            }
            if (bestTargetIdx >= 0)
            {
                newVoices[static_cast<size_t>(v)] = rawTargets[bestTargetIdx];
                noteUsed[static_cast<size_t>(bestTargetIdx)] = true;
            }
            else
            {
                newVoices[static_cast<size_t>(v)] = rawTargets[v];
            }
        }

        // Applica spread (voicing drop-2 o wide)
        const int spread = spreadParam.load();
        if (spread == 1) // Drop-2: la 2a voce dall'alto scende di un'ottava
        {
            newVoices[2] -= 12;
        }
        else if (spread == 2) // Wide: basso giù di un'ottava, soprano su di un'ottava
        {
            newVoices[0] -= 12;
            newVoices[3] += 12;
        }

        currentVoices = newVoices;
        for (int v = 0; v < 4; ++v)
        {
            const int clamped = juce::jlimit(24, 108, currentVoices[static_cast<size_t>(v)]);
            currentVoices[static_cast<size_t>(v)] = clamped;
            atomicVoices[static_cast<size_t>(v)].store(clamped, std::memory_order_release);
            voiceEnvs[v] = 0.85f; // retrigger fluido
        }
        chordTriggered.store(true, std::memory_order_release);
    }

    double sampleRate = 48000.0;
    double phase = 0.0;
    int chordIndex = 0;

    std::array<int, 4> currentVoices;
    std::array<int, 4> targetVoices;
    float voiceOscPhase[4] = {};
    float voiceEnvs[4] = {};
    float voiceCurrentHz[4] = {};

    std::atomic<float> volParam { 1.0f };
    std::atomic<float> bpmParam { 120.0f };
    std::atomic<float> motionParam { 0.90f }; // 90% parsimonia massima di default
    std::atomic<int>   typeParam { 1 };       // Neo-Soul di default
    std::atomic<int>   spreadParam { 0 };     // Close voicing di default
    std::atomic<float> toneParam { 0.45f };
    std::array<std::atomic<int>, 4> atomicVoices {};
    std::atomic<bool> chordTriggered { false };
};

} // namespace mimo::dsp
