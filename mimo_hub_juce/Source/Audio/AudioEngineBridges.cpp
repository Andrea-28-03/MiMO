#include "AudioEngine.h"

namespace mimo::audio
{

std::shared_ptr<AudioEngine::GraphNode> AudioEngine::findGraphNodeSafe(const juce::String& nodeId) const
{
    const std::lock_guard<std::mutex> lock(graphMutex);
    for (const auto& n : graphNodes)
        if (n->id == nodeId)
            return n;
    return nullptr;
}

std::shared_ptr<AudioEngine::GraphNode> AudioEngine::findGraphNodeTryLock(const juce::String& nodeId) const
{
    std::unique_lock<std::mutex> lock(graphMutex, std::try_to_lock);
    if (!lock.owns_lock())
        return nullptr;
    for (const auto& n : graphNodes)
        if (n->id == nodeId)
            return n;
    return nullptr;
}

bool AudioEngine::tryGetVst3StatusSnapshot(const juce::String& nodeId, Vst3BridgeStatusSnapshot& outSnap) const
{
    auto target = findGraphNodeTryLock(nodeId);
    if (target == nullptr)
        return false;
    if (auto* vst = dynamic_cast<dsp::Vst3BridgeProcessor*>(target->processor.get()))
    {
        vst->fillStatusSnapshot(outSnap.state,
                                outSnap.pluginName,
                                outSnap.statusMsg,
                                outSnap.pluginId,
                                outSnap.pluginPath,
                                outSnap.isInstrument,
                                outSnap.hasEditor,
                                outSnap.learnSlot,
                                outSnap.macroCount);
        return true;
    }
    return false;
}

AudioEngine::Vst3BridgeStatusSnapshot AudioEngine::getVst3StatusSnapshot(const juce::String& nodeId) const
{
    Vst3BridgeStatusSnapshot snap;
    auto target = findGraphNodeSafe(nodeId);
    if (target == nullptr)
        return snap;
    if (auto* vst = dynamic_cast<dsp::Vst3BridgeProcessor*>(target->processor.get()))
    {
        vst->fillStatusSnapshot(snap.state,
                                snap.pluginName,
                                snap.statusMsg,
                                snap.pluginId,
                                snap.pluginPath,
                                snap.isInstrument,
                                snap.hasEditor,
                                snap.learnSlot,
                                snap.macroCount);
    }
    return snap;
}

std::vector<dsp::Vst3ParamChoice> AudioEngine::getVst3AvailableParameters(const juce::String& nodeId) const
{
    auto target = findGraphNodeSafe(nodeId);
    if (target != nullptr)
        if (auto* vst = dynamic_cast<dsp::Vst3BridgeProcessor*>(target->processor.get()))
            return vst->getAvailableParameters();
    return {};
}

void AudioEngine::loadVst3OnNode(const juce::String& nodeId, const dsp::ExternalPluginDescriptor& desc)
{
    auto target = findGraphNodeSafe(nodeId);
    if (target != nullptr)
        if (auto* vst = dynamic_cast<dsp::Vst3BridgeProcessor*>(target->processor.get()))
            vst->loadPluginAsync(desc);
}

void AudioEngine::unloadVst3OnNode(const juce::String& nodeId)
{
    auto target = findGraphNodeSafe(nodeId);
    if (target != nullptr)
        if (auto* vst = dynamic_cast<dsp::Vst3BridgeProcessor*>(target->processor.get()))
            vst->unloadPlugin();
}

void AudioEngine::setVst3NodeMacroCount(const juce::String& nodeId, int count)
{
    auto target = findGraphNodeSafe(nodeId);
    if (target != nullptr)
        if (auto* vst = dynamic_cast<dsp::Vst3BridgeProcessor*>(target->processor.get()))
            vst->setMacroCount(count);
}

void AudioEngine::setVst3NodeLearnSlot(const juce::String& nodeId, int slot)
{
    auto target = findGraphNodeSafe(nodeId);
    if (target != nullptr)
        if (auto* vst = dynamic_cast<dsp::Vst3BridgeProcessor*>(target->processor.get()))
            vst->setLearnSlot(slot);
}

void AudioEngine::assignVst3NodeMacroParam(const juce::String& nodeId, int macroSlot, int paramIdx)
{
    auto target = findGraphNodeSafe(nodeId);
    if (target != nullptr)
        if (auto* vst = dynamic_cast<dsp::Vst3BridgeProcessor*>(target->processor.get()))
            vst->assignMacroParameter(macroSlot, paramIdx);
}

juce::String AudioEngine::captureVst3NodeStateBase64(const juce::String& nodeId) const
{
    auto target = findGraphNodeSafe(nodeId);
    if (target != nullptr)
        if (auto* vst = dynamic_cast<dsp::Vst3BridgeProcessor*>(target->processor.get()))
            return vst->captureStateBase64();
    return {};
}

bool AudioEngine::pollVst3UiSync(const juce::String& nodeId,
                                 Vst3BridgeStatusSnapshot& outSnap,
                                 std::array<dsp::Vst3MacroUiState, dsp::Vst3BridgeProcessor::kMaxMacros>& outMacros,
                                 std::array<int, dsp::Vst3BridgeProcessor::kMaxMacros>& outIndices)
{
    auto target = findGraphNodeTryLock(nodeId);
    if (target == nullptr)
        return false;
    auto* vst = dynamic_cast<dsp::Vst3BridgeProcessor*>(target->processor.get());
    if (vst == nullptr || !vst->consumeUiSyncDirty())
        return false;
    vst->refreshMacroMetadataCacheIfNeeded();
    vst->fillStatusSnapshot(outSnap.state,
                            outSnap.pluginName,
                            outSnap.statusMsg,
                            outSnap.pluginId,
                            outSnap.pluginPath,
                            outSnap.isInstrument,
                            outSnap.hasEditor,
                            outSnap.learnSlot,
                            outSnap.macroCount);
    outIndices = vst->getMacroParamIndices();
    for (int i = 0; i < dsp::Vst3BridgeProcessor::kMaxMacros; ++i)
        outMacros[static_cast<size_t>(i)] = vst->getMacroUiState(i);
    return true;
}

bool AudioEngine::withVst3BridgeForNode(const juce::String& nodeId,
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

dsp::LuaUiSnapshot AudioEngine::getLuaUiSnapshot(const juce::String& nodeId) const
{
    auto target = findGraphNodeSafe(nodeId);
    if (target != nullptr)
        if (auto* lua = dynamic_cast<dsp::LuaScriptNode*>(target->processor.get()))
            return lua->getUiSnapshot();
    return {};
}

int AudioEngine::getLuaUiVersion(const juce::String& nodeId) const
{
    auto target = findGraphNodeSafe(nodeId);
    if (target != nullptr)
        if (auto* lua = dynamic_cast<dsp::LuaScriptNode*>(target->processor.get()))
            return lua->getUiSyncVersion();
    return 0;
}

juce::String AudioEngine::getLuaSourceText(const juce::String& nodeId) const
{
    auto target = findGraphNodeSafe(nodeId);
    if (target != nullptr)
        if (auto* lua = dynamic_cast<dsp::LuaScriptNode*>(target->processor.get()))
            return lua->getCurrentSourceText();
    return {};
}

juce::String AudioEngine::getLuaScriptPath(const juce::String& nodeId) const
{
    auto target = findGraphNodeSafe(nodeId);
    if (target != nullptr)
        if (auto* lua = dynamic_cast<dsp::LuaScriptNode*>(target->processor.get()))
            return lua->getScriptPath();
    return {};
}

bool AudioEngine::loadLuaScriptOnNode(const juce::String& nodeId, const juce::File& file)
{
    auto target = findGraphNodeSafe(nodeId);
    if (target != nullptr)
        if (auto* lua = dynamic_cast<dsp::LuaScriptNode*>(target->processor.get()))
            return lua->loadScriptFile(file, false);
    return false;
}

bool AudioEngine::loadLuaTextOnNode(const juce::String& nodeId, const juce::String& code, const juce::String& sourcePath)
{
    auto target = findGraphNodeSafe(nodeId);
    if (target != nullptr)
        if (auto* lua = dynamic_cast<dsp::LuaScriptNode*>(target->processor.get()))
            return lua->loadScriptText(code, sourcePath, true);
    return false;
}

bool AudioEngine::reloadLuaNode(const juce::String& nodeId)
{
    auto target = findGraphNodeSafe(nodeId);
    if (target != nullptr)
        if (auto* lua = dynamic_cast<dsp::LuaScriptNode*>(target->processor.get()))
            return lua->reloadCurrentFile();
    return false;
}

void AudioEngine::clearLuaNode(const juce::String& nodeId)
{
    auto target = findGraphNodeSafe(nodeId);
    if (target != nullptr)
        if (auto* lua = dynamic_cast<dsp::LuaScriptNode*>(target->processor.get()))
            lua->clearScript();
}

void AudioEngine::toggleLuaPlay(const juce::String& nodeId)
{
    auto target = findGraphNodeSafe(nodeId);
    if (target != nullptr)
        if (auto* lua = dynamic_cast<dsp::LuaScriptNode*>(target->processor.get()))
            lua->setPlaying(!lua->isPlaying());
}

bool AudioEngine::isNodeUsingSoundFont(const juce::String& nodeId) const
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

bool AudioEngine::isNodeUsingCustomSoundFont(const juce::String& nodeId) const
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

int AudioEngine::getNodeSoundFontPresetCount(const juce::String& nodeId) const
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

void AudioEngine::pollInstrumentBankCaches()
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

juce::String AudioEngine::getNodeSoundFontName(const juce::String& nodeId) const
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

int AudioEngine::sendProgramChangeFromAllKeyboards(int bank, int gmProgram)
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

AudioEngine::HarmonicUiTelemetry AudioEngine::getHarmonicUiState(const juce::String& nodeId) const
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

void AudioEngine::harmonicAction(const juce::String& nodeId, const juce::String& action, int arg)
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

AudioEngine::ClockedUiTelemetry AudioEngine::getClockedUiState(const juce::String& nodeId) const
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

void AudioEngine::clockedAction(const juce::String& nodeId, const juce::String& action, int ch, int delta)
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

AudioEngine::PhraseUiTelemetry AudioEngine::getPhraseUiState(const juce::String& nodeId) const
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

void AudioEngine::phraseAction(const juce::String& nodeId, const juce::String& action, int idx, int delta)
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

int AudioEngine::pollPendingSceneSwitchSlot()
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

bool AudioEngine::pollAnyActiveDirectorOrClock() const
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

} // namespace mimo::audio
