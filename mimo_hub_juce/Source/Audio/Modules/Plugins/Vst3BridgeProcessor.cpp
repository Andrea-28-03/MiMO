#include "Vst3BridgeProcessor.h"

namespace mimo::dsp
{

namespace
{
class SimpleBpmPlayHead final : public juce::AudioPlayHead
{
public:
    void setBpm(double newBpm) noexcept { bpm.store(juce::jlimit(20.0, 360.0, newBpm), std::memory_order_relaxed); }
    void advanceSamples(int numSamples) noexcept { samplePos.fetch_add(numSamples, std::memory_order_relaxed); }

    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo info;
        info.setBpm(bpm.load(std::memory_order_relaxed));
        info.setTimeInSamples(samplePos.load(std::memory_order_relaxed));
        info.setIsPlaying(true);
        TimeSignature ts;
        ts.numerator = 4;
        ts.denominator = 4;
        info.setTimeSignature(ts);
        return info;
    }

private:
    std::atomic<double> bpm { 120.0 };
    std::atomic<int64_t> samplePos { 0 };
};

std::mutex gPlayHeadMapMutex;
std::vector<std::pair<const Vst3BridgeProcessor*, std::unique_ptr<SimpleBpmPlayHead>>> gPlayHeads;

SimpleBpmPlayHead* getOrCreatePlayHead(const Vst3BridgeProcessor* key)
{
    const std::lock_guard<std::mutex> lock(gPlayHeadMapMutex);
    for (const auto& kv : gPlayHeads)
        if (kv.first == key)
            return kv.second.get();
    auto ph = std::make_unique<SimpleBpmPlayHead>();
    auto* raw = ph.get();
    gPlayHeads.emplace_back(key, std::move(ph));
    return raw;
}

void destroyPlayHead(const Vst3BridgeProcessor* key)
{
    const std::lock_guard<std::mutex> lock(gPlayHeadMapMutex);
    gPlayHeads.erase(std::remove_if(gPlayHeads.begin(), gPlayHeads.end(),
                                    [key](const auto& kv) { return kv.first == key; }),
                     gPlayHeads.end());
}
} // namespace

Vst3BridgeProcessor::Vst3BridgeProcessor(bool defaultAsInstrument)
    : aliveToken(std::make_shared<AliveToken>())
{
    defaultInstrumentHint.store(defaultAsInstrument, std::memory_order_release);
    loadedIsInstrument.store(defaultAsInstrument, std::memory_order_release);
    scratchBuffer.setSize(2, 2048);
    scratchBuffer.clear();
    midiBuffer.ensureSize(4096);

    for (int i = 0; i < kMaxMacros; ++i)
    {
        macroParamIndices[static_cast<size_t>(i)].store(-1, std::memory_order_relaxed);
        macroNormalizedValues[static_cast<size_t>(i)].store(0.5f, std::memory_order_relaxed);
        macroNames[static_cast<size_t>(i)] = "Macro " + juce::String(i + 1);
    }

    getOrCreatePlayHead(this);
}

Vst3BridgeProcessor::~Vst3BridgeProcessor()
{
    shuttingDown.store(true, std::memory_order_release);
    if (aliveToken != nullptr)
    {
        aliveToken->dead.store(true, std::memory_order_release);
        aliveToken->generation.fetch_add(1, std::memory_order_acq_rel);
    }

    {
        std::function<void()> cb;
        {
            const std::lock_guard<std::mutex> lock(unloadCbMutex);
            cb = beforeUnloadCb;
        }
        if (cb)
            cb();
    }

    std::unique_ptr<juce::AudioPluginInstance> oldPlugin;
    {
        const juce::SpinLock::ScopedLockType pl(processLock);
        oldPlugin = std::move(pluginInstance);
    }
    if (oldPlugin != nullptr)
    {
        oldPlugin->removeListener(this);
        oldPlugin->setPlayHead(nullptr);
        oldPlugin->releaseResources();
        oldPlugin.reset();
    }

    destroyPlayHead(this);
}

