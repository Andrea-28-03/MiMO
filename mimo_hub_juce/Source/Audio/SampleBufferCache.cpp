#include "SampleBufferCache.h"
#include <algorithm>
#include <cmath>

namespace mimo::audio
{

SampleBufferCache& SampleBufferCache::instance()
{
    static SampleBufferCache inst;
    return inst;
}

SampleBufferCache::SampleBufferCache()
    : juce::Thread("MiMO-SampleDecoder")
{
    formatManager.registerBasicFormats();
    startThread(juce::Thread::Priority::normal);
}

SampleBufferCache::~SampleBufferCache()
{
    shutdownCache();
}

void SampleBufferCache::shutdownCache()
{
    shuttingDown.store(true, std::memory_order_release);
    signalThreadShouldExit();
    notify();
    stopThread(2500);
}

void SampleBufferCache::requestLoadAsync(const juce::String& filePath,
                                         std::shared_ptr<SampleSlot> targetSlot)
{
    const juce::String normalized = filePath.trim();
    if (normalized.isEmpty())
        return;

    // Fast path: already decoded in RAM -> atomic swap immediately
    if (const auto* cached = findCached(normalized))
    {
        if (targetSlot)
            targetSlot->publishSample(cached);
        return;
    }

    {
        std::lock_guard<std::mutex> lock(queueMutex);
        requestQueue.push_back({ normalized, targetSlot });
    }
    notify();
}

void SampleBufferCache::prefetchFilesAsync(const juce::StringArray& filePaths)
{
    bool added = false;
    {
        std::lock_guard<std::mutex> lock(queueMutex);
        for (const auto& path : filePaths)
        {
            const juce::String trimmed = path.trim();
            if (trimmed.isEmpty())
                continue;
            if (findCached(trimmed) == nullptr)
            {
                requestQueue.push_back({ trimmed, {} });
                added = true;
            }
        }
    }
    if (added)
        notify();
}

const DecodedSample* SampleBufferCache::storeRecordedSample(const juce::String& key,
                                                            const juce::AudioBuffer<float>& sourceBuffer,
                                                            double sampleRate,
                                                            std::shared_ptr<SampleSlot> targetSlot)
{
    auto sample = std::make_shared<DecodedSample>();
    sample->key = key;
    sample->filePath = key;
    sample->fileName = key.fromLastOccurrenceOf("/", false, false).fromLastOccurrenceOf("\\", false, false);
    if (sample->fileName.isEmpty())
        sample->fileName = "REC";
    sample->sampleRate = sampleRate > 0.0 ? sampleRate : 48000.0;
    sample->numChannels = sourceBuffer.getNumChannels();
    sample->numSamples = sourceBuffer.getNumSamples();
    sample->isMissing = false;
    sample->buffer.makeCopyOf(sourceBuffer);
    sample->waveformPeaks = buildWaveformPeaks(sample->buffer);

    const DecodedSample* rawPtr = sample.get();
    {
        std::lock_guard<std::mutex> lock(cacheMutex);
        auto it = cacheByKey.find(key);
        if (it != cacheByKey.end() && it->second != nullptr)
            retiredSamples.push_back(it->second);
        cacheByKey[key] = sample;
        missingFlags[key] = false;
    }

    if (targetSlot)
        targetSlot->publishSample(rawPtr);

    return rawPtr;
}

const DecodedSample* SampleBufferCache::findCached(const juce::String& filePathOrKey) const
{
    std::lock_guard<std::mutex> lock(cacheMutex);
    const auto it = cacheByKey.find(filePathOrKey);
    return (it != cacheByKey.end()) ? it->second.get() : nullptr;
}

bool SampleBufferCache::isFileMissing(const juce::String& filePath) const
{
    std::lock_guard<std::mutex> lock(cacheMutex);
    const auto it = missingFlags.find(filePath);
    return (it != missingFlags.end()) ? it->second : false;
}

void SampleBufferCache::run()
{
    while (!threadShouldExit() && !shuttingDown.load(std::memory_order_acquire))
    {
        LoadRequest req;
        bool hasReq = false;
        {
            std::lock_guard<std::mutex> lock(queueMutex);
            if (!requestQueue.empty())
            {
                req = std::move(requestQueue.front());
                requestQueue.erase(requestQueue.begin());
                hasReq = true;
            }
        }

        if (!hasReq)
        {
            wait(500);
            continue;
        }

        const DecodedSample* rawPtr = findCached(req.filePath);
        if (rawPtr == nullptr)
        {
            auto decoded = decodeFileOnWorker(req.filePath);
            if (decoded != nullptr)
            {
                std::lock_guard<std::mutex> lock(cacheMutex);
                auto it = cacheByKey.find(req.filePath);
                if (it != cacheByKey.end() && it->second != nullptr)
                    retiredSamples.push_back(it->second);
                cacheByKey[req.filePath] = decoded;
                missingFlags[req.filePath] = decoded->isMissing;
                rawPtr = decoded.get();
            }
        }

        if (rawPtr != nullptr)
        {
            if (auto slot = req.targetSlot.lock())
                slot->publishSample(rawPtr);
        }
    }
}

std::shared_ptr<const DecodedSample> SampleBufferCache::decodeFileOnWorker(const juce::String& filePath)
{
    const juce::File f(filePath);
    if (!f.existsAsFile())
    {
        auto missing = std::make_shared<DecodedSample>();
        missing->key = filePath;
        missing->filePath = filePath;
        missing->fileName = f.getFileName();
        missing->isMissing = true;
        return missing;
    }

    std::unique_ptr<juce::AudioFormatReader> reader(formatManager.createReaderFor(f));
    if (reader == nullptr || reader->lengthInSamples <= 0)
    {
        auto invalid = std::make_shared<DecodedSample>();
        invalid->key = filePath;
        invalid->filePath = filePath;
        invalid->fileName = f.getFileName();
        invalid->isMissing = true;
        return invalid;
    }

    // Cap single-file decode to 60 seconds at reader rate to protect RAM
    const juce::int64 maxSamples = static_cast<juce::int64>(std::max(1.0, reader->sampleRate) * 60.0);
    const int numSamples = static_cast<int>(std::min(reader->lengthInSamples, maxSamples));
    const int numCh = juce::jlimit(1, 2, static_cast<int>(reader->numChannels));

    auto sample = std::make_shared<DecodedSample>();
    sample->key = filePath;
    sample->filePath = filePath;
    sample->fileName = f.getFileName();
    sample->sampleRate = reader->sampleRate > 0.0 ? reader->sampleRate : 48000.0;
    sample->numChannels = numCh;
    sample->numSamples = numSamples;
    sample->isMissing = false;
    sample->buffer.setSize(numCh, numSamples, false, true, false);

    reader->read(&sample->buffer, 0, numSamples, 0, true, numCh > 1);
    sample->waveformPeaks = buildWaveformPeaks(sample->buffer);
    return sample;
}

std::vector<float> SampleBufferCache::buildWaveformPeaks(const juce::AudioBuffer<float>& buf, int numBins)
{
    std::vector<float> peaks(static_cast<size_t>(std::max(1, numBins)), 0.0f);
    const int total = buf.getNumSamples();
    const int chs = buf.getNumChannels();
    if (total <= 0 || chs <= 0 || numBins <= 0)
        return peaks;

    const int step = std::max(1, total / numBins);
    float globalMax = 0.0001f;
    for (int b = 0; b < numBins; ++b)
    {
        const int start = b * step;
        const int end = std::min(total, start + step);
        float binPeak = 0.0f;
        for (int c = 0; c < chs; ++c)
        {
            const float* ptr = buf.getReadPointer(c);
            for (int i = start; i < end; ++i)
                binPeak = std::max(binPeak, std::abs(ptr[i]));
        }
        peaks[static_cast<size_t>(b)] = binPeak;
        globalMax = std::max(globalMax, binPeak);
    }

    if (globalMax > 0.0001f)
    {
        for (float& p : peaks)
            p = juce::jlimit(0.0f, 1.0f, p / globalMax);
    }
    return peaks;
}

} // namespace mimo::audio
