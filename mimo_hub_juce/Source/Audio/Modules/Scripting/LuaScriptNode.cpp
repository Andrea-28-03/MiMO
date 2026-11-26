#include "LuaScriptNode.h"
#include "../../../Data/CommunityMarketplace.h"
#include <algorithm>
#include <cmath>

extern "C" {
#include "lua.h"
#include "lualib.h"
#include "lauxlib.h"
}

namespace mimo::dsp
{

namespace
{

// Tabella scale per mimo.scale_quantize (0=Chrom, 1=Maj, 2=Min, 3=PentMin, 4=Dorian, 5=Hirajoshi)
const int kScaleMasks[6][12] = {
    { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 }, // 0: Chromatic
    { 1, 0, 1, 0, 1, 1, 0, 1, 0, 1, 0, 1 }, // 1: Major
    { 1, 0, 1, 1, 0, 1, 0, 1, 1, 0, 1, 0 }, // 2: Natural Minor
    { 1, 0, 0, 1, 0, 1, 0, 1, 0, 0, 1, 0 }, // 3: Pentatonic Minor
    { 1, 0, 1, 1, 0, 1, 0, 1, 0, 1, 1, 0 }, // 4: Dorian
    { 1, 0, 1, 1, 0, 0, 0, 1, 1, 0, 0, 0 }  // 5: Hirajoshi
};

void* luaRegistryNodeKey()
{
    static char kNodeSentinel = 0;
    return &kNodeSentinel;
}

} // namespace

// ============================================================================
// Worker Thread Asincrono (disaccoppia esecuzione/GC Lua dal thread RT WASAPI)
// ============================================================================
class LuaScriptNode::LuaWorkerThread : public juce::Thread
{
public:
    explicit LuaWorkerThread(LuaScriptNode& ownerRef)
        : juce::Thread("MiMO Lua Script Worker"), owner(ownerRef)
    {
    }

