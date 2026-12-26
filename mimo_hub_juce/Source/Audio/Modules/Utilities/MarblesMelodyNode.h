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
 * MarblesMelodyNode - Mutable Instruments MARBLES Melodic Companion
 * Generatore melodico stocastico con registro a scorrimento "Déjà Vu" per catturare riff,
 * quantizzatore modale e uscite sincrone Trigger, Pitch CV e Gate.
 */
class MarblesMelodyNode : public mimo::audio::NodeAudioProcessor
{
public:
    MarblesMelodyNode()
    {
        shiftRegister.resize(64, 0.5f);
        for (size_t i = 0; i < shiftRegister.size(); ++i)
            shiftRegister[i] = static_cast<float>(rand()) / static_cast<float>(RAND_MAX);
    }

    ~MarblesMelodyNode() override = default;

    void reset(double newSampleRate) noexcept override
    {
        sampleRate = (newSampleRate > 1000.0) ? newSampleRate : 48000.0;
        phase = 0.0;
        stepIndex = 0;
        currentPitchCV = 0.5f;
        currentMidiNote = 60;
        atomicMidiNote.store(60);
        noteTriggered.store(false);
        gateActiveAtomic.store(false);
        triggerPulse = 0.0f;
        gateLevel = 0.0f;
        previewEnv = 0.0f;
        previewPhase = 0.0f;
        setOutputGain(1.0f);
    }

    void trigger(int /*voiceIndex*/, float /*velocity*/) noexcept override
    {
        phase = 0.0;
        if (isTriggerResetMode())
            stepIndex = -1;
        stepMarbles();
    }

    void setChord(int newRootNote, int typeIdx) override
    {
        mimo::audio::NodeAudioProcessor::setChord(newRootNote, typeIdx);
        const int t = juce::jlimit(0, 7, typeIdx);
        if (t == 1 || t == 3 || t == 5)
            scaleParam.store(2); // Minore Naturale
        else if (t == 4)
            scaleParam.store(4); // Dorica
        else
            scaleParam.store(1); // Maggiore
    }

