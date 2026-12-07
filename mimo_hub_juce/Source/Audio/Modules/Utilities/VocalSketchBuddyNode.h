#pragma once

#include "../../NodeAudioProcessor.h"
#include "../../PitchDetector.h"
#include "VocalOnnxTranscriber.h"
#include "MusicTheoryEngine.h"
#include "MusicStylePresets.h"
#include <juce_core/juce_core.h>
#include <array>
#include <atomic>
#include <functional>
#include <vector>

namespace mimo::dsp
{

/**
 * VocalSketchBuddyNode (buddy-vocal-sketch) — Versione 2.0
 * Trasforma canticchio, fischio, linee di basso e beatbox in:
 * - Note MIDI multi-ottava fedeli (pitch reale, durata, velocity, micro-timing)
 * - Pattern Beatbox a 5 tracce (Kick, Snare, Clap, Hi-Hat, Perc)
 * - Auto-BPM, Swing, Scala (8 scale di MusicTheoryEngine) e progressione accordi
 * - Anteprima A/B immediata (▶ Voce originale vs ▶ MIDI interno)
 * - Calibrazione rapida beatbox + export slice per SamplePadRackVoice
 * - Thread audio 100% lock-free, zero allocazioni in processBlock() / pushMicBlock()
 */
class VocalSketchBuddyNode : public mimo::audio::NodeAudioProcessor
{
public:
    enum class SketchMode : int
    {
        Melody   = 0,
        Beatbox  = 1,
        FullIdea = 2, // Auto / Idea Canzone
        Bass     = 3
    };

    enum class Status : int
    {
        Empty      = 0,
        Arming     = 1,
        Recording  = 2,
        Processing = 3,
        Ready      = 4,
        Error      = 5
    };

    enum class BuildMode : int
    {
        BuddyBand      = 0,
        FaithfulCustom = 1
    };

    enum class DetectedRole : int
    {
        Melody  = 0,
        Bass    = 1,
        Beatbox = 2,
        Hybrid  = 3
    };

    static constexpr int kMaxCaptureSeconds = 20;
    static constexpr int kMaxCaptureRate    = 96000;
    static constexpr int kMaxCaptureSamples = kMaxCaptureSeconds * kMaxCaptureRate;
    static constexpr int kMaxSteps          = 64;
    static constexpr int kNumDrumLanes      = 5; // 0=Kick, 1=Snare, 2=Clap, 3=Hat, 4=Perc
    static constexpr int kWaveformBins      = 64;

    struct TranscribedNoteEvent
    {
        int step = 0;
        int lengthSteps = 1;
        int midiNote = 60;
        float velocity = 0.85f;
        float microOffset = 0.0f;
        double startSec = 0.0;
        double durationSec = 0.12;
    };

    struct OverlayNote
    {
        float startNorm = 0.0f;
        float endNorm   = 0.05f;
        float pitchNorm = 0.5f;
    };

    struct OverlayHit
    {
        float posNorm = 0.0f;
        int lane = 0;
    };

    struct BeatboxCalibProfile
    {
        float kickMaxCentroidHz  = 650.0f;
        float snareMaxCentroidHz = 3200.0f;
        float hatMinCentroidHz   = 5200.0f;
        bool isCalibrated = false;
    };

    struct TranscriptionResult
    {
        bool valid = false;
        float estimatedBpm = 120.0f;
        float estimatedSwing = 0.06f;
        int rootNote = 0;       // 0..11 (C..B)
        int scaleType = 0;      // 0..7 (MusicTheoryEngine::getScaleDef)
        int stepCount = 16;     // 16, 32 or 64
        int octaveOffset = 1;   // 0..3 for 36-pitch PianoRollNode window
        int octaveShift = 0;    // -2..+2 user/auto transpose (e.g. -2 when whistle detected)
        int noteCount = 0;
        int drumHitCount = 0;
        int minMidiNote = 60;
        int maxMidiNote = 60;
        bool whistleDetected = false;
        DetectedRole detectedRole = DetectedRole::Melody;
        int detectedContour = 0; // 0..4 (BuddyMelodist contour)
        float detectedDensity = 0.48f;
        float detectedSpace = 0.35f;
        int styleIdx = -1;      // -1 = Auto, 0..N-1 = StyleRegistry
        std::array<int, 4> barChordRoots { 0, 5, 7, 0 };
        std::array<int, 4> barChordTypes { 0, 0, 0, 0 };
        std::vector<TranscribedNoteEvent> notes;
        std::array<std::array<bool, kMaxSteps>, 12> melodyGrid {};
        std::array<std::array<bool, 32>, kNumDrumLanes> drumGrid {};
        std::array<std::array<float, 32>, kNumDrumLanes> drumVel {};
        std::vector<OverlayNote> overlayNotes;
        std::vector<OverlayHit> overlayHits;
        juce::String engineTag = "MPM-DSP";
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

