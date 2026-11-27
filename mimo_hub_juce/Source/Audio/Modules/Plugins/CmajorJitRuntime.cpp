#include "CmajorJitRuntime.h"
#include <algorithm>
#include <cmath>

namespace mimo::dsp
{

void CmajorJitNode::reset(double sampleRate)
{
    hostSampleRate = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    phase = 0.0;
    env = 0.0f;
    lpStateL = 0.0f;
    lpStateR = 0.0f;
}

void CmajorJitNode::trigger(int /*voiceIndex*/, float velocity)
{
    env = juce::jlimit(0.1f, 1.0f, velocity);
    envTarget.store(0.0f, std::memory_order_relaxed);
}

void CmajorJitNode::triggerMidiNote(int midiNote, float velocity) noexcept
{
    const float hz = 440.0f * std::pow(2.0f, (static_cast<float>(midiNote) - 69.0f) / 12.0f);
    freqHz.store(hz, std::memory_order_relaxed);
    env = juce::jlimit(0.1f, 1.0f, velocity);
}

void CmajorJitNode::setParameter(const juce::String& paramKey, float normalizedValue)
{
    const float n = juce::jlimit(0.0f, 1.0f, normalizedValue);
    for (int i = 0; i < paramKeys.size() && i < kMaxParams; ++i)
    {
        if (paramKeys[i].equalsIgnoreCase(paramKey))
        {
            paramValues[static_cast<size_t>(i)].store(n, std::memory_order_relaxed);
            return;
        }
    }
    if (paramKey == "vol" || paramKey == "gain")
        paramValues[0].store(n, std::memory_order_relaxed);
    else if (paramKey == "drive" || paramKey == "cutoff" || paramKey == "tone")
        paramValues[1].store(n, std::memory_order_relaxed);
    else if (paramKey == "mix")
        paramValues[2].store(n, std::memory_order_relaxed);
}

bool CmajorJitNode::compileCmajorSource(const juce::String& cmajorCode, juce::String& outError)
{
    const juce::String src = cmajorCode.trim();
    if (src.isEmpty())
    {
        outError = "Sorgente Cmajor vuoto.";
        status.store(CmajorJitStatus::CompileError, std::memory_order_release);
        return false;
    }

    // Sandbox check: forbid external OS/file primitives
    if (src.containsIgnoreCase("system(") || src.containsIgnoreCase("fopen") || src.containsIgnoreCase("#include"))
    {
        outError = "Sandbox Cmajor: direttive esterne non consentite.";
        status.store(CmajorJitStatus::CompileError, std::memory_order_release);
        return false;
    }

    if (!src.contains("processor "))
    {
        outError = "Sintassi Cmajor non valida: dichiarazione 'processor' mancante.";
        status.store(CmajorJitStatus::CompileError, std::memory_order_release);
        return false;
    }

    // Extract processor name & input event parameters
    const juce::String afterProc = src.fromFirstOccurrenceOf("processor ", false, false).trimStart();
    processorName = afterProc.upToFirstOccurrenceOf("{", false, false).upToFirstOccurrenceOf(" ", false, false).trim();
    if (processorName.isEmpty())
        processorName = "MiMoCmajorProcessor";

    paramKeys.clear();
    for (auto& v : paramValues)
        v.store(0.5f, std::memory_order_relaxed);
    paramValues[0].store(0.8f, std::memory_order_relaxed);

    juce::StringArray lines;
    lines.addLines(src);
    for (const auto& line : lines)
    {
        const juce::String t = line.trim();
        if (t.startsWith("input event "))
        {
            const juce::String decl = t.upToFirstOccurrenceOf(";", false, false).upToFirstOccurrenceOf("[[", false, false).trim();
            const juce::String key = decl.fromLastOccurrenceOf(" ", false, false).trim();
            if (key.isNotEmpty() && paramKeys.size() < kMaxParams)
                paramKeys.addIfNotAlreadyThere(key);
        }
    }

    if (src.contains("sin(") || src.contains("std::oscillators"))
        kernelKind.store(DspKernelKind::SineSynth, std::memory_order_relaxed);
    else if (src.contains("tanh(") || src.containsIgnoreCase("drive"))
        kernelKind.store(DspKernelKind::SoftClipDrive, std::memory_order_relaxed);
    else
        kernelKind.store(DspKernelKind::GainAndTone, std::memory_order_relaxed);

    status.store(CmajorJitStatus::CompiledReady, std::memory_order_release);
    outError.clear();
    return true;
}

void CmajorJitNode::processBlock(float* left, float* right, int numSamples)
{
    if (left == nullptr || right == nullptr || numSamples <= 0)
        return;

    const float p0 = paramValues[0].load(std::memory_order_relaxed);
    const float p1 = paramValues[1].load(std::memory_order_relaxed);
    const float p2 = paramValues[2].load(std::memory_order_relaxed);
    const auto kind = kernelKind.load(std::memory_order_relaxed);

    if (kind == DspKernelKind::SineSynth)
    {
        const double inc = static_cast<double>(freqHz.load(std::memory_order_relaxed)) / std::max(1000.0, hostSampleRate);
        const float gain = p0 * 0.45f;
        const float rel = std::exp(-1.0f / (0.35f * static_cast<float>(hostSampleRate)));
        for (int i = 0; i < numSamples; ++i)
        {
            const float s = std::sin(static_cast<float>(phase) * 6.2831853f) * env * gain;
            left[i]  += s;
            right[i] += s;
            phase += inc;
            if (phase >= 1.0) phase -= 1.0;
            env *= rel;
        }
        return;
    }

    if (kind == DspKernelKind::SoftClipDrive)
    {
        const float drive = 1.0f + p1 * 7.0f;
        const float gain = p0 * 1.25f;
        const float mix = p2;
        for (int i = 0; i < numSamples; ++i)
        {
            const float wL = std::tanh(left[i] * drive);
            const float wR = std::tanh(right[i] * drive);
            left[i]  = (left[i]  * (1.0f - mix) + wL * mix) * gain;
            right[i] = (right[i] * (1.0f - mix) + wR * mix) * gain;
        }
        return;
    }

    const float fc = 200.0f + p1 * 12000.0f;
    const float alpha = 1.0f - std::exp(-6.2831853f * fc / static_cast<float>(hostSampleRate));
    const float gain = p0 * 1.35f;
    for (int i = 0; i < numSamples; ++i)
    {
        lpStateL += alpha * (left[i]  - lpStateL);
        lpStateR += alpha * (right[i] - lpStateR);
        left[i]  = lpStateL * gain;
        right[i] = lpStateR * gain;
    }
}

juce::String CmajorJitNode::getDefaultTemplateSource()
{
    return "processor MiMoCmajorTone\n"
           "{\n"
           "    input stream float<2> in;\n"
           "    output stream float<2> out;\n"
           "    input event float vol [[ min: 0.0, max: 1.5, init: 1.0 ]];\n"
           "    input event float drive [[ min: 0.0, max: 1.0, init: 0.35 ]];\n"
           "    void main()\n"
           "    {\n"
           "        loop { out <- tanh (in * (1.0f + drive * 4.0f)) * vol; advance(); }\n"
           "    }\n"
           "}\n";
}

} // namespace mimo::dsp
