#include "TimelineRecorder.h"
#include "SampleBufferCache.h"
#include <algorithm>
#include <cmath>

namespace mimo::audio
{

TimelineRecorder::TimelineRecorder()
{
    formatManager.registerBasicFormats();
    writerThread.startThread(juce::Thread::Priority::normal);
}

TimelineRecorder::~TimelineRecorder()
{
    audioRecActive.store(false, std::memory_order_release);
    activeWriterPtr.store(nullptr, std::memory_order_release);
    while (inFlightAudioWrites.load(std::memory_order_acquire) > 0)
        juce::Thread::sleep(1);
    threadedWriter.reset();
    writerThread.stopThread(2000);
}

void TimelineRecorder::pushAudioBlock(const float* inL, const float* inR, int numSamples, double /*sampleRate*/) noexcept
{
    if (!audioRecActive.load(std::memory_order_acquire) || inL == nullptr || numSamples <= 0)
        return;

    inFlightAudioWrites.fetch_add(1, std::memory_order_acq_rel);
    auto* writer = activeWriterPtr.load(std::memory_order_acquire);
    if (writer != nullptr && audioRecActive.load(std::memory_order_acquire))
    {
        const int n = std::min(numSamples, static_cast<int>(scratchL.size()));
        float peak = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            const float l = inL[i];
            const float r = (inR != nullptr) ? inR[i] : l;
            scratchL[static_cast<size_t>(i)] = l;
            scratchR[static_cast<size_t>(i)] = r;
            peak = std::max(peak, std::max(std::abs(l), std::abs(r)));
        }
        const float prev = latestAudioBlockPeak.load(std::memory_order_relaxed);
        latestAudioBlockPeak.store(std::max(peak, prev * 0.7f), std::memory_order_relaxed);

        const float* chans[2] = { scratchL.data(), scratchR.data() };
        writer->write(chans, n);
    }
    inFlightAudioWrites.fetch_sub(1, std::memory_order_acq_rel);
}

void TimelineRecorder::pushMidiEvent(const juce::String& targetNodeId, int midiNote, float velocity, bool isNoteOn, double beatPos) noexcept
{
    RecordedMidiEventPod ev;
    std::memset(ev.targetNodeId, 0, sizeof(ev.targetNodeId));
    const auto utf8 = targetNodeId.toRawUTF8();
    const size_t len = std::min(sizeof(ev.targetNodeId) - 1, std::strlen(utf8));
    if (len > 0)
        std::memcpy(ev.targetNodeId, utf8, len);

    ev.midiNote = juce::jlimit(0, 127, midiNote);
    ev.velocity = juce::jlimit(0.05f, 1.0f, velocity);
    ev.isNoteOn = isNoteOn;
    ev.beatPos = std::max(0.0, beatPos);

    const juce::SpinLock::ScopedLockType sl(midiQueueLock);
    if (midiEventQueue.size() < 4096)
        midiEventQueue.push_back(ev);
}

void TimelineRecorder::pushMidiEventAudioThread(const char* targetNodeId, int midiNote, float velocity, bool isNoteOn, double beatPos) noexcept
{
    if (targetNodeId == nullptr || targetNodeId[0] == '\0')
        return;

    const auto scope = audioMidiFifo.write(1);
    if (scope.blockSize1 <= 0)
        return;

    auto& ev = audioMidiRing[static_cast<size_t>(scope.startIndex1)];
    std::memset(ev.targetNodeId, 0, sizeof(ev.targetNodeId));
    const size_t len = std::min(sizeof(ev.targetNodeId) - 1, std::strlen(targetNodeId));
    if (len > 0)
        std::memcpy(ev.targetNodeId, targetNodeId, len);

    ev.midiNote = juce::jlimit(0, 127, midiNote);
    ev.velocity = juce::jlimit(0.05f, 1.0f, velocity);
    ev.isNoteOn = isNoteOn;
    ev.beatPos = std::max(0.0, beatPos);
}

bool TimelineRecorder::isClipActivelyRecording(const juce::String& clipId) const noexcept
{
    if (clipId.isEmpty() || !sessionActive)
        return false;
    if (clipId == activeAudioClipId)
        return true;
    for (const auto& kv : activeMidiClipIdsByTrack)
        if (kv.second == clipId)
            return true;
    return false;
}

