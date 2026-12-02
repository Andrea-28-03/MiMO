#pragma once

#include <juce_core/juce_core.h>
#include <vector>

namespace mimo::dsp
{

struct TranscribedRawNote
{
    double startSec = 0.0;
    double durationSec = 0.12;
    int midiNote = 60;
    float velocity = 0.85f;
};

struct TranscribedRawHit
{
    double timeSec = 0.0;
    int lane = 0; // 0=Kick, 1=Snare, 2=Clap, 3=Hat
    float velocity = 0.9f;
};

/**
 * VocalOnnxTranscriber
 * Wrapper opzionale per inferenza neurale ONNX (es. Spotify Basic Pitch).
 * Compila sia con MIMO_HAS_ONNXRUNTIME=1 sia senza dipendenze esterne (fallback graceful).
 */
class VocalOnnxTranscriber
{
public:
    static bool isOnnxAvailable() noexcept;
    static juce::File findDefaultModelFile();

    static bool transcribeMelody(const float* monoSamples,
                                 int numSamples,
                                 double sampleRate,
                                 const juce::File& modelFile,
                                 std::vector<TranscribedRawNote>& outNotes,
                                 juce::String& outStatusNote);
};

} // namespace mimo::dsp
