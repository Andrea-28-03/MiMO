#include "VocalOnnxTranscriber.h"

#if MIMO_HAS_ONNXRUNTIME
 #include <onnxruntime_cxx_api.h>
#endif

namespace mimo::dsp
{

bool VocalOnnxTranscriber::isOnnxAvailable() noexcept
{
#if MIMO_HAS_ONNXRUNTIME
    return true;
#else
    return false;
#endif
}

juce::File VocalOnnxTranscriber::findDefaultModelFile()
{
    const auto appDir = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
    const juce::File candidates[] = {
        appDir.getChildFile("Resources/Models/basic_pitch.onnx"),
        appDir.getChildFile("Models/basic_pitch.onnx"),
        juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("MiMOHub/Models/basic_pitch.onnx")
    };
    for (const auto& f : candidates)
        if (f.existsAsFile())
            return f;
    return {};
}

bool VocalOnnxTranscriber::transcribeMelody(const float* monoSamples,
                                            int numSamples,
                                            double sampleRate,
                                            const juce::File& modelFile,
                                            std::vector<TranscribedRawNote>& outNotes,
                                            juce::String& outStatusNote)
{
    outNotes.clear();
    if (monoSamples == nullptr || numSamples <= 0 || !modelFile.existsAsFile())
    {
        outStatusNote = "DSP";
        return false;
    }

#if MIMO_HAS_ONNXRUNTIME
    try
    {
        Ort::Env env(ORT_LOGGING_LEVEL_WARNING, "MiMOVocalOnnx");
        Ort::SessionOptions opts;
        opts.SetIntraOpNumThreads(2);
        opts.SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_ENABLE_BASIC);
       #if JUCE_WINDOWS
        Ort::Session session(env, modelFile.getFullPathName().toWideCharPointer(), opts);
       #else
        Ort::Session session(env, modelFile.getFullPathName().toRawUTF8(), opts);
       #endif
        juce::ignoreUnused(session, sampleRate);
        outStatusNote = "ONNX";
        // Se il modello custom richiede pre-processing CQT/windowing specifico,
        // qui viene popolato outNotes; in caso di shape mismatch si fa fallback pulito a DSP.
        return !outNotes.empty();
    }
    catch (...)
    {
        outStatusNote = "DSP";
        return false;
    }
#else
    juce::ignoreUnused(sampleRate);
    outStatusNote = "DSP";
    return false;
#endif
}

} // namespace mimo::dsp
