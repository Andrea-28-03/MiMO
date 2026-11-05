#pragma once

#include "../../DSPUtils.h"
#include "../../NodeAudioProcessor.h"
#include <atomic>
#include <cmath>
#include <array>

namespace mimo::dsp
{

// ============================================================================
// Sequencer Circolare Poliritmico (util-circle-sequencer) - Fase 12.3.1
// 4 anelli concentrici con scansione radiale continua e 4 trigger out indipendenti.
// Zero allocazioni nel thread audio.
// ============================================================================
class CircleSequencerNode : public mimo::audio::NodeAudioProcessor
{
public:
    CircleSequencerNode()
    {
        // Default: Poliritmia 4, 3, 5, 7
        ringSteps[0].store(4);
        ringSteps[1].store(3);
        ringSteps[2].store(5);
        ringSteps[3].store(7);

        for (int r = 0; r < 4; ++r)
        {
            ringTriggers[r].store(false);
            for (int s = 0; s < 16; ++s)
                stepActive[r][s].store(s == 0); // Primo step attivo per default
        }
        // Attiva qualche step ritmico per default
        stepActive[0][2].store(true);
        stepActive[1][1].store(true);
        stepActive[2][2].store(true);
        stepActive[3][4].store(true);
    }

    void reset(double sampleRate) noexcept override
    {
        sr = std::max(8000.0, sampleRate);
        phase = 0.0;
        for (int r = 0; r < 4; ++r)
        {
            lastStepIdx[r] = -1;
            ringTriggers[r].store(false);
        }
    }

    void trigger(int ringIdx, float /*vel*/) noexcept override
    {
        if (ringIdx >= 0 && ringIdx < 4)
            ringTriggers[ringIdx].store(true);
    }

    bool pullRingTrigger(int ringIdx) noexcept
    {
        if (ringIdx >= 0 && ringIdx < 4)
            return ringTriggers[ringIdx].exchange(false);
        return false;
    }

    float getScanAngle() const noexcept { return static_cast<float>(scanAngleNorm.load()); }

    int getRingSteps(int r) const noexcept { return (r >= 0 && r < 4) ? ringSteps[r].load() : 4; }
    void setRingSteps(int r, int count) noexcept { if (r >= 0 && r < 4) ringSteps[r].store(juce::jlimit(1, 16, count)); }

    bool isStepActive(int r, int s) const noexcept
    {
        if (r >= 0 && r < 4 && s >= 0 && s < 16)
            return stepActive[r][s].load();
        return false;
    }

    void toggleStep(int r, int s) noexcept
    {
        if (r >= 0 && r < 4 && s >= 0 && s < 16)
            stepActive[r][s].store(!stepActive[r][s].load());
    }

    void setParameter(const juce::String& paramKey, float normalizedValue) override
    {
        const float v = juce::jlimit(0.0f, 1.0f, normalizedValue);
        if (paramKey == "bpm" || paramKey == "rate")
            bpm.store(40.0f + v * 200.0f);
        else if (paramKey.startsWith("ring"))
        {
            const int r = paramKey.substring(4, 5).getIntValue() - 1;
            if (r >= 0 && r < 4)
                ringSteps[r].store(1 + juce::roundToInt(v * 15.0f));
        }
    }

