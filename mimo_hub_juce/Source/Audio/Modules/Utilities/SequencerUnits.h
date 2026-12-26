#pragma once

#include "../../DSPUtils.h"
#include "../../NodeAudioProcessor.h"
#include "../Instruments/MelodicSynthVoice.h"
#include <atomic>
#include <cmath>
#include <array>

namespace mimo::dsp
{

// ============================================================================
// Suite Moduli Creativi & Controllo Musicale (Fase 7.3 & Fase 8.2–8.5)
//   - TrackPatternNode      ("track-node")
//   - StepSequencerNode     ("util-step-sequencer")
//   - ArpeggiatorNode       ("util-arpeggiator")
//   - ChordGeneratorNode    ("util-chord-generator")
//   - MasterClockNode       ("util-master-clock")
// Zero allocazioni nel callback real-time.
// ============================================================================

class StepSequencerNode : public mimo::audio::NodeAudioProcessor
{
public:
    StepSequencerNode()
    {
        // Melodia pentatonica / bassline predefinita su 8 step
        static constexpr float defaultPitches[16] = {
            0.25f, 0.42f, 0.58f, 0.50f, 0.75f, 0.58f, 0.42f, 0.68f,
            0.30f, 0.50f, 0.65f, 0.45f, 0.80f, 0.60f, 0.35f, 0.55f
        };
        for (int i = 0; i < 64; ++i)
        {
            stepPitch[i].store(defaultPitches[i % 16]);
            stepActive[i].store(true);
            stepProb[i].store(1.0f);
            stepVel[i].store(0.90f);
            stepSlide[i].store(false);
        }
    }

    void reset(double sampleRate) noexcept override
    {
        sr = std::max(8000.0, sampleRate);
        samplesElapsed = 0.0;
        currentStep.store(0);
        pingDir = 1;
        gateActive.store(false);
    }

    void trigger(int subVoice, float /*velocity*/) noexcept override
    {
        if (subVoice == 99 || isTriggerResetMode()) // Reset step
        {
            currentStep.store(0);
            pingDir = 1;
            samplesElapsed = 0.0;
            const bool active = stepActive[0].load();
            gateActive.store(active);
            if (active)
            {
                currentPitchCv.store(quantizeStepPitch(stepPitch[0].load()));
                stepTriggered.store(true);
            }
            return;
        }
        samplesElapsed = 0.0;
        advanceStep();
    }

    float quantizeStepPitch(float rawNorm) const noexcept
    {
        const float rootShiftNorm = static_cast<float>(chordRoot.load(std::memory_order_acquire) % 12) / 48.0f;
        if (!quantizeToChord.load())
            return juce::jlimit(0.0f, 1.0f, rawNorm + rootShiftNorm);

        static constexpr int scaleDegrees[8][5] = {
            { 0, 2, 4, 7, 9 },  // Maj pent
            { 0, 3, 5, 7, 10 }, // Min pent
            { 0, 4, 7, 10, 12 },// Dom7
            { 0, 4, 7, 11, 14 },// Maj7
            { 0, 3, 7, 10, 14 },// Min7
            { 0, 5, 7, 9, 12 }, // Sus4
            { 0, 3, 6, 9, 12 }, // Dim
            { 0, 4, 8, 10, 12 } // Aug
        };
        const int cType = juce::jlimit(0, 7, chordType.load(std::memory_order_acquire));
        const int cRoot = chordRoot.load(std::memory_order_acquire) % 12;
        const float semi = juce::jlimit(0.0f, 48.0f, rawNorm * 48.0f);
        const int oct = static_cast<int>(semi) / 12;
        const int pc = static_cast<int>(std::round(semi)) % 12;
        int bestPc = (cRoot + scaleDegrees[cType][0]) % 12;
        int bestDist = 99;
        for (int i = 0; i < 5; ++i)
        {
            const int deg = (cRoot + scaleDegrees[cType][i]) % 12;
            int d = std::abs(pc - deg);
            d = std::min(d, 12 - d);
            if (d < bestDist) { bestDist = d; bestPc = deg; }
        }
        const float qSemi = static_cast<float>(oct * 12 + bestPc);
        return juce::jlimit(0.0f, 1.0f, qSemi / 48.0f);
    }

