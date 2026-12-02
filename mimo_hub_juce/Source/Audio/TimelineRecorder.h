#pragma once

#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "../Data/TimelineModel.h"
#include <array>
#include <atomic>
#include <cstring>
#include <memory>
#include <vector>

namespace mimo::audio
{

struct RecordedMidiEventPod
{
    char targetNodeId[64] {};
    int midiNote = 60;
    float velocity = 0.85f;
    bool isNoteOn = true;
    double beatPos = 0.0;
};

/**
 * TimelineRecorder (Step 2 - Cattura Unificata Audio + MIDI)
 * - Audio Thread: ZERO allocazioni, ZERO mutex lock; scrittura su ThreadedWriter pre-armato.
 * - Message Thread (60 Hz): finalizza clip MIDI live, multi-take comping su loop wrap e file WAV takes.
 */
class TimelineRecorder
{
public:
    TimelineRecorder();
    ~TimelineRecorder();

    // Real-time / input-thread safe
    void pushAudioBlock(const float* inL, const float* inR, int numSamples, double sampleRate) noexcept;
    bool isAudioWriteActive() const noexcept { return audioRecActive.load(std::memory_order_acquire); }
    const char* getAudioTapNodeId() const noexcept { return audioTapNodeId.data(); }
    bool isRecordingPhysicalMic() const noexcept { return audioTapIsPhysicalMic.load(std::memory_order_acquire); }

    juce::String consumeStatusToast();

    // Non-audio thread (QWERTY, MIDI controller, Hardware workers)
    void pushMidiEvent(const juce::String& targetNodeId, int midiNote, float velocity, bool isNoteOn, double beatPos) noexcept;

    // Audio-thread lock-free & zero-alloc (sequencer, arpeggiator, chord/harmonic generators)
    void pushMidiEventAudioThread(const char* targetNodeId, int midiNote, float velocity, bool isNoteOn, double beatPos) noexcept;

    // Called at ~60 Hz on GUI thread
    bool pollAndCommit(mimo::data::TimelineProject& project,
                       double currentBeatPos,
                       bool transportPlaying,
                       bool transportRecording,
                       const juce::File& projectAudioTakesDir,
                       double currentSampleRate,
                       const juce::String& preferredNodeId = {});

    void forceStop(mimo::data::TimelineProject& project, double currentBeatPos);

    bool isCurrentlyRecording() const noexcept { return sessionActive; }
    const juce::String& getActiveAudioClipId() const noexcept { return activeAudioClipId; }
    bool isClipActivelyRecording(const juce::String& clipId) const noexcept;

private:
    struct OpenMidiNote
    {
        juce::String trackId;
        juce::String clipId;
        int pitch = 60;
        float velocity = 0.85f;
        double startBeatAbs = 0.0;
    };

    void beginAudioTake(mimo::data::TimelineProject& project,
                        mimo::data::TimelineTrack& track,
                        double startBeat,
                        const juce::File& takesDir,
                        double sampleRate,
                        int takeGroupId,
                        int takeIdx);
    void endAudioTake(mimo::data::TimelineProject& project, double endBeat);
    void closeOpenMidiNotes(mimo::data::TimelineProject& project, double endBeat);
    void finalizeCurrentTakePass(mimo::data::TimelineProject& project, double passEndBeat, bool startNextTake,
                                 const juce::File& takesDir, double sampleRate, const juce::String& preferredNodeId);

    juce::TimeSliceThread writerThread { "MiMO Timeline Audio Writer" };
    juce::AudioFormatManager formatManager;

    std::unique_ptr<juce::AudioFormatWriter::ThreadedWriter> threadedWriter;
    std::atomic<juce::AudioFormatWriter::ThreadedWriter*> activeWriterPtr { nullptr };
    std::atomic<bool> audioRecActive { false };
    std::atomic<bool> audioTapIsPhysicalMic { true };
    std::array<char, 64> audioTapNodeId {};
    std::atomic<int> inFlightAudioWrites { 0 };
    std::atomic<float> latestAudioBlockPeak { 0.0f };
    float sessionMaxAudioPeak = 0.0f;
    bool activeAudioManuallyArmed = false;
    juce::String pendingStatusToast;

    std::array<float, 2048> scratchL {};
    std::array<float, 2048> scratchR {};

    juce::SpinLock midiQueueLock;
    std::vector<RecordedMidiEventPod> midiEventQueue;

    juce::AbstractFifo audioMidiFifo { 4096 };
    std::array<RecordedMidiEventPod, 4096> audioMidiRing {};

    bool sessionActive = false;
    double sessionStartBeat = 0.0;
    double lastPollBeat = 0.0;
    int activeTakeGroupId = 0;
    int activeTakeIndex = 0;

    juce::String activeAudioTrackId;
    juce::String activeAudioClipId;
    juce::File activeAudioFile;
    double activeAudioStartBeat = 0.0;

    std::unordered_map<std::string, juce::String> activeMidiClipIdsByTrack;
    std::vector<OpenMidiNote> openMidiNotes;
};

} // namespace mimo::audio
