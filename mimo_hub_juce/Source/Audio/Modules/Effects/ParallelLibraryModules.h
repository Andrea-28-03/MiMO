#pragma once

#include "../../NodeAudioProcessor.h"
#include "../../SampleBufferCache.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <memory>
#include <vector>

namespace mimo::dsp
{

/**
 * MIDI Groove & Chord Player (V4.4.5, Tempo & Buddy).
 * Loads .mid patterns via LibraryManager + Scope Lock with BPM-synced step clock.
 */
class MidiGroovePlayerNode : public mimo::audio::NodeAudioProcessor
{
public:
    MidiGroovePlayerNode() = default;
    ~MidiGroovePlayerNode() override = default;

    void reset(double sampleRate) override;
    void processBlock(float* left, float* right, int numSamples) override;
    void setParameter(const juce::String& paramKey, float normalizedValue) override;
    void setBpm(float newBpm) override { bpm.store(juce::jlimit(30.0f, 300.0f, newBpm), std::memory_order_relaxed); }
    void setTransportPlaying(bool isPlaying) noexcept override { transportRunning.store(isPlaying, std::memory_order_release); }
    void rewindTransport() noexcept override { sampleCursor = 0.0; stepIndex = 0; }
    void syncToTransportBeat(double beatPos, float newBpm) noexcept override
    {
        bpm.store(juce::jlimit(30.0f, 300.0f, newBpm), std::memory_order_relaxed);
        const double curBpm = static_cast<double>(std::max(30.0f, newBpm));
        const double samplesPer16th = (60.0 / curBpm / 4.0) * hostSampleRate;
        const double stepFloat = std::max(0.0, beatPos) * 4.0;
        const long long totalSteps = static_cast<long long>(std::floor(stepFloat + 1e-9));
        stepIndex = static_cast<int>(totalSteps % 16);
        sampleCursor = (stepFloat - std::floor(stepFloat)) * samplesPer16th;
    }

    void setMidiPatternPaths(const juce::StringArray& paths);
    int getActiveMidiNote() const noexcept { return currentMidiNote.load(std::memory_order_acquire); }
    bool pullStepTrigger(int& outMidiNote) noexcept
    {
        if (pendingStepTrigger.exchange(false, std::memory_order_acq_rel))
        {
            outMidiNote = currentMidiNote.load(std::memory_order_acquire);
            return true;
        }
        return false;
    }
    float getModulationValue(const juce::String& /*pinId*/ = "mod:out") const noexcept override
    {
        return juce::jlimit(0.0f, 1.0f, static_cast<float>(currentMidiNote.load(std::memory_order_acquire)) / 127.0f);
    }

private:
    double hostSampleRate = 48000.0;
    std::atomic<float> bpm { 120.0f };
    std::atomic<bool> transportRunning { true };
    std::atomic<int> patternIdx { 0 };
    std::atomic<int> patternCount { 0 };
    std::atomic<int> currentMidiNote { 60 };
    std::atomic<bool> pendingStepTrigger { false };
    double sampleCursor = 0.0;
    int stepIndex = 0;

    std::vector<std::array<int, 16>> cachedStepNotes;
};

/**
 * Space / IR Convolver (V4.4.5, Effect).
 * Real-time convolution reverb using juce::dsp::Convolution with Scope Lock IR browsing.
 */
class SpaceIrConvolverNode : public mimo::audio::NodeAudioProcessor
{
public:
    SpaceIrConvolverNode() = default;
    ~SpaceIrConvolverNode() override = default;

    void reset(double sampleRate) override;
    void processBlock(float* left, float* right, int numSamples) override;
    void setParameter(const juce::String& paramKey, float normalizedValue) override;

    void setIrPaths(const juce::StringArray& paths);
    void setActiveIrPath(const juce::String& path);

private:
    juce::dsp::Convolution convolution { juce::dsp::Convolution::NonUniform { 256 } };
    juce::StringArray irPaths;
    juce::String loadedIrPath;
    double hostSampleRate = 48000.0;
    bool prepared = false;
    std::atomic<int> selectedIrIdx { -1 };
    std::atomic<float> mixParam { 0.35f };
    std::atomic<float> gainParam { 1.0f };
    std::array<float, 2048> dryL {};
    std::array<float, 2048> dryR {};
};

/**
 * Wavetable Morph Synth (V4.4.5, Instrument).
 * Polyphonic wavetable synth with modulatable Morph across wavetable cycles.
 */
class WavetableMorphSynthVoice : public mimo::audio::NodeAudioProcessor
{
public:
    WavetableMorphSynthVoice();
    ~WavetableMorphSynthVoice() override = default;

    void reset(double sampleRate) override;
    void processBlock(float* left, float* right, int numSamples) override;
    void trigger(int voiceIndex, float velocity) override;
    void triggerMidiNote(int midiNote, float velocity) noexcept override;
    void releaseMidiNote(int midiNote) noexcept override;
    void noteOff() override;
    void setParameter(const juce::String& paramKey, float normalizedValue) override;

    void setWavetablePath(const juce::String& path);

private:
    struct Voice
    {
        bool active = false;
        bool releasing = false;
        int midiNote = 60;
        double phase = 0.0;
        double phaseInc = 0.0;
        float env = 0.0f;
        float velocity = 1.0f;
        float lpStateL = 0.0f;
        float lpStateR = 0.0f;
    };

    static constexpr int kMaxVoices = 8;
    std::array<Voice, kMaxVoices> voices {};
    int nextSteal = 0;

    std::shared_ptr<mimo::audio::SampleSlot> wtSlot;
    juce::String currentPath;
    double hostSampleRate = 48000.0;

    std::atomic<float> morphNorm { 0.25f };
    std::atomic<float> cutoffHz { 6500.0f };
    std::atomic<float> decaySec { 0.9f };
    std::atomic<float> gainParam { 1.0f };
};

} // namespace mimo::dsp
