#pragma once

#include "AudioDSP.h"
#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <vector>
#include <memory>
#include <atomic>
#include <mutex>
#include <algorithm>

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
    bool isEffect = false;
    bool isInstrument = false;
    bool isHardware = false;
    bool isUtility = false;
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
    std::vector<juce::String> mixerAutoMimoSourceIds;
    int mixerTotalChannels = 1;
};

// ============================================================================
// Motore Audio Modulare di MiMO Hub (C++20 / JUCE)
// Architettura V2: Grafo Dinamico di Processori DSP con Routing Reale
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
        bool isInstrument = false;
        bool isHardware = false;
        bool isEffect = false;
        bool isUtility = false;
        std::vector<juce::String> mixerAutoMimoSourceIds;
        int mixerTotalChannels = 1;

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
        int lastSentMidiNotes[4] = { -1, -1, -1, -1 };
        uint8_t lastSentMidiCount = 0;
    };

    AudioEngine()
    {
        masterGain.store(1.20f);
    }

    ~AudioEngine() override
    {
        stopAudio();
        {
            const std::lock_guard<std::mutex> lock(graphMutex);
            graphNodes.clear();
            activeRoutes.clear();
        }
        dsp::MiMOSoundBank::shutdown();
        dsp::SoundFontBankCache::releaseAllCached();
        dsp::PluginHostManager::shutdown();
    }

    // Inizializzazione e apertura continua dell'uscita audio principale
    bool startAudio(int sampleRate = 48000, int bufferSize = 256)
    {
        if (isAudioRunning)
            return true;

        if (deviceManager == nullptr) deviceManager = std::make_unique<juce::AudioDeviceManager>();
        juce::AudioDeviceManager::AudioDeviceSetup setup; setup.sampleRate = sampleRate; setup.bufferSize = bufferSize;
        if (deviceManager->initialise(0, 2, nullptr, true).isNotEmpty()) deviceManager->initialiseWithDefaultDevices(0, 2);
        currentSampleRate = deviceManager->getCurrentAudioDevice() != nullptr ? deviceManager->getCurrentAudioDevice()->getCurrentSampleRate() : static_cast<double>(sampleRate);
        resetDSP(currentSampleRate);
        deviceManager->addAudioCallback(this);
        isAudioRunning = true;
        return true;
    }

    void stopAudio()
    {
        if (deviceManager != nullptr)
        {
            deviceManager->removeAudioCallback(this);
            deviceManager->closeAudioDevice();
        }
        isAudioRunning = false;
    }

    void resetDSP(double sampleRate)
    {
        currentSampleRate = std::max(8000.0, sampleRate);
        const std::lock_guard<std::mutex> lock(graphMutex);

        // Reset processori standalone di riserva
        drumKit.reset(currentSampleRate);
        synthVoice.reset(currentSampleRate);
        subVoice.reset(currentSampleRate);

        svfFilterL.reset(currentSampleRate);
        svfFilterR.reset(currentSampleRate);
        tapeDelay.reset(currentSampleRate);
        reverb.reset(currentSampleRate);

        // Reset tutti i nodi nel grafo dinamico
        for (auto& node : graphNodes)
        {
            if (node->processor != nullptr)
                node->processor->reset(currentSampleRate);
            node->bufferL.assign(2048, 0.0f);
            node->bufferR.assign(2048, 0.0f);
            if (node->id == "hw-drum")
            {
                for (int k = 0; k < 5; ++k)
                {
                    node->subBuffersL[static_cast<size_t>(k)].assign(2048, 0.0f);
                    node->subBuffersR[static_cast<size_t>(k)].assign(2048, 0.0f);
                }
            }
            node->lastSentMidiCount = 0;
        }
    }

    // Sincronizzazione Dinamica del Grafo Audio (Thread-Safe)
    void syncGraph(const std::vector<NodeGraphDescriptor>& descriptors, const std::vector<NodeAudioRoute>& routes)
    {
        std::vector<std::shared_ptr<GraphNode>> newNodes;
        for (const auto& d : descriptors)
        {
            std::shared_ptr<GraphNode> existingNode;
            {
                const std::lock_guard<std::mutex> lock(graphMutex);
                for (const auto& n : graphNodes) if (n->id == d.id) { existingNode = n; break; }
            }
            if (existingNode != nullptr)
            {
                existingNode->isInstrument = d.isInstrument; existingNode->isHardware = d.isHardware;
                existingNode->isEffect = d.isEffect; existingNode->isUtility = d.isUtility;
                existingNode->mixerAutoMimoSourceIds = d.mixerAutoMimoSourceIds;
                existingNode->mixerTotalChannels = d.mixerTotalChannels;
                existingNode->isBypassed.store(d.isBypassed);
                if (existingNode->processor != nullptr)
                {
                    existingNode->processor->setBypass(d.isBypassed);
                    if (auto* sf = dynamic_cast<dsp::SoundFontInstrumentProcessor*>(existingNode->processor.get()))
                    {
                        const int expectedLocked = dsp::MiMOSoundBank::instance().resolveCatalogCategoryId(d.id);
                        if (sf->getLockedCategoryId() != expectedLocked)
                            sf->setLockedCategoryId(expectedLocked);
                        if (d.toneNumber > 0 && sf->getToneNumber() != d.toneNumber)
                            sf->setToneNumber(d.toneNumber, false);
                    }
                    if (auto* mixer = dynamic_cast<dsp::SongPartMixerProcessor*>(existingNode->processor.get()))
                        mixer->setActiveChannels(d.mixerTotalChannels);
                    if (auto* vst = dynamic_cast<dsp::Vst3BridgeProcessor*>(existingNode->processor.get()))
                    {
                        vst->setMacroCount(d.vst3MacroCount);
                        if (d.vst3PluginPath.isNotEmpty() || d.vst3PluginId.isNotEmpty())
                        {
                            const bool sameId = d.vst3PluginId.isNotEmpty() && d.vst3PluginId == vst->getLoadedPluginIdentifier();
                            const bool samePath = d.vst3PluginPath.isNotEmpty() && d.vst3PluginPath.equalsIgnoreCase(vst->getLoadedPluginPath());
                            if (vst->getBridgeState() == dsp::PluginBridgeState::Empty || (!sameId && !samePath))
                            {
                                bool hasRestoredMacros = false;
                                for (int idx : d.vst3MacroParamIndices)
                                    if (idx >= 0) { hasRestoredMacros = true; break; }
                                vst->loadPluginFromIdOrPathAsync(d.vst3PluginId, d.vst3PluginPath, d.vst3StateBase64,
                                                                 hasRestoredMacros ? &d.vst3MacroParamIndices : nullptr);
                            }
                        }
                    }
                }
                if (auto* lua = dynamic_cast<dsp::LuaScriptNode*>(existingNode->processor.get()))
                {
                    if (d.luaScriptPath.isNotEmpty() && d.luaScriptPath != lua->getScriptPath())
                        lua->loadScriptFile(juce::File(d.luaScriptPath), false);
                    else if (d.luaScriptInline.isNotEmpty() && lua->getUiSnapshot().state == dsp::LuaScriptState::Empty)
                        lua->loadScriptText(d.luaScriptInline, d.luaScriptPath, false);
                }
                newNodes.push_back(existingNode);
            }
            else
            {
                auto node = std::make_shared<GraphNode>();
                node->id = d.id; node->label = d.label; node->category = d.category; node->engine = d.engine;
                node->isInstrument = d.isInstrument; node->isHardware = d.isHardware;
                node->isEffect = d.isEffect; node->isUtility = d.isUtility;
                node->mixerAutoMimoSourceIds = d.mixerAutoMimoSourceIds;
                node->mixerTotalChannels = d.mixerTotalChannels;
                node->isBypassed.store(d.isBypassed);
                node->processor = createProcessorForNode(d.id, d.label, d.category, d.engine);
                if (node->processor != nullptr)
                {
                    node->processor->reset(currentSampleRate);
                    node->processor->setBypass(d.isBypassed);
                    if (auto* sf = dynamic_cast<dsp::SoundFontInstrumentProcessor*>(node->processor.get()))
                    {
                        const int expectedLocked = dsp::MiMOSoundBank::instance().resolveCatalogCategoryId(d.id);
                        if (sf->getLockedCategoryId() != expectedLocked)
                            sf->setLockedCategoryId(expectedLocked);
                        if (d.toneNumber > 0)
                            sf->setToneNumber(d.toneNumber, true);
                        if (d.sf2FilePath.isNotEmpty()
                            && !d.sf2FilePath.containsIgnoreCase("Resources\\soundfonts")
                            && !d.sf2FilePath.containsIgnoreCase("Resources/soundfonts"))
                        {
                            juce::String dummy;
                            sf->loadSoundFontFile(juce::File(d.sf2FilePath), dummy);
                        }
                    }
                    if (auto* mixer = dynamic_cast<dsp::SongPartMixerProcessor*>(node->processor.get()))
                        mixer->setActiveChannels(d.mixerTotalChannels);
                    if (auto* vst = dynamic_cast<dsp::Vst3BridgeProcessor*>(node->processor.get()))
                    {
                        vst->setMacroCount(d.vst3MacroCount);
                        if (d.vst3PluginPath.isNotEmpty() || d.vst3PluginId.isNotEmpty())
                        {
                            bool hasRestoredMacros = false;
                            for (int idx : d.vst3MacroParamIndices)
                                if (idx >= 0) { hasRestoredMacros = true; break; }
                            vst->loadPluginFromIdOrPathAsync(d.vst3PluginId, d.vst3PluginPath, d.vst3StateBase64,
                                                             hasRestoredMacros ? &d.vst3MacroParamIndices : nullptr);
                        }
                    }
                }
                if (auto* lua = dynamic_cast<dsp::LuaScriptNode*>(node->processor.get()))
                {
                    if (d.luaScriptPath.isNotEmpty())
                        lua->loadScriptFile(juce::File(d.luaScriptPath), false);
                    else if (d.luaScriptInline.isNotEmpty())
                        lua->loadScriptText(d.luaScriptInline, d.luaScriptPath, false);
                }
                node->bufferL.assign(2048, 0.0f); node->bufferR.assign(2048, 0.0f);
                if (node->id == "hw-drum")
                {
                    for (int k = 0; k < 5; ++k)
                    {
                        node->subBuffersL[static_cast<size_t>(k)].assign(2048, 0.0f);
                        node->subBuffersR[static_cast<size_t>(k)].assign(2048, 0.0f);
                    }
                }
                newNodes.push_back(node);
            }
        }
        const std::lock_guard<std::mutex> lock(graphMutex);
        graphNodes = std::move(newNodes); activeRoutes = routes;
        for (const auto& r : activeRoutes)
        {
            if (r.sourcePinId == "sync:bpm" || r.sourcePinId.startsWith("sync:bpm"))
            {
                if (r.targetPinId == "sync:bpm" || r.targetPinId.startsWith("sync:bpm"))
                {
                    float srcBpm = 120.0f;
                    for (const auto& sn : graphNodes) if (sn->id == r.sourceNodeId && sn->processor != nullptr) { srcBpm = sn->processor->getBpm(); break; }
                    for (auto& tn : graphNodes) if (tn->id == r.targetNodeId && tn->processor != nullptr) { tn->processor->setBpm(srcBpm); }
                }
            }
            else if (r.sourcePinId == "sync:steps" || r.sourcePinId.startsWith("sync:step"))
            {
                if (r.targetPinId == "sync:steps" || r.targetPinId.startsWith("sync:step"))
                {
                    int srcSteps = 16;
                    for (const auto& sn : graphNodes) if (sn->id == r.sourceNodeId && sn->processor != nullptr) { srcSteps = sn->processor->getSteps(); break; }
                    for (auto& tn : graphNodes) if (tn->id == r.targetNodeId && tn->processor != nullptr) { tn->processor->setSteps(srcSteps); }
                }
            }
            else if (r.sourcePinId == "sync:chord" || r.sourcePinId.startsWith("sync:chord"))
            {
                if (r.targetPinId == "sync:chord" || r.targetPinId.startsWith("sync:chord"))
                {
                    int srcRoot = 0, srcType = 0;
                    for (const auto& sn : graphNodes) if (sn->id == r.sourceNodeId && sn->processor != nullptr) { srcRoot = sn->processor->getChordRoot(); srcType = sn->processor->getChordType(); break; }
                    for (auto& tn : graphNodes) if (tn->id == r.targetNodeId && tn->processor != nullptr) { tn->processor->setChord(srcRoot, srcType); }
                }
            }
        }
    }

    void syncGraphRoutes(const std::vector<NodeAudioRoute>& routes)
    {
        const std::lock_guard<std::mutex> lock(graphMutex);
        activeRoutes = routes;
    }

    // ========================================================================
    // Controlli Standard V2 per Nodo: Volume, Dry/Wet, Bypass, VU-Meter
    // ========================================================================
    void setNodeBpm(const juce::String& nodeId, float newBpm)
    {
        const std::lock_guard<std::mutex> lock(graphMutex);
        for (auto& n : graphNodes)
        {
            if (n->id == nodeId && n->processor != nullptr)
            {
                n->processor->setBpm(newBpm);
                break;
            }
        }
        propagateBpmSyncLocked(nodeId, newBpm);
    }

    void setNodeSteps(const juce::String& nodeId, int newSteps)
    {
        const std::lock_guard<std::mutex> lock(graphMutex);
        for (auto& n : graphNodes)
        {
            if (n->id == nodeId && n->processor != nullptr)
            {
                n->processor->setSteps(newSteps);
                break;
            }
        }
        for (const auto& r : activeRoutes)
        {
            if (r.sourceNodeId == nodeId && (r.sourcePinId == "sync:steps" || r.sourcePinId.startsWith("sync:step")))
            {
                if (r.targetPinId == "sync:steps" || r.targetPinId.startsWith("sync:step"))
                {
                    for (auto& target : graphNodes)
                    {
                        if (target->id == r.targetNodeId && target->processor != nullptr)
                        {
                            target->processor->setSteps(newSteps);
                        }
                    }
                }
            }
        }
    }

    void setNodeChord(const juce::String& nodeId, int rootNote, int chordType)
    {
        const std::lock_guard<std::mutex> lock(graphMutex);
        for (auto& n : graphNodes)
        {
            if (n->id == nodeId && n->processor != nullptr)
            {
                n->processor->setChord(rootNote, chordType);
                break;
            }
        }
        propagateChordSyncLocked(nodeId, rootNote, chordType);
    }

    void setTargetMidiNote(const juce::String& nodeId, int midiNote)
    {
        const std::lock_guard<std::mutex> lock(graphMutex);
        for (auto& n : graphNodes)
        {
            if (n->id == nodeId && n->processor != nullptr)
            {
                n->processor->setTargetMidiNote(midiNote);
                break;
            }
        }
    }

    void setNodeToneNumber(const juce::String& nodeId, int toneNumber, bool applyDefaultEnvelope = true)
    {
        const std::lock_guard<std::mutex> lock(graphMutex);
        for (auto& n : graphNodes)
        {
            if (n->id == nodeId && n->processor != nullptr)
            {
                if (auto* sf = dynamic_cast<dsp::SoundFontInstrumentProcessor*>(n->processor.get()))
                    sf->setToneNumber(toneNumber, applyDefaultEnvelope);
                else
                {
                    const int total = juce::jmax(2, dsp::MiMOSoundBank::instance().isAvailable()
                        ? dsp::MiMOSoundBank::instance().getTotalPresetCount()
                        : dsp::ct200::kTotalTones);
                    n->processor->setParameter("program", static_cast<float>(toneNumber - 1) / static_cast<float>(total - 1));
                }
                break;
            }
        }
    }

    bool loadNodeSoundFont(const juce::String& nodeId, const juce::File& file, juce::String& outSummary)
    {
        std::shared_ptr<GraphNode> target;
        {
            const std::lock_guard<std::mutex> lock(graphMutex);
            for (auto& n : graphNodes)
            {
                if (n->id == nodeId)
                {
                    target = n;
                    break;
                }
            }
        }
        if (target == nullptr || target->processor == nullptr)
        {
            outSummary = "Nodo non attivo";
            return false;
        }
        if (auto* sf = dynamic_cast<dsp::SoundFontInstrumentProcessor*>(target->processor.get()))
            return sf->loadSoundFontFile(file, outSummary);

        outSummary = "Questo strumento non supporta SF2";
        return false;
    }

    void clearNodeSoundFont(const juce::String& nodeId)
    {
        const std::lock_guard<std::mutex> lock(graphMutex);
        for (auto& n : graphNodes)
        {
            if (n->id == nodeId && n->processor != nullptr)
            {
                if (auto* sf = dynamic_cast<dsp::SoundFontInstrumentProcessor*>(n->processor.get()))
                    sf->clearSoundFont();
                break;
            }
        }
    }

    // ========================================================================
    // Bridge Plugin Esterni VST3 (Moduli B - Fase 15.1)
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

    std::shared_ptr<GraphNode> findGraphNodeSafe(const juce::String& nodeId) const
    {
        const std::lock_guard<std::mutex> lock(graphMutex);
        for (const auto& n : graphNodes)
            if (n->id == nodeId)
                return n;
        return nullptr;
    }

    Vst3BridgeStatusSnapshot getVst3StatusSnapshot(const juce::String& nodeId) const
    {
        Vst3BridgeStatusSnapshot snap;
        auto target = findGraphNodeSafe(nodeId);
        if (target == nullptr)
            return snap;
        if (auto* vst = dynamic_cast<dsp::Vst3BridgeProcessor*>(target->processor.get()))
        {
            snap.state = vst->getBridgeState();
            snap.pluginName = vst->getLoadedPluginName();
            snap.statusMsg = vst->getStatusMessage();
            snap.pluginId = vst->getLoadedPluginIdentifier();
            snap.pluginPath = vst->getLoadedPluginPath();
            snap.isInstrument = vst->isLoadedPluginInstrument();
            snap.hasEditor = vst->hasNativeEditor();
            snap.learnSlot = vst->getLearnSlot();
            snap.macroCount = vst->getMacroCount();
        }
        return snap;
    }

    std::vector<dsp::Vst3ParamChoice> getVst3AvailableParameters(const juce::String& nodeId) const
    {
        auto target = findGraphNodeSafe(nodeId);
        if (target != nullptr)
            if (auto* vst = dynamic_cast<dsp::Vst3BridgeProcessor*>(target->processor.get()))
                return vst->getAvailableParameters();
        return {};
    }

    void loadVst3OnNode(const juce::String& nodeId, const dsp::ExternalPluginDescriptor& desc)
    {
        auto target = findGraphNodeSafe(nodeId);
        if (target != nullptr)
            if (auto* vst = dynamic_cast<dsp::Vst3BridgeProcessor*>(target->processor.get()))
                vst->loadPluginAsync(desc);
    }

    void unloadVst3OnNode(const juce::String& nodeId)
    {
        auto target = findGraphNodeSafe(nodeId);
        if (target != nullptr)
            if (auto* vst = dynamic_cast<dsp::Vst3BridgeProcessor*>(target->processor.get()))
                vst->unloadPlugin();
    }

    void setVst3NodeMacroCount(const juce::String& nodeId, int count)
    {
        auto target = findGraphNodeSafe(nodeId);
        if (target != nullptr)
            if (auto* vst = dynamic_cast<dsp::Vst3BridgeProcessor*>(target->processor.get()))
                vst->setMacroCount(count);
    }

    void setVst3NodeLearnSlot(const juce::String& nodeId, int slot)
    {
        auto target = findGraphNodeSafe(nodeId);
        if (target != nullptr)
            if (auto* vst = dynamic_cast<dsp::Vst3BridgeProcessor*>(target->processor.get()))
                vst->setLearnSlot(slot);
    }

    void assignVst3NodeMacroParam(const juce::String& nodeId, int macroSlot, int paramIdx)
    {
        auto target = findGraphNodeSafe(nodeId);
        if (target != nullptr)
            if (auto* vst = dynamic_cast<dsp::Vst3BridgeProcessor*>(target->processor.get()))
                vst->assignMacroParameter(macroSlot, paramIdx);
    }

    juce::String captureVst3NodeStateBase64(const juce::String& nodeId) const
    {
        auto target = findGraphNodeSafe(nodeId);
        if (target != nullptr)
            if (auto* vst = dynamic_cast<dsp::Vst3BridgeProcessor*>(target->processor.get()))
                return vst->captureStateBase64();
        return {};
    }

    bool pollVst3UiSync(const juce::String& nodeId,
                        Vst3BridgeStatusSnapshot& outSnap,
                        std::array<dsp::Vst3MacroUiState, dsp::Vst3BridgeProcessor::kMaxMacros>& outMacros,
                        std::array<int, dsp::Vst3BridgeProcessor::kMaxMacros>& outIndices)
    {
        auto target = findGraphNodeSafe(nodeId);
        if (target == nullptr)
            return false;
        auto* vst = dynamic_cast<dsp::Vst3BridgeProcessor*>(target->processor.get());
        if (vst == nullptr || !vst->consumeUiSyncDirty())
            return false;
        vst->refreshMacroMetadataCacheIfNeeded();
        outSnap.state = vst->getBridgeState();
        outSnap.pluginName = vst->getLoadedPluginName();
        outSnap.statusMsg = vst->getStatusMessage();
        outSnap.pluginId = vst->getLoadedPluginIdentifier();
        outSnap.pluginPath = vst->getLoadedPluginPath();
        outSnap.isInstrument = vst->isLoadedPluginInstrument();
        outSnap.hasEditor = vst->hasNativeEditor();
        outSnap.learnSlot = vst->getLearnSlot();
        outSnap.macroCount = vst->getMacroCount();
        outIndices = vst->getMacroParamIndices();
        for (int i = 0; i < dsp::Vst3BridgeProcessor::kMaxMacros; ++i)
            outMacros[static_cast<size_t>(i)] = vst->getMacroUiState(i);
        return true;
    }

    bool withVst3BridgeForNode(const juce::String& nodeId,
                               std::function<void(dsp::Vst3BridgeProcessor&)> fn)
    {
        auto target = findGraphNodeSafe(nodeId);
        if (target == nullptr)
            return false;
        if (auto* vst = dynamic_cast<dsp::Vst3BridgeProcessor*>(target->processor.get()))
        {
            if (fn)
                fn(*vst);
            return true;
        }
        return false;
    }

    // ========================================================================
    // Moduli C (15.3): Scripting Engine Sandboxed Lua 5.4
    // ========================================================================
    dsp::LuaUiSnapshot getLuaUiSnapshot(const juce::String& nodeId) const
    {
        auto target = findGraphNodeSafe(nodeId);
        if (target != nullptr)
            if (auto* lua = dynamic_cast<dsp::LuaScriptNode*>(target->processor.get()))
                return lua->getUiSnapshot();
        return {};
    }

    int getLuaUiVersion(const juce::String& nodeId) const
    {
        auto target = findGraphNodeSafe(nodeId);
        if (target != nullptr)
            if (auto* lua = dynamic_cast<dsp::LuaScriptNode*>(target->processor.get()))
                return lua->getUiSyncVersion();
        return 0;
    }

    juce::String getLuaSourceText(const juce::String& nodeId) const
    {
        auto target = findGraphNodeSafe(nodeId);
        if (target != nullptr)
            if (auto* lua = dynamic_cast<dsp::LuaScriptNode*>(target->processor.get()))
                return lua->getCurrentSourceText();
        return {};
    }

    juce::String getLuaScriptPath(const juce::String& nodeId) const
    {
        auto target = findGraphNodeSafe(nodeId);
        if (target != nullptr)
            if (auto* lua = dynamic_cast<dsp::LuaScriptNode*>(target->processor.get()))
                return lua->getScriptPath();
        return {};
    }

    bool loadLuaScriptOnNode(const juce::String& nodeId, const juce::File& file)
    {
        auto target = findGraphNodeSafe(nodeId);
        if (target != nullptr)
            if (auto* lua = dynamic_cast<dsp::LuaScriptNode*>(target->processor.get()))
                return lua->loadScriptFile(file, false);
        return false;
    }

    bool loadLuaTextOnNode(const juce::String& nodeId, const juce::String& code, const juce::String& sourcePath)
    {
        auto target = findGraphNodeSafe(nodeId);
        if (target != nullptr)
            if (auto* lua = dynamic_cast<dsp::LuaScriptNode*>(target->processor.get()))
                return lua->loadScriptText(code, sourcePath, true);
        return false;
    }

    bool reloadLuaNode(const juce::String& nodeId)
    {
        auto target = findGraphNodeSafe(nodeId);
        if (target != nullptr)
            if (auto* lua = dynamic_cast<dsp::LuaScriptNode*>(target->processor.get()))
                return lua->reloadCurrentFile();
        return false;
    }

    void clearLuaNode(const juce::String& nodeId)
    {
        auto target = findGraphNodeSafe(nodeId);
        if (target != nullptr)
            if (auto* lua = dynamic_cast<dsp::LuaScriptNode*>(target->processor.get()))
                lua->clearScript();
    }

    void toggleLuaPlay(const juce::String& nodeId)
    {
        auto target = findGraphNodeSafe(nodeId);
        if (target != nullptr)
            if (auto* lua = dynamic_cast<dsp::LuaScriptNode*>(target->processor.get()))
                lua->setPlaying(!lua->isPlaying());
    }

    bool isNodeUsingSoundFont(const juce::String& nodeId) const
    {
        const std::lock_guard<std::mutex> lock(graphMutex);
        for (const auto& n : graphNodes)
        {
            if (n->id == nodeId && n->processor != nullptr)
            {
                if (const auto* sf = dynamic_cast<const dsp::SoundFontInstrumentProcessor*>(n->processor.get()))
                    return sf->hasLoadedSoundFont();
                break;
            }
        }
        return false;
    }

    bool isNodeUsingCustomSoundFont(const juce::String& nodeId) const
    {
        const std::lock_guard<std::mutex> lock(graphMutex);
        for (const auto& n : graphNodes)
        {
            if (n->id == nodeId && n->processor != nullptr)
            {
                if (const auto* sf = dynamic_cast<const dsp::SoundFontInstrumentProcessor*>(n->processor.get()))
                    return sf->hasCustomSoundFont();
                break;
            }
        }
        return false;
    }

    int getNodeSoundFontPresetCount(const juce::String& nodeId) const
    {
        const std::lock_guard<std::mutex> lock(graphMutex);
        for (const auto& n : graphNodes)
        {
            if (n->id == nodeId && n->processor != nullptr)
            {
                if (const auto* sf = dynamic_cast<const dsp::SoundFontInstrumentProcessor*>(n->processor.get()))
                    return sf->getSoundFontPresetCount();
                break;
            }
        }
        return 0;
    }

    void pollInstrumentBankCaches()
    {
        std::vector<dsp::SoundFontInstrumentProcessor*> targets;
        {
            const std::lock_guard<std::mutex> lock(graphMutex);
            for (const auto& n : graphNodes)
            {
                if (n->processor != nullptr)
                    if (auto* sf = dynamic_cast<dsp::SoundFontInstrumentProcessor*>(n->processor.get()))
                        targets.push_back(sf);
            }
        }
        for (auto* sf : targets)
            sf->attachReadyCategoryHandles();
    }

    juce::String getNodeSoundFontName(const juce::String& nodeId) const
    {
        const std::lock_guard<std::mutex> lock(graphMutex);
        for (const auto& n : graphNodes)
        {
            if (n->id == nodeId && n->processor != nullptr)
            {
                if (const auto* sf = dynamic_cast<const dsp::SoundFontInstrumentProcessor*>(n->processor.get()))
                    return sf->getLoadedSoundFontName();
                break;
            }
        }
        return {};
    }

    int sendProgramChangeFromAllKeyboards(int bank, int gmProgram)
    {
        int firstUpdatedTone = 0;
        const std::lock_guard<std::mutex> lock(graphMutex);

        for (const auto& src : graphNodes)
        {
            if (!src->id.startsWith("hw-midi-keyboard") || src->isBypassed.load())
                continue;

            for (const auto& r : activeRoutes)
            {
                if (r.sourceNodeId != src->id)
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
                                if (target->id == rHw.targetNodeId && target->processor != nullptr)
                                    if (auto* sf = dynamic_cast<dsp::SoundFontInstrumentProcessor*>(target->processor.get()))
                                    {
                                        sf->setMidiBankAndProgram(bank, gmProgram);
                                        if (firstUpdatedTone == 0)
                                            firstUpdatedTone = sf->getToneNumber();
                                    }
                        }
                    }
                }
                else
                {
                    for (auto& target : graphNodes)
                        if (target->id == r.targetNodeId && target->processor != nullptr)
                            if (auto* sf = dynamic_cast<dsp::SoundFontInstrumentProcessor*>(target->processor.get()))
                            {
                                sf->setMidiBankAndProgram(bank, gmProgram);
                                if (firstUpdatedTone == 0)
                                    firstUpdatedTone = sf->getToneNumber();
                            }
                }
            }
        }
        return (firstUpdatedTone > 0) ? firstUpdatedTone : 0;
    }

    void setNodeTriggerMode(const juce::String& nodeId, bool resetMode)
    {
        const std::lock_guard<std::mutex> lock(graphMutex);
        for (auto& n : graphNodes)
        {
            if (n->id == nodeId && n->processor != nullptr)
            {
                n->processor->setTriggerIsReset(resetMode);
                break;
            }
        }
    }

    void setNodeVolume(const juce::String& nodeId, float gainLinear)
    {
        const std::lock_guard<std::mutex> lock(graphMutex);
        for (auto& n : graphNodes) if (n->id == nodeId) { n->outputGain.store(gainLinear); if (n->processor) n->processor->setOutputGain(gainLinear); break; }
    }

    void setNodeDryWet(const juce::String& nodeId, float mixNormalized)
    {
        const std::lock_guard<std::mutex> lock(graphMutex);
        for (auto& n : graphNodes) if (n->id == nodeId) { n->dryWet.store(mixNormalized); if (n->processor) n->processor->setDryWet(mixNormalized); break; }
    }

    void setNodeBypass(const juce::String& nodeId, bool isBypassed)
    {
        const std::lock_guard<std::mutex> lock(graphMutex);
        for (auto& n : graphNodes) if (n->id == nodeId) { n->isBypassed.store(isBypassed); if (n->processor) n->processor->setBypass(isBypassed); break; }
    }

    bool getNodeBypass(const juce::String& nodeId) const
    {
        const std::lock_guard<std::mutex> lock(graphMutex);
        for (const auto& n : graphNodes) if (n->id == nodeId) return n->isBypassed.load();
        return false;
    }

    std::vector<std::shared_ptr<GraphNode>> getGraphNodesSnapshot() const
    {
        const std::lock_guard<std::mutex> lock(graphMutex);
        return graphNodes;
    }

    float getNodePeak(const juce::String& nodeId) const
    {
        const std::lock_guard<std::mutex> lock(graphMutex);
        for (const auto& n : graphNodes) if (n->id == nodeId) return n->realtimePeak.load();
        return 0.0f;
    }

    float getNodeModulationValue(const juce::String& nodeId, const juce::String& pinId = "mod:out") const
    {
        const std::lock_guard<std::mutex> lock(graphMutex);
        for (const auto& n : graphNodes)
        {
            if (n->id == nodeId)
            {
                if (n->id.startsWithIgnoreCase("hw-midi-keyboard") && pinId == "mod:gate")
                    return n->heldMidiNotes.load(std::memory_order_acquire) > 0 ? 1.0f : 0.0f;
                if (n->processor != nullptr)
                    return n->processor->getModulationValue(pinId);
            }
        }
        return -1.0f;
    }

    int getLooperStateForNode(const juce::String& nodeId) const
    {
        const std::lock_guard<std::mutex> lock(graphMutex);
        for (const auto& n : graphNodes) if (n->id == nodeId) if (auto* lp = dynamic_cast<dsp::TapeLooperProcessor*>(n->processor.get())) return static_cast<int>(lp->getLoopState());
        return 0;
    }

    float getLooperPlayheadForNode(const juce::String& nodeId) const
    {
        const std::lock_guard<std::mutex> lock(graphMutex);
        for (const auto& n : graphNodes) if (n->id == nodeId) if (auto* lp = dynamic_cast<dsp::TapeLooperProcessor*>(n->processor.get())) return lp->getPlayheadNormalized();
        return 0.0f;
    }

    bool getLooperReverseForNode(const juce::String& nodeId) const
    {
        const std::lock_guard<std::mutex> lock(graphMutex);
        for (const auto& n : graphNodes) if (n->id == nodeId) if (auto* lp = dynamic_cast<dsp::TapeLooperProcessor*>(n->processor.get())) return lp->isReverse();
        return false;
    }

    bool getLooperHalfSpeedForNode(const juce::String& nodeId) const
    {
        const std::lock_guard<std::mutex> lock(graphMutex);
        for (const auto& n : graphNodes) if (n->id == nodeId) if (auto* lp = dynamic_cast<dsp::TapeLooperProcessor*>(n->processor.get())) return lp->isHalfSpeed();
        return false;
    }

    int getSequencerStepForNode(const juce::String& nodeId) const
    {
        const std::lock_guard<std::mutex> lock(graphMutex);
        for (const auto& n : graphNodes) if (n->id == nodeId) if (auto* seq = dynamic_cast<dsp::StepSequencerNode*>(n->processor.get())) return seq->getCurrentStep();
        return 0;
    }

    int getSequencerStepCountForNode(const juce::String& nodeId) const
    {
        const std::lock_guard<std::mutex> lock(graphMutex);
        for (const auto& n : graphNodes)
            if (n->id == nodeId && n->processor != nullptr)
                return n->processor->getSteps();
        return 16;
    }

    void setSequencerStepValue(const juce::String& nodeId, int stepIdx, float normVal)
    {
        const std::lock_guard<std::mutex> lock(graphMutex);
        for (auto& n : graphNodes) if (n->id == nodeId) if (auto* seq = dynamic_cast<dsp::StepSequencerNode*>(n->processor.get())) seq->setStepValue(stepIdx, normVal, true);
    }

    float getSequencerStepValue(const juce::String& nodeId, int stepIdx) const
    {
        const std::lock_guard<std::mutex> lock(graphMutex);
        for (const auto& n : graphNodes) if (n->id == nodeId) if (auto* seq = dynamic_cast<dsp::StepSequencerNode*>(n->processor.get())) return seq->getStepValue(stepIdx);
        return 0.5f;
    }

    void toggleSequencerPlay(const juce::String& nodeId)
    {
        const std::lock_guard<std::mutex> lock(graphMutex);
        for (auto& n : graphNodes)
            if (n->id == nodeId)
                if (auto* seq = dynamic_cast<dsp::StepSequencerNode*>(n->processor.get()))
                    seq->setPlaying(!seq->isPlaying());
    }

    // ========================================================================
    // Fase 14.5 & 14.6: Telemetria e Comandi Harmonic / Clocked / Phrase-Seq
    // ========================================================================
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

    HarmonicUiTelemetry getHarmonicUiState(const juce::String& nodeId) const
    {
        HarmonicUiTelemetry t;
        const std::lock_guard<std::mutex> lock(graphMutex);
        for (const auto& n : graphNodes)
        {
            if (n->id == nodeId)
            {
                if (auto* h = dynamic_cast<dsp::HarmonicDirectorNode*>(n->processor.get()))
                {
                    t.root = h->getActiveRoot();
                    t.scaleIdx = h->getActiveScaleIdx();
                    t.confidencePct = h->getConfidencePct();
                    t.chordRoot = h->getChordRoot();
                    t.chordType = h->getChordType();
                    t.lastNotePc = h->getLastInputPitchClass();
                    t.scaleMask = h->getScaleMask();
                    t.chordMask = h->getChordMask();
                    t.tension = h->getHarmonicTension();
                    t.autoKey = h->isAutoKeyMode();
                    t.melodyPass = h->isMelodyPassThrough();
                    for (int i = 0; i < 12; ++i) t.pitchHeat[i] = h->getPitchHeat(i);
                    for (int k = 0; k < 4; ++k) t.suggestions[k] = h->getSuggestion(k);
                }
                break;
            }
        }
        return t;
    }

    void harmonicAction(const juce::String& nodeId, const juce::String& action, int arg = 0)
    {
        const std::lock_guard<std::mutex> lock(graphMutex);
        for (auto& n : graphNodes)
        {
            if (n->id != nodeId) continue;
            if (auto* h = dynamic_cast<dsp::HarmonicDirectorNode*>(n->processor.get()))
            {
                if (action == "toggleAuto")       h->setAutoKeyMode(!h->isAutoKeyMode());
                else if (action == "togglePass")  h->setMelodyPassThrough(!h->isMelodyPassThrough());
                else if (action == "stepRoot")    h->stepManualRoot(arg);
                else if (action == "stepScale")   h->stepManualScale(arg);
                else if (action == "audition")    h->auditionPitchClass(arg);
                else if (action == "suggest")     h->applySuggestionAndEmit(arg);
                else if (action == "clear")       h->clearMelodicMemory();
            }
            break;
        }
    }

    struct ClockedUiTelemetry
    {
        float bpm = 120.0f;
        bool playing = true;
        int ratioIdx[3]{ 5, 7, 9 };
        float ledGlow[3]{ 0.0f, 0.0f, 0.0f };
    };

    ClockedUiTelemetry getClockedUiState(const juce::String& nodeId) const
    {
        ClockedUiTelemetry t;
        const std::lock_guard<std::mutex> lock(graphMutex);
        for (const auto& n : graphNodes)
        {
            if (n->id == nodeId)
            {
                if (auto* clk = dynamic_cast<dsp::ClockedMasterNode*>(n->processor.get()))
                {
                    t.bpm = clk->getBpm();
                    t.playing = clk->isPlaying();
                    for (int c = 0; c < 3; ++c)
                    {
                        t.ratioIdx[c] = clk->getChannelRatioIndex(c);
                        t.ledGlow[c] = clk->getChannelLedGlow(c);
                    }
                }
                break;
            }
        }
        return t;
    }

    void clockedAction(const juce::String& nodeId, const juce::String& action, int ch = 0, int delta = 0)
    {
        const std::lock_guard<std::mutex> lock(graphMutex);
        for (auto& n : graphNodes)
        {
            if (n->id != nodeId) continue;
            if (auto* clk = dynamic_cast<dsp::ClockedMasterNode*>(n->processor.get()))
            {
                if (action == "togglePlay")    clk->setPlaying(!clk->isPlaying());
                else if (action == "restart")  clk->restartPhase();
                else if (action == "stepRatio") clk->stepChannelRatio(ch, delta);
            }
            break;
        }
    }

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

    PhraseUiTelemetry getPhraseUiState(const juce::String& nodeId) const
    {
        PhraseUiTelemetry t;
        const std::lock_guard<std::mutex> lock(graphMutex);
        for (const auto& n : graphNodes)
        {
            if (n->id == nodeId)
            {
                if (auto* phr = dynamic_cast<dsp::PhraseDirectorNode*>(n->processor.get()))
                {
                    t.bpm = phr->getBpm();
                    t.playing = phr->isPlaying();
                    t.loopSong = phr->isLoopEnabled();
                    t.activeBlocks = phr->getActiveBlockCount();
                    t.beatsPerBar = phr->getBeatsPerBar();
                    t.currentBlock = phr->getCurrentBlock();
                    t.currentBar = phr->getCurrentBar();
                    t.currentBeat = phr->getCurrentBeat();
                    t.progress = phr->getModulationValue("mod:out");
                    for (int i = 0; i < dsp::PhraseDirectorNode::kMaxBlocks; ++i)
                        t.blocks[i] = phr->getBlockData(i);
                }
                break;
            }
        }
        return t;
    }

    void phraseAction(const juce::String& nodeId, const juce::String& action, int idx = 0, int delta = 0)
    {
        const std::lock_guard<std::mutex> lock(graphMutex);
        for (auto& n : graphNodes)
        {
            if (n->id != nodeId) continue;
            if (auto* phr = dynamic_cast<dsp::PhraseDirectorNode*>(n->processor.get()))
            {
                if (action == "togglePlay")       phr->setPlaying(!phr->isPlaying());
                else if (action == "toggleLoop")  phr->setLoopEnabled(!phr->isLoopEnabled());
                else if (action == "toggleMeter") phr->toggleMeter();
                else if (action == "restart")     phr->jumpToBlock(0, true);
                else if (action == "addBlock")    phr->setActiveBlockCount(phr->getActiveBlockCount() + 1);
                else if (action == "remBlock")    phr->setActiveBlockCount(phr->getActiveBlockCount() - 1);
                else if (action == "setBlocks")   phr->setActiveBlockCount(idx);
                else if (action == "jump")        phr->jumpToBlock(idx, true);
                else if (action == "cycleType")
                {
                    auto b = phr->getBlockData(idx);
                    b.sectionType = (b.sectionType + 1) % 8;
                    phr->setBlockData(idx, b);
                }
                else if (action == "cycleBars")
                {
                    auto b = phr->getBlockData(idx);
                    b.bars = dsp::PhraseDirectorNode::cycleBarLength(b.bars);
                    phr->setBlockData(idx, b);
                }
                else if (action == "cycleSlot")
                {
                    auto b = phr->getBlockData(idx);
                    b.sceneSlot = (b.sceneSlot >= 4) ? -1 : (b.sceneSlot + 1);
                    phr->setBlockData(idx, b);
                }
                else if (action == "cycleChord")
                {
                    auto b = phr->getBlockData(idx);
                    if (delta == 0)
                        b.chordRoot = (b.chordRoot + 1) % 12;
                    else
                        b.chordType = (b.chordType + 1) % 8;
                    phr->setBlockData(idx, b);
                    if (idx == phr->getCurrentBlock())
                        propagateChordSyncLocked(nodeId, b.chordRoot, b.chordType);
                }
            }
            break;
        }
    }

    int pollPendingSceneSwitchSlot()
    {
        const std::lock_guard<std::mutex> lock(graphMutex);
        for (auto& n : graphNodes)
        {
            if (auto* phr = dynamic_cast<dsp::PhraseDirectorNode*>(n->processor.get()))
            {
                const int slot = phr->pollPendingSceneSlot();
                if (slot >= 0)
                    return slot;
            }
        }
        return -1;
    }

    bool pollAnyActiveDirectorOrClock() const
    {
        const std::lock_guard<std::mutex> lock(graphMutex);
        for (const auto& n : graphNodes)
        {
            if (auto* clk = dynamic_cast<dsp::ClockedMasterNode*>(n->processor.get()))
                if (clk->isPlaying()) return true;
            if (auto* phr = dynamic_cast<dsp::PhraseDirectorNode*>(n->processor.get()))
                if (phr->isPlaying()) return true;
        }
        return false;
    }

    // ========================================================================
    // Trigger ed Eventi
    // ========================================================================
    void triggerInstrument(const juce::String& targetNodeId, int subVoice, float velocity)
    {
        const std::lock_guard<std::mutex> lock(triggerMutex);
        pendingTriggers.push_back({ targetNodeId, subVoice, juce::jlimit(0.1f, 1.0f, velocity), -1, false });
    }

    void triggerMidiFromAllKeyboards(int midiNote, float velocity, bool isNoteOn)
    {
        std::vector<juce::String> kbdIds;
        {
            const std::lock_guard<std::mutex> lock(graphMutex);
            for (const auto& n : graphNodes)
                if (n->id.startsWith("hw-midi-keyboard") && !n->isBypassed.load())
                    kbdIds.push_back(n->id);
        }
        for (const auto& id : kbdIds)
            triggerMidiFromSource(id, midiNote, velocity, isNoteOn);
    }

    void triggerMidiFromSource(const juce::String& sourceId, int midiNote, float velocity, bool isNoteOn)
    {
        struct MidiAction { juce::String nodeId; int subVoice = 0; int midiNote = -1; bool isNoteOff = false; };
        struct ModAction { juce::String nodeId; juce::String paramKey; float val = 0.0f; };
        std::vector<MidiAction> actions;
        std::vector<ModAction> mods;

        const float vel = juce::jlimit(0.05f, 1.0f, velocity);
        const float pitchNorm = juce::jlimit(0.0f, 1.0f, static_cast<float>(midiNote - 36) / 48.0f);

        bool kbdHasAudioOut = false;
        {
            const std::lock_guard<std::mutex> lock(graphMutex);
            for (const auto& n : graphNodes)
            {
                if (n->id == sourceId)
                {
                    const int cur = n->heldMidiNotes.load(std::memory_order_acquire);
                    n->heldMidiNotes.store(isNoteOn ? (cur + 1) : std::max(0, cur - 1), std::memory_order_release);
                    break;
                }
            }
            for (const auto& r : activeRoutes)
            {
                if (r.sourceNodeId != sourceId)
                    continue;

                if (r.sourcePinId == "audio:out")
                {
                    kbdHasAudioOut = true;
                    continue;
                }

                if (r.targetPinId.startsWith("param:") || (r.targetPinId.startsWith("mod:") && r.targetPinId != "mod:gate"))
                {
                    const juce::String pKey = r.targetPinId.startsWith("param:") ? r.targetPinId.substring(6) : r.targetPinId.substring(4);
                    if (r.sourcePinId == "cv:pitch" && isNoteOn)
                        mods.push_back({ r.targetNodeId, pKey, pitchNorm });
                    else if (r.sourcePinId == "mod:vel" && isNoteOn)
                        mods.push_back({ r.targetNodeId, pKey, vel });
                    else if (r.sourcePinId == "mod:gate")
                        mods.push_back({ r.targetNodeId, pKey, isNoteOn ? 1.0f : 0.0f });
                    continue;
                }

                if (r.sourcePinId == "cv:pitch" || r.sourcePinId == "mod:vel" || r.sourcePinId == "mod:gate")
                    continue;

                if (r.targetPinId == "trigger:kick")       { if (isNoteOn) actions.push_back({ r.targetNodeId, 0, -1, false }); continue; }
                if (r.targetPinId == "trigger:snare")      { if (isNoteOn) actions.push_back({ r.targetNodeId, 1, -1, false }); continue; }
                if (r.targetPinId == "trigger:hat")        { if (isNoteOn) actions.push_back({ r.targetNodeId, 2, -1, false }); continue; }
                if (r.targetPinId == "trigger:tom")        { if (isNoteOn) actions.push_back({ r.targetNodeId, 3, -1, false }); continue; }
                if (r.targetPinId == "trigger:clap")       { if (isNoteOn) actions.push_back({ r.targetNodeId, 4, -1, false }); continue; }

                if (r.targetNodeId == "rockpi")
                {
                    for (const auto& r2 : activeRoutes)
                        if (r2.sourceNodeId == "rockpi" && !r2.isModulation && !r2.sourcePinId.startsWith("audio:"))
                            actions.push_back({ r2.targetNodeId, midiNote % 12, midiNote, !isNoteOn });
                }
                else
                {
                    actions.push_back({ r.targetNodeId, midiNote % 12, midiNote, !isNoteOn });
                }
            }
            if (kbdHasAudioOut && sourceId.startsWithIgnoreCase("hw-midi-keyboard"))
                actions.push_back({ sourceId, midiNote % 12, midiNote, !isNoteOn });
        }

        for (const auto& m : mods)
            setModulation(m.nodeId, m.paramKey, m.val);

        if (!actions.empty())
        {
            const std::lock_guard<std::mutex> lock(triggerMutex);
            for (const auto& a : actions)
                pendingTriggers.push_back({ a.nodeId, a.subVoice, vel, a.midiNote, a.isNoteOff });
        }
    }

    struct TargetAction { juce::String nodeId; int voiceIdx = 0; };

    void triggerFromSource(const juce::String& sourceId, int subVoice, float velocity, bool isSecondary = false, const juce::String& sourcePinId = {})
    {
        const bool isVisionHand = (sourceId == "hw-eye" || sourceId == "hw-webcam");
        const bool isVisionFace = (sourceId == "hw-brows" || sourceId == "hw-eyes" || sourceId == "hw-smile" || sourceId == "hw-mustache");
        const bool isVisionBodyOrGest = (sourceId == "hw-body" || sourceId == "hw-gest-hands" || sourceId == "hw-gest-face" ||
                                         sourceId == "hw-gest-body" || sourceId == "hw-gest-social");

        std::vector<TargetAction> targets;
        {
            const std::lock_guard<std::mutex> lock(graphMutex);
            for (const auto& r : activeRoutes)
            {
                const bool matchSource = (r.sourceNodeId == sourceId ||
                                         (sourceId == "hw-eye" && r.sourceNodeId == "hw-webcam") ||
                                         (sourceId == "hw-webcam" && r.sourceNodeId == "hw-eye"));
                bool pinMatches = false;
                int specificVoice = subVoice;

                if (r.sourcePinId == sourcePinId && sourcePinId.isNotEmpty())
                {
                    pinMatches = true;
                    if (r.targetPinId == "trigger:kick")       specificVoice = 0;
                    else if (r.targetPinId == "trigger:snare") specificVoice = 1;
                    else if (r.targetPinId == "trigger:hat")   specificVoice = 2;
                    else if (r.targetPinId == "trigger:tom")   specificVoice = 3;
                    else if (r.targetPinId == "trigger:clap")  specificVoice = 4;
                }
                else if (isVisionHand)
                {
                    if (!isSecondary)
                    {
                        if (r.sourcePinId == "inst:dx" || r.sourcePinId == "inst:out") pinMatches = true;
                        else if (subVoice == 0 && (r.sourcePinId == "trigger:dx_pinch_idx" || r.sourcePinId == "trigger:pinch_idx")) pinMatches = true;
                        else if (subVoice == 1 && (r.sourcePinId == "trigger:dx_pinch_mid" || r.sourcePinId == "trigger:pinch_mid")) pinMatches = true;
                        else if (subVoice == 2 && (r.sourcePinId == "trigger:dx_pinch_rng" || r.sourcePinId == "trigger:pinch_rng")) pinMatches = true;
                        else if (subVoice == 3 && (r.sourcePinId == "trigger:dx_pinch_pky" || r.sourcePinId == "trigger:pinch_pky")) pinMatches = true;
                    }
                    else
                    {
                        if (r.sourcePinId == "inst:sx") pinMatches = true;
                        else if (subVoice == 0 && (r.sourcePinId == "trigger:sx_pinch_idx" || r.sourcePinId == "trigger:sx_pinch")) pinMatches = true;
                        else if (subVoice == 1 && r.sourcePinId == "trigger:sx_pinch_mid") pinMatches = true;
                        else if (subVoice == 2 && r.sourcePinId == "trigger:sx_pinch_rng") pinMatches = true;
                        else if (subVoice == 3 && r.sourcePinId == "trigger:sx_pinch_pky") pinMatches = true;
                    }

                    if (pinMatches)
                    {
                        if (r.targetPinId == "trigger:kick")       specificVoice = 0;
                        else if (r.targetPinId == "trigger:snare") specificVoice = 1;
                        else if (r.targetPinId == "trigger:hat")   specificVoice = 2;
                        else if (r.targetPinId == "trigger:tom")   specificVoice = 3;
                        else if (r.targetPinId == "trigger:clap")  specificVoice = 4;
                    }
                }
                else if (isVisionFace || isVisionBodyOrGest)
                {
                    if (r.sourcePinId == "inst:out")
                    {
                        pinMatches = true;
                    }
                    else if (sourceId == "hw-brows")
                    {
                        const bool isDx = (subVoice == 0 || subVoice == 1 || subVoice == 4);
                        const bool isSx = (subVoice == 2 || subVoice == 3 || subVoice == 4);
                        if ((isDx && r.sourcePinId == "inst:dx") || (isSx && r.sourcePinId == "inst:sx"))
                            pinMatches = true;
                    }
                    else if (sourceId == "hw-eyes")
                    {
                        const bool isDx = (subVoice == 0 || subVoice == 2);
                        const bool isSx = (subVoice == 1 || subVoice == 2);
                        if ((isDx && r.sourcePinId == "inst:dx") || (isSx && r.sourcePinId == "inst:sx"))
                            pinMatches = true;
                    }
                    else if (sourceId == "hw-gest-hands")
                    {
                        const bool isDx = (subVoice < 13 || subVoice == 26);
                        const bool isSx = (subVoice >= 13);
                        if ((isDx && r.sourcePinId == "inst:dx") || (isSx && r.sourcePinId == "inst:sx"))
                            pinMatches = true;
                    }
                    else if (sourceId == "hw-body")
                    {
                        if (r.sourcePinId == "inst:dx" || r.sourcePinId == "inst:sx")
                            pinMatches = true;
                    }

                    if (pinMatches)
                    {
                        if (r.targetPinId == "trigger:kick")       specificVoice = 0;
                        else if (r.targetPinId == "trigger:snare") specificVoice = 1;
                        else if (r.targetPinId == "trigger:hat")   specificVoice = 2;
                        else if (r.targetPinId == "trigger:tom")   specificVoice = 3;
                        else if (r.targetPinId == "trigger:clap")  specificVoice = 4;
                    }
                }
                else if (r.targetPinId == "trigger:kick")  { specificVoice = 0; pinMatches = true; }
                else if (r.targetPinId == "trigger:snare") { specificVoice = 1; pinMatches = true; }
                else if (r.targetPinId == "trigger:hat")   { specificVoice = 2; pinMatches = true; }
                else if (r.targetPinId == "trigger:tom")   { specificVoice = 3; pinMatches = true; }
                else if (r.targetPinId == "trigger:clap")  { specificVoice = 4; pinMatches = true; }
                else if (r.sourcePinId == "trigger:out" || r.sourcePinId == "inst:out" || r.targetPinId == "inst:in" || r.targetPinId == "midi:in") pinMatches = true;
                else if (sourceId == "hw-drum")
                {
                    if (r.sourcePinId == ("trigger:piezo" + juce::String(subVoice + 1)) || r.sourcePinId == "trigger:out" || r.sourcePinId == "inst:out")
                        pinMatches = true;
                }
                else if (r.sourcePinId.startsWith("trigger:") || r.targetPinId == "trigger:in") pinMatches = true;

                if (matchSource && pinMatches)
                {
                    juce::String targetInstId = r.targetNodeId;
                    for (const auto& n : graphNodes)
                    {
                        if (n->id == targetInstId && n->isEffect)
                        {
                            for (const auto& r2 : activeRoutes)
                                if (r2.sourceNodeId == targetInstId)
                                    for (const auto& other : graphNodes)
                                        if (other->id == r2.targetNodeId && other->isInstrument) targetInstId = other->id;
                            break;
                        }
                    }
                    targets.push_back({ targetInstId, specificVoice });
                }
            }

            if (targets.empty() && !isVisionFace && !isVisionHand && !isVisionBodyOrGest)
            {
                for (const auto& r : activeRoutes)
                {
                    if (r.sourceNodeId == sourceId)
                    {
                        if (r.targetNodeId == "rockpi")
                        {
                            for (const auto& r2 : activeRoutes)
                                if (r2.sourceNodeId == "rockpi" && !r2.isModulation && !r2.sourcePinId.startsWith("audio:"))
                                    targets.push_back({ r2.targetNodeId, subVoice });
                        }
                        else if (!r.isModulation && !r.sourcePinId.startsWith("audio:"))
                        {
                            targets.push_back({ r.targetNodeId, subVoice });
                        }
                    }
                }
            }

            if (sourceId == "hw-drum")
            {
                bool hasInstInAttached = false;
                bool hasPiezoRawOut = false;
                for (const auto& r : activeRoutes)
                {
                    if (r.sourceNodeId == "hw-drum" && r.sourcePinId.startsWith("audio:piezo_raw_"))
                        hasPiezoRawOut = true;
                    if (r.sourceNodeId == "hw-drum" && (r.targetPinId == "inst:in" || r.sourcePinId == "inst:out"))
                        hasInstInAttached = true;
                    else if (r.targetNodeId == "hw-drum" && r.sourcePinId == "inst:out")
                        hasInstInAttached = true;
                }
                if (!hasInstInAttached || hasPiezoRawOut)
                    targets.push_back({ "hw-drum", subVoice });
            }
        }

        if (targets.empty())
        {
            // Disaccoppiamento Rigoroso: Nessun suono generato se la sorgente non e' collegata a uno strumento
        }
        else
        {
            for (const auto& target : targets) triggerInstrument(target.nodeId, target.voiceIdx, velocity);
        }
    }

    // ========================================================================
    // Streaming Audio Microfono Live Lock-Free (Fase 12.2.2)
    // ========================================================================
    void pushMicrophoneAudio(const float* monoIn, int numSamples) noexcept
    {
        if (monoIn == nullptr || numSamples <= 0) return;
        int wr = micRingWriteIndex.load(std::memory_order_relaxed);
        for (int i = 0; i < numSamples; ++i)
        {
            micRingBuffer[static_cast<size_t>(wr % micRingBufferSize)] = monoIn[i];
            wr++;
        }
        micRingWriteIndex.store(wr, std::memory_order_release);
    }

    // ========================================================================
    // Modulazione Parametri (CV / X-Y-Z Occhio)
    // ========================================================================
    void setModulation(const juce::String& nodeId, const juce::String& paramKey, float valueNorm)
    {
        const float v = juce::jlimit(0.0f, 1.0f, valueNorm);
        const std::lock_guard<std::mutex> lock(graphMutex);
        for (auto& node : graphNodes)
        {
            if (node->id == nodeId)
            {
                if (paramKey == "vol" || paramKey == "volume")
                {
                    node->outputGain.store(v * 1.5f);
                    if (node->processor != nullptr) node->processor->setOutputGain(v * 1.5f);
                }
                else if (paramKey == "mix" || paramKey == "drywet")
                {
                    node->dryWet.store(v);
                    if (node->processor != nullptr) node->processor->setDryWet(v);
                }
                if (node->processor != nullptr)
                {
                    node->processor->setParameter(paramKey, v);
                    if (paramKey == "bpm" || paramKey == "tempo" || paramKey == "rate")
                        propagateBpmSyncLocked(node->id, node->processor->getBpm());
                    else if (paramKey == "steps" || paramKey == "step" || paramKey == "length")
                    {
                        const int newSteps = node->processor->getSteps();
                        for (const auto& r : activeRoutes)
                        {
                            if (r.sourceNodeId == node->id && (r.sourcePinId == "sync:steps" || r.sourcePinId.startsWith("sync:step")) &&
                                (r.targetPinId == "sync:steps" || r.targetPinId.startsWith("sync:step")))
                            {
                                for (auto& target : graphNodes)
                                    if (target->id == r.targetNodeId && target->processor != nullptr)
                                        target->processor->setSteps(newSteps);
                            }
                        }
                    }
                    else if (paramKey == "root" || paramKey == "type" || paramKey == "chord")
                    {
                        propagateChordSyncLocked(node->id, node->processor->getChordRoot(), node->processor->getChordType());
                    }
                }

                const juce::String fullTag = (node->id + " " + node->label + " " + node->category).toLowerCase();
                if (fullTag.contains("drum") || fullTag.contains("percuss") || fullTag.contains("kit"))
                {
                    drumKit.setParameter(paramKey, v);
                    if (paramKey == "vol" || paramKey == "volume") drumKit.setOutputGain(v * 1.5f);
                }
                else if (fullTag.contains("synth") || fullTag.contains("va") || fullTag.contains("lead"))
                    synthVoice.setParameter(paramKey, v);
                return;
            }
        }

        const juce::String targetLower = nodeId.toLowerCase();
        if (targetLower.contains("drum") || targetLower.contains("percuss") || targetLower == "hw-drum")
        {
            drumKit.setParameter(paramKey, v);
            if (paramKey == "vol" || paramKey == "volume") drumKit.setOutputGain(v * 1.5f);
        }
        else if (targetLower.contains("synth")) synthVoice.setParameter(paramKey, v);

        setModulation(paramKey, v);
    }

    void setModulation(const juce::String& paramKey, float valueNorm)
    {
        const float v = juce::jlimit(0.0f, 1.0f, valueNorm);
        if (paramKey == "cutoff") filterCutoffHz.store(40.0f * std::pow(400.0f, v));
        else if (paramKey == "res" || paramKey == "resonance") filterReso.store(juce::jlimit(0.2f, 12.0f, 0.2f + v * 8.0f));
        else if (paramKey == "delay_time" || paramKey == "time") delayTimeMs.store(juce::jlimit(20.0f, 1200.0f, 20.0f + v * 900.0f));
        else if (paramKey == "delay_feedback" || paramKey == "fb") delayFeedback.store(juce::jlimit(0.0f, 90.0f, v * 85.0f));
        else if (paramKey == "reverb_room" || paramKey == "room") reverbRoomSize.store(juce::jlimit(0.0f, 100.0f, v * 100.0f));
        else if (paramKey == "reverb_mix" || paramKey == "mix") reverbWetMix.store(juce::jlimit(0.0f, 100.0f, v * 100.0f));
    }

    void setHand3D(float x, float y, float z, bool isPresent)
    {
        const std::lock_guard<std::mutex> lock(graphMutex);
        for (auto& node : graphNodes)
            if (auto* theremin = dynamic_cast<dsp::Theremin3DVoice*>(node->processor.get()))
                theremin->setHand3D(x, y, z, isPresent);
    }

    void setMasterVolume(float gain) { masterGain.store(juce::jlimit(0.0f, 2.0f, gain)); }
    float getMasterPeak() const noexcept { return masterPeak.load(); }
    bool isRunning() const noexcept { return isAudioRunning; }

    void audioDeviceAboutToStart(juce::AudioIODevice* device) override
    {
        if (device != nullptr) { currentSampleRate = device->getCurrentSampleRate(); resetDSP(currentSampleRate); }
    }

    void audioDeviceStopped() override {}

    void audioDeviceIOCallbackWithContext(const float* const* /*inputChannelData*/,
                                          int /*numInputChannels*/,
                                          float* const* outputChannelData,
                                          int numOutputChannels,
                                          int numSamples,
                                          const juce::AudioIODeviceCallbackContext& /*context*/) override
    {
        if (outputChannelData == nullptr || numOutputChannels <= 0 || numSamples <= 0) return;

        float* outL = outputChannelData[0];
        float* outR = (numOutputChannels > 1) ? outputChannelData[1] : nullptr;
        if (outL != nullptr) juce::FloatVectorOperations::clear(outL, numSamples);
        if (outR != nullptr) juce::FloatVectorOperations::clear(outR, numSamples);

        const int safeSamples = std::min(numSamples, 2048);
        std::vector<TriggerEvent> triggersToProcess;
        {
            const std::lock_guard<std::mutex> lock(triggerMutex);
            triggersToProcess.swap(pendingTriggers);
        }

        const std::lock_guard<std::mutex> lock(graphMutex);
        for (const auto& ev : triggersToProcess)
        {
            bool triggered = false;
            for (auto& node : graphNodes)
            {
                if (node->id == ev.targetNodeId && node->processor != nullptr)
                {
                    if (ev.midiNote >= 0)
                    {
                        if (ev.isNoteOff) node->processor->releaseMidiNote(ev.midiNote);
                        else              node->processor->triggerMidiNote(ev.midiNote, ev.velocity);
                    }
                    else
                    {
                        node->processor->trigger(ev.subVoice, ev.velocity);
                    }
                    triggered = true; break;
                }
            }
            if (!triggered)
            {
                // Disaccoppiamento Rigoroso: Nessun fallback automatico verso strumenti a caso o synth interno
            }
        }

        // 2. Rendering degli Strumenti
        for (auto& node : graphNodes)
        {
            if (node->isInstrument && node->processor != nullptr)
            {
                juce::FloatVectorOperations::clear(node->bufferL.data(), safeSamples);
                juce::FloatVectorOperations::clear(node->bufferR.data(), safeSamples);
                node->processor->processNode(node->bufferL.data(), node->bufferR.data(), safeSamples, false);
                node->realtimePeak.store(node->processor->getPeakLevel());
            }
        }

        // 2b. Pass 1: Clock Master & Song Director prima dei sequencer per sincronismo sample-accurate sullo stesso blocco
        for (auto& node : graphNodes)
        {
            if (!node->isUtility || node->processor == nullptr)
                continue;

            if (auto* clkM = dynamic_cast<dsp::ClockedMasterNode*>(node->processor.get()))
            {
                juce::FloatVectorOperations::clear(node->bufferL.data(), safeSamples);
                juce::FloatVectorOperations::clear(node->bufferR.data(), safeSamples);
                node->processor->processNode(node->bufferL.data(), node->bufferR.data(), safeSamples, true);

                if (clkM->pullBpmSyncDirty())
                    propagateBpmSyncLocked(node->id, clkM->getBpm());
                if (clkM->pullResetPulse())
                    dispatchTriggerPin(node->id, "trigger:reset", 99, 0.95f);
                for (int ch = 0; ch < 3; ++ch)
                {
                    if (clkM->pullPulseDiv(ch))
                    {
                        dispatchTriggerPin(node->id, "trigger:div" + juce::String(ch + 1), 0, 0.90f);
                        if (ch == 0)
                            dispatchTriggerPin(node->id, "trigger:out", 0, 0.90f);
                    }
                }
            }
            else if (auto* phr = dynamic_cast<dsp::PhraseDirectorNode*>(node->processor.get()))
            {
                juce::FloatVectorOperations::clear(node->bufferL.data(), safeSamples);
                juce::FloatVectorOperations::clear(node->bufferR.data(), safeSamples);
                node->processor->processNode(node->bufferL.data(), node->bufferR.data(), safeSamples, true);

                int pRoot = 0, pType = 0;
                if (phr->pullChordSync(pRoot, pType))
                    propagateChordSyncLocked(node->id, pRoot, pType);
                if (phr->pullBarTrigger())
                    dispatchTriggerPin(node->id, "trigger:bar", 0, 0.90f);
                if (phr->pullSectionTrigger())
                    dispatchTriggerPin(node->id, "trigger:section", 0, 0.95f);
            }
        }

        // 2c-pre. Rendering dei rimanenti Nodi di Utilità, Armonia & Modulatori CV
        for (auto& node : graphNodes)
        {
            if (node->isUtility && node->processor != nullptr)
            {
                if (dynamic_cast<dsp::ClockedMasterNode*>(node->processor.get()) != nullptr ||
                    dynamic_cast<dsp::PhraseDirectorNode*>(node->processor.get()) != nullptr)
                    continue;

                juce::FloatVectorOperations::clear(node->bufferL.data(), safeSamples);
                juce::FloatVectorOperations::clear(node->bufferR.data(), safeSamples);

                // Somma eventuali ingressi audio (es. Envelope Follower o Looper)
                for (const auto& r : activeRoutes)
                {
                    if (r.targetNodeId == node->id && isAudioCableRoute(r))
                    {
                        for (auto& src : graphNodes)
                        {
                            if (src->id == r.sourceNodeId)
                            {
                                juce::FloatVectorOperations::add(node->bufferL.data(), getRouteBufferL(*src, r.sourcePinId), safeSamples);
                                juce::FloatVectorOperations::add(node->bufferR.data(), getRouteBufferR(*src, r.sourcePinId), safeSamples);
                            }
                        }
                    }
                }

                node->processor->processNode(node->bufferL.data(), node->bufferR.data(), safeSamples, true);
                node->realtimePeak.store(node->processor->getPeakLevel());

                // Controllo Trigger & MIDI Output reali per Sequencer, Buddy Companion, Armonia, LFO & Chord
                if (auto* harm = dynamic_cast<dsp::HarmonicDirectorNode*>(node->processor.get()))
                {
                    int hRoot = 0, hType = 0;
                    if (harm->pullChordSync(hRoot, hType))
                        propagateChordSyncLocked(node->id, hRoot, hType);

                    int outNotes[4] {};
                    int outCount = 0;
                    if (harm->pullMidiEmit(outNotes, outCount))
                        sendMidiNotesToTargets(*node, outNotes, outCount, 0.88f);
                    else if (harm->pullMidiRelease() && node->lastSentMidiCount > 0)
                        releasePreviousMidiNotes(*node);

                    if (harm->pullTriggerOut())
                        dispatchTriggerPin(node->id, "trigger:out", 0, 0.88f, harm->getModulationValue("mod:out"));
                }
                else if (auto* lfo = dynamic_cast<dsp::MultiWaveLFONode*>(node->processor.get()))
                {
                    if (lfo->pullCycleTrigger())
                        dispatchTriggerPin(node->id, "trigger:out", 0, 0.90f);
                }
                else if (auto* seq = dynamic_cast<dsp::StepSequencerNode*>(node->processor.get()))
                {
                    if (seq->pullStepTrigger())
                    {
                        const int midiNote = seq->getCurrentMidiNote();
                        const float pitchCv = seq->getModulationValue("mod:out");
                        sendMidiNotesToTargets(*node, &midiNote, 1, 0.90f);
                        dispatchTriggerPin(node->id, "trigger:out", 0, 0.90f, pitchCv);
                    }
                    else if (!seq->isGateActive() && node->lastSentMidiCount > 0)
                    {
                        releasePreviousMidiNotes(*node);
                    }
                }
                else if (auto* arp = dynamic_cast<dsp::ArpeggiatorNode*>(node->processor.get()))
                {
                    if (arp->pullArpTrigger())
                    {
                        const int midiNote = arp->getCurrentMidiNote();
                        const float pitchCv = arp->getModulationValue("mod:out");
                        sendMidiNotesToTargets(*node, &midiNote, 1, 0.88f);
                        dispatchTriggerPin(node->id, "trigger:out", 0, 0.88f, pitchCv);
                    }
                }
                else if (auto* chd = dynamic_cast<dsp::ChordGeneratorNode*>(node->processor.get()))
                {
                    if (chd->pullChordTrigger())
                    {
                        int chordNotes[4] {};
                        chd->getChordMidiNotes(chordNotes);
                        const float pitchCv = chd->getModulationValue("mod:out");
                        sendMidiNotesToTargets(*node, chordNotes, 4, 0.85f);
                        dispatchTriggerPin(node->id, "trigger:out", 0, 0.85f, pitchCv);
                    }
                }
                else if (auto* scl = dynamic_cast<dsp::ScaleLock*>(node->processor.get()))
                {
                    int qNote = -1;
                    float qVel = 0.85f;
                    if (scl->pullQuantizedMidiNote(qNote, qVel))
                        sendMidiNotesToTargets(*node, &qNote, 1, qVel);
                }
                else if (auto* clk = dynamic_cast<dsp::MasterClockNode*>(node->processor.get()))
                {
                    if (clk->pullPulse1x())
                    {
                        dispatchTriggerPin(node->id, "clock:1x", 0, 0.90f);
                        dispatchTriggerPin(node->id, "trigger:1x", 0, 0.90f);
                    }
                    if (clk->pullPulse2x())
                    {
                        dispatchTriggerPin(node->id, "clock:2x", 0, 0.90f);
                        dispatchTriggerPin(node->id, "trigger:2x", 0, 0.90f);
                    }
                    if (clk->pullPulse4x())
                    {
                        dispatchTriggerPin(node->id, "clock:4x", 0, 0.90f);
                        dispatchTriggerPin(node->id, "trigger:4x", 0, 0.90f);
                    }
                }
                else if (auto* bpmNode = dynamic_cast<dsp::BuddyBpmNode*>(node->processor.get()))
                {
                    if (bpmNode->pullBpmSyncDirty())
                        propagateBpmSyncLocked(node->id, bpmNode->getBpm());
                    if (bpmNode->pullBeatTrigger())
                        dispatchTriggerPin(node->id, "trigger:clock", 0, 0.90f);
                }
                else if (auto* cs = dynamic_cast<dsp::CircleSequencerNode*>(node->processor.get()))
                {
                    for (int r = 0; r < 4; ++r)
                    {
                        if (cs->pullRingTrigger(r))
                        {
                            const juce::String rPin = "trigger:ring" + juce::String(r + 1);
                            dispatchTriggerPin(node->id, rPin, 0, 0.90f);
                        }
                    }
                }
                else if (auto* ds = dynamic_cast<dsp::DrumGridSequencerNode*>(node->processor.get()))
                {
                    static const char* trkPins[] = { "trigger:kick", "trigger:snare", "trigger:clap", "trigger:hat" };
                    static const int trkVoices[] = { 0, 1, 4, 2 };
                    for (int t = 0; t < 4; ++t)
                    {
                        if (ds->pullTrackTrigger(t))
                            dispatchTriggerPin(node->id, trkPins[t], trkVoices[t], 0.92f);
                    }
                }
                else if (auto* pr = dynamic_cast<dsp::PianoRollNode*>(node->processor.get()))
                {
                    if (pr->pullTrigger())
                    {
                        const int midiNote = pr->getCurrentMidiNote();
                        const float pitchCv = pr->getCurrentPitchCv();
                        sendMidiNotesToTargets(*node, &midiNote, 1, 0.90f);
                        dispatchTriggerPin(node->id, "trigger:out", 0, 0.90f, pitchCv);
                    }
                    else if (!pr->isGateActive() && node->lastSentMidiCount > 0)
                    {
                        releasePreviousMidiNotes(*node);
                    }
                }
                else if (auto* grids = dynamic_cast<dsp::GridsDrummerNode*>(node->processor.get()))
                {
                    if (grids->pullKickTrigger())  dispatchTriggerPin(node->id, "trigger:bd", 0, 0.95f);
                    if (grids->pullSnareTrigger()) dispatchTriggerPin(node->id, "trigger:sd", 1, 0.92f);
                    if (grids->pullHatTrigger())   dispatchTriggerPin(node->id, "trigger:hh", 2, 0.85f);
                }
                else if (auto* marbles = dynamic_cast<dsp::MarblesMelodyNode*>(node->processor.get()))
                {
                    if (marbles->pullNoteTrigger())
                    {
                        const int midiNote = marbles->getCurrentMidiNote();
                        const float pitchCv = marbles->getPitchCV();
                        sendMidiNotesToTargets(*node, &midiNote, 1, 0.90f);
                        dispatchTriggerPin(node->id, "trigger:out", 0, 0.90f, pitchCv);
                    }
                    else if (!marbles->isGateActive() && node->lastSentMidiCount > 0)
                    {
                        releasePreviousMidiNotes(*node);
                    }
                }
                else if (auto* stochas = dynamic_cast<dsp::StochasSequencerNode*>(node->processor.get()))
                {
                    if (stochas->pullNoteTrigger())
                    {
                        const int midiNote = stochas->getCurrentMidiNote();
                        const float pitchCv = stochas->getPitchCV();
                        sendMidiNotesToTargets(*node, &midiNote, 1, 0.90f);
                        dispatchTriggerPin(node->id, "trigger:out", 0, 0.90f, pitchCv);
                    }
                    else if (!stochas->isGateActive() && node->lastSentMidiCount > 0)
                    {
                        releasePreviousMidiNotes(*node);
                    }
                }
                else if (auto* parsi = dynamic_cast<dsp::ParsimoniousChordNode*>(node->processor.get()))
                {
                    if (parsi->pullChordTrigger())
                    {
                        int chordNotes[4] {};
                        parsi->getChordMidiNotes(chordNotes);
                        sendMidiNotesToTargets(*node, chordNotes, 4, 0.85f);
                        dispatchTriggerPin(node->id, "trigger:out", 0, 0.85f);
                    }
                }
                else if (auto* lua = dynamic_cast<dsp::LuaScriptNode*>(node->processor.get()))
                {
                    juce::FloatVectorOperations::clear(node->bufferL.data(), safeSamples);
                    juce::FloatVectorOperations::clear(node->bufferR.data(), safeSamples);
                    node->processor->processNode(node->bufferL.data(), node->bufferR.data(), safeSamples, false);

                    int trigCh = 1;
                    float trigVel = 0.0f;
                    while (lua->pullPendingTrigger(trigCh, trigVel))
                    {
                        const float cv0 = lua->getModulationValue("mod:out");
                        dispatchTriggerPin(node->id, "trigger:out", trigCh - 1, trigVel, cv0);
                        if (trigCh >= 2)
                            dispatchTriggerPin(node->id, "trigger:accent", trigCh - 1, trigVel, cv0);
                    }

                    int mNote = 60;
                    float mVel = 0.0f;
                    bool mIsOn = true;
                    while (lua->pullPendingMidiEvent(mNote, mVel, mIsOn))
                        dispatchSingleMidiEventToTargets(*node, mNote, mVel, mIsOn);
                }
            }
        }

        // 2c. Raggruppamento Audio per Moduli Hardware / Tracce Canzone & Effetti di Singolo Strumento
        std::vector<juce::String> perInstFxIds;
        for (auto& hw : graphNodes)
        {
            if (!hw->isHardware) continue;
            juce::FloatVectorOperations::clear(hw->bufferL.data(), safeSamples);
            juce::FloatVectorOperations::clear(hw->bufferR.data(), safeSamples);
            if (hw->isBypassed.load()) continue; // Mute attivo su Traccia / Modulo Hardware

            if (hw->id == "hw-mic" || hw->id == "mic")
            {
                // Streaming Audio RAW del Microfono nel buffer DSP (Fase 12.2.2)
                int wr = micRingWriteIndex.load(std::memory_order_acquire);
                int rd = micRingReadIndex.load(std::memory_order_relaxed);
                int available = wr - rd;
                if (available > micRingBufferSize) rd = wr - micRingBufferSize;
                const int count = std::min(safeSamples, std::max(0, wr - rd));
                for (int i = 0; i < count; ++i)
                {
                    const float s = micRingBuffer[static_cast<size_t>(rd % micRingBufferSize)];
                    hw->bufferL[static_cast<size_t>(i)] = s;
                    hw->bufferR[static_cast<size_t>(i)] = s;
                    rd++;
                }
                micRingReadIndex.store(rd, std::memory_order_release);
            }

            // Se la Traccia ha un StepSequencer interno attivo, fallo avanzare e triggerare gli strumenti collegati e trigger:out
            if (auto* trkSeq = dynamic_cast<dsp::StepSequencerNode*>(hw->processor.get()))
            {
                trkSeq->processBlock(nullptr, nullptr, safeSamples);
                if (trkSeq->pullStepTrigger())
                {
                    const float pitchCv = trkSeq->getModulationValue("mod:out");
                    dispatchTriggerPin(hw->id, "trigger:out", 0, 0.88f, pitchCv);
                    for (auto& inst : graphNodes)
                    {
                        if (!inst->isInstrument || inst->processor == nullptr) continue;
                        for (const auto& r : activeRoutes)
                        {
                            if ((r.sourceNodeId == hw->id && r.targetNodeId == inst->id && r.targetPinId == "inst:in") ||
                                (r.sourceNodeId == inst->id && r.targetNodeId == hw->id && r.sourcePinId == "inst:out"))
                            {
                                inst->processor->setParameter("pitch", pitchCv);
                                inst->processor->trigger(0, 0.88f);
                                break;
                            }
                        }
                    }
                }
            }

            for (auto& inst : graphNodes)
            {
                if (!inst->isInstrument) continue;
                bool isDirect = false;
                for (const auto& r : activeRoutes)
                {
                    if ((r.sourceNodeId == hw->id && r.targetNodeId == inst->id && (r.targetPinId == "inst:in" || r.sourcePinId == "inst:out" || r.sourcePinId == "inst:dx" || r.sourcePinId == "inst:sx")) ||
                        (r.sourceNodeId == inst->id && r.targetNodeId == hw->id && r.sourcePinId == "inst:out"))
                    {
                        isDirect = true;
                        break;
                    }
                }

                if (isDirect)
                {
                    juce::FloatVectorOperations::add(hw->bufferL.data(), inst->bufferL.data(), safeSamples);
                    juce::FloatVectorOperations::add(hw->bufferR.data(), inst->bufferR.data(), safeSamples);
                    continue;
                }

                // Cerca se c'è un effetto intermedio tra hw e inst (hw <-> fx <-> inst su segnali audio)
                for (auto& fx : graphNodes)
                {
                    if (!fx->isEffect || fx->processor == nullptr) continue;
                    bool toHw = false, toInst = false;
                    for (const auto& r : activeRoutes)
                    {
                        if (!isAudioCableRoute(r)) continue;
                        if ((r.sourceNodeId == hw->id && r.targetNodeId == fx->id) ||
                            (r.sourceNodeId == fx->id && r.targetNodeId == hw->id)) toHw = true;
                        if ((r.sourceNodeId == fx->id && r.targetNodeId == inst->id) ||
                            (r.sourceNodeId == inst->id && r.targetNodeId == fx->id)) toInst = true;
                    }
                    if (toHw && toInst)
                    {
                        perInstFxIds.push_back(fx->id);
                        juce::FloatVectorOperations::clear(fx->bufferL.data(), safeSamples);
                        juce::FloatVectorOperations::clear(fx->bufferR.data(), safeSamples);
                        juce::FloatVectorOperations::add(fx->bufferL.data(), inst->bufferL.data(), safeSamples);
                        juce::FloatVectorOperations::add(fx->bufferR.data(), inst->bufferR.data(), safeSamples);
                        fx->processor->processNode(fx->bufferL.data(), fx->bufferR.data(), safeSamples, true);
                        fx->realtimePeak.store(fx->processor->getPeakLevel());
                        juce::FloatVectorOperations::add(hw->bufferL.data(), fx->bufferL.data(), safeSamples);
                        juce::FloatVectorOperations::add(hw->bufferR.data(), fx->bufferR.data(), safeSamples);
                        break;
                    }
                }
            }

            // Se è un Sub-Master Canzone (node-submaster), somma tutte le rotte audio in ingresso e applica Volume/Pan
            if (hw->id.startsWithIgnoreCase("node-submaster"))
            {
                for (const auto& r : activeRoutes)
                {
                    if (r.targetNodeId == hw->id && isAudioCableRoute(r))
                    {
                        for (auto& src : graphNodes)
                        {
                            if (src->id == r.sourceNodeId && !src->isInstrument)
                            {
                                juce::FloatVectorOperations::add(hw->bufferL.data(), getRouteBufferL(*src, r.sourcePinId), safeSamples);
                                juce::FloatVectorOperations::add(hw->bufferR.data(), getRouteBufferR(*src, r.sourcePinId), safeSamples);
                            }
                        }
                    }
                }
                if (hw->processor != nullptr)
                {
                    hw->processor->processNode(hw->bufferL.data(), hw->bufferR.data(), safeSamples, true);
                    hw->realtimePeak.store(hw->processor->getPeakLevel());
                }
            }
            // Se è hw-drum e non ha alcuno strumento inst:in collegato (o usa le uscite Piezo RAW P1..P5), processa il DrumKit interno con split per piezo
            else if (hw->id == "hw-drum" && hw->processor != nullptr)
            {
                bool hasInstInAttached = false;
                bool hasPiezoRawRoute = false;
                for (const auto& r : activeRoutes)
                {
                    if (r.sourceNodeId == "hw-drum" && r.sourcePinId.startsWith("audio:piezo_raw_"))
                        hasPiezoRawRoute = true;
                    if (r.sourceNodeId == "hw-drum" && r.targetPinId == "inst:in")
                        hasInstInAttached = true;
                    else if (r.targetNodeId == "hw-drum" && r.sourcePinId == "inst:out")
                        hasInstInAttached = true;
                }
                for (int k = 0; k < 5; ++k)
                {
                    if (!hw->subBuffersL[static_cast<size_t>(k)].empty())
                        juce::FloatVectorOperations::clear(hw->subBuffersL[static_cast<size_t>(k)].data(), safeSamples);
                    if (!hw->subBuffersR[static_cast<size_t>(k)].empty())
                        juce::FloatVectorOperations::clear(hw->subBuffersR[static_cast<size_t>(k)].data(), safeSamples);
                }
                if (!hasInstInAttached || hasPiezoRawRoute)
                {
                    if (auto* drum = dynamic_cast<dsp::AnalogDrumKit*>(hw->processor.get()))
                    {
                        float* piezoOuts[5] = {
                            hw->subBuffersL[0].empty() ? nullptr : hw->subBuffersL[0].data(),
                            hw->subBuffersL[1].empty() ? nullptr : hw->subBuffersL[1].data(),
                            hw->subBuffersL[2].empty() ? nullptr : hw->subBuffersL[2].data(),
                            hw->subBuffersL[3].empty() ? nullptr : hw->subBuffersL[3].data(),
                            hw->subBuffersL[4].empty() ? nullptr : hw->subBuffersL[4].data()
                        };
                        const float peakOut = drum->renderNextBlockWithSplit(
                            hasInstInAttached ? nullptr : hw->bufferL.data(),
                            hasInstInAttached ? nullptr : hw->bufferR.data(),
                            piezoOuts,
                            safeSamples,
                            hw->outputGain.load());
                        for (int k = 0; k < 5; ++k)
                        {
                            if (!hw->subBuffersL[static_cast<size_t>(k)].empty() && !hw->subBuffersR[static_cast<size_t>(k)].empty())
                                juce::FloatVectorOperations::copy(hw->subBuffersR[static_cast<size_t>(k)].data(),
                                                                  hw->subBuffersL[static_cast<size_t>(k)].data(),
                                                                  safeSamples);
                        }
                        if (!hasInstInAttached)
                            hw->realtimePeak.store(std::max(peakOut, hw->realtimePeak.load() * 0.88f));
                    }
                    else if (!hasInstInAttached)
                    {
                        hw->processor->processNode(hw->bufferL.data(), hw->bufferR.data(), safeSamples, false);
                        hw->realtimePeak.store(hw->processor->getPeakLevel());
                    }
                }
            }
            else if (hw->id.startsWithIgnoreCase("hw-midi-keyboard") && hw->processor != nullptr)
            {
                bool hasAudioOut = false;
                for (const auto& r : activeRoutes)
                {
                    if (r.sourceNodeId == hw->id && r.sourcePinId == "audio:out")
                    {
                        hasAudioOut = true;
                        break;
                    }
                }
                if (hasAudioOut)
                {
                    hw->processor->processNode(hw->bufferL.data(), hw->bufferR.data(), safeSamples, false);
                    hw->realtimePeak.store(hw->processor->getPeakLevel());
                }
            }
        }

        // 2d. Routing Audio Selettivo per Blocco su Phrase-Seq Song Director (solo il blocco attivo passa)
        for (auto& node : graphNodes)
        {
            if (auto* phr = dynamic_cast<dsp::PhraseDirectorNode*>(node->processor.get()))
            {
                juce::FloatVectorOperations::clear(node->bufferL.data(), safeSamples);
                juce::FloatVectorOperations::clear(node->bufferR.data(), safeSamples);
                const juce::String activePin = "audio:blk" + juce::String(phr->getCurrentBlock());
                for (const auto& r : activeRoutes)
                {
                    if (r.targetNodeId == node->id && r.targetPinId == activePin && isAudioCableRoute(r))
                    {
                        for (auto& src : graphNodes)
                        {
                            if (src->id == r.sourceNodeId)
                            {
                                juce::FloatVectorOperations::add(node->bufferL.data(), getRouteBufferL(*src, r.sourcePinId), safeSamples);
                                juce::FloatVectorOperations::add(node->bufferR.data(), getRouteBufferR(*src, r.sourcePinId), safeSamples);
                            }
                        }
                    }
                }
                const float pkL = juce::FloatVectorOperations::findMaximum(node->bufferL.data(), safeSamples);
                const float pkR = juce::FloatVectorOperations::findMaximum(node->bufferR.data(), safeSamples);
                node->realtimePeak.store(std::max(std::abs(pkL), std::abs(pkR)));
            }
        }

        // 3. Elaborazione della Catena di Effetti a valle (topologica single-pass)
        constexpr size_t kMaxFxTrack = 512;
        bool fxProcessed[kMaxFxTrack] = {};
        for (size_t i = 0; i < graphNodes.size() && i < kMaxFxTrack; ++i)
        {
            const auto& nId = graphNodes[i]->id;
            if (std::find(perInstFxIds.begin(), perInstFxIds.end(), nId) != perInstFxIds.end())
                fxProcessed[i] = true;
        }

        auto isMixerNode = [](const GraphNode* n) -> bool {
            return n != nullptr && dynamic_cast<dsp::SongPartMixerProcessor*>(n->processor.get()) != nullptr;
        };

        auto runEffectTopoPhase = [&](bool allowRockPi, bool allowMixer, bool forceCycles) {
            const size_t nCount = graphNodes.size();
            for (size_t iter = 0; iter < nCount; ++iter)
            {
                bool anyProcessed = false;
                for (size_t i = 0; i < nCount; ++i)
                {
                    auto& node = graphNodes[i];
                    if (!node->isEffect || node->processor == nullptr)
                        continue;
                    if (i < kMaxFxTrack && fxProcessed[i])
                        continue;

                    bool ready = true;
                    for (const auto& r : activeRoutes)
                    {
                        if (r.targetNodeId == node->id && isAudioCableRoute(r))
                        {
                            for (size_t sIdx = 0; sIdx < nCount; ++sIdx)
                            {
                                const auto* src = graphNodes[sIdx].get();
                                if (src->id == r.sourceNodeId)
                                {
                                    if (!allowRockPi && src->id == "rockpi") { ready = false; break; }
                                    if (!allowMixer && isMixerNode(src)) { ready = false; break; }
                                    if (!forceCycles && src->isEffect && (sIdx >= kMaxFxTrack || !fxProcessed[sIdx]))
                                    {
                                        ready = false;
                                        break;
                                    }
                                }
                            }
                        }
                        if (!ready) break;
                    }

                    if (!ready)
                        continue;

                    juce::FloatVectorOperations::clear(node->bufferL.data(), safeSamples);
                    juce::FloatVectorOperations::clear(node->bufferR.data(), safeSamples);

                    for (const auto& r : activeRoutes)
                    {
                        if (r.targetNodeId == node->id && isAudioCableRoute(r))
                        {
                            for (auto& src : graphNodes)
                            {
                                if (src->id == r.sourceNodeId)
                                {
                                    juce::FloatVectorOperations::add(node->bufferL.data(), getRouteBufferL(*src, r.sourcePinId), safeSamples);
                                    juce::FloatVectorOperations::add(node->bufferR.data(), getRouteBufferR(*src, r.sourcePinId), safeSamples);
                                }
                            }
                        }
                    }

                    node->processor->processNode(node->bufferL.data(), node->bufferR.data(), safeSamples, true);
                    node->realtimePeak.store(node->processor->getPeakLevel());
                    if (i < kMaxFxTrack) fxProcessed[i] = true;
                    anyProcessed = true;
                }
                if (!anyProcessed)
                    break;
            }
        };

        // Fase A: Effetti prima di MiMO (es. HW -> Filter -> MiMO, Inst -> Filter, Buddy -> Filter)
        runEffectTopoPhase(false, false, false);

        // 3a. Somma degli ingressi audio verso MiMO Core ('rockpi') così che eventuali filtri su rockpi:out ricevano il mix
        for (auto& node : graphNodes)
        {
            if (node->id == "rockpi")
            {
                juce::FloatVectorOperations::clear(node->bufferL.data(), safeSamples);
                juce::FloatVectorOperations::clear(node->bufferR.data(), safeSamples);
                for (const auto& r : activeRoutes)
                {
                    if (isAudioCableRoute(r) && r.targetNodeId == "rockpi")
                    {
                        for (auto& src : graphNodes)
                        {
                            if (src->id == r.sourceNodeId)
                            {
                                juce::FloatVectorOperations::add(node->bufferL.data(), getRouteBufferL(*src, r.sourcePinId), safeSamples);
                                juce::FloatVectorOperations::add(node->bufferR.data(), getRouteBufferR(*src, r.sourcePinId), safeSamples);
                            }
                        }
                    }
                }
            }
        }

        // Fase B: Effetti dopo MiMO ma prima del Mixer (es. MiMO -> Filter -> Mixer, o catene Filter1 -> Filter2)
        runEffectTopoPhase(true, false, false);

        // 3b. Elaborazione dei Mixer Multi-Traccia (SongPartMixerProcessor - P.8)
        for (auto& node : graphNodes)
        {
            if (auto* mixer = dynamic_cast<dsp::SongPartMixerProcessor*>(node->processor.get()))
            {
                mixer->clearChannelInputs(safeSamples);
                const int numAutoMimo = static_cast<int>(node->mixerAutoMimoSourceIds.size());
                for (const auto& r : activeRoutes)
                {
                    if (r.targetNodeId == node->id && isAudioCableRoute(r))
                    {
                        if (r.targetPinId == "audio:mimo" || (r.sourceNodeId == "rockpi" && !r.targetPinId.startsWith("audio:ch")))
                        {
                            if (r.sourceNodeId == "rockpi")
                            {
                                // Instrada ogni modulo collegato a MiMO nella rispettiva sezione automatica del Mixer
                                for (int mIdx = 0; mIdx < numAutoMimo; ++mIdx)
                                {
                                    const auto& mimoSrcId = node->mixerAutoMimoSourceIds[static_cast<size_t>(mIdx)];
                                    for (auto& src : graphNodes)
                                    {
                                        if (src->id == mimoSrcId)
                                            mixer->addChannelInput(mIdx, src->bufferL.data(), src->bufferR.data(), safeSamples);
                                    }
                                }
                            }
                            else
                            {
                                // Filtro interposto tra MiMO e Mixer (es. rockpi -> Filter -> Mixer)
                                for (auto& src : graphNodes)
                                {
                                    if (src->id == r.sourceNodeId)
                                        mixer->addChannelInput(0, getRouteBufferL(*src, r.sourcePinId), getRouteBufferR(*src, r.sourcePinId), safeSamples);
                                }
                            }
                        }
                        else if (r.targetPinId.startsWith("audio:ch"))
                        {
                            const int openIdx = juce::jmax(0, r.targetPinId.substring(8).getIntValue() - 1);
                            const int chIdx = numAutoMimo + openIdx;
                            for (auto& src : graphNodes)
                            {
                                if (src->id == r.sourceNodeId)
                                    mixer->addChannelInput(chIdx, getRouteBufferL(*src, r.sourcePinId), getRouteBufferR(*src, r.sourcePinId), safeSamples);
                            }
                        }
                    }
                }
                mixer->processBlock(node->bufferL.data(), node->bufferR.data(), safeSamples);
                node->realtimePeak.store(mixer->getPeakLevel());
            }
        }

        // Fase C: Effetti post-Mixer (es. Mixer -> Filter -> Out) ed eventuali cicli residui
        runEffectTopoPhase(true, true, false);
        runEffectTopoPhase(true, true, true);

        // 4. Somma al Master Bus (P.1)
        // REGOLA RIGOROSA: Se è presente un nodo 'master'/'master-out' (preset legacy), somma solo i cavi diretti ad esso.
        // Altrimenti il Song Part Mixer (o l'ultimo effetto collegato a valle del Mixer) funge da bus di uscita finale!
        bool hasMasterNode = false;
        for (const auto& node : graphNodes)
        {
            if (node->id == "master" || node->id == "master-out")
            {
                hasMasterNode = true;
                break;
            }
        }

        if (hasMasterNode)
        {
            for (const auto& r : activeRoutes)
            {
                if (isAudioCableRoute(r) && (r.targetNodeId == "master" || r.targetNodeId == "master-out"))
                {
                    for (auto& src : graphNodes)
                    {
                        if (src->id == r.sourceNodeId)
                        {
                            if (outL != nullptr) juce::FloatVectorOperations::add(outL, getRouteBufferL(*src, r.sourcePinId), safeSamples);
                            if (outR != nullptr) juce::FloatVectorOperations::add(outR, getRouteBufferR(*src, r.sourcePinId), safeSamples);
                        }
                    }
                }
            }
        }
        else
        {
            auto hasOutgoingAudio = [&](const juce::String& srcId) -> bool {
                for (const auto& r : activeRoutes)
                {
                    if (isAudioCableRoute(r) && r.sourceNodeId == srcId)
                        return true;
                }
                return false;
            };

            auto isReachableFromMixer = [&](const juce::String& targetId) -> bool {
                for (const auto& r : activeRoutes)
                {
                    if (isAudioCableRoute(r) && r.targetNodeId == targetId)
                    {
                        for (const auto& m : graphNodes)
                        {
                            if (m->id == r.sourceNodeId && isMixerNode(m.get()))
                                return true;
                        }
                    }
                }
                return false;
            };

            for (auto& node : graphNodes)
            {
                if (isMixerNode(node.get()))
                {
                    if (!hasOutgoingAudio(node->id))
                    {
                        if (outL != nullptr) juce::FloatVectorOperations::add(outL, node->bufferL.data(), safeSamples);
                        if (outR != nullptr) juce::FloatVectorOperations::add(outR, node->bufferR.data(), safeSamples);
                    }
                }
                else if (node->isEffect && !hasOutgoingAudio(node->id))
                {
                    // Se un effetto è a valle di un Mixer e non ha uscite verso altri nodi, è il terminale verso i diffusori
                    bool postMixer = isReachableFromMixer(node->id);
                    if (!postMixer)
                    {
                        // Controlla catene Mixer -> fx1 -> fx2
                        for (const auto& r : activeRoutes)
                        {
                            if (isAudioCableRoute(r) && r.targetNodeId == node->id && isReachableFromMixer(r.sourceNodeId))
                            {
                                postMixer = true;
                                break;
                            }
                        }
                    }
                    if (postMixer)
                    {
                        if (outL != nullptr) juce::FloatVectorOperations::add(outL, node->bufferL.data(), safeSamples);
                        if (outR != nullptr) juce::FloatVectorOperations::add(outR, node->bufferR.data(), safeSamples);
                    }
                }
            }
        }

        // Fase 12.1.3: Disaccoppiamento Rigoroso (Zero suoni automatici forzati senza strumento collegato)

        // 5. Guadagno Master & Soft Limiter Anti-Clipping Tanh (Udo Zölzer)
        const float mg = masterGain.load();
        float peak = 0.0f;

        for (int i = 0; i < safeSamples; ++i)
        {
            if (outL != nullptr)
            {
                outL[i] = dsp::softClipTanh(outL[i] * mg);
                peak = std::max(peak, std::abs(outL[i]));
            }
            if (outR != nullptr)
            {
                outR[i] = dsp::softClipTanh(outR[i] * mg);
                peak = std::max(peak, std::abs(outR[i]));
            }
        }

        masterPeak.store(peak);
    }

    // ========================================================================
    // Funzioni Ausiliarie Retrocompatibili (Modulo Occhio e Suoni Default)
    // ========================================================================
    void setEyeFingerSound(int globalIndex, int soundId)
    {
        switch (globalIndex) {
            case 0: eyeFingerSound0.store(soundId); break; case 1: eyeFingerSound1.store(soundId); break;
            case 2: eyeFingerSound2.store(soundId); break; case 3: eyeFingerSound3.store(soundId); break;
            case 4: eyeFingerSound4.store(soundId); break; case 5: eyeFingerSound5.store(soundId); break;
            case 6: eyeFingerSound6.store(soundId); break; case 7: eyeFingerSound7.store(soundId); break;
            default: break;
        }
    }

    int getEyeFingerSound(int globalIndex) const
    {
        switch (globalIndex) {
            case 0: return eyeFingerSound0.load(); case 1: return eyeFingerSound1.load();
            case 2: return eyeFingerSound2.load(); case 3: return eyeFingerSound3.load();
            case 4: return eyeFingerSound4.load(); case 5: return eyeFingerSound5.load();
            case 6: return eyeFingerSound6.load(); case 7: return eyeFingerSound7.load();
            default: return 0;
        }
    }

    void triggerSoundById(int soundId, float velocity)
    {
        const float v = juce::jlimit(0.15f, 1.0f, velocity);
        switch (soundId) {
            case 0: case 1: case 2: case 3: drumKit.trigger(soundId, v); break;
            case 4: synthVoice.triggerNote(130.81f, v, false); break; case 5: synthVoice.triggerNote(146.83f, v, false); break;
            case 6: synthVoice.triggerNote(164.81f, v, false); break; case 7: synthVoice.triggerNote(196.00f, v, false); break;
            case 8: synthVoice.triggerNote(220.00f, v, false); break; case 9: case 10: synthVoice.triggerNote(261.63f, v, false); break;
            case 11: synthVoice.triggerNote(329.63f, v, false); break; case 12: subVoice.triggerNote(48.0f, v, true); break;
            case 13: drumKit.trigger(1, v); break; case 14: synthVoice.triggerNote(523.25f, v, false); break;
            default: drumKit.trigger(soundId % 4, v); break;
        }
    }

