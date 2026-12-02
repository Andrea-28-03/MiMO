#pragma once

#include "../../NodeAudioProcessor.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <vector>
#include <cmath>
#include <random>
#include <algorithm>

namespace mimo::dsp
{

/**
 * GridsDrummerNode - Mutable Instruments GRIDS Topographic Drum Companion
 * Generatore ritmico topografico a 3 canali (Bass Drum, Snare, Hi-Hat) + Accento CV
 * che mappa uno spazio 2D continuo di groove interpolati tra vari generi musicali.
 */
class GridsDrummerNode : public mimo::audio::NodeAudioProcessor
{
public:
    GridsDrummerNode()
    {
        initPatternMaps();
    }

    ~GridsDrummerNode() override = default;

    void reset(double newSampleRate) noexcept override
    {
        sampleRate = (newSampleRate > 1000.0) ? newSampleRate : 48000.0;
        phase = 0.0;
        currentStep = 0;
        triggerPulseBD = 0.0f;
        triggerPulseSD = 0.0f;
        triggerPulseHH = 0.0f;
        kickTrig.store(false);
        snareTrig.store(false);
        hatTrig.store(false);
        previewEnvBD = 0.0f;
        previewEnvSD = 0.0f;
        previewEnvHH = 0.0f;
        phaseOscBD = 0.0f;
        setOutputGain(1.0f);
    }

    void trigger(int /*voiceIndex*/, float /*velocity*/) noexcept override
    {
        if (isTriggerResetMode())
        {
            phase = 0.0;
            currentStep = 0;
            evaluateGridsStep(currentStep, mapXParam.load(), mapYParam.load(), densityParam.load(), chaosParam.load());
            return;
        }
        phase = 0.0;
        const int totalSteps = std::max(1, stepsParam.load());
        currentStep = (currentStep + 1) % totalSteps;
        evaluateGridsStep(currentStep % 16, mapXParam.load(), mapYParam.load(), densityParam.load(), chaosParam.load());
    }

    void setBpm(float newBpm) override { bpmParam.store(juce::jlimit(30.0f, 300.0f, newBpm)); }
    float getBpm() const noexcept override { return bpmParam.load(); }

    void setTransportPlaying(bool isPlaying) noexcept override { transportRunning.store(isPlaying); }
    void rewindTransport() noexcept override
    {
        phase = 0.0;
        currentStep = 0;
        kickTrig.store(false);
        snareTrig.store(false);
        hatTrig.store(false);
    }
    void syncToTransportBeat(double beatPos, float newBpm) noexcept override
    {
        bpmParam.store(juce::jlimit(30.0f, 300.0f, newBpm));
        const int totalSteps = std::max(1, stepsParam.load());
        const double stepFloat = std::max(0.0, beatPos) * 4.0;
        const long long stIdx = static_cast<long long>(std::floor(stepFloat + 1e-9));
        currentStep = static_cast<int>(stIdx % totalSteps);
        phase = stepFloat - std::floor(stepFloat);
        kickTrig.store(false);
        snareTrig.store(false);
        hatTrig.store(false);
    }

    void setSteps(int newSteps) override { stepsParam.store(juce::jlimit(1, 64, newSteps)); }
    int getSteps() const noexcept override { return stepsParam.load(); }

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
        else if (paramKey == "map_x" || paramKey == "x")
        {
            mapXParam.store(normalizedValue > 1.0f ? juce::jlimit(0.0f, 100.0f, normalizedValue) * 0.01f
                                                   : juce::jlimit(0.0f, 1.0f, normalizedValue));
        }
        else if (paramKey == "map_y" || paramKey == "y")
        {
            mapYParam.store(normalizedValue > 1.0f ? juce::jlimit(0.0f, 100.0f, normalizedValue) * 0.01f
                                                   : juce::jlimit(0.0f, 1.0f, normalizedValue));
        }
        else if (paramKey == "density")
        {
            densityParam.store(normalizedValue > 1.0f ? juce::jlimit(0.0f, 100.0f, normalizedValue) * 0.01f
                                                      : juce::jlimit(0.0f, 1.0f, normalizedValue));
        }
        else if (paramKey == "chaos")
        {
            chaosParam.store(normalizedValue > 1.0f ? juce::jlimit(0.0f, 100.0f, normalizedValue) * 0.01f
                                                    : juce::jlimit(0.0f, 1.0f, normalizedValue));
        }
        else if (paramKey == "tone")
        {
            toneParam.store(normalizedValue > 1.0f ? juce::jlimit(0.0f, 100.0f, normalizedValue) * 0.01f
                                                   : juce::jlimit(0.0f, 1.0f, normalizedValue));
        }
        else if (paramKey == "decay")
        {
            decayParam.store(normalizedValue > 1.0f ? juce::jlimit(10.0f, 100.0f, normalizedValue) * 0.01f
                                                    : juce::jlimit(0.1f, 1.0f, 0.1f + normalizedValue * 0.9f));
        }
        else if (paramKey == "steps" || paramKey == "step" || paramKey == "length")
        {
            const int s = (normalizedValue > 1.0f) ? juce::jlimit(1, 64, juce::roundToInt(normalizedValue))
                                                   : (1 + juce::roundToInt(juce::jlimit(0.0f, 1.0f, normalizedValue) * 63.0f));
            stepsParam.store(s);
        }
    }

