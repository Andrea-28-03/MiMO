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
// Supporta aggiunta/rimozione dinamica di punti fino a 32 step per anello.
// Zero allocazioni nel thread audio.
// ============================================================================
class CircleSequencerNode : public mimo::audio::NodeAudioProcessor
{
public:
    static constexpr int kMaxRingSteps = 32;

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
            for (int s = 0; s < kMaxRingSteps; ++s)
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

    void trigger(int subVoice, float /*vel*/) noexcept override
    {
        if (subVoice == 99 || isTriggerResetMode())
        {
            phase = 0.0;
            scanAngleNorm.store(0.0f);
            for (int r = 0; r < 4; ++r)
            {
                lastStepIdx[r] = 0;
                if (stepActive[r][0].load())
                    ringTriggers[r].store(true);
            }
            return;
        }
        const int mainSteps = std::max(1, ringSteps[0].load());
        phase += 1.0 / static_cast<double>(mainSteps);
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
                if (stepActive[r][static_cast<size_t>(currentStep)].load())
                    ringTriggers[r].store(true);
            }
        }
    }

    bool pullRingTrigger(int ringIdx) noexcept
    {
        if (ringIdx >= 0 && ringIdx < 4)
            return ringTriggers[ringIdx].exchange(false);
        return false;
    }

    float getScanAngle() const noexcept { return static_cast<float>(scanAngleNorm.load()); }

    int getRingSteps(int r) const noexcept { return (r >= 0 && r < 4) ? ringSteps[r].load() : 4; }
    void setRingSteps(int r, int count) noexcept { if (r >= 0 && r < 4) ringSteps[r].store(juce::jlimit(1, kMaxRingSteps, count)); }

    void setSteps(int newSteps) override
    {
        const int s = juce::jlimit(1, kMaxRingSteps, newSteps);
        for (int r = 0; r < 4; ++r)
            ringSteps[r].store(s);
    }
    int getSteps() const noexcept override { return ringSteps[0].load(); }

    void addStep(int r, int preferredStepIdx = -1) noexcept
    {
        if (r < 0 || r >= 4) return;
        const int cur = ringSteps[r].load();
        if (cur < kMaxRingSteps)
        {
            const int next = cur + 1;
            ringSteps[r].store(next);
            const int target = (preferredStepIdx >= 0 && preferredStepIdx < next) ? preferredStepIdx : (next - 1);
            stepActive[r][static_cast<size_t>(target)].store(true);
        }
    }

    void removeStep(int r) noexcept
    {
        if (r < 0 || r >= 4) return;
        const int cur = ringSteps[r].load();
        if (cur > 1)
        {
            ringSteps[r].store(cur - 1);
        }
    }

    bool isStepActive(int r, int s) const noexcept
    {
        if (r >= 0 && r < 4 && s >= 0 && s < kMaxRingSteps)
            return stepActive[r][static_cast<size_t>(s)].load();
        return false;
    }

    void setStepActive(int r, int s, bool active) noexcept
    {
        if (r >= 0 && r < 4 && s >= 0 && s < kMaxRingSteps)
            stepActive[r][static_cast<size_t>(s)].store(active);
    }

    void toggleStep(int r, int s) noexcept
    {
        if (r >= 0 && r < 4 && s >= 0 && s < kMaxRingSteps)
            stepActive[r][static_cast<size_t>(s)].store(!stepActive[r][static_cast<size_t>(s)].load());
    }

    void clearRing(int r) noexcept
    {
        if (r >= 0 && r < 4)
        {
            for (int s = 0; s < kMaxRingSteps; ++s)
                stepActive[r][static_cast<size_t>(s)].store(false);
        }
    }

    void fillRing(int r) noexcept
    {
        if (r >= 0 && r < 4)
        {
            const int n = ringSteps[r].load();
            for (int s = 0; s < n; ++s)
                stepActive[r][static_cast<size_t>(s)].store(true);
        }
    }

    void setBpm(float newBpm) override { bpm.store(juce::jlimit(30.0f, 300.0f, newBpm)); }
    float getBpm() const noexcept override { return bpm.load(); }

    void setParameter(const juce::String& paramKey, float normalizedValue) override
    {
        const float v = juce::jlimit(0.0f, 1.0f, normalizedValue);
        if (paramKey == "bpm" || paramKey == "rate")
            bpm.store(40.0f + v * 200.0f);
        else if (paramKey.startsWith("ring"))
        {
            const int r = paramKey.substring(4, 5).getIntValue() - 1;
            if (r >= 0 && r < 4)
                ringSteps[r].store(1 + juce::roundToInt(v * static_cast<float>(kMaxRingSteps - 1)));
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
                if (stepActive[r][static_cast<size_t>(currentStep)].load())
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
    std::array<std::array<std::atomic<bool>, kMaxRingSteps>, 4> stepActive;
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
            for (int s = 0; s < 64; ++s)
                grid[t][s].store(false);
        }
        // Pattern standard di fabbrica ripetuto fino a 64 step
        for (int base = 0; base < 64; base += 16)
        {
            grid[0][base + 0].store(true); grid[0][base + 4].store(true); grid[0][base + 8].store(true); grid[0][base + 12].store(true);
            grid[1][base + 4].store(true); grid[1][base + 12].store(true);
            grid[2][base + 12].store(true);
            for (int s = 0; s < 16; s += 2) grid[3][base + s].store(true);
        }
    }

    void reset(double sampleRate) noexcept override
    {
        sr = std::max(8000.0, sampleRate);
        samplesElapsed = 0.0;
        currentStep.store(0);
        for (int t = 0; t < 4; ++t)
            trackTriggers[t].store(false);
    }

    void trigger(int subVoice, float /*vel*/) noexcept override
    {
        samplesElapsed = 0.0;
        advanceGridStep((subVoice == 99 || isTriggerResetMode()) ? 0 : -1);
    }

    void advanceGridStep(int forcedStep = -1) noexcept
    {
        const int sc = std::max(1, stepCount.load());
        const int next = (forcedStep >= 0) ? (forcedStep % sc) : ((currentStep.load() + 1) % sc);
        currentStep.store(next);
        for (int t = 0; t < 4; ++t)
            if (grid[t][next].load())
                trackTriggers[t].store(true);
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
        if (track >= 0 && track < 4 && step >= 0 && step < 64)
            return grid[track][step].load();
        return false;
    }

    void toggleStep(int track, int step) noexcept
    {
        if (track >= 0 && track < 4 && step >= 0 && step < 64)
            grid[track][step].store(!grid[track][step].load());
    }

    void setBpm(float newBpm) override { bpm.store(juce::jlimit(30.0f, 300.0f, newBpm)); }
    float getBpm() const noexcept override { return bpm.load(); }

    void setSteps(int newSteps) override { stepCount.store(juce::jlimit(1, 64, newSteps)); }
    int getSteps() const noexcept override { return stepCount.load(); }

    void setParameter(const juce::String& paramKey, float normalizedValue) override
    {
        const float v = juce::jlimit(0.0f, 1.0f, normalizedValue);
        if (paramKey == "bpm" || paramKey == "rate")
            bpm.store(40.0f + v * 200.0f);
        else if (paramKey == "steps")
            stepCount.store(1 + juce::roundToInt(v * 15.0f));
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
            advanceGridStep(-1);
        }
    }

