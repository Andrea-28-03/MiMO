#include "AudioEngine.h"
#include "NodeProcessorFactory.h"
#include "Modules/Instruments/SingleSamplerVoice.h"
#include "Modules/Instruments/SamplerSuiteVoices.h"
#include "Modules/Effects/ParallelLibraryModules.h"
#include "SampleBufferCache.h"

namespace mimo::audio
{

AudioEngine::AudioEngine()
{
    masterGain.store(1.20f);
}

AudioEngine::~AudioEngine()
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

bool AudioEngine::startAudio(int sampleRate, int bufferSize)
{
    if (isAudioRunning)
        return true;

    if (deviceManager == nullptr) deviceManager = std::make_unique<juce::AudioDeviceManager>();
    juce::AudioDeviceManager::AudioDeviceSetup setup;
    setup.sampleRate = sampleRate;
    setup.bufferSize = bufferSize;
    if (deviceManager->initialise(0, 2, nullptr, true).isNotEmpty())
        deviceManager->initialiseWithDefaultDevices(0, 2);
    currentSampleRate = deviceManager->getCurrentAudioDevice() != nullptr
        ? deviceManager->getCurrentAudioDevice()->getCurrentSampleRate()
        : static_cast<double>(sampleRate);
    resetDSP(currentSampleRate);
    deviceManager->addAudioCallback(this);
    isAudioRunning = true;
    return true;
}

void AudioEngine::stopAudio()
{
    if (deviceManager != nullptr)
    {
        deviceManager->removeAudioCallback(this);
        deviceManager->closeAudioDevice();
    }
    isAudioRunning = false;
}

void AudioEngine::resetDSP(double sampleRate)
{
    currentSampleRate = std::max(8000.0, sampleRate);
    const std::lock_guard<std::mutex> lock(graphMutex);

    drumKit.reset(currentSampleRate);
    synthVoice.reset(currentSampleRate);
    subVoice.reset(currentSampleRate);

    svfFilterL.reset(currentSampleRate);
    svfFilterR.reset(currentSampleRate);
    tapeDelay.reset(currentSampleRate);
    reverb.reset(currentSampleRate);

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

void AudioEngine::syncGraph(const std::vector<NodeGraphDescriptor>& descriptors, const std::vector<NodeAudioRoute>& routes)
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
            existingNode->isInstrument = d.isInstrument;
            existingNode->isHardware = d.isHardware;
            existingNode->isEffect = d.isEffect;
            existingNode->isUtility = d.isUtility;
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
                if (auto* smp = dynamic_cast<dsp::SingleSamplerVoice*>(existingNode->processor.get()))
                {
                    smp->setSamplePath(d.sampleFilePath);
                    smp->setSamplerFlags(d.samplerMode, d.samplerReverse, d.samplerLoop);
                    if (!d.folderSamplePaths.isEmpty())
                        smp->setFolderSamplePaths(d.folderSamplePaths);
                }
                if (auto* rack = dynamic_cast<dsp::SamplePadRackVoice*>(existingNode->processor.get()))
                {
                    rack->setActivePadCount(d.samplerSliceCount);
                    for (int pi = 0; pi < 8; ++pi)
                        rack->setPadPath(pi, d.padSamplePaths[static_cast<size_t>(pi)]);
                }
                if (auto* slicer = dynamic_cast<dsp::BeatSlicerVoice*>(existingNode->processor.get()))
                {
                    slicer->setSamplePath(d.sampleFilePath);
                    slicer->setSliceCount(d.samplerSliceCount);
                }
                if (auto* gran = dynamic_cast<dsp::GranularCloudVoice*>(existingNode->processor.get()))
                {
                    gran->setSamplePath(d.sampleFilePath);
                    gran->setFreeze(d.granularFreeze);
                }
                if (auto* midiDeck = dynamic_cast<dsp::MidiGroovePlayerNode*>(existingNode->processor.get()))
                    midiDeck->setMidiPatternPaths(d.folderSamplePaths);
                if (auto* irConv = dynamic_cast<dsp::SpaceIrConvolverNode*>(existingNode->processor.get()))
                {
                    irConv->setIrPaths(d.folderSamplePaths);
                    if (d.sampleFilePath.isNotEmpty())
                        irConv->setActiveIrPath(d.sampleFilePath);
                }
                if (auto* wt = dynamic_cast<dsp::WavetableMorphSynthVoice*>(existingNode->processor.get()))
                    wt->setWavetablePath(d.sampleFilePath);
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
            node->id = d.id;
            node->label = d.label;
            node->category = d.category;
            node->engine = d.engine;
            node->isInstrument = d.isInstrument;
            node->isHardware = d.isHardware;
            node->isEffect = d.isEffect;
            node->isUtility = d.isUtility;
            node->mixerAutoMimoSourceIds = d.mixerAutoMimoSourceIds;
            node->mixerTotalChannels = d.mixerTotalChannels;
            node->isBypassed.store(d.isBypassed);
            node->processor = NodeProcessorFactory::createProcessorForNode(d.id, d.label, d.category, d.engine);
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
                if (auto* smp = dynamic_cast<dsp::SingleSamplerVoice*>(node->processor.get()))
                {
                    smp->setSamplePath(d.sampleFilePath);
                    smp->setSamplerFlags(d.samplerMode, d.samplerReverse, d.samplerLoop);
                    if (!d.folderSamplePaths.isEmpty())
                        smp->setFolderSamplePaths(d.folderSamplePaths);
                }
                if (auto* rack = dynamic_cast<dsp::SamplePadRackVoice*>(node->processor.get()))
                {
                    rack->setActivePadCount(d.samplerSliceCount);
                    for (int pi = 0; pi < 8; ++pi)
                        rack->setPadPath(pi, d.padSamplePaths[static_cast<size_t>(pi)]);
                }
                if (auto* slicer = dynamic_cast<dsp::BeatSlicerVoice*>(node->processor.get()))
                {
                    slicer->setSamplePath(d.sampleFilePath);
                    slicer->setSliceCount(d.samplerSliceCount);
                }
                if (auto* gran = dynamic_cast<dsp::GranularCloudVoice*>(node->processor.get()))
                {
                    gran->setSamplePath(d.sampleFilePath);
                    gran->setFreeze(d.granularFreeze);
                }
                if (auto* midiDeck = dynamic_cast<dsp::MidiGroovePlayerNode*>(node->processor.get()))
                    midiDeck->setMidiPatternPaths(d.folderSamplePaths);
                if (auto* irConv = dynamic_cast<dsp::SpaceIrConvolverNode*>(node->processor.get()))
                {
                    irConv->setIrPaths(d.folderSamplePaths);
                    if (d.sampleFilePath.isNotEmpty())
                        irConv->setActiveIrPath(d.sampleFilePath);
                }
                if (auto* wt = dynamic_cast<dsp::WavetableMorphSynthVoice*>(node->processor.get()))
                    wt->setWavetablePath(d.sampleFilePath);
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
            newNodes.push_back(node);
        }
    }
    const std::lock_guard<std::mutex> lock(graphMutex);
    graphNodes = std::move(newNodes);
    activeRoutes = routes;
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

