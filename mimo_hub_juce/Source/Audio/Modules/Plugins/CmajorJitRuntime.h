#pragma once

#include "../../NodeAudioProcessor.h"
#include <array>
#include <atomic>

namespace mimo::dsp
{

enum class CmajorJitStatus
{
    Empty = 0,
    CompiledReady = 1,
    CompileError = 2
};

/**
 * Sandboxed Cmajor JIT Prototype Runtime for .mimomod (V4.5.4).
 * Parses and compiles self-contained Cmajor DSP processors in memory
 * with zero external compilers and zero audio-thread allocations.
 */
class CmajorJitNode : public mimo::audio::NodeAudioProcessor
{
public:
    static constexpr int kMaxParams = 16;

    CmajorJitNode() = default;
    ~CmajorJitNode() override = default;

    void reset(double sampleRate) override;
    void processBlock(float* left, float* right, int numSamples) override;
    void trigger(int voiceIndex, float velocity) override;
    void triggerMidiNote(int midiNote, float velocity) noexcept override;
    void setParameter(const juce::String& paramKey, float normalizedValue) override;

    bool compileCmajorSource(const juce::String& cmajorCode, juce::String& outError);
    CmajorJitStatus getStatus() const noexcept { return status.load(std::memory_order_acquire); }
    juce::String getProcessorName() const { return processorName; }
    juce::StringArray getParameterKeys() const { return paramKeys; }

    static juce::String getDefaultTemplateSource();

private:
    enum class DspKernelKind
    {
        GainAndTone = 0,
        SineSynth = 1,
        SoftClipDrive = 2
    };

    double hostSampleRate = 48000.0;
    std::atomic<CmajorJitStatus> status { CmajorJitStatus::Empty };
    std::atomic<DspKernelKind> kernelKind { DspKernelKind::GainAndTone };
    juce::String processorName { "MiMoCmajorProcessor" };
    juce::StringArray paramKeys;
    std::array<std::atomic<float>, kMaxParams> paramValues {};

    std::atomic<float> freqHz { 220.0f };
    std::atomic<float> envTarget { 0.0f };
    double phase = 0.0;
    float env = 0.0f;
    float lpStateL = 0.0f;
    float lpStateR = 0.0f;
};

} // namespace mimo::dsp
