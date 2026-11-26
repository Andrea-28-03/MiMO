#pragma once

#include "../../NodeAudioProcessor.h"
#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include <array>
#include <atomic>
#include <memory>
#include <mutex>

struct lua_State;
struct lua_Debug;

namespace mimo::dsp
{

enum class LuaScriptState
{
    Empty = 0,
    Active = 1,
    SyntaxError = 2,
    RuntimeError = 3
};

struct LuaParamSnapshot
{
    bool registered = false;
    juce::String label;
    float normValue = 0.5f;
    float minVal = 0.0f;
    float maxVal = 1.0f;
};

struct LuaUiSnapshot
{
    LuaScriptState state = LuaScriptState::Empty;
    juce::String scriptName { "Script Lua 5.4" };
    juce::String scriptAuthor { "Community" };
    juce::String scriptLicense { "MIT" };
    juce::String scriptMode { "sequencer" };
    juce::String scriptPath;
    juce::String errorMessage;
    bool hasFallbackActive = false;
    bool hasReloadWarning = false;
    bool isPlaying = true;
    int currentStep = 0;
    std::array<LuaParamSnapshot, 4> params;
};

// ============================================================================
// LuaScriptNode: Sandbox Real-Time Lua 5.4 (MIT) per Sequencer / MIDI FX / Control
// - Zero allocazioni o mutex bloccanti sul thread audio (`processBlock`)
// - Hook anti-loop infinito (`LUA_MASKCOUNT`) + Zero librerie `os`/`io`/`debug`
// - Conservazione sicura dell'ultimo script valido su errori di sintassi al reload
// ============================================================================
class LuaScriptNode : public mimo::audio::NodeAudioProcessor
{
public:
    static constexpr int kMaxLuaParams = 4;
    static constexpr int kQueueCap = 128;
    static constexpr int kMaxTimedNotes = 32;
    static constexpr int kInstructionLimit = 100000;
    static constexpr int kInstructionHookStep = 5000;

    explicit LuaScriptNode(bool enableWorkerThread = true);
    ~LuaScriptNode() override;

    void reset(double sampleRate) override;
    void processBlock(float* left, float* right, int numSamples) override;
    void trigger(int voiceIndex, float velocity) override;
    void noteOff() override;
    void triggerMidiNote(int midiNote, float velocity) noexcept override;
    void releaseMidiNote(int midiNote) noexcept override;
    void setParameter(const juce::String& paramKey, float normalizedValue) override;
    void setBpm(float newBpm) override;
    float getBpm() const noexcept override { return masterBpm.load(std::memory_order_acquire); }
    float getModulationValue(const juce::String& pinId = "mod:out") const noexcept override;

    // Gestione script & reload sicuro
    bool loadScriptText(const juce::String& codeText,
                        const juce::String& sourcePath = {},
                        bool preserveParamValues = false);
    bool loadScriptFile(const juce::File& luaFile, bool preserveParamValues = false);
    bool reloadCurrentFile();
    void clearScript();
    void setPlaying(bool play) noexcept { playing.store(play, std::memory_order_release); }
    bool isPlaying() const noexcept { return playing.load(std::memory_order_acquire); }

    // Consumazione Lock-Free lato AudioEngine (dopo processBlock)
    bool pullPendingTrigger(int& outChannel, float& outVelocity) noexcept;
    bool pullPendingMidiEvent(int& outMidiNote, float& outVelocity, bool& outIsNoteOn) noexcept;

    // Stato per UI & test
    LuaUiSnapshot getUiSnapshot() const;
    juce::String getCurrentSourceText() const;
    juce::String getScriptPath() const;
    bool hasErrorBanner() const noexcept;
    int getUiSyncVersion() const noexcept { return uiVersion.load(std::memory_order_acquire); }

    // Modalita deterministica per test unitari offline (evita sleep/jitter thread)
    void setAsyncWorkerEnabled(bool enabled);
    void flushEventsSyncForTest();

private:
    struct InEvent
    {
        enum class Kind : uint8_t { Tick = 0, Trigger = 1, NoteOn = 2, NoteOff = 3, Cv = 4 };
        Kind kind = Kind::Tick;
        int a = 0;        // stepIndex / voiceIndex / midiNote
        float f0 = 0.0f;  // velocity / cv
        double beatPos = 0.0;
        float dt = 0.0f;
    };