void TimelineRecorder::beginAudioTake(mimo::data::TimelineProject& project,
                                      mimo::data::TimelineTrack& track,
                                      double startBeat,
                                      const juce::File& takesDir,
                                      double sampleRate,
                                      int takeGroupId,
                                      int takeIdx)
{
    takesDir.createDirectory();
    const auto ts = juce::Time::getCurrentTime().formatted("%Y%m%d_%H%M%S");
    const juce::String fname = "take_" + ts + "_t" + juce::String(takeIdx) + "_" + juce::String(static_cast<int>(project.allocateUid())) + ".wav";
    const juce::File wavFile = takesDir.getChildFile(fname);

    juce::WavAudioFormat wavFormat;
    auto stream = std::unique_ptr<juce::FileOutputStream>(wavFile.createOutputStream());
    if (stream == nullptr || !stream->openedOk())
        return;

    const double sr = std::max(8000.0, sampleRate);
    std::unique_ptr<juce::AudioFormatWriter> baseWriter(wavFormat.createWriterFor(stream.get(), sr, 2, 24, {}, 0));
    if (baseWriter == nullptr)
        return;
    stream.release(); // ThreadedWriter owns baseWriter -> which owns stream

    threadedWriter = std::make_unique<juce::AudioFormatWriter::ThreadedWriter>(baseWriter.release(), writerThread, 65536);
    activeWriterPtr.store(threadedWriter.get(), std::memory_order_release);
    latestAudioBlockPeak.store(0.0f, std::memory_order_relaxed);
    sessionMaxAudioPeak = 0.0f;
    activeAudioManuallyArmed = track.recordArmed;

    const juce::String tapNode = !track.fxNodeIds.empty() ? track.fxNodeIds.back() : track.nodeId;
    const bool usePhysicalMic = track.fxNodeIds.empty() &&
                                (track.nodeId == "hw-mic" || track.nodeId.containsIgnoreCase("mic"));
    std::memset(audioTapNodeId.data(), 0, audioTapNodeId.size());
    const auto utf8 = tapNode.toRawUTF8();
    const size_t tapLen = std::min(audioTapNodeId.size() - 1, std::strlen(utf8));
    if (tapLen > 0)
        std::memcpy(audioTapNodeId.data(), utf8, tapLen);
    audioTapIsPhysicalMic.store(usePhysicalMic, std::memory_order_release);
    audioRecActive.store(true, std::memory_order_release);

    // Crea una clip Audio viva sulla Timeline
    mimo::data::TimelineClip clip;
    clip.id = "clip-" + juce::String(static_cast<int>(project.allocateUid()));
    clip.name = track.name + " Take " + juce::String(takeIdx);
    clip.type = mimo::data::TimelineClip::Type::Audio;
    clip.startBeat = startBeat;
    clip.lengthBeats = 0.5;
    clip.audioFilePath = wavFile.getFullPathName();
    clip.takeGroupId = takeGroupId;
    clip.takeIndex = takeIdx;
    clip.isActiveCompTake = true;
    clip.colour = track.colour;

    for (auto& existing : track.clips)
        if (existing.takeGroupId == takeGroupId && takeGroupId > 0)
            existing.isActiveCompTake = false;

    track.clips.push_back(clip);
    activeAudioTrackId = track.id;
    activeAudioClipId = clip.id;
    activeAudioFile = wavFile;
    activeAudioStartBeat = startBeat;
}

juce::String TimelineRecorder::consumeStatusToast()
{
    auto msg = pendingStatusToast;
    pendingStatusToast.clear();
    return msg;
}

