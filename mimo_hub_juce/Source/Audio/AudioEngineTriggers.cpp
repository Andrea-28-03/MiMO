#include "AudioEngine.h"
#include "../Visual/VisualLightEngine.h"

namespace mimo::audio
{

void AudioEngine::triggerInstrument(const juce::String& targetNodeId, int subVoice, float velocity)
{
    const std::lock_guard<std::mutex> lock(triggerMutex);
    pendingTriggers.push_back({ targetNodeId, subVoice, juce::jlimit(0.1f, 1.0f, velocity), -1, false });
}

void AudioEngine::triggerMidiFromAllKeyboards(int midiNote, float velocity, bool isNoteOn)
{
    pushRetroMidiEvent(midiNote, velocity, isNoteOn);

    std::vector<juce::String> kbdIds;
    {
        const std::lock_guard<std::mutex> lock(graphMutex);
        const bool globalRec = transport.isRecording();
        for (const auto& n : graphNodes)
        {
            if (n->id.startsWith("hw-midi-keyboard") && !n->isBypassed.load())
                kbdIds.push_back(n->id);
            if (isNoteOn && n->processor != nullptr)
            {
                if (auto* pr = dynamic_cast<dsp::PianoRollNode*>(n->processor.get()))
                {
                    if (globalRec || pr->isRecArmed())
                        pr->recordLiveNote(midiNote, velocity, 1);
                }
            }
        }
    }
    for (const auto& id : kbdIds)
        triggerMidiFromSource(id, midiNote, velocity, isNoteOn);
}

void AudioEngine::triggerMidiFromSource(const juce::String& sourceId, int midiNote, float velocity, bool isNoteOn)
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

void AudioEngine::triggerFromSource(const juce::String& sourceId, int subVoice, float velocity,
                                    bool isSecondary, const juce::String& sourcePinId)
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

    if (!targets.empty())
    {
        for (const auto& target : targets)
            triggerInstrument(target.nodeId, target.voiceIdx, velocity);
    }
}

void AudioEngine::propagateBpmSyncLocked(const juce::String& sourceNodeId, float newBpm) noexcept
{
    for (const auto& r : activeRoutes)
    {
        if (r.sourceNodeId == sourceNodeId && (r.sourcePinId == "sync:bpm" || r.sourcePinId.startsWith("sync:bpm")))
        {
            if (r.targetPinId == "sync:bpm" || r.targetPinId.startsWith("sync:bpm"))
            {
                if (r.targetNodeId.startsWithIgnoreCase("vis-"))
                    mimo::visual::VisualLightEngine::instance().pushNodeBpm(r.targetNodeId, newBpm);
                for (auto& target : graphNodes)
                    if (target->id == r.targetNodeId && target->processor != nullptr)
                        target->processor->setBpm(newBpm);
            }
        }
    }
}

void AudioEngine::propagateChordSyncLocked(const juce::String& sourceNodeId, int rootNote, int chordType) noexcept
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

bool AudioEngine::isAudioCableRoute(const NodeAudioRoute& r) noexcept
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

const float* AudioEngine::getRouteBufferL(const GraphNode& src, const juce::String& sourcePinId) noexcept
{
    if (sourcePinId.length() == 17 && sourcePinId.startsWith("audio:piezo_raw_"))
    {
        const int idx = static_cast<int>(sourcePinId[16] - '1');
        if (idx >= 0 && idx < 5 && !src.subBuffersL[static_cast<size_t>(idx)].empty())
            return src.subBuffersL[static_cast<size_t>(idx)].data();
    }
    return src.bufferL.data();
}

const float* AudioEngine::getRouteBufferR(const GraphNode& src, const juce::String& sourcePinId) noexcept
{
    if (sourcePinId.length() == 17 && sourcePinId.startsWith("audio:piezo_raw_"))
    {
        const int idx = static_cast<int>(sourcePinId[16] - '1');
        if (idx >= 0 && idx < 5 && !src.subBuffersR[static_cast<size_t>(idx)].empty())
            return src.subBuffersR[static_cast<size_t>(idx)].data();
    }
    return src.bufferR.data();
}

void AudioEngine::releasePreviousMidiNotes(GraphNode& src) noexcept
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

void AudioEngine::sendMidiNotesToTargets(GraphNode& src, const int* notes, int count, float velocity) noexcept
{
    releasePreviousMidiNotes(src);
    const int safeCount = std::min(count, 12);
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

void AudioEngine::dispatchSingleMidiEventToTargets(GraphNode& src, int midiNote, float velocity, bool isNoteOn) noexcept
{
    forEachMidiOutTarget(src, [&](NodeAudioProcessor& proc)
    {
        if (isNoteOn) proc.triggerMidiNote(midiNote, velocity);
        else          proc.releaseMidiNote(midiNote);
    });
}

void AudioEngine::dispatchTriggerPin(const juce::String& sourceNodeId, const juce::String& matchPinId,
                                     int defaultVoiceIdx, float velocity, float pitchCv) noexcept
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

} // namespace mimo::audio