void Vst3BridgeProcessor::setBeforePluginUnloadCallback(std::function<void()> cb)
{
    const std::lock_guard<std::mutex> lock(unloadCbMutex);
    beforeUnloadCb = std::move(cb);
}

void Vst3BridgeProcessor::reset(double sampleRate) noexcept
{
    currentSampleRate = std::max(8000.0, sampleRate);
    preparedBlockSize = 512;
    autoGateSamplesRemaining = 0;
    midiRingHead.store(0, std::memory_order_relaxed);
    midiRingTail.store(0, std::memory_order_relaxed);
    midiBuffer.ensureSize(4096);

    const juce::SpinLock::ScopedTryLockType tryPl(processLock);
    if (tryPl.isLocked() && pluginInstance != nullptr)
    {
        const int reqCh = juce::jmax(2, pluginInstance->getTotalNumInputChannels(), pluginInstance->getTotalNumOutputChannels());
        if (scratchBuffer.getNumChannels() < reqCh || scratchBuffer.getNumSamples() < 2048)
            scratchBuffer.setSize(reqCh, 2048, false, true, false);
        pluginInstance->prepareToPlay(currentSampleRate, preparedBlockSize);
    }
}

void Vst3BridgeProcessor::pushMidiEvent(uint8_t status, int note, float velNorm) noexcept
{
    const juce::SpinLock::ScopedLockType wl(midiRingWriteLock);
    const int tail = midiRingTail.load(std::memory_order_relaxed);
    const int next = (tail + 1) % static_cast<int>(midiRing.size());
    if (next == midiRingHead.load(std::memory_order_acquire))
        return; // Ring pieno

    QueuedMidiMsg m;
    m.status = status;
    m.note = static_cast<uint8_t>(juce::jlimit(0, 127, note));
    m.velocity = static_cast<uint8_t>(juce::jlimit(1, 127, static_cast<int>(juce::jlimit(0.05f, 1.0f, velNorm) * 127.0f)));
    midiRing[static_cast<size_t>(tail)] = m;
    midiRingTail.store(next, std::memory_order_release);
}

void Vst3BridgeProcessor::trigger(int /*voiceIndex*/, float velocity) noexcept
{
    const int n = getTargetMidiNote();
    autoGateNote = n;
    autoGateSamplesRemaining = static_cast<int>(currentSampleRate * 0.18);
    pushMidiEvent(1, n, velocity);
}

void Vst3BridgeProcessor::noteOff() noexcept
{
    pushMidiEvent(2, autoGateNote, 0.0f);
    autoGateSamplesRemaining = 0;
}

void Vst3BridgeProcessor::triggerMidiNote(int midiNote, float velocity) noexcept
{
    const int clamped = juce::jlimit(0, 127, midiNote);
    setTargetMidiNote(clamped);
    autoGateSamplesRemaining = 0;
    pushMidiEvent(1, clamped, velocity);
}

void Vst3BridgeProcessor::releaseMidiNote(int midiNote) noexcept
{
    pushMidiEvent(2, juce::jlimit(0, 127, midiNote), 0.0f);
}

void Vst3BridgeProcessor::allNotesOffPanic() noexcept
{
    autoGateSamplesRemaining = 0;
    midiRingHead.store(0, std::memory_order_relaxed);
    midiRingTail.store(0, std::memory_order_relaxed);
    panicSilencePending.store(true, std::memory_order_release);
}

void Vst3BridgeProcessor::setBpm(float newBpm)
{
    NodeAudioProcessor::setBpm(newBpm);
    const float clamped = juce::jlimit(30.0f, 300.0f, newBpm);
    cachedBpm.store(clamped, std::memory_order_relaxed);
    if (auto* ph = getOrCreatePlayHead(this))
        ph->setBpm(static_cast<double>(clamped));
}

