#include "GlobalTransport.h"
#include <algorithm>
#include <cmath>

namespace mimo::audio
{

GlobalTransport::GlobalTransport()
{
    reset(48000.0);
}

void GlobalTransport::reset(double newSampleRate) noexcept
{
    sr = std::max(8000.0, newSampleRate);
    totalBeatPhase = 0.0;
    countInPhase = 0.0;
    clickEnv = 0.0f;
    clickPhase = 0.0f;
    currentBar.store(1, std::memory_order_release);
    currentBeat.store(1, std::memory_order_release);
    currentSixteenth.store(1, std::memory_order_release);
    atomicBeatPos.store(0.0, std::memory_order_release);
    beatGlow.store(0.0f, std::memory_order_release);
    countInBeatsRemaining.store(0, std::memory_order_release);
}

void GlobalTransport::togglePlay() noexcept
{
    const bool cur = playing.load(std::memory_order_acquire);
    if (cur)
    {
        playing.store(false, std::memory_order_release);
        countInBeatsRemaining.store(0, std::memory_order_release);
        playStateDirty.store(true, std::memory_order_release);
    }
    else
    {
        const bool isRec = recording.load(std::memory_order_acquire);
        const int ciBars = countInBars.load(std::memory_order_acquire);
        if (isRec && ciBars > 0)
        {
            const int bpb = std::max(1, timeSigNum.load(std::memory_order_acquire));
            countInPhase = 0.0;
            countInBeatsRemaining.store(ciBars * bpb, std::memory_order_release);
            triggerClick(true);
        }
        else
        {
            playing.store(true, std::memory_order_release);
            playStateDirty.store(true, std::memory_order_release);
            triggerClick(currentBeat.load(std::memory_order_acquire) == 1);
        }
    }
    syncRevision.fetch_add(1, std::memory_order_acq_rel);
}

void GlobalTransport::setPlaying(bool shouldPlay) noexcept
{
    if (playing.load(std::memory_order_acquire) == shouldPlay)
        return;
    playing.store(shouldPlay, std::memory_order_release);
    if (!shouldPlay)
        countInBeatsRemaining.store(0, std::memory_order_release);
    playStateDirty.store(true, std::memory_order_release);
    syncRevision.fetch_add(1, std::memory_order_acq_rel);
}

void GlobalTransport::stopAndRewind() noexcept
{
    playing.store(false, std::memory_order_release);
    recording.store(false, std::memory_order_release);
    countInBeatsRemaining.store(0, std::memory_order_release);
    rewindToBar1();
    playStateDirty.store(true, std::memory_order_release);
}

void GlobalTransport::rewindToBar1() noexcept
{
    pendingSeekBeat.store(0.0, std::memory_order_release);
    seekDirty.store(true, std::memory_order_release);
    currentBar.store(1, std::memory_order_release);
    currentBeat.store(1, std::memory_order_release);
    currentSixteenth.store(1, std::memory_order_release);
    atomicBeatPos.store(0.0, std::memory_order_release);
    beatGlow.store(1.0f, std::memory_order_release);
    rewindRequested.store(true, std::memory_order_release);
    syncRevision.fetch_add(1, std::memory_order_acq_rel);
}

void GlobalTransport::toggleRecord() noexcept
{
    const bool nextRec = !recording.load(std::memory_order_acquire);
    recording.store(nextRec, std::memory_order_release);
    if (nextRec && !playing.load(std::memory_order_acquire) && countInBeatsRemaining.load(std::memory_order_acquire) <= 0)
    {
        const int ciBars = countInBars.load(std::memory_order_acquire);
        if (ciBars > 0)
        {
            const int bpb = std::max(1, timeSigNum.load(std::memory_order_acquire));
            countInPhase = 0.0;
            countInBeatsRemaining.store(ciBars * bpb, std::memory_order_release);
            triggerClick(true);
        }
        else
        {
            playing.store(true, std::memory_order_release);
            playStateDirty.store(true, std::memory_order_release);
        }
    }
    syncRevision.fetch_add(1, std::memory_order_acq_rel);
}

void GlobalTransport::toggleLoop() noexcept
{
    loopEnabled.store(!loopEnabled.load(std::memory_order_acquire), std::memory_order_release);
    syncRevision.fetch_add(1, std::memory_order_acq_rel);
}

void GlobalTransport::cycleLoopLength() noexcept
{
    const int startB = loopStartBar.load(std::memory_order_acquire);
    const int len = std::max(1, loopEndBar.load(std::memory_order_acquire) - startB);
    int nextLen = 4;
    if (len < 6)       nextLen = 8;
    else if (len < 12) nextLen = 16;
    else               nextLen = 4;
    loopEndBar.store(startB + nextLen, std::memory_order_release);
    syncRevision.fetch_add(1, std::memory_order_acq_rel);
}

void GlobalTransport::seekToBeat(double beatPos) noexcept
{
    const double clamped = std::max(0.0, beatPos);
    pendingSeekBeat.store(clamped, std::memory_order_release);
    seekDirty.store(true, std::memory_order_release);
    const int bpb = std::max(1, timeSigNum.load(std::memory_order_acquire));
    updatePositionCountersLocked(clamped, bpb);
    syncRevision.fetch_add(1, std::memory_order_acq_rel);
}

void GlobalTransport::setLoopRangeBars(int startBar, int endBar) noexcept
{
    const int s = std::max(1, startBar);
    const int e = std::max(s + 1, endBar);
    loopStartBar.store(s, std::memory_order_release);
    loopEndBar.store(e, std::memory_order_release);
    syncRevision.fetch_add(1, std::memory_order_acq_rel);
}

void GlobalTransport::setBpm(float newBpm) noexcept
{
    const float clamped = juce::jlimit(30.0f, 300.0f, newBpm);
    if (std::abs(clamped - bpm.load(std::memory_order_acquire)) > 0.005f)
    {
        bpm.store(clamped, std::memory_order_release);
        bpmOrKeyDirty.store(true, std::memory_order_release);
        syncRevision.fetch_add(1, std::memory_order_acq_rel);
    }
}

void GlobalTransport::nudgeBpm(float delta) noexcept
{
    setBpm(bpm.load(std::memory_order_acquire) + delta);
}

void GlobalTransport::tapTempo() noexcept
{
    const double nowMs = juce::Time::getMillisecondCounterHiRes();
    if (lastTapTimeMs > 0.0)
    {
        const double deltaMs = nowMs - lastTapTimeMs;
        if (deltaMs >= 200.0 && deltaMs <= 2000.0)
        {
            const float measured = static_cast<float>(60000.0 / deltaMs);
            const float cur = bpm.load(std::memory_order_acquire);
            setBpm(std::round((cur * 0.30f + measured * 0.70f) * 2.0f) * 0.5f);
        }
    }
    lastTapTimeMs = nowMs;
}

void GlobalTransport::cycleTimeSignature() noexcept
{
    static constexpr int kNums[5] = { 4, 3, 6, 5, 7 };
    static constexpr int kDens[5] = { 4, 4, 8, 4, 8 };
    const int cur = timeSigNum.load(std::memory_order_acquire);
    int nextIdx = 0;
    for (int i = 0; i < 5; ++i)
    {
        if (kNums[i] == cur)
        {
            nextIdx = (i + 1) % 5;
            break;
        }
    }
    timeSigNum.store(kNums[nextIdx], std::memory_order_release);
    timeSigDen.store(kDens[nextIdx], std::memory_order_release);
    currentBeat.store(juce::jlimit(1, kNums[nextIdx], currentBeat.load(std::memory_order_acquire)), std::memory_order_release);
    syncRevision.fetch_add(1, std::memory_order_acq_rel);
}

void GlobalTransport::cycleKeyRoot(int delta) noexcept
{
    const int cur = projectKeyRoot.load(std::memory_order_acquire);
    const int next = ((cur + delta) % 12 + 12) % 12;
    projectKeyRoot.store(next, std::memory_order_release);
    bpmOrKeyDirty.store(true, std::memory_order_release);
    syncRevision.fetch_add(1, std::memory_order_acq_rel);
}

void GlobalTransport::cycleScale(int delta) noexcept
{
    const int cur = projectScaleIdx.load(std::memory_order_acquire);
    const int next = ((cur + delta) % 6 + 6) % 6;
    projectScaleIdx.store(next, std::memory_order_release);
    bpmOrKeyDirty.store(true, std::memory_order_release);
    syncRevision.fetch_add(1, std::memory_order_acq_rel);
}

void GlobalTransport::setProjectKeyAndScale(int root, int scaleIdx) noexcept
{
    const int nextRoot = ((root % 12) + 12) % 12;
    const int nextScale = juce::jlimit(0, 5, scaleIdx);
    if (projectKeyRoot.load(std::memory_order_acquire) != nextRoot ||
        projectScaleIdx.load(std::memory_order_acquire) != nextScale)
    {
        projectKeyRoot.store(nextRoot, std::memory_order_release);
        projectScaleIdx.store(nextScale, std::memory_order_release);
        bpmOrKeyDirty.store(true, std::memory_order_release);
        syncRevision.fetch_add(1, std::memory_order_acq_rel);
    }
}

void GlobalTransport::toggleMetronome() noexcept
{
    metronomeEnabled.store(!metronomeEnabled.load(std::memory_order_acquire), std::memory_order_release);
    syncRevision.fetch_add(1, std::memory_order_acq_rel);
}

void GlobalTransport::cycleCountInBars() noexcept
{
    const int cur = countInBars.load(std::memory_order_acquire);
    countInBars.store((cur + 1) % 3, std::memory_order_release); // 0 -> 1 -> 2 -> 0
    syncRevision.fetch_add(1, std::memory_order_acq_rel);
}

void GlobalTransport::toggleAmbientSync() noexcept
{
    const bool next = !ambientSyncEnabled.load(std::memory_order_acquire);
    ambientSyncEnabled.store(next, std::memory_order_release);
    if (next)
    {
        bpmOrKeyDirty.store(true, std::memory_order_release);
        playStateDirty.store(true, std::memory_order_release);
    }
    syncRevision.fetch_add(1, std::memory_order_acq_rel);
}

void GlobalTransport::notifyPanicTriggered() noexcept
{
    panicFlash.store(1.0f, std::memory_order_release);
    playing.store(false, std::memory_order_release);
    recording.store(false, std::memory_order_release);
    countInBeatsRemaining.store(0, std::memory_order_release);
    clickEnv = 0.0f;
    syncRevision.fetch_add(1, std::memory_order_acq_rel);
}

void GlobalTransport::triggerClick(bool accent) noexcept
{
    clickFreqHz = accent ? 1320.0f : 880.0f;
    clickPhase = 0.0f;
    clickEnv = accent ? 1.0f : 0.65f;
}

void GlobalTransport::updatePositionCountersLocked(double beatPos, int numBeatsPerBar) noexcept
{
    const long long totalBeatsInt = static_cast<long long>(std::floor(beatPos + 1e-9));
    const int bar = static_cast<int>(totalBeatsInt / std::max(1, numBeatsPerBar)) + 1;
    const int beat = static_cast<int>(totalBeatsInt % std::max(1, numBeatsPerBar)) + 1;
    const double fracBeat = beatPos - std::floor(beatPos);
    const int sixteenth = juce::jlimit(1, 4, static_cast<int>(std::floor(fracBeat * 4.0)) + 1);

    currentBar.store(std::max(1, bar), std::memory_order_release);
    currentBeat.store(juce::jlimit(1, std::max(1, numBeatsPerBar), beat), std::memory_order_release);
    currentSixteenth.store(sixteenth, std::memory_order_release);
    atomicBeatPos.store(std::max(0.0, beatPos), std::memory_order_release);
}

double GlobalTransport::consumePendingSeekBeforeBlock() noexcept
{
    const double seekBeat = pendingSeekBeat.exchange(-1.0, std::memory_order_acq_rel);
    if (seekBeat >= 0.0)
    {
        totalBeatPhase = seekBeat;
        updatePositionCountersLocked(totalBeatPhase, std::max(1, timeSigNum.load(std::memory_order_acquire)));
    }
    return totalBeatPhase;
}

void GlobalTransport::processBlock(float* outL, float* outR, int numSamples, double sampleRate, bool& outRewindTick) noexcept
{
    outRewindTick = false;
    if (numSamples <= 0)
        return;

    sr = std::max(8000.0, sampleRate);
    consumePendingSeekBeforeBlock();
    const float decayBlock = std::exp(-static_cast<float>(numSamples) / static_cast<float>(sr * 0.14));
    beatGlow.store(beatGlow.load(std::memory_order_acquire) * decayBlock, std::memory_order_release);
    panicFlash.store(panicFlash.load(std::memory_order_acquire) * decayBlock, std::memory_order_release);

    const double curBpm = static_cast<double>(juce::jlimit(30.0f, 300.0f, bpm.load(std::memory_order_acquire)));
    const double beatsPerSample = (curBpm / 60.0) / sr;
    const int bpb = std::max(1, timeSigNum.load(std::memory_order_acquire));

    int ciRemaining = countInBeatsRemaining.load(std::memory_order_acquire);
    const bool isPlay = playing.load(std::memory_order_acquire);
    const bool metroOn = metronomeEnabled.load(std::memory_order_acquire) || (ciRemaining > 0);

    // Gestione Count-in prima della registrazione
    if (ciRemaining > 0)
    {
        const double prevCi = countInPhase;
        const double nextCi = countInPhase + beatsPerSample * static_cast<double>(numSamples);
        if (std::floor(nextCi) > std::floor(prevCi))
        {
            ciRemaining--;
            countInBeatsRemaining.store(ciRemaining, std::memory_order_release);
            if (ciRemaining <= 0)
            {
                countInPhase = 0.0;
                playing.store(true, std::memory_order_release);
                playStateDirty.store(true, std::memory_order_release);
                triggerClick(true);
                beatGlow.store(1.0f, std::memory_order_release);
            }
            else
            {
                const bool isBarStart = ((ciRemaining % bpb) == 0);
                triggerClick(isBarStart);
                beatGlow.store(1.0f, std::memory_order_release);
            }
        }
        countInPhase = nextCi;
    }
    else if (isPlay)
    {
        const double prevBeat = totalBeatPhase;
        double nextBeat = prevBeat + beatsPerSample * static_cast<double>(numSamples);

        if (loopEnabled.load(std::memory_order_acquire))
        {
            const int lStart = std::max(1, loopStartBar.load(std::memory_order_acquire));
            const int lEnd = std::max(lStart + 1, loopEndBar.load(std::memory_order_acquire));
            const double loopStartBeats = static_cast<double>((lStart - 1) * bpb);
            const double loopEndBeats = static_cast<double>((lEnd - 1) * bpb);
            if (nextBeat >= loopEndBeats && loopEndBeats > loopStartBeats)
            {
                nextBeat = loopStartBeats + std::fmod(nextBeat - loopStartBeats, loopEndBeats - loopStartBeats);
                outRewindTick = true;
                triggerClick(true);
                beatGlow.store(1.0f, std::memory_order_release);
            }
        }

        if (!outRewindTick && std::floor(nextBeat) > std::floor(prevBeat))
        {
            const long long beatIdx = static_cast<long long>(std::floor(nextBeat));
            const bool isBeat1 = ((beatIdx % std::max(1, bpb)) == 0);
            triggerClick(isBeat1);
            beatGlow.store(1.0f, std::memory_order_release);
        }

        totalBeatPhase = nextBeat;
        updatePositionCountersLocked(totalBeatPhase, bpb);
    }

    // Sintesi click metronomo (inviluppo esponenziale 18 ms)
    if (clickEnv > 0.0005f && metroOn)
    {
        const float vol = metronomeVolume.load(std::memory_order_acquire) * 0.35f;
        const float phaseInc = juce::MathConstants<float>::twoPi * clickFreqHz / static_cast<float>(sr);
        const float envDecay = std::exp(-1.0f / static_cast<float>(sr * 0.018));

        for (int i = 0; i < numSamples; ++i)
        {
            const float s = std::sin(clickPhase) * clickEnv * vol;
            clickPhase += phaseInc;
            if (clickPhase >= juce::MathConstants<float>::twoPi)
                clickPhase -= juce::MathConstants<float>::twoPi;
            clickEnv *= envDecay;

            if (outL != nullptr) outL[i] += s;
            if (outR != nullptr) outR[i] += s;
        }
    }
    else
    {
        clickEnv = 0.0f;
    }
}

GlobalTransport::TransportSnapshot GlobalTransport::getSnapshot() const noexcept
{
    TransportSnapshot s;
    s.playing = playing.load(std::memory_order_acquire);
    s.recording = recording.load(std::memory_order_acquire);
    s.loopEnabled = loopEnabled.load(std::memory_order_acquire);
    s.loopStartBar = loopStartBar.load(std::memory_order_acquire);
    s.loopEndBar = loopEndBar.load(std::memory_order_acquire);
    s.bpm = bpm.load(std::memory_order_acquire);
    s.timeSigNum = timeSigNum.load(std::memory_order_acquire);
    s.timeSigDen = timeSigDen.load(std::memory_order_acquire);
    s.projectKeyRoot = projectKeyRoot.load(std::memory_order_acquire);
    s.projectScaleIdx = projectScaleIdx.load(std::memory_order_acquire);
    s.ambientSyncEnabled = ambientSyncEnabled.load(std::memory_order_acquire);
    s.metronomeEnabled = metronomeEnabled.load(std::memory_order_acquire);
    s.countInBars = countInBars.load(std::memory_order_acquire);
    s.countInBeatsRemaining = countInBeatsRemaining.load(std::memory_order_acquire);
    s.currentBar = currentBar.load(std::memory_order_acquire);
    s.currentBeat = currentBeat.load(std::memory_order_acquire);
    s.currentSixteenth = currentSixteenth.load(std::memory_order_acquire);
    s.beatGlow = beatGlow.load(std::memory_order_acquire);
    s.panicFlash = panicFlash.load(std::memory_order_acquire);
    s.syncRevision = syncRevision.load(std::memory_order_acquire);
    return s;
}

const char* GlobalTransport::getKeyName(int rootIdx) noexcept
{
    static constexpr const char* kKeys[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return kKeys[((rootIdx % 12) + 12) % 12];
}

const char* GlobalTransport::getScaleName(int scaleIdx) noexcept
{
    static constexpr const char* kScales[6] = { "Maj", "Min", "Dor", "Pent", "Blues", "Chrom" };
    return kScales[juce::jlimit(0, 5, scaleIdx)];
}

int GlobalTransport::mapScaleIdxToChordType(int scaleIdx) noexcept
{
    // Allineato a HarmonicDirectorNode / NodeAudioProcessor chordType (0:Maj, 1:Min, 4:Min7/Dor)
    switch (juce::jlimit(0, 5, scaleIdx))
    {
        case 1: return 1; // Min
        case 2: return 4; // Dor -> Min7
        case 3: return 0; // Pent -> Maj
        case 4: return 2; // Blues -> Dom7
        default: return 0; // Maj / Chrom
    }
}

} // namespace mimo::audio
