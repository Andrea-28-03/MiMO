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
        for (int i = 0; i < 16; ++i)
        {
            stepPitch[i].store(defaultPitches[i]);
            stepActive[i].store(true);
        }
    }

    void reset(double sampleRate) noexcept override
    {
        sr = std::max(8000.0, sampleRate);
        samplesElapsed = 0.0;
        currentStep.store(0);
    }

    void trigger(int subVoice, float /*velocity*/) noexcept override
    {
        if (subVoice == 99) // Reset step
        {
            currentStep.store(0);
            samplesElapsed = 0.0;
            stepTriggered.store(true);
            return;
        }
        advanceStep();
    }

    void advanceStep() noexcept
    {
        const int count = std::max(4, stepCount.load());
        const int next = (currentStep.load() + 1) % count;
        currentStep.store(next);
        if (stepActive[next].load())
        {
            currentPitchCv.store(stepPitch[next].load());
            stepTriggered.store(true);
        }
    }

    bool pullStepTrigger() noexcept
    {
        return stepTriggered.exchange(false);
    }

    void setStepValue(int idx, float normPitch, bool active = true) noexcept
    {
        if (idx >= 0 && idx < 16)
        {
            stepPitch[idx].store(juce::jlimit(0.0f, 1.0f, normPitch));
            stepActive[idx].store(active);
        }
    }

    float getStepValue(int idx) const noexcept
    {
        return (idx >= 0 && idx < 16) ? stepPitch[idx].load() : 0.5f;
    }

    bool isStepActive(int idx) const noexcept
    {
        return (idx >= 0 && idx < 16) ? stepActive[idx].load() : true;
    }

    int getCurrentStep() const noexcept { return currentStep.load(); }
    int getStepCount() const noexcept { return stepCount.load(); }
    bool isPlaying() const noexcept { return running.load(); }
    void setPlaying(bool on) noexcept { running.store(on); }

    void setParameter(const juce::String& paramKey, float normalizedValue) override
    {
        const float v = juce::jlimit(0.0f, 1.0f, normalizedValue);
        if (paramKey == "bpm" || paramKey == "rate")
            bpm.store(40.0f + v * 200.0f);
        else if (paramKey == "steps")
            stepCount.store(v > 0.5f ? 16 : 8);
        else if (paramKey == "swing")
            swingAmount.store(v * 0.45f);
        else if (paramKey == "gate")
            gateLength.store(0.1f + v * 0.85f);
        else if (paramKey == "play")
            running.store(v >= 0.5f);
        else if (paramKey.startsWith("step"))
        {
            const int idx = paramKey.substring(4).getIntValue();
            if (idx >= 0 && idx < 16)
                stepPitch[idx].store(v);
        }
    }

    void processBlock(float* /*left*/, float* /*right*/, int numSamples) noexcept override
    {
        if (!running.load() || numSamples <= 0)
            return;

        const double curBpm = static_cast<double>(juce::jlimit(40.0f, 240.0f, bpm.load()));
        // 1/8 note step interval
        const double stepSamples = sr * (60.0 / curBpm) * 0.5;
        samplesElapsed += static_cast<double>(numSamples);
        if (samplesElapsed >= stepSamples)
        {
            samplesElapsed -= stepSamples;
            advanceStep();
        }
    }

    float getModulationValue(const juce::String& /*pinId*/) const noexcept override
    {
        return currentPitchCv.load();
    }

private:
    double sr = 48000.0;
    double samplesElapsed = 0.0;
    std::atomic<float> bpm { 120.0f };
    std::atomic<int> stepCount { 8 };
    std::atomic<int> currentStep { 0 };
    std::atomic<float> swingAmount { 0.0f };
    std::atomic<float> gateLength { 0.5f };
    std::atomic<float> currentPitchCv { 0.5f };
    std::atomic<bool> stepTriggered { false };
    std::atomic<bool> running { true };
    std::array<std::atomic<float>, 16> stepPitch;
    std::array<std::atomic<bool>, 16> stepActive;
};

// ============================================================================
// ArpeggiatorNode ("util-arpeggiator")
// ============================================================================
class ArpeggiatorNode : public mimo::audio::NodeAudioProcessor
{
public:
    enum class Mode { Up = 0, Down = 1, UpDown = 2, Random = 3 };

    void reset(double sampleRate) noexcept override
    {
        sr = std::max(8000.0, sampleRate);
        samplesElapsed = 0.0;
        arpIndex = 0;
        rng = 987654321u;
    }

    void trigger(int /*subVoice*/, float /*velocity*/) noexcept override
    {
        stepArp();
    }

    bool pullArpTrigger() noexcept
    {
        return arpTriggered.exchange(false);
    }

