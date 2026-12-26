#pragma once

#include <juce_core/juce_core.h>
#include <atomic>
#include <cstdint>

namespace mimo::audio
{

/**
 * GlobalTransport (Fase V4.7.1)
 * Cuore ritmico, tonale e di trasporto globale di MiMO Hub ("Aria Condivisa" / Ambient Sync).
 * 100% thread-safe / lock-free con soli atomici per uso diretto nel callback audio real-time.
 */
class GlobalTransport
{
public:
    struct TransportSnapshot
    {
        bool playing = false;
        bool recording = false;
        bool loopEnabled = false;
        int loopStartBar = 1;
        int loopEndBar = 5;
        float bpm = 120.0f;
        int timeSigNum = 4;
        int timeSigDen = 4;
        int projectKeyRoot = 0;      // 0=C .. 11=B
        int projectScaleIdx = 0;     // 0:Maj, 1:Min, 2:Dor, 3:Pent, 4:Blues, 5:Chrom
        bool ambientSyncEnabled = true;
        bool metronomeEnabled = false;
        int countInBars = 1;         // 0, 1, 2
        int countInBeatsRemaining = 0;
        int currentBar = 1;          // 1-based
        int currentBeat = 1;         // 1-based
        int currentSixteenth = 1;    // 1..4
        float beatGlow = 0.0f;
        float panicFlash = 0.0f;
        uint64_t syncRevision = 0;
    };

    GlobalTransport();

    void reset(double newSampleRate) noexcept;

    // Controlli trasporto
    void togglePlay() noexcept;
    void setPlaying(bool shouldPlay) noexcept;
    void stopAndRewind() noexcept;
    void rewindToBar1() noexcept;
    void toggleRecord() noexcept;
    void toggleLoop() noexcept;
    void cycleLoopLength() noexcept;
    void seekToBeat(double beatPos) noexcept;
    void setLoopRangeBars(int startBar, int endBar) noexcept;

    // Tempo, Metrica, Tonalità & Aria Condivisa
    void setBpm(float newBpm) noexcept;
    void nudgeBpm(float delta) noexcept;
    void tapTempo() noexcept;
    void cycleTimeSignature() noexcept;
    void cycleKeyRoot(int delta = 1) noexcept;
    void cycleScale(int delta = 1) noexcept;
    void setProjectKeyAndScale(int root, int scaleIdx) noexcept;
    void toggleMetronome() noexcept;
    void cycleCountInBars() noexcept;
    void toggleAmbientSync() noexcept;
    void notifyPanicTriggered() noexcept;

    // Query rapide
    bool isPlaying() const noexcept { return playing.load(std::memory_order_acquire); }
    bool isRecording() const noexcept { return recording.load(std::memory_order_acquire); }
    bool isAmbientSyncEnabled() const noexcept { return ambientSyncEnabled.load(std::memory_order_acquire); }
    float getBpm() const noexcept { return bpm.load(std::memory_order_acquire); }
    int getTimeSigNum() const noexcept { return timeSigNum.load(std::memory_order_acquire); }
    int getTimeSigDen() const noexcept { return timeSigDen.load(std::memory_order_acquire); }
    int getProjectKeyRoot() const noexcept { return projectKeyRoot.load(std::memory_order_acquire); }
    int getProjectScaleIdx() const noexcept { return projectScaleIdx.load(std::memory_order_acquire); }
    double getContinuousBeatPos() const noexcept { return atomicBeatPos.load(std::memory_order_acquire); }
    uint64_t getSyncRevision() const noexcept { return syncRevision.load(std::memory_order_acquire); }

    // Flag one-shot consumati dal thread audio in AudioEngineCallback
    bool pullPlayStateDirty() noexcept { return playStateDirty.exchange(false, std::memory_order_acq_rel); }
    bool pullRewindRequested() noexcept { return rewindRequested.exchange(false, std::memory_order_acq_rel); }
    bool pullBpmOrKeyDirty() noexcept { return bpmOrKeyDirty.exchange(false, std::memory_order_acq_rel); }
    bool pullSeekDirty() noexcept { return seekDirty.exchange(false, std::memory_order_acq_rel); }
    double consumePendingSeekBeforeBlock() noexcept;

    // Elaborazione real-time: avanza clock, gestisce count-in, loop A-B e sintetizza click metronomo
    void processBlock(float* outL, float* outR, int numSamples, double sampleRate, bool& outRewindTick) noexcept;

    TransportSnapshot getSnapshot() const noexcept;

    // Helper nomi musicali per UI
    static const char* getKeyName(int rootIdx) noexcept;
    static const char* getScaleName(int scaleIdx) noexcept;
    static int mapScaleIdxToChordType(int scaleIdx) noexcept;

private:
    void triggerClick(bool accent) noexcept;
    void updatePositionCountersLocked(double beatPos, int numBeatsPerBar) noexcept;

    double sr = 48000.0;
    double totalBeatPhase = 0.0;
    double countInPhase = 0.0;
    double lastTapTimeMs = 0.0;

    // Sintesi click metronomo (senza allocazioni)
    float clickEnv = 0.0f;
    float clickPhase = 0.0f;
    float clickFreqHz = 880.0f;

    std::atomic<bool> playing { false };
    std::atomic<bool> recording { false };
    std::atomic<bool> loopEnabled { false };
    std::atomic<int> loopStartBar { 1 };
    std::atomic<int> loopEndBar { 5 };

    std::atomic<float> bpm { 120.0f };
    std::atomic<int> timeSigNum { 4 };
    std::atomic<int> timeSigDen { 4 };
    std::atomic<int> projectKeyRoot { 0 };
    std::atomic<int> projectScaleIdx { 0 };

    std::atomic<bool> ambientSyncEnabled { true };
    std::atomic<bool> metronomeEnabled { false };
    std::atomic<float> metronomeVolume { 0.45f };
    std::atomic<int> countInBars { 1 };
    std::atomic<int> countInBeatsRemaining { 0 };

    std::atomic<int> currentBar { 1 };
    std::atomic<int> currentBeat { 1 };
    std::atomic<int> currentSixteenth { 1 };
    std::atomic<double> atomicBeatPos { 0.0 };
    std::atomic<float> beatGlow { 0.0f };
    std::atomic<float> panicFlash { 0.0f };

    std::atomic<uint64_t> syncRevision { 1 };
    std::atomic<bool> playStateDirty { false };
    std::atomic<bool> rewindRequested { false };
    std::atomic<bool> bpmOrKeyDirty { false };
    std::atomic<bool> seekDirty { false };
    std::atomic<double> pendingSeekBeat { -1.0 };
};

} // namespace mimo::audio
