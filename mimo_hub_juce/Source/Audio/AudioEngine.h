#pragma once

#include "AudioDSP.h"
#include "MicCaptureBus.h"
#include "GlobalTransport.h"
#include "TimelineRecorder.h"
#include "TimelinePlaybackEngine.h"
#include "SubGraphDspProcessor.h"
#include "Modules/Instruments/VocalAudioTrackNode.h"
#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <vector>
#include <memory>
#include <atomic>
#include <mutex>
#include <algorithm>
#include <array>
#include <functional>

namespace mimo::audio
{

// ============================================================================
// Struttura di Routing per Nodi e Cavi
// ============================================================================
struct NodeAudioRoute
{
    juce::String sourceNodeId;
    juce::String sourcePinId;
    juce::String targetNodeId;
    juce::String targetPinId;
    bool isModulation = false;
};

// ============================================================================
// Descrittore di un Nodo nel Grafo Audio (disaccoppiato dalla GUI)
// ============================================================================
struct NodeGraphDescriptor
{
    juce::String id;
    juce::String label;
    juce::String category;
    juce::String engine;
    juce::String catalogSourceId;
    bool isEffect = false;
    bool isInstrument = false;
    bool isHardware = false;
    bool isUtility = false;
    bool isTimelineTrackMember = false;
    bool isBypassed = false;
    int toneNumber = 0;
    juce::String sf2FilePath;
    juce::String vst3PluginId;
    juce::String vst3PluginPath;
    juce::String vst3StateBase64;
    int vst3MacroCount = 4;
    std::array<int, 8> vst3MacroParamIndices = { -1, -1, -1, -1, -1, -1, -1, -1 };
    juce::String luaScriptPath;
    juce::String luaScriptInline;
    juce::String sampleFilePath;
    juce::StringArray folderSamplePaths;
    int samplerMode = 0;
    bool samplerReverse = false;
    bool samplerLoop = false;
    int samplerSliceCount = 8;
    bool granularFreeze = false;
    std::array<juce::String, 8> padSamplePaths;
    std::vector<juce::String> mixerAutoMimoSourceIds;
    int mixerTotalChannels = 1;
};

// ============================================================================
// Motore Audio Modulare di MiMO Hub (C++20 / JUCE)
// Architettura V2: Grafo Dinamico di Processori DSP con Routing Reale
// Suddiviso in unit (.cpp) modulari per rispettare la regola Anti-Monolite.
// ============================================================================
class AudioEngine : public juce::AudioIODeviceCallback
{
public:
    struct GraphNode
    {
        juce::String id;
        juce::String label;
        juce::String category;
        juce::String engine;
        juce::String catalogSourceId;
        bool isInstrument = false;
        bool isHardware = false;
        bool isEffect = false;
        bool isUtility = false;
        bool isTimelineTrackMember = false;
        bool timelineTriggered = false;
        std::vector<juce::String> mixerAutoMimoSourceIds;
        int mixerTotalChannels = 1;

        bool isBypassed_unused_placeholder = false;
        bool hasExplicitBpmCable = false;
        bool hasExplicitChordCable = false;

        std::unique_ptr<NodeAudioProcessor> processor;
        std::atomic<bool> isBypassed { false };
        std::atomic<float> outputGain { 1.0f };
        std::atomic<float> dryWet { 1.0f };
        std::atomic<float> realtimePeak { 0.0f };

        // Buffer audio pre-allocati per rendering a 0 allocazioni real-time
        std::vector<float> bufferL;
        std::vector<float> bufferR;
        std::array<std::vector<float>, 5> subBuffersL;
        std::array<std::vector<float>, 5> subBuffersR;

        // Tracking Note MIDI & Stato Gate senza allocazioni sul thread audio
        std::atomic<int> heldMidiNotes { 0 };
        int lastSentMidiNotes[12] = { -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 };
        uint8_t lastSentMidiCount = 0;

        // V4.8.4: Sub-Graph Micro-DSP reale eseguibile per il Sub-Canvas del nodo
        std::unique_ptr<dsp::SubGraphDspProcessor> subGraphDsp;
    };

    AudioEngine();
    ~AudioEngine() override;