    struct OutEvent
    {
        enum class Kind : uint8_t { Trigger = 0, Note = 1, Cv = 2 };
        Kind kind = Kind::Trigger;
        int indexOrNote = 0;
        float value = 0.0f;
        int durationMs = 200;
    };

    struct PendingTriggerRt
    {
        int channel = 1;
        float velocity = 0.8f;
    };

    struct PendingMidiRt
    {
        int midiNote = 60;
        float velocity = 0.8f;
        bool isNoteOn = true;
    };

    struct ActiveTimedNote
    {
        int midiNote = 0;
        int remainingSamples = 0;
        bool active = false;
    };

    class LuaWorkerThread;

    // Queues Lock-Free RT <-> Worker (zero allocazioni dinamiche in RT)
    juce::AbstractFifo inFifo { kQueueCap };
    std::array<InEvent, kQueueCap> inRing {};

    juce::AbstractFifo outFifo { kQueueCap };
    std::array<OutEvent, kQueueCap> outRing {};

    // Output buffer consumati da AudioEngine sul thread audio dopo processBlock
    std::array<PendingTriggerRt, 32> rtTriggers {};
    int rtTriggerRead = 0;
    int rtTriggerWrite = 0;

    std::array<PendingMidiRt, 64> rtMidi {};
    int rtMidiRead = 0;
    int rtMidiWrite = 0;

    std::array<ActiveTimedNote, kMaxTimedNotes> timedNotes {};

    // Parametri & Modulation atomici (lock-free)
    std::array<std::atomic<float>, kMaxLuaParams> paramNorm {};
    std::array<std::atomic<float>, 2> cvOut { 0.0f, 0.0f };
    std::atomic<double> audioSampleRate { 48000.0 };
    std::atomic<float> masterBpm { 120.0f };
    std::atomic<bool> playing { true };
    std::atomic<int> displayedStep { 0 };
    std::atomic<int> uiVersion { 1 };
    std::atomic<LuaScriptState> scriptState { LuaScriptState::Empty };
    std::atomic<bool> hasFallback { false };
    std::atomic<bool> hasWarning { false };
    std::atomic<bool> scriptHasOnTick { false };

    // Orologio audio interno (owned esclusivamente dal thread audio / reset)
    double stepSamplePhase = 0.0;
    int64_t stepCounter = 0;
    double elapsedBeats = 0.0;
    float lastCvIn = -1.0f;

    // Stato protetto da vmMutex (usato SOLO da UI reload + Worker, MAI dal thread audio!)
    mutable std::mutex vmMutex;
    lua_State* activeVm = nullptr;
    bool callbackFaulted = false;
    int instructionCounter = 0;
    std::array<LuaParamSnapshot, kMaxLuaParams> paramMeta {};
    juce::String scriptName { "Script Lua 5.4" };
    juce::String scriptAuthor { "Community" };
    juce::String scriptLicense { "MIT" };
    juce::String scriptMode { "sequencer" };
    juce::String scriptPath;
    juce::String scriptSourceText;
    juce::String errorMessage;

    bool isCandidateBuild = false;
    std::array<LuaParamSnapshot, kMaxLuaParams> candidateParams {};

    juce::WaitableEvent workerWakeEvent;
    std::unique_ptr<LuaWorkerThread> workerThread;
    std::atomic<bool> workerEnabled { true };

    void pushInEvent(const InEvent& ev) noexcept;
    void pushOutEventFromVm(const OutEvent& ev) noexcept;
    void pushRtTrigger(int channel, float velocity) noexcept;
    void pushRtMidi(int midiNote, float velocity, bool isNoteOn) noexcept;
    void drainPendingInEventsLocked();
    void dispatchEventLocked(const InEvent& ev);

    lua_State* createSandboxedVm();
    static juce::String formatLuaError(const char* rawErr);

    // Lua C API bindings & watchdog
    static LuaScriptNode* nodeFromState(lua_State* L);
    static void instructionHook(lua_State* L, lua_Debug* ar);
    static int luaParam(lua_State* L);
    static int luaGetParam(lua_State* L);
    static int luaGetParamScaled(lua_State* L);
    static int luaTrigger(lua_State* L);
    static int luaNote(lua_State* L);
    static int luaCv(lua_State* L);
    static int luaBpm(lua_State* L);
    static int luaTime(lua_State* L);
    static int luaScaleQuantize(lua_State* L);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LuaScriptNode)
};

} // namespace mimo::dsp
