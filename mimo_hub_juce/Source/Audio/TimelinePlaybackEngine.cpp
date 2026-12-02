#include "TimelinePlaybackEngine.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace mimo::audio
{

namespace
{
void copyNodeIdFixed(char (&dst)[64], const juce::String& src) noexcept
{
    std::memset(dst, 0, sizeof(dst));
    const auto utf8 = src.toRawUTF8();
    const size_t len = std::min(sizeof(dst) - 1, std::strlen(utf8));
    if (len > 0)
        std::memcpy(dst, utf8, len);
}
} // namespace

TimelinePlaybackEngine::TimelinePlaybackEngine()
{
    activeNotes.resize(256);
}

TimelinePlaybackEngine::~TimelinePlaybackEngine()
{
    activeSnapshot.store(nullptr, std::memory_order_release);
    retiredSnapshots.clear();
}

void TimelinePlaybackEngine::syncFromProject(const mimo::data::TimelineProject& project)
{
    if (project.revision == lastSyncedRevision && !hasPendingAudioLoads && activeSnapshot.load(std::memory_order_acquire) != nullptr)
        return;

    bool pendingAudio = false;
    auto snap = std::make_unique<CompiledSnapshot>();

    bool anySolo = false;
    for (const auto& t : project.tracks)
    {
        if (t.solo)
        {
            anySolo = true;
            break;
        }
    }

    for (const auto& t : project.tracks)
    {
        const bool trackAudible = anySolo ? (t.solo && !t.mute) : !t.mute;
        if (!trackAudible || t.volume <= 0.0001f)
            continue;

        const float clampedPan = juce::jlimit(-1.0f, 1.0f, t.pan);
        const float angle = (clampedPan + 1.0f) * 0.25f * juce::MathConstants<float>::pi;
        const float panL = std::cos(angle) * juce::MathConstants<float>::sqrt2;
        const float panR = std::sin(angle) * juce::MathConstants<float>::sqrt2;

        for (const auto& c : t.clips)
        {
            if (c.muted)
                continue;
            if (c.takeGroupId > 0 && !c.isActiveCompTake)
                continue;

            if (c.type == mimo::data::TimelineClip::Type::Midi || c.type == mimo::data::TimelineClip::Type::Pattern)
            {
                const double cycleLen = (c.looped && c.loopCycleBeats >= 0.25) ? c.loopCycleBeats : c.lengthBeats;
                const int maxCycles = c.looped ? juce::jlimit(1, 256, static_cast<int>(std::ceil(c.lengthBeats / cycleLen))) : 1;
                const char* fbPtr = !t.attachedInstrumentIds.empty() ? t.attachedInstrumentIds.front().toRawUTF8() : "";

                for (int cyc = 0; cyc < maxCycles; ++cyc)
                {
                    const double cycBase = c.startBeat + static_cast<double>(cyc) * cycleLen;
                    if (cycBase >= c.startBeat + c.lengthBeats)
                        break;

                    for (const auto& mn : c.midiNotes)
                    {
                        if (mn.muted)
                            continue;
                        if (c.looped && mn.startBeat >= cycleLen)
                            continue;

                        const double noteRelStart = mn.startBeat - c.offsetBeats;
                        const double noteLen = std::max(0.03125, mn.lengthBeats);
                        if (noteRelStart + noteLen <= 0.0)
                            continue;
                        const double absOn = cycBase + std::max(0.0, noteRelStart);
                        const double absOff = cycBase + noteRelStart + noteLen;
                        if (absOn >= c.startBeat + c.lengthBeats)
                            continue;

                        CompiledMidiEvent evOn;
                        evOn.beatPos = absOn;
                        copyNodeIdFixed(evOn.targetNodeId, t.nodeId);
                        if (fbPtr != nullptr && fbPtr[0] != '\0')
                            copyNodeIdFixed(evOn.fallbackInstId, t.attachedInstrumentIds.front());
                        evOn.pitch = mn.pitch;
                        evOn.velocity = mn.velocity * juce::jlimit(0.0f, 1.5f, t.volume);
                        evOn.isNoteOn = true;
                        snap->midiEvents.push_back(evOn);

                        CompiledMidiEvent evOff;
                        evOff.beatPos = std::min(c.startBeat + c.lengthBeats, std::min(cycBase + cycleLen, absOff));
                        copyNodeIdFixed(evOff.targetNodeId, t.nodeId);
                        if (fbPtr != nullptr && fbPtr[0] != '\0')
                            copyNodeIdFixed(evOff.fallbackInstId, t.attachedInstrumentIds.front());
                        evOff.pitch = mn.pitch;
                        evOff.velocity = 0.0f;
                        evOff.isNoteOn = false;
                        snap->midiEvents.push_back(evOff);
                    }
                }
            }
            else if (c.type == mimo::data::TimelineClip::Type::Audio && c.audioFilePath.isNotEmpty())
            {
                const auto* cached = SampleBufferCache::instance().findCached(c.audioFilePath);
                if (cached != nullptr && !cached->isMissing && cached->numSamples > 0)
                {
                    CompiledAudioClip ac;
                    ac.sample = cached;
                    copyNodeIdFixed(ac.targetNodeId, t.nodeId);
                    ac.startBeat = c.startBeat;
                    ac.lengthBeats = c.lengthBeats;
                    ac.offsetBeats = c.offsetBeats;
                    ac.fadeInBeats = c.fadeInBeats;
                    ac.fadeOutBeats = c.fadeOutBeats;
                    ac.fadeInShape = c.fadeInShape;
                    ac.fadeOutShape = c.fadeOutShape;
                    ac.loopCycleBeats = std::max(0.25, c.loopCycleBeats);
                    ac.looped = c.looped;
                    ac.reverse = c.reverse;
                    ac.pitchRatio = std::pow(2.0f, juce::jlimit(-24.0f, 24.0f, c.pitchSemitones) / 12.0f);
                    ac.gainL = c.gain * t.volume * panL;
                    ac.gainR = c.gain * t.volume * panR;

                    // Rileva overlap su stessa traccia per auto-crossfade smooth
                    for (auto& prevAc : snap->audioClips)
                    {
                        if (prevAc.gainL <= 0.0f && prevAc.gainR <= 0.0f) continue;
                        // Verifica appartenenza approssimativa via track clips overlap check
                        const double prevEnd = prevAc.startBeat + prevAc.lengthBeats;
                        const double curEnd = ac.startBeat + ac.lengthBeats;
                        if (ac.startBeat > prevAc.startBeat && ac.startBeat < prevEnd && curEnd > prevEnd)
                        {
                            // Solo se provengono da clip sovrapposte di questa traccia
                            for (const auto& tc : t.clips)
                            {
                                if (tc.id != c.id && tc.type == mimo::data::TimelineClip::Type::Audio &&
                                    !tc.muted && std::abs(tc.startBeat - prevAc.startBeat) < 1e-4)
                                {
                                    const double xLen = std::min(prevEnd - ac.startBeat, 8.0);
                                    prevAc.autoXfadeOutBeats = std::max(prevAc.autoXfadeOutBeats, xLen);
                                    ac.autoXfadeInBeats = std::max(ac.autoXfadeInBeats, xLen);
                                    break;
                                }
                            }
                        }
                    }

                    snap->audioClips.push_back(ac);
                }
                else if (cached == nullptr && !SampleBufferCache::instance().isFileMissing(c.audioFilePath))
                {
                    pendingAudio = true;
                    const std::string key = c.audioFilePath.toStdString();
                    if (requestedAudioPaths.find(key) == requestedAudioPaths.end())
                    {
                        requestedAudioPaths.insert(key);
                        SampleBufferCache::instance().requestLoadAsync(c.audioFilePath);
                    }
                }
            }
        }
    }

    std::sort(snap->midiEvents.begin(), snap->midiEvents.end(), [](const CompiledMidiEvent& a, const CompiledMidiEvent& b)
    {
        if (std::abs(a.beatPos - b.beatPos) > 1e-7)
            return a.beatPos < b.beatPos;
        return !a.isNoteOn && b.isNoteOn; // NoteOff prima di NoteOn allo stesso tick
    });

    const auto* rawNew = snap.get();
    retiredSnapshots.push_back(std::move(snap));
    activeSnapshot.store(rawNew, std::memory_order_release);
    lastSyncedRevision = project.revision;
    hasPendingAudioLoads = pendingAudio;

    if (retiredSnapshots.size() > 8)
        retiredSnapshots.erase(retiredSnapshots.begin(), retiredSnapshots.end() - 8);
}

void TimelinePlaybackEngine::recordActiveNote(const char* nodeId, const char* fallbackInstId, int pitch) noexcept
{
    for (auto& slot : activeNotes)
    {
        if (!slot.active)
        {
            std::memset(slot.nodeId, 0, sizeof(slot.nodeId));
            std::memset(slot.fallbackInstId, 0, sizeof(slot.fallbackInstId));
            if (nodeId != nullptr)
            {
                const size_t len = std::min(sizeof(slot.nodeId) - 1, std::strlen(nodeId));
                if (len > 0) std::memcpy(slot.nodeId, nodeId, len);
            }
            if (fallbackInstId != nullptr)
            {
                const size_t flen = std::min(sizeof(slot.fallbackInstId) - 1, std::strlen(fallbackInstId));
                if (flen > 0) std::memcpy(slot.fallbackInstId, fallbackInstId, flen);
            }
            slot.pitch = pitch;
            slot.active = true;
            return;
        }
    }
}

void TimelinePlaybackEngine::clearActiveNote(const char* nodeId, int pitch) noexcept
{
    for (auto& slot : activeNotes)
    {
        if (slot.active && slot.pitch == pitch && std::strcmp(slot.nodeId, nodeId) == 0)
        {
            slot.active = false;
            return;
        }
    }
}

void TimelinePlaybackEngine::releaseAllActiveNotes(MidiDispatchFn dispatchFn, void* ctx) noexcept
{
    if (dispatchFn == nullptr)
        return;

    for (auto& slot : activeNotes)
    {
        if (!slot.active)
            continue;
        dispatchFn(ctx, slot.nodeId, slot.fallbackInstId, slot.pitch, 0.0f, false);
        slot.active = false;
    }
}

void TimelinePlaybackEngine::processMidiWindow(double beatStart,
                                               double beatEnd,
                                               bool isPlaying,
                                               bool loopWrapped,
                                               double loopWrapStartBeat,
                                               MidiDispatchFn dispatchFn,
                                               void* ctx) noexcept
{
    if (!isPlaying)
    {
        if (lastWindowEndBeat >= 0.0)
        {
            releaseAllActiveNotes(dispatchFn, ctx);
            lastWindowEndBeat = -1.0;
        }
        return;
    }

    const bool jumped = loopWrapped || (lastWindowEndBeat >= 0.0 && (beatStart + 0.05 < lastWindowEndBeat || (beatStart - lastWindowEndBeat) > 1.0));
    if (jumped)
        releaseAllActiveNotes(dispatchFn, ctx);

    const auto* snap = activeSnapshot.load(std::memory_order_acquire);
    if (snap == nullptr || snap->midiEvents.empty() || dispatchFn == nullptr)
    {
        lastWindowEndBeat = beatEnd;
        return;
    }

    const double winStart = loopWrapped
                                ? std::max(0.0, loopWrapStartBeat - 1e-6)
                                : ((lastWindowEndBeat >= 0.0 && !jumped)
                                       ? std::min(lastWindowEndBeat, beatStart)
                                       : std::max(0.0, beatStart - 1e-6));

    for (const auto& ev : snap->midiEvents)
    {
        if (ev.beatPos >= winStart && ev.beatPos < beatEnd)
        {
            dispatchFn(ctx, ev.targetNodeId, ev.fallbackInstId, ev.pitch, ev.velocity, ev.isNoteOn);
            if (ev.isNoteOn)
                recordActiveNote(ev.targetNodeId, ev.fallbackInstId, ev.pitch);
            else
                clearActiveNote(ev.targetNodeId, ev.pitch);
        }
    }

    lastWindowEndBeat = beatEnd;
}

void TimelinePlaybackEngine::renderSingleAudioClip(const CompiledAudioClip& ac,
                                                   float* outL,
                                                   float* outR,
                                                   int numSamples,
                                                   double sampleRate,
                                                   double bpm,
                                                   double beatStart) noexcept
{
    if (ac.sample == nullptr || ac.sample->numSamples <= 0 || numSamples <= 0 || outL == nullptr)
        return;

    const double safeSr = std::max(8000.0, sampleRate);
    const double beatsPerSec = std::max(20.0, bpm) / 60.0;
    const double beatsPerSample = beatsPerSec / safeSr;
    const double beatEnd = beatStart + static_cast<double>(numSamples) * beatsPerSample;
    const double clipEnd = ac.startBeat + ac.lengthBeats;
    if (beatEnd <= ac.startBeat || beatStart >= clipEnd)
        return;

    const double srcSr = std::max(8000.0, ac.sample->sampleRate);
    const int srcChannels = ac.sample->numChannels;
    const int srcLen = ac.sample->numSamples;
    const float* srcL = ac.sample->buffer.getReadPointer(0);
    const float* srcR = (srcChannels > 1) ? ac.sample->buffer.getReadPointer(1) : srcL;

    const double spanBeats = ac.looped ? ac.loopCycleBeats : ac.lengthBeats;
    const double maxSrcSpanSamples = std::min(static_cast<double>(srcLen - 1),
                                              ((spanBeats + ac.offsetBeats) / beatsPerSec) * srcSr * static_cast<double>(ac.pitchRatio));
    const double declickBeats = std::min(ac.lengthBeats * 0.25, 0.008 * beatsPerSec);

    for (int i = 0; i < numSamples; ++i)
    {
        const double b = beatStart + static_cast<double>(i) * beatsPerSample;
        if (b < ac.startBeat || b >= clipEnd)
            continue;

        const double clipRelBeatRaw = (b - ac.startBeat);
        const double clipRelBeat = (ac.looped && ac.loopCycleBeats >= 0.25)
                                       ? std::fmod(clipRelBeatRaw, ac.loopCycleBeats)
                                       : clipRelBeatRaw;
        const double sampleTimeSec = (clipRelBeat + ac.offsetBeats) / beatsPerSec;
        double srcIdxF = sampleTimeSec * srcSr * static_cast<double>(ac.pitchRatio);
        if (ac.reverse)
            srcIdxF = maxSrcSpanSamples - srcIdxF;
        if (srcIdxF < 0.0 || srcIdxF >= static_cast<double>(srcLen - 1))
            continue;

        const int i0 = static_cast<int>(srcIdxF);
        const float frac = static_cast<float>(srcIdxF - static_cast<double>(i0));
        const float sL = srcL[i0] + (srcL[i0 + 1] - srcL[i0]) * frac;
        const float sR = srcR[i0] + (srcR[i0 + 1] - srcR[i0]) * frac;

        float env = 1.0f;
        if (ac.fadeInBeats > 0.001 && clipRelBeatRaw < ac.fadeInBeats)
            env *= mimo::data::TimelineClip::evaluateFadeCurve(clipRelBeatRaw / ac.fadeInBeats, ac.fadeInShape);
        else if (ac.autoXfadeInBeats <= 0.001 && declickBeats > 1e-6 && clipRelBeatRaw < declickBeats)
            env *= std::sin(static_cast<float>(clipRelBeatRaw / declickBeats) * juce::MathConstants<float>::halfPi);

        if (ac.autoXfadeInBeats > 0.001 && clipRelBeatRaw < ac.autoXfadeInBeats)
            env *= std::sin(static_cast<float>(clipRelBeatRaw / ac.autoXfadeInBeats) * juce::MathConstants<float>::halfPi);

        const double beatsToEnd = clipEnd - b;
        if (ac.fadeOutBeats > 0.001 && beatsToEnd < ac.fadeOutBeats)
            env *= mimo::data::TimelineClip::evaluateFadeCurve(beatsToEnd / ac.fadeOutBeats, ac.fadeOutShape);
        else if (ac.autoXfadeOutBeats <= 0.001 && declickBeats > 1e-6 && beatsToEnd < declickBeats)
            env *= std::sin(static_cast<float>(beatsToEnd / declickBeats) * juce::MathConstants<float>::halfPi);

        if (ac.autoXfadeOutBeats > 0.001 && beatsToEnd < ac.autoXfadeOutBeats)
            env *= std::sin(static_cast<float>(beatsToEnd / ac.autoXfadeOutBeats) * juce::MathConstants<float>::halfPi);

        outL[i] += sL * ac.gainL * env;
        if (outR != nullptr)
            outR[i] += sR * ac.gainR * env;
    }
}

void TimelinePlaybackEngine::processAudioForNode(const char* nodeId,
                                                  float* outL,
                                                  float* outR,
                                                  int numSamples,
                                                  double sampleRate,
                                                  double bpm,
                                                  double beatStart,
                                                  bool isPlaying,
                                                  bool* consumedFlags,
                                                  size_t maxFlags) noexcept
{
    if (!isPlaying || nodeId == nullptr || nodeId[0] == '\0' || numSamples <= 0 || outL == nullptr)
        return;

    const auto* snap = activeSnapshot.load(std::memory_order_acquire);
    if (snap == nullptr || snap->audioClips.empty())
        return;

    for (size_t idx = 0; idx < snap->audioClips.size(); ++idx)
    {
        const auto& ac = snap->audioClips[idx];
        if (std::strcmp(ac.targetNodeId, nodeId) != 0)
            continue;
        if (consumedFlags != nullptr && idx < maxFlags)
            consumedFlags[idx] = true;
        renderSingleAudioClip(ac, outL, outR, numSamples, sampleRate, bpm, beatStart);
    }
}

void TimelinePlaybackEngine::processUnboundAudioBlock(float* outL,
                                                      float* outR,
                                                      int numSamples,
                                                      double sampleRate,
                                                      double bpm,
                                                      double beatStart,
                                                      bool isPlaying,
                                                      const bool* consumedFlags,
                                                      size_t maxFlags) noexcept
{
    if (!isPlaying || numSamples <= 0 || outL == nullptr)
        return;

    const auto* snap = activeSnapshot.load(std::memory_order_acquire);
    if (snap == nullptr || snap->audioClips.empty())
        return;

    for (size_t idx = 0; idx < snap->audioClips.size(); ++idx)
    {
        if (consumedFlags != nullptr && idx < maxFlags && consumedFlags[idx])
            continue;
        renderSingleAudioClip(snap->audioClips[idx], outL, outR, numSamples, sampleRate, bpm, beatStart);
    }
}

void TimelinePlaybackEngine::processAudioBlock(float* outL,
                                               float* outR,
                                               int numSamples,
                                               double sampleRate,
                                               double bpm,
                                               double beatStart,
                                               bool isPlaying) noexcept
{
    processUnboundAudioBlock(outL, outR, numSamples, sampleRate, bpm, beatStart, isPlaying, nullptr, 0);
}

} // namespace mimo::audio