private:
    void propagateBpmSyncLocked(const juce::String& sourceNodeId, float newBpm) noexcept
    {
        for (const auto& r : activeRoutes)
        {
            if (r.sourceNodeId == sourceNodeId && (r.sourcePinId == "sync:bpm" || r.sourcePinId.startsWith("sync:bpm")))
            {
                if (r.targetPinId == "sync:bpm" || r.targetPinId.startsWith("sync:bpm"))
                {
                    for (auto& target : graphNodes)
                        if (target->id == r.targetNodeId && target->processor != nullptr)
                            target->processor->setBpm(newBpm);
                }
            }
        }
    }

    void propagateChordSyncLocked(const juce::String& sourceNodeId, int rootNote, int chordType) noexcept
    {
        for (const auto& r : activeRoutes)
        {
            if (r.sourceNodeId == sourceNodeId && (r.sourcePinId == "sync:chord" || r.sourcePinId.startsWith("sync:chord")))
            {
                if (r.targetPinId == "sync:chord" || r.targetPinId.startsWith("sync:chord"))
                {
                    for (auto& target : graphNodes)
                        if (target->id == r.targetNodeId && target->processor != nullptr)
                            target->processor->setChord(rootNote, chordType);
                }
            }
        }
    }

    static bool isAudioCableRoute(const NodeAudioRoute& r) noexcept
    {
        if (r.isModulation) return false;
        if (r.sourcePinId.startsWith("trigger:") || r.sourcePinId.startsWith("clock:") ||
            r.sourcePinId.startsWith("midi:") || r.sourcePinId.startsWith("note:") ||
            r.sourcePinId.startsWith("sync:") || r.sourcePinId.startsWith("inst:") ||
            r.sourcePinId.startsWith("mod:") || r.sourcePinId.startsWith("cv:") ||
            r.sourcePinId.startsWith("param:"))
            return false;
        if (r.targetPinId.startsWith("trigger:") || r.targetPinId.startsWith("clock:") ||
            r.targetPinId.startsWith("midi:") || r.targetPinId.startsWith("note:") ||
            r.targetPinId.startsWith("sync:") || r.targetPinId.startsWith("inst:") ||
            r.targetPinId.startsWith("mod:") || r.targetPinId.startsWith("cv:") ||
            r.targetPinId.startsWith("param:"))
            return false;
        return true;
    }

    static const float* getRouteBufferL(const GraphNode& src, const juce::String& sourcePinId) noexcept
    {
        if (sourcePinId.length() == 17 && sourcePinId.startsWith("audio:piezo_raw_"))
        {
            const int idx = static_cast<int>(sourcePinId[16] - '1');
            if (idx >= 0 && idx < 5 && !src.subBuffersL[static_cast<size_t>(idx)].empty())
                return src.subBuffersL[static_cast<size_t>(idx)].data();
        }
        return src.bufferL.data();
    }

    static const float* getRouteBufferR(const GraphNode& src, const juce::String& sourcePinId) noexcept
    {
        if (sourcePinId.length() == 17 && sourcePinId.startsWith("audio:piezo_raw_"))
        {
            const int idx = static_cast<int>(sourcePinId[16] - '1');
            if (idx >= 0 && idx < 5 && !src.subBuffersR[static_cast<size_t>(idx)].empty())
                return src.subBuffersR[static_cast<size_t>(idx)].data();
        }
        return src.bufferR.data();
    }

    void releasePreviousMidiNotes(GraphNode& src) noexcept
    {
        if (src.lastSentMidiCount == 0)
            return;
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
                                for (uint8_t k = 0; k < src.lastSentMidiCount && k < 4; ++k)
                                    if (src.lastSentMidiNotes[k] >= 0)
                                        target->processor->releaseMidiNote(src.lastSentMidiNotes[k]);
                    }
                }
            }
            else
            {
                for (auto& target : graphNodes)
                {
                    if (target->id == r.targetNodeId && target->processor != nullptr)
                        for (uint8_t k = 0; k < src.lastSentMidiCount && k < 4; ++k)
                            if (src.lastSentMidiNotes[k] >= 0)
                                target->processor->releaseMidiNote(src.lastSentMidiNotes[k]);
                }
            }
        }
        src.lastSentMidiCount = 0;
    }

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
                                fn(*target->processor);
                    }
                }
            }
            else
            {
                for (auto& target : graphNodes)
                {
                    if (target->id == r.targetNodeId && target->processor != nullptr)
                        fn(*target->processor);
                }
            }
        }
    }

    void sendMidiNotesToTargets(GraphNode& src, const int* notes, int count, float velocity) noexcept
    {
        releasePreviousMidiNotes(src);
        const int safeCount = std::min(count, 4);
        if (safeCount <= 0)
            return;

        forEachMidiOutTarget(src, [&](NodeAudioProcessor& proc)
        {
            for (int k = 0; k < safeCount; ++k)
                proc.triggerMidiNote(notes[k], velocity);
        });

        for (int k = 0; k < safeCount; ++k)
            src.lastSentMidiNotes[k] = notes[k];
        src.lastSentMidiCount = static_cast<uint8_t>(safeCount);
    }

    void dispatchSingleMidiEventToTargets(GraphNode& src, int midiNote, float velocity, bool isNoteOn) noexcept
    {
        forEachMidiOutTarget(src, [&](NodeAudioProcessor& proc)
        {
            if (isNoteOn) proc.triggerMidiNote(midiNote, velocity);
            else          proc.releaseMidiNote(midiNote);
        });
    }

    void dispatchTriggerPin(const juce::String& sourceNodeId, const juce::String& matchPinId,
                            int defaultVoiceIdx, float velocity, float pitchCv = -1.0f) noexcept
    {
        for (const auto& r : activeRoutes)
        {
            if (r.sourceNodeId != sourceNodeId || r.sourcePinId != matchPinId)
                continue;

            int voiceIdx = defaultVoiceIdx;
            if (r.targetPinId == "trigger:kick")       voiceIdx = 0;
            else if (r.targetPinId == "trigger:snare") voiceIdx = 1;
            else if (r.targetPinId == "trigger:hat")   voiceIdx = 2;
            else if (r.targetPinId == "trigger:tom")   voiceIdx = 3;
            else if (r.targetPinId == "trigger:clap")  voiceIdx = 4;

            for (auto& target : graphNodes)
            {
                if (target->id != r.targetNodeId)
                    continue;

                if (matchPinId == "trigger:reset")
                    voiceIdx = target->isUtility ? 99 : 0;

                if (target->processor != nullptr)
                {
                    if (target->isInstrument && pitchCv >= 0.0f && r.targetPinId == "trigger:in")
                        target->processor->setParameter("pitch", pitchCv);
                    target->processor->trigger(voiceIdx, velocity);
                }

                if (target->isHardware && !target->isBypassed.load())
                {
                    for (const auto& rHw : activeRoutes)
                    {
                        if ((rHw.sourceNodeId == target->id && rHw.targetPinId == "inst:in") ||
                            (rHw.targetNodeId == target->id && rHw.sourcePinId == "inst:out"))
                        {
                            const auto instId = (rHw.sourceNodeId == target->id) ? rHw.targetNodeId : rHw.sourceNodeId;
                            for (auto& instNode : graphNodes)
                            {
                                if (instNode->id == instId && instNode->isInstrument && instNode->processor != nullptr)
                                {
                                    if (pitchCv >= 0.0f)
                                        instNode->processor->setParameter("pitch", pitchCv);
                                    instNode->processor->trigger(voiceIdx, velocity);
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    static std::unique_ptr<NodeAudioProcessor> createProcessorForNode(
        const juce::String& id, const juce::String& label, const juce::String& category, const juce::String& engine)
    {
        const juce::String full = (id + " " + label + " " + category + " " + engine).toLowerCase();

        // 0. Synth interno per Tastiera MIDI USB (uscita audio:out dedicata)
        if (id.startsWithIgnoreCase("hw-midi-keyboard"))
        {
            auto kbdVoice = std::make_unique<dsp::MelodicSynthVoice>();
            kbdVoice->setIsPianoFelt(true);
            return kbdVoice;
        }

        // 1. Voci Singole Percussioni Pre-Configurate (Fase 7.2 & 13.1 DaisySP)
        if (id.startsWithIgnoreCase("drum-voice-daisy") || engine.containsIgnoreCase("daisy") || id.startsWithIgnoreCase("daisy-drum")
            || id == "drum-voice-kick808" || id == "drum-voice-kick-acoustic" || id == "drum-voice-snare" || id == "drum-voice-hihat")
        {
            auto drm = std::make_unique<dsp::DaisyDrumVoice>();
            if (id.containsIgnoreCase("kick808") || id.containsIgnoreCase("sub-kick"))
                drm->setMode(dsp::DaisyDrumVoice::SubVoice::Kick808);
            else if (id.containsIgnoreCase("snare"))
                drm->setMode(dsp::DaisyDrumVoice::SubVoice::Snare);
            else if (id.containsIgnoreCase("hihat") || id.containsIgnoreCase("hat"))
                drm->setMode(dsp::DaisyDrumVoice::SubVoice::HiHat);
            else if (id.containsIgnoreCase("punch") || id.containsIgnoreCase("acoustic") || id.containsIgnoreCase("kick-acoustic"))
                drm->setMode(dsp::DaisyDrumVoice::SubVoice::PunchKick);
            else
                drm->setMode(dsp::DaisyDrumVoice::SubVoice::FullKit);
            return drm;
        }

        if (id.startsWithIgnoreCase("drum-voice-"))
        {
            auto drm = std::make_unique<dsp::AnalogDrumKit>();
            if (id.containsIgnoreCase("kick808"))          drm->setSingleVoiceMode(dsp::AnalogDrumKit::SingleVoiceMode::Kick808);
            else if (id.containsIgnoreCase("kick-acoustic")) drm->setSingleVoiceMode(dsp::AnalogDrumKit::SingleVoiceMode::KickAcoustic);
            else if (id.containsIgnoreCase("snare"))       drm->setSingleVoiceMode(dsp::AnalogDrumKit::SingleVoiceMode::Snare);
            else if (id.containsIgnoreCase("clap"))        drm->setSingleVoiceMode(dsp::AnalogDrumKit::SingleVoiceMode::Clap);
            else if (id.containsIgnoreCase("hihat") || id.containsIgnoreCase("hat")) drm->setSingleVoiceMode(dsp::AnalogDrumKit::SingleVoiceMode::HiHat);
            else if (id.containsIgnoreCase("tom"))         drm->setSingleVoiceMode(dsp::AnalogDrumKit::SingleVoiceMode::Tom);
            else if (id.containsIgnoreCase("cymbal"))      drm->setSingleVoiceMode(dsp::AnalogDrumKit::SingleVoiceMode::Cymbal);
            else if (id.containsIgnoreCase("wood"))        drm->setSingleVoiceMode(dsp::AnalogDrumKit::SingleVoiceMode::WoodShaker);
            return drm;
        }

        // 2. Moduli Buddy Suite, Generativi & Companion (Fase 14 & Priorità)
        if (id.startsWithIgnoreCase("buddy-bpm") || full.contains("buddy bpm") || full.contains("master bpm"))
            return std::make_unique<dsp::BuddyBpmNode>();
        if (id.startsWithIgnoreCase("buddy-steps") || full.contains("buddy steps") || full.contains("master steps"))
            return std::make_unique<dsp::BuddyStepsNode>();
        if (id.startsWithIgnoreCase("buddy-chord") || full.contains("buddy accordo") || full.contains("buddy chord"))
            return std::make_unique<dsp::BuddyChordNode>();
        if (id.startsWithIgnoreCase("buddy-math") || full.contains("buddy math") || full.contains("calcoli blender"))
            return std::make_unique<dsp::BuddyMathNode>();
        if (id.startsWithIgnoreCase("buddy-invert") || full.contains("buddy invert") || full.contains("inverti polarit"))
            return std::make_unique<dsp::BuddyInvertNode>();
        if (id.startsWithIgnoreCase("buddy-number") || full.contains("buddy numero") || full.contains("buddy number"))
            return std::make_unique<dsp::BuddyNumberNode>();
        if (id.startsWithIgnoreCase("buddy-grids") || full.contains("grids") || full.contains("topographic"))
            return std::make_unique<dsp::GridsDrummerNode>();
        if (id.startsWithIgnoreCase("buddy-marbles") || full.contains("marbles") || full.contains("deja vu") || full.contains("dejavu"))
            return std::make_unique<dsp::MarblesMelodyNode>();
        if (id.startsWithIgnoreCase("buddy-stochas") || full.contains("stochas") || full.contains("probabil"))
            return std::make_unique<dsp::StochasSequencerNode>();
        if (id.startsWithIgnoreCase("buddy-parsimonious") || full.contains("parsimonious") || full.contains("voice leading"))
            return std::make_unique<dsp::ParsimoniousChordNode>();

        // 3. Moduli Mixer / Traccia Canzone / Sequencer / Arpeggiatore / Accordi / Master Clock
        if (id.startsWithIgnoreCase("node-song-mixer") || id.startsWithIgnoreCase("mixer") || full.contains("song part mixer") || full.contains("mixer"))
            return std::make_unique<dsp::SongPartMixerProcessor>();
        if (id.startsWithIgnoreCase("node-submaster") || full.contains("sub-master") || full.contains("submaster"))
            return std::make_unique<dsp::SubMasterProcessor>();
        if (id.startsWithIgnoreCase("util-circle-sequencer") || full.contains("circle"))
            return std::make_unique<dsp::CircleSequencerNode>();
        if (id.startsWithIgnoreCase("util-drum-grid-sequencer") || full.contains("drum grid") || full.contains("drum-grid"))
            return std::make_unique<dsp::DrumGridSequencerNode>();
        if (id.startsWithIgnoreCase("util-piano-roll") || full.contains("piano roll") || full.contains("piano-roll"))
            return std::make_unique<dsp::PianoRollNode>();
        if (id.startsWithIgnoreCase("track-node") || id.startsWithIgnoreCase("util-step-sequencer") || full.contains("sequencer"))
            return std::make_unique<dsp::StepSequencerNode>();
        if (id.startsWithIgnoreCase("util-arpeggiator") || full.contains("arpeggiat"))
            return std::make_unique<dsp::ArpeggiatorNode>();
        if (id.startsWithIgnoreCase("util-chord") || full.contains("chord"))
            return std::make_unique<dsp::ChordGeneratorNode>();
        if (id.startsWithIgnoreCase("util-harmonic-brain") || full.contains("harmonic intelligence") || full.contains("scale awareness"))
            return std::make_unique<dsp::HarmonicDirectorNode>();
        if (id.startsWithIgnoreCase("util-clocked-master") || id.startsWithIgnoreCase("util-master-clock") || full.contains("master clock") || full.contains("clocked"))
            return std::make_unique<dsp::ClockedMasterNode>();
        if (id.startsWithIgnoreCase("util-phrase-director") || full.contains("phrase-seq") || full.contains("song director"))
            return std::make_unique<dsp::PhraseDirectorNode>();

        if (id.startsWithIgnoreCase("hw-mvave") || id.startsWithIgnoreCase("ins-mvave") || full.contains("fm-1") || full.contains("fm1") || full.contains("mvave"))
            return std::make_unique<dsp::MvaveFm1Bridge>();

        if (id.startsWithIgnoreCase("ext-vst3-"))
            return std::make_unique<dsp::Vst3BridgeProcessor>(id.startsWithIgnoreCase("ext-vst3-inst"));

        if (id.startsWithIgnoreCase("ext-lua-"))
            return std::make_unique<dsp::LuaScriptNode>(true);

        if (id.startsWithIgnoreCase("ins-bank-all") || id.startsWithIgnoreCase("ins-cat-")
            || id.startsWithIgnoreCase("ins-ct") || engine.containsIgnoreCase("sound bank")
            || engine.containsIgnoreCase("mimo universal") || engine.containsIgnoreCase("mimo sf2")
            || engine.containsIgnoreCase("ct-s200") || engine.containsIgnoreCase("soundfont")
            || engine.containsIgnoreCase("sf2"))
        {
            const int lockedCatId = dsp::MiMOSoundBank::instance().resolveCatalogCategoryId(id);
            return std::make_unique<dsp::SoundFontInstrumentProcessor>(lockedCatId);
        }

        if (full.contains("theremin")) return std::make_unique<dsp::Theremin3DVoice>();
        if (full.contains("karplus") || full.contains("pluck") || full.contains("kalimba") || full.contains("box") || full.contains("carillon"))
            return std::make_unique<dsp::KarplusPluckVoice>();
        if (full.contains("felt") || full.contains("piano")) {
            auto piano = std::make_unique<dsp::MelodicSynthVoice>(); piano->setIsPianoFelt(true); return piano;
        }
        if (full.contains("daisy") || id.startsWithIgnoreCase("ins-daisy-drum")) {
            return std::make_unique<dsp::DaisyDrumVoice>();
        }
        if (full.contains("drum") || full.contains("kit") || full.contains("toy") || full.contains("percuss") || full.contains("cassa"))
            return std::make_unique<dsp::AnalogDrumKit>();
        if (full.contains("synth") || full.contains("va") || full.contains("lead") || full.contains("bass") || full.contains("chalk"))
            return std::make_unique<dsp::MelodicSynthVoice>();
        if (full.contains("saturaz") || full.contains("drive") || full.contains("soft") || full.contains("overdrive"))
            return std::make_unique<dsp::SoftSaturatorNode>();
        if (full.contains("bitcrush") || full.contains("crush") || full.contains("lofi"))
            return std::make_unique<dsp::BitcrushNode>();
        if (full.contains("autotune") || full.contains("pitch correct") || id.startsWithIgnoreCase("fx-autotune"))
            return std::make_unique<dsp::AutotunePitchNode>();
        if (full.contains("shuffler") || full.contains("stutter") || full.contains("glitch") || id.startsWithIgnoreCase("fx-shuffler"))
            return std::make_unique<dsp::BufferShufflerNode>();
        if (full.contains("ms20") || full.contains("ms-20") || full.contains("sallen") || id.startsWithIgnoreCase("fx-ms20"))
            return std::make_unique<dsp::MS20AcidFilterNode>();
        if (full.contains("formant") || full.contains("vowel") || id.startsWithIgnoreCase("fx-formant"))
            return std::make_unique<dsp::FormantVowelFilterNode>();
        if (full.contains("comb") || full.contains("modal") || full.contains("resonator") || id.startsWithIgnoreCase("fx-comb"))
            return std::make_unique<dsp::ModalCombResonatorNode>();
        if (full.contains("soap") || full.contains("phaser") || id.startsWithIgnoreCase("fx-soap"))
            return std::make_unique<dsp::SoapPhaserFilterNode>();
        if (full.contains("capacitor") || full.contains("tilt") || id.startsWithIgnoreCase("fx-capacitor"))
            return std::make_unique<dsp::CapacitorTiltFilterNode>();
        if (full.contains("moog") || full.contains("ladder")) return std::make_unique<dsp::MoogLadderNode>();
        if (full.contains("chorus") || full.contains("bbd") || full.contains("ensemble")) return std::make_unique<dsp::BBDChorusNode>();
        if (full.contains("filtro") || full.contains("filter") || full.contains("svf") || full.contains("naif")) return std::make_unique<dsp::SVFFilterNode>();
        if (full.contains("eco") || full.contains("delay") || full.contains("nastro")) return std::make_unique<dsp::StereoTapeDelay>();
        if (full.contains("riverbero") || full.contains("reverb") || full.contains("fdn") || full.contains("cattedrale")) return std::make_unique<dsp::LushReverb>();
        if (full.contains("lfo") || full.contains("mod_lfo")) return std::make_unique<dsp::MultiWaveLFONode>();
        if (full.contains("scale") || full.contains("quantiz")) return std::make_unique<dsp::ScaleLock>();
        if (full.contains("follower") || full.contains("env")) return std::make_unique<dsp::EnvelopeFollower>();
        if (full.contains("looper") || full.contains("tape_loop")) return std::make_unique<dsp::TapeLooperProcessor>();
        if (category.containsIgnoreCase("Effett") || id.startsWithIgnoreCase("fx-")) return std::make_unique<dsp::SVFFilterNode>();
        return std::make_unique<dsp::AnalogDrumKit>();
    }

    struct TriggerEvent
    {
        juce::String targetNodeId;
        int subVoice = 0;
        float velocity = 0.8f;
        int midiNote = -1;
        bool isNoteOff = false;
    };

    std::unique_ptr<juce::AudioDeviceManager> deviceManager;
    bool isAudioRunning = false;
    double currentSampleRate = 48000.0;

    // Grafo Dinamico di Nodi Audio
    mutable std::mutex graphMutex;
    std::vector<std::shared_ptr<GraphNode>> graphNodes;
    std::vector<NodeAudioRoute> activeRoutes;

    // Trigger Thread-Safe
    std::mutex triggerMutex;
    std::vector<TriggerEvent> pendingTriggers;

    // Voci di Riserva
    dsp::AnalogDrumKit drumKit;
    dsp::MelodicSynthVoice synthVoice;
    dsp::MelodicSynthVoice subVoice;
    dsp::SVF_ZDF svfFilterL;
    dsp::SVF_ZDF svfFilterR;
    dsp::StereoTapeDelay tapeDelay;
    dsp::LushReverb reverb;

    // Suoni per ciascun dito del Modulo Occhio (0..3: DX, 4..7: SX)
    std::atomic<int> eyeFingerSound0 { 0 };
    std::atomic<int> eyeFingerSound1 { 1 };
    std::atomic<int> eyeFingerSound2 { 2 };
    std::atomic<int> eyeFingerSound3 { 3 };
    std::atomic<int> eyeFingerSound4 { 4 };
    std::atomic<int> eyeFingerSound5 { 5 };
    std::atomic<int> eyeFingerSound6 { 6 };
    std::atomic<int> eyeFingerSound7 { 10 };

    // Parametri Atomici Macro Master
    std::atomic<float> masterGain { 1.20f };
    std::atomic<float> masterPeak { 0.0f };

    std::atomic<float> filterCutoffHz { 4500.0f };
    std::atomic<float> filterReso { 1.2f };

    std::atomic<float> delayTimeMs { 320.0f };
    std::atomic<float> delayFeedback { 35.0f };
    std::atomic<float> delayWetMix { 25.0f };

    std::atomic<float> reverbRoomSize { 65.0f };
    std::atomic<float> reverbWetMix { 25.0f };

    // Buffer Lock-Free Streaming Microfono (Fase 12.2.2)
    static constexpr int micRingBufferSize = 8192;
    std::array<float, micRingBufferSize> micRingBuffer {};
    std::atomic<int> micRingWriteIndex { 0 };
    std::atomic<int> micRingReadIndex { 0 };
};

} // namespace mimo::audio
