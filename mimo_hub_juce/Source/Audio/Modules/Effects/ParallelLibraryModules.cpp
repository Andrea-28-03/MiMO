#include "ParallelLibraryModules.h"
#include <algorithm>
#include <cmath>

namespace mimo::dsp
{

// =============================================================================
// MidiGroovePlayerNode
// =============================================================================
void MidiGroovePlayerNode::reset(double sampleRate)
{
    hostSampleRate = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    sampleCursor = 0.0;
    stepIndex = 0;
}

void MidiGroovePlayerNode::setParameter(const juce::String& paramKey, float normalizedValue)
{
    const float n = juce::jlimit(0.0f, 1.0f, normalizedValue);
    if (paramKey == "bpm")
        bpm.store(30.0f + n * 270.0f, std::memory_order_relaxed);
    else if (paramKey == "pattern_idx")
    {
        const int cnt = patternCount.load(std::memory_order_acquire);
        if (cnt > 0)
            patternIdx.store(juce::jlimit(0, cnt - 1, static_cast<int>(std::floor(n * static_cast<float>(cnt)))), std::memory_order_release);
    }
}

void MidiGroovePlayerNode::setMidiPatternPaths(const juce::StringArray& paths)
{
    std::vector<std::array<int, 16>> built;
    built.reserve(static_cast<size_t>(paths.size()));

    for (const auto& p : paths)
    {
        std::array<int, 16> steps { 60, 62, 64, 67, 60, 64, 67, 72, 60, 62, 64, 67, 69, 67, 64, 62 };
        const juce::File f(p);
        if (f.existsAsFile())
        {
            juce::FileInputStream fis(f);
            juce::MidiFile mf;
            if (fis.openedOk() && mf.readFrom(fis) && mf.getNumTracks() > 0)
            {
                const auto* track = mf.getTrack(0);
                int fillIdx = 0;
                for (int e = 0; e < track->getNumEvents() && fillIdx < 16; ++e)
                {
                    const auto& msg = track->getEventPointer(e)->message;
                    if (msg.isNoteOn())
                        steps[static_cast<size_t>(fillIdx++)] = msg.getNoteNumber();
                }
            }
        }
        built.push_back(steps);
    }

    cachedStepNotes = std::move(built);
    patternCount.store(static_cast<int>(cachedStepNotes.size()), std::memory_order_release);
}

void MidiGroovePlayerNode::processBlock(float* /*left*/, float* /*right*/, int numSamples)
{
    if (numSamples <= 0 || !transportRunning.load(std::memory_order_acquire) || isSequencerClockSuppressed())
        return;

    static constexpr std::array<int, 16> kDefaultGroove = {
        60, 64, 67, 71, 60, 64, 67, 72,
        62, 65, 69, 72, 67, 71, 74, 72
    };

    const float curBpm = std::max(30.0f, bpm.load(std::memory_order_relaxed));
    const double samplesPer16th = (60.0 / static_cast<double>(curBpm) / 4.0) * hostSampleRate;
    sampleCursor += static_cast<double>(numSamples);
    while (sampleCursor >= samplesPer16th)
    {
        sampleCursor -= samplesPer16th;
        stepIndex = (stepIndex + 1) % 16;
        const int pCnt = patternCount.load(std::memory_order_acquire);
        const int pIdx = patternIdx.load(std::memory_order_acquire);
        int note = kDefaultGroove[static_cast<size_t>(stepIndex)];
        if (pCnt > 0 && pIdx >= 0 && pIdx < pCnt && pIdx < static_cast<int>(cachedStepNotes.size()))
            note = cachedStepNotes[static_cast<size_t>(pIdx)][static_cast<size_t>(stepIndex)];
        currentMidiNote.store(note, std::memory_order_release);
        pendingStepTrigger.store(true, std::memory_order_release);
    }
}

// =============================================================================
// SpaceIrConvolverNode
// =============================================================================
void SpaceIrConvolverNode::reset(double sampleRate)
{
    hostSampleRate = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    juce::dsp::ProcessSpec spec;
    spec.sampleRate = hostSampleRate;
    spec.maximumBlockSize = 2048;
    spec.numChannels = 2;
    convolution.prepare(spec);
    prepared = true;
}

void SpaceIrConvolverNode::setIrPaths(const juce::StringArray& paths)
{
    irPaths = paths;
    const int idx = selectedIrIdx.load(std::memory_order_acquire);
    if (idx >= 0 && idx < irPaths.size())
        setActiveIrPath(irPaths[idx]);
}

void SpaceIrConvolverNode::setActiveIrPath(const juce::String& path)
{
    const juce::String trimmed = path.trim();
    if (trimmed.isEmpty() || trimmed == loadedIrPath)
        return;
    const juce::File f(trimmed);
    if (!f.existsAsFile())
        return;
    loadedIrPath = trimmed;
    convolution.loadImpulseResponse(f,
                                    juce::dsp::Convolution::Stereo::yes,
                                    juce::dsp::Convolution::Trim::yes,
                                    0);
}

void SpaceIrConvolverNode::setParameter(const juce::String& paramKey, float normalizedValue)
{
    const float n = juce::jlimit(0.0f, 1.0f, normalizedValue);
    if (paramKey == "vol" || paramKey == "volume")
        gainParam.store(n * 1.5f, std::memory_order_relaxed);
    else if (paramKey == "mix" || paramKey == "drywet")
        mixParam.store(n, std::memory_order_relaxed);
    else if (paramKey == "ir_idx" && !irPaths.isEmpty())
    {
        const int idx = juce::jlimit(0, irPaths.size() - 1, static_cast<int>(std::floor(n * static_cast<float>(irPaths.size()))));
        if (idx != selectedIrIdx.load(std::memory_order_acquire))
        {
            selectedIrIdx.store(idx, std::memory_order_release);
            setActiveIrPath(irPaths[idx]);
        }
    }
}

void SpaceIrConvolverNode::processBlock(float* left, float* right, int numSamples)
{
    if (!prepared || left == nullptr || right == nullptr || numSamples <= 0 || numSamples > 2048)
        return;

    for (int i = 0; i < numSamples; ++i)
    {
        dryL[static_cast<size_t>(i)] = left[i];
        dryR[static_cast<size_t>(i)] = right[i];
    }

    float* chans[2] = { left, right };
    juce::dsp::AudioBlock<float> block(chans, 2, static_cast<size_t>(numSamples));
    juce::dsp::ProcessContextReplacing<float> ctx(block);
    convolution.process(ctx);

    const float mix = mixParam.load(std::memory_order_relaxed);
    const float gain = gainParam.load(std::memory_order_relaxed);
    for (int i = 0; i < numSamples; ++i)
    {
        left[i]  = (dryL[static_cast<size_t>(i)] * (1.0f - mix) + left[i]  * mix) * gain;
        right[i] = (dryR[static_cast<size_t>(i)] * (1.0f - mix) + right[i] * mix) * gain;
    }
}

// =============================================================================
// WavetableMorphSynthVoice
// =============================================================================
WavetableMorphSynthVoice::WavetableMorphSynthVoice()
    : wtSlot(std::make_shared<mimo::audio::SampleSlot>())
{
}

void WavetableMorphSynthVoice::reset(double sampleRate)
{
    hostSampleRate = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    for (auto& v : voices)
        v.active = false;
}

void WavetableMorphSynthVoice::setWavetablePath(const juce::String& path)
{
    const juce::String trimmed = path.trim();
    if (trimmed == currentPath)
        return;
    currentPath = trimmed;
    if (trimmed.isEmpty())
        wtSlot->clear();
    else
        mimo::audio::SampleBufferCache::instance().requestLoadAsync(trimmed, wtSlot);
}

void WavetableMorphSynthVoice::setParameter(const juce::String& paramKey, float normalizedValue)
{
    const float n = juce::jlimit(0.0f, 1.0f, normalizedValue);
    if (paramKey == "vol" || paramKey == "volume")
        gainParam.store(n * 1.5f, std::memory_order_relaxed);
    else if (paramKey == "morph")
        morphNorm.store(n, std::memory_order_relaxed);
    else if (paramKey == "cutoff")
        cutoffHz.store(120.0f * std::pow(12000.0f / 120.0f, n), std::memory_order_relaxed);
    else if (paramKey == "decay")
        decaySec.store(0.04f + n * n * 4.0f, std::memory_order_relaxed);
}

void WavetableMorphSynthVoice::trigger(int /*voiceIndex*/, float velocity)
{
    triggerMidiNote(60, velocity);
}

void WavetableMorphSynthVoice::triggerMidiNote(int midiNote, float velocity) noexcept
{
    int chosen = -1;
    for (int i = 0; i < kMaxVoices; ++i)
        if (!voices[static_cast<size_t>(i)].active) { chosen = i; break; }
    if (chosen < 0)
    {
        chosen = nextSteal;
        nextSteal = (nextSteal + 1) % kMaxVoices;
    }

    const double freq = 440.0 * std::pow(2.0, (static_cast<double>(midiNote) - 69.0) / 12.0);
    auto& v = voices[static_cast<size_t>(chosen)];
    v.active = true;
    v.releasing = false;
    v.midiNote = midiNote;
    v.phase = 0.0;
    v.phaseInc = freq / std::max(1000.0, hostSampleRate);
    v.env = 1.0f;
    v.velocity = juce::jlimit(0.05f, 1.0f, velocity);
}

void WavetableMorphSynthVoice::releaseMidiNote(int midiNote) noexcept
{
    for (auto& v : voices)
        if (v.active && v.midiNote == midiNote)
            v.releasing = true;
}

void WavetableMorphSynthVoice::noteOff()
{
    for (auto& v : voices)
        if (v.active)
            v.releasing = true;
}

void WavetableMorphSynthVoice::processBlock(float* left, float* right, int numSamples)
{
    if (left == nullptr || right == nullptr || numSamples <= 0)
        return;

    const auto* wt = wtSlot->getActiveSample();
    const float morph = morphNorm.load(std::memory_order_relaxed);
    const float gain = gainParam.load(std::memory_order_relaxed) * 0.35f;
    const float fc = juce::jlimit(80.0f, 16000.0f, cutoffHz.load(std::memory_order_relaxed));
    const float lpAlpha = 1.0f - std::exp(-6.2831853f * fc / static_cast<float>(hostSampleRate));
    const float dec = std::max(0.03f, decaySec.load(std::memory_order_relaxed));
    const float relCoeff = std::exp(-1.0f / (dec * static_cast<float>(hostSampleRate)));

    const int tableLen = 2048;
    const int numFrames = (wt != nullptr && !wt->isMissing && wt->numSamples >= tableLen)
        ? std::max(1, wt->numSamples / tableLen) : 1;
    const float framePos = morph * static_cast<float>(std::max(0, numFrames - 1));
    const int fA = juce::jlimit(0, numFrames - 1, static_cast<int>(framePos));
    const int fB = juce::jlimit(0, numFrames - 1, fA + 1);
    const float fFrac = framePos - static_cast<float>(fA);

    for (auto& v : voices)
    {
        if (!v.active)
            continue;

        for (int i = 0; i < numSamples; ++i)
        {
            float osc = 0.0f;
            if (wt != nullptr && !wt->isMissing && wt->numSamples >= tableLen)
            {
                const float* ptr = wt->buffer.getReadPointer(0);
                const int idxInFrame = juce::jlimit(0, tableLen - 1, static_cast<int>(v.phase * static_cast<double>(tableLen)));
                const float sA = ptr[fA * tableLen + idxInFrame];
                const float sB = ptr[fB * tableLen + idxInFrame];
                osc = sA + fFrac * (sB - sA);
            }
            else
            {
                // Fallback morphing sine->saw wavetable when no .wav is loaded
                const float sine = std::sin(static_cast<float>(v.phase) * 6.2831853f);
                const float saw  = static_cast<float>(2.0 * v.phase - 1.0);
                osc = sine + morph * (saw - sine);
            }

            v.lpStateL += lpAlpha * (osc - v.lpStateL);
            const float out = v.lpStateL * v.env * v.velocity * gain;
            left[i]  += out;
            right[i] += out;

            v.phase += v.phaseInc;
            if (v.phase >= 1.0) v.phase -= 1.0;

            if (v.releasing)
            {
                v.env *= relCoeff;
                if (v.env < 0.0005f) { v.active = false; break; }
            }
        }
    }
}

} // namespace mimo::dsp