void Vst3BridgeProcessor::setParameter(const juce::String& paramKey, float normalizedValue)
{
    const float v = juce::jlimit(0.0f, 1.0f, normalizedValue);

    if (paramKey == "vol" || paramKey == "volume")
    {
        setOutputGain(v * 1.5f);
        return;
    }
    if (paramKey == "mix" || paramKey == "drywet")
    {
        setDryWet(v);
        return;
    }

    if (paramKey.startsWithIgnoreCase("macro"))
    {
        const int slot = paramKey.substring(5).getIntValue() - 1;
        if (slot >= 0 && slot < kMaxMacros)
        {
            macroNormalizedValues[static_cast<size_t>(slot)].store(v, std::memory_order_release);
            const int pIdx = macroParamIndices[static_cast<size_t>(slot)].load(std::memory_order_acquire);
            const juce::SpinLock::ScopedTryLockType tryPl(processLock);
            if (tryPl.isLocked() && pluginInstance != nullptr && pIdx >= 0)
            {
                const auto& params = pluginInstance->getParameters();
                if (pIdx < params.size())
                {
                    if (auto* param = params[pIdx])
                        param->setValue(v);
                }
            }
        }
    }
}

void Vst3BridgeProcessor::processBlock(float* left, float* right, int numSamples) noexcept
{
    if (numSamples <= 0 || left == nullptr)
        return;

    const juce::SpinLock::ScopedTryLockType tryPl(processLock);
    if (!tryPl.isLocked() || pluginInstance == nullptr)
    {
        // Se non carico o in fase di swap, se effetto lascia passthrough pulito, altrimenti silenzio
        if (!loadedIsInstrument.load(std::memory_order_acquire))
            return;
        juce::FloatVectorOperations::clear(left, numSamples);
        if (right != nullptr)
            juce::FloatVectorOperations::clear(right, numSamples);
        return;
    }

    const int n = std::min(numSamples, scratchBuffer.getNumSamples());
    midiBuffer.clear();

    const bool doPanicSilence = panicSilencePending.exchange(false, std::memory_order_acq_rel);
    if (doPanicSilence)
    {
        for (int ch = 1; ch <= 16; ++ch)
        {
            midiBuffer.addEvent(juce::MidiMessage::allNotesOff(ch), 0);
            midiBuffer.addEvent(juce::MidiMessage::allSoundOff(ch), 0);
            midiBuffer.addEvent(juce::MidiMessage::controllerEvent(ch, 64, 0), 0);
        }
    }

    // Auto-gate chiusura nota test/trigger singolo dopo ~180ms
    if (autoGateSamplesRemaining > 0)
    {
        autoGateSamplesRemaining -= n;
        if (autoGateSamplesRemaining <= 0)
        {
            autoGateSamplesRemaining = 0;
            midiBuffer.addEvent(juce::MidiMessage::noteOff(1, autoGateNote), 0);
        }
    }

    // Drena ring MIDI senza allocazioni
    for (;;)
    {
        const int head = midiRingHead.load(std::memory_order_acquire);
        const int tail = midiRingTail.load(std::memory_order_acquire);
        if (head == tail)
            break;

        const QueuedMidiMsg msg = midiRing[static_cast<size_t>(head)];
        midiRingHead.store((head + 1) % static_cast<int>(midiRing.size()), std::memory_order_release);

        if (msg.status == 1)
            midiBuffer.addEvent(juce::MidiMessage::noteOn(1, msg.note, static_cast<juce::uint8>(msg.velocity)), 0);
        else if (msg.status == 2)
            midiBuffer.addEvent(juce::MidiMessage::noteOff(1, msg.note), 0);
        else if (msg.status == 3)
            midiBuffer.addEvent(juce::MidiMessage::allNotesOff(1), 0);
    }

    scratchBuffer.clear(0, n);
    if (!loadedIsInstrument.load(std::memory_order_acquire))
    {
        if (scratchBuffer.getNumChannels() >= 1)
            juce::FloatVectorOperations::copy(scratchBuffer.getWritePointer(0), left, n);
        if (scratchBuffer.getNumChannels() >= 2)
            juce::FloatVectorOperations::copy(scratchBuffer.getWritePointer(1), right != nullptr ? right : left, n);
    }

    juce::AudioBuffer<float> blockView(scratchBuffer.getArrayOfWritePointers(),
                                       scratchBuffer.getNumChannels(),
                                       n);
    pluginInstance->processBlock(blockView, midiBuffer);

    if (auto* ph = getOrCreatePlayHead(this))
        ph->advanceSamples(n);

    if (doPanicSilence)
    {
        juce::FloatVectorOperations::clear(left, n);
        if (right != nullptr)
            juce::FloatVectorOperations::clear(right, n);
        return;
    }

    if (blockView.getNumChannels() >= 1)
        juce::FloatVectorOperations::copy(left, blockView.getReadPointer(0), n);
    if (right != nullptr)
    {
        if (blockView.getNumChannels() >= 2)
            juce::FloatVectorOperations::copy(right, blockView.getReadPointer(1), n);
        else if (blockView.getNumChannels() >= 1)
            juce::FloatVectorOperations::copy(right, blockView.getReadPointer(0), n);
    }
}