    // Controlli cattura & anteprima A/B (Voce vs MIDI)
    void startRecording(bool micCurrentlyRunning = true) noexcept;
    void stopRecordingAndAnalyze();
    void clearSketch() noexcept;
    void togglePlaybackRecording() noexcept;
    void stopPlaybackRecording() noexcept;
    void togglePlaybackMidiPreview() noexcept;
    void stopPlaybackMidiPreview() noexcept;

    bool isPlayingRecording() const noexcept { return playbackActive.load(std::memory_order_acquire); }
    bool isPlayingMidiPreview() const noexcept { return midiPreviewActive.load(std::memory_order_acquire); }
    bool isCountInActive() const noexcept { return countInActive.load(std::memory_order_acquire); }
    bool isAuditionAudioActive() const noexcept
    {
        return isPlayingRecording() || isPlayingMidiPreview() || isCountInActive();
    }
    bool hasRecordedAudio() const noexcept { return captureWritePos.load(std::memory_order_acquire) > 1024; }
    float getAuditionProgressNorm() const noexcept { return auditionProgressNorm.load(std::memory_order_relaxed); }

    // Unica sorgente di cattura microfono (da AudioEngine -> MicCaptureBus)
    void pushMicBlock(const float* monoSamples, int numSamples, double sourceSampleRate = 48000.0) noexcept;

    // Calibrazione rapida beatbox (0=Kick, 1=Snare, 2=Hat, 3 hits ciascuno)
    void startBeatboxCalibration() noexcept;
    void cancelBeatboxCalibration() noexcept;
    bool isCalibratingBeatbox() const noexcept { return calibActive.load(std::memory_order_acquire); }
    int getCalibrationStage() const noexcept { return calibStage.load(std::memory_order_relaxed); }
    int getCalibrationHitsInStage() const noexcept { return calibHitsInStage.load(std::memory_order_relaxed); }
    void setCalibrationProfile(const BeatboxCalibProfile& p);
    BeatboxCalibProfile getCalibrationProfile() const;
    bool pullCalibrationCompleted(BeatboxCalibProfile& outProfile);

    // Export colpi beatbox tagliati verso SampleBufferCache per SamplePadRackVoice
    int exportBeatboxSlicesToCache(const juce::String& keyPrefix, std::array<juce::String, kNumDrumLanes>& outKeys) const;

    // Stato & Telemetria Live per UI
    Status getStatus() const noexcept { return static_cast<Status>(statusAtomic.load(std::memory_order_acquire)); }
    SketchMode getMode() const noexcept { return static_cast<SketchMode>(modeAtomic.load(std::memory_order_acquire)); }
    void setMode(SketchMode m) noexcept { modeAtomic.store(static_cast<int>(m), std::memory_order_release); }

    float getQuantizeAmount() const noexcept { return quantizeAmount.load(std::memory_order_relaxed); }
    void setQuantizeAmount(float q);
    bool isAutoBpmEnabled() const noexcept { return autoBpmEnabled.load(std::memory_order_relaxed); }
    void setAutoBpmEnabled(bool enabled);
    int getSelectedStyleIdx() const noexcept { return selectedStyleIdx.load(std::memory_order_relaxed); }
    void setSelectedStyleIdx(int idx);
    int getUserOctaveShift() const noexcept { return userOctaveShift.load(std::memory_order_relaxed); }
    void setUserOctaveShift(int shift);