void TimelineRecorder::endAudioTake(mimo::data::TimelineProject& project, double endBeat)
{
    audioRecActive.store(false, std::memory_order_release);
    activeWriterPtr.store(nullptr, std::memory_order_release);
    while (inFlightAudioWrites.load(std::memory_order_acquire) > 0)
        juce::Thread::sleep(1);

    threadedWriter.reset();
    std::memset(audioTapNodeId.data(), 0, audioTapNodeId.size());

    if (activeAudioManuallyArmed && sessionMaxAudioPeak < 0.0005f)
        pendingStatusToast = "Nessun segnale ricevuto sul canale — controlla ingresso in STUDIO";
    activeAudioManuallyArmed = false;

    if (activeAudioTrackId.isNotEmpty() && activeAudioClipId.isNotEmpty())
    {
        if (auto* trk = project.findTrackById(activeAudioTrackId))
        {
            for (auto& c : trk->clips)
            {
                if (c.id == activeAudioClipId)
                {
                    c.lengthBeats = std::max(0.25, endBeat - c.startBeat);
                    break;
                }
            }
        }
    }

    if (activeAudioFile.existsAsFile() && activeAudioFile.getSize() > 128)
        SampleBufferCache::instance().requestLoadAsync(activeAudioFile.getFullPathName());

    activeAudioTrackId.clear();
    activeAudioClipId.clear();
    activeAudioFile = {};
}

void TimelineRecorder::closeOpenMidiNotes(mimo::data::TimelineProject& project, double endBeat)
{
    for (const auto& open : openMidiNotes)
    {
        if (auto* trk = project.findTrackById(open.trackId))
        {
            for (auto& c : trk->clips)
            {
                if (c.id == open.clipId)
                {
                    const double relStart = std::max(0.0, open.startBeatAbs - c.startBeat);
                    const double len = std::max(0.0625, endBeat - open.startBeatAbs);
                    mimo::data::TimelineMidiNote mn;
                    mn.id = project.allocateUid();
                    mn.pitch = open.pitch;
                    mn.velocity = open.velocity;
                    mn.startBeat = relStart;
                    mn.lengthBeats = len;
                    c.midiNotes.push_back(mn);
                    c.lengthBeats = std::max(c.lengthBeats, relStart + len);
                    break;
                }
            }
        }
    }
    openMidiNotes.clear();
}

void TimelineRecorder::finalizeCurrentTakePass(mimo::data::TimelineProject& project,
                                               double passEndBeat,
                                               bool startNextTake,
                                               const juce::File& takesDir,
                                               double sampleRate,
                                               const juce::String& preferredNodeId)
{
    closeOpenMidiNotes(project, passEndBeat);
    if (isAudioWriteActive())
        endAudioTake(project, passEndBeat);

    if (!startNextTake)
    {
        for (const auto& kv : activeMidiClipIdsByTrack)
        {
            for (auto& trk : project.tracks)
            {
                if (trk.id.toStdString() != kv.first)
                    continue;
                bool removedEmptyManual = false;
                trk.clips.erase(std::remove_if(trk.clips.begin(), trk.clips.end(), [&](const mimo::data::TimelineClip& c)
                {
                    if (c.id == kv.second && c.midiNotes.empty())
                    {
                        if (trk.recordArmed) removedEmptyManual = true;
                        return true;
                    }
                    return false;
                }), trk.clips.end());

                if (removedEmptyManual && pendingStatusToast.isEmpty())
                {
                    bool wroteAuto = false;
                    for (const auto& l : trk.automationLanes)
                        if (l.armedForWrite && !l.points.empty()) { wroteAuto = true; break; }
                    if (!wroteAuto)
                        pendingStatusToast = "Nessun segnale ricevuto sul canale — controlla ingresso in STUDIO";
                }
            }
        }
        activeMidiClipIdsByTrack.clear();
        sessionActive = false;
        return;
    }

    for (const auto& kv : activeMidiClipIdsByTrack)
    {
        for (auto& trk : project.tracks)
        {
            if (trk.id.toStdString() != kv.first)
                continue;
            trk.clips.erase(std::remove_if(trk.clips.begin(), trk.clips.end(), [&](const mimo::data::TimelineClip& c)
            {
                return c.id == kv.second && c.midiNotes.empty();
            }), trk.clips.end());
        }
    }

    // Avanza contatore take per Multi-Take Comping
    ++activeTakeIndex;
    if (activeTakeGroupId == 0)
        activeTakeGroupId = project.nextTakeGroupId++;
    activeMidiClipIdsByTrack.clear();

    // Riarma eventuale traccia audio per il nuovo take del loop
    for (auto& trk : project.tracks)
    {
        const bool isTargetAudio = (trk.kind == mimo::data::TimelineTrack::Kind::AudioMic) &&
                                   (trk.recordArmed || (!preferredNodeId.isEmpty() && trk.nodeId == preferredNodeId));
        if (isTargetAudio)
        {
            beginAudioTake(project, trk, sessionStartBeat, takesDir, sampleRate, activeTakeGroupId, activeTakeIndex);
            break;
        }
    }
}