    void setBpm(float newBpm) override { bpmParam.store(juce::jlimit(30.0f, 300.0f, newBpm)); }
    float getBpm() const noexcept override { return bpmParam.load(); }
    void setSteps(int newSteps) override { lengthParam.store(juce::jlimit(1, 64, newSteps)); }
    int getSteps() const noexcept override { return lengthParam.load(); }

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
        stepIndex = 0;
        gateLevel = 0.0f;
        gateActiveAtomic.store(false, std::memory_order_release);
        noteTriggered.store(false, std::memory_order_release);
    }
    void syncToTransportBeat(double beatPos, float newBpm) noexcept override
    {
        bpmParam.store(juce::jlimit(30.0f, 300.0f, newBpm));
        const int len = std::max(1, lengthParam.load());
        const double stepFloat = std::max(0.0, beatPos) * 4.0;
        const long long stIdx = static_cast<long long>(std::floor(stepFloat + 1e-9));
        stepIndex = static_cast<int>(stIdx % len);
        phase = stepFloat - std::floor(stepFloat);
        noteTriggered.store(false, std::memory_order_release);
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
        else if (paramKey == "dejavu")
        {
            dejaVuParam.store(normalizedValue > 1.0f ? juce::jlimit(0.0f, 100.0f, normalizedValue) * 0.01f
                                                     : juce::jlimit(0.0f, 1.0f, normalizedValue));
        }
        else if (paramKey == "length" || paramKey == "steps")
        {
            lengthParam.store(static_cast<int>(std::round(normalizedValue > 1.0f ? juce::jlimit(1.0f, 64.0f, normalizedValue)
                                                                                 : 1.0f + normalizedValue * 63.0f)));
        }
        else if (paramKey == "spread" || paramKey == "octaves")
        {
            spreadParam.store(normalizedValue > 1.0f ? juce::jlimit(1.0f, 4.0f, normalizedValue)
                                                     : 1.0f + normalizedValue * 3.0f);
        }
        else if (paramKey == "scale")
        {
            const float scaled = (normalizedValue > 1.0f) ? juce::jlimit(0.0f, 4.0f, normalizedValue)
                                                          : juce::jlimit(0.0f, 1.0f, normalizedValue) * 4.0f;
            scaleParam.store(static_cast<int>(std::round(scaled)));
        }
        else if (paramKey == "timbre")
        {
            timbreParam.store(normalizedValue > 1.0f ? juce::jlimit(0.0f, 100.0f, normalizedValue) * 0.01f
                                                     : juce::jlimit(0.0f, 1.0f, normalizedValue));
        }
        else if (paramKey == "decay")
        {
            decayParam.store(normalizedValue > 1.0f ? juce::jlimit(10.0f, 100.0f, normalizedValue) * 0.01f
                                                    : juce::jlimit(0.1f, 1.0f, 0.1f + normalizedValue * 0.9f));
        }
    }

    float getParam(const juce::String& key) const
    {
        if (key == "vol")     return volParam.load();
        if (key == "bpm")     return bpmParam.load();
        if (key == "dejavu")  return dejaVuParam.load() * 100.0f;
        if (key == "length")  return static_cast<float>(lengthParam.load());
        if (key == "spread")  return spreadParam.load();
        if (key == "scale")   return static_cast<float>(scaleParam.load());
        return 0.0f;
    }

    float getPitchCV() const noexcept { return currentPitchCV; }
    int getMidiNote() const noexcept { return currentMidiNote; }
    int getCurrentMidiNote() const noexcept { return atomicMidiNote.load(std::memory_order_acquire); }
    bool pullNoteTrigger() noexcept { return noteTriggered.exchange(false); }
    bool isGateActive() const noexcept { return gateActiveAtomic.load(std::memory_order_acquire); }
    bool isTriggerActive() const noexcept { return triggerPulse > 0.05f; }
    float getGate() const noexcept { return gateLevel; }
    int getCurrentStep() const noexcept { return stepIndex; }

    float getModulationValue(const juce::String& pinId = "mod:out") const noexcept override
    {
        if (pinId.containsIgnoreCase("gate"))
            return gateLevel;
        if (pinId.containsIgnoreCase("trigger"))
            return triggerPulse;
        return currentPitchCV;
    }

    void triggerMidiNote(int midiNote, float velocity) noexcept override
    {
        currentMidiNote = juce::jlimit(0, 127, midiNote);
        atomicMidiNote.store(currentMidiNote, std::memory_order_release);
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

        // 8th o 16th note division (default 16th = 4 step al quarto)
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
                    stepMarbles();
                }

                // Durata gate: 60% della durata dello step
                if (phase > 0.60)
                {
                    gateLevel = 0.0f;
                    gateActiveAtomic.store(false, std::memory_order_release);
                }
            }

            triggerPulse *= 0.993f;

            // Sintesi melodica d'anteprima (Campanellino FM / Karplus)
            float synth = 0.0f;
            if (previewEnv > 0.001f)
            {
                const float hz = 440.0f * std::pow(2.0f, (static_cast<float>(currentMidiNote) - 69.0f) / 12.0f);
                previewPhase += hz * (juce::MathConstants<float>::twoPi / static_cast<float>(sampleRate));
                if (previewPhase >= juce::MathConstants<float>::twoPi) previewPhase -= juce::MathConstants<float>::twoPi;

                // Modulatore FM regolabile da Timbro (0 = sinusoide pura, 1 = campana FM ricca)
                const float fmIndex = timbreParam.load() * 4.5f;
                const float fmMod = std::sin(previewPhase * 2.0f) * fmIndex * previewEnv;
                synth = std::sin(previewPhase + fmMod) * previewEnv * 0.48f;
                const float decRate = 0.9920f + decayParam.load() * 0.0072f;
                previewEnv *= decRate;
            }

            const float sampleVal = synth * vol;
            if (left)  left[i] += sampleVal;
            if (right) right[i] += sampleVal;
        }
    }