    void advanceStep() noexcept
    {
        const int count = std::max(1, stepCount.load());
        const int dirMode = directionMode.load(); // 0=Fwd, 1=Rev, 2=PingPong, 3=Random
        int next = currentStep.load();
        if (dirMode == 1)
            next = (next - 1 + count) % count;
        else if (dirMode == 2)
        {
            if (count > 1)
            {
                next += pingDir;
                if (next >= count) { next = count - 2; pingDir = -1; }
                else if (next < 0) { next = 1; pingDir = 1; }
            }
        }
        else if (dirMode == 3)
        {
            rng = rng * 1664525u + 1013904223u;
            next = static_cast<int>((rng >> 16) % static_cast<uint32_t>(count));
        }
        else
            next = (next + 1) % count;

        currentStep.store(next);
        const bool active = stepActive[next].load();
        const float prob = stepProb[next].load();
        bool fire = active && (prob >= 0.99f);
        if (active && !fire && prob > 0.01f)
        {
            rng = rng * 1664525u + 1013904223u;
            fire = (static_cast<float>(rng & 0xFFFFu) / 65535.0f) <= prob;
        }
        gateActive.store(fire);
        if (fire)
        {
            currentPitchCv.store(quantizeStepPitch(stepPitch[next].load()));
            currentVelCv.store(stepVel[next].load());
            stepTriggered.store(true);
        }
    }

    int getCurrentMidiNote() const noexcept
    {
        const float cv = currentPitchCv.load();
        return juce::jlimit(0, 127, 36 + juce::roundToInt(cv * 48.0f));
    }

    bool isGateActive() const noexcept { return gateActive.load(); }

    bool pullStepTrigger() noexcept
    {
        return stepTriggered.exchange(false);
    }

    void setStepValue(int idx, float normPitch, bool active = true) noexcept
    {
        if (idx >= 0 && idx < 64)
        {
            stepPitch[idx].store(juce::jlimit(0.0f, 1.0f, normPitch));
            stepActive[idx].store(active);
        }
    }

    float getStepValue(int idx) const noexcept
    {
        return (idx >= 0 && idx < 64) ? stepPitch[idx].load() : 0.5f;
    }

    bool isStepActive(int idx) const noexcept
    {
        return (idx >= 0 && idx < 64) ? stepActive[idx].load() : true;
    }

    void setStepProbability(int idx, float p) noexcept { if (idx >= 0 && idx < 64) stepProb[idx].store(juce::jlimit(0.0f, 1.0f, p)); }
    float getStepProbability(int idx) const noexcept { return (idx >= 0 && idx < 64) ? stepProb[idx].load() : 1.0f; }
    void setStepVelocity(int idx, float v) noexcept { if (idx >= 0 && idx < 64) stepVel[idx].store(juce::jlimit(0.15f, 1.0f, v)); }
    float getStepVelocity(int idx) const noexcept { return (idx >= 0 && idx < 64) ? stepVel[idx].load() : 0.9f; }
    void setStepSlide(int idx, bool s) noexcept { if (idx >= 0 && idx < 64) stepSlide[idx].store(s); }
    bool isStepSlide(int idx) const noexcept { return (idx >= 0 && idx < 64) ? stepSlide[idx].load() : false; }
    void setQuantizeToChord(bool on) noexcept { quantizeToChord.store(on); }
    bool isQuantizeToChord() const noexcept { return quantizeToChord.load(); }

    void mutatePattern(float amount = 0.15f) noexcept
    {
        const int count = std::max(1, stepCount.load());
        for (int i = 0; i < count; ++i)
        {
            rng = rng * 1664525u + 1013904223u;
            const float r1 = (static_cast<float>(rng & 0xFFFFu) / 65535.0f) * 2.0f - 1.0f;
            const float cur = stepPitch[i].load();
            stepPitch[i].store(juce::jlimit(0.05f, 0.95f, cur + r1 * amount));
            if (((rng >> 20) & 7u) == 0u)
                stepActive[i].store(!stepActive[i].load());
        }
    }

    void setDirectionMode(int m) noexcept { directionMode.store(juce::jlimit(0, 3, m)); }
    int getDirectionMode() const noexcept { return directionMode.load(); }