    // Lifecycle & Grafo Audio (AudioEngine.cpp)
    bool startAudio(int sampleRate = 48000, int bufferSize = 256);
    void stopAudio();
    void resetDSP(double sampleRate);
    void syncGraph(const std::vector<NodeGraphDescriptor>& descriptors, const std::vector<NodeAudioRoute>& routes);
    void syncGraphRoutes(const std::vector<NodeAudioRoute>& routes);
    void syncSubGraphDsp(const juce::String& nodeId, const std::vector<std::tuple<int, float, float>>& blocks);

    // Controlli Standard V2 per Nodo
    void setNodeBpm(const juce::String& nodeId, float newBpm);
    void setNodeSteps(const juce::String& nodeId, int newSteps);
    void setNodeChord(const juce::String& nodeId, int rootNote, int chordType);
    void setGlobalChord(int rootNote, int chordType);
    void setTargetMidiNote(const juce::String& nodeId, int midiNote);
    void setNodeToneNumber(const juce::String& nodeId, int toneNumber, bool applyDefaultEnvelope = true);
    bool loadNodeSoundFont(const juce::String& nodeId, const juce::File& file, juce::String& outSummary);
    void clearNodeSoundFont(const juce::String& nodeId);

    void setNodeTriggerMode(const juce::String& nodeId, bool resetMode);
    void setNodeVolume(const juce::String& nodeId, float gainLinear);
    void setNodeDryWet(const juce::String& nodeId, float mixNormalized);
    void setNodeBypass(const juce::String& nodeId, bool isBypassed);
    bool getNodeBypass(const juce::String& nodeId) const;
    std::vector<std::shared_ptr<GraphNode>> getGraphNodesSnapshot() const;
    float getNodePeak(const juce::String& nodeId) const;
    float getNodeModulationValue(const juce::String& nodeId, const juce::String& pinId = "mod:out") const;

    int getLooperStateForNode(const juce::String& nodeId) const;
    float getLooperPlayheadForNode(const juce::String& nodeId) const;
    bool getLooperReverseForNode(const juce::String& nodeId) const;
    bool getLooperHalfSpeedForNode(const juce::String& nodeId) const;
    int getSequencerStepForNode(const juce::String& nodeId) const;
    int getSequencerStepCountForNode(const juce::String& nodeId) const;
    void setSequencerStepValue(const juce::String& nodeId, int stepIdx, float normVal);
    float getSequencerStepValue(const juce::String& nodeId, int stepIdx) const;
    void toggleSequencerPlay(const juce::String& nodeId);

    // ========================================================================
    // Bridge VST3, Lua 5.4, SoundFont Bank & Stage 14 (AudioEngineBridges.cpp)
    // ========================================================================
    struct Vst3BridgeStatusSnapshot
    {
        dsp::PluginBridgeState state = dsp::PluginBridgeState::Empty;
        juce::String pluginName;
        juce::String statusMsg { "Nessun plugin VST3 selezionato" };
        juce::String pluginId;
        juce::String pluginPath;
        bool isInstrument = false;
        bool hasEditor = false;
        int learnSlot = -1;
        int macroCount = 4;
    };

    std::shared_ptr<GraphNode> findGraphNodeSafe(const juce::String& nodeId) const;
    std::shared_ptr<GraphNode> findGraphNodeTryLock(const juce::String& nodeId) const;
    Vst3BridgeStatusSnapshot getVst3StatusSnapshot(const juce::String& nodeId) const;
    bool tryGetVst3StatusSnapshot(const juce::String& nodeId, Vst3BridgeStatusSnapshot& outSnap) const;
    std::vector<dsp::Vst3ParamChoice> getVst3AvailableParameters(const juce::String& nodeId) const;
    void loadVst3OnNode(const juce::String& nodeId, const dsp::ExternalPluginDescriptor& desc);
    void unloadVst3OnNode(const juce::String& nodeId);
    void setVst3NodeMacroCount(const juce::String& nodeId, int count);
    void setVst3NodeLearnSlot(const juce::String& nodeId, int slot);
    void assignVst3NodeMacroParam(const juce::String& nodeId, int macroSlot, int paramIdx);
    juce::String captureVst3NodeStateBase64(const juce::String& nodeId) const;
    bool pollVst3UiSync(const juce::String& nodeId,
                        Vst3BridgeStatusSnapshot& outSnap,
                        std::array<dsp::Vst3MacroUiState, dsp::Vst3BridgeProcessor::kMaxMacros>& outMacros,
                        std::array<int, dsp::Vst3BridgeProcessor::kMaxMacros>& outIndices);
    bool withVst3BridgeForNode(const juce::String& nodeId,
                               std::function<void(dsp::Vst3BridgeProcessor&)> fn);

