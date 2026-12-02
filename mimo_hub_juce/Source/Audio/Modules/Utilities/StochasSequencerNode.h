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
 * StochasSequencerNode - Surge STOCHAS-style Probabilistic Polyrhythmic Sequencer
 * Sequencer con probabilità indipendenti per step, lunghezze poliritmiche (da 1 a 16 step),
 * controllo di swing e preview audio integrata.
 */
class StochasSequencerNode : public mimo::audio::NodeAudioProcessor
{
public:
    StochasSequencerNode()
    {
        // Inizializza 16 step con una melodia poliritmica pentatonica predefinita
        static constexpr int defaultNotes[16] = { 60, 63, 65, 67, 70, 72, 67, 65, 63, 60, 58, 60, 65, 67, 70, 72 };
        static constexpr float defaultProbs[16] = { 1.0f, 0.7f, 0.9f, 0.5f, 1.0f, 0.6f, 0.8f, 0.4f, 1.0f, 0.7f, 0.85f, 0.5f, 0.95f, 0.6f, 0.8f, 0.5f };

        stepNotes.resize(16);
        stepProbs.resize(16);
        for (int s = 0; s < 16; ++s)
        {
            stepNotes[static_cast<size_t>(s)] = defaultNotes[s];
            stepProbs[static_cast<size_t>(s)] = defaultProbs[s];
        }
    }

    ~StochasSequencerNode() override = default;

    void reset(double newSampleRate) noexcept override
    {
        sampleRate = (newSampleRate > 1000.0) ? newSampleRate : 48000.0;
        phase = 0.0;
        currentStep = 0;
        triggerPulse = 0.0f;
        gateLevel = 0.0f;
        previewEnv = 0.0f;
        previewPhase = 0.0f;
        atomicMidiNote.store(60);
        gateActiveAtomic.store(false);
        noteTriggered.store(false);
        setOutputGain(1.0f);
    }

    void trigger(int /*voiceIndex*/, float /*velocity*/) noexcept override
    {
        phase = 0.0;
        if (isTriggerResetMode())
            currentStep = -1;
        stepStochas();
    }

    void setBpm(float newBpm) override { bpmParam.store(juce::jlimit(30.0f, 300.0f, newBpm)); }
    float getBpm() const noexcept override { return bpmParam.load(); }

    void setTransportPlaying(bool isPlaying) noexcept override
    {
        transportRunning.store(isPlaying);
        if (!isPlaying)
        {
            gateLevel = 0.0f;
            gateActiveAtomic.store(false, std::memory_order_release);
        }
    }
    void rewindTransport() noexcept override
    {
        phase = 0.0;
        currentStep = 0;
        gateLevel = 0.0f;
        gateActiveAtomic.store(false, std::memory_order_release);
        noteTriggered.store(false, std::memory_order_release);
    }
    void syncToTransportBeat(double beatPos, float newBpm) noexcept override
    {
        bpmParam.store(juce::jlimit(30.0f, 300.0f, newBpm));
        const int sc = std::max(1, stepsParam.load());
        const double stepFloat = std::max(0.0, beatPos) * 4.0;
        const long long stIdx = static_cast<long long>(std::floor(stepFloat + 1e-9));
        currentStep = static_cast<int>(stIdx % sc);
        phase = stepFloat - std::floor(stepFloat);
        noteTriggered.store(false, std::memory_order_release);
    }