    int getCurrentStep() const noexcept { return currentStep.load(); }
    int getStepCount() const noexcept { return stepCount.load(); }
    bool isPlaying() const noexcept { return running.load(); }
    void setPlaying(bool on) noexcept { running.store(on); }
    void setTransportPlaying(bool isPlaying) noexcept override
    {
        running.store(isPlaying);
        if (!isPlaying)
            gateActive.store(false);
    }
    void rewindTransport() noexcept override
    {
        samplesElapsed = 0.0;
        currentStep.store(0);
        gateActive.store(false);
        stepTriggered.store(false);
    }
    void syncToTransportBeat(double beatPos, float newBpm) noexcept override
    {
        const float clampedBpm = juce::jlimit(30.0f, 300.0f, newBpm);
        bpm.store(clampedBpm);
        const int count = std::max(1, stepCount.load());
        // StepSequencer avanza a passi 1/8 (beat * 2)
        const double stepFloat = std::max(0.0, beatPos) * 2.0;
        const long long totalSteps = static_cast<long long>(std::floor(stepFloat + 1e-9));
        currentStep.store(static_cast<int>(totalSteps % count));
        const double baseStep = sr * (60.0 / static_cast<double>(clampedBpm)) * 0.5;
        samplesElapsed = (stepFloat - std::floor(stepFloat)) * baseStep;
        stepTriggered.store(false);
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
            stepCount.store(normalizedValue > 1.0f ? juce::jlimit(1, 64, juce::roundToInt(normalizedValue)) : (1 + juce::roundToInt(v * 63.0f)));
        else if (paramKey == "swing")
            swingAmount.store(v * 0.45f);
        else if (paramKey == "gate")
            gateLength.store(0.1f + v * 0.85f);
        else if (paramKey == "play")
            running.store(v >= 0.5f);
        else if (paramKey.startsWith("step"))
        {
            const int idx = paramKey.substring(4).getIntValue();
            if (idx >= 0 && idx < 64)
                stepPitch[idx].store(v);
        }
    }

    void processBlock(float* /*left*/, float* /*right*/, int numSamples) noexcept override
    {
        if (!running.load() || numSamples <= 0)
            return;

        const double curBpm = static_cast<double>(juce::jlimit(40.0f, 240.0f, bpm.load()));
        // 1/8 note step interval con swing
        const double baseStep = sr * (60.0 / curBpm) * 0.5;
        const bool isOdd = (currentStep.load() % 2) != 0;
        const double sw = static_cast<double>(swingAmount.load());
        const double stepSamples = std::max(64.0, baseStep * (isOdd ? (1.0 - sw * 0.5) : (1.0 + sw * 0.5)));
        samplesElapsed += static_cast<double>(numSamples);
        if (samplesElapsed >= stepSamples)
        {
            samplesElapsed -= stepSamples;
            advanceStep();
        }
        const int cur = juce::jlimit(0, 63, currentStep.load());
        const float gl = stepSlide[cur].load() ? 1.02f : gateLength.load();
        gateActive.store(stepActive[cur].load() && samplesElapsed < stepSamples * static_cast<double>(gl));
    }

    float getModulationValue(const juce::String& pinId) const noexcept override
    {
        if (pinId == "mod:gate" || pinId == "gate")
            return gateActive.load() ? 1.0f : 0.0f;
        if (pinId == "mod:vel" || pinId == "vel")
            return currentVelCv.load();
        return currentPitchCv.load();
    }

private:
    double sr = 48000.0;
    double samplesElapsed = 0.0;
    int pingDir = 1;
    uint32_t rng = 314159265u;
    std::atomic<int> directionMode { 0 };
    std::atomic<bool> quantizeToChord { true };
    std::atomic<float> bpm { 120.0f };
    std::atomic<int> stepCount { 8 };
    std::atomic<int> currentStep { 0 };
    std::atomic<float> swingAmount { 0.0f };
    std::atomic<float> gateLength { 0.5f };
    std::atomic<float> currentPitchCv { 0.5f };
    std::atomic<float> currentVelCv { 0.9f };
    std::atomic<bool> stepTriggered { false };
    std::atomic<bool> gateActive { false };
    std::atomic<bool> running { true };
    std::array<std::atomic<float>, 64> stepPitch;
    std::array<std::atomic<bool>, 64> stepActive;
    std::array<std::atomic<float>, 64> stepProb;
    std::array<std::atomic<float>, 64> stepVel;
    std::array<std::atomic<bool>, 64> stepSlide;
};

// ============================================================================
// ArpeggiatorNode ("util-arpeggiator")
// ============================================================================
class ArpeggiatorNode : public mimo::audio::NodeAudioProcessor
{
public:
    enum class Mode { Up = 0, Down = 1, UpDown = 2, Converge = 3, Random = 4, Chord = 5 };