    dsp::LuaUiSnapshot getLuaUiSnapshot(const juce::String& nodeId) const;
    int getLuaUiVersion(const juce::String& nodeId) const;
    juce::String getLuaSourceText(const juce::String& nodeId) const;
    juce::String getLuaScriptPath(const juce::String& nodeId) const;
    bool loadLuaScriptOnNode(const juce::String& nodeId, const juce::File& file);
    bool loadLuaTextOnNode(const juce::String& nodeId, const juce::String& code, const juce::String& sourcePath);
    bool reloadLuaNode(const juce::String& nodeId);
    void clearLuaNode(const juce::String& nodeId);
    void toggleLuaPlay(const juce::String& nodeId);

    bool isNodeUsingSoundFont(const juce::String& nodeId) const;
    bool isNodeUsingCustomSoundFont(const juce::String& nodeId) const;
    int getNodeSoundFontPresetCount(const juce::String& nodeId) const;
    void pollInstrumentBankCaches();
    juce::String getNodeSoundFontName(const juce::String& nodeId) const;
    int sendProgramChangeFromAllKeyboards(int bank, int gmProgram);

    struct HarmonicUiTelemetry
    {
        int root = 0;
        int scaleIdx = 0;
        int confidencePct = 88;
        int chordRoot = 0;
        int chordType = 0;
        int lastNotePc = 0;
        uint16_t scaleMask = 0;
        uint16_t chordMask = 0;
        float tension = 0.0f;
        bool autoKey = true;
        bool melodyPass = false;
        float pitchHeat[12]{};
        dsp::HarmonicDirectorNode::ChordSuggestion suggestions[4]{};
    };

    HarmonicUiTelemetry getHarmonicUiState(const juce::String& nodeId) const;
    void harmonicAction(const juce::String& nodeId, const juce::String& action, int arg = 0);

    struct ClockedUiTelemetry
    {
        float bpm = 120.0f;
        bool playing = true;
        int ratioIdx[3]{ 5, 7, 9 };
        float ledGlow[3]{ 0.0f, 0.0f, 0.0f };
    };

    ClockedUiTelemetry getClockedUiState(const juce::String& nodeId) const;
    void clockedAction(const juce::String& nodeId, const juce::String& action, int ch = 0, int delta = 0);

    struct PhraseUiTelemetry
    {
        float bpm = 120.0f;
        bool playing = false;
        bool loopSong = true;
        int activeBlocks = 4;
        int beatsPerBar = 4;
        int currentBlock = 0;
        int currentBar = 0;
        int currentBeat = 0;
        float progress = 0.0f;
        dsp::PhraseDirectorNode::SongBlock blocks[dsp::PhraseDirectorNode::kMaxBlocks]{};
    };

    PhraseUiTelemetry getPhraseUiState(const juce::String& nodeId) const;
    void phraseAction(const juce::String& nodeId, const juce::String& action, int idx = 0, int delta = 0);
    int pollPendingSceneSwitchSlot();
    bool pollAnyActiveDirectorOrClock() const;

    // ========================================================================
    // Trigger, Modulazioni & Audio Callback (AudioEngineTriggers / Callback)
    // ========================================================================
    void triggerInstrument(const juce::String& targetNodeId, int subVoice, float velocity, bool recordToTimeline = true);
    void triggerTimelinePreviewNote(const juce::String& nodeId, int midiNote, float velocity, bool isNoteOn);
    void triggerMidiFromAllKeyboards(int midiNote, float velocity, bool isNoteOn);
    void triggerMidiFromSource(const juce::String& sourceId, int midiNote, float velocity, bool isNoteOn);

    struct TargetAction { juce::String nodeId; int voiceIdx = 0; };
    void triggerFromSource(const juce::String& sourceId, int subVoice, float velocity,
                           bool isSecondary = false, const juce::String& sourcePinId = {});

