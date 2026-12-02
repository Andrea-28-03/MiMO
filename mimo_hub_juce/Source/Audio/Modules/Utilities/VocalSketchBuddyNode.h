#pragma once

#include "../../NodeAudioProcessor.h"
#include "../../PitchDetector.h"
#include "VocalOnnxTranscriber.h"
#include <juce_core/juce_core.h>
#include <array>
#include <atomic>
#include <vector>

namespace mimo::dsp
{

/**
 * VocalSketchBuddyNode (buddy-vocal-sketch)
 * Trasforma canticchio e beatbox in note MIDI, trigger ritmici, BPM e armonia.
 * - Thread audio: lock-free, zero allocazioni in processBlock()
 * - Thread background (AnalysisThread): trascrizione DSP/ONNX, Auto-BPM e armonia per battuta
 */
class VocalSketchBuddyNode : public mimo::audio::NodeAudioProcessor
{
public:
    enum class SketchMode : int
    {
        Melody = 0,
        Beatbox = 1,
        FullIdea = 2
    };

    enum class Status : int
    {
        Empty = 0,
        Recording = 1,
        Processing = 2,
        Ready = 3,
        Error = 4
    };

    static constexpr int kMaxCaptureSeconds = 16;
    static constexpr int kMaxCaptureRate = 48000;
    static constexpr int kMaxCaptureSamples = kMaxCaptureSeconds * kMaxCaptureRate;
    static constexpr int kMaxSteps = 64;
    static constexpr int kWaveformBins = 32;

    struct TranscriptionResult
    {
        bool valid = false;
        float estimatedBpm = 120.0f;
        int rootNote = 0;       // 0..11 (C..B)
        int scaleType = 0;      // 0=Major, 1=Minor
        int stepCount = 16;
        int octaveOffset = 1;
        int noteCount = 0;
        int drumHitCount = 0;
        int styleIdx = -1;      // -1 = Auto/Voce, 0..5 = House..Afro
        std::array<int, 4> barChordRoots { 0, 5, 7, 0 };
        std::array<int, 4> barChordTypes { 0, 0, 0, 0 };
        std::array<std::array<bool, kMaxSteps>, 12> melodyGrid {};
        std::array<std::array<bool, 32>, 4> drumGrid {};
        juce::String engineTag = "DSP";
        juce::String summaryText;
    };

    VocalSketchBuddyNode();
    ~VocalSketchBuddyNode() override;

    void reset(double newSampleRate) noexcept override;
    void processBlock(float* left, float* right, int numSamples) noexcept override;
    void setParameter(const juce::String& paramKey, float normalizedValue) override;
    void setBpm(float newBpm) override { externalBpm.store(juce::jlimit(30.0f, 300.0f, newBpm)); }
    float getBpm() const noexcept override { return externalBpm.load(); }
    void setTransportPlaying(bool isPlaying) noexcept override;
    void rewindTransport() noexcept override;

    // Controlli cattura & pre-ascolto registrazione da UI / Rock Pi
    void startRecording() noexcept;
    void stopRecordingAndAnalyze();
    void clearSketch() noexcept;
    void togglePlaybackRecording() noexcept;
    void stopPlaybackRecording() noexcept;
    bool isPlayingRecording() const noexcept { return playbackActive.load(std::memory_order_acquire); }
    bool hasRecordedAudio() const noexcept { return captureWritePos.load(std::memory_order_acquire) > 1024; }

    // Unica sorgente di cattura microfono (da AudioEngine::pushMicrophoneAudio)
    void pushMicBlock(const float* monoSamples, int numSamples, double sourceSampleRate = 48000.0) noexcept;

    // Stato per UI
    Status getStatus() const noexcept { return static_cast<Status>(statusAtomic.load(std::memory_order_acquire)); }
    SketchMode getMode() const noexcept { return static_cast<SketchMode>(modeAtomic.load(std::memory_order_acquire)); }
    void setMode(SketchMode m) noexcept { modeAtomic.store(static_cast<int>(m), std::memory_order_release); }

