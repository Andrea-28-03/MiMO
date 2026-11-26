#pragma once

#include "../../NodeAudioProcessor.h"
#include "../../SampleBufferCache.h"
#include <array>
#include <atomic>
#include <memory>

namespace mimo::dsp
{

/**
 * Polyphonic/One-Shot audio sample player backed by lock-free SampleBufferCache.
 * Supports Colpo (One-Shot) and Melodia (Pitched polyphonic), Start/End trim,
 * Pitch (-24..+24 st), Decay, Reverse, and Loop with zero audio-thread allocations.
 */
class SingleSamplerVoice : public mimo::audio::NodeAudioProcessor
{
public:
    SingleSamplerVoice();
    ~SingleSamplerVoice() override = default;

    void reset(double sampleRate) override;
    void processBlock(float* left, float* right, int numSamples) override;
    void trigger(int voiceIndex, float velocity) override;
    void triggerMidiNote(int midiNote, float velocity) noexcept override;
    void releaseMidiNote(int midiNote) noexcept override;
    void noteOff() override;
    void setParameter(const juce::String& paramKey, float normalizedValue) override;

    void setSamplePath(const juce::String& path);
    juce::String getSamplePath() const;
    void setSamplerFlags(int mode, bool reverse, bool loop) noexcept;
    void setFolderSamplePaths(const juce::StringArray& paths);
    int getActiveFolderIndex() const noexcept { return activeFolderIdx.load(std::memory_order_acquire); }

private:
    struct Voice
    {
        bool active = false;
        bool releasing = false;
        int midiNote = 60;
        double readPos = 0.0;
        double rateRatio = 1.0;
        float env = 0.0f;
        float velocity = 1.0f;
    };

    void startVoice(int midiNote, float velocity) noexcept;

    static constexpr int kMaxVoices = 8;
    std::array<Voice, kMaxVoices> voices {};
    int nextStealIdx = 0;

    std::shared_ptr<mimo::audio::SampleSlot> sampleSlot;
    juce::String currentPath;
    std::vector<std::shared_ptr<mimo::audio::SampleSlot>> folderSlots;
    std::atomic<int> folderSlotCount { 0 };
    std::atomic<int> activeFolderIdx { -1 };

    double hostSampleRate = 48000.0;
    std::atomic<int> samplerMode { 0 }; // 0 = Colpo (One-Shot), 1 = Melodia
    std::atomic<bool> reverseFlag { false };
    std::atomic<bool> loopFlag { false };
    std::atomic<float> startNorm { 0.0f };
    std::atomic<float> endNorm { 1.0f };
    std::atomic<float> pitchSemitones { 0.0f };
    std::atomic<float> decaySeconds { 0.8f };
    std::atomic<float> gainParam { 1.0f };
};

} // namespace mimo::dsp