void Vst3BridgeProcessor::finishPluginAttach(std::unique_ptr<juce::AudioPluginInstance> inst,
                                               const ExternalPluginDescriptor& desc,
                                               const juce::String& base64State,
                                               const std::array<int, kMaxMacros>& macros,
                                               bool useRestoredMacros,
                                               const juce::String& errorMsg)
{
    if (shuttingDown.load(std::memory_order_acquire))
        return;

    if (inst == nullptr)
    {
        {
            const std::lock_guard<std::mutex> ml(metaMutex);
            statusMessage = errorMsg.isNotEmpty() ? errorMsg : ("Errore apertura '" + desc.name + "'");
        }
        bridgeState.store(PluginBridgeState::Error, std::memory_order_release);
        uiSyncDirty.store(true, std::memory_order_release);
        return;
    }

    const int reqIn  = juce::jlimit(0, 16, inst->getTotalNumInputChannels());
    const int reqOut = juce::jlimit(2, 16, inst->getTotalNumOutputChannels());
    const int reqCh  = juce::jmax(2, reqIn, reqOut);

    if (base64State.isNotEmpty())
    {
        juce::MemoryBlock stateBlock;
        if (stateBlock.fromBase64Encoding(base64State) && stateBlock.getSize() > 0)
            inst->setStateInformation(stateBlock.getData(), static_cast<int>(stateBlock.getSize()));
    }

    if (auto* ph = getOrCreatePlayHead(this))
    {
        ph->setBpm(cachedBpm.load(std::memory_order_relaxed));
        inst->setPlayHead(ph);
    }
    inst->prepareToPlay(currentSampleRate, preparedBlockSize);
    inst->addListener(this);

    juce::AudioBuffer<float> newScratch(reqCh, 2048);
    newScratch.clear();

    const bool hasEd = inst->hasEditor();
    std::unique_ptr<juce::AudioPluginInstance> oldPlugin;
    {
        const juce::SpinLock::ScopedLockType pl(processLock);
        oldPlugin = std::move(pluginInstance);
        pluginInstance = std::move(inst);
        scratchBuffer = std::move(newScratch);
        activePluginInputs = reqIn;
        activePluginOutputs = reqOut;
    }
    cachedHasEditor.store(hasEd, std::memory_order_release);

    if (oldPlugin != nullptr)
    {
        oldPlugin->removeListener(this);
        oldPlugin->setPlayHead(nullptr);
        oldPlugin->releaseResources();
        oldPlugin.reset();
    }

    {
        const std::lock_guard<std::mutex> ml(metaMutex);
        currentDesc = desc;
        cachedBase64State = base64State;
        statusMessage = desc.name + " (" + desc.vendor + ")";
    }

    if (useRestoredMacros)
    {
        for (int i = 0; i < kMaxMacros; ++i)
            macroParamIndices[static_cast<size_t>(i)].store(macros[static_cast<size_t>(i)], std::memory_order_release);
    }
    else
    {
        applyDefaultMacrosLocked();
    }
    macroCacheStale.store(true, std::memory_order_release);
    refreshMacroMetadataCacheIfNeeded();

    loadedIsInstrument.store(desc.isInstrument, std::memory_order_release);
    bridgeState.store(PluginBridgeState::Active, std::memory_order_release);
    uiSyncDirty.store(true, std::memory_order_release);
}

