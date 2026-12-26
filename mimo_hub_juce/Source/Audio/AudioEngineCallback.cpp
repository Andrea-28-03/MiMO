#include "AudioEngine.h"
#include "Modules/Effects/ParallelLibraryModules.h"
#include "../Visual/VisualLightEngine.h"

namespace mimo::audio
{

namespace
{
struct TimelineMidiDispatchCtx
{
    std::vector<std::shared_ptr<AudioEngine::GraphNode>>* nodes = nullptr;
    const std::vector<NodeAudioRoute>* routes = nullptr;
};

bool matchesNodeOrHandAlias(const juce::String& a, const juce::String& b) noexcept
{
    return a == b ||
           (a == "hw-eye" && b == "hw-webcam") ||
           (a == "hw-webcam" && b == "hw-eye");
}

void dispatchTimelineMidiNote(void* ctx, const char* nodeId, const char* fallbackInstId, int pitch, float vel, bool isNoteOn) noexcept
{
    auto* dctx = static_cast<TimelineMidiDispatchCtx*>(ctx);
    if (dctx == nullptr || dctx->nodes == nullptr || nodeId == nullptr || nodeId[0] == '\0')
        return;

    const juce::String srcId = juce::String::fromUTF8(nodeId);
    AudioEngine::GraphNode* directNode = nullptr;
    for (auto& node : *dctx->nodes)
    {
        if (matchesNodeOrHandAlias(node->id, srcId))
        {
            directNode = node.get();
            break;
        }
    }

    if (directNode != nullptr && directNode->processor != nullptr && directNode->isInstrument)
    {
        if (isNoteOn)
        {
            directNode->timelineTriggered = true;
            directNode->processor->triggerMidiNote(pitch, vel);
        }
        else
        {
            directNode->processor->releaseMidiNote(pitch);
        }
        return;
    }

    bool dispatchedAny = false;
    auto triggerInstNode = [&](const juce::String& instId)
    {
        for (auto& target : *dctx->nodes)
        {
            if (target->id != instId || !target->isInstrument || target->processor == nullptr)
                continue;
            if (isNoteOn)
            {
                target->timelineTriggered = true;
                target->processor->triggerMidiNote(pitch, vel);
            }
            else
            {
                target->processor->releaseMidiNote(pitch);
            }
            dispatchedAny = true;
            break;
        }
    };

    if (dctx->routes != nullptr)
    {
        std::array<AudioEngine::GraphNode*, 16> dispatched {};
        size_t numDispatched = 0;

        auto triggerInstNodeUnique = [&](const juce::String& instId)
        {
            for (auto& target : *dctx->nodes)
            {
                if (target->id != instId || !target->isInstrument || target->processor == nullptr)
                    continue;
                bool dup = false;
                for (size_t i = 0; i < numDispatched; ++i)
                    if (dispatched[i] == target.get()) { dup = true; break; }
                if (dup) break;
                if (numDispatched < dispatched.size())
                    dispatched[numDispatched++] = target.get();
                if (isNoteOn)
                {
                    target->timelineTriggered = true;
                    target->processor->triggerMidiNote(pitch, vel);
                }
                else
                {
                    target->processor->releaseMidiNote(pitch);
                }
                dispatchedAny = true;
                break;
            }
        };

        for (const auto& r : *dctx->routes)
        {
            if (r.isModulation)
                continue;
            const bool fwd = matchesNodeOrHandAlias(r.sourceNodeId, srcId) &&
                             (r.targetPinId == "inst:in" || r.sourcePinId == "inst:dx" ||
                              r.sourcePinId == "inst:sx" || r.sourcePinId == "inst:out" ||
                              r.sourcePinId == "midi:out" || r.sourcePinId.startsWith("trigger:") ||
                              r.targetPinId.startsWith("trigger:") || r.targetPinId == "midi:in" ||
                              r.targetPinId == "note:in");
            const bool rev = matchesNodeOrHandAlias(r.targetNodeId, srcId) && r.sourcePinId == "inst:out";
            if (!fwd && !rev)
                continue;

            const juce::String candId = fwd ? r.targetNodeId : r.sourceNodeId;
            triggerInstNodeUnique(candId);

            // Se passa da un FX o da rockpi, instrada allo strumento a valle/monte
            for (const auto& mid : *dctx->nodes)
            {
                if (mid->id == candId && (mid->isEffect || mid->id == "rockpi"))
                {
                    for (const auto& r2 : *dctx->routes)
                    {
                        if (r2.isModulation) continue;
                        if (r2.sourceNodeId == mid->id) triggerInstNodeUnique(r2.targetNodeId);
                        if (r2.targetNodeId == mid->id && r2.sourcePinId == "inst:out") triggerInstNodeUnique(r2.sourceNodeId);
                    }
                    break;
                }
            }
        }
    }

    if (!dispatchedAny && fallbackInstId != nullptr && fallbackInstId[0] != '\0')
        triggerInstNode(juce::String::fromUTF8(fallbackInstId));

    if (!dispatchedAny && directNode != nullptr && directNode->processor != nullptr)
    {
        if (isNoteOn) directNode->processor->triggerMidiNote(pitch, vel);
        else          directNode->processor->releaseMidiNote(pitch);
    }
}
} // namespace

void AudioEngine::applyMicRealtimeStateLocked(double blockBeatStart, bool globalRecActive) noexcept
{
    float pitchCv = 0.0f, envCv = 0.0f, gate = 0.0f, trigVel = 0.0f;
    bool triggered = false;
    micBus.pullRealtimeModulation(pitchCv, envCv, gate, triggered, trigVel);

    // 1. Applica modulazioni continue da hw-mic senza contese su mutex dal thread microfono
    for (const auto& r : activeRoutes)
    {
        if (r.sourceNodeId != "hw-mic" && r.sourceNodeId != "mic")
            continue;

        if (r.isModulation)
        {
            float val = gate;
            if (r.sourcePinId == "mod:pitch" || r.sourcePinId == "cv:pitch" || r.sourcePinId == "pitch")
                val = pitchCv;
            else if (r.sourcePinId == "mod:env" || r.sourcePinId == "env")
                val = envCv;

            juce::String pKey = r.targetPinId;
            if (pKey.startsWith("param:direct."))      pKey = pKey.substring(13);
            else if (pKey.startsWith("param:"))        pKey = pKey.substring(6);
            else if (pKey.startsWith("mod:"))          pKey = pKey.substring(4);

            for (auto& target : graphNodes)
            {
                if (target->id != r.targetNodeId)
                    continue;
                if (pKey == "vol" || pKey == "volume")
                {
                    target->outputGain.store(val * 1.5f);
                    if (target->processor != nullptr) target->processor->setOutputGain(val * 1.5f);
                }
                else if (pKey == "mix" || pKey == "drywet")
                {
                    target->dryWet.store(val);
                    if (target->processor != nullptr) target->processor->setDryWet(val);
                }
                if (target->processor != nullptr)
                    target->processor->setParameter(pKey, val);
                break;
            }
        }
        else if (triggered && !r.sourcePinId.startsWith("audio:"))
        {
            for (auto& target : graphNodes)
            {
                if (target->id == r.targetNodeId && target->processor != nullptr)
                {
                    target->processor->trigger(0, trigVel);
                    if (globalRecActive && transport.isPlaying())
                    {
                        const int pitch = target->isInstrument ? 60 : 36;
                        timelineRecorder.pushMidiEventAudioThread(target->id.toRawUTF8(), pitch, trigVel, true, blockBeatStart);
                        timelineRecorder.pushMidiEventAudioThread(target->id.toRawUTF8(), pitch, 0.0f, false, blockBeatStart + 0.25);
                    }
                    break;
                }
            }
        }
    }
}

void AudioEngine::audioDeviceAboutToStart(juce::AudioIODevice* device)
{
    if (device != nullptr)
    {
        currentSampleRate = device->getCurrentSampleRate();
        resetDSP(currentSampleRate);
    }
}

void AudioEngine::audioDeviceIOCallbackWithContext(const float* const* inputChannelData,
                                                   int numInputChannels,
                                                   float* const* outputChannelData,
                                                   int numOutputChannels,
                                                   int numSamples,
                                                   const juce::AudioIODeviceCallbackContext& /*context*/)
{
    if (outputChannelData == nullptr || numOutputChannels <= 0 || numSamples <= 0) return;

    // Telemetria Ingressi Multi-Canale (In 1..4) senza allocazioni
    for (int ch = 0; ch < 4; ++ch)
    {
        float inPk = 0.0f;
        if (inputChannelData != nullptr && ch < numInputChannels && inputChannelData[ch] != nullptr)
        {
            const auto rng = juce::FloatVectorOperations::findMinAndMax(inputChannelData[ch], numSamples);
            inPk = std::max(std::abs(rng.getStart()), std::abs(rng.getEnd()));
        }
        const float prev = inputChPeaks[static_cast<size_t>(ch)].load(std::memory_order_relaxed);
        inputChPeaks[static_cast<size_t>(ch)].store(std::max(inPk, prev * 0.85f), std::memory_order_relaxed);
    }

    float* outL = outputChannelData[0];
    float* outR = (numOutputChannels > 1) ? outputChannelData[1] : nullptr;
    float* cueL = (numOutputChannels >= 4) ? outputChannelData[2] : nullptr;
    float* cueR = (numOutputChannels >= 4) ? outputChannelData[3] : nullptr;
    if (outL != nullptr) juce::FloatVectorOperations::clear(outL, numSamples);
    if (outR != nullptr) juce::FloatVectorOperations::clear(outR, numSamples);
    if (cueL != nullptr) juce::FloatVectorOperations::clear(cueL, numSamples);
    if (cueR != nullptr) juce::FloatVectorOperations::clear(cueR, numSamples);

    if (offlineRenderInProgress.load(std::memory_order_acquire))
        return;

    const int safeSamples = std::min(numSamples, 2048);
    totalSamplesProcessed.fetch_add(static_cast<uint64_t>(safeSamples), std::memory_order_relaxed);

    const bool engineHasPhysicalIn = (inputChannelData != nullptr && numInputChannels > 0);
    micBus.setPhysicalEngineInputActive(engineHasPhysicalIn);
    if (engineHasPhysicalIn)
        pushMicrophoneChannels(inputChannelData, numInputChannels, safeSamples, currentSampleRate);

    if (panicPending.exchange(false, std::memory_order_acq_rel))
    {
        {
            const std::lock_guard<std::mutex> lock(triggerMutex);
            pendingTriggers.clear();
        }
        transport.notifyPanicTriggered();
        const std::lock_guard<std::mutex> lock(graphMutex);
        TimelineMidiDispatchCtx midiDispatchCtx { &graphNodes, &activeRoutes };
        timelinePlaybackEngine.releaseAllActiveNotes(dispatchTimelineMidiNote, &midiDispatchCtx);
        for (auto& node : graphNodes)
        {
            releasePreviousMidiNotes(*node);
            node->timelineTriggered = false;
            if (node->processor != nullptr)
            {
                node->processor->allNotesOffPanic();
                if (node->processor->shouldResetOnPanic())
                    node->processor->reset(currentSampleRate);
            }
            node->heldMidiNotes.store(0, std::memory_order_release);
            node->realtimePeak.store(0.0f);
            juce::FloatVectorOperations::clear(node->bufferL.data(), static_cast<int>(node->bufferL.size()));
            juce::FloatVectorOperations::clear(node->bufferR.data(), static_cast<int>(node->bufferR.size()));
        }
        drumKit.reset(currentSampleRate);
        synthVoice.reset(currentSampleRate);
        subVoice.reset(currentSampleRate);
        tapeDelay.reset(currentSampleRate);
        reverb.reset(currentSampleRate);
        masterPeak.store(0.0f);
        return;
    }

    std::vector<TriggerEvent> triggersToProcess;
    {
        const std::lock_guard<std::mutex> lock(triggerMutex);
        triggersToProcess.swap(pendingTriggers);
    }

    const std::lock_guard<std::mutex> lock(graphMutex);

    const bool globalRecActive = transport.isRecording();
    const bool inTimelineTab = timelineTabActive.load(std::memory_order_acquire);
    const bool studioGhostNow = studioGhostActive.load(std::memory_order_acquire);
    const bool isolateCanvasInTimeline = inTimelineTab && !globalRecActive;

    const double blockBeatStart = transport.consumePendingSeekBeforeBlock();
    const double blockBpm = static_cast<double>(transport.getBpm());
    const bool transportIsPlaying = transport.isPlaying();

    if (studioSilencePending.exchange(false, std::memory_order_acq_rel))
    {
        hwMicConsumer.snapToLatest(micBus, currentSampleRate);
        vocalTrackConsumer.snapToLatest(micBus, currentSampleRate);
        windHarpConsumer.snapToLatest(micBus, currentSampleRate);
        if (!timelineRecorder.isRecordingPhysicalMic())
            timelineMicConsumer.snapToLatest(micBus, currentSampleRate);

        bool anyVocalSketchRecording = false;
        for (const auto& node : graphNodes)
        {
            if (auto* vs = dynamic_cast<dsp::VocalSketchBuddyNode*>(node->processor.get()))
            {
                const auto st = vs->getStatus();
                if (st == dsp::VocalSketchBuddyNode::Status::Recording
                    || st == dsp::VocalSketchBuddyNode::Status::Arming)
                {
                    anyVocalSketchRecording = true;
                    break;
                }
            }
        }
        if (!anyVocalSketchRecording)
            vocalSketchRawCursor = micBus.getWritePos();

        for (auto& node : graphNodes)
        {
            releasePreviousMidiNotes(*node);
            node->timelineTriggered = false;
            if (node->processor != nullptr)
            {
                node->processor->noteOff();
                if (auto* th = dynamic_cast<dsp::Theremin3DVoice*>(node->processor.get()))
                    th->setHand3D(0.5f, 0.5f, 0.5f, false);
                else if (auto* wind = dynamic_cast<dsp::WindscapeVoice*>(node->processor.get()))
                {
                    wind->setHand3D(0.5f, 0.35f, 0.0f, false);
                    wind->setHandFingers({ 0.0f, 0.0f, 0.0f, 0.0f, 0.0f }, 0.0f, 0.5f, false);
                }
                else if (auto* harp = dynamic_cast<dsp::AeolianHarpVoice*>(node->processor.get()))
                {
                    harp->setHand3D(0.5f, 0.45f, 0.0f, false);
                    harp->setHandFingers({ 0.0f, 0.0f, 0.0f, 0.0f, 0.0f }, 0.0f, 0.5f, false);
                }
                else if (auto* hybrid = dynamic_cast<dsp::EoloHybridVoice*>(node->processor.get()))
                {
                    hybrid->setHand3D(0.5f, 0.40f, 0.0f, false);
                    hybrid->setHandFingers({ 0.0f, 0.0f, 0.0f, 0.0f, 0.0f }, 0.0f, 0.5f, false);
                }
            }
            node->heldMidiNotes.store(0, std::memory_order_release);
            node->realtimePeak.store(0.0f);
        }
    }

    if (!isolateCanvasInTimeline)
        applyMicRealtimeStateLocked(blockBeatStart, globalRecActive);

    // 1b. Distribuzione audio microfono indipendente per ogni consumatore (zero doppio svuotamento, zero drift!)
    {
        bool hasVocalSketch = false;
        bool vocalSketchActive = false;
        bool hasVocalTrack = false;
        bool hasWindHarp = false;
        for (const auto& n : graphNodes)
        {
            if (auto* vs = dynamic_cast<dsp::VocalSketchBuddyNode*>(n->processor.get()))
            {
                hasVocalSketch = true;
                const auto st = vs->getStatus();
                if (st == dsp::VocalSketchBuddyNode::Status::Recording
                    || st == dsp::VocalSketchBuddyNode::Status::Arming)
                    vocalSketchActive = true;
            }
            else if (dynamic_cast<dsp::VocalAudioTrackNode*>(n->processor.get()) != nullptr)
                hasVocalTrack = true;
            else if (dynamic_cast<dsp::WindscapeVoice*>(n->processor.get()) != nullptr
                  || dynamic_cast<dsp::AeolianHarpVoice*>(n->processor.get()) != nullptr
                  || dynamic_cast<dsp::EoloHybridVoice*>(n->processor.get()) != nullptr)
                hasWindHarp = true;
        }

        // VocalSketch riceve campioni RAW nativi (zero warping per pitch/beatbox/playback fedele)
        if (hasVocalSketch && (!isolateCanvasInTimeline || vocalSketchActive))
        {
            double micSrcSr = 48000.0;
            std::array<float, 2048> rawChunk {};
            int safetyLoops = 0;
            while (safetyLoops++ < 32)
            {
                const int nRead = micBus.readRaw(vocalSketchRawCursor, rawChunk.data(), static_cast<int>(rawChunk.size()), micSrcSr);
                if (nRead <= 0)
                    break;
                for (const auto& n : graphNodes)
                    if (auto* vs = dynamic_cast<dsp::VocalSketchBuddyNode*>(n->processor.get()))
                        vs->pushMicBlock(rawChunk.data(), nRead, micSrcSr);
            }
        }
        else
        {
            vocalSketchRawCursor = micBus.getWritePos();
        }

        // TimelineRecorder quando usa MicWorker (se engineHasPhysicalIn usa inputChannelData stereo piu' sotto)
        if (!engineHasPhysicalIn && timelineRecorder.isRecordingPhysicalMic())
        {
            std::array<float, 2048> resampTl {};
            timelineMicConsumer.readResampled(micBus, resampTl.data(), safeSamples, currentSampleRate);
            timelineRecorder.pushAudioBlock(resampTl.data(), resampTl.data(), safeSamples, currentSampleRate);
        }
        else if (!timelineRecorder.isRecordingPhysicalMic())
        {
            timelineMicConsumer.snapToLatest(micBus, currentSampleRate);
        }

        // VocalAudioTrackNode (sempre risamplato esattamente a currentSampleRate)
        if (!isolateCanvasInTimeline && hasVocalTrack)
        {
            std::array<float, 2048> resampVt {};
            vocalTrackConsumer.readResampled(micBus, resampVt.data(), safeSamples, currentSampleRate);
            for (const auto& n : graphNodes)
                if (auto* vt = dynamic_cast<dsp::VocalAudioTrackNode*>(n->processor.get()))
                    vt->feedAudioInput(resampVt.data(), resampVt.data(), safeSamples);
        }
        else
        {
            vocalTrackConsumer.snapToLatest(micBus, currentSampleRate);
        }

        // Windscape / AeolianHarp / EoloHybrid (risamplato a currentSampleRate)
        if (!isolateCanvasInTimeline && hasWindHarp)
        {
            std::array<float, 2048> resampWind {};
            windHarpConsumer.readResampled(micBus, resampWind.data(), safeSamples, currentSampleRate);
            for (const auto& n : graphNodes)
            {
                if (auto* wind = dynamic_cast<dsp::WindscapeVoice*>(n->processor.get()))
                    wind->pushMicBlock(resampWind.data(), safeSamples);
                else if (auto* harp = dynamic_cast<dsp::AeolianHarpVoice*>(n->processor.get()))
                    harp->pushMicBlock(resampWind.data(), safeSamples);
                else if (auto* hybrid = dynamic_cast<dsp::EoloHybridVoice*>(n->processor.get()))
                    hybrid->pushMicBlock(resampWind.data(), safeSamples);
            }
        }
        else
        {
            windHarpConsumer.snapToLatest(micBus, currentSampleRate);
        }
    }

    {
        const bool playDirty = transport.pullPlayStateDirty();
        const bool rewDirty  = transport.pullRewindRequested();
        const bool bpmDirty  = transport.pullBpmOrKeyDirty();
        const bool seekDirty = transport.pullSeekDirty();
        if (playDirty || rewDirty || bpmDirty)
            applyAmbientSyncLocked(playDirty, rewDirty, bpmDirty);

        const bool shouldAlignPhase = seekDirty
                                   || (playDirty && transportIsPlaying)
                                   || (studioGhostNow && !prevStudioGhostActive)
                                   || (!inTimelineTab && prevInTimelineTab && (studioGhostNow || transportIsPlaying));
        if (shouldAlignPhase && !isolateCanvasInTimeline)
            syncAllSequencersToBeatLocked(blockBeatStart, static_cast<float>(blockBpm), studioGhostNow);
    }

    for (const auto& ev : triggersToProcess)
    {
        if (isolateCanvasInTimeline && !ev.fromTimeline)
            continue;
        if (ev.targetNodeId.startsWithIgnoreCase("vis-") && !ev.isNoteOff)
        {
            mimo::visual::VisualLightEngine::instance().pushNodeTrigger(ev.targetNodeId, ev.velocity);
            continue;
        }
        for (auto& node : graphNodes)
        {
            if (node->id == ev.targetNodeId && node->processor != nullptr)
            {
                if (ev.fromTimeline && !ev.isNoteOff)
                    node->timelineTriggered = true;
                if (ev.midiNote >= 0)
                {
                    if (ev.isNoteOff) node->processor->releaseMidiNote(ev.midiNote);
                    else              node->processor->triggerMidiNote(ev.midiNote, ev.velocity);
                }
                else
                {
                    node->processor->trigger(ev.subVoice, ev.velocity);
                }
                break;
            }
        }
    }

    // 2. Rendering degli Strumenti
    const int curBarForRec = transport.getSnapshot().currentBar;
    const bool allowTimelinePlay = inTimelineTab || studioGhostNow;
    const bool timelinePlaybackActive = transportIsPlaying && allowTimelinePlay;
    const bool suppressLiveSequencers = isolateCanvasInTimeline;
    const double blockBeatsLen = ((blockBpm / 60.0) / std::max(8000.0, currentSampleRate)) * static_cast<double>(safeSamples);

    const float* recInL = (inputChannelData != nullptr && numInputChannels > 0) ? inputChannelData[0] : nullptr;
    const float* recInR = (inputChannelData != nullptr && numInputChannels > 1) ? inputChannelData[1] : recInL;
    if (recInL != nullptr && timelineRecorder.isRecordingPhysicalMic())
        timelineRecorder.pushAudioBlock(recInL, recInR, safeSamples, currentSampleRate);

    // Trigger note MIDI della Timeline sullo stesso blocco prima del rendering DSP (solo in TIMELINE o con Ghost attivo)
    TimelineMidiDispatchCtx midiDispatchCtx { &graphNodes, &activeRoutes };
    const auto trLoopSnap = transport.getSnapshot();
    const double loopWrapStartBeat = static_cast<double>(std::max(0, trLoopSnap.loopStartBar - 1) * std::max(1, trLoopSnap.timeSigNum));
    const bool didWrap = prevBlockLoopWrapped;
    prevBlockLoopWrapped = false;
    timelinePlaybackEngine.processMidiWindow(blockBeatStart, blockBeatStart + blockBeatsLen,
                                             timelinePlaybackActive, didWrap, loopWrapStartBeat,
                                             dispatchTimelineMidiNote, &midiDispatchCtx);

    constexpr size_t kMaxTrackedNodes = 512;
    std::array<bool, kMaxTrackedNodes> instSummedIntoHw {};
    std::array<bool, mimo::audio::TimelinePlaybackEngine::kMaxTrackedAudioClips> timelineAudioConsumed {};
    auto hasOutgoingAudioRoute = [&](const juce::String& nid) noexcept -> bool
    {
        for (const auto& r : activeRoutes)
            if (r.sourceNodeId == nid && isAudioCableRoute(r))
                return true;
        return false;
    };

    for (auto& node : graphNodes)
    {
        if (node->isInstrument && node->processor != nullptr)
        {
            node->processor->setSequencerClockSuppressed(suppressLiveSequencers);
            juce::FloatVectorOperations::clear(node->bufferL.data(), safeSamples);
            juce::FloatVectorOperations::clear(node->bufferR.data(), safeSamples);

            if (isolateCanvasInTimeline && !node->isTimelineTrackMember && !node->timelineTriggered)
            {
                node->realtimePeak.store(0.0f);
                continue;
            }

            if (auto* vt = dynamic_cast<dsp::VocalAudioTrackNode*>(node->processor.get()))
            {
                vt->setGlobalRecording(globalRecActive, curBarForRec);
            }
            node->processor->processNode(node->bufferL.data(), node->bufferR.data(), safeSamples, false);
            if (hasOutgoingAudioRoute(node->id))
                timelinePlaybackEngine.processAudioForNode(node->id.toRawUTF8(), node->bufferL.data(), node->bufferR.data(),
                                                           safeSamples, currentSampleRate, blockBpm, blockBeatStart,
                                                           timelinePlaybackActive, timelineAudioConsumed.data(), timelineAudioConsumed.size());
            if (node->subGraphDsp != nullptr && node->subGraphDsp->hasActiveBlocks() && !node->isBypassed.load())
                node->subGraphDsp->processBlock(node->bufferL.data(), node->bufferR.data(), safeSamples);
            node->realtimePeak.store(node->processor->getPeakLevel());
        }
    }

    // 2b. Pass 1: Clock Master & Song Director prima dei sequencer per sincronismo sample-accurate sullo stesso blocco
    for (auto& node : graphNodes)
    {
        if (!node->isUtility || node->processor == nullptr)
            continue;

        node->processor->setSequencerClockSuppressed(suppressLiveSequencers);
        if (suppressLiveSequencers)
        {
            juce::FloatVectorOperations::clear(node->bufferL.data(), safeSamples);
            juce::FloatVectorOperations::clear(node->bufferR.data(), safeSamples);
            node->realtimePeak.store(0.0f);
            releasePreviousMidiNotes(*node);
            continue;
        }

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
        else if (auto* styleDir = dynamic_cast<dsp::BuddyStyleDirectorNode*>(node->processor.get()))
        {
            juce::FloatVectorOperations::clear(node->bufferL.data(), safeSamples);
            juce::FloatVectorOperations::clear(node->bufferR.data(), safeSamples);
            node->processor->processNode(node->bufferL.data(), node->bufferR.data(), safeSamples, true);

            float sBpm = 120.0f;
            if (styleDir->pullBpmSyncDirty(sBpm))
                propagateBpmSyncLocked(node->id, sBpm);
            int sSteps = 16;
            if (styleDir->pullStepsSyncDirty(sSteps))
            {
                for (const auto& r : activeRoutes)
                {
                    if (r.sourceNodeId == node->id && r.sourcePinId == "sync:steps")
                    {
                        for (auto& targetN : graphNodes)
                            if (targetN->id == r.targetNodeId && targetN->processor != nullptr)
                                targetN->processor->setSteps(sSteps);
                    }
                }
            }
            int cRoot = 0, cType = 0;
            if (styleDir->pullChordSyncDirty(cRoot, cType))
                propagateChordSyncLocked(node->id, cRoot, cType);
            dsp::styles::StyleContextSnapshot styleSnap;
            if (styleDir->pullStyleSyncDirty(styleSnap))
                propagateStyleSyncLocked(node->id, styleSnap);
        }
    }

    // Costruisci StyleContext ambientale (priorita' allo Style Director sul Canvas, altrimenti GlobalTransport)
    dsp::styles::StyleContextSnapshot ambientStyleCtx;
    bool foundDirectorForAmbient = false;
    for (auto& node : graphNodes)
    {
        if (auto* sd = dynamic_cast<dsp::BuddyStyleDirectorNode*>(node->processor.get()))
        {
            ambientStyleCtx = sd->getStyleContextSnapshot();
            foundDirectorForAmbient = true;
            break;
        }
    }
    if (!foundDirectorForAmbient)
    {
        ambientStyleCtx.bpm = blockBpm;
        ambientStyleCtx.timeSigNum = transport.getTimeSigNum();
        ambientStyleCtx.keyRoot = transport.getProjectKeyRoot();
        ambientStyleCtx.scaleIdx = juce::jlimit(0, dsp::theory::kNumScales - 1, transport.getProjectScaleIdx());
        ambientStyleCtx.chordRoot = ambientStyleCtx.keyRoot;
        ambientStyleCtx.chordType = GlobalTransport::mapScaleIdxToChordType(ambientStyleCtx.scaleIdx);
        ambientStyleCtx.nextChordRoot = (ambientStyleCtx.keyRoot + 7) % 12;
        ambientStyleCtx.nextChordType = 2;
        const int bar0 = static_cast<int>(std::floor(std::max(0.0, blockBeatStart) / static_cast<double>(std::max(1, ambientStyleCtx.timeSigNum))));
        ambientStyleCtx.barInPhrase = bar0 % 4;
        ambientStyleCtx.phraseBars = 4;
        ambientStyleCtx.revision = static_cast<uint32_t>(bar0 + 1);
    }

    // 2c-pre. Rendering dei rimanenti Nodi di Utilità, Armonia & Modulatori CV
    for (auto& node : graphNodes)
    {
        if (node->isUtility && node->processor != nullptr)
        {
            if (dynamic_cast<dsp::ClockedMasterNode*>(node->processor.get()) != nullptr ||
                dynamic_cast<dsp::PhraseDirectorNode*>(node->processor.get()) != nullptr ||
                dynamic_cast<dsp::BuddyStyleDirectorNode*>(node->processor.get()) != nullptr)
                continue;

            if (node->processor->isStyleFollower() && !hasIncomingPinRouteLocked(node->id, "sync:style"))
                node->processor->setStyleContext(ambientStyleCtx);

            juce::FloatVectorOperations::clear(node->bufferL.data(), safeSamples);
            juce::FloatVectorOperations::clear(node->bufferR.data(), safeSamples);

            node->processor->setSequencerClockSuppressed(suppressLiveSequencers);
            if (suppressLiveSequencers)
            {
                node->realtimePeak.store(0.0f);
                releasePreviousMidiNotes(*node);
                if (auto* bp = dynamic_cast<dsp::BuddyBandPlayerBase*>(node->processor.get()))
                {
                    if (bp->hasSentActiveNotes())
                    {
                        bp->allNotesOffPanic();
                        int mNote = 60;
                        float mVel = 0.0f;
                        bool mOn = false;
                        while (bp->pullPendingMidiEvent(mNote, mVel, mOn))
                            dispatchSingleMidiEventToTargets(*node, mNote, mVel, mOn);
                    }
                }
                continue;
            }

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

            if (auto* bp = dynamic_cast<dsp::BuddyBandPlayerBase*>(node->processor.get()))
            {
                if ((!transportIsPlaying || node->isBypassed.load(std::memory_order_relaxed)) && bp->hasSentActiveNotes())
                    bp->allNotesOffPanic();
            }

            const bool recOwnMidi = globalRecActive && transportIsPlaying && hasOutgoingAudioRoute(node->id);
            auto recordOwnMidiHit = [&](int pitch, float vel) noexcept
            {
                if (!recOwnMidi) return;
                timelineRecorder.pushMidiEventAudioThread(node->id.toRawUTF8(), pitch, vel, true, blockBeatStart);
                timelineRecorder.pushMidiEventAudioThread(node->id.toRawUTF8(), pitch, 0.0f, false, blockBeatStart + 0.25);
            };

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
                    recordOwnMidiHit(midiNote, 0.90f);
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
                    recordOwnMidiHit(midiNote, 0.88f);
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
                    for (int k = 0; k < 4; ++k)
                        if (chordNotes[k] > 0) recordOwnMidiHit(chordNotes[k], 0.85f);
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
                if (bpmNode->pullBarTrigger())
                    dispatchTriggerPin(node->id, "trigger:bar", 0, 0.95f);
            }
            else if (auto* drummer = dynamic_cast<dsp::BuddyDrummerNode*>(node->processor.get()))
            {
                static const char* kPins[5] = { "trigger:kick", "trigger:snare", "trigger:clap", "trigger:hat", "trigger:perc" };
                static constexpr int kVoices[5] = { 0, 1, 4, 2, 3 };
                for (int t = 0; t < 5; ++t)
                {
                    float vel = 0.85f;
                    if (drummer->pullTrackHit(t, vel))
                        dispatchTriggerPin(node->id, kPins[t], kVoices[t], vel);
                }
                int mNote = 36;
                float mVel = 0.0f;
                bool mOn = true;
                while (drummer->pullPendingMidiEvent(mNote, mVel, mOn))
                {
                    dispatchSingleMidiEventToTargets(*node, mNote, mVel, mOn);
                    if (mOn) recordOwnMidiHit(mNote, mVel);
                }
            }
            else if (auto* bassist = dynamic_cast<dsp::BuddyBassistNode*>(node->processor.get()))
            {
                int mNote = 36;
                float mVel = 0.0f;
                bool mOn = true;
                while (bassist->pullPendingMidiEvent(mNote, mVel, mOn))
                {
                    dispatchSingleMidiEventToTargets(*node, mNote, mVel, mOn);
                    if (mOn)
                    {
                        dispatchTriggerPin(node->id, "trigger:out", 0, mVel, bassist->getModulationValue("mod:pitch"));
                        recordOwnMidiHit(mNote, mVel);
                    }
                }
            }
            else if (auto* piano = dynamic_cast<dsp::BuddyPianoNode*>(node->processor.get()))
            {
                int mNote = 60;
                float mVel = 0.0f;
                bool mOn = true;
                while (piano->pullPendingMidiEvent(mNote, mVel, mOn))
                {
                    dispatchSingleMidiEventToTargets(*node, mNote, mVel, mOn);
                    if (mOn) recordOwnMidiHit(mNote, mVel);
                }
            }
            else if (auto* guitar = dynamic_cast<dsp::BuddyGuitaristNode*>(node->processor.get()))
            {
                int mNote = 52;
                float mVel = 0.0f;
                bool mOn = true;
                while (guitar->pullPendingMidiEvent(mNote, mVel, mOn))
                {
                    dispatchSingleMidiEventToTargets(*node, mNote, mVel, mOn);
                    if (mOn) recordOwnMidiHit(mNote, mVel);
                }
            }
            else if (auto* melody = dynamic_cast<dsp::BuddyMelodistNode*>(node->processor.get()))
            {
                int mNote = 64;
                float mVel = 0.0f;
                bool mOn = true;
                while (melody->pullPendingMidiEvent(mNote, mVel, mOn))
                {
                    dispatchSingleMidiEventToTargets(*node, mNote, mVel, mOn);
                    if (mOn)
                    {
                        dispatchTriggerPin(node->id, "trigger:out", 0, mVel, melody->getModulationValue("mod:pitch"));
                        recordOwnMidiHit(mNote, mVel);
                    }
                }
            }
            else if (auto* cs = dynamic_cast<dsp::CircleSequencerNode*>(node->processor.get()))
            {
                const int numRings = cs->getActiveRings();
                for (int r = 0; r < numRings; ++r)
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
                static const int trkMidiPitches[] = { 36, 38, 39, 42 };
                for (int t = 0; t < 4; ++t)
                {
                    float trkVel = 0.92f;
                    if (ds->pullTrackTriggerVel(t, trkVel))
                    {
                        dispatchTriggerPin(node->id, trkPins[t], trkVoices[t], trkVel);
                        recordOwnMidiHit(trkMidiPitches[t], trkVel);
                    }
                }
            }
            else if (auto* euc = dynamic_cast<dsp::EuclideanTriggerNode*>(node->processor.get()))
            {
                if (euc->pullTrigger())
                    dispatchTriggerPin(node->id, "trigger:out", 0, 0.92f);
            }
            else if (auto* tr = dynamic_cast<dsp::TriggerRouterNode*>(node->processor.get()))
            {
                for (int o = 0; o < 4; ++o)
                {
                    float ov = 0.90f;
                    if (tr->pullOutTrigger(o, ov))
                        dispatchTriggerPin(node->id, "trigger:" + juce::String(o + 1), 0, ov);
                }
            }
            else if (auto* tb = dynamic_cast<dsp::TriggerButtonNode*>(node->processor.get()))
            {
                float tv = 1.0f;
                if (tb->pullTrigger(tv))
                    dispatchTriggerPin(node->id, "trigger:out", 0, tv);
            }
            else if (auto* pr = dynamic_cast<dsp::PianoRollNode*>(node->processor.get()))
            {
                int polyNotes[dsp::PianoRollNode::kMaxPolyOut] {};
                float polyVels[dsp::PianoRollNode::kMaxPolyOut] {};
                int polyCount = 0;
                if (pr->pullPolyTrigger(polyNotes, polyVels, polyCount, dsp::PianoRollNode::kMaxPolyOut) && polyCount > 0)
                {
                    const float pitchCv = pr->getCurrentPitchCv();
                    sendMidiNotesToTargets(*node, polyNotes, polyCount, polyVels[0]);
                    dispatchTriggerPin(node->id, "trigger:out", 0, polyVels[0], pitchCv);
                    for (int k = 0; k < polyCount; ++k)
                        recordOwnMidiHit(polyNotes[k], polyVels[k]);
                }
                else if (!pr->isGateActive() && node->lastSentMidiCount > 0)
                {
                    releasePreviousMidiNotes(*node);
                }
            }
            else if (auto* grids = dynamic_cast<dsp::GridsDrummerNode*>(node->processor.get()))
            {
                if (grids->pullKickTrigger())  { dispatchTriggerPin(node->id, "trigger:bd", 0, 0.95f); recordOwnMidiHit(36, 0.95f); }
                if (grids->pullSnareTrigger()) { dispatchTriggerPin(node->id, "trigger:sd", 1, 0.92f); recordOwnMidiHit(38, 0.92f); }
                if (grids->pullHatTrigger())   { dispatchTriggerPin(node->id, "trigger:hh", 2, 0.85f); recordOwnMidiHit(42, 0.85f); }
            }
            else if (auto* marbles = dynamic_cast<dsp::MarblesMelodyNode*>(node->processor.get()))
            {
                if (marbles->pullNoteTrigger())
                {
                    const int midiNote = marbles->getCurrentMidiNote();
                    const float pitchCv = marbles->getPitchCV();
                    sendMidiNotesToTargets(*node, &midiNote, 1, 0.90f);
                    dispatchTriggerPin(node->id, "trigger:out", 0, 0.90f, pitchCv);
                    recordOwnMidiHit(midiNote, 0.90f);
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
                    recordOwnMidiHit(midiNote, 0.90f);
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
                    propagateChordSyncLocked(node->id, parsi->getActiveChordRoot(), parsi->getActiveChordType());
                    for (int k = 0; k < 4; ++k)
                        if (chordNotes[k] > 0) recordOwnMidiHit(chordNotes[k], 0.85f);
                }
            }
            else if (auto* vs = dynamic_cast<dsp::VocalSketchBuddyNode*>(node->processor.get()))
            {
                juce::FloatVectorOperations::clear(node->bufferL.data(), safeSamples);
                juce::FloatVectorOperations::clear(node->bufferR.data(), safeSamples);
                vs->processBlock(node->bufferL.data(), node->bufferR.data(), safeSamples);

                if (vs->isAuditionAudioActive())
                {
                    if (outL != nullptr) juce::FloatVectorOperations::add(outL, node->bufferL.data(), safeSamples);
                    if (outR != nullptr) juce::FloatVectorOperations::add(outR, node->bufferR.data(), safeSamples);
                }

                int midiNote = -1;
                float vel = 0.0f;
                if (vs->pullMidiNote(midiNote, vel))
                    sendMidiNotesToTargets(*node, &midiNote, 1, vel);

                if (vs->pullDrumTrigger(0)) dispatchTriggerPin(node->id, "trigger:kick", 0, 0.95f);
                if (vs->pullDrumTrigger(1)) dispatchTriggerPin(node->id, "trigger:snare", 1, 0.90f);
                if (vs->pullDrumTrigger(2)) dispatchTriggerPin(node->id, "trigger:clap", 4, 0.88f);
                if (vs->pullDrumTrigger(3)) dispatchTriggerPin(node->id, "trigger:hat", 2, 0.85f);
                if (vs->pullDrumTrigger(4)) dispatchTriggerPin(node->id, "trigger:perc", 3, 0.85f);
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
            else if (auto* midiDeck = dynamic_cast<dsp::MidiGroovePlayerNode*>(node->processor.get()))
            {
                juce::FloatVectorOperations::clear(node->bufferL.data(), safeSamples);
                juce::FloatVectorOperations::clear(node->bufferR.data(), safeSamples);
                node->processor->processNode(node->bufferL.data(), node->bufferR.data(), safeSamples, false);

                int deckNote = 60;
                if (midiDeck->pullStepTrigger(deckNote))
                {
                    const float pitchCv = midiDeck->getModulationValue("mod:out");
                    sendMidiNotesToTargets(*node, &deckNote, 1, 0.88f);
                    dispatchTriggerPin(node->id, "trigger:out", 0, 0.88f, pitchCv);
                    recordOwnMidiHit(deckNote, 0.88f);
                }
                else if (!transportIsPlaying && node->lastSentMidiCount > 0)
                {
                    releasePreviousMidiNotes(*node);
                }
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
        if (hw->isBypassed.load()) continue;

        if (!isolateCanvasInTimeline && (hw->id == "hw-mic" || hw->id == "mic"))
        {
            hwMicConsumer.readResampled(micBus, hw->bufferL.data(), safeSamples, currentSampleRate);
            std::copy_n(hw->bufferL.data(), safeSamples, hw->bufferR.data());
        }
        else if (hw->id == "hw-mic" || hw->id == "mic")
        {
            hwMicConsumer.snapToLatest(micBus, currentSampleRate);
        }

        if (!isolateCanvasInTimeline)
        {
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
        } // end if (!isolateCanvasInTimeline) StepSequencerNode

        bool anyInstSummedIntoHw = false;
        for (size_t instIdx = 0; instIdx < graphNodes.size(); ++instIdx)
        {
            auto& inst = graphNodes[instIdx];
            if (!inst->isInstrument) continue;
            const bool instHasOwnAudioOut = hasOutgoingAudioRoute(inst->id);
            bool isDirect = false;
            for (const auto& r : activeRoutes)
            {
                const bool linkPin = (r.targetPinId == "inst:in" || r.sourcePinId == "inst:out" ||
                                      r.sourcePinId == "inst:dx" || r.sourcePinId == "inst:sx");
                const bool midiFallbackPin = !instHasOwnAudioOut &&
                                             (r.targetPinId == "midi:in" || r.targetPinId == "note:in" || r.targetPinId.startsWith("trigger:"));
                if ((matchesNodeOrHandAlias(r.sourceNodeId, hw->id) && r.targetNodeId == inst->id && (linkPin || midiFallbackPin)) ||
                    (r.sourceNodeId == inst->id && matchesNodeOrHandAlias(r.targetNodeId, hw->id) && r.sourcePinId == "inst:out"))
                {
                    isDirect = true;
                    break;
                }
            }

            if (isDirect)
            {
                juce::FloatVectorOperations::add(hw->bufferL.data(), inst->bufferL.data(), safeSamples);
                juce::FloatVectorOperations::add(hw->bufferR.data(), inst->bufferR.data(), safeSamples);
                anyInstSummedIntoHw = true;
                if (instIdx < kMaxTrackedNodes) instSummedIntoHw[instIdx] = true;
                continue;
            }

            for (auto& fx : graphNodes)
            {
                if (!fx->isEffect || fx->processor == nullptr) continue;
                bool toHw = false, toInst = false;
                for (const auto& r : activeRoutes)
                {
                    if (!isAudioCableRoute(r)) continue;
                    if ((matchesNodeOrHandAlias(r.sourceNodeId, hw->id) && r.targetNodeId == fx->id) ||
                        (r.sourceNodeId == fx->id && matchesNodeOrHandAlias(r.targetNodeId, hw->id))) toHw = true;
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
                    anyInstSummedIntoHw = true;
                    if (instIdx < kMaxTrackedNodes) instSummedIntoHw[instIdx] = true;
                    break;
                }
            }
        }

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
            if (anyInstSummedIntoHw)
            {
                const float pkL = juce::FloatVectorOperations::findMaximum(hw->bufferL.data(), safeSamples);
                const float pkR = juce::FloatVectorOperations::findMaximum(hw->bufferR.data(), safeSamples);
                hw->realtimePeak.store(std::max(std::abs(pkL), std::abs(pkR)));
            }
            else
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
        if (hasOutgoingAudioRoute(hw->id))
            timelinePlaybackEngine.processAudioForNode(hw->id.toRawUTF8(), hw->bufferL.data(), hw->bufferR.data(),
                                                       safeSamples, currentSampleRate, blockBpm, blockBeatStart,
                                                       timelinePlaybackActive, timelineAudioConsumed.data(), timelineAudioConsumed.size());
    }

    // 2d. Routing Audio Selettivo per Blocco su Phrase-Seq Song Director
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
    auto isAudioUtilityNode = [](const GraphNode* n) -> bool {
        return n != nullptr && n->processor != nullptr
            && (dynamic_cast<dsp::TapeLooperProcessor*>(n->processor.get()) != nullptr
                || dynamic_cast<dsp::EnvelopeFollower*>(n->processor.get()) != nullptr);
    };

    auto runEffectTopoPhase = [&](bool allowRockPi, bool allowMixer, bool forceCycles) {
        const size_t nCount = graphNodes.size();
        for (size_t iter = 0; iter < nCount; ++iter)
        {
            bool anyProcessed = false;
            for (size_t i = 0; i < nCount; ++i)
            {
                auto& node = graphNodes[i];
                const bool isFxOrAudioUtil = node->isEffect || isAudioUtilityNode(node.get());
                if (!isFxOrAudioUtil || node->processor == nullptr)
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
                                const bool srcFxOrAudioUtil = src->isEffect || isAudioUtilityNode(src);
                                if (!forceCycles && srcFxOrAudioUtil && (sIdx >= kMaxFxTrack || !fxProcessed[sIdx]))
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

                const bool hasScBuf = (node->subBuffersL[0].size() >= static_cast<size_t>(safeSamples)
                                       && node->subBuffersR[0].size() >= static_cast<size_t>(safeSamples));
                if (hasScBuf)
                {
                    juce::FloatVectorOperations::clear(node->subBuffersL[0].data(), safeSamples);
                    juce::FloatVectorOperations::clear(node->subBuffersR[0].data(), safeSamples);
                }
                bool hasScSignal = false;

                for (const auto& r : activeRoutes)
                {
                    if (r.targetNodeId == node->id && isAudioCableRoute(r))
                    {
                        const bool isAuxPin = (r.targetPinId == "audio:sidechain" || r.targetPinId == "audio:ref");
                        for (auto& src : graphNodes)
                        {
                            if (src->id == r.sourceNodeId)
                            {
                                if (isAuxPin)
                                {
                                    if (hasScBuf)
                                    {
                                        juce::FloatVectorOperations::add(node->subBuffersL[0].data(), getRouteBufferL(*src, r.sourcePinId), safeSamples);
                                        juce::FloatVectorOperations::add(node->subBuffersR[0].data(), getRouteBufferR(*src, r.sourcePinId), safeSamples);
                                        hasScSignal = true;
                                    }
                                }
                                else
                                {
                                    juce::FloatVectorOperations::add(node->bufferL.data(), getRouteBufferL(*src, r.sourcePinId), safeSamples);
                                    juce::FloatVectorOperations::add(node->bufferR.data(), getRouteBufferR(*src, r.sourcePinId), safeSamples);
                                }
                            }
                        }
                    }
                }

                if (!hasScSignal && hasScBuf)
                {
                    char refIdBuf[64] {};
                    node->processor->getReferenceNodeId(refIdBuf, sizeof(refIdBuf));
                    if (refIdBuf[0] != '\0')
                    {
                        for (auto& src : graphNodes)
                        {
                            if (src->id == refIdBuf && src->id != node->id)
                            {
                                juce::FloatVectorOperations::copy(node->subBuffersL[0].data(), src->bufferL.data(), safeSamples);
                                juce::FloatVectorOperations::copy(node->subBuffersR[0].data(), src->bufferR.data(), safeSamples);
                                hasScSignal = true;
                                break;
                            }
                        }
                    }
                }

                node->processor->setSidechainBlock(hasScSignal ? node->subBuffersL[0].data() : nullptr,
                                                   hasScSignal ? node->subBuffersR[0].data() : nullptr,
                                                   safeSamples, hasScSignal);
                const bool isInPlaceAudioUtil = isAudioUtilityNode(node.get());
                node->processor->processNode(node->bufferL.data(), node->bufferR.data(), safeSamples, !isInPlaceAudioUtil);
                node->realtimePeak.store(node->processor->getPeakLevel());
                if (i < kMaxFxTrack) fxProcessed[i] = true;
                anyProcessed = true;
            }
            if (!anyProcessed)
                break;
        }
    };

    runEffectTopoPhase(false, false, false);

    // 3a. Somma degli ingressi audio verso MiMO Core ('rockpi')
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

    runEffectTopoPhase(true, true, false);
    runEffectTopoPhase(true, true, true);

    // M1: Tap audio lock-free diretto dal nodo/FX/SongMixer selezionato
    if (timelineRecorder.isAudioWriteActive() && !timelineRecorder.isRecordingPhysicalMic())
    {
        const char* tapId = timelineRecorder.getAudioTapNodeId();
        if (tapId != nullptr && tapId[0] != '\0')
        {
            for (auto& gn : graphNodes)
            {
                if (gn->id == tapId)
                {
                    timelineRecorder.pushAudioBlock(gn->bufferL.data(), gn->bufferR.data(), safeSamples, currentSampleRate);
                    break;
                }
            }
        }
    }

    // 4. Somma al Master Bus (P.1)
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
                if (isAudioCableRoute(r) && r.sourceNodeId == srcId)
                    return true;
            return false;
        };

        auto isReachableFromMixer = [&](const juce::String& targetId) -> bool {
            for (const auto& r : activeRoutes)
                if (isAudioCableRoute(r) && r.targetNodeId == targetId)
                    for (const auto& m : graphNodes)
                        if (m->id == r.sourceNodeId && isMixerNode(m.get()))
                            return true;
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
            else if ((node->isEffect || dynamic_cast<dsp::TapeLooperProcessor*>(node->processor.get()) != nullptr) && !hasOutgoingAudio(node->id))
            {
                bool postMixer = isReachableFromMixer(node->id);
                if (!postMixer)
                {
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

    // Fallback per strumenti triggered dalla Timeline privi di cavo audio:out e non assorbiti da moduli Hardware
    for (size_t i = 0; i < graphNodes.size(); ++i)
    {
        auto& node = graphNodes[i];
        if (!node->isInstrument || !node->timelineTriggered)
            continue;
        if (i < kMaxTrackedNodes && instSummedIntoHw[i])
            continue;
        if (!hasOutgoingAudioRoute(node->id))
        {
            if (outL != nullptr) juce::FloatVectorOperations::add(outL, node->bufferL.data(), safeSamples);
            if (outR != nullptr) juce::FloatVectorOperations::add(outR, node->bufferR.data(), safeSamples);
        }
    }

    // 4b. Trasporto Globale, Loop A-B, Metronomo/Count-in & Cue 3-4 + Audition (V4.7.1 / V4.7.4)
    const bool useSeparateCue = cueOutputEnabled.load(std::memory_order_acquire) && (cueL != nullptr && cueR != nullptr);
    float* metL = useSeparateCue ? cueL : outL;
    float* metR = useSeparateCue ? cueR : outR;

    bool transportLoopWrapped = false;
    transport.processBlock(metL, metR, safeSamples, currentSampleRate, transportLoopWrapped);
    if (transportLoopWrapped)
    {
        prevBlockLoopWrapped = true;
        applyAmbientSyncLocked(true, true, false);
        if (!isolateCanvasInTimeline)
            syncAllSequencersToBeatLocked(transport.getContinuousBeatPos(), static_cast<float>(blockBpm), studioGhostNow);
    }
    prevStudioGhostActive = studioGhostNow;
    prevInTimelineTab = inTimelineTab;

    // Audition Rapido lock-free (su Cue 3-4 se attivo, altrimenti Main 1-2)
    int audRem = auditionSamplesRemaining.load(std::memory_order_acquire);
    if (audRem > 0)
    {
        const float freq = auditionFreqHz.load(std::memory_order_relaxed);
        const bool perc = auditionIsPerc.load(std::memory_order_relaxed);
        const float dt = 1.0f / static_cast<float>(std::max(8000.0, currentSampleRate));
        const int nAud = std::min(safeSamples, audRem);
        for (int i = 0; i < nAud; ++i)
        {
            const float env = static_cast<float>(audRem - i) / static_cast<float>(std::max(1, audRem));
            const float fInst = perc ? (freq * (0.4f + 1.4f * env)) : freq;
            auditionPhase += fInst * dt;
            if (auditionPhase >= 1.0f) auditionPhase -= 1.0f;
            const float sig = std::sin(auditionPhase * juce::MathConstants<float>::twoPi) * 0.22f * env;
            if (metL != nullptr) metL[i] += sig;
            if (metR != nullptr) metR[i] += sig;
        }
        auditionSamplesRemaining.store(std::max(0, audRem - nAud), std::memory_order_release);
    }

    // 4c. Mix Clip Audio Timeline non cablate su nodi Studio (lock-free, senza doppioni)
    timelinePlaybackEngine.processUnboundAudioBlock(outL, outR, safeSamples, currentSampleRate,
                                                    blockBpm, blockBeatStart, timelinePlaybackActive,
                                                    timelineAudioConsumed.data(), timelineAudioConsumed.size());

    // 5. Guadagno Master, Auto-Dim monitor durante REC vocale, Mono Check & Limiter (V4.11.1)
    float vocalRecDim = 1.0f;
    for (const auto& gn : graphNodes)
    {
        if (auto* vs = dynamic_cast<dsp::VocalSketchBuddyNode*>(gn->processor.get()))
        {
            if (vs->getStatus() == dsp::VocalSketchBuddyNode::Status::Recording && vs->isAutoDimEnabled())
            {
                vocalRecDim = 0.25f;
                break;
            }
        }
    }

    const float mg = masterGain.load() * vocalRecDim;
    const bool monoOn = masterMonoCheck.load(std::memory_order_relaxed);
    const bool limOn = masterLimiterEnabled.load(std::memory_order_relaxed);
    const float limCeil = 0.966f; // -0.3 dBFS
    const float limRelCoeff = std::exp(-1.0f / (0.045f * static_cast<float>(std::max(8000.0, currentSampleRate))));
    float peak = 0.0f;
    float maxGrDb = 0.0f;

    for (int i = 0; i < safeSamples; ++i)
    {
        float sL = (outL != nullptr) ? (outL[i] * mg) : 0.0f;
        float sR = (outR != nullptr) ? (outR[i] * mg) : sL;

        if (monoOn && outL != nullptr && outR != nullptr)
        {
            const float m = 0.5f * (sL + sR);
            sL = m;
            sR = m;
        }

        if (limOn)
        {
            const float absMax = std::max(std::abs(sL), std::abs(sR));
            if (absMax > masterLimiterEnv)
                masterLimiterEnv = absMax;
            else
                masterLimiterEnv = limRelCoeff * masterLimiterEnv + (1.0f - limRelCoeff) * absMax;

            if (masterLimiterEnv > limCeil)
            {
                const float gainRed = limCeil / std::max(0.0001f, masterLimiterEnv);
                sL *= gainRed;
                sR *= gainRed;
                const float grDb = -20.0f * std::log10(std::max(0.01f, gainRed));
                maxGrDb = std::max(maxGrDb, grDb);
            }
        }

        if (outL != nullptr)
        {
            outL[i] = dsp::softClipTanh(sL);
            peak = std::max(peak, std::abs(outL[i]));
        }
        if (outR != nullptr)
        {
            outR[i] = dsp::softClipTanh(sR);
            peak = std::max(peak, std::abs(outR[i]));
        }
    }
    masterLimiterGrDb.store(limOn ? maxGrDb : 0.0f, std::memory_order_relaxed);

    if (deviceManager != nullptr)
    {
        if (auto* dev = deviceManager->getCurrentAudioDevice())
        {
            const int xruns = dev->getXRunCount();
            if (xruns > 0) xrunCounter.store(xruns, std::memory_order_relaxed);
        }
    }

    masterPeak.store(peak);
}

} // namespace mimo::audio
