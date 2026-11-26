#pragma once

#include "../../NodeAudioProcessor.h"
#include "../../SampleBufferCache.h"
#include <array>
#include <atomic>
#include <memory>

namespace mimo::dsp
{

/**
 * 4-8 Pad Sample Rack for Piezo P1 & MIDI triggers (V4.4.4).
 */
class SamplePadRackVoice : public mimo::audio::NodeAudioProcessor
{
public:
    static constexpr int kMaxPads = 8;

    SamplePadRackVoice();
    ~SamplePadRackVoice() override = default;

    void reset(double sampleRate) override;
    void processBlock(float* left, float* right, int numSamples) override;
    void trigger(int voiceIndex, float velocity) override;
    void triggerMidiNote(int midiNote, float velocity) noexcept override;
    void setParameter(const juce::String& paramKey, float normalizedValue) override;

    void setPadPath(int padIdx, const juce::String& path);
    void setPadMix(int padIdx, float volume, float pitchSemitones) noexcept;
    void setActivePadCount(int count) noexcept { activePadCount.store(juce::jlimit(4, kMaxPads, count), std::memory_order_relaxed); }

private:
    struct PadState
    {
        std::shared_ptr<mimo::audio::SampleSlot> slot;
        juce::String path;
        std::atomic<float> volume { 1.0f };
        std::atomic<float> pitchSt { 0.0f };
        bool active = false;
        double readPos = 0.0;
        double rateRatio = 1.0;
        float velocity = 1.0f;
    };

    std::array<PadState, kMaxPads> pads {};
    std::atomic<int> activePadCount { 4 };
    std::atomic<float> masterGain { 1.0f };
    double hostSampleRate = 48000.0;
};

/**
 * BPM-synced Beat Slicer (4-16 slices) with auto transient/even slicing (V4.4.4).
 */
class BeatSlicerVoice : public mimo::audio::NodeAudioProcessor
{
public:
    BeatSlicerVoice();
    ~BeatSlicerVoice() override = default;

    void reset(double sampleRate) override;
    void processBlock(float* left, float* right, int numSamples) override;
    void trigger(int voiceIndex, float velocity) override;
    void triggerMidiNote(int midiNote, float velocity) noexcept override;
    void setParameter(const juce::String& paramKey, float normalizedValue) override;

    void setSamplePath(const juce::String& path);
    void setSliceCount(int slices) noexcept { sliceCount.store(juce::jlimit(4, 16, slices), std::memory_order_relaxed); }

private:
    void triggerSlice(int sliceIdx, float velocity) noexcept;

    std::shared_ptr<mimo::audio::SampleSlot> sampleSlot;
    juce::String currentPath;
    double hostSampleRate = 48000.0;

    std::atomic<int> sliceCount { 8 };
    std::atomic<int> selectedSlice { 0 };
    std::atomic<float> pitchSt { 0.0f };
    std::atomic<float> gainParam { 1.0f };
    std::atomic<float> bpmParam { 120.0f };

    bool active = false;
    double readPos = 0.0;
    double sliceEndPos = 0.0;
    double rateRatio = 1.0;
    float env = 0.0f;
    float velocity = 1.0f;
    int autoStepCursor = 0;
};

/**
 * 3D Granular Cloud Synth (Position, Density, Grain Size, Freeze) for Vision AI (V4.4.4).
 */
class GranularCloudVoice : public mimo::audio::NodeAudioProcessor
{
public:
    GranularCloudVoice();
    ~GranularCloudVoice() override = default;

    void reset(double sampleRate) override;
    void processBlock(float* left, float* right, int numSamples) override;
    void trigger(int voiceIndex, float velocity) override;
    void triggerMidiNote(int midiNote, float velocity) noexcept override;
    void noteOff() override;
    void setParameter(const juce::String& paramKey, float normalizedValue) override;

    void setSamplePath(const juce::String& path);
    void setFreeze(bool frozen) noexcept { freezeFlag.store(frozen, std::memory_order_relaxed); }

private:
    struct Grain
    {
        bool active = false;
        double readPos = 0.0;
        double rateRatio = 1.0;
        int age = 0;
        int length = 2400;
        float pan = 0.5f;
    };

    static constexpr int kMaxGrains = 16;
    std::array<Grain, kMaxGrains> grains {};
    std::shared_ptr<mimo::audio::SampleSlot> sampleSlot;
    juce::String currentPath;
    double hostSampleRate = 48000.0;

    std::atomic<float> positionNorm { 0.35f };
    std::atomic<float> densityNorm { 0.55f };
    std::atomic<float> grainSizeNorm { 0.40f };
    std::atomic<float> pitchSt { 0.0f };
    std::atomic<float> gainParam { 1.0f };
    std::atomic<bool> freezeFlag { false };
    std::atomic<bool> gateActive { true };
    double spawnCounter = 0.0;
    uint32_t rngState = 0x13572468u;
};

} // namespace mimo::dsp