    // Opzioni Builder & UI persistenti sul nodo
    BuildMode getBuildMode() const noexcept { return static_cast<BuildMode>(buildModeAtomic.load(std::memory_order_relaxed)); }
    void setBuildMode(BuildMode m) noexcept { buildModeAtomic.store(static_cast<int>(m), std::memory_order_relaxed); }
    bool isMemberEnabled(int idx) const noexcept;
    void setMemberEnabled(int idx, bool enabled) noexcept; // 0=Drum, 1=Bass, 2=Piano, 3=Guitar, 4=Melody
    bool isUseVocalSampler() const noexcept { return useVocalSamplerAtomic.load(std::memory_order_relaxed); }
    void setUseVocalSampler(bool en) noexcept { useVocalSamplerAtomic.store(en, std::memory_order_relaxed); }
    bool isCountInEnabled() const noexcept { return countInEnabledAtomic.load(std::memory_order_relaxed); }
    void setCountInEnabled(bool en) noexcept { countInEnabledAtomic.store(en, std::memory_order_relaxed); }
    bool isAutoDimEnabled() const noexcept { return autoDimEnabledAtomic.load(std::memory_order_relaxed); }
    void setAutoDimEnabled(bool en) noexcept { autoDimEnabledAtomic.store(en, std::memory_order_relaxed); }
    bool isAdvancedOpen() const noexcept { return advancedOpenAtomic.load(std::memory_order_relaxed); }
    void setAdvancedOpen(bool en) noexcept { advancedOpenAtomic.store(en, std::memory_order_relaxed); }

    float getRecordedSeconds() const noexcept;
    float getLiveInputPeak() const noexcept { return liveInputPeak.load(std::memory_order_relaxed); }
    float getWaveformBin(int idx) const noexcept;
    int getLiveMidiNote() const noexcept { return liveMidiNote.load(std::memory_order_relaxed); }
    bool getLiveIsVoiced() const noexcept { return liveIsVoiced.load(std::memory_order_relaxed); }
    bool getLiveIsWhistle() const noexcept { return liveIsWhistle.load(std::memory_order_relaxed); }
    int getLiveBeatboxLane() const noexcept { return liveBeatboxLane.load(std::memory_order_relaxed); }
    juce::String getErrorMessage() const;

    // Risultato trascrizione thread-safe e ri-proiezione istantanea
    TranscriptionResult getResultSnapshot() const;
    void setResultRootAndScale(int newRoot, int newScaleType);

    // Playback live interno per eventuali cavi diretti sul Canvas
    bool pullMidiNote(int& outMidiNote, float& outVel) noexcept;
    bool pullDrumTrigger(int lane) noexcept;
    int getCurrentPlayStep() const noexcept { return currentPlayStep.load(std::memory_order_relaxed); }

    // Metodi pubblici usabili anche da unit test offline
    void analyzeBufferDirect(const float* samples, int count, double sr);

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
    void extractRawMelody(const float* data, int count, double sr,
                          std::vector<TranscribedRawNote>& outNotes,
                          bool& outWhistleDetected);
    void extractRawBeatbox(const float* data, int count, double sr,
                           const BeatboxCalibProfile& calib,
                           std::vector<TranscribedRawHit>& outHits);
    float estimateBpmFromOnsets(const std::vector<TranscribedRawNote>& notes,
                                const std::vector<TranscribedRawHit>& hits) const noexcept;
    float estimateSwingFromHits(const std::vector<TranscribedRawNote>& notes,
                                const std::vector<TranscribedRawHit>& hits,
                                float bpm) const noexcept;
    void buildGridFromRawLocked();
    void inferHarmony(TranscriptionResult& out);
    void inferBarChords(TranscriptionResult& out);
    void inferMelodicFeatures(TranscriptionResult& out);
    void updateSummaryText(TranscriptionResult& out);
    void syncPreviewTableLocked();
    void processInternalPreviewBlock(float* left, float* right, int numSamples) noexcept;
    void feedCalibrationSample(const float* monoSamples, int numSamples, double sr) noexcept;

    double sampleRate = 48000.0;
    std::atomic<double> capturedSampleRate { 48000.0 };
    std::vector<float> captureBuffer;
    std::vector<float> analysisBuffer;
    std::atomic<int> captureWritePos { 0 };
    std::atomic<bool> recordingFlag { false };
    std::atomic<bool> armingFlag { false };
    std::atomic<int> statusAtomic { static_cast<int>(Status::Empty) };
    std::atomic<int> modeAtomic { static_cast<int>(SketchMode::FullIdea) };
    std::atomic<float> quantizeAmount { 0.85f };
    std::atomic<bool> autoBpmEnabled { true };
    std::atomic<int> selectedStyleIdx { -1 };
    std::atomic<int> userOctaveShift { 0 };
    std::atomic<bool> octaveShiftAutoAssigned { false };
    std::atomic<float> externalBpm { 120.0f };
    std::atomic<float> liveInputPeak { 0.0f };
    std::array<std::atomic<float>, kWaveformBins> waveformBins {};