    ArpeggiatorNode()
    {
        for (auto& h : heldNotes)
            h.store(false);
        for (int i = 0; i < 16; ++i)
            rhythmMask[i].store((i % 4 == 0) ? 3 : 1); // 0=Rest, 1=Hit, 2=Tie, 3=Accent
    }

    void reset(double sampleRate) noexcept override
    {
        sr = std::max(8000.0, sampleRate);
        samplesElapsed = 0.0;
        arpIndex = 0;
        arpDir = 1;
        rhythmIdx = 0;
        rng = 987654321u;
        currentMidiNote.store(60);
        for (auto& h : heldNotes)
            h.store(false);
    }

    void setBpm(float newBpm) override
    {
        const float clamped = juce::jlimit(30.0f, 300.0f, newBpm);
        bpmVal.store(clamped);
        static constexpr float divMul[5] = { 1.0f, 2.0f, 3.0f, 4.0f, 8.0f }; // 1/4, 1/8, 1/8T, 1/16, 1/32
        const int d = juce::jlimit(0, 4, divisionIdx.load());
        rateHz.store((clamped / 60.0f) * divMul[d]);
    }
    float getBpm() const noexcept override { return bpmVal.load(); }
    void setTransportPlaying(bool isPlaying) noexcept override { transportRunning.store(isPlaying); }
    void rewindTransport() noexcept override
    {
        samplesElapsed = 0.0;
        arpIndex = 0;
        arpDir = 1;
        rhythmIdx = 0;
        arpTriggered.store(false);
    }
    void setSteps(int newSteps) override { rhythmSteps.store(juce::jlimit(1, 16, newSteps), std::memory_order_release); }
    int getSteps() const noexcept override { return rhythmSteps.load(std::memory_order_acquire); }

    void syncToTransportBeat(double beatPos, float newBpm) noexcept override
    {
        setBpm(newBpm);
        const int rLen = std::max(1, rhythmSteps.load(std::memory_order_acquire));
        const double rHz = static_cast<double>(std::max(0.5f, rateHz.load()));
        const double stepFloat = std::max(0.0, beatPos) * (rHz * 60.0 / static_cast<double>(std::max(30.0f, bpmVal.load())));
        const long long totalSteps = static_cast<long long>(std::floor(stepFloat + 1e-9));
        rhythmIdx = static_cast<int>(totalSteps % rLen);
        const double intervalSamples = sr / rHz;
        samplesElapsed = (stepFloat - std::floor(stepFloat)) * intervalSamples;
        arpTriggered.store(false);
    }

    void triggerMidiNote(int midiNote, float /*velocity*/) noexcept override
    {
        const int clamped = juce::jlimit(0, 127, midiNote);
        if (latchEnabled.load() && !heldNotes[static_cast<size_t>(clamped)].load())
        {
            // Se nessuna nota premuta prima di questo accordo nuovo, mantieni latch attivo fino a clear
        }
        heldNotes[static_cast<size_t>(clamped)].store(true, std::memory_order_release);
        mimo::audio::NodeAudioProcessor::setTargetMidiNote(clamped);
    }

    void releaseMidiNote(int midiNote) noexcept override
    {
        if (latchEnabled.load())
            return;
        const int clamped = juce::jlimit(0, 127, midiNote);
        heldNotes[static_cast<size_t>(clamped)].store(false, std::memory_order_release);
    }

    void noteOff() noexcept override
    {
        if (latchEnabled.load())
            return;
        for (auto& h : heldNotes)
            h.store(false, std::memory_order_release);
    }

    void clearLatch() noexcept
    {
        for (auto& h : heldNotes)
            h.store(false, std::memory_order_release);
    }

    bool isLatchEnabled() const noexcept { return latchEnabled.load(); }
    void setLatchEnabled(bool on) noexcept
    {
        latchEnabled.store(on);
        if (!on)
            clearLatch();
    }