    void setSteps(int newSteps) override { stepsParam.store(juce::jlimit(1, 16, newSteps)); }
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
        else if (paramKey == "steps")
        {
            stepsParam.store(static_cast<int>(std::round(normalizedValue > 1.0f ? juce::jlimit(1.0f, 16.0f, normalizedValue)
                                                                                : 1.0f + normalizedValue * 15.0f)));
        }
        else if (paramKey == "prob")
        {
            probParam.store(normalizedValue > 1.0f ? juce::jlimit(0.0f, 100.0f, normalizedValue) * 0.01f
                                                   : juce::jlimit(0.0f, 1.0f, normalizedValue));
        }
        else if (paramKey == "swing")
        {
            swingParam.store(normalizedValue > 1.0f ? juce::jlimit(0.0f, 100.0f, normalizedValue) * 0.01f
                                                    : juce::jlimit(0.0f, 1.0f, normalizedValue));
        }
        else if (paramKey == "cutoff")
        {
            cutoffParam.store(normalizedValue > 1.0f ? juce::jlimit(150.0f, 8000.0f, normalizedValue)
                                                     : 150.0f + normalizedValue * normalizedValue * 7850.0f);
        }
        else if (paramKey == "decay")
        {
            decayParam.store(normalizedValue > 1.0f ? juce::jlimit(10.0f, 100.0f, normalizedValue) * 0.01f
                                                    : juce::jlimit(0.1f, 1.0f, 0.1f + normalizedValue * 0.9f));
        }
    }

    float getParam(const juce::String& key) const
    {
        if (key == "vol")   return volParam.load();
        if (key == "bpm")   return bpmParam.load();
        if (key == "steps") return static_cast<float>(stepsParam.load());
        if (key == "prob")  return probParam.load() * 100.0f;
        if (key == "swing") return swingParam.load() * 100.0f;
        return 0.0f;
    }

    int getCurrentStep() const noexcept { return currentStep; }
    int getCurrentNote() const noexcept
    {
        return juce::jlimit(0, 127, stepNotes[static_cast<size_t>(currentStep)] + (chordRoot.load(std::memory_order_acquire) % 12));
    }
    int getCurrentMidiNote() const noexcept { return atomicMidiNote.load(std::memory_order_acquire); }
    bool pullNoteTrigger() noexcept { return noteTriggered.exchange(false); }
    bool isGateActive() const noexcept { return gateActiveAtomic.load(std::memory_order_acquire); }
    bool isTriggerActive() const noexcept { return triggerPulse > 0.05f; }
    float getPitchCV() const noexcept { return static_cast<float>(getCurrentNote() - 48) / 48.0f; }
    float getGate() const noexcept { return gateLevel; }

    float getModulationValue(const juce::String& pinId = "mod:out") const noexcept override
    {
        if (pinId.containsIgnoreCase("gate"))
            return gateLevel;
        if (pinId.containsIgnoreCase("trigger"))
            return triggerPulse;
        return getPitchCV();
    }

    void triggerMidiNote(int midiNote, float velocity) noexcept override
    {
        externalMidiNote = juce::jlimit(0, 127, midiNote);
        useExternalMidiNote = true;
        atomicMidiNote.store(externalMidiNote, std::memory_order_release);
        previewEnv = juce::jlimit(0.25f, 1.0f, velocity);
        gateLevel = 1.0f;
        gateActiveAtomic.store(true, std::memory_order_release);
        triggerPulse = 1.0f;
    }

    void processBlock(float* left, float* right, int numSamples) noexcept override
    {
        if (numSamples <= 0)
            return;

        const bool runAutonomousClock = transportRunning.load(std::memory_order_acquire) && !isSequencerClockSuppressed();
        if (!runAutonomousClock && previewEnv <= 0.001f)
            return;

        const float vol = volParam.load();
        const float bpm = bpmParam.load();
        const float swing = swingParam.load();

        // Swing dilata gli step pari e accorcia i dispari
        const bool isOddStep = (currentStep % 2 == 1);
        const double swingFactor = isOddStep ? (1.0 - swing * 0.33) : (1.0 + swing * 0.33);

        const double baseStepDuration = (60.0 / static_cast<double>(bpm)) * 0.25 * sampleRate;
        const double stepDuration = baseStepDuration * swingFactor;
        const double phaseInc = 1.0 / std::max(10.0, stepDuration);

        for (int i = 0; i < numSamples; ++i)
        {
            if (runAutonomousClock)
            {
                phase += phaseInc;
                if (phase >= 1.0)
                {
                    phase -= 1.0;
                    stepStochas();
                }

                if (phase > 0.55)
                {
                    gateLevel = 0.0f;
                    gateActiveAtomic.store(false, std::memory_order_release);
                }
            }

            triggerPulse *= 0.993f;

            // Sintesi melodica d'anteprima (sintetizzatore sottrattivo con filtro e decay regolabili)
            float synth = 0.0f;
            if (previewEnv > 0.001f)
            {
                const int playNote = useExternalMidiNote ? externalMidiNote : getCurrentNote();
                const float hz = 440.0f * std::pow(2.0f, (static_cast<float>(playNote) - 69.0f) / 12.0f);
                previewPhase += hz * (juce::MathConstants<float>::twoPi / static_cast<float>(sampleRate));
                if (previewPhase >= juce::MathConstants<float>::twoPi) previewPhase -= juce::MathConstants<float>::twoPi;

                // Onda dente di sega con filtro passa-basso dinamico
                const float saw = (previewPhase / juce::MathConstants<float>::pi) - 1.0f;
                const float fc = juce::jlimit(120.0f, 12000.0f, cutoffParam.load() * (0.35f + 0.85f * previewEnv));
                const float alpha = 1.0f - std::exp(-juce::MathConstants<float>::twoPi * fc / static_cast<float>(sampleRate));
                lpFilterState += alpha * (saw - lpFilterState);
                synth = lpFilterState * previewEnv * 0.50f;
                const float decRate = 0.9920f + decayParam.load() * 0.0072f;
                previewEnv *= decRate;
            }

            const float sampleVal = synth * vol;
            if (left)  left[i] += sampleVal;
            if (right) right[i] += sampleVal;
        }
    }

private:
    void stepStochas() noexcept
    {
        useExternalMidiNote = false;
        const int activeSteps = std::max(1, stepsParam.load());
        const float globalProb = probParam.load();
        currentStep = (currentStep + 1) % activeSteps;

        const float sProb = stepProbs[static_cast<size_t>(currentStep)] * globalProb;
        const float roll = static_cast<float>(rand()) / static_cast<float>(RAND_MAX);

        if (roll <= sProb)
        {
            triggerPulse = 1.0f;
            gateLevel = 1.0f;
            previewEnv = 1.0f;
            atomicMidiNote.store(getCurrentNote(), std::memory_order_release);
            gateActiveAtomic.store(true, std::memory_order_release);
            noteTriggered.store(true, std::memory_order_release);
        }
        else
        {
            gateLevel = 0.0f;
            gateActiveAtomic.store(false, std::memory_order_release);
        }
    }

    double sampleRate = 48000.0;
    double phase = 0.0;
    int currentStep = 0;

    std::vector<int> stepNotes;
    std::vector<float> stepProbs;

    float triggerPulse = 0.0f;
    float gateLevel = 0.0f;
    float previewEnv = 0.0f;
    float previewPhase = 0.0f;
    float lpFilterState = 0.0f;
    int externalMidiNote = 60;
    bool useExternalMidiNote = false;

    std::atomic<float> volParam { 1.0f };
    std::atomic<float> bpmParam { 120.0f };
    std::atomic<int>   stepsParam { 16 };
    std::atomic<float> probParam { 0.85f };
    std::atomic<float> swingParam { 0.15f };
    std::atomic<float> cutoffParam { 2400.0f };
    std::atomic<float> decayParam { 0.50f };
    std::atomic<int> atomicMidiNote { 60 };
    std::atomic<bool> gateActiveAtomic { false };
    std::atomic<bool> noteTriggered { false };
    std::atomic<bool> transportRunning { true };
};

} // namespace mimo::dsp