    float getParam(const juce::String& key) const
    {
        if (key == "vol")     return volParam.load();
        if (key == "bpm")     return bpmParam.load();
        if (key == "steps")   return static_cast<float>(stepsParam.load());
        if (key == "map_x")   return mapXParam.load() * 100.0f;
        if (key == "map_y")   return mapYParam.load() * 100.0f;
        if (key == "density") return densityParam.load() * 100.0f;
        if (key == "chaos")   return chaosParam.load() * 100.0f;
        return 0.0f;
    }

    // Trigger state query per pin routing
    bool isTriggerActiveBD() const noexcept { return triggerPulseBD > 0.05f; }
    bool isTriggerActiveSD() const noexcept { return triggerPulseSD > 0.05f; }
    bool isTriggerActiveHH() const noexcept { return triggerPulseHH > 0.05f; }
    bool pullKickTrigger() noexcept { return kickTrig.exchange(false); }
    bool pullSnareTrigger() noexcept { return snareTrig.exchange(false); }
    bool pullHatTrigger() noexcept { return hatTrig.exchange(false); }
    float getAccentCV() const noexcept { return currentAccent; }
    int getCurrentStep() const noexcept { return currentStep; }

    float getModulationValue(const juce::String& pinId = "mod:out") const noexcept override
    {
        if (pinId.containsIgnoreCase("bd"))
            return triggerPulseBD;
        if (pinId.containsIgnoreCase("sd"))
            return triggerPulseSD;
        if (pinId.containsIgnoreCase("hh"))
            return triggerPulseHH;
        return currentAccent;
    }

    void triggerMidiNote(int midiNote, float velocity) noexcept override
    {
        const float v = juce::jlimit(0.25f, 1.0f, velocity);
        if (midiNote <= 37)
        {
            previewEnvBD = v;
            phaseOscBD = 0.0f;
            triggerPulseBD = 1.0f;
        }
        else if (midiNote <= 40)
        {
            previewEnvSD = v;
            triggerPulseSD = 1.0f;
        }
        else
        {
            previewEnvHH = v;
            triggerPulseHH = 1.0f;
        }
    }