    void processBlock(float* /*left*/, float* /*right*/, int numSamples) noexcept override
    {
        if (!running.load() || numSamples <= 0)
            return;

        const double curBpm = static_cast<double>(juce::jlimit(30.0f, 300.0f, bpm.load()));
        // Un giro completo ogni 4 quarti (1 battuta 4/4)
        const double cycleSamples = sr * (60.0 / curBpm) * 4.0;
        const double phaseInc = static_cast<double>(numSamples) / cycleSamples;

        phase += phaseInc;
        if (phase >= 1.0)
            phase -= std::floor(phase);

        scanAngleNorm.store(static_cast<float>(phase));

        for (int r = 0; r < 4; ++r)
        {
            const int total = ringSteps[r].load();
            if (total <= 0) continue;
            const int currentStep = static_cast<int>(phase * static_cast<double>(total)) % total;
            if (currentStep != lastStepIdx[r])
            {
                lastStepIdx[r] = currentStep;
                if (stepActive[r][currentStep].load())
                    ringTriggers[r].store(true);
            }
        }
    }

private:
    double sr = 48000.0;
    double phase = 0.0;
    std::atomic<float> bpm { 120.0f };
    std::atomic<float> scanAngleNorm { 0.0f };
    std::atomic<bool> running { true };
    std::array<std::atomic<int>, 4> ringSteps;
    std::array<std::array<std::atomic<bool>, 16>, 4> stepActive;
    std::array<std::atomic<bool>, 4> ringTriggers;
    int lastStepIdx[4] = { -1, -1, -1, -1 };
};

// ============================================================================
// Drum Sequencer a Griglia (util-drum-grid-sequencer) - Fase 12.3.2
// 16 step x 4 tracce (Kick, Snare, Clap, Hat) con testina sincrona al clock.
// ============================================================================
class DrumGridSequencerNode : public mimo::audio::NodeAudioProcessor
{
public:
    DrumGridSequencerNode()
    {
        for (int t = 0; t < 4; ++t)
        {
            trackTriggers[t].store(false);
            for (int s = 0; s < 16; ++s)
                grid[t][s].store(false);
        }
        // Pattern standard di fabbrica (Kick 1,5,9,13; Snare 5,13; Hat ottavi; Clap 13)
        grid[0][0].store(true); grid[0][4].store(true); grid[0][8].store(true); grid[0][12].store(true);
        grid[1][4].store(true); grid[1][12].store(true);
        grid[2][12].store(true);
        for (int s = 0; s < 16; s += 2) grid[3][s].store(true);
    }

    void reset(double sampleRate) noexcept override
    {
        sr = std::max(8000.0, sampleRate);
        samplesElapsed = 0.0;
        currentStep.store(0);
        for (int t = 0; t < 4; ++t)
            trackTriggers[t].store(false);
    }

    void trigger(int trackIdx, float /*vel*/) noexcept override
    {
        if (trackIdx >= 0 && trackIdx < 4)
            trackTriggers[trackIdx].store(true);
    }

    bool pullTrackTrigger(int trackIdx) noexcept
    {
        if (trackIdx >= 0 && trackIdx < 4)
            return trackTriggers[trackIdx].exchange(false);
        return false;
    }

    int getCurrentStep() const noexcept { return currentStep.load(); }

    bool isStepActive(int track, int step) const noexcept
    {
        if (track >= 0 && track < 4 && step >= 0 && step < 16)
            return grid[track][step].load();
        return false;
    }

    void toggleStep(int track, int step) noexcept
    {
        if (track >= 0 && track < 4 && step >= 0 && step < 16)
            grid[track][step].store(!grid[track][step].load());
    }

    void setParameter(const juce::String& paramKey, float normalizedValue) override
    {
        const float v = juce::jlimit(0.0f, 1.0f, normalizedValue);
        if (paramKey == "bpm" || paramKey == "rate")
            bpm.store(40.0f + v * 200.0f);
        else if (paramKey == "swing")
            swing.store(v * 0.40f);
    }

    void processBlock(float* /*left*/, float* /*right*/, int numSamples) noexcept override
    {
        if (!running.load() || numSamples <= 0)
            return;

        const double curBpm = static_cast<double>(juce::jlimit(30.0f, 300.0f, bpm.load()));
        // 1/16 note step interval
        const double stepSamples = sr * (60.0 / curBpm) * 0.25;

        samplesElapsed += static_cast<double>(numSamples);
        if (samplesElapsed >= stepSamples)
        {
            samplesElapsed -= stepSamples;
            const int next = (currentStep.load() + 1) % 16;
            currentStep.store(next);
            for (int t = 0; t < 4; ++t)
                if (grid[t][next].load())
                    trackTriggers[t].store(true);
        }
    }

private:
    double sr = 48000.0;
    double samplesElapsed = 0.0;
    std::atomic<float> bpm { 120.0f };
    std::atomic<float> swing { 0.0f };
    std::atomic<int> currentStep { 0 };
    std::atomic<bool> running { true };
    std::array<std::array<std::atomic<bool>, 16>, 4> grid;
    std::array<std::atomic<bool>, 4> trackTriggers;
};

// ============================================================================
// Note Canvas / Piano Roll Libero (util-piano-roll) - Fase 12.3.3
// Griglia melodica interattiva a 16 step con uscite Pitch CV e Gate/Trigger.
// ============================================================================
class PianoRollNode : public mimo::audio::NodeAudioProcessor
{
public:
    PianoRollNode()
    {
        for (int n = 0; n < 12; ++n)
            for (int s = 0; s < 16; ++s)
                notes[n][s].store(false);

        // Pattern melodico pentatonico di default
        notes[0][0].store(true);  // C
        notes[4][2].store(true);  // E
        notes[7][4].store(true);  // G
        notes[9][6].store(true);  // A
        notes[7][8].store(true);  // G
        notes[4][10].store(true); // E
        notes[2][12].store(true); // D
        notes[0][14].store(true); // C
    }