    // Live telemetry
    mimo::PitchDetector livePitchDetector;
    std::atomic<int> liveMidiNote { 0 };
    std::atomic<bool> liveIsVoiced { false };
    std::atomic<bool> liveIsWhistle { false };
    std::atomic<int> liveBeatboxLane { -1 };
    int liveBeatboxHoldBlocks = 0;
    float livePrevRms = 0.0f;

    // UI/Builder flags
    std::atomic<int> buildModeAtomic { static_cast<int>(BuildMode::BuddyBand) };
    std::array<std::atomic<bool>, 5> memberEnabled {{ true, true, true, false, true }};
    std::atomic<bool> useVocalSamplerAtomic { false };
    std::atomic<bool> countInEnabledAtomic { false };
    std::atomic<bool> autoDimEnabledAtomic { true };
    std::atomic<bool> advancedOpenAtomic { false };

    // Count-in (audio thread)
    std::atomic<bool> countInActive { false };
    int countInBeatIdx = 0;
    int countInSampleCounter = 0;
    float countInBeepPhase = 0.0f;
    float countInBeepEnv = 0.0f;

    // Playback registrazione grezza (audio thread, resampling cubico/lineare)
    std::atomic<bool> playbackActive { false };
    std::atomic<bool> playbackResetPending { false };
    double playbackReadPosFloat = 0.0;
    std::atomic<float> playbackNormGain { 1.0f };
    std::atomic<float> auditionProgressNorm { 0.0f };

    // Preview MIDI interno A/B (audio thread, zero allocazioni)
    std::atomic<bool> midiPreviewActive { false };
    std::atomic<bool> midiPreviewResetPending { false };
    struct PreviewStepSlot
    {
        std::atomic<int> midiNote { -1 };
        std::atomic<float> velocity { 0.85f };
        std::atomic<int> lengthSteps { 1 };
        std::atomic<uint8_t> drumMask { 0 };
    };
    std::array<PreviewStepSlot, kMaxSteps> previewSteps {};
    std::atomic<int> previewStepCount { 16 };
    std::atomic<float> previewBpm { 120.0f };
    int previewCurrentStep = 0;
    double previewSampleAcc = 0.0;
    float pvPhase1 = 0.0f, pvPhase2 = 0.0f, pvFreq = 261.63f, pvEnv = 0.0f;
    int pvGateSamplesLeft = 0;
    float pvKickEnv = 0.0f, pvKickPhase = 0.0f, pvSnareEnv = 0.0f, pvHatEnv = 0.0f;
    uint32_t pvRng = 1234567u;

    // Calibrazione Beatbox (lock-free atomic state -> profile)
    std::atomic<bool> calibActive { false };
    std::atomic<bool> calibCompletedPending { false };
    std::atomic<int> calibStage { 0 }; // 0=Kick, 1=Snare, 2=Hat
    std::atomic<int> calibHitsInStage { 0 };
    std::array<float, 3> calibSumCentroid {};
    int calibRefractorySamples = 0;
    float calibPrevRms = 0.0f;
    BeatboxCalibProfile calibProfile {};

    // Playback transport sync (cavi sul canvas)
    std::atomic<bool> transportPlaying { false };
    std::atomic<int> currentPlayStep { 0 };
    double stepSamplePhase = 0.0;
    std::array<int, kMaxSteps> fullOctaveStepMidi {};
    std::atomic<int> pendingMidiNote { -1 };
    std::atomic<float> pendingMidiVel { 0.0f };
    std::array<std::atomic<bool>, kNumDrumLanes> pendingDrumTriggers {};

    mutable juce::CriticalSection resultLock;
    std::vector<TranscribedRawNote> rawNotes;
    std::vector<TranscribedRawHit> rawHits;
    float rawEstimatedBpm = 120.0f;
    float rawEstimatedSwing = 0.06f;
    bool rawWhistleDetected = false;
    double rawAudioDurationSec = 1.0;
    juce::String rawEngineTag = "MPM-DSP";
    TranscriptionResult lastResult;
    juce::String lastError;

    std::unique_ptr<AnalysisThread> analysisThread;
};

} // namespace mimo::dsp