void AudioEngine::syncGraphRoutes(const std::vector<NodeAudioRoute>& routes)
{
    const std::lock_guard<std::mutex> lock(graphMutex);
    activeRoutes = routes;
}

void AudioEngine::setNodeBpm(const juce::String& nodeId, float newBpm)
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

void AudioEngine::setNodeSteps(const juce::String& nodeId, int newSteps)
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
                    if (target->id == r.targetNodeId && target->processor != nullptr)
                        target->processor->setSteps(newSteps);
            }
        }
    }
}

void AudioEngine::setNodeChord(const juce::String& nodeId, int rootNote, int chordType)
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

void AudioEngine::setTargetMidiNote(const juce::String& nodeId, int midiNote)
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

void AudioEngine::setNodeToneNumber(const juce::String& nodeId, int toneNumber, bool applyDefaultEnvelope)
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

bool AudioEngine::loadNodeSoundFont(const juce::String& nodeId, const juce::File& file, juce::String& outSummary)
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

void AudioEngine::clearNodeSoundFont(const juce::String& nodeId)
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

void AudioEngine::setNodeTriggerMode(const juce::String& nodeId, bool resetMode)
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

void AudioEngine::setNodeVolume(const juce::String& nodeId, float gainLinear)
{
    const std::lock_guard<std::mutex> lock(graphMutex);
    for (auto& n : graphNodes) if (n->id == nodeId) { n->outputGain.store(gainLinear); if (n->processor) n->processor->setOutputGain(gainLinear); break; }
}

void AudioEngine::setNodeDryWet(const juce::String& nodeId, float mixNormalized)
{
    const std::lock_guard<std::mutex> lock(graphMutex);
    for (auto& n : graphNodes) if (n->id == nodeId) { n->dryWet.store(mixNormalized); if (n->processor) n->processor->setDryWet(mixNormalized); break; }
}