    void pushMicrophoneAudio(const float* monoIn, int numSamples, double sourceSampleRate = 48000.0) noexcept;
    int pushMicrophoneChannels(const float* const* channels, int numChannels, int numSamples,
                               double sourceSampleRate = 48000.0, float* outMonoScratch = nullptr, int scratchCap = 0) noexcept;
    void setMicRealtimeStateLockFree(float pitchCv, float envCv, float gate, bool triggered, float trigVel) noexcept
    {
        micBus.setRealtimeModulation(pitchCv, envCv, gate, triggered, trigVel);
    }
    MicCaptureBus& getMicBus() noexcept { return micBus; }
    const MicCaptureBus& getMicBus() const noexcept { return micBus; }
    int getMicRingWriteIndex() const noexcept { return samplerRecWriteIdx.load(std::memory_order_acquire); }
    void captureMicRingSnippet(int startWriteIdx, const juce::String& sampleKey);
    void setModulation(const juce::String& nodeId, const juce::String& paramKey, float valueNorm);
    void setModulation(const juce::String& paramKey, float valueNorm);
    void setHand3D(float x, float y, float z, bool isPresent);
    void setHandFingers(const std::array<float, 5>& fingers, float fist, float tilt, bool isPresent);

    void setMasterVolume(float gain) { masterGain.store(juce::jlimit(0.0f, 2.0f, gain)); }
    float getMasterPeak() const noexcept { return masterPeak.load(); }
    void setMasterMonoCheck(bool enabled) noexcept { masterMonoCheck.store(enabled, std::memory_order_release); }
    bool isMasterMonoCheck() const noexcept { return masterMonoCheck.load(std::memory_order_acquire); }
    void setMasterLimiterEnabled(bool enabled) noexcept { masterLimiterEnabled.store(enabled, std::memory_order_release); }
    bool isMasterLimiterEnabled() const noexcept { return masterLimiterEnabled.load(std::memory_order_acquire); }
    float getMasterLimiterGrDb() const noexcept { return masterLimiterGrDb.load(std::memory_order_relaxed); }
    bool renderOfflineTimelineToBuffer(const mimo::data::TimelineProject& proj,
                                       juce::AudioBuffer<float>& outBuffer,
                                       double sampleRate,
                                       double startBeat,
                                       double endBeat,
                                       double tailSeconds,
                                       const juce::String& soloTrackId = {});
    bool isRunning() const noexcept { return isAudioRunning; }

    GlobalTransport& getGlobalTransport() noexcept { return transport; }
    const GlobalTransport& getGlobalTransport() const noexcept { return transport; }
    TimelineRecorder& getTimelineRecorder() noexcept { return timelineRecorder; }
    TimelinePlaybackEngine& getTimelinePlaybackEngine() noexcept { return timelinePlaybackEngine; }
    void setPlaybackContext(bool inTimelineTab, bool ghostHandsOn) noexcept
    {
        timelineTabActive.store(inTimelineTab, std::memory_order_release);
        studioGhostActive.store(ghostHandsOn, std::memory_order_release);
    }
    void silenceStudioLiveVoices() noexcept { studioSilencePending.store(true, std::memory_order_release); }
    double getCurrentSampleRate() const noexcept { return currentSampleRate; }
    void triggerPanic() noexcept { panicPending.store(true, std::memory_order_release); }

    // V4.7.4: Audio & MIDI Studio (Multi-Canale, Cue 3-4, CPU/XRuns, PDC & Audition)
    struct AudioStudioStatus
    {
        juce::String deviceTypeName { "Windows Audio" };
        juce::String deviceName { "Default" };
        double sampleRate = 48000.0;
        int bufferSize = 256;
        int activeInputChannels = 2;
        int activeOutputChannels = 2;
        float cpuUsagePercent = 0.0f;
        int xrunCount = 0;
        bool cueOutputEnabled = false;
        bool pdcEnabled = true;
        int totalPdcSamples = 0;
        std::array<float, 4> inputPeaks { 0.0f, 0.0f, 0.0f, 0.0f };
    };
    AudioStudioStatus getAudioStudioStatus() const;
    void cycleAudioDeviceType();
    void cycleSampleRate();
    void cycleBufferSize();
    juce::StringArray getAvailableAudioDeviceTypes() const;
    bool setAudioDeviceType(const juce::String& typeName);
    juce::Array<double> getAvailableSampleRates() const;
    bool setSampleRate(double rate);
    juce::Array<int> getAvailableBufferSizes() const;
    bool setBufferSize(int bufferSize);
    void toggleMultiChannelStudioIo();
    void setCueOutputEnabled(bool enabled) noexcept { cueOutputEnabled.store(enabled, std::memory_order_release); }
    void setPdcEnabled(bool enabled) noexcept { pdcEnabled.store(enabled, std::memory_order_release); }
    void resetXRunCounter() noexcept { xrunCounter.store(0, std::memory_order_release); }
    void triggerAuditionTone(const juce::String& nameHint, bool isEffect) noexcept;