void Vst3BridgeProcessor::loadPluginAsync(const ExternalPluginDescriptor& desc,
                                          const juce::String& initialBase64State,
                                          const std::array<int, kMaxMacros>* restoredMacroIndices)
{
    unloadPlugin();
    if (shuttingDown.load(std::memory_order_acquire))
        return;

    bridgeState.store(PluginBridgeState::Loading, std::memory_order_release);
    {
        const std::lock_guard<std::mutex> ml(metaMutex);
        currentDesc = desc;
        statusMessage = "Caricamento " + desc.name + "...";
    }
    uiSyncDirty.store(true, std::memory_order_release);

    std::array<int, kMaxMacros> macros {};
    macros.fill(-1);
    if (restoredMacroIndices != nullptr)
        macros = *restoredMacroIndices;
    const bool useRestored = (restoredMacroIndices != nullptr);

    auto token = aliveToken;
    const uint64_t expectedGen = token->generation.fetch_add(1, std::memory_order_acq_rel) + 1;

    PluginHostManager::instance().createInstanceAsync(
        desc,
        currentSampleRate,
        preparedBlockSize,
        [this, token, expectedGen, desc, initialBase64State, macros, useRestored]
        (std::unique_ptr<juce::AudioPluginInstance> inst, const juce::String& err)
        {
            if (token->dead.load(std::memory_order_acquire) || token->generation.load(std::memory_order_acquire) != expectedGen)
                return;
            finishPluginAttach(std::move(inst), desc, initialBase64State, macros, useRestored, err);
        });
}

void Vst3BridgeProcessor::loadPluginFromIdOrPathAsync(const juce::String& pluginId,
                                                      const juce::String& pluginPath,
                                                      const juce::String& initialBase64State,
                                                      const std::array<int, kMaxMacros>* restoredMacroIndices)
{
    const juce::String query = pluginId.isNotEmpty() ? pluginId : pluginPath;
    if (query.trim().isEmpty())
    {
        unloadPlugin();
        return;
    }

    auto& host = PluginHostManager::instance();
    ExternalPluginDescriptor desc;
    if (!host.findPluginByIdOrPath(query, desc) && pluginPath.isNotEmpty())
        host.findPluginByIdOrPath(pluginPath, desc);

    if (desc.fileOrIdentifier.isEmpty() && pluginPath.isNotEmpty())
    {
        const juce::File f(pluginPath);
        juce::String scanErr;
        if (f.exists())
            host.scanSingleFile(f, desc, scanErr);
    }

    if (desc.fileOrIdentifier.isEmpty())
    {
        unloadPlugin();
        {
            const std::lock_guard<std::mutex> ml(metaMutex);
            currentDesc.identifier = pluginId;
            currentDesc.fileOrIdentifier = pluginPath;
            statusMessage = "Plugin VST3 non trovato sul sistema";
        }
        bridgeState.store(PluginBridgeState::Error, std::memory_order_release);
        uiSyncDirty.store(true, std::memory_order_release);
        return;
    }

    loadPluginAsync(desc, initialBase64State, restoredMacroIndices);
}