    int getModeIdx() const noexcept { return mode.load(); }
    void setModeIdx(int m) noexcept { mode.store(juce::jlimit(0, 5, m)); }
    int getOctaves() const noexcept { return octaves.load(); }
    void setOctaves(int o) noexcept { octaves.store(juce::jlimit(1, 3, o)); }
    int getDivisionIdx() const noexcept { return divisionIdx.load(); }
    void setDivisionIdx(int d) noexcept
    {
        divisionIdx.store(juce::jlimit(0, 4, d));
        setBpm(bpmVal.load());
    }

    int getRhythmStep(int idx) const noexcept { return (idx >= 0 && idx < 16) ? rhythmMask[idx].load() : 1; }
    void setRhythmStep(int idx, int val) noexcept { if (idx >= 0 && idx < 16) rhythmMask[idx].store(juce::jlimit(0, 3, val)); }
    int getCurrentRhythmStep() const noexcept { return currentRhythmStep.load(); }

    void trigger(int subVoice, float /*velocity*/) noexcept override
    {
        samplesElapsed = 0.0;
        if (subVoice == 99 || isTriggerResetMode())
        {
            arpIndex = -1;
            arpDir = 1;
            rhythmIdx = 0;
        }
        stepArp();
    }

    bool pullArpTrigger() noexcept
    {
        return arpTriggered.exchange(false);
    }

    int getCurrentMidiNote() const noexcept
    {
        return currentMidiNote.load(std::memory_order_acquire);
    }

    void setParameter(const juce::String& paramKey, float normalizedValue) override
    {
        const float v = juce::jlimit(0.0f, 1.0f, normalizedValue);
        if (paramKey == "rate" || paramKey == "bpm")
            rateHz.store(1.0f + v * 15.0f);
        else if (paramKey == "mode" || paramKey == "dir")
            mode.store(juce::jlimit(0, 5, juce::roundToInt(v * 5.0f)));
        else if (paramKey == "octaves" || paramKey == "oct")
            octaves.store(1 + juce::roundToInt(v * 2.0f));
        else if (paramKey == "root" || paramKey == "pitch")
            basePitchCv.store(v);
    }

    void processBlock(float* /*left*/, float* /*right*/, int numSamples) noexcept override
    {
        if (numSamples <= 0 || !transportRunning.load(std::memory_order_acquire))
            return;

        const double intervalSamples = sr / static_cast<double>( std::max(0.5f, rateHz.load()) );
        samplesElapsed += static_cast<double>(numSamples);
        if (samplesElapsed >= intervalSamples)
        {
            samplesElapsed -= intervalSamples;
            stepArp();
        }
    }