    float getQuantizeAmount() const noexcept { return quantizeAmount.load(std::memory_order_relaxed); }
    void setQuantizeAmount(float q);
    bool isAutoBpmEnabled() const noexcept { return autoBpmEnabled.load(std::memory_order_relaxed); }
    void setAutoBpmEnabled(bool enabled);
    int getSelectedStyleIdx() const noexcept { return selectedStyleIdx.load(std::memory_order_relaxed); }
    void setSelectedStyleIdx(int idx);

    float getRecordedSeconds() const noexcept;
    float getLiveInputPeak() const noexcept { return liveInputPeak.load(std::memory_order_relaxed); }
    float getWaveformBin(int idx) const noexcept;
    juce::String getErrorMessage() const;

    // Risultato trascrizione thread-safe e ri-quantizzazione/trasposizione al volo
    TranscriptionResult getResultSnapshot() const;
    void setResultRootAndScale(int newRoot, int newScaleType);

    // Playback live interno (multi-ottava fedele da rawNotes + trigger beatbox)
    bool pullMidiNote(int& outMidiNote, float& outVel) noexcept;
    bool pullDrumTrigger(int lane) noexcept;
    int getCurrentPlayStep() const noexcept { return currentPlayStep.load(std::memory_order_relaxed); }

private:
    class AnalysisThread : public juce::Thread
    {
    public:
        explicit AnalysisThread(VocalSketchBuddyNode& ownerRef)
            : juce::Thread("MiMO VocalSketch Analysis"), owner(ownerRef) {}
        void run() override;
    private:
        VocalSketchBuddyNode& owner;
    };

    void runAnalysisOnBackgroundThread();
    void extractRawMelody(const float* data, int count, double sr, std::vector<TranscribedRawNote>& outNotes);
    void extractRawBeatbox(const float* data, int count, double sr, std::vector<TranscribedRawHit>& outHits);
    float estimateBpmFromOnsets(const std::vector<TranscribedRawNote>& notes,
                                const std::vector<TranscribedRawHit>& hits) const noexcept;
    void buildGridFromRawLocked();
    void inferHarmony(TranscriptionResult& out);
    void inferBarChords(TranscriptionResult& out);
    void updateSummaryText(TranscriptionResult& out);

    double sampleRate = 48000.0;
    std::atomic<double> capturedSampleRate { 48000.0 };
    std::vector<float> captureBuffer;
    std::atomic<int> captureWritePos { 0 };
    std::atomic<bool> recordingFlag { false };
    std::atomic<int> statusAtomic { static_cast<int>(Status::Empty) };
    std::atomic<int> modeAtomic { static_cast<int>(SketchMode::FullIdea) };
    std::atomic<float> quantizeAmount { 0.85f };
    std::atomic<bool> autoBpmEnabled { true };
    std::atomic<int> selectedStyleIdx { -1 }; // -1 = Voce/Auto, 0..5 = MusicStylePresets
    std::atomic<float> externalBpm { 120.0f };
    std::atomic<float> liveInputPeak { 0.0f };
    std::array<std::atomic<float>, kWaveformBins> waveformBins {};

    // Playback registrazione grezza (audio thread, con ratio sample-rate)
    std::atomic<bool> playbackActive { false };
    double playbackReadPosFloat = 0.0;
    std::atomic<float> playbackNormGain { 1.0f };

    // Playback state (audio thread)
    std::atomic<bool> transportPlaying { false };
    std::atomic<int> currentPlayStep { 0 };
    double stepSamplePhase = 0.0;
    std::array<int, kMaxSteps> fullOctaveStepMidi {};
    std::atomic<int> pendingMidiNote { -1 };
    std::atomic<float> pendingMidiVel { 0.0f };
    std::array<std::atomic<bool>, 4> pendingDrumTriggers {};

    mutable juce::CriticalSection resultLock;
    std::vector<TranscribedRawNote> rawNotes;
    std::vector<TranscribedRawHit> rawHits;
    float rawEstimatedBpm = 120.0f;
    juce::String rawEngineTag = "DSP";
    TranscriptionResult lastResult;
    juce::String lastError;

    std::unique_ptr<AnalysisThread> analysisThread;
};

} // namespace mimo::dsp