private:
    double sr = 48000.0;
    double samplesElapsed = 0.0;
    std::atomic<float> bpm { 120.0f };
    std::atomic<float> swing { 0.0f };
    std::atomic<int> currentStep { 0 };
    std::atomic<int> stepCount { 16 };
    std::atomic<bool> running { true };
    std::array<std::array<std::atomic<bool>, 64>, 4> grid;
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
            for (int s = 0; s < 64; ++s)
                notes[n][s].store(false);

        // Pattern melodico pentatonico di default
        for (int base = 0; base < 64; base += 16)
        {
            notes[0][base + 0].store(true);  // C
            notes[4][base + 2].store(true);  // E
            notes[7][base + 4].store(true);  // G
            notes[9][base + 6].store(true);  // A
            notes[7][base + 8].store(true);  // G
            notes[4][base + 10].store(true); // E
            notes[2][base + 12].store(true); // D
            notes[0][base + 14].store(true); // C
        }
    }

    void reset(double sampleRate) noexcept override
    {
        sr = std::max(8000.0, sampleRate);
        samplesElapsed = 0.0;
        currentStep.store(0);
        currentMidiNote.store(60);
        triggerFired.store(false);
    }

    void trigger(int subVoice, float /*velocity*/) noexcept override
    {
        samplesElapsed = 0.0;
        advanceRollStep((subVoice == 99 || isTriggerResetMode()) ? 0 : -1);
    }

    void advanceRollStep(int forcedStep = -1) noexcept
    {
        const int sc = std::max(1, stepCount.load());
        const int next = (forcedStep >= 0) ? (forcedStep % sc) : ((currentStep.load() + 1) % sc);
        currentStep.store(next);

        bool found = false;
        for (int n = 0; n < 12; ++n)
        {
            if (notes[n][next].load())
            {
                const int rootShift = chordRoot.load(std::memory_order_acquire) % 12;
                const float cv = (static_cast<float>(n + rootShift) + static_cast<float>(octaveOffset.load() * 12)) / 48.0f;
                currentPitchCv.store(juce::jlimit(0.0f, 1.0f, cv));
                const int midiN = juce::jlimit(0, 127, 36 + octaveOffset.load() * 12 + n + rootShift);
                currentMidiNote.store(midiN, std::memory_order_release);
                triggerFired.store(true);
                gateActive.store(true);
                found = true;
                break;
            }
        }
        if (!found)
            gateActive.store(false);
    }

    int getCurrentMidiNote() const noexcept { return currentMidiNote.load(std::memory_order_acquire); }
    bool pullTrigger() noexcept { return triggerFired.exchange(false); }
    int getCurrentStep() const noexcept { return currentStep.load(); }
    float getCurrentPitchCv() const noexcept { return currentPitchCv.load(); }
    bool isGateActive() const noexcept { return gateActive.load(); }

    bool isNoteActive(int noteIdx, int step) const noexcept
    {
        if (noteIdx >= 0 && noteIdx < 12 && step >= 0 && step < 64)
            return notes[noteIdx][step].load();
        return false;
    }

    void toggleNote(int noteIdx, int step) noexcept
    {
        if (noteIdx >= 0 && noteIdx < 12 && step >= 0 && step < 64)
            notes[noteIdx][step].store(!notes[noteIdx][step].load());
    }

    void setBpm(float newBpm) override { bpm.store(juce::jlimit(30.0f, 300.0f, newBpm)); }
    float getBpm() const noexcept override { return bpm.load(); }

    void setSteps(int newSteps) override { stepCount.store(juce::jlimit(1, 64, newSteps)); }
    int getSteps() const noexcept override { return stepCount.load(); }

    void setParameter(const juce::String& paramKey, float normalizedValue) override
    {
        const float v = juce::jlimit(0.0f, 1.0f, normalizedValue);
        if (paramKey == "bpm" || paramKey == "rate")
            bpm.store(40.0f + v * 200.0f);
        else if (paramKey == "steps")
            stepCount.store(1 + juce::roundToInt(v * 15.0f));
        else if (paramKey == "octave")
            octaveOffset.store(juce::roundToInt(v * 3.0f));
    }

    float getModulationValue(const juce::String& pinId) const noexcept override
    {
        if (pinId == "mod:gate" || pinId == "gate")
            return gateActive.load() ? 1.0f : 0.0f;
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
            advanceRollStep(-1);
        }
        else if (samplesElapsed >= stepSamples * 0.65)
        {
            gateActive.store(false);
        }
    }