void AudioEngine::setNodeBypass(const juce::String& nodeId, bool isBypassed)
{
    const std::lock_guard<std::mutex> lock(graphMutex);
    for (auto& n : graphNodes) if (n->id == nodeId) { n->isBypassed.store(isBypassed); if (n->processor) n->processor->setBypass(isBypassed); break; }
}

bool AudioEngine::getNodeBypass(const juce::String& nodeId) const
{
    const std::lock_guard<std::mutex> lock(graphMutex);
    for (const auto& n : graphNodes) if (n->id == nodeId) return n->isBypassed.load();
    return false;
}

std::vector<std::shared_ptr<AudioEngine::GraphNode>> AudioEngine::getGraphNodesSnapshot() const
{
    const std::lock_guard<std::mutex> lock(graphMutex);
    return graphNodes;
}

float AudioEngine::getNodePeak(const juce::String& nodeId) const
{
    const std::lock_guard<std::mutex> lock(graphMutex);
    for (const auto& n : graphNodes) if (n->id == nodeId) return n->realtimePeak.load();
    return 0.0f;
}

float AudioEngine::getNodeModulationValue(const juce::String& nodeId, const juce::String& pinId) const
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

int AudioEngine::getLooperStateForNode(const juce::String& nodeId) const
{
    const std::lock_guard<std::mutex> lock(graphMutex);
    for (const auto& n : graphNodes) if (n->id == nodeId) if (auto* lp = dynamic_cast<dsp::TapeLooperProcessor*>(n->processor.get())) return static_cast<int>(lp->getLoopState());
    return 0;
}

float AudioEngine::getLooperPlayheadForNode(const juce::String& nodeId) const
{
    const std::lock_guard<std::mutex> lock(graphMutex);
    for (const auto& n : graphNodes) if (n->id == nodeId) if (auto* lp = dynamic_cast<dsp::TapeLooperProcessor*>(n->processor.get())) return lp->getPlayheadNormalized();
    return 0.0f;
}

bool AudioEngine::getLooperReverseForNode(const juce::String& nodeId) const
{
    const std::lock_guard<std::mutex> lock(graphMutex);
    for (const auto& n : graphNodes) if (n->id == nodeId) if (auto* lp = dynamic_cast<dsp::TapeLooperProcessor*>(n->processor.get())) return lp->isReverse();
    return false;
}

bool AudioEngine::getLooperHalfSpeedForNode(const juce::String& nodeId) const
{
    const std::lock_guard<std::mutex> lock(graphMutex);
    for (const auto& n : graphNodes) if (n->id == nodeId) if (auto* lp = dynamic_cast<dsp::TapeLooperProcessor*>(n->processor.get())) return lp->isHalfSpeed();
    return false;
}

int AudioEngine::getSequencerStepForNode(const juce::String& nodeId) const
{
    const std::lock_guard<std::mutex> lock(graphMutex);
    for (const auto& n : graphNodes) if (n->id == nodeId) if (auto* seq = dynamic_cast<dsp::StepSequencerNode*>(n->processor.get())) return seq->getCurrentStep();
    return 0;
}

int AudioEngine::getSequencerStepCountForNode(const juce::String& nodeId) const
{
    const std::lock_guard<std::mutex> lock(graphMutex);
    for (const auto& n : graphNodes)
        if (n->id == nodeId && n->processor != nullptr)
            return n->processor->getSteps();
    return 16;
}

void AudioEngine::setSequencerStepValue(const juce::String& nodeId, int stepIdx, float normVal)
{
    const std::lock_guard<std::mutex> lock(graphMutex);
    for (auto& n : graphNodes) if (n->id == nodeId) if (auto* seq = dynamic_cast<dsp::StepSequencerNode*>(n->processor.get())) seq->setStepValue(stepIdx, normVal, true);
}

float AudioEngine::getSequencerStepValue(const juce::String& nodeId, int stepIdx) const
{
    const std::lock_guard<std::mutex> lock(graphMutex);
    for (const auto& n : graphNodes) if (n->id == nodeId) if (auto* seq = dynamic_cast<dsp::StepSequencerNode*>(n->processor.get())) return seq->getStepValue(stepIdx);
    return 0.5f;
}

void AudioEngine::toggleSequencerPlay(const juce::String& nodeId)
{
    const std::lock_guard<std::mutex> lock(graphMutex);
    for (auto& n : graphNodes)
        if (n->id == nodeId)
            if (auto* seq = dynamic_cast<dsp::StepSequencerNode*>(n->processor.get()))
                seq->setPlaying(!seq->isPlaying());
}

void AudioEngine::pushMicrophoneAudio(const float* monoIn, int numSamples) noexcept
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