void Vst3BridgeProcessor::unloadPlugin()
{
    if (aliveToken != nullptr)
        aliveToken->generation.fetch_add(1, std::memory_order_acq_rel);

    {
        std::function<void()> cb;
        {
            const std::lock_guard<std::mutex> lock(unloadCbMutex);
            cb = beforeUnloadCb;
        }
        if (cb)
            cb();
    }

    std::unique_ptr<juce::AudioPluginInstance> oldPlugin;
    {
        const juce::SpinLock::ScopedLockType pl(processLock);
        oldPlugin = std::move(pluginInstance);
    }
    if (oldPlugin != nullptr)
    {
        oldPlugin->removeListener(this);
        oldPlugin->setPlayHead(nullptr);
        oldPlugin->releaseResources();
        oldPlugin.reset();
    }

    learnSlot.store(-1, std::memory_order_release);
    bridgeState.store(PluginBridgeState::Empty, std::memory_order_release);
    loadedIsInstrument.store(defaultInstrumentHint.load(std::memory_order_acquire), std::memory_order_release);
    cachedHasEditor.store(false, std::memory_order_release);

    {
        const std::lock_guard<std::mutex> ml(metaMutex);
        currentDesc = ExternalPluginDescriptor {};
        cachedBase64State.clear();
        statusMessage = "Nessun plugin VST3 selezionato";
        for (int i = 0; i < kMaxMacros; ++i)
        {
            macroParamIndices[static_cast<size_t>(i)].store(-1, std::memory_order_release);
            macroNames[static_cast<size_t>(i)] = "Macro " + juce::String(i + 1);
            macroValueTexts[static_cast<size_t>(i)].clear();
        }
    }
    uiSyncDirty.store(true, std::memory_order_release);
}

void Vst3BridgeProcessor::applyDefaultMacrosLocked()
{
    for (int i = 0; i < kMaxMacros; ++i)
        macroParamIndices[static_cast<size_t>(i)].store(-1, std::memory_order_release);

    const juce::SpinLock::ScopedLockType pl(processLock);
    if (pluginInstance == nullptr)
        return;

    const auto& params = pluginInstance->getParameters();
    int slot = 0;
    for (int p = 0; p < params.size() && slot < kMaxMacros; ++p)
    {
        auto* param = params[p];
        if (param == nullptr || !param->isAutomatable() || param->isMetaParameter())
            continue;
        macroParamIndices[static_cast<size_t>(slot)].store(p, std::memory_order_release);
        macroNormalizedValues[static_cast<size_t>(slot)].store(param->getValue(), std::memory_order_release);
        ++slot;
    }
}

void Vst3BridgeProcessor::refreshMacroMetadataCacheIfNeeded()
{
    const double nowMs = juce::Time::getMillisecondCounterHiRes();
    const double lastMs = lastMetaRefreshMs.load(std::memory_order_relaxed);
    if (lastMs > 0.0 && (nowMs - lastMs) < 100.0)
        return;
    if (!macroCacheStale.exchange(false, std::memory_order_acq_rel))
        return;
    lastMetaRefreshMs.store(nowMs, std::memory_order_relaxed);
    updateMacroMetadataCacheLocked();
}

