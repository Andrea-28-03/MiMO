#include "AudioEngine.h"
#include "SampleBufferCache.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace mimo::audio
{

namespace
{
struct OfflineMidiDispatchCtx
{
    std::vector<std::shared_ptr<AudioEngine::GraphNode>>* nodes = nullptr;
    const std::vector<NodeAudioRoute>* routes = nullptr;
};

bool matchesNodeOrAlias(const juce::String& a, const juce::String& b) noexcept
{
    return a == b || (a == "hw-eye" && b == "hw-webcam") || (a == "hw-webcam" && b == "hw-eye");
}

void dispatchOfflineMidiNote(void* ctx, const char* nodeId, const char* fallbackInstId,
                             int pitch, float vel, bool isNoteOn) noexcept
{
    auto* dctx = static_cast<OfflineMidiDispatchCtx*>(ctx);
    if (dctx == nullptr || dctx->nodes == nullptr || nodeId == nullptr || nodeId[0] == '\0')
        return;

    const juce::String srcId = juce::String::fromUTF8(nodeId);
    AudioEngine::GraphNode* directNode = nullptr;
    for (auto& node : *dctx->nodes)
    {
        if (matchesNodeOrAlias(node->id, srcId))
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

        auto triggerUnique = [&](const juce::String& instId)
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
            if (r.isModulation) continue;
            const bool fwd = matchesNodeOrAlias(r.sourceNodeId, srcId) &&
                             (r.targetPinId == "inst:in" || r.sourcePinId == "inst:dx" ||
                              r.sourcePinId == "inst:sx" || r.sourcePinId == "inst:out" ||
                              r.sourcePinId == "midi:out" || r.sourcePinId.startsWith("trigger:") ||
                              r.targetPinId.startsWith("trigger:") || r.targetPinId == "midi:in" ||
                              r.targetPinId == "note:in");
            const bool rev = matchesNodeOrAlias(r.targetNodeId, srcId) && r.sourcePinId == "inst:out";
            if (!fwd && !rev) continue;

            const juce::String candId = fwd ? r.targetNodeId : r.sourceNodeId;
            triggerUnique(candId);
            for (const auto& mid : *dctx->nodes)
            {
                if (mid->id == candId && (mid->isEffect || mid->id == "rockpi"))
                {
                    for (const auto& r2 : *dctx->routes)
                    {
                        if (r2.isModulation) continue;
                        if (r2.sourceNodeId == mid->id) triggerUnique(r2.targetNodeId);
                        if (r2.targetNodeId == mid->id && r2.sourcePinId == "inst:out") triggerUnique(r2.sourceNodeId);
                    }
                    break;
                }
            }
        }
    }

    if (!dispatchedAny && fallbackInstId != nullptr && fallbackInstId[0] != '\0')
        triggerInstNode(juce::String::fromUTF8(fallbackInstId));
}

void preloadClipSamplesSync(const mimo::data::TimelineProject& proj)
{
    juce::AudioFormatManager afm;
    afm.registerBasicFormats();
    auto& cache = SampleBufferCache::instance();

    for (const auto& trk : proj.tracks)
    {
        for (const auto& c : trk.clips)
        {
            if (c.type != mimo::data::TimelineClip::Type::Audio || c.audioFilePath.isEmpty())
                continue;
            if (cache.findCached(c.audioFilePath) != nullptr)
                continue;
            const juce::File f(c.audioFilePath);
            if (!f.existsAsFile())
                continue;
            if (auto reader = std::unique_ptr<juce::AudioFormatReader>(afm.createReaderFor(f)))
            {
                const int len = static_cast<int>(std::min<int64_t>(reader->lengthInSamples, 48000LL * 600LL));
                if (len > 0)
                {
                    juce::AudioBuffer<float> buf(std::max(1, static_cast<int>(reader->numChannels)), len);
                    reader->read(&buf, 0, len, 0, true, true);
                    cache.storeRecordedSample(c.audioFilePath, buf, reader->sampleRate);
                }
            }
        }
    }
}
} // namespace