bool TimelineRecorder::pollAndCommit(mimo::data::TimelineProject& project,
                                     double currentBeatPos,
                                     bool transportPlaying,
                                     bool transportRecording,
                                     const juce::File& projectAudioTakesDir,
                                     double currentSampleRate,
                                     const juce::String& preferredNodeId)
{
    bool changed = false;
    const bool inPunchWindow = !project.punchInOutEnabled ||
        (currentBeatPos >= project.punchInBeat && currentBeatPos <= project.punchOutBeat);
    const bool wantRec = transportPlaying && transportRecording && inPunchWindow;

    auto createLiveMidiClip = [&](mimo::data::TimelineTrack& trk, double clipStartBeat, double initLen) -> juce::String
    {
        mimo::data::TimelineClip clip;
        clip.id = "clip-" + juce::String(static_cast<int>(project.allocateUid()));
        clip.name = trk.name + (activeTakeIndex > 1 ? (" Take " + juce::String(activeTakeIndex)) : "");
        clip.type = mimo::data::TimelineClip::Type::Midi;
        clip.startBeat = std::max(0.0, clipStartBeat);
        clip.lengthBeats = std::max(1.0, initLen);
        clip.takeGroupId = activeTakeGroupId;
        clip.takeIndex = activeTakeIndex;
        clip.isActiveCompTake = true;
        clip.colour = trk.colour;
        for (auto& existing : trk.clips)
            if (existing.takeGroupId == activeTakeGroupId && activeTakeGroupId > 0)
                existing.isActiveCompTake = false;

        const juce::String clipId = clip.id;
        trk.clips.push_back(std::move(clip));
        activeMidiClipIdsByTrack[trk.id.toStdString()] = clipId;
        return clipId;
    };

    if (wantRec && !sessionActive)
    {
        sessionActive = true;
        sessionStartBeat = currentBeatPos;
        lastPollBeat = currentBeatPos;
        activeTakeIndex = 1;
        activeTakeGroupId = project.nextTakeGroupId++;
        activeMidiClipIdsByTrack.clear();
        openMidiNotes.clear();

        bool anyExplicitlyArmed = false;
        bool anyMidiTrackExists = false;
        for (const auto& trk : project.tracks)
        {
            if (trk.disconnectedFromMixer) continue;
            if (trk.recordArmed)
                anyExplicitlyArmed = true;
            const bool isMidiCapable = (trk.kind == mimo::data::TimelineTrack::Kind::MidiInstrument ||
                                        trk.kind == mimo::data::TimelineTrack::Kind::Hardware);
            if (isMidiCapable)
                anyMidiTrackExists = true;
        }

        // 1. Arma AudioMic (o Master se esplicitamente armato) saltando tracce scollegate
        for (auto& trk : project.tracks)
        {
            if (trk.disconnectedFromMixer) continue;
            if ((trk.kind == mimo::data::TimelineTrack::Kind::AudioMic ||
                 trk.kind == mimo::data::TimelineTrack::Kind::Master) && trk.recordArmed)
            {
                beginAudioTake(project, trk, currentBeatPos, projectAudioTakesDir, currentSampleRate,
                               activeTakeGroupId, activeTakeIndex);
                changed = true;
                break;
            }
        }
        if (!isAudioWriteActive() && !anyExplicitlyArmed && preferredNodeId.isNotEmpty())
        {
            if (auto* trk = project.findTrackByNodeId(preferredNodeId))
            {
                if (!trk->disconnectedFromMixer && trk->kind == mimo::data::TimelineTrack::Kind::AudioMic)
                {
                    beginAudioTake(project, *trk, currentBeatPos, projectAudioTakesDir, currentSampleRate,
                                   activeTakeGroupId, activeTakeIndex);
                    changed = true;
                }
            }
        }
        if (!isAudioWriteActive() && !anyExplicitlyArmed)
        {
            for (auto& trk : project.tracks)
            {
                if (!trk.disconnectedFromMixer && trk.kind == mimo::data::TimelineTrack::Kind::AudioMic)
                {
                    beginAudioTake(project, trk, currentBeatPos, projectAudioTakesDir, currentSampleRate,
                                   activeTakeGroupId, activeTakeIndex);
                    changed = true;
                    break;
                }
            }
        }
        juce::ignoreUnused(anyMidiTrackExists);

        // 2. Crea subito una clip MIDI live visibile per le tracce collegate al SongMixer
        const double clipStart = std::floor(currentBeatPos);
        std::vector<mimo::data::TimelineTrack*> targetMidiTracks;
        for (auto& trk : project.tracks)
        {
            if (trk.disconnectedFromMixer) continue;
            const bool isMidiCapable = (trk.kind == mimo::data::TimelineTrack::Kind::MidiInstrument ||
                                        trk.kind == mimo::data::TimelineTrack::Kind::Hardware);
            if (isMidiCapable && trk.recordArmed)
                targetMidiTracks.push_back(&trk);
        }
        if (targetMidiTracks.empty() && !anyExplicitlyArmed && preferredNodeId.isNotEmpty())
        {
            if (auto* trk = project.findTrackByNodeId(preferredNodeId))
            {
                if (!trk->disconnectedFromMixer &&
                    (trk->kind == mimo::data::TimelineTrack::Kind::MidiInstrument ||
                     trk->kind == mimo::data::TimelineTrack::Kind::Hardware))
                    targetMidiTracks.push_back(trk);
            }
        }
        if (targetMidiTracks.empty() && !anyExplicitlyArmed)
        {
            for (auto& trk : project.tracks)
            {
                if (!trk.disconnectedFromMixer &&
                    (trk.kind == mimo::data::TimelineTrack::Kind::MidiInstrument ||
                     trk.kind == mimo::data::TimelineTrack::Kind::Hardware))
                    targetMidiTracks.push_back(&trk);
            }
        }
        for (auto* trk : targetMidiTracks)
        {
            createLiveMidiClip(*trk, clipStart, std::max(1.0, (currentBeatPos - clipStart) + 0.5));
            changed = true;
        }
    }

    // Drena la coda MIDI sia dall'Audio Thread (AbstractFifo lock-free) che dal thread GUI/Controller
    std::vector<RecordedMidiEventPod> events;
    {
        const int ready = audioMidiFifo.getNumReady();
        if (ready > 0)
        {
            const auto scope = audioMidiFifo.read(ready);
            events.reserve(static_cast<size_t>(ready));
            for (int i = 0; i < scope.blockSize1; ++i)
                events.push_back(audioMidiRing[static_cast<size_t>(scope.startIndex1 + i)]);
            for (int i = 0; i < scope.blockSize2; ++i)
                events.push_back(audioMidiRing[static_cast<size_t>(scope.startIndex2 + i)]);
        }
    }
    {
        const juce::SpinLock::ScopedLockType sl(midiQueueLock);
        if (!midiEventQueue.empty())
        {
            events.insert(events.end(), midiEventQueue.begin(), midiEventQueue.end());
            midiEventQueue.clear();
        }
    }

    if (wantRec && sessionActive)
    {
        // Loop wrap detection -> Multi-Take Comping automatico!
        if (currentBeatPos + 0.5 < lastPollBeat)
        {
            const double loopEndApprox = std::max(sessionStartBeat + 0.5, lastPollBeat);
            finalizeCurrentTakePass(project, loopEndApprox, true, projectAudioTakesDir, currentSampleRate, preferredNodeId);
            sessionStartBeat = currentBeatPos;
            changed = true;
        }

        // Aggiorna lunghezza e peak live della clip Audio attiva (decimazione in-place oltre 512 picchi)
        if (isAudioWriteActive() && activeAudioClipId.isNotEmpty())
        {
            if (auto* trk = project.findTrackById(activeAudioTrackId))
            {
                for (auto& c : trk->clips)
                {
                    if (c.id == activeAudioClipId)
                    {
                        c.lengthBeats = std::max(0.25, currentBeatPos - c.startBeat);
                        const float pk = latestAudioBlockPeak.exchange(0.0f, std::memory_order_relaxed);
                        sessionMaxAudioPeak = std::max(sessionMaxAudioPeak, pk);
                        if (c.waveformPeaks.size() >= 512)
                        {
                            for (size_t i = 0; i + 1 < c.waveformPeaks.size(); i += 2)
                                c.waveformPeaks[i / 2] = std::max(c.waveformPeaks[i], c.waveformPeaks[i + 1]);
                            c.waveformPeaks.resize(c.waveformPeaks.size() / 2);
                        }
                        c.waveformPeaks.push_back(juce::jlimit(0.02f, 1.0f, pk));
                        changed = true;
                        break;
                    }
                }
            }
        }

        // Processa eventi MIDI registrati
        for (const auto& ev : events)
        {
            const juce::String nodeId = juce::String::fromUTF8(ev.targetNodeId);
            auto* trk = project.findTrackOwningNode(nodeId);
            if (trk == nullptr)
            {
                if (!preferredNodeId.isEmpty())
                    trk = project.findTrackByNodeId(preferredNodeId);
                if (trk == nullptr && !project.tracks.empty())
                    trk = &project.tracks.front();
            }
            if (trk == nullptr)
                continue;

            if (ev.isNoteOn)
            {
                const std::string key = trk->id.toStdString();
                juce::String clipId;
                auto it = activeMidiClipIdsByTrack.find(key);
                if (it != activeMidiClipIdsByTrack.end())
                {
                    clipId = it->second;
                }
                else
                {
                    const double snappedStart = std::floor(ev.beatPos);
                    clipId = createLiveMidiClip(*trk, snappedStart, std::max(4.0, (ev.beatPos - snappedStart) + 1.0));
                }

                openMidiNotes.push_back({ trk->id, clipId, ev.midiNote, ev.velocity, ev.beatPos });
                changed = true;
            }
            else
            {
                // Chiude la nota aperta corrispondente
                for (auto it = openMidiNotes.begin(); it != openMidiNotes.end(); ++it)
                {
                    if (it->trackId == trk->id && it->pitch == ev.midiNote)
                    {
                        if (auto* tPtr = project.findTrackById(it->trackId))
                        {
                            for (auto& c : tPtr->clips)
                            {
                                if (c.id == it->clipId)
                                {
                                    const double relStart = std::max(0.0, it->startBeatAbs - c.startBeat);
                                    const double len = std::max(0.0625, ev.beatPos - it->startBeatAbs);
                                    mimo::data::TimelineMidiNote mn;
                                    mn.id = project.allocateUid();
                                    mn.pitch = it->pitch;
                                    mn.velocity = it->velocity;
                                    mn.startBeat = relStart;
                                    mn.lengthBeats = len;
                                    c.midiNotes.push_back(mn);
                                    c.lengthBeats = std::max(c.lengthBeats, std::ceil((relStart + len) * 2.0) / 2.0);
                                    changed = true;
                                    break;
                                }
                            }
                        }
                        openMidiNotes.erase(it);
                        break;
                    }
                }
            }
        }

        // Espandi dinamicamente tutte le clip MIDI attive mentre la registrazione procede
        for (const auto& kv : activeMidiClipIdsByTrack)
        {
            if (auto* tPtr = project.findTrackById(kv.first))
            {
                for (auto& c : tPtr->clips)
                {
                    if (c.id == kv.second)
                    {
                        const double neededLen = std::max(0.5, currentBeatPos - c.startBeat);
                        if (neededLen > c.lengthBeats)
                        {
                            c.lengthBeats = neededLen;
                            changed = true;
                        }
                        break;
                    }
                }
            }
        }
        lastPollBeat = currentBeatPos;
    }
    else if (!wantRec && sessionActive)
    {
        const double stopBeat = std::max(lastPollBeat, currentBeatPos);
        finalizeCurrentTakePass(project, stopBeat, false, projectAudioTakesDir, currentSampleRate, preferredNodeId);
        changed = true;
    }

    if (changed)
        project.bumpRevision();
    return changed;
}

void TimelineRecorder::forceStop(mimo::data::TimelineProject& project, double currentBeatPos)
{
    if (!sessionActive && !isAudioWriteActive())
        return;
    finalizeCurrentTakePass(project, std::max(lastPollBeat, currentBeatPos), false, {}, 48000.0, {});
    project.bumpRevision();
}

} // namespace mimo::audio