private:
    void stepMarbles() noexcept
    {
        const float dejaVu = dejaVuParam.load();
        const int loopLen = std::max(1, lengthParam.load());
        const float octSpread = spreadParam.load();
        const int scaleType = scaleParam.load();

        stepIndex = (stepIndex + 1) % loopLen;

        // Logica Déjà Vu di Marbles:
        const float r = static_cast<float>(rand()) / static_cast<float>(RAND_MAX);
        float val = shiftRegister[static_cast<size_t>(stepIndex)];
        if (r > dejaVu)
        {
            val = static_cast<float>(rand()) / static_cast<float>(RAND_MAX);
            shiftRegister[static_cast<size_t>(stepIndex)] = val;
        }

        const int baseNote = 48;
        const int noteRange = static_cast<int>(octSpread * 12.0f);
        const int rawNote = baseNote + static_cast<int>(val * static_cast<float>(noteRange));

        currentMidiNote = quantizeNote(rawNote, scaleType);
        currentPitchCV = static_cast<float>(currentMidiNote - 48) / 48.0f;
        triggerPulse = 1.0f;
        gateLevel = 1.0f;
        previewEnv = 1.0f;
        atomicMidiNote.store(currentMidiNote, std::memory_order_release);
        gateActiveAtomic.store(true, std::memory_order_release);
        noteTriggered.store(true, std::memory_order_release);
    }

    int quantizeNote(int midi, int scaleType)
    {
        static const bool scales[5][12] = {
            { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 }, // Cromatico
            { 1, 0, 1, 0, 1, 1, 0, 1, 0, 1, 0, 1 }, // Maggiore
            { 1, 0, 1, 1, 0, 1, 0, 1, 1, 0, 1, 0 }, // Minore Naturale
            { 1, 0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 0 }, // Pentatonica Maggiore
            { 1, 0, 1, 1, 0, 1, 0, 1, 0, 1, 1, 0 }  // Dorica
        };

        const auto& mask = scales[juce::jlimit(0, 4, scaleType)];
        const int root = chordRoot.load(std::memory_order_acquire) % 12;
        int nearest = midi;
        int minD = 999;
        for (int off = -5; off <= 5; ++off)
        {
            int tNote = midi + off;
            int pc = ((tNote - root) % 12 + 12) % 12;
            if (mask[pc])
            {
                int d = std::abs(off);
                if (d < minD)
                {
                    minD = d;
                    nearest = tNote;
                }
            }
        }
        return nearest;
    }

    double sampleRate = 48000.0;
    double phase = 0.0;
    int stepIndex = 0;
    std::vector<float> shiftRegister;

    float currentPitchCV = 0.5f;
    int currentMidiNote = 60;
    float triggerPulse = 0.0f;
    float gateLevel = 0.0f;

    float previewEnv = 0.0f;
    float previewPhase = 0.0f;

    std::atomic<float> volParam { 1.0f };
    std::atomic<float> bpmParam { 120.0f };
    std::atomic<float> dejaVuParam { 0.85f }; // 85% loop lock di default
    std::atomic<int>   lengthParam { 8 };     // 8 step di default
    std::atomic<float> spreadParam { 2.0f };  // 2 ottave di default
    std::atomic<int>   scaleParam { 3 };      // Pentatonica di default
    std::atomic<float> timbreParam { 0.45f };
    std::atomic<float> decayParam { 0.50f };
    std::atomic<int> atomicMidiNote { 60 };
    std::atomic<bool> gateActiveAtomic { false };
    std::atomic<bool> noteTriggered { false };
    std::atomic<bool> transportRunning { true };
};

} // namespace mimo::dsp
