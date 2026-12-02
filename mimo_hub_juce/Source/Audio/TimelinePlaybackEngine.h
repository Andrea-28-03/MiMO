#pragma once

#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include "../Data/TimelineModel.h"
#include "SampleBufferCache.h"
#include <atomic>
#include <memory>
#include <unordered_set>
#include <vector>

namespace mimo::audio
{

/**
 * TimelinePlaybackEngine (Step 2)
 * Motore lock-free & zero-alloc nel callback audio:
 * - Riceve snapshot immutabili dal GUI thread tramite puntatore atomico acquire/release.
 * - Esegue note MIDI dei TimelineClip tramite callback C zero-alloc sui target GraphNode.
 * - Esegue clip Audio pre-caricati in SampleBufferCache (interpolazione lineare, gain, pan stereo, fade in/out).
 */
class TimelinePlaybackEngine
{
public:
    using MidiDispatchFn = void (*)(void* ctx, const char* nodeId, const char* fallbackInstId, int pitch, float vel, bool isNoteOn) noexcept;

    static constexpr size_t kMaxTrackedAudioClips = 256;

    TimelinePlaybackEngine();
    ~TimelinePlaybackEngine();

    // Chiamato su Message Thread (MainComponent::timerCallback)
    void syncFromProject(const mimo::data::TimelineProject& project);

    // Chiamato esclusivamente dall'Audio Thread (sotto graphMutex di AudioEngineCallback)
    void processMidiWindow(double beatStart,
                           double beatEnd,
                           bool isPlaying,
                           bool loopWrapped,
                           double loopWrapStartBeat,
                           MidiDispatchFn dispatchFn,
                           void* ctx) noexcept;

    void processAudioForNode(const char* nodeId,
                             float* outL,
                             float* outR,
                             int numSamples,
                             double sampleRate,
                             double bpm,
                             double beatStart,
                             bool isPlaying,
                             bool* consumedFlags,
                             size_t maxFlags) noexcept;

    void processUnboundAudioBlock(float* outL,
                                  float* outR,
                                  int numSamples,
                                  double sampleRate,
                                  double bpm,
                                  double beatStart,
                                  bool isPlaying,
                                  const bool* consumedFlags,
                                  size_t maxFlags) noexcept;

    void processAudioBlock(float* outL,
                           float* outR,
                           int numSamples,
                           double sampleRate,
                           double bpm,
                           double beatStart,
                           bool isPlaying) noexcept;

    void releaseAllActiveNotes(MidiDispatchFn dispatchFn, void* ctx) noexcept;

private:
    struct CompiledMidiEvent
    {
        double beatPos = 0.0;
        char targetNodeId[64] {};
        char fallbackInstId[64] {};
        int pitch = 60;
        float velocity = 0.85f;
        bool isNoteOn = true;
    };

    struct CompiledAudioClip
    {
        const DecodedSample* sample = nullptr;
        char targetNodeId[64] {};
        double startBeat = 0.0;
        double lengthBeats = 4.0;
        double offsetBeats = 0.0;
        double fadeInBeats = 0.0;
        double fadeOutBeats = 0.0;
        mimo::data::TimelineClip::FadeCurveType fadeInShape = mimo::data::TimelineClip::FadeCurveType::ConstantPower;
        mimo::data::TimelineClip::FadeCurveType fadeOutShape = mimo::data::TimelineClip::FadeCurveType::ConstantPower;
        double loopCycleBeats = 4.0;
        double autoXfadeInBeats = 0.0;
        double autoXfadeOutBeats = 0.0;
        float gainL = 1.0f;
        float gainR = 1.0f;
        float pitchRatio = 1.0f;
        bool looped = false;
        bool reverse = false;
    };

    static void renderSingleAudioClip(const CompiledAudioClip& ac,
                                      float* outL,
                                      float* outR,
                                      int numSamples,
                                      double sampleRate,
                                      double bpm,
                                      double beatStart) noexcept;

    struct CompiledSnapshot
    {
        std::vector<CompiledMidiEvent> midiEvents;
        std::vector<CompiledAudioClip> audioClips;
    };

    struct ActiveVoiceNote
    {
        char nodeId[64] {};
        char fallbackInstId[64] {};
        int pitch = -1;
        bool active = false;
    };

    void recordActiveNote(const char* nodeId, const char* fallbackInstId, int pitch) noexcept;
    void clearActiveNote(const char* nodeId, int pitch) noexcept;

    std::atomic<const CompiledSnapshot*> activeSnapshot { nullptr };
    std::vector<std::unique_ptr<CompiledSnapshot>> retiredSnapshots;

    double lastWindowEndBeat = -1.0;
    uint64_t lastSyncedRevision = 0;
    bool hasPendingAudioLoads = false;
    std::vector<ActiveVoiceNote> activeNotes;
    std::unordered_set<std::string> requestedAudioPaths;
};

} // namespace mimo::audio