    void reset(double sampleRate) noexcept override
    {
        sr = std::max(8000.0, sampleRate);
        samplesElapsed = 0.0;
        currentStep.store(0);
        triggerFired.store(false);
    }

    void trigger(int /*subVoice*/, float /*velocity*/) noexcept override
    {
        triggerFired.store(true);
    }

    bool pullTrigger() noexcept { return triggerFired.exchange(false); }
    int getCurrentStep() const noexcept { return currentStep.load(); }
    float getCurrentPitchCv() const noexcept { return currentPitchCv.load(); }
    bool isGateActive() const noexcept { return gateActive.load(); }

    bool isNoteActive(int noteIdx, int step) const noexcept
    {
        if (noteIdx >= 0 && noteIdx < 12 && step >= 0 && step < 16)
            return notes[noteIdx][step].load();
        return false;
    }

    void toggleNote(int noteIdx, int step) noexcept
    {
        if (noteIdx >= 0 && noteIdx < 12 && step >= 0 && step < 16)
            notes[noteIdx][step].store(!notes[noteIdx][step].load());
    }

    void setParameter(const juce::String& paramKey, float normalizedValue) override
    {
        const float v = juce::jlimit(0.0f, 1.0f, normalizedValue);
        if (paramKey == "bpm" || paramKey == "rate")
            bpm.store(40.0f + v * 200.0f);
        else if (paramKey == "octave")
            octaveOffset.store(juce::roundToInt(v * 3.0f));
    }

    float getModulationValue(const juce::String& /*pinId*/) const noexcept override
    {
        return currentPitchCv.load();
    }

    void processBlock(float* /*left*/, float* /*right*/, int numSamples) noexcept override
    {
        if (!running.load() || numSamples <= 0)
            return;

        const double curBpm = static_cast<double>(juce::jlimit(30.0f, 300.0f, bpm.load()));
        const double stepSamples = sr * (60.0 / curBpm) * 0.25;

        samplesElapsed += static_cast<double>(numSamples);
        if (samplesElapsed >= stepSamples)
        {
            samplesElapsed -= stepSamples;
            const int next = (currentStep.load() + 1) % 16;
            currentStep.store(next);

            bool found = false;
            for (int n = 0; n < 12; ++n)
            {
                if (notes[n][next].load())
                {
                    const float cv = (static_cast<float>(n) + static_cast<float>(octaveOffset.load() * 12)) / 48.0f;
                    currentPitchCv.store(juce::jlimit(0.0f, 1.0f, cv));
                    triggerFired.store(true);
                    gateActive.store(true);
                    found = true;
                    break;
                }
            }
            if (!found)
                gateActive.store(false);
        }
    }

private:
    double sr = 48000.0;
    double samplesElapsed = 0.0;
    std::atomic<float> bpm { 120.0f };
    std::atomic<int> octaveOffset { 1 };
    std::atomic<int> currentStep { 0 };
    std::atomic<float> currentPitchCv { 0.25f };
    std::atomic<bool> gateActive { false };
    std::atomic<bool> triggerFired { false };
    std::atomic<bool> running { true };
    std::array<std::array<std::atomic<bool>, 16>, 12> notes;
};

} // namespace mimo::dsp