void AudioEngine::captureMicRingSnippet(int startWriteIdx, const juce::String& sampleKey)
{
    const int endWriteIdx = micRingWriteIndex.load(std::memory_order_acquire);
    int available = endWriteIdx - startWriteIdx;
    if (available <= 64)
        available = std::min(micRingBufferSize / 2, static_cast<int>(currentSampleRate * 2.0));
    available = juce::jlimit(64, micRingBufferSize, available);

    juce::AudioBuffer<float> buf(1, available);
    float* dst = buf.getWritePointer(0);
    const int base = endWriteIdx - available;
    for (int i = 0; i < available; ++i)
    {
        const int idx = ((base + i) % micRingBufferSize + micRingBufferSize) % micRingBufferSize;
        dst[i] = micRingBuffer[static_cast<size_t>(idx)];
    }

    SampleBufferCache::instance().storeRecordedSample(sampleKey, buf, currentSampleRate);
}

void AudioEngine::setModulation(const juce::String& nodeId, const juce::String& paramKey, float valueNorm)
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

void AudioEngine::setModulation(const juce::String& paramKey, float valueNorm)
{
    const float v = juce::jlimit(0.0f, 1.0f, valueNorm);
    if (paramKey == "cutoff") filterCutoffHz.store(40.0f * std::pow(400.0f, v));
    else if (paramKey == "res" || paramKey == "resonance") filterReso.store(juce::jlimit(0.2f, 12.0f, 0.2f + v * 8.0f));
    else if (paramKey == "delay_time" || paramKey == "time") delayTimeMs.store(juce::jlimit(20.0f, 1200.0f, 20.0f + v * 900.0f));
    else if (paramKey == "delay_feedback" || paramKey == "fb") delayFeedback.store(juce::jlimit(0.0f, 90.0f, v * 85.0f));
    else if (paramKey == "reverb_room" || paramKey == "room") reverbRoomSize.store(juce::jlimit(0.0f, 100.0f, v * 100.0f));
    else if (paramKey == "reverb_mix" || paramKey == "mix") reverbWetMix.store(juce::jlimit(0.0f, 100.0f, v * 100.0f));
}

void AudioEngine::setHand3D(float x, float y, float z, bool isPresent)
{
    const std::lock_guard<std::mutex> lock(graphMutex);
    for (auto& node : graphNodes)
        if (auto* theremin = dynamic_cast<dsp::Theremin3DVoice*>(node->processor.get()))
            theremin->setHand3D(x, y, z, isPresent);
}

void AudioEngine::setEyeFingerSound(int globalIndex, int soundId)
{
    switch (globalIndex)
    {
        case 0: eyeFingerSound0.store(soundId); break; case 1: eyeFingerSound1.store(soundId); break;
        case 2: eyeFingerSound2.store(soundId); break; case 3: eyeFingerSound3.store(soundId); break;
        case 4: eyeFingerSound4.store(soundId); break; case 5: eyeFingerSound5.store(soundId); break;
        case 6: eyeFingerSound6.store(soundId); break; case 7: eyeFingerSound7.store(soundId); break;
        default: break;
    }
}

int AudioEngine::getEyeFingerSound(int globalIndex) const
{
    switch (globalIndex)
    {
        case 0: return eyeFingerSound0.load(); case 1: return eyeFingerSound1.load();
        case 2: return eyeFingerSound2.load(); case 3: return eyeFingerSound3.load();
        case 4: return eyeFingerSound4.load(); case 5: return eyeFingerSound5.load();
        case 6: return eyeFingerSound6.load(); case 7: return eyeFingerSound7.load();
        default: return 0;
    }
}

void AudioEngine::triggerSoundById(int soundId, float velocity)
{
    const float v = juce::jlimit(0.15f, 1.0f, velocity);
    switch (soundId)
    {
        case 0: case 1: case 2: case 3: drumKit.trigger(soundId, v); break;
        case 4: synthVoice.triggerNote(130.81f, v, false); break; case 5: synthVoice.triggerNote(146.83f, v, false); break;
        case 6: synthVoice.triggerNote(164.81f, v, false); break; case 7: synthVoice.triggerNote(196.00f, v, false); break;
        case 8: synthVoice.triggerNote(220.00f, v, false); break; case 9: case 10: synthVoice.triggerNote(261.63f, v, false); break;
        case 11: synthVoice.triggerNote(329.63f, v, false); break; case 12: subVoice.triggerNote(48.0f, v, true); break;
        case 13: drumKit.trigger(1, v); break; case 14: synthVoice.triggerNote(523.25f, v, false); break;
        default: drumKit.trigger(soundId % 4, v); break;
    }
}

} // namespace mimo::audio