    void processBlock(float* left, float* right, int numSamples) noexcept override
    {
        if (numSamples <= 0)
            return;

        const bool runAutonomousClock = transportRunning.load(std::memory_order_acquire) && !isSequencerClockSuppressed();
        if (!runAutonomousClock && previewEnvBD <= 0.001f && previewEnvSD <= 0.001f && previewEnvHH <= 0.001f)
            return;

        const float vol = volParam.load();
        const float bpm = bpmParam.load();
        const float mapX = mapXParam.load();
        const float mapY = mapYParam.load();
        const float density = densityParam.load();
        const float chaos = chaosParam.load();
        const int totalSteps = std::max(1, stepsParam.load());

        // 16 step per battuta: 4 step per quarto (16th notes)
        const double stepDuration = (60.0 / static_cast<double>(bpm)) * 0.25 * sampleRate;
        const double phaseInc = 1.0 / std::max(10.0, stepDuration);

        for (int i = 0; i < numSamples; ++i)
        {
            if (runAutonomousClock)
            {
                phase += phaseInc;
                if (phase >= 1.0)
                {
                    phase -= 1.0;
                    currentStep = (currentStep + 1) % totalSteps;
                    evaluateGridsStep(currentStep % 16, mapX, mapY, density, chaos);
                }
            }

            // Decadimento degli impulsi trigger (pulse out)
            triggerPulseBD *= 0.992f;
            triggerPulseSD *= 0.992f;
            triggerPulseHH *= 0.992f;

            // Sintesi percussiva preview interna (Kick analogico, Snare con rumore, Hi-hat metallico)
            const float tone = toneParam.load();
            const float dec = decayParam.load();
            const float bdDecay = 0.9940f + dec * 0.0052f;
            const float sdDecay = 0.9910f + dec * 0.0072f;
            const float hhDecay = 0.9850f + dec * 0.0115f;

            float synthOut = 0.0f;

            // BD: inviluppo pitch sweep sinusoidale + saturazione timbro
            if (previewEnvBD > 0.001f)
            {
                const float baseHz = 38.0f + tone * 32.0f;
                const float sweepHz = 70.0f + tone * 140.0f;
                const float pitchHz = baseHz + previewEnvBD * sweepHz;
                phaseOscBD += pitchHz * (juce::MathConstants<float>::twoPi / static_cast<float>(sampleRate));
                if (phaseOscBD >= juce::MathConstants<float>::twoPi) phaseOscBD -= juce::MathConstants<float>::twoPi;
                const float rawBd = std::sin(phaseOscBD);
                synthOut += std::tanh(rawBd * (1.0f + tone * 2.2f)) * previewEnvBD * 0.85f;
                previewEnvBD *= bdDecay;
            }

            // SD: corpo tonale + noise burst
            if (previewEnvSD > 0.001f)
            {
                const float noise = (static_cast<float>(rand()) / static_cast<float>(RAND_MAX) * 2.0f - 1.0f);
                const float body = std::sin(phaseOscBD * 2.7f) * (1.0f - tone * 0.6f) * 0.4f;
                synthOut += (noise * (0.35f + tone * 0.45f) + body) * previewEnvSD * 0.65f;
                previewEnvSD *= sdDecay;
            }

            // HH: noise acuto filtrato + componente metallica
            if (previewEnvHH > 0.001f)
            {
                const float noiseH = (static_cast<float>(rand()) / static_cast<float>(RAND_MAX) * 2.0f - 1.0f);
                const float metal = std::sin(phaseOscBD * 9.3f) * tone * 0.35f;
                synthOut += (noiseH * 0.35f + metal) * previewEnvHH * (0.25f + tone * 0.25f);
                previewEnvHH *= hhDecay;
            }

            const float sampleVal = synthOut * vol;
            if (left)  left[i] += sampleVal;
            if (right) right[i] += sampleVal;
        }
    }

private:
    void initPatternMaps()
    {
        // 4 mappe base di drum density (16 step ciascuna, 3 canali)
        // Mappa 0: Four-on-the-floor House / Disco
        // Mappa 1: Breakbeat Funk / Hip-Hop
        // Mappa 2: Reggae / Dub One-Drop
        // Mappa 3: Afrobeat / Poliritmico sincopato
        static constexpr uint8_t bdMap[4][16] = {
            { 255,   0,   0,   0, 255,   0,   0,   0, 255,   0,   0,   0, 255,   0,   0,   0 },
            { 255,   0,  80,   0,   0,   0, 180,   0,   0, 120, 255,   0,   0,   0,  60,   0 },
            {   0,   0,   0,   0,   0,   0,   0,   0, 255,   0,   0,   0,   0,   0,  80,   0 },
            { 255,   0,   0, 180,   0, 220,   0,   0,   0, 200,   0, 150, 255,   0,  90,   0 }
        };

        static constexpr uint8_t sdMap[4][16] = {
            {   0,   0,   0,   0, 255,   0,   0,   0,   0,   0,   0,   0, 255,   0,   0,   0 },
            {   0,   0,   0,   0, 255,   0,  40,   0,   0,   0,   0,  60, 255,   0,  70,   0 },
            {   0,   0,   0,   0,   0,   0,   0,   0, 255,   0,   0,   0,   0,   0,   0,   0 },
            {   0,   0, 220,   0,   0,   0, 240,   0,   0,   0, 200,   0,   0, 180,   0,   0 }
        };

        static constexpr uint8_t hhMap[4][16] = {
            {   0,   0, 255,   0,   0,   0, 255,   0,   0,   0, 255,   0,   0,   0, 255,   0 },
            { 220, 140, 240, 160, 220, 140, 255, 170, 220, 140, 240, 160, 220, 180, 255, 190 },
            { 200,   0, 200,   0, 200,   0, 200,   0, 200,   0, 200,   0, 200,   0, 200,   0 },
            { 255, 160, 120, 255, 160, 120, 255, 160, 120, 255, 160, 120, 255, 160, 120, 255 }
        };

        for (int m = 0; m < 4; ++m)
            for (int s = 0; s < 16; ++s)
            {
                patternBD[m][s] = bdMap[m][s];
                patternSD[m][s] = sdMap[m][s];
                patternHH[m][s] = hhMap[m][s];
            }
    }