void Vst3BridgeProcessor::updateMacroMetadataCacheLocked()
{
    std::array<juce::String, kMaxMacros> newNames;
    std::array<juce::String, kMaxMacros> newTexts;
    std::array<float, kMaxMacros> newVals {};

    {
        const juce::SpinLock::ScopedTryLockType pl(processLock);
        if (!pl.isLocked())
        {
            macroCacheStale.store(true, std::memory_order_release);
            return;
        }
        for (int i = 0; i < kMaxMacros; ++i)
        {
            newNames[static_cast<size_t>(i)] = "Macro " + juce::String(i + 1);
            newVals[static_cast<size_t>(i)] = macroNormalizedValues[static_cast<size_t>(i)].load(std::memory_order_acquire);
        }
        if (pluginInstance != nullptr)
        {
            const auto& params = pluginInstance->getParameters();
            for (int i = 0; i < kMaxMacros; ++i)
            {
                const int pIdx = macroParamIndices[static_cast<size_t>(i)].load(std::memory_order_acquire);
                if (pIdx >= 0 && pIdx < params.size() && params[pIdx] != nullptr)
                {
                    auto* p = params[pIdx];
                    newNames[static_cast<size_t>(i)] = p->getName(24);
                    newVals[static_cast<size_t>(i)] = p->getValue();
                    newTexts[static_cast<size_t>(i)] = p->getCurrentValueAsText();
                }
            }
        }
    }

    for (int i = 0; i < kMaxMacros; ++i)
        macroNormalizedValues[static_cast<size_t>(i)].store(newVals[static_cast<size_t>(i)], std::memory_order_release);

    const std::lock_guard<std::mutex> ml(metaMutex);
    macroNames = newNames;
    macroValueTexts = newTexts;
}

void Vst3BridgeProcessor::assignMacroParameter(int macroSlot, int pluginParamIndex)
{
    if (macroSlot < 0 || macroSlot >= kMaxMacros)
        return;

    macroParamIndices[static_cast<size_t>(macroSlot)].store(pluginParamIndex, std::memory_order_release);
    macroCacheStale.store(true, std::memory_order_release);
    refreshMacroMetadataCacheIfNeeded();
    uiSyncDirty.store(true, std::memory_order_release);
}

void Vst3BridgeProcessor::setLearnSlot(int macroSlot) noexcept
{
    if (macroSlot < 0 || macroSlot >= kMaxMacros)
        learnSlot.store(-1, std::memory_order_release);
    else
        learnSlot.store(macroSlot, std::memory_order_release);
}

void Vst3BridgeProcessor::audioProcessorParameterChanged(juce::AudioProcessor* /*processor*/, int parameterIndex, float newValue)
{
    if (shuttingDown.load(std::memory_order_acquire))
        return;

    const int activeLearn = learnSlot.exchange(-1, std::memory_order_acq_rel);
    if (activeLearn >= 0 && activeLearn < kMaxMacros)
    {
        macroParamIndices[static_cast<size_t>(activeLearn)].store(parameterIndex, std::memory_order_release);
        macroNormalizedValues[static_cast<size_t>(activeLearn)].store(newValue, std::memory_order_release);
        macroCacheStale.store(true, std::memory_order_release);
        uiSyncDirty.store(true, std::memory_order_release);
        return;
    }

    for (int i = 0; i < kMaxMacros; ++i)
    {
        if (macroParamIndices[static_cast<size_t>(i)].load(std::memory_order_acquire) == parameterIndex)
        {
            macroNormalizedValues[static_cast<size_t>(i)].store(newValue, std::memory_order_release);
            macroCacheStale.store(true, std::memory_order_release);
            uiSyncDirty.store(true, std::memory_order_release);
        }
    }
}

void Vst3BridgeProcessor::audioProcessorChanged(juce::AudioProcessor*, const ChangeDetails& details)
{
    if (details.parameterInfoChanged)
    {
        macroCacheStale.store(true, std::memory_order_release);
        uiSyncDirty.store(true, std::memory_order_release);
    }
}

juce::String Vst3BridgeProcessor::getStatusMessage() const
{
    const std::lock_guard<std::mutex> ml(metaMutex);
    return statusMessage;
}

juce::String Vst3BridgeProcessor::getLoadedPluginName() const
{
    const std::lock_guard<std::mutex> ml(metaMutex);
    return currentDesc.name;
}

juce::String Vst3BridgeProcessor::getLoadedPluginIdentifier() const
{
    const std::lock_guard<std::mutex> ml(metaMutex);
    return currentDesc.identifier;
}

