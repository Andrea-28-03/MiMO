#include "SamplerSuiteVoices.h"
#include <algorithm>
#include <cmath>

namespace mimo::dsp
{

// =============================================================================
// SamplePadRackVoice (4-8 Pad per Piezo P1 & MIDI)
// =============================================================================
SamplePadRackVoice::SamplePadRackVoice()
{
    for (auto& p : pads)
        p.slot = std::make_shared<mimo::audio::SampleSlot>();
}

void SamplePadRackVoice::reset(double sampleRate)
{
    hostSampleRate = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    for (auto& p : pads)
        p.active = false;
}

void SamplePadRackVoice::setPadPath(int padIdx, const juce::String& path)
{
    if (padIdx < 0 || padIdx >= kMaxPads)
        return;
    auto& p = pads[static_cast<size_t>(padIdx)];
    const juce::String trimmed = path.trim();
    if (trimmed == p.path)
        return;
    p.path = trimmed;
    if (trimmed.isEmpty())
        p.slot->clear();
    else if (const auto* cached = mimo::audio::SampleBufferCache::instance().findCached(trimmed))
        p.slot->publishSample(cached);
    else
        mimo::audio::SampleBufferCache::instance().requestLoadAsync(trimmed, p.slot);
}

void SamplePadRackVoice::setPadMix(int padIdx, float volume, float pitchSemitones) noexcept
{
    if (padIdx < 0 || padIdx >= kMaxPads)
        return;
    auto& p = pads[static_cast<size_t>(padIdx)];
    p.volume.store(juce::jlimit(0.0f, 1.5f, volume), std::memory_order_relaxed);
    p.pitchSt.store(juce::jlimit(-24.0f, 24.0f, pitchSemitones), std::memory_order_relaxed);
}

void SamplePadRackVoice::setParameter(const juce::String& paramKey, float normalizedValue)
{
    const float n = juce::jlimit(0.0f, 1.0f, normalizedValue);
    if (paramKey == "vol" || paramKey == "volume")
        masterGain.store(n * 1.5f, std::memory_order_relaxed);
    else if (paramKey.startsWith("pad_vol_"))
    {
        const int idx = paramKey.fromFirstOccurrenceOf("pad_vol_", false, false).getIntValue();
        if (idx >= 0 && idx < kMaxPads)
            pads[static_cast<size_t>(idx)].volume.store(n * 1.5f, std::memory_order_relaxed);
    }
    else if (paramKey.startsWith("pad_pitch_"))
    {
        const int idx = paramKey.fromFirstOccurrenceOf("pad_pitch_", false, false).getIntValue();
        if (idx >= 0 && idx < kMaxPads)
            pads[static_cast<size_t>(idx)].pitchSt.store(-24.0f + n * 48.0f, std::memory_order_relaxed);
    }
}

void SamplePadRackVoice::trigger(int voiceIndex, float velocity)
{
    const int count = activePadCount.load(std::memory_order_relaxed);
    const int padIdx = juce::jlimit(0, count - 1, std::abs(voiceIndex) % std::max(1, count));
    auto& p = pads[static_cast<size_t>(padIdx)];
    const auto* sample = p.slot->getActiveSample();
    if (sample == nullptr || sample->isMissing || sample->numSamples <= 1)
        return;

    const double srRatio = sample->sampleRate / std::max(1000.0, hostSampleRate);
    const float st = p.pitchSt.load(std::memory_order_relaxed);
    p.readPos = 0.0;
    p.rateRatio = srRatio * std::pow(2.0, static_cast<double>(st) / 12.0);
    p.velocity = juce::jlimit(0.05f, 1.0f, velocity);
    p.active = true;
}

void SamplePadRackVoice::triggerMidiNote(int midiNote, float velocity) noexcept
{
    const int count = activePadCount.load(std::memory_order_relaxed);
    const int padIdx = (midiNote >= 36 && midiNote < 36 + count) ? (midiNote - 36) : (std::abs(midiNote) % std::max(1, count));
    trigger(padIdx, velocity);
}

void SamplePadRackVoice::processBlock(float* left, float* right, int numSamples)
{
    if (left == nullptr || right == nullptr || numSamples <= 0)
        return;

    const float master = masterGain.load(std::memory_order_relaxed);
    for (auto& p : pads)
    {
        if (!p.active)
            continue;
        const auto* sample = p.slot->getActiveSample();
        if (sample == nullptr || sample->isMissing || sample->numSamples <= 1 || sample->numChannels <= 0)
        {
            p.active = false;
            continue;
        }

        const float* ch0 = sample->buffer.getReadPointer(0);
        const float* ch1 = (sample->numChannels > 1) ? sample->buffer.getReadPointer(1) : ch0;
        const float amp = p.volume.load(std::memory_order_relaxed) * p.velocity * master;
        const int maxIdx = sample->numSamples - 2;

        for (int i = 0; i < numSamples; ++i)
        {
            if (p.readPos >= static_cast<double>(sample->numSamples - 1))
            {
                p.active = false;
                break;
            }
            const int idx0 = juce::jlimit(0, maxIdx, static_cast<int>(p.readPos));
            const float frac = static_cast<float>(p.readPos - static_cast<double>(idx0));
            left[i]  += (ch0[idx0] + frac * (ch0[idx0 + 1] - ch0[idx0])) * amp;
            right[i] += (ch1[idx0] + frac * (ch1[idx0 + 1] - ch1[idx0])) * amp;
            p.readPos += p.rateRatio;
        }
    }
}

// =============================================================================
// BeatSlicerVoice (4-16 fette sincronizzate al BPM)
// =============================================================================
BeatSlicerVoice::BeatSlicerVoice()
    : sampleSlot(std::make_shared<mimo::audio::SampleSlot>())
{
}

void BeatSlicerVoice::reset(double sampleRate)
{
    hostSampleRate = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    active = false;
    autoStepCursor = 0;
}

void BeatSlicerVoice::setSamplePath(const juce::String& path)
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

void BeatSlicerVoice::setParameter(const juce::String& paramKey, float normalizedValue)
{
    const float n = juce::jlimit(0.0f, 1.0f, normalizedValue);
    if (paramKey == "vol" || paramKey == "volume")
        gainParam.store(n * 1.5f, std::memory_order_relaxed);
    else if (paramKey == "pitch")
        pitchSt.store(-12.0f + n * 24.0f, std::memory_order_relaxed);
    else if (paramKey == "slice_idx")
    {
        const int sc = sliceCount.load(std::memory_order_relaxed);
        selectedSlice.store(juce::jlimit(0, sc - 1, static_cast<int>(std::floor(n * static_cast<float>(sc)))), std::memory_order_relaxed);
    }
    else if (paramKey == "bpm")
        bpmParam.store(30.0f + n * 270.0f, std::memory_order_relaxed);
}

void BeatSlicerVoice::triggerSlice(int sliceIdx, float vel) noexcept
{
    const auto* sample = sampleSlot->getActiveSample();
    if (sample == nullptr || sample->isMissing || sample->numSamples <= 16)
        return;

    const int sc = std::max(1, sliceCount.load(std::memory_order_relaxed));
    const int idx = ((sliceIdx % sc) + sc) % sc;
    const double sliceLen = static_cast<double>(sample->numSamples) / static_cast<double>(sc);
    readPos = static_cast<double>(idx) * sliceLen;
    sliceEndPos = std::min(static_cast<double>(sample->numSamples - 1), readPos + sliceLen);

    const double srRatio = sample->sampleRate / std::max(1000.0, hostSampleRate);
    const double bpmRatio = static_cast<double>(bpmParam.load(std::memory_order_relaxed)) / 120.0;
    const float st = pitchSt.load(std::memory_order_relaxed);
    rateRatio = srRatio * bpmRatio * std::pow(2.0, static_cast<double>(st) / 12.0);
    env = 1.0f;
    velocity = juce::jlimit(0.05f, 1.0f, vel);
    active = true;
}

void BeatSlicerVoice::trigger(int voiceIndex, float vel)
{
    const int sc = std::max(1, sliceCount.load(std::memory_order_relaxed));
    const int idx = (voiceIndex >= 0) ? ((selectedSlice.load(std::memory_order_relaxed) + autoStepCursor++) % sc) : 0;
    triggerSlice(idx, vel);
}

void BeatSlicerVoice::triggerMidiNote(int midiNote, float vel) noexcept
{
    triggerSlice(midiNote, vel);
}

void BeatSlicerVoice::processBlock(float* left, float* right, int numSamples)
{
    if (!active || left == nullptr || right == nullptr || numSamples <= 0)
        return;

    const auto* sample = sampleSlot->getActiveSample();
    if (sample == nullptr || sample->isMissing || sample->numSamples <= 2)
    {
        active = false;
        return;
    }

    const float* ch0 = sample->buffer.getReadPointer(0);
    const float* ch1 = (sample->numChannels > 1) ? sample->buffer.getReadPointer(1) : ch0;
    const float gain = gainParam.load(std::memory_order_relaxed);
    const int maxIdx = sample->numSamples - 2;

    for (int i = 0; i < numSamples; ++i)
    {
        if (readPos >= sliceEndPos)
        {
            active = false;
            break;
        }
        const int idx0 = juce::jlimit(0, maxIdx, static_cast<int>(readPos));
        const float frac = static_cast<float>(readPos - static_cast<double>(idx0));
        const float fade = (sliceEndPos - readPos < 160.0) ? static_cast<float>(std::max(0.0, (sliceEndPos - readPos) / 160.0)) : 1.0f;
        const float amp = env * fade * velocity * gain;
        left[i]  += (ch0[idx0] + frac * (ch0[idx0 + 1] - ch0[idx0])) * amp;
        right[i] += (ch1[idx0] + frac * (ch1[idx0 + 1] - ch1[idx0])) * amp;
        readPos += rateRatio;
    }
}

// =============================================================================
// GranularCloudVoice (3D Position, Density, Grain Size, Freeze)
// =============================================================================
GranularCloudVoice::GranularCloudVoice()
    : sampleSlot(std::make_shared<mimo::audio::SampleSlot>())
{
}

void GranularCloudVoice::reset(double sampleRate)
{
    hostSampleRate = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    for (auto& g : grains)
        g.active = false;
    spawnCounter = 0.0;
}

void GranularCloudVoice::setSamplePath(const juce::String& path)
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

void GranularCloudVoice::setParameter(const juce::String& paramKey, float normalizedValue)
{
    const float n = juce::jlimit(0.0f, 1.0f, normalizedValue);
    if (paramKey == "vol" || paramKey == "volume")
        gainParam.store(n * 1.5f, std::memory_order_relaxed);
    else if (paramKey == "pos" || paramKey == "position")
        positionNorm.store(n, std::memory_order_relaxed);
    else if (paramKey == "density")
        densityNorm.store(n, std::memory_order_relaxed);
    else if (paramKey == "grain_size" || paramKey == "size")
        grainSizeNorm.store(n, std::memory_order_relaxed);
    else if (paramKey == "pitch")
        pitchSt.store(-24.0f + n * 48.0f, std::memory_order_relaxed);
    else if (paramKey == "freeze")
        freezeFlag.store(n >= 0.5f, std::memory_order_relaxed);
}

void GranularCloudVoice::trigger(int /*voiceIndex*/, float /*velocity*/)
{
    gateActive.store(true, std::memory_order_relaxed);
}

void GranularCloudVoice::triggerMidiNote(int midiNote, float /*velocity*/) noexcept
{
    pitchSt.store(static_cast<float>(midiNote - 60), std::memory_order_relaxed);
    gateActive.store(true, std::memory_order_relaxed);
}

void GranularCloudVoice::noteOff()
{
    if (!freezeFlag.load(std::memory_order_relaxed))
        gateActive.store(false, std::memory_order_relaxed);
}

void GranularCloudVoice::processBlock(float* left, float* right, int numSamples)
{
    if (left == nullptr || right == nullptr || numSamples <= 0)
        return;

    const auto* sample = sampleSlot->getActiveSample();
    if (sample == nullptr || sample->isMissing || sample->numSamples <= 64)
        return;

    const bool frozen = freezeFlag.load(std::memory_order_relaxed);
    const bool allowSpawn = frozen || gateActive.load(std::memory_order_relaxed);
    const float posN = positionNorm.load(std::memory_order_relaxed);
    const float densN = densityNorm.load(std::memory_order_relaxed);
    const float sizeN = grainSizeNorm.load(std::memory_order_relaxed);
    const float st = pitchSt.load(std::memory_order_relaxed);
    const float gain = gainParam.load(std::memory_order_relaxed) * 0.42f;

    const int grainLen = juce::jlimit(256, 16384, static_cast<int>((0.025f + sizeN * 0.24f) * static_cast<float>(hostSampleRate)));
    const double spawnPeriod = std::max(120.0, static_cast<double>(grainLen) * (1.2 - 0.92 * static_cast<double>(densN)));
    const double srRatio = (sample->sampleRate / std::max(1000.0, hostSampleRate)) * std::pow(2.0, static_cast<double>(st) / 12.0);

    const float* ch0 = sample->buffer.getReadPointer(0);
    const float* ch1 = (sample->numChannels > 1) ? sample->buffer.getReadPointer(1) : ch0;
    const int maxIdx = sample->numSamples - 2;

    for (int i = 0; i < numSamples; ++i)
    {
        if (allowSpawn)
        {
            spawnCounter += 1.0;
            if (spawnCounter >= spawnPeriod)
            {
                spawnCounter = 0.0;
                for (auto& g : grains)
                {
                    if (!g.active)
                    {
                        rngState = rngState * 1664525u + 1013904223u;
                        const float jitter = frozen ? 0.0f : (static_cast<float>((rngState >> 16) & 0xFF) / 255.0f - 0.5f) * 0.05f;
                        const float startN = juce::jlimit(0.0f, 0.96f, posN + jitter);
                        g.readPos = static_cast<double>(startN) * static_cast<double>(sample->numSamples - 1);
                        g.rateRatio = srRatio;
                        g.age = 0;
                        g.length = grainLen;
                        g.pan = 0.2f + 0.6f * (static_cast<float>((rngState >> 8) & 0xFF) / 255.0f);
                        g.active = true;
                        break;
                    }
                }
            }
        }

        float sumL = 0.0f;
        float sumR = 0.0f;
        for (auto& g : grains)
        {
            if (!g.active)
                continue;
            if (g.age >= g.length || g.readPos >= static_cast<double>(maxIdx))
            {
                g.active = false;
                continue;
            }
            const float phase = static_cast<float>(g.age) / static_cast<float>(g.length);
            const float win = 0.5f * (1.0f - std::cos(6.2831853f * phase));
            const int idx0 = juce::jlimit(0, maxIdx, static_cast<int>(g.readPos));
            const float frac = static_cast<float>(g.readPos - static_cast<double>(idx0));
            const float sL = ch0[idx0] + frac * (ch0[idx0 + 1] - ch0[idx0]);
            const float sR = ch1[idx0] + frac * (ch1[idx0 + 1] - ch1[idx0]);
            sumL += sL * win * (1.0f - 0.35f * g.pan);
            sumR += sR * win * (0.65f + 0.35f * g.pan);
            g.readPos += g.rateRatio;
            g.age++;
        }

        left[i]  += sumL * gain;
        right[i] += sumR * gain;
    }
}

} // namespace mimo::dsp