    void evaluateGridsStep(int step, float x, float y, float density, float chaos)
    {
        // Bilinear interpolation tra le 4 mappe
        const float w00 = (1.0f - x) * (1.0f - y);
        const float w10 = x * (1.0f - y);
        const float w01 = (1.0f - x) * y;
        const float w11 = x * y;

        auto interpolateDensity = [&](const uint8_t pat[4][16]) -> float {
            float val = static_cast<float>(pat[0][step]) * w00 +
                        static_cast<float>(pat[1][step]) * w10 +
                        static_cast<float>(pat[2][step]) * w01 +
                        static_cast<float>(pat[3][step]) * w11;
            return val / 255.0f;
        };

        float dBD = interpolateDensity(patternBD);
        float dSD = interpolateDensity(patternSD);
        float dHH = interpolateDensity(patternHH);

        // Aggiungi caos casuale
        if (chaos > 0.01f)
        {
            const float rBD = (static_cast<float>(rand()) / static_cast<float>(RAND_MAX) * 2.0f - 1.0f) * chaos * 0.55f;
            const float rSD = (static_cast<float>(rand()) / static_cast<float>(RAND_MAX) * 2.0f - 1.0f) * chaos * 0.55f;
            const float rHH = (static_cast<float>(rand()) / static_cast<float>(RAND_MAX) * 2.0f - 1.0f) * chaos * 0.55f;
            dBD = juce::jlimit(0.0f, 1.0f, dBD + rBD);
            dSD = juce::jlimit(0.0f, 1.0f, dSD + rSD);
            dHH = juce::jlimit(0.0f, 1.0f, dHH + rHH);
        }

        // Soglia di trigger definita dal parametro density globale (0 - 1)
        const float threshold = 1.0f - density;

        if (dBD > threshold && dBD > 0.1f)
        {
            triggerPulseBD = 1.0f;
            kickTrig.store(true);
            previewEnvBD = 1.0f;
        }
        if (dSD > threshold && dSD > 0.1f)
        {
            triggerPulseSD = 1.0f;
            snareTrig.store(true);
            previewEnvSD = 1.0f;
        }
        if (dHH > threshold && dHH > 0.1f)
        {
            triggerPulseHH = 1.0f;
            hatTrig.store(true);
            previewEnvHH = 1.0f;
        }

        // Accento CV basato sulla densità combinata
        currentAccent = std::max({ dBD, dSD, dHH });
    }

    double sampleRate = 48000.0;
    double phase = 0.0;
    int currentStep = 0;

    uint8_t patternBD[4][16] = {};
    uint8_t patternSD[4][16] = {};
    uint8_t patternHH[4][16] = {};

    float triggerPulseBD = 0.0f;
    float triggerPulseSD = 0.0f;
    float triggerPulseHH = 0.0f;
    float currentAccent = 0.0f;
    std::atomic<bool> kickTrig { false };
    std::atomic<bool> snareTrig { false };
    std::atomic<bool> hatTrig { false };

    float previewEnvBD = 0.0f;
    float previewEnvSD = 0.0f;
    float previewEnvHH = 0.0f;
    float phaseOscBD = 0.0f;

    std::atomic<float> volParam { 1.0f };
    std::atomic<float> bpmParam { 120.0f };
    std::atomic<int> stepsParam { 16 };
    std::atomic<float> mapXParam { 0.35f };
    std::atomic<float> mapYParam { 0.40f };
    std::atomic<float> densityParam { 0.65f };
    std::atomic<float> chaosParam { 0.15f };
    std::atomic<float> toneParam { 0.50f };
    std::atomic<float> decayParam { 0.55f };
    std::atomic<bool> transportRunning { true };
};

} // namespace mimo::dsp