    void setParameter(const juce::String& paramKey, float normalizedValue) override
    {
        const float v = juce::jlimit(0.0f, 1.0f, normalizedValue);
        if (paramKey == "rate" || paramKey == "bpm")
            rateHz.store(1.0f + v * 15.0f);
        else if (paramKey == "mode" || paramKey == "dir")
            mode.store(juce::jlimit(0, 3, juce::roundToInt(v * 3.0f)));
        else if (paramKey == "octaves" || paramKey == "oct")
            octaves.store(1 + juce::roundToInt(v * 2.0f));
        else if (paramKey == "root" || paramKey == "pitch")
            basePitchCv.store(v);
    }

    void processBlock(float* /*left*/, float* /*right*/, int numSamples) noexcept override
    {
        if (numSamples <= 0)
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
        // Intervalli arpeggio (0, +4, +7, +11 semitoni normalizzati su 3 ottave = 36 st)
        static constexpr float chordOffsets[4] = { 0.0f, 4.0f / 36.0f, 7.0f / 36.0f, 11.0f / 36.0f };
        const int numOct = juce::jlimit(1, 3, octaves.load());
        const int totalSteps = 4 * numOct;
        const int m = mode.load();

        if (m == 0) // Up
            arpIndex = (arpIndex + 1) % totalSteps;
        else if (m == 1) // Down
            arpIndex = (arpIndex - 1 + totalSteps) % totalSteps;
        else if (m == 2) // Up/Down
        {
            arpIndex += arpDir;
            if (arpIndex >= totalSteps - 1) { arpIndex = totalSteps - 1; arpDir = -1; }
            else if (arpIndex <= 0) { arpIndex = 0; arpDir = 1; }
        }
        else // Random
        {
            rng = rng * 1664525u + 1013904223u;
            arpIndex = static_cast<int>(rng % static_cast<uint32_t>(totalSteps));
        }

        const int noteInOct = arpIndex % 4;
        const int oct = arpIndex / 4;
        const float cv = juce::jlimit(0.0f, 1.0f, basePitchCv.load() * 0.5f + chordOffsets[noteInOct] + static_cast<float>(oct) * (12.0f / 36.0f));
        outPitchCv.store(cv);
        arpTriggered.store(true);
    }

    double sr = 48000.0;
    double samplesElapsed = 0.0;
    int arpIndex = 0;
    int arpDir = 1;
    uint32_t rng = 987654321u;

    std::atomic<float> rateHz { 4.5f };
    std::atomic<int> mode { 0 };
    std::atomic<int> octaves { 2 };
    std::atomic<float> basePitchCv { 0.35f };
    std::atomic<float> outPitchCv { 0.45f };
    std::atomic<bool> arpTriggered { false };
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
    }

    void reset(double sampleRate) noexcept override
    {
        sr = std::max(8000.0, sampleRate);
        for (auto& v : voices)
            v.reset(sr);
    }

    void trigger(int /*subVoice*/, float velocity) noexcept override
    {
        const float v = juce::jlimit(0.15f, 1.0f, velocity);
        static constexpr int chordIntervals[6][4] = {
            { 0, 4, 7, 12 },  // 0: Major
            { 0, 3, 7, 12 },  // 1: Minor
            { 0, 4, 7, 11 },  // 2: Maj7
            { 0, 3, 7, 10 },  // 3: Min7
            { 0, 4, 7, 10 },  // 4: Dom7
            { 0, 5, 7, 12 }   // 5: Sus4
        };

        const int type = juce::jlimit(0, 5, chordType.load());
        const int rootMidi = 48 + juce::jlimit(0, 24, rootNote.load());
        const float spread = voicingSpread.load();

        for (int i = 0; i < 4; ++i)
        {
            int semi = chordIntervals[type][i];
            if (spread > 0.5f && i == 1)
                semi += 12; // Drop-2 / Open voicing
            const float freq = 440.0f * std::pow(2.0f, static_cast<float>(rootMidi + semi - 69) / 12.0f);
            voices[static_cast<size_t>(i)].triggerNote(freq, v * 0.48f, false);
        }

        outChordCv.store(juce::jlimit(0.0f, 1.0f, static_cast<float>(rootMidi - 36) / 36.0f));
        chordTriggered.store(true);
    }

    bool pullChordTrigger() noexcept
    {
        return chordTriggered.exchange(false);
    }

    void setParameter(const juce::String& paramKey, float normalizedValue) override
    {
        const float v = juce::jlimit(0.0f, 1.0f, normalizedValue);
        if (paramKey == "chord" || paramKey == "type" || paramKey == "scale")
            chordType.store(juce::jlimit(0, 5, juce::roundToInt(v * 5.0f)));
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
    std::atomic<float> voicingSpread { 0.5f };
    std::atomic<float> outChordCv { 0.5f };
    std::atomic<bool> chordTriggered { false };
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
        bpm.store(juce::jlimit(40.0f, 240.0f, newBpm));
    }

    float getBpm() const noexcept { return bpm.load(); }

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