    float getModulationValue(const juce::String& /*pinId*/) const noexcept override
    {
        return outPitchCv.load();
    }

private:
    void stepArp() noexcept
    {
        const int rLen = std::max(1, rhythmSteps.load(std::memory_order_acquire));
        const int rStep = rhythmIdx % rLen;
        currentRhythmStep.store(rStep);
        const int rType = rhythmMask[rStep].load();
        rhythmIdx = (rhythmIdx + 1) % rLen;

        if (rType == 0 || rType == 2) // Rest or Tie: skip new trigger
            return;

        int held[16] {};
        int nHeld = 0;
        for (int n = 0; n < 128 && nHeld < 16; ++n)
        {
            if (heldNotes[static_cast<size_t>(n)].load(std::memory_order_acquire))
                held[nHeld++] = n;
        }

        int chordBuf[4] {};
        if (nHeld == 0)
        {
            static constexpr int cIntervals[8][4] = {
                { 0, 4, 7, 12 }, // 0: Maj
                { 0, 3, 7, 12 }, // 1: Min
                { 0, 4, 7, 10 }, // 2: 7 (Dom7)
                { 0, 4, 7, 11 }, // 3: Maj7
                { 0, 3, 7, 10 }, // 4: Min7
                { 0, 5, 7, 12 }, // 5: Sus4
                { 0, 3, 6, 9  }, // 6: Dim
                { 0, 4, 8, 12 }  // 7: Aug
            };
            const int cType = juce::jlimit(0, 7, chordType.load(std::memory_order_acquire));
            const int cRoot = chordRoot.load(std::memory_order_acquire) % 12;
            const int baseOct = juce::jlimit(2, 5, 4 + juce::roundToInt((basePitchCv.load() - 0.35f) * 2.0f));
            const int rootMidi = baseOct * 12 + cRoot;
            for (int i = 0; i < 4; ++i)
                chordBuf[i] = rootMidi + cIntervals[cType][i];
        }

        const int count = (nHeld > 0) ? nHeld : 4;
        const int numOct = juce::jlimit(1, 3, octaves.load());
        const int totalSteps = std::max(1, count * numOct);
        const int m = mode.load();

        if (m == 0) // Up
            arpIndex = (arpIndex + 1 + totalSteps) % totalSteps;
        else if (m == 1) // Down
            arpIndex = (arpIndex <= 0 ? totalSteps - 1 : arpIndex - 1) % totalSteps;
        else if (m == 2) // Up/Down
        {
            arpIndex += arpDir;
            if (arpIndex >= totalSteps - 1) { arpIndex = totalSteps - 1; arpDir = -1; }
            else if (arpIndex <= 0) { arpIndex = 0; arpDir = 1; }
        }
        else if (m == 3) // Converge
        {
            const int pos = (arpIndex + 1 + totalSteps) % totalSteps;
            arpIndex = pos;
            const int lo = pos / 2;
            const int hi = (totalSteps - 1) - (pos / 2);
            const int mapped = (pos % 2 == 0) ? lo : hi;
            const int noteIdx = mapped % count;
            const int oct = mapped / count;
            const int baseNote = (nHeld > 0) ? held[noteIdx] : chordBuf[noteIdx];
            const int finalMidi = juce::jlimit(0, 127, baseNote + oct * 12);
            currentMidiNote.store(finalMidi, std::memory_order_release);
            outPitchCv.store(juce::jlimit(0.0f, 1.0f, static_cast<float>(finalMidi - 36) / 48.0f));
            arpTriggered.store(true);
            return;
        }
        else if (m == 5) // Chord root + upper pulse
        {
            arpIndex = (arpIndex + 1 + totalSteps) % totalSteps;
            const int baseNote = (nHeld > 0) ? held[0] : chordBuf[0];
            const int finalMidi = juce::jlimit(0, 127, baseNote + ((arpIndex % numOct) * 12));
            currentMidiNote.store(finalMidi, std::memory_order_release);
            outPitchCv.store(juce::jlimit(0.0f, 1.0f, static_cast<float>(finalMidi - 36) / 48.0f));
            arpTriggered.store(true);
            return;
        }
        else // Random
        {
            rng = rng * 1664525u + 1013904223u;
            arpIndex = static_cast<int>(rng % static_cast<uint32_t>(totalSteps));
        }

        const int noteIdx = arpIndex % count;
        const int oct = arpIndex / count;
        const int baseNote = (nHeld > 0) ? held[noteIdx] : chordBuf[noteIdx];
        const int finalMidi = juce::jlimit(0, 127, baseNote + oct * 12);

        currentMidiNote.store(finalMidi, std::memory_order_release);
        const float cv = juce::jlimit(0.0f, 1.0f, static_cast<float>(finalMidi - 36) / 48.0f);
        outPitchCv.store(cv);
        arpTriggered.store(true);
    }

    double sr = 48000.0;
    double samplesElapsed = 0.0;
    int arpIndex = 0;
    int arpDir = 1;
    int rhythmIdx = 0;
    uint32_t rng = 987654321u;

    std::atomic<float> bpmVal { 120.0f };
    std::atomic<float> rateHz { 4.5f };
    std::atomic<int> mode { 0 };
    std::atomic<int> octaves { 2 };
    std::atomic<int> divisionIdx { 3 };
    std::atomic<bool> latchEnabled { false };
    std::atomic<int> rhythmSteps { 16 };
    std::atomic<int> currentRhythmStep { 0 };
    std::atomic<float> basePitchCv { 0.35f };
    std::atomic<float> outPitchCv { 0.45f };
    std::atomic<int> currentMidiNote { 60 };
    std::atomic<bool> arpTriggered { false };
    std::atomic<bool> transportRunning { true };
    std::array<std::atomic<bool>, 128> heldNotes;
    std::array<std::atomic<int>, 16> rhythmMask;
};

// ============================================================================
// ChordGeneratorNode ("util-chord-generator")
// Genera triadi/quadriadi polifoniche calde + CV armonizzato
// ============================================================================
class ChordGeneratorNode : public mimo::audio::NodeAudioProcessor
{
public:
    ChordGeneratorNode()
    {
        for (auto& v : voices)
            v.setIsPianoFelt(false);
        const int defNotes[4] = { 60, 64, 67, 71 };
        for (int i = 0; i < 4; ++i)
            currentChordNotes[static_cast<size_t>(i)].store(defNotes[i]);
    }

