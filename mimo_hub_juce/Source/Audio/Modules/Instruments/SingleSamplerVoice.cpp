#include "SingleSamplerVoice.h"
#include <algorithm>
#include <cmath>

namespace mimo::dsp
{

SingleSamplerVoice::SingleSamplerVoice()
    : sampleSlot(std::make_shared<mimo::audio::SampleSlot>())
{
}

void SingleSamplerVoice::reset(double sampleRate)
{
    hostSampleRate = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    for (auto& v : voices)
        v.active = false;
}

void SingleSamplerVoice::setSamplePath(const juce::String& path)
{
    const juce::String trimmed = path.trim();
    if (trimmed == currentPath)
        return;
    currentPath = trimmed;
    if (trimmed.isEmpty())
        sampleSlot->clear();
    else
        mimo::audio::SampleBufferCache::instance().requestLoadAsync(trimmed, sampleSlot);
}

juce::String SingleSamplerVoice::getSamplePath() const
{
    return currentPath;
}

void SingleSamplerVoice::setSamplerFlags(int mode, bool reverse, bool loop) noexcept
{
    samplerMode.store(juce::jlimit(0, 1, mode), std::memory_order_relaxed);
    reverseFlag.store(reverse, std::memory_order_relaxed);
    loopFlag.store(loop, std::memory_order_relaxed);
}

void SingleSamplerVoice::setFolderSamplePaths(const juce::StringArray& paths)
{
    std::vector<std::shared_ptr<mimo::audio::SampleSlot>> slots;
    slots.reserve(static_cast<size_t>(paths.size()));
    for (const auto& p : paths)
    {
        auto slot = std::make_shared<mimo::audio::SampleSlot>();
        mimo::audio::SampleBufferCache::instance().requestLoadAsync(p, slot);
        slots.push_back(std::move(slot));
    }
    folderSlots = std::move(slots);
    const int cnt = static_cast<int>(folderSlots.size());
    folderSlotCount.store(cnt, std::memory_order_release);
    if (cnt > 0 && activeFolderIdx.load(std::memory_order_acquire) < 0)
        activeFolderIdx.store(0, std::memory_order_release);
    else if (cnt == 0)
        activeFolderIdx.store(-1, std::memory_order_release);
}

void SingleSamplerVoice::setParameter(const juce::String& paramKey, float normalizedValue)
{
    const float n = juce::jlimit(0.0f, 1.0f, normalizedValue);
    if (paramKey == "vol" || paramKey == "volume")
        gainParam.store(n * 1.5f, std::memory_order_relaxed);
    else if (paramKey == "pitch" || paramKey == "tune")
        pitchSemitones.store(-24.0f + n * 48.0f, std::memory_order_relaxed);
    else if (paramKey == "decay")
        decaySeconds.store(0.03f + n * n * 4.5f, std::memory_order_relaxed);
    else if (paramKey == "start")
        startNorm.store(std::min(0.95f, n), std::memory_order_relaxed);
    else if (paramKey == "end")
        endNorm.store(std::max(0.05f, n), std::memory_order_relaxed);
    else if (paramKey == "mode")
        samplerMode.store(n >= 0.5f ? 1 : 0, std::memory_order_relaxed);
    else if (paramKey == "reverse")
        reverseFlag.store(n >= 0.5f, std::memory_order_relaxed);
    else if (paramKey == "loop")
        loopFlag.store(n >= 0.5f, std::memory_order_relaxed);
    else if (paramKey == "sample_idx")
    {
        const int cnt = folderSlotCount.load(std::memory_order_acquire);
        if (cnt > 0)
        {
            const int idx = juce::jlimit(0, cnt - 1, static_cast<int>(std::floor(n * static_cast<float>(cnt))));
            activeFolderIdx.store(idx, std::memory_order_release);
        }
    }
}

void SingleSamplerVoice::trigger(int /*voiceIndex*/, float velocity)
{
    startVoice(60, velocity);
}

void SingleSamplerVoice::triggerMidiNote(int midiNote, float velocity) noexcept
{
    startVoice(juce::jlimit(0, 127, midiNote), velocity);
}

void SingleSamplerVoice::releaseMidiNote(int midiNote) noexcept
{
    if (samplerMode.load(std::memory_order_relaxed) == 0)
        return; // One-Shot ignores noteOff
    for (auto& v : voices)
    {
        if (v.active && v.midiNote == midiNote)
            v.releasing = true;
    }
}

void SingleSamplerVoice::noteOff()
{
    if (samplerMode.load(std::memory_order_relaxed) == 0)
        return;
    for (auto& v : voices)
        if (v.active)
            v.releasing = true;
}

void SingleSamplerVoice::startVoice(int midiNote, float velocity) noexcept
{
    const int fIdx = activeFolderIdx.load(std::memory_order_acquire);
    const int fCnt = folderSlotCount.load(std::memory_order_acquire);
    const mimo::audio::DecodedSample* sample = nullptr;
    if (fIdx >= 0 && fIdx < fCnt && fIdx < static_cast<int>(folderSlots.size()))
        sample = folderSlots[static_cast<size_t>(fIdx)]->getActiveSample();
    if (sample == nullptr)
        sample = sampleSlot->getActiveSample();
    if (sample == nullptr || sample->isMissing || sample->numSamples <= 1)
        return;

    int chosen = -1;
    for (int i = 0; i < kMaxVoices; ++i)
    {
        if (!voices[static_cast<size_t>(i)].active)
        {
            chosen = i;
            break;
        }
    }
    if (chosen < 0)
    {
        chosen = nextStealIdx;
        nextStealIdx = (nextStealIdx + 1) % kMaxVoices;
    }

    const int mode = samplerMode.load(std::memory_order_relaxed);
    const bool rev = reverseFlag.load(std::memory_order_relaxed);
    const float sNorm = juce::jlimit(0.0f, 0.95f, startNorm.load(std::memory_order_relaxed));
    const float eNorm = std::max(sNorm + 0.02f, juce::jlimit(0.05f, 1.0f, endNorm.load(std::memory_order_relaxed)));

    const double startSample = static_cast<double>(sNorm) * static_cast<double>(sample->numSamples - 1);
    const double endSample   = static_cast<double>(eNorm) * static_cast<double>(sample->numSamples - 1);

    const float noteOffset = (mode == 1) ? static_cast<float>(midiNote - 60) : 0.0f;
    const float st = pitchSemitones.load(std::memory_order_relaxed) + noteOffset;
    const double srRatio = sample->sampleRate / std::max(1000.0, hostSampleRate);

    auto& v = voices[static_cast<size_t>(chosen)];
    v.active = true;
    v.releasing = (mode == 0); // One-Shot decays naturally if decay < sample length? Wait: only decay on release or end!
    v.releasing = false;
    v.midiNote = midiNote;
    v.readPos = rev ? endSample : startSample;
    v.rateRatio = srRatio * std::pow(2.0, static_cast<double>(st) / 12.0);
    v.env = 1.0f;
    v.velocity = juce::jlimit(0.05f, 1.0f, velocity);
}

void SingleSamplerVoice::processBlock(float* left, float* right, int numSamples)
{
    if (left == nullptr || right == nullptr || numSamples <= 0)
        return;

    const int fIdx = activeFolderIdx.load(std::memory_order_acquire);
    const int fCnt = folderSlotCount.load(std::memory_order_acquire);
    const mimo::audio::DecodedSample* sample = nullptr;
    if (fIdx >= 0 && fIdx < fCnt && fIdx < static_cast<int>(folderSlots.size()))
        sample = folderSlots[static_cast<size_t>(fIdx)]->getActiveSample();
    if (sample == nullptr)
        sample = sampleSlot->getActiveSample();
    if (sample == nullptr || sample->isMissing || sample->numSamples <= 1 || sample->numChannels <= 0)
        return;

    const bool rev = reverseFlag.load(std::memory_order_relaxed);
    const bool loop = loopFlag.load(std::memory_order_relaxed);
    const float sNorm = juce::jlimit(0.0f, 0.95f, startNorm.load(std::memory_order_relaxed));
    const float eNorm = std::max(sNorm + 0.02f, juce::jlimit(0.05f, 1.0f, endNorm.load(std::memory_order_relaxed)));
    const double minPos = static_cast<double>(sNorm) * static_cast<double>(sample->numSamples - 1);
    const double maxPos = static_cast<double>(eNorm) * static_cast<double>(sample->numSamples - 1);
    const float gain = gainParam.load(std::memory_order_relaxed);

    const float decSec = std::max(0.02f, decaySeconds.load(std::memory_order_relaxed));
    const float releaseCoeff = std::exp(-1.0f / (decSec * static_cast<float>(hostSampleRate)));

    const float* ch0 = sample->buffer.getReadPointer(0);
    const float* ch1 = (sample->numChannels > 1) ? sample->buffer.getReadPointer(1) : ch0;

    for (auto& v : voices)
    {
        if (!v.active)
            continue;

        for (int i = 0; i < numSamples; ++i)
        {
            if (v.readPos < minPos || v.readPos > maxPos)
            {
                if (loop)
                    v.readPos = rev ? maxPos : minPos;
                else
                {
                    v.active = false;
                    break;
                }
            }

            const int idx0 = juce::jlimit(0, sample->numSamples - 2, static_cast<int>(v.readPos));
            const float frac = static_cast<float>(v.readPos - static_cast<double>(idx0));
            const float sL = ch0[idx0] + frac * (ch0[idx0 + 1] - ch0[idx0]);
            const float sR = ch1[idx0] + frac * (ch1[idx0 + 1] - ch1[idx0]);

            const float amp = v.env * v.velocity * gain;
            left[i]  += sL * amp;
            right[i] += sR * amp;

            v.readPos += rev ? -v.rateRatio : v.rateRatio;

            if (v.releasing)
            {
                v.env *= releaseCoeff;
                if (v.env < 0.0005f)
                {
                    v.active = false;
                    break;
                }
            }
        }
    }
}

} // namespace mimo::dsp
