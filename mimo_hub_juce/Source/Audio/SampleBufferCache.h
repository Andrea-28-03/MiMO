#pragma once

#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <atomic>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <vector>

namespace mimo::audio
{

/**
 * Immutable decoded audio sample stored in RAM for wait-free audio-thread reads.
 */
struct DecodedSample
{
    juce::String key;
    juce::String filePath;
    juce::String fileName;
    double sampleRate = 48000.0;
    int numChannels = 0;
    int numSamples = 0;
    bool isMissing = false;
    juce::AudioBuffer<float> buffer;
    std::vector<float> waveformPeaks; // 64 normalized [0..1] peaks for fast GUI rendering
};

/**
 * Lock-free atomic handle for a single audio node / voice slot.
 * Audio thread reads getActiveSample() with zero locks and zero allocations.
 */
class SampleSlot
{
public:
    SampleSlot() = default;
    SampleSlot(const SampleSlot&) = delete;
    SampleSlot& operator=(const SampleSlot&) = delete;

    const DecodedSample* getActiveSample() const noexcept
    {
        return activeSample.load(std::memory_order_acquire);
    }

    void publishSample(const DecodedSample* sample) noexcept
    {
        activeSample.store(sample, std::memory_order_release);
    }

    void clear() noexcept
    {
        activeSample.store(nullptr, std::memory_order_release);
    }

private:
    std::atomic<const DecodedSample*> activeSample { nullptr };
};

/**
 * Background-decoding RAM sample cache with wait-free atomic slot swaps.
 * Supports .wav, .mp3, .flac, .ogg, .aif, .aiff and in-memory recordings.
 */
class SampleBufferCache : private juce::Thread
{
public:
    static SampleBufferCache& instance();

    /** Request async decode & optional publish into a SampleSlot. */
    void requestLoadAsync(const juce::String& filePath,
                          std::shared_ptr<SampleSlot> targetSlot = nullptr);

    /** Pre-warm RAM cache for a folder/list of audio files in background. */
    void prefetchFilesAsync(const juce::StringArray& filePaths);

    /** Register an in-memory recorded sample (e.g. from ● REC) and publish atomically. */
    const DecodedSample* storeRecordedSample(const juce::String& key,
                                             const juce::AudioBuffer<float>& sourceBuffer,
                                             double sampleRate,
                                             std::shared_ptr<SampleSlot> targetSlot = nullptr);

    /** Returns cached sample pointer if already decoded, or nullptr if pending/missing. */
    const DecodedSample* findCached(const juce::String& filePathOrKey) const;

    /** Returns true if a path was checked and the file does not exist on disk. */
    bool isFileMissing(const juce::String& filePath) const;

    /** Clears pending queue (used on shutdown). */
    void shutdownCache();

private:
    SampleBufferCache();
    ~SampleBufferCache() override;

    void run() override;
    std::shared_ptr<const DecodedSample> decodeFileOnWorker(const juce::String& filePath);
    static std::vector<float> buildWaveformPeaks(const juce::AudioBuffer<float>& buf, int numBins = 64);

    struct LoadRequest
    {
        juce::String filePath;
        std::weak_ptr<SampleSlot> targetSlot;
    };

    juce::AudioFormatManager formatManager;

    mutable std::mutex cacheMutex;
    std::unordered_map<juce::String, std::shared_ptr<const DecodedSample>> cacheByKey;
    std::vector<std::shared_ptr<const DecodedSample>> retiredSamples;
    std::unordered_map<juce::String, bool> missingFlags;

    std::mutex queueMutex;
    std::vector<LoadRequest> requestQueue;
    std::atomic<bool> shuttingDown { false };
};

} // namespace mimo::audio