    void reset(double sampleRate) noexcept override
    {
        sr = std::max(8000.0, sampleRate);
        for (auto& v : voices)
            v.reset(sr);
        chordTriggered.store(false);
    }

    void triggerMidiNote(int midiNote, float velocity) noexcept override
    {
        if (midiNote < 0)
            return;
        rootNote.store(juce::jlimit(0, 24, midiNote - 48), std::memory_order_release);
        trigger(0, velocity);
    }

    void trigger(int /*subVoice*/, float velocity) noexcept override
    {
        const float v = juce::jlimit(0.15f, 1.0f, velocity);
        static constexpr int chordIntervals[8][4] = {
            { 0, 4, 7, 12 },  // 0: Maj
            { 0, 3, 7, 12 },  // 1: Min
            { 0, 4, 7, 10 },  // 2: 7 (Dom7)
            { 0, 4, 7, 11 },  // 3: Maj7
            { 0, 3, 7, 10 },  // 4: Min7
            { 0, 5, 7, 12 },  // 5: Sus4
            { 0, 3, 6, 9  },  // 6: Dim
            { 0, 4, 8, 12 }   // 7: Aug
        };

        const int type = juce::jlimit(0, 7, chordType.load());
        const int rootMidi = 48 + juce::jlimit(0, 24, rootNote.load());
        const float spread = voicingSpread.load();

        for (int i = 0; i < 4; ++i)
        {
            int semi = chordIntervals[type][i];
            if (spread > 0.5f && i == 1)
                semi += 12; // Drop-2 / Open voicing
            const int midiN = juce::jlimit(0, 127, rootMidi + semi);
            currentChordNotes[static_cast<size_t>(i)].store(midiN, std::memory_order_release);
            const float freq = 440.0f * std::pow(2.0f, static_cast<float>(midiN - 69) / 12.0f);
            voices[static_cast<size_t>(i)].triggerNote(freq, v * 0.48f, false);
        }

        outChordCv.store(juce::jlimit(0.0f, 1.0f, static_cast<float>(rootMidi - 36) / 36.0f));
        chordTriggered.store(true);
    }

    bool pullChordTrigger() noexcept
    {
        return chordTriggered.exchange(false);
    }

    void getChordMidiNotes(int outNotes[4]) const noexcept
    {
        for (int i = 0; i < 4; ++i)
            outNotes[i] = currentChordNotes[static_cast<size_t>(i)].load(std::memory_order_acquire);
    }

    void setChord(int newRootNote, int typeIdx) override
    {
        mimo::audio::NodeAudioProcessor::setChord(newRootNote, typeIdx);
        rootNote.store(12 + ((newRootNote % 12 + 12) % 12), std::memory_order_release);
        chordType.store(juce::jlimit(0, 7, typeIdx), std::memory_order_release);
    }

    void setSteps(int newSteps) override { cycleSteps.store(juce::jlimit(1, 64, newSteps), std::memory_order_release); }
    int getSteps() const noexcept override { return cycleSteps.load(std::memory_order_acquire); }

    void setParameter(const juce::String& paramKey, float normalizedValue) override
    {
        const float v = juce::jlimit(0.0f, 1.0f, normalizedValue);
        if (paramKey == "chord" || paramKey == "type" || paramKey == "scale")
            chordType.store(juce::jlimit(0, 7, juce::roundToInt(v * 7.0f)));
        else if (paramKey == "root" || paramKey == "pitch")
            rootNote.store(juce::roundToInt(v * 24.0f));
        else if (paramKey == "spread" || paramKey == "voicing")
            voicingSpread.store(v);
        else if (paramKey == "vol" || paramKey == "volume")
            setOutputGain(v * 1.4f);
        else
        {
            for (auto& voice : voices)
                voice.setParameter(paramKey, v);
        }
    }