    void run() override
    {
        while (!threadShouldExit())
        {
            owner.workerWakeEvent.wait(5);
            if (threadShouldExit())
                break;

            std::lock_guard<std::mutex> lock(owner.vmMutex);
            owner.drainPendingInEventsLocked();
        }
    }

private:
    LuaScriptNode& owner;
};

// ============================================================================
// Costruzione / Distruzione
// ============================================================================
LuaScriptNode::LuaScriptNode(bool enableWorkerThread)
{
    for (int i = 0; i < kMaxLuaParams; ++i)
    {
        paramNorm[static_cast<size_t>(i)].store(0.5f, std::memory_order_release);
        paramMeta[static_cast<size_t>(i)].label = "Param " + juce::String(i + 1);
    }

    workerEnabled.store(enableWorkerThread, std::memory_order_release);
    if (enableWorkerThread)
    {
        workerThread = std::make_unique<LuaWorkerThread>(*this);
        workerThread->startThread(juce::Thread::Priority::high);
    }
}

LuaScriptNode::~LuaScriptNode()
{
    if (workerThread != nullptr)
    {
        workerThread->signalThreadShouldExit();
        workerWakeEvent.signal();
        workerThread->stopThread(2000);
        workerThread.reset();
    }

    std::lock_guard<std::mutex> lock(vmMutex);
    if (activeVm != nullptr)
    {
        lua_close(activeVm);
        activeVm = nullptr;
    }
}

void LuaScriptNode::setAsyncWorkerEnabled(bool enabled)
{
    if (workerEnabled.load(std::memory_order_acquire) == enabled)
        return;

    if (!enabled && workerThread != nullptr)
    {
        workerThread->signalThreadShouldExit();
        workerWakeEvent.signal();
        workerThread->stopThread(2000);
        workerThread.reset();
    }
    workerEnabled.store(enabled, std::memory_order_release);
    if (enabled && workerThread == nullptr)
    {
        workerThread = std::make_unique<LuaWorkerThread>(*this);
        workerThread->startThread(juce::Thread::Priority::high);
    }
}

// ============================================================================
// NodeAudioProcessor Interface (100% Real-Time Lock-Free)
// ============================================================================
void LuaScriptNode::reset(double sr)
{
    audioSampleRate.store(sr > 1000.0 ? sr : 48000.0, std::memory_order_release);
    stepSamplePhase = 0.0;
    stepCounter = 0;
    elapsedBeats = 0.0;
    lastCvIn = -1.0f;
    displayedStep.store(0, std::memory_order_release);

    inFifo.reset();
    outFifo.reset();
    rtTriggerRead = rtTriggerWrite = 0;
    rtMidiRead = rtMidiWrite = 0;
    for (auto& tn : timedNotes)
        tn.active = false;
}

void LuaScriptNode::processBlock(float* /*left*/, float* /*right*/, int numSamples)
{
    if (numSamples <= 0)
        return;

    const double sr = audioSampleRate.load(std::memory_order_acquire);
    const float bpm = juce::jlimit(40.0f, 220.0f, masterBpm.load(std::memory_order_acquire));
    const bool isPlay = playing.load(std::memory_order_acquire);

    // 1. Auto note-off timers sui sample trascorsi
    for (auto& tn : timedNotes)
    {
        if (!tn.active)
            continue;
        tn.remainingSamples -= numSamples;
        if (tn.remainingSamples <= 0)
        {
            pushRtMidi(tn.midiNote, 0.0f, false);
            tn.active = false;
        }
    }

    // 2. Genera eventi clock (16th notes) quando active & playing & script definisce on_tick
    if (isPlay && scriptState.load(std::memory_order_acquire) == LuaScriptState::Active
        && scriptHasOnTick.load(std::memory_order_acquire))
    {
        const double samplesPerSixteenth = sr * 60.0 / (static_cast<double>(bpm) * 4.0);
        const float dtSec = static_cast<float>(samplesPerSixteenth / sr);
        bool queuedAny = false;

        // Tick step 0 immediato all'inizio della battuta
        if (stepCounter == 0 && stepSamplePhase == 0.0)
        {
            pushInEvent({ InEvent::Kind::Tick, 0, 1.0f, 0.0, dtSec });
            displayedStep.store(0, std::memory_order_release);
            stepCounter = 1;
            queuedAny = true;
        }

        stepSamplePhase += static_cast<double>(numSamples);
        while (stepSamplePhase >= samplesPerSixteenth)
        {
            stepSamplePhase -= samplesPerSixteenth;
            elapsedBeats += 0.25;
            const int step = static_cast<int>(stepCounter % 64);
            pushInEvent({ InEvent::Kind::Tick, step, 1.0f, elapsedBeats, dtSec });
            displayedStep.store(step % 16, std::memory_order_release);
            ++stepCounter;
            queuedAny = true;
        }

        if (queuedAny && workerEnabled.load(std::memory_order_acquire))
            workerWakeEvent.signal();
    }

    // 3. Consuma eventi pronti prodotti dal worker Lua (zero-alloc)
    const int ready = outFifo.getNumReady();
    if (ready > 0)
    {
        int start1 = 0, size1 = 0, start2 = 0, size2 = 0;
        outFifo.prepareToRead(ready, start1, size1, start2, size2);
        auto handleOut = [&](const OutEvent& ev)
        {
            if (ev.kind == OutEvent::Kind::Trigger)
            {
                pushRtTrigger(ev.indexOrNote, ev.value);
            }
            else if (ev.kind == OutEvent::Kind::Note)
            {
                const int note = juce::jlimit(0, 127, ev.indexOrNote);
                const float vel = juce::jlimit(0.0f, 1.0f, ev.value);
                if (vel > 0.001f)
                {
                    pushRtMidi(note, vel, true);
                    if (ev.durationMs > 0)
                    {
                        const int durSamp = std::max(1, static_cast<int>(sr * (static_cast<double>(ev.durationMs) * 0.001)));
                        bool updated = false;
                        for (auto& tn : timedNotes)
                        {
                            if (tn.active && tn.midiNote == note)
                            {
                                tn.remainingSamples = durSamp;
                                updated = true;
                                break;
                            }
                        }
                        if (!updated)
                        {
                            for (auto& tn : timedNotes)
                            {
                                if (!tn.active)
                                {
                                    tn.active = true;
                                    tn.midiNote = note;
                                    tn.remainingSamples = durSamp;
                                    break;
                                }
                            }
                        }
                    }
                }
                else
                {
                    pushRtMidi(note, 0.0f, false);
                }
            }
            else if (ev.kind == OutEvent::Kind::Cv)
            {
                const int slot = juce::jlimit(0, 1, ev.indexOrNote - 1);
                cvOut[static_cast<size_t>(slot)].store(juce::jlimit(0.0f, 1.0f, ev.value), std::memory_order_release);
                peakLevel.store(cvOut[0].load(std::memory_order_relaxed), std::memory_order_release);
            }
        };

        for (int i = 0; i < size1; ++i) handleOut(outRing[static_cast<size_t>(start1 + i)]);
        for (int i = 0; i < size2; ++i) handleOut(outRing[static_cast<size_t>(start2 + i)]);
        outFifo.finishedRead(size1 + size2);
    }
}

void LuaScriptNode::trigger(int voiceIndex, float velocity)
{
    if (voiceIndex == 99)
    {
        stepSamplePhase = 0.0;
        stepCounter = 0;
        elapsedBeats = 0.0;
        displayedStep.store(0, std::memory_order_release);
        return;
    }

    pushInEvent({ InEvent::Kind::Trigger, voiceIndex, juce::jlimit(0.0f, 1.0f, velocity), elapsedBeats, 0.0f });
    if (workerEnabled.load(std::memory_order_acquire))
        workerWakeEvent.signal();
}

void LuaScriptNode::noteOff()
{
    for (auto& tn : timedNotes)
    {
        if (tn.active)
        {
            pushRtMidi(tn.midiNote, 0.0f, false);
            tn.active = false;
        }
    }
}

void LuaScriptNode::triggerMidiNote(int midiNote, float velocity) noexcept
{
    pushInEvent({ InEvent::Kind::NoteOn, juce::jlimit(0, 127, midiNote), juce::jlimit(0.0f, 1.0f, velocity), elapsedBeats, 0.0f });
    if (workerEnabled.load(std::memory_order_acquire))
        workerWakeEvent.signal();
}

void LuaScriptNode::releaseMidiNote(int midiNote) noexcept
{
    pushInEvent({ InEvent::Kind::NoteOff, juce::jlimit(0, 127, midiNote), 0.0f, elapsedBeats, 0.0f });
    if (workerEnabled.load(std::memory_order_acquire))
        workerWakeEvent.signal();
}

void LuaScriptNode::setParameter(const juce::String& paramKey, float normalizedValue)
{
    const float clamped = juce::jlimit(0.0f, 1.0f, normalizedValue);
    if (paramKey == "p1" || paramKey == "macro1")
        paramNorm[0].store(clamped, std::memory_order_release);
    else if (paramKey == "p2" || paramKey == "macro2")
        paramNorm[1].store(clamped, std::memory_order_release);
    else if (paramKey == "p3" || paramKey == "macro3")
        paramNorm[2].store(clamped, std::memory_order_release);
    else if (paramKey == "p4" || paramKey == "macro4")
        paramNorm[3].store(clamped, std::memory_order_release);
    else if (paramKey == "cv_in" || paramKey == "mod_in")
    {
        if (std::abs(clamped - lastCvIn) >= 0.004f)
        {
            lastCvIn = clamped;
            pushInEvent({ InEvent::Kind::Cv, 0, clamped, elapsedBeats, 0.0f });
            if (workerEnabled.load(std::memory_order_acquire))
                workerWakeEvent.signal();
        }
    }
    else if (paramKey == "play")
    {
        setPlaying(clamped > 0.5f);
    }
    else if (paramKey == "bpm")
    {
        setBpm(40.0f + clamped * 180.0f);
    }
}

void LuaScriptNode::setBpm(float newBpm)
{
    masterBpm.store(juce::jlimit(40.0f, 220.0f, newBpm), std::memory_order_release);
}

float LuaScriptNode::getModulationValue(const juce::String& pinId) const noexcept
{
    if (pinId == "mod:cv2" || pinId == "cv:out2")
        return cvOut[1].load(std::memory_order_acquire);
    return cvOut[0].load(std::memory_order_acquire);
}

void LuaScriptNode::pushInEvent(const InEvent& ev) noexcept
{
    if (inFifo.getFreeSpace() < 1)
        return;
    int start1 = 0, size1 = 0, start2 = 0, size2 = 0;
    inFifo.prepareToWrite(1, start1, size1, start2, size2);
    if (size1 > 0)
        inRing[static_cast<size_t>(start1)] = ev;
    else if (size2 > 0)
        inRing[static_cast<size_t>(start2)] = ev;
    inFifo.finishedWrite(size1 + size2);
}

void LuaScriptNode::pushOutEventFromVm(const OutEvent& ev) noexcept
{
    if (outFifo.getFreeSpace() < 1)
        return;
    int start1 = 0, size1 = 0, start2 = 0, size2 = 0;
    outFifo.prepareToWrite(1, start1, size1, start2, size2);
    if (size1 > 0)
        outRing[static_cast<size_t>(start1)] = ev;
    else if (size2 > 0)
        outRing[static_cast<size_t>(start2)] = ev;
    outFifo.finishedWrite(size1 + size2);
}

void LuaScriptNode::pushRtTrigger(int channel, float velocity) noexcept
{
    const int next = (rtTriggerWrite + 1) % 32;
    if (next == rtTriggerRead)
        return;
    rtTriggers[static_cast<size_t>(rtTriggerWrite)] = { channel, velocity };
    rtTriggerWrite = next;
}

void LuaScriptNode::pushRtMidi(int midiNote, float velocity, bool isNoteOn) noexcept
{
    const int next = (rtMidiWrite + 1) % 64;
    if (next == rtMidiRead)
        return;
    rtMidi[static_cast<size_t>(rtMidiWrite)] = { midiNote, velocity, isNoteOn };
    rtMidiWrite = next;
}

bool LuaScriptNode::pullPendingTrigger(int& outChannel, float& outVelocity) noexcept
{
    if (rtTriggerRead == rtTriggerWrite)
        return false;
    const auto& item = rtTriggers[static_cast<size_t>(rtTriggerRead)];
    outChannel = item.channel;
    outVelocity = item.velocity;
    rtTriggerRead = (rtTriggerRead + 1) % 32;
    return true;
}

bool LuaScriptNode::pullPendingMidiEvent(int& outMidiNote, float& outVelocity, bool& outIsNoteOn) noexcept
{
    if (rtMidiRead == rtMidiWrite)
        return false;
    const auto& item = rtMidi[static_cast<size_t>(rtMidiRead)];
    outMidiNote = item.midiNote;
    outVelocity = item.velocity;
    outIsNoteOn = item.isNoteOn;
    rtMidiRead = (rtMidiRead + 1) % 64;
    return true;
}

// ============================================================================
// Sandboxing Lua 5.4 + Caricamento Sicuro (Rollback su Syntax/Init Error)
// ============================================================================
lua_State* LuaScriptNode::createSandboxedVm()
{
    lua_State* L = luaL_newstate();
    if (L == nullptr)
        return nullptr;

    // Salva puntatore nodo nel Registry Lua
    lua_pushlightuserdata(L, luaRegistryNodeKey());
    lua_pushlightuserdata(L, this);
    lua_settable(L, LUA_REGISTRYINDEX);

    // Carica SOLO librerie sicure: NIENTE os, io, debug, package!
    luaL_requiref(L, "_G", luaopen_base, 1);
    lua_pop(L, 1);
    luaL_requiref(L, LUA_MATHLIBNAME, luaopen_math, 1);
    lua_pop(L, 1);
    luaL_requiref(L, LUA_TABLIBNAME, luaopen_table, 1);
    lua_pop(L, 1);
    luaL_requiref(L, LUA_STRLIBNAME, luaopen_string, 1);
    lua_pop(L, 1);
    luaL_requiref(L, LUA_UTF8LIBNAME, luaopen_utf8, 1);
    lua_pop(L, 1);

    // Rimuove primitive di caricamento file / bytecode arbitrario da _G
    const char* blockedGlobals[] = { "dofile", "loadfile", "load", "require", "collectgarbage" };
    for (const char* gName : blockedGlobals)
    {
        lua_pushnil(L);
        lua_setglobal(L, gName);
    }

    // Registra API globale `mimo`
    lua_newtable(L);
    auto regFn = [&](const char* name, lua_CFunction fn)
    {
        lua_pushcfunction(L, fn);
        lua_setfield(L, -2, name);
    };
    regFn("param", &LuaScriptNode::luaParam);
    regFn("get_param", &LuaScriptNode::luaGetParam);
    regFn("get_param_scaled", &LuaScriptNode::luaGetParamScaled);
    regFn("trigger", &LuaScriptNode::luaTrigger);
    regFn("note", &LuaScriptNode::luaNote);
    regFn("cv", &LuaScriptNode::luaCv);
    regFn("bpm", &LuaScriptNode::luaBpm);
    regFn("time", &LuaScriptNode::luaTime);
    regFn("scale_quantize", &LuaScriptNode::luaScaleQuantize);
    lua_setglobal(L, "mimo");

    // Hook watchdog anti loop infinito
    lua_sethook(L, &LuaScriptNode::instructionHook, LUA_MASKCOUNT, kInstructionHookStep);
    return L;
}

bool LuaScriptNode::loadScriptText(const juce::String& codeText,
                                   const juce::String& sourcePath,
                                   bool preserveParamValues)
{
    juce::String parsedName, parsedAuthor, parsedLic, parsedMode;
    mimo::data::CommunityMarketplace::parseLuaMetadata(codeText, parsedName, parsedAuthor, parsedLic, parsedMode);

    std::lock_guard<std::mutex> lock(vmMutex);

    if (codeText.trim().isEmpty())
    {
        if (activeVm == nullptr)
        {
            scriptState.store(LuaScriptState::Empty, std::memory_order_release);
            errorMessage = "Script vuoto.";
        }
        else
        {
            hasWarning.store(true, std::memory_order_release);
            errorMessage = "File script vuoto: mantenuto script attivo.";
        }
        uiVersion.fetch_add(1, std::memory_order_acq_rel);
        return false;
    }

    candidateParams = {};
    for (int i = 0; i < kMaxLuaParams; ++i)
        candidateParams[static_cast<size_t>(i)].label = "Param " + juce::String(i + 1);
    isCandidateBuild = true;
    instructionCounter = 0;

    lua_State* candidate = createSandboxedVm();
    if (candidate == nullptr)
    {
        isCandidateBuild = false;
        errorMessage = "Impossibile allocare VM Lua.";
        uiVersion.fetch_add(1, std::memory_order_acq_rel);
        return false;
    }

    const std::string utf8 = codeText.toStdString();
    const juce::String chunkName = sourcePath.isNotEmpty()
                                       ? juce::File(sourcePath).getFileName()
                                       : juce::String("mimo_script.lua");

    if (luaL_loadbufferx(candidate, utf8.c_str(), utf8.size(), chunkName.toRawUTF8(), "t") != LUA_OK)
    {
        errorMessage = formatLuaError(lua_tostring(candidate, -1));
        lua_close(candidate);
        isCandidateBuild = false;

        if (activeVm != nullptr)
        {
            hasFallback.store(true, std::memory_order_release);
            hasWarning.store(true, std::memory_order_release);
        }
        else
        {
            scriptState.store(LuaScriptState::SyntaxError, std::memory_order_release);
        }
        uiVersion.fetch_add(1, std::memory_order_acq_rel);
        return false;
    }

    // Esecuzione top-level chunk
    instructionCounter = 0;
    if (lua_pcall(candidate, 0, 0, 0) != LUA_OK)
    {
        errorMessage = formatLuaError(lua_tostring(candidate, -1));
        lua_close(candidate);
        isCandidateBuild = false;

        if (activeVm != nullptr)
        {
            hasFallback.store(true, std::memory_order_release);
            hasWarning.store(true, std::memory_order_release);
        }
        else
        {
            scriptState.store(LuaScriptState::RuntimeError, std::memory_order_release);
        }
        uiVersion.fetch_add(1, std::memory_order_acq_rel);
        return false;
    }

    // Esecuzione opzionale on_init()
    lua_getglobal(candidate, "on_init");
    if (lua_isfunction(candidate, -1))
    {
        instructionCounter = 0;
        if (lua_pcall(candidate, 0, 0, 0) != LUA_OK)
        {
            errorMessage = formatLuaError(lua_tostring(candidate, -1));
            lua_close(candidate);
            isCandidateBuild = false;

            if (activeVm != nullptr)
            {
                hasFallback.store(true, std::memory_order_release);
                hasWarning.store(true, std::memory_order_release);
            }
            else
            {
                scriptState.store(LuaScriptState::RuntimeError, std::memory_order_release);
            }
            uiVersion.fetch_add(1, std::memory_order_acq_rel);
            return false;
        }
    }
    else
    {
        lua_pop(candidate, 1);
    }

    isCandidateBuild = false;

    lua_getglobal(candidate, "on_tick");
    const bool hasTickFn = lua_isfunction(candidate, -1);
    lua_pop(candidate, 1);

    // Commit atomico del nuovo VM funzionante
    if (activeVm != nullptr)
        lua_close(activeVm);
    activeVm = candidate;
    callbackFaulted = false;
    scriptHasOnTick.store(hasTickFn, std::memory_order_release);

    paramMeta = candidateParams;
    for (int i = 0; i < kMaxLuaParams; ++i)
    {
        if (!preserveParamValues && paramMeta[static_cast<size_t>(i)].registered)
            paramNorm[static_cast<size_t>(i)].store(paramMeta[static_cast<size_t>(i)].normValue, std::memory_order_release);
        else
            paramMeta[static_cast<size_t>(i)].normValue = paramNorm[static_cast<size_t>(i)].load(std::memory_order_acquire);
    }

    scriptName = parsedName.isNotEmpty()
                     ? parsedName
                     : (sourcePath.isNotEmpty() ? juce::File(sourcePath).getFileNameWithoutExtension() : "Script Lua 5.4");
    scriptAuthor = parsedAuthor.isNotEmpty() ? parsedAuthor : "Community";
    scriptLicense = parsedLic.isNotEmpty() ? parsedLic : "MIT";
    scriptMode = parsedMode.isNotEmpty() ? parsedMode : "sequencer";
    scriptPath = sourcePath;
    scriptSourceText = codeText;
    errorMessage.clear();

    hasFallback.store(true, std::memory_order_release);
    hasWarning.store(false, std::memory_order_release);
    scriptState.store(LuaScriptState::Active, std::memory_order_release);
    uiVersion.fetch_add(1, std::memory_order_acq_rel);
    return true;
}

bool LuaScriptNode::loadScriptFile(const juce::File& luaFile, bool preserveParamValues)
{
    if (!luaFile.existsAsFile())
    {
        std::lock_guard<std::mutex> lock(vmMutex);
        if (activeVm == nullptr)
            scriptState.store(LuaScriptState::RuntimeError, std::memory_order_release);
        else
            hasWarning.store(true, std::memory_order_release);
        errorMessage = "File script non trovato: " + luaFile.getFileName();
        uiVersion.fetch_add(1, std::memory_order_acq_rel);
        return false;
    }
    return loadScriptText(luaFile.loadFileAsString(), luaFile.getFullPathName(), preserveParamValues);
}

bool LuaScriptNode::reloadCurrentFile()
{
    juce::String p;
    {
        std::lock_guard<std::mutex> lock(vmMutex);
        p = scriptPath;
    }
    if (p.isEmpty())
        return false;
    return loadScriptFile(juce::File(p), true);
}

void LuaScriptNode::clearScript()
{
    std::lock_guard<std::mutex> lock(vmMutex);
    if (activeVm != nullptr)
    {
        lua_close(activeVm);
        activeVm = nullptr;
    }
    callbackFaulted = false;
    hasFallback.store(false, std::memory_order_release);
    hasWarning.store(false, std::memory_order_release);
    scriptState.store(LuaScriptState::Empty, std::memory_order_release);
    scriptSourceText.clear();
    scriptPath.clear();
    errorMessage.clear();
    uiVersion.fetch_add(1, std::memory_order_acq_rel);
}

void LuaScriptNode::flushEventsSyncForTest()
{
    std::lock_guard<std::mutex> lock(vmMutex);
    drainPendingInEventsLocked();
}

void LuaScriptNode::drainPendingInEventsLocked()
{
    const int ready = inFifo.getNumReady();
    if (ready <= 0)
        return;

    int start1 = 0, size1 = 0, start2 = 0, size2 = 0;
    inFifo.prepareToRead(ready, start1, size1, start2, size2);
    for (int i = 0; i < size1; ++i)
        dispatchEventLocked(inRing[static_cast<size_t>(start1 + i)]);
    for (int i = 0; i < size2; ++i)
        dispatchEventLocked(inRing[static_cast<size_t>(start2 + i)]);
    inFifo.finishedRead(size1 + size2);
}

void LuaScriptNode::dispatchEventLocked(const InEvent& ev)
{
    if (activeVm == nullptr || callbackFaulted)
        return;

    const char* fnName = nullptr;
    int nargs = 0;

    switch (ev.kind)
    {
        case InEvent::Kind::Tick:    fnName = "on_tick";    nargs = 3; break;
        case InEvent::Kind::Trigger: fnName = "on_trigger"; nargs = 2; break;
        case InEvent::Kind::NoteOn:  fnName = "on_note";    nargs = 3; break;
        case InEvent::Kind::NoteOff: fnName = "on_note";    nargs = 3; break;
        case InEvent::Kind::Cv:      fnName = "on_cv";      nargs = 1; break;
    }

    lua_getglobal(activeVm, fnName);
    if (!lua_isfunction(activeVm, -1))
    {
        lua_pop(activeVm, 1);
        return;
    }

    switch (ev.kind)
    {
        case InEvent::Kind::Tick:
            lua_pushinteger(activeVm, ev.a);
            lua_pushnumber(activeVm, ev.beatPos);
            lua_pushnumber(activeVm, ev.dt);
            break;
        case InEvent::Kind::Trigger:
            lua_pushnumber(activeVm, ev.f0);
            lua_pushinteger(activeVm, ev.a);
            break;
        case InEvent::Kind::NoteOn:
            lua_pushinteger(activeVm, ev.a);
            lua_pushnumber(activeVm, ev.f0);
            lua_pushboolean(activeVm, 1);
            break;
        case InEvent::Kind::NoteOff:
            lua_pushinteger(activeVm, ev.a);
            lua_pushnumber(activeVm, 0.0);
            lua_pushboolean(activeVm, 0);
            break;
        case InEvent::Kind::Cv:
            lua_pushnumber(activeVm, ev.f0);
            break;
    }

    instructionCounter = 0;
    if (lua_pcall(activeVm, nargs, 0, 0) != LUA_OK)
    {
        errorMessage = formatLuaError(lua_tostring(activeVm, -1));
        lua_pop(activeVm, 1);
        callbackFaulted = true;
        scriptState.store(LuaScriptState::RuntimeError, std::memory_order_release);
        hasWarning.store(true, std::memory_order_release);
        uiVersion.fetch_add(1, std::memory_order_acq_rel);
    }
}

LuaUiSnapshot LuaScriptNode::getUiSnapshot() const
{
    LuaUiSnapshot snap;
    snap.state = scriptState.load(std::memory_order_acquire);
    snap.hasFallbackActive = hasFallback.load(std::memory_order_acquire);
    snap.hasReloadWarning = hasWarning.load(std::memory_order_acquire);
    snap.isPlaying = playing.load(std::memory_order_acquire);
    snap.currentStep = displayedStep.load(std::memory_order_acquire);

    {
        std::lock_guard<std::mutex> lock(vmMutex);
        snap.scriptName = scriptName;
        snap.scriptAuthor = scriptAuthor;
        snap.scriptLicense = scriptLicense;
        snap.scriptMode = scriptMode;
        snap.scriptPath = scriptPath;
        snap.errorMessage = errorMessage;
        snap.params = paramMeta;
    }

    for (int i = 0; i < kMaxLuaParams; ++i)
        snap.params[static_cast<size_t>(i)].normValue = paramNorm[static_cast<size_t>(i)].load(std::memory_order_acquire);
    return snap;
}

juce::String LuaScriptNode::getCurrentSourceText() const
{
    std::lock_guard<std::mutex> lock(vmMutex);
    return scriptSourceText;
}

juce::String LuaScriptNode::getScriptPath() const
{
    std::lock_guard<std::mutex> lock(vmMutex);
    return scriptPath;
}

bool LuaScriptNode::hasErrorBanner() const noexcept
{
    const auto st = scriptState.load(std::memory_order_acquire);
    return st == LuaScriptState::SyntaxError || st == LuaScriptState::RuntimeError
        || hasWarning.load(std::memory_order_acquire);
}

juce::String LuaScriptNode::formatLuaError(const char* rawErr)
{
    if (rawErr == nullptr)
        return "Errore Lua sconosciuto.";
    const juce::String s(rawErr);
    // Estrae numero riga tipico "...:12: ..." -> "Riga 12: ..."
    const int firstColon = s.indexOfChar(':');
    if (firstColon >= 0)
    {
        const int secondColon = s.indexOfChar(firstColon + 1, ':');
        if (secondColon > firstColon + 1)
        {
            const juce::String linePart = s.substring(firstColon + 1, secondColon).trim();
            if (linePart.containsOnly("0123456789"))
                return "Riga " + linePart + ": " + s.substring(secondColon + 1).trim();
        }
    }
    return s;
}

// ============================================================================
// Lua Watchdog & C API Bindings
// ============================================================================
LuaScriptNode* LuaScriptNode::nodeFromState(lua_State* L)
{
    lua_pushlightuserdata(L, luaRegistryNodeKey());
    lua_gettable(L, LUA_REGISTRYINDEX);
    auto* ptr = static_cast<LuaScriptNode*>(lua_touserdata(L, -1));
    lua_pop(L, 1);
    return ptr;
}

void LuaScriptNode::instructionHook(lua_State* L, lua_Debug* /*ar*/)
{
    auto* self = nodeFromState(L);
    if (self == nullptr)
        return;
    self->instructionCounter += kInstructionHookStep;
    if (self->instructionCounter > kInstructionLimit)
        luaL_error(L, "Script interrotto: superato budget istruzioni (possibile loop infinito).");
}

int LuaScriptNode::luaParam(lua_State* L)
{
    auto* self = nodeFromState(L);
    if (self == nullptr) return 0;
    const int slot = static_cast<int>(luaL_checkinteger(L, 1)) - 1;
    if (slot < 0 || slot >= kMaxLuaParams)
        return 0;

    const char* label = luaL_optstring(L, 2, "Param");
    const float defNorm = juce::jlimit(0.0f, 1.0f, static_cast<float>(luaL_optnumber(L, 3, 0.5)));
    const float minV = static_cast<float>(luaL_optnumber(L, 4, 0.0));
    const float maxV = static_cast<float>(luaL_optnumber(L, 5, 1.0));

    auto& meta = self->isCandidateBuild
                     ? self->candidateParams[static_cast<size_t>(slot)]
                     : self->paramMeta[static_cast<size_t>(slot)];
    meta.registered = true;
    meta.label = juce::String::fromUTF8(label).substring(0, 18);
    meta.normValue = defNorm;
    meta.minVal = minV;
    meta.maxVal = maxV;
    return 0;
}

int LuaScriptNode::luaGetParam(lua_State* L)
{
    auto* self = nodeFromState(L);
    if (self == nullptr) { lua_pushnumber(L, 0.5); return 1; }
    const int slot = static_cast<int>(luaL_checkinteger(L, 1)) - 1;
    if (slot < 0 || slot >= kMaxLuaParams)
    {
        lua_pushnumber(L, 0.5);
        return 1;
    }
    lua_pushnumber(L, self->paramNorm[static_cast<size_t>(slot)].load(std::memory_order_acquire));
    return 1;
}

int LuaScriptNode::luaGetParamScaled(lua_State* L)
{
    auto* self = nodeFromState(L);
    if (self == nullptr) { lua_pushnumber(L, 0.0); return 1; }
    const int slot = static_cast<int>(luaL_checkinteger(L, 1)) - 1;
    if (slot < 0 || slot >= kMaxLuaParams)
    {
        lua_pushnumber(L, 0.0);
        return 1;
    }
    const float norm = self->paramNorm[static_cast<size_t>(slot)].load(std::memory_order_acquire);
    const auto& meta = self->paramMeta[static_cast<size_t>(slot)];
    lua_pushnumber(L, meta.minVal + norm * (meta.maxVal - meta.minVal));
    return 1;
}

int LuaScriptNode::luaTrigger(lua_State* L)
{
    auto* self = nodeFromState(L);
    if (self == nullptr) return 0;
    const int ch = juce::jlimit(1, 5, static_cast<int>(luaL_optinteger(L, 1, 1)));
    const float vel = juce::jlimit(0.0f, 1.0f, static_cast<float>(luaL_optnumber(L, 2, 0.85)));
    self->pushOutEventFromVm({ OutEvent::Kind::Trigger, ch, vel, 0 });
    return 0;
}

int LuaScriptNode::luaNote(lua_State* L)
{
    auto* self = nodeFromState(L);
    if (self == nullptr) return 0;
    const int note = juce::jlimit(0, 127, static_cast<int>(luaL_checkinteger(L, 1)));
    const float vel = juce::jlimit(0.0f, 1.0f, static_cast<float>(luaL_optnumber(L, 2, 0.85)));
    const int durMs = juce::jlimit(0, 8000, static_cast<int>(luaL_optinteger(L, 3, 200)));
    self->pushOutEventFromVm({ OutEvent::Kind::Note, note, vel, durMs });
    return 0;
}

int LuaScriptNode::luaCv(lua_State* L)
{
    auto* self = nodeFromState(L);
    if (self == nullptr) return 0;
    const int slot = juce::jlimit(1, 2, static_cast<int>(luaL_optinteger(L, 1, 1)));
    const float val = juce::jlimit(0.0f, 1.0f, static_cast<float>(luaL_optnumber(L, 2, 0.0)));
    self->pushOutEventFromVm({ OutEvent::Kind::Cv, slot, val, 0 });
    return 0;
}

int LuaScriptNode::luaBpm(lua_State* L)
{
    auto* self = nodeFromState(L);
    lua_pushnumber(L, self != nullptr ? self->masterBpm.load(std::memory_order_acquire) : 120.0);
    return 1;
}

int LuaScriptNode::luaTime(lua_State* L)
{
    auto* self = nodeFromState(L);
    lua_pushnumber(L, self != nullptr ? self->elapsedBeats : 0.0);
    return 1;
}

int LuaScriptNode::luaScaleQuantize(lua_State* L)
{
    const int midiNote = juce::jlimit(0, 127, static_cast<int>(luaL_checkinteger(L, 1)));
    const int root = juce::jlimit(0, 11, static_cast<int>(luaL_optinteger(L, 2, 0)));
    const int scaleId = juce::jlimit(0, 5, static_cast<int>(luaL_optinteger(L, 3, 3)));

    const int* mask = kScaleMasks[scaleId];
    for (int offset = 0; offset <= 11; ++offset)
    {
        for (int dir = 0; dir < 2; ++dir)
        {
            const int candidate = midiNote + (dir == 0 ? offset : -offset);
            if (candidate < 0 || candidate > 127)
                continue;
            const int semitone = ((candidate - root) % 12 + 12) % 12;
            if (mask[semitone] != 0)
            {
                lua_pushinteger(L, candidate);
                return 1;
            }
            if (offset == 0)
                break;
        }
    }
    lua_pushinteger(L, midiNote);
    return 1;
}

} // namespace mimo::dsp