juce::String Vst3BridgeProcessor::getLoadedPluginPath() const
{
    const std::lock_guard<std::mutex> ml(metaMutex);
    return currentDesc.fileOrIdentifier;
}

Vst3MacroUiState Vst3BridgeProcessor::getMacroUiState(int macroSlot) const
{
    Vst3MacroUiState out;
    if (macroSlot < 0 || macroSlot >= kMaxMacros)
        return out;

    const std::lock_guard<std::mutex> ml(metaMutex);
    out.paramIndex = macroParamIndices[static_cast<size_t>(macroSlot)].load(std::memory_order_acquire);
    out.paramName = macroNames[static_cast<size_t>(macroSlot)];
    out.valueNorm = macroNormalizedValues[static_cast<size_t>(macroSlot)].load(std::memory_order_acquire);
    out.valueText = macroValueTexts[static_cast<size_t>(macroSlot)];
    return out;
}

std::array<int, Vst3BridgeProcessor::kMaxMacros> Vst3BridgeProcessor::getMacroParamIndices() const
{
    std::array<int, kMaxMacros> arr {};
    for (int i = 0; i < kMaxMacros; ++i)
        arr[static_cast<size_t>(i)] = macroParamIndices[static_cast<size_t>(i)].load(std::memory_order_acquire);
    return arr;
}

std::vector<Vst3ParamChoice> Vst3BridgeProcessor::getAvailableParameters() const
{
    std::vector<Vst3ParamChoice> list;
    const juce::SpinLock::ScopedLockType pl(processLock);
    if (pluginInstance == nullptr)
        return list;

    const auto& params = pluginInstance->getParameters();
    list.reserve(static_cast<size_t>(params.size()));
    for (int i = 0; i < params.size(); ++i)
    {
        if (auto* p = params[i])
        {
            if (p->isMetaParameter())
                continue;
            list.push_back({ i, p->getName(36), p->getValue(), p->getCurrentValueAsText() });
        }
    }
    return list;
}

juce::String Vst3BridgeProcessor::captureStateBase64() const
{
    {
        const juce::SpinLock::ScopedLockType pl(processLock);
        if (pluginInstance != nullptr)
        {
            juce::MemoryBlock mb;
            pluginInstance->getStateInformation(mb);
            if (mb.getSize() > 0)
                return mb.toBase64Encoding();
        }
    }
    const std::lock_guard<std::mutex> ml(metaMutex);
    return cachedBase64State;
}

bool Vst3BridgeProcessor::hasNativeEditor() const
{
    return cachedHasEditor.load(std::memory_order_acquire);
}

void Vst3BridgeProcessor::fillStatusSnapshot(PluginBridgeState& outState,
                                             juce::String& outName,
                                             juce::String& outStatus,
                                             juce::String& outId,
                                             juce::String& outPath,
                                             bool& outIsInst,
                                             bool& outHasEd,
                                             int& outLearn,
                                             int& outMacroCount) const
{
    outState = bridgeState.load(std::memory_order_acquire);
    outIsInst = loadedIsInstrument.load(std::memory_order_acquire);
    outHasEd = cachedHasEditor.load(std::memory_order_acquire);
    outLearn = learnSlot.load(std::memory_order_acquire);
    outMacroCount = activeMacroCount.load(std::memory_order_acquire);
    const std::lock_guard<std::mutex> ml(metaMutex);
    outName = currentDesc.name;
    outStatus = statusMessage;
    outId = currentDesc.identifier;
    outPath = currentDesc.fileOrIdentifier;
}

juce::AudioProcessorEditor* Vst3BridgeProcessor::createNativeEditorIfSupported()
{
    const juce::SpinLock::ScopedLockType pl(processLock);
    if (pluginInstance != nullptr && pluginInstance->hasEditor())
        return pluginInstance->createEditorIfNeeded();
    return nullptr;
}

} // namespace mimo::dsp