    void processBlock(float* left, float* right, int numSamples) noexcept override
    {
        for (auto& voice : voices)
            voice.renderNextBlock(left, right, numSamples, 0.45f);
    }

    float getModulationValue(const juce::String& /*pinId*/) const noexcept override
    {
        return outChordCv.load();
    }

private:
    double sr = 48000.0;
    std::array<MelodicSynthVoice, 4> voices;
    std::atomic<int> chordType { 2 }; // Maj7 default
    std::atomic<int> rootNote { 12 }; // C4
    std::atomic<int> cycleSteps { 16 };
    std::atomic<float> voicingSpread { 0.5f };
    std::atomic<float> outChordCv { 0.5f };
    std::atomic<bool> chordTriggered { false };
    std::array<std::atomic<int>, 4> currentChordNotes {};
};

// ============================================================================
// MasterClockNode ("util-master-clock")
// Generatore di Clock Master sincronizzato (40-240 BPM) con divisioni 1x, 2x, 4x
// ============================================================================
class MasterClockNode : public mimo::audio::NodeAudioProcessor
{
public:
    void reset(double sampleRate) noexcept override
    {
        sr = std::max(8000.0, sampleRate);
        phase = 0.0;
    }

    void trigger(int /*subVoice*/, float /*velocity*/) noexcept override
    {
        // Tap Tempo o Reset immediato
        phase = 0.0;
        pulse1x.store(true);
        pulse2x.store(true);
        pulse4x.store(true);
    }

    void setBpmDirect(float newBpm) noexcept
    {
        bpm.store(juce::jlimit(30.0f, 300.0f, newBpm));
    }

    void setBpm(float newBpm) override { setBpmDirect(newBpm); }
    float getBpm() const noexcept override { return bpm.load(); }
    void rewindTransport() noexcept override
    {
        phase = 0.0;
        pulse1x.store(false);
        pulse2x.store(false);
        pulse4x.store(false);
    }
    void syncToTransportBeat(double beatPos, float newBpm) noexcept override
    {
        setBpmDirect(newBpm);
        phase = std::fmod(std::max(0.0, beatPos), 1.0);
        pulse1x.store(false);
        pulse2x.store(false);
        pulse4x.store(false);
    }

    bool pullPulse1x() noexcept { return pulse1x.exchange(false); }
    bool pullPulse2x() noexcept { return pulse2x.exchange(false); }
    bool pullPulse4x() noexcept { return pulse4x.exchange(false); }

    void setParameter(const juce::String& paramKey, float normalizedValue) override
    {
        const float v = juce::jlimit(0.0f, 1.0f, normalizedValue);
        if (paramKey == "bpm" || paramKey == "rate")
            bpm.store(40.0f + v * 200.0f);
        else if (paramKey == "div" || paramKey == "mult")
            clockMult.store(1.0f + std::floor(v * 3.0f));
        else if (paramKey == "swing")
            swing.store(v * 0.45f);
    }

    void processBlock(float* /*left*/, float* /*right*/, int numSamples) noexcept override
    {
        if (numSamples <= 0)
            return;

        const double curBpm = static_cast<double>(juce::jlimit(40.0f, 240.0f, bpm.load()));
        const double beatsPerSample = (curBpm / 60.0) / sr;
        const double oldPhase = phase;
        phase += beatsPerSample * static_cast<double>(numSamples);

        if (std::floor(phase * 4.0) > std::floor(oldPhase * 4.0))
            pulse4x.store(true);
        if (std::floor(phase * 2.0) > std::floor(oldPhase * 2.0))
            pulse2x.store(true);
        if (std::floor(phase) > std::floor(oldPhase))
        {
            phase = std::fmod(phase, 1.0);
            pulse1x.store(true);
        }
    }

    float getModulationValue(const juce::String& /*pinId*/) const noexcept override
    {
        return static_cast<float>(std::fmod(phase, 1.0));
    }

private:
    double sr = 48000.0;
    double phase = 0.0;
    std::atomic<float> bpm { 120.0f };
    std::atomic<float> clockMult { 1.0f };
    std::atomic<float> swing { 0.0f };
    std::atomic<bool> pulse1x { false };
    std::atomic<bool> pulse2x { false };
    std::atomic<bool> pulse4x { false };
};

} // namespace mimo::dsp
