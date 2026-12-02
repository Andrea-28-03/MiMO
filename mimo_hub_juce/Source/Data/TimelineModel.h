#pragma once

#include <juce_core/juce_core.h>
#include <juce_graphics/juce_graphics.h>
#include <array>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace mimo::data
{

struct TimelineMidiNote
{
    uint64_t id = 0;
    int pitch = 60;         // 0..127
    float velocity = 0.85f; // 0..1
    double startBeat = 0.0; // relative to parent clip startBeat (>= 0)
    double lengthBeats = 0.5;
    int channel = 1;
    bool muted = false;
};

struct TimelineAutomationPoint
{
    double beatPos = 0.0;   // absolute song beat
    float value = 0.5f;     // normalized 0..1
    float tension = 0.0f;   // -1..+1 curve tension toward next point
    bool stepHold = false;
};

struct AutomationSubLane
{
    juce::String id;
    juce::String paramKey;
    juce::String label;
    juce::String targetNodeId; // vuoto = trk.nodeId; valorizzato per NestedEffect / SongMixer
    juce::String sourceLabel;  // es. "Mano DX (Y)"
    juce::Colour colour { 0xFF38BDF8 };
    float rangeMin = 0.0f;
    float rangeMax = 1.0f;

    bool armedForWrite = false;
    bool visible = false;
    bool bypassed = false;

    // Step 4: Touch-to-Override & Ghost state (runtime/transient)
    bool ghostOverridden = false;
    float liveOverrideValue = 0.5f;
    double overrideStartBeat = 0.0;
    double lastWriteBeat = -1.0;

    std::vector<TimelineAutomationPoint> points;

    float evaluate(double beatPos) const noexcept;
    void insertPoint(double beatPos, float normVal, float tension = 0.0f, bool snapReplaceNear = true);
    void insertOverwritePoint(double beatPos, float normVal);
    void removePointAt(size_t idx);
    void thinPoints(double minBeatDelta = 0.0625, float minValDelta = 0.015f);
    void smartSimplify(float toleranceNorm = 0.025f);
};

struct TimelineClip
{
    enum class Type
    {
        Audio,
        Midi,
        Pattern,
        Automation
    };

    enum class FadeCurveType
    {
        Linear = 0,
        ConstantPower = 1,
        FastLog = 2,
        SlowExp = 3,
        SCurve = 4
    };

    static float evaluateFadeCurve(double normT, FadeCurveType shape) noexcept;

    juce::String id;
    juce::String name;
    Type type = Type::Midi;
    double startBeat = 0.0;
    double lengthBeats = 4.0;
    double offsetBeats = 0.0;
    bool muted = false;
    bool looped = false;
    bool reverse = false;
    double loopCycleBeats = 4.0;
    float pitchSemitones = 0.0f;
    double fadeInBeats = 0.0;
    double fadeOutBeats = 0.0;
    FadeCurveType fadeInShape = FadeCurveType::ConstantPower;
    FadeCurveType fadeOutShape = FadeCurveType::ConstantPower;
    float gain = 1.0f;

    juce::String audioFilePath;
    std::vector<float> waveformPeaks;

    std::vector<TimelineMidiNote> midiNotes;
    int patternVariant = 0;
    juce::String sharedPatternId;

    // Multi-take comping
    int takeGroupId = 0;
    int takeIndex = 0;
    bool isActiveCompTake = true;

    juce::Colour colour { 0xFFD99B26 };
};

struct TimelineTrack
{
    enum class Kind
    {
        MidiInstrument,
        AudioMic,
        GroupBus,
        Master,
        Hardware
    };

    juce::String id;
    juce::String nodeId; // 1:1 link to Studio CanvasNode
    juce::String name;
    juce::Colour colour { 0xFFD99B26 };
    Kind kind = Kind::MidiInstrument;

    bool recordArmed = false;
    bool solo = false;
    bool mute = false;
    bool lockEdit = false;

    bool expandedAutomation = false;
    bool expandedTakes = false;

    float volume = 1.0f; // 0..1.5 linear
    float pan = 0.0f;    // -1..+1
    float laneHeightPx = 68.0f;

    int folderDepth = 0;
    juce::String parentGroupId;
    bool folderCollapsed = false;

    // M1: SongMixer Gate, FX Chain & Input Sources
    juce::String mixerNodeId;
    int mixerChannelIndex = -1;
    bool disconnectedFromMixer = false;
    std::vector<juce::String> fxNodeIds;
    std::vector<juce::String> fxNodeLabels;
    std::vector<juce::String> attachedInstrumentIds;
    std::vector<juce::String> attachedInstrumentLabels;
    std::vector<juce::String> inputSources;

    std::vector<TimelineClip> clips;
    std::vector<AutomationSubLane> automationLanes;

    AutomationSubLane* findAutomationLane(const juce::String& paramKey, const juce::String& targetNodeId = {}) noexcept;
    const AutomationSubLane* findAutomationLane(const juce::String& paramKey, const juce::String& targetNodeId = {}) const noexcept;
    AutomationSubLane& getOrCreateAutomationLane(const juce::String& paramKey,
                                                 const juce::String& label,
                                                 juce::Colour col,
                                                 const juce::String& targetNodeId = {},
                                                 const juce::String& sourceLabel = {});
};

struct TimelineSection
{
    juce::String id;
    juce::String name = "Sezione";
    double startBeat = 0.0;
    double lengthBeats = 16.0;
    int chordRoot = 0;
    int chordType = 0;
    juce::Colour colour { 0xFFD99B26 };
    int sceneSlot = -1;
    std::unordered_map<juce::String, int> trackVariants;
};

struct GhostParamVisualState
{
    float ghostValue = 0.5f;
    float activeValue = 0.5f;
    bool hasAutomation = false;
    bool overridden = false;
    bool writing = false;
};

struct SavedGestureClip
{
    juce::String id;
    juce::String name;
    double lengthBeats = 4.0;
    juce::Colour colour { 0xFF00ACC1 };
    std::vector<TimelineAutomationPoint> points;
};

/**
 * TimelineProject (Modello Unificato Timeline, Automazioni & Ghost Hands)
 * Sostituisce SongMapManager + AutomationManager in un'unica timeline beat-accurate.
 */
class TimelineProject
{
public:
    int version = 1;
    bool ghostHandsEnabled = false; // SPENTO di default (Step 4)
    bool proMode = false;           // Base | Pro (default Base)
    bool punchInOutEnabled = false;
    double punchInBeat = 0.0;
    double punchOutBeat = 16.0;
    bool showAllAutomation = false;
    double snapBeats = 0.0;         // 0.0 = Adaptive Auto Snap
    bool snapEnabled = true;
    bool snapMagnetic = false;
    int recMode = 0;                // 0 = Overdub, 1 = Take Comping
    bool autoCrossfade = true;
    bool rippleEdit = false;
    bool showSectionsTrack = true;
    bool showChordsTrack = false;
    bool showTempoTrack = false;
    bool showMarkersTrack = false;

    uint64_t nextUid = 1;
    int nextTakeGroupId = 1;
    uint64_t revision = 1;

    std::vector<TimelineSection> sections;
    std::vector<TimelineTrack> tracks;
    std::vector<SavedGestureClip> savedGestures;

    // Runtime Ghost state for Studio overlay (populated by timerCallback)
    std::unordered_map<juce::String, GhostParamVisualState> ghostVisualStates;

    TimelineProject();

    void clearAndInitDefaults();
    uint64_t allocateUid() noexcept { return nextUid++; }
    void bumpRevision() noexcept { ++revision; }

    TimelineTrack* findTrackByNodeId(const juce::String& nodeId) noexcept;
    const TimelineTrack* findTrackByNodeId(const juce::String& nodeId) const noexcept;
    TimelineTrack* findTrackOwningNode(const juce::String& nodeId) noexcept;
    const TimelineTrack* findTrackOwningNode(const juce::String& nodeId) const noexcept;
    TimelineTrack* findTrackById(const juce::String& trackId) noexcept;

    TimelineTrack& ensureTrackForNode(const juce::String& nodeId,
                                      const juce::String& name,
                                      juce::Colour colour,
                                      TimelineTrack::Kind kind,
                                      const juce::String& groupId = {});

    void removeOrphanTracks(const std::vector<juce::String>& validNodeIds);

    double getMaxBeatLength() const noexcept;
    const TimelineSection* findSectionAtBeat(double beatPos) const noexcept;
    void addSection(const juce::String& name, double lengthBeats = 16.0, juce::Colour col = juce::Colour(0xFFD99B26));

    void recordAutomationPoint(const juce::String& nodeId,
                               const juce::String& paramKey,
                               const juce::String& label,
                               juce::Colour colour,
                               double beatPos,
                               float normVal,
                               bool markWriteArmed = true,
                               const juce::String& targetNodeId = {},
                               const juce::String& sourceLabel = {});

    void setGhostOverride(const juce::String& nodeId,
                          const juce::String& paramKey,
                          float liveNormVal,
                          double beatPos);

    void clearOverrideForParam(const juce::String& nodeId, const juce::String& paramKey) noexcept;
    void clearAllOverrides() noexcept;
    void finalizeRecordedAutomation();
    bool hasAnyOverride() const noexcept;
    bool hasAnyAutomationData() const noexcept;

    void setActiveTakeInGroup(TimelineTrack& track, int takeGroupId, const juce::String& activeClipId);

    bool isClipLinked(const juce::String& clipId) const noexcept;
    void syncLinkedPatternFrom(const juce::String& sourceClipId);
    bool makeClipUnique(const juce::String& clipId);

    static double computeAdaptiveSnap(double pixelsPerBeat, bool altPressed, double manualSnapBeats) noexcept;
    double effectiveSnapGrid(double pixelsPerBeat, bool altPressed) const noexcept;
    static double snapBeat(double beat, double snapGrid) noexcept;
    static juce::String makeGhostKey(const juce::String& nodeId, const juce::String& paramKey);

    juce::var toVar() const;
    void fromVar(const juce::var& v);
    void importLegacySongMapAndAutomation(const juce::var& songMapVar, const juce::var& automationVar);
};

} // namespace mimo::data