bool AudioEngine::renderOfflineTimelineToBuffer(const mimo::data::TimelineProject& proj,
                                                juce::AudioBuffer<float>& outBuffer,
                                                double sampleRate,
                                                double startBeat,
                                                double endBeat,
                                                double tailSeconds,
                                                const juce::String& soloTrackId)
{
    const double sr = std::max(8000.0, sampleRate);
    const double bpm = std::max(30.0, static_cast<double>(transport.getBpm()));
    const double beatsPerSec = bpm / 60.0;
    const double contentBeats = std::max(0.25, endBeat - startBeat);
    const double totalBeats = contentBeats + std::max(0.0, tailSeconds) * beatsPerSec;
    const int totalSamples = std::max(256, static_cast<int>(std::ceil((totalBeats / beatsPerSec) * sr)));

    mimo::data::TimelineProject filteredProj = proj;
    if (soloTrackId.isNotEmpty())
    {
        filteredProj.tracks.erase(
            std::remove_if(filteredProj.tracks.begin(), filteredProj.tracks.end(),
                           [&](const mimo::data::TimelineTrack& t) { return t.id != soloTrackId; }),
            filteredProj.tracks.end());
        for (auto& t : filteredProj.tracks)
        {
            t.mute = false;
            t.solo = false;
        }
    }
    ++filteredProj.revision;
    preloadClipSamplesSync(filteredProj);

    TimelinePlaybackEngine offlinePlayback;
    offlinePlayback.syncFromProject(filteredProj);

    struct OfflineGuard
    {
        std::atomic<bool>& flag;
        OfflineGuard(std::atomic<bool>& f) noexcept : flag(f) { flag.store(true, std::memory_order_release); }
        ~OfflineGuard() { flag.store(false, std::memory_order_release); }
    } guard(offlineRenderInProgress);

    const std::lock_guard<std::mutex> lock(graphMutex);

    struct SavedMixerState
    {
        dsp::SongPartMixerProcessor* proc = nullptr;
        std::array<bool, dsp::SongPartMixerProcessor::maxChannels> mutes {};
        std::array<bool, dsp::SongPartMixerProcessor::maxChannels> solos {};
    };
    std::vector<SavedMixerState> savedMixers;
    for (auto& node : graphNodes)
    {
        if (auto* mx = dynamic_cast<dsp::SongPartMixerProcessor*>(node->processor.get()))
        {
            SavedMixerState st;
            st.proc = mx;
            for (int ch = 0; ch < dsp::SongPartMixerProcessor::maxChannels; ++ch)
            {
                st.mutes[static_cast<size_t>(ch)] = mx->getChannelMute(ch);
                st.solos[static_cast<size_t>(ch)] = mx->getChannelSolo(ch);
            }
            savedMixers.push_back(st);
        }
    }

    int soloMixerCh = -1;
    juce::String soloMixerNodeId;
    if (soloTrackId.isNotEmpty() && !filteredProj.tracks.empty())
    {
        soloMixerCh = filteredProj.tracks.front().mixerChannelIndex;
        soloMixerNodeId = filteredProj.tracks.front().mixerNodeId;
    }

    for (auto& node : graphNodes)
    {
        if (node->processor != nullptr)
        {
            node->processor->allNotesOffPanic();
            node->processor->reset(sr);
            node->processor->setSequencerClockSuppressed(true);
        }
        node->timelineTriggered = false;
        juce::FloatVectorOperations::clear(node->bufferL.data(), static_cast<int>(node->bufferL.size()));
        juce::FloatVectorOperations::clear(node->bufferR.data(), static_cast<int>(node->bufferR.size()));

        if (soloTrackId.isNotEmpty())
        {
            if (auto* mx = dynamic_cast<dsp::SongPartMixerProcessor*>(node->processor.get()))
            {
                if (soloMixerNodeId.isEmpty() || node->id == soloMixerNodeId)
                {
                    for (int ch = 0; ch < dsp::SongPartMixerProcessor::maxChannels; ++ch)
                    {
                        mx->setChannelSolo(ch, false);
                        if (soloMixerCh >= 0)
                            mx->setChannelMute(ch, ch != soloMixerCh);
                    }
                }
            }
        }
    }

    outBuffer.setSize(2, totalSamples, false, true, true);
    float* dstL = outBuffer.getWritePointer(0);
    float* dstR = outBuffer.getWritePointer(1);

    constexpr int kBlockSize = 256;
    const double blockBeatsStep = (beatsPerSec / sr) * static_cast<double>(kBlockSize);
    double curBeat = startBeat;
    bool notesReleasedAtEnd = false;
    float localLimEnv = 0.0f;
    const float mg = masterGain.load();
    const bool monoOn = masterMonoCheck.load(std::memory_order_relaxed);
    const bool limOn = masterLimiterEnabled.load(std::memory_order_relaxed);
    const float limCeil = 0.966f;
    const float limRelCoeff = std::exp(-1.0f / (0.045f * static_cast<float>(sr)));

    auto hasOutgoingAudioRoute = [&](const juce::String& nid) noexcept -> bool
    {
        for (const auto& r : activeRoutes)
            if (r.sourceNodeId == nid && isAudioCableRoute(r))
                return true;
        return false;
    };

    OfflineMidiDispatchCtx midiCtx { &graphNodes, &activeRoutes };
    std::array<bool, TimelinePlaybackEngine::kMaxTrackedAudioClips> audioConsumed {};
    std::array<bool, 512> instSummedIntoHw {};

    for (int samplePos = 0; samplePos < totalSamples; samplePos += kBlockSize)
    {
        const int nSamp = std::min(kBlockSize, totalSamples - samplePos);
        const double nextBeat = curBeat + (beatsPerSec / sr) * static_cast<double>(nSamp);
        audioConsumed.fill(false);
        instSummedIntoHw.fill(false);

        // Apply recorded automation lanes / 3D gestures
        for (const auto& trk : filteredProj.tracks)
        {
            if (trk.mute) continue;
            for (const auto& lane : trk.automationLanes)
            {
                if (lane.bypassed || lane.points.empty())
                    continue;
                const float val = lane.evaluate(curBeat);
                const juce::String targetId = lane.targetNodeId.isNotEmpty() ? lane.targetNodeId : trk.nodeId;
                for (auto& gn : graphNodes)
                {
                    if (gn->id != targetId || gn->processor == nullptr)
                        continue;
                    if (lane.paramKey == "vol" || lane.paramKey == "volume")
                    {
                        gn->outputGain.store(val * 1.5f);
                        gn->processor->setOutputGain(val * 1.5f);
                    }
                    else if (lane.paramKey == "mix" || lane.paramKey == "drywet")
                    {
                        gn->dryWet.store(val);
                        gn->processor->setDryWet(val);
                    }
                    gn->processor->setParameter(lane.paramKey, val);
                    break;
                }
            }
        }

        if (curBeat < endBeat)
        {
            offlinePlayback.processMidiWindow(curBeat, std::min(endBeat, nextBeat), true, false, startBeat,
                                              dispatchOfflineMidiNote, &midiCtx);
        }
        else if (!notesReleasedAtEnd)
        {
            offlinePlayback.releaseAllActiveNotes(dispatchOfflineMidiNote, &midiCtx);
            notesReleasedAtEnd = true;
        }

        // Instruments
        for (auto& node : graphNodes)
        {
            if (node->isInstrument && node->processor != nullptr)
            {
                juce::FloatVectorOperations::clear(node->bufferL.data(), nSamp);
                juce::FloatVectorOperations::clear(node->bufferR.data(), nSamp);
                node->processor->processNode(node->bufferL.data(), node->bufferR.data(), nSamp, false);
                if (hasOutgoingAudioRoute(node->id))
                    offlinePlayback.processAudioForNode(node->id.toRawUTF8(), node->bufferL.data(), node->bufferR.data(),
                                                        nSamp, sr, bpm, curBeat, curBeat < endBeat,
                                                        audioConsumed.data(), audioConsumed.size());
                if (node->subGraphDsp != nullptr && node->subGraphDsp->hasActiveBlocks() && !node->isBypassed.load())
                    node->subGraphDsp->processBlock(node->bufferL.data(), node->bufferR.data(), nSamp);
            }
        }

        // Hardware routing (inst->hw summing + hw-drum + hw-midi-keyboard)
        for (auto& hw : graphNodes)
        {
            if (!hw->isHardware) continue;
            juce::FloatVectorOperations::clear(hw->bufferL.data(), nSamp);
            juce::FloatVectorOperations::clear(hw->bufferR.data(), nSamp);
            if (hw->isBypassed.load()) continue;

            for (size_t instIdx = 0; instIdx < graphNodes.size(); ++instIdx)
            {
                auto& inst = graphNodes[instIdx];
                if (!inst->isInstrument) continue;
                const bool instHasOwnOut = hasOutgoingAudioRoute(inst->id);
                bool isDirect = false;
                for (const auto& r : activeRoutes)
                {
                    const bool linkPin = (r.targetPinId == "inst:in" || r.sourcePinId == "inst:out" ||
                                          r.sourcePinId == "inst:dx" || r.sourcePinId == "inst:sx");
                    const bool midiFb = !instHasOwnOut &&
                                        (r.targetPinId == "midi:in" || r.targetPinId == "note:in" || r.targetPinId.startsWith("trigger:"));
                    if ((matchesNodeOrAlias(r.sourceNodeId, hw->id) && r.targetNodeId == inst->id && (linkPin || midiFb)) ||
                        (r.sourceNodeId == inst->id && matchesNodeOrAlias(r.targetNodeId, hw->id) && r.sourcePinId == "inst:out"))
                    {
                        isDirect = true;
                        break;
                    }
                }
                if (isDirect)
                {
                    juce::FloatVectorOperations::add(hw->bufferL.data(), inst->bufferL.data(), nSamp);
                    juce::FloatVectorOperations::add(hw->bufferR.data(), inst->bufferR.data(), nSamp);
                    if (instIdx < instSummedIntoHw.size()) instSummedIntoHw[instIdx] = true;
                }
            }

            if (hw->id == "hw-midi-keyboard" || hw->id.startsWithIgnoreCase("hw-midi-keyboard"))
            {
                if (hasOutgoingAudioRoute(hw->id) && hw->processor != nullptr)
                    hw->processor->processNode(hw->bufferL.data(), hw->bufferR.data(), nSamp, false);
            }
            if (hasOutgoingAudioRoute(hw->id))
                offlinePlayback.processAudioForNode(hw->id.toRawUTF8(), hw->bufferL.data(), hw->bufferR.data(),
                                                    nSamp, sr, bpm, curBeat, curBeat < endBeat,
                                                    audioConsumed.data(), audioConsumed.size());
        }

        // Topological Effect chains (including Sidechain/Ref)
        constexpr size_t kMaxFxTrack = 512;
        bool fxProcessed[kMaxFxTrack] = {};
        auto isMixerNode = [](const GraphNode* n) -> bool {
            return n != nullptr && dynamic_cast<dsp::SongPartMixerProcessor*>(n->processor.get()) != nullptr;
        };

        auto runEffects = [&](bool allowRockPi, bool allowMixer, bool forceCycles)
        {
            const size_t nCount = graphNodes.size();
            for (size_t iter = 0; iter < nCount; ++iter)
            {
                bool any = false;
                for (size_t i = 0; i < nCount; ++i)
                {
                    auto& node = graphNodes[i];
                    if (!node->isEffect || node->processor == nullptr) continue;
                    if (i < kMaxFxTrack && fxProcessed[i]) continue;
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
                                    if (!forceCycles && src->isEffect && (sIdx >= kMaxFxTrack || !fxProcessed[sIdx])) { ready = false; break; }
                                }
                            }
                        }
                        if (!ready) break;
                    }
                    if (!ready) continue;

                    juce::FloatVectorOperations::clear(node->bufferL.data(), nSamp);
                    juce::FloatVectorOperations::clear(node->bufferR.data(), nSamp);
                    const bool hasScBuf = (node->subBuffersL[0].size() >= static_cast<size_t>(nSamp));
                    if (hasScBuf)
                    {
                        juce::FloatVectorOperations::clear(node->subBuffersL[0].data(), nSamp);
                        juce::FloatVectorOperations::clear(node->subBuffersR[0].data(), nSamp);
                    }
                    bool hasSc = false;
                    for (const auto& r : activeRoutes)
                    {
                        if (r.targetNodeId == node->id && isAudioCableRoute(r))
                        {
                            const bool isAux = (r.targetPinId == "audio:sidechain" || r.targetPinId == "audio:ref");
                            for (auto& src : graphNodes)
                            {
                                if (src->id == r.sourceNodeId)
                                {
                                    if (isAux && hasScBuf)
                                    {
                                        juce::FloatVectorOperations::add(node->subBuffersL[0].data(), getRouteBufferL(*src, r.sourcePinId), nSamp);
                                        juce::FloatVectorOperations::add(node->subBuffersR[0].data(), getRouteBufferR(*src, r.sourcePinId), nSamp);
                                        hasSc = true;
                                    }
                                    else if (!isAux)
                                    {
                                        juce::FloatVectorOperations::add(node->bufferL.data(), getRouteBufferL(*src, r.sourcePinId), nSamp);
                                        juce::FloatVectorOperations::add(node->bufferR.data(), getRouteBufferR(*src, r.sourcePinId), nSamp);
                                    }
                                }
                            }
                        }
                    }
                    node->processor->setSidechainBlock(hasSc ? node->subBuffersL[0].data() : nullptr,
                                                       hasSc ? node->subBuffersR[0].data() : nullptr,
                                                       nSamp, hasSc);
                    node->processor->processNode(node->bufferL.data(), node->bufferR.data(), nSamp, true);
                    if (i < kMaxFxTrack) fxProcessed[i] = true;
                    any = true;
                }
                if (!any) break;
            }
        };

        runEffects(false, false, false);
        for (auto& node : graphNodes)
        {
            if (node->id == "rockpi")
            {
                juce::FloatVectorOperations::clear(node->bufferL.data(), nSamp);
                juce::FloatVectorOperations::clear(node->bufferR.data(), nSamp);
                for (const auto& r : activeRoutes)
                {
                    if (isAudioCableRoute(r) && r.targetNodeId == "rockpi")
                        for (auto& src : graphNodes)
                            if (src->id == r.sourceNodeId)
                            {
                                juce::FloatVectorOperations::add(node->bufferL.data(), getRouteBufferL(*src, r.sourcePinId), nSamp);
                                juce::FloatVectorOperations::add(node->bufferR.data(), getRouteBufferR(*src, r.sourcePinId), nSamp);
                            }
                }
            }
        }
        runEffects(true, false, false);

        for (auto& node : graphNodes)
        {
            if (auto* mixer = dynamic_cast<dsp::SongPartMixerProcessor*>(node->processor.get()))
            {
                mixer->clearChannelInputs(nSamp);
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
                                        if (src->id == mimoSrcId)
                                            mixer->addChannelInput(mIdx, src->bufferL.data(), src->bufferR.data(), nSamp);
                                }
                            }
                            else
                            {
                                for (auto& src : graphNodes)
                                    if (src->id == r.sourceNodeId)
                                        mixer->addChannelInput(0, getRouteBufferL(*src, r.sourcePinId), getRouteBufferR(*src, r.sourcePinId), nSamp);
                            }
                        }
                        else if (r.targetPinId.startsWith("audio:ch"))
                        {
                            const int chIdx = numAutoMimo + juce::jmax(0, r.targetPinId.substring(8).getIntValue() - 1);
                            for (auto& src : graphNodes)
                                if (src->id == r.sourceNodeId)
                                    mixer->addChannelInput(chIdx, getRouteBufferL(*src, r.sourcePinId), getRouteBufferR(*src, r.sourcePinId), nSamp);
                        }
                    }
                }
                mixer->processBlock(node->bufferL.data(), node->bufferR.data(), nSamp);
            }
        }

        runEffects(true, true, false);
        runEffects(true, true, true);

        float* blkL = dstL + samplePos;
        float* blkR = dstR + samplePos;
        bool hasMasterNode = false;
        for (const auto& node : graphNodes)
            if (node->id == "master" || node->id == "master-out") { hasMasterNode = true; break; }

        if (hasMasterNode)
        {
            for (const auto& r : activeRoutes)
                if (isAudioCableRoute(r) && (r.targetNodeId == "master" || r.targetNodeId == "master-out"))
                    for (auto& src : graphNodes)
                        if (src->id == r.sourceNodeId)
                        {
                            juce::FloatVectorOperations::add(blkL, getRouteBufferL(*src, r.sourcePinId), nSamp);
                            juce::FloatVectorOperations::add(blkR, getRouteBufferR(*src, r.sourcePinId), nSamp);
                        }
        }
        else
        {
            for (auto& node : graphNodes)
            {
                if (isMixerNode(node.get()) && !hasOutgoingAudioRoute(node->id))
                {
                    juce::FloatVectorOperations::add(blkL, node->bufferL.data(), nSamp);
                    juce::FloatVectorOperations::add(blkR, node->bufferR.data(), nSamp);
                }
                else if (node->isEffect && !hasOutgoingAudioRoute(node->id))
                {
                    bool postMix = false;
                    for (const auto& r : activeRoutes)
                        if (isAudioCableRoute(r) && r.targetNodeId == node->id)
                            for (const auto& m : graphNodes)
                                if (m->id == r.sourceNodeId && isMixerNode(m.get())) { postMix = true; break; }
                    if (postMix)
                    {
                        juce::FloatVectorOperations::add(blkL, node->bufferL.data(), nSamp);
                        juce::FloatVectorOperations::add(blkR, node->bufferR.data(), nSamp);
                    }
                }
            }
        }

        for (size_t i = 0; i < graphNodes.size(); ++i)
        {
            auto& node = graphNodes[i];
            if (!node->isInstrument || !node->timelineTriggered) continue;
            if (i < instSummedIntoHw.size() && instSummedIntoHw[i]) continue;
            if (!hasOutgoingAudioRoute(node->id))
            {
                juce::FloatVectorOperations::add(blkL, node->bufferL.data(), nSamp);
                juce::FloatVectorOperations::add(blkR, node->bufferR.data(), nSamp);
            }
        }

        offlinePlayback.processUnboundAudioBlock(blkL, blkR, nSamp, sr, bpm, curBeat, curBeat < endBeat,
                                                 audioConsumed.data(), audioConsumed.size());

        for (int s = 0; s < nSamp; ++s)
        {
            float sL = blkL[s] * mg;
            float sR = blkR[s] * mg;
            if (monoOn) { const float m = 0.5f * (sL + sR); sL = sR = m; }
            if (limOn)
            {
                const float absMax = std::max(std::abs(sL), std::abs(sR));
                localLimEnv = (absMax > localLimEnv) ? absMax : (limRelCoeff * localLimEnv + (1.0f - limRelCoeff) * absMax);
                if (localLimEnv > limCeil)
                {
                    const float gr = limCeil / std::max(0.0001f, localLimEnv);
                    sL *= gr;
                    sR *= gr;
                }
            }
            blkL[s] = dsp::softClipTanh(sL);
            blkR[s] = dsp::softClipTanh(sR);
        }

        curBeat = nextBeat;
        (void) blockBeatsStep;
    }

    offlinePlayback.releaseAllActiveNotes(dispatchOfflineMidiNote, &midiCtx);
    for (const auto& sm : savedMixers)
    {
        for (int ch = 0; ch < dsp::SongPartMixerProcessor::maxChannels; ++ch)
        {
            sm.proc->setChannelMute(ch, sm.mutes[static_cast<size_t>(ch)]);
            sm.proc->setChannelSolo(ch, sm.solos[static_cast<size_t>(ch)]);
        }
    }
    for (auto& node : graphNodes)
    {
        if (node->processor != nullptr)
            node->processor->allNotesOffPanic();
        node->timelineTriggered = false;
    }
    masterLimiterEnv = 0.0f;
    return true;
}

} // namespace mimo::audio