    void audioDeviceAboutToStart(juce::AudioIODevice* device) override;
    void audioDeviceStopped() override {}
    void audioDeviceIOCallbackWithContext(const float* const* inputChannelData,
                                          int numInputChannels,
                                          float* const* outputChannelData,
                                          int numOutputChannels,
                                          int numSamples,
                                          const juce::AudioIODeviceCallbackContext& context) override;

    void setEyeFingerSound(int globalIndex, int soundId);
    int getEyeFingerSound(int globalIndex) const;
    void triggerSoundById(int soundId, float velocity);

private:
    void updateExplicitSyncFlagsLocked() noexcept;
    void panicRemovedMidiTargetsLocked(const std::vector<NodeAudioRoute>& newRoutes) noexcept;
    void applyAmbientSyncLocked(bool forcePlayState, bool forceRewind, bool forceBpmKey) noexcept;
    void syncAllSequencersToBeatLocked(double beatPos, float bpm, bool forceSync) noexcept;
    void propagateBpmSyncLocked(const juce::String& sourceNodeId, float newBpm) noexcept;
    void propagateChordSyncLocked(const juce::String& sourceNodeId, int rootNote, int chordType) noexcept;
    void propagateStyleSyncLocked(const juce::String& sourceNodeId, const dsp::styles::StyleContextSnapshot& ctx) noexcept;
    bool hasIncomingPinRouteLocked(const juce::String& targetNodeId, const juce::String& targetPinPrefix) const noexcept;

    GlobalTransport transport;
    TimelineRecorder timelineRecorder;
    TimelinePlaybackEngine timelinePlaybackEngine;
    std::atomic<bool> timelineTabActive { false };
    std::atomic<bool> studioGhostActive { false };
    std::atomic<bool> studioSilencePending { false };
    std::atomic<bool> panicPending { false };
    bool prevBlockLoopWrapped = false;
    bool prevStudioGhostActive = false;
    bool prevInTimelineTab = false;
    static bool isAudioCableRoute(const NodeAudioRoute& r) noexcept;
    static const float* getRouteBufferL(const GraphNode& src, const juce::String& sourcePinId) noexcept;
    static const float* getRouteBufferR(const GraphNode& src, const juce::String& sourcePinId) noexcept;
    void releasePreviousMidiNotes(GraphNode& src) noexcept;
    void applyMicRealtimeStateLocked(double blockBeatStart, bool globalRecActive) noexcept;

    template <typename Fn>
    void forEachMidiOutTarget(const GraphNode& src, Fn&& fn) noexcept
    {
        for (const auto& r : activeRoutes)
        {
            if (r.sourceNodeId != src.id)
                continue;
            if (r.sourcePinId != "midi:out" && r.sourcePinId != "note:out")
                continue;

            if (r.targetNodeId == "rockpi")
            {
                for (const auto& rHw : activeRoutes)
                {
                    if (rHw.sourceNodeId == "rockpi" && !rHw.isModulation && !rHw.sourcePinId.startsWith("audio:"))
                    {
                        for (auto& target : graphNodes)
                            if (target->id == rHw.targetNodeId && target->isInstrument && target->processor != nullptr)
                                fn(*target->processor, target->id.toRawUTF8());
                    }
                }
            }
            else
            {
                for (auto& target : graphNodes)
                {
                    if (target->id == r.targetNodeId && target->processor != nullptr)
                        fn(*target->processor, target->id.toRawUTF8());
                }
            }
        }
    }