private:
    double sr = 48000.0;
    double samplesElapsed = 0.0;
    std::atomic<float> bpm { 120.0f };
    std::atomic<int> octaveOffset { 1 };
    std::atomic<int> currentStep { 0 };
    std::atomic<int> stepCount { 16 };
    std::atomic<float> currentPitchCv { 0.25f };
    std::atomic<int> currentMidiNote { 60 };
    std::atomic<bool> gateActive { false };
    std::atomic<bool> triggerFired { false };
    std::atomic<bool> running { true };
    std::array<std::array<std::atomic<bool>, 64>, 12> notes;
};

// ============================================================================
// Sub-Master Canzone / Bus Stereo con Panning Equal-Power (node-submaster)
// ============================================================================
class SubMasterProcessor : public mimo::audio::NodeAudioProcessor
{
public:
    SubMasterProcessor() = default;

    void reset(double /*sampleRate*/) noexcept override {}

    void setParameter(const juce::String& paramKey, float normalizedValue) override
    {
        const float v = juce::jlimit(0.0f, 1.0f, normalizedValue);
        if (paramKey == "vol" || paramKey == "volume")
            volume.store(v * 1.35f);
        else if (paramKey == "pan")
            panNorm.store(v);
    }

    void processBlock(float* left, float* right, int numSamples) noexcept override
    {
        if (numSamples <= 0)
            return;

        const float vol = volume.load();
        const float pan = juce::jlimit(0.0f, 1.0f, panNorm.load());
        // Equal-power pan law (0.0 = Left, 0.5 = Center, 1.0 = Right)
        const float angle = pan * 1.57079632679f; // pi/2
        const float gainL = vol * std::cos(angle) * 1.41421356f;
        const float gainR = vol * std::sin(angle) * 1.41421356f;

        if (left != nullptr)
            juce::FloatVectorOperations::multiply(left, gainL, numSamples);
        if (right != nullptr)
            juce::FloatVectorOperations::multiply(right, gainR, numSamples);
    }

private:
    std::atomic<float> volume { 0.85f };
    std::atomic<float> panNorm { 0.5f };
};

} // namespace mimo::dsp