    void sendMidiNotesToTargets(GraphNode& src, const int* notes, int count, float velocity) noexcept;
    void dispatchSingleMidiEventToTargets(GraphNode& src, int midiNote, float velocity, bool isNoteOn) noexcept;
    void dispatchTriggerPin(const juce::String& sourceNodeId, const juce::String& matchPinId,
                            int defaultVoiceIdx, float velocity, float pitchCv = -1.0f) noexcept;

    struct TriggerEvent
    {
        juce::String targetNodeId;
        int subVoice = 0;
        float velocity = 0.8f;
        int midiNote = -1;
        bool isNoteOff = false;
        bool fromTimeline = false;
    };

    std::unique_ptr<juce::AudioDeviceManager> deviceManager;
    bool isAudioRunning = false;
    double currentSampleRate = 48000.0;

    mutable std::mutex graphMutex;
    std::vector<std::shared_ptr<GraphNode>> graphNodes;
    std::vector<NodeAudioRoute> activeRoutes;

    std::mutex triggerMutex;
    std::vector<TriggerEvent> pendingTriggers;

    dsp::AnalogDrumKit drumKit;
    dsp::MelodicSynthVoice synthVoice;
    dsp::MelodicSynthVoice subVoice;
    dsp::SVF_ZDF svfFilterL;
    dsp::SVF_ZDF svfFilterR;
    dsp::StereoTapeDelay tapeDelay;
    dsp::LushReverb reverb;

    std::atomic<int> eyeFingerSound0 { 0 };
    std::atomic<int> eyeFingerSound1 { 1 };
    std::atomic<int> eyeFingerSound2 { 2 };
    std::atomic<int> eyeFingerSound3 { 3 };
    std::atomic<int> eyeFingerSound4 { 4 };
    std::atomic<int> eyeFingerSound5 { 5 };
    std::atomic<int> eyeFingerSound6 { 6 };
    std::atomic<int> eyeFingerSound7 { 10 };

    std::atomic<float> masterGain { 1.20f };
    std::atomic<float> masterPeak { 0.0f };
    std::atomic<bool> masterMonoCheck { false };
    std::atomic<bool> masterLimiterEnabled { true };
    std::atomic<float> masterLimiterGrDb { 0.0f };
    float masterLimiterEnv = 0.0f;
    std::atomic<bool> offlineRenderInProgress { false };

    std::atomic<float> filterCutoffHz { 4500.0f };
    std::atomic<float> filterReso { 1.2f };

    std::atomic<float> delayTimeMs { 320.0f };
    std::atomic<float> delayFeedback { 35.0f };
    std::atomic<float> delayWetMix { 25.0f };

    std::atomic<float> reverbRoomSize { 65.0f };
    std::atomic<float> reverbWetMix { 25.0f };

    MicCaptureBus micBus;
    MicCaptureBus::Consumer hwMicConsumer;
    MicCaptureBus::Consumer timelineMicConsumer;
    MicCaptureBus::Consumer vocalTrackConsumer;
    MicCaptureBus::Consumer windHarpConsumer;
    uint64_t vocalSketchRawCursor = 0;

    // Buffer dedicato per ● REC esplicito dei Sampler (scritto da pushMicrophoneChannels, zero race con audio callback)
    static constexpr int kSamplerRecMaxSamples = 48000 * 30;
    std::vector<float> samplerRecBuffer;
    std::atomic<int> samplerRecWriteIdx { 0 };
    std::atomic<double> lastMicSampleRate { 48000.0 };
    std::atomic<uint64_t> totalSamplesProcessed { 0 };

private:

    // V4.7.4: Telemetria & Routing Cue/PDC/Audition
    std::atomic<bool> cueOutputEnabled { false };
    std::atomic<bool> pdcEnabled { true };
    std::atomic<int> totalPdcSamples { 0 };
    std::atomic<int> xrunCounter { 0 };
    std::array<std::atomic<float>, 4> inputChPeaks {};
    std::atomic<int> auditionSamplesRemaining { 0 };
    std::atomic<float> auditionFreqHz { 261.63f };
    std::atomic<bool> auditionIsPerc { false };
    float auditionPhase = 0.0f;
};

} // namespace mimo::audio
