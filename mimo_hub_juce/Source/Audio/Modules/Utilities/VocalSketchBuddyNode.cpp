#include "VocalSketchBuddyNode.h"
#include <algorithm>
#include <cmath>

namespace mimo::dsp
{

void VocalSketchBuddyNode::AnalysisThread::run()
{
    if (!threadShouldExit())
        owner.runAnalysisOnBackgroundThread();
}

VocalSketchBuddyNode::VocalSketchBuddyNode()
{
    captureBuffer.resize(static_cast<size_t>(kMaxCaptureSamples), 0.0f);
    for (auto& b : waveformBins) b.store(0.0f);
    for (auto& t : pendingDrumTriggers) t.store(false);
    fullOctaveStepMidi.fill(-1);
    analysisThread = std::make_unique<AnalysisThread>(*this);
}

VocalSketchBuddyNode::~VocalSketchBuddyNode()
{
    if (analysisThread != nullptr)
        analysisThread->stopThread(3000);
}

void VocalSketchBuddyNode::reset(double newSampleRate) noexcept
{
    sampleRate = (newSampleRate > 1000.0) ? newSampleRate : 48000.0;
    stepSamplePhase = 0.0;
    currentPlayStep.store(0, std::memory_order_relaxed);
    pendingMidiNote.store(-1, std::memory_order_relaxed);
    for (auto& t : pendingDrumTriggers) t.store(false, std::memory_order_relaxed);
}

void VocalSketchBuddyNode::setParameter(const juce::String& paramKey, float normalizedValue)
{
    const float v = juce::jlimit(0.0f, 1.0f, normalizedValue);
    if (paramKey == "quantize")
        setQuantizeAmount(v);
    else if (paramKey == "mode")
        modeAtomic.store(juce::jlimit(0, 2, static_cast<int>(std::round(v * 2.0f))), std::memory_order_release);
    else if (paramKey == "bpm")
        externalBpm.store(30.0f + v * 270.0f);
    else if (paramKey == "style")
        setSelectedStyleIdx(static_cast<int>(std::round(v * 6.0f)) - 1);
}

void VocalSketchBuddyNode::setQuantizeAmount(float q)
{
    quantizeAmount.store(juce::jlimit(0.0f, 1.0f, q), std::memory_order_relaxed);
    const juce::ScopedLock sl(resultLock);
    if (!rawNotes.empty() || !rawHits.empty())
    {
        buildGridFromRawLocked();
        inferBarChords(lastResult);
        updateSummaryText(lastResult);
    }
}

void VocalSketchBuddyNode::setAutoBpmEnabled(bool enabled)
{
    autoBpmEnabled.store(enabled, std::memory_order_relaxed);
    const juce::ScopedLock sl(resultLock);
    if (!rawNotes.empty() || !rawHits.empty())
    {
        buildGridFromRawLocked();
        inferBarChords(lastResult);
        updateSummaryText(lastResult);
    }
}

void VocalSketchBuddyNode::setSelectedStyleIdx(int idx)
{
    const int clamped = juce::jlimit(-1, 5, idx);
    selectedStyleIdx.store(clamped, std::memory_order_relaxed);
    const juce::ScopedLock sl(resultLock);
    lastResult.styleIdx = clamped;
}

void VocalSketchBuddyNode::setTransportPlaying(bool isPlaying) noexcept
{
    transportPlaying.store(isPlaying, std::memory_order_release);
    if (!isPlaying)
    {
        stepSamplePhase = 0.0;
        currentPlayStep.store(0, std::memory_order_relaxed);
    }
}

void VocalSketchBuddyNode::rewindTransport() noexcept
{
    stepSamplePhase = 0.0;
    currentPlayStep.store(0, std::memory_order_relaxed);
}

void VocalSketchBuddyNode::startRecording() noexcept
{
    playbackActive.store(false, std::memory_order_release);
    playbackReadPosFloat = 0.0;
    captureWritePos.store(0, std::memory_order_release);
    for (auto& b : waveformBins) b.store(0.0f, std::memory_order_relaxed);
    recordingFlag.store(true, std::memory_order_release);
    statusAtomic.store(static_cast<int>(Status::Recording), std::memory_order_release);
}

void VocalSketchBuddyNode::clearSketch() noexcept
{
    playbackActive.store(false, std::memory_order_release);
    playbackReadPosFloat = 0.0;
    recordingFlag.store(false, std::memory_order_release);
    captureWritePos.store(0, std::memory_order_release);
    for (auto& b : waveformBins) b.store(0.0f, std::memory_order_relaxed);
    fullOctaveStepMidi.fill(-1);
    {
        const juce::ScopedLock sl(resultLock);
        rawNotes.clear();
        rawHits.clear();
        lastResult = TranscriptionResult {};
        lastResult.styleIdx = selectedStyleIdx.load(std::memory_order_relaxed);
        lastError.clear();
    }
    statusAtomic.store(static_cast<int>(Status::Empty), std::memory_order_release);
}

void VocalSketchBuddyNode::togglePlaybackRecording() noexcept
{
    if (playbackActive.load(std::memory_order_acquire))
    {
        playbackActive.store(false, std::memory_order_release);
        return;
    }
    const int count = std::min(captureWritePos.load(std::memory_order_acquire), kMaxCaptureSamples);
    if (count <= 1024)
        return;

    float maxAbs = 0.001f;
    for (int i = 0; i < count; ++i)
        maxAbs = std::max(maxAbs, std::abs(captureBuffer[static_cast<size_t>(i)]));
    playbackNormGain.store(juce::jlimit(0.5f, 4.0f, 0.75f / maxAbs), std::memory_order_relaxed);
    playbackReadPosFloat = 0.0;
    playbackActive.store(true, std::memory_order_release);
}

void VocalSketchBuddyNode::stopPlaybackRecording() noexcept
{
    playbackActive.store(false, std::memory_order_release);
}

void VocalSketchBuddyNode::pushMicBlock(const float* monoSamples, int numSamples, double sourceSampleRate) noexcept
{
    if (monoSamples == nullptr || numSamples <= 0)
        return;

    if (sourceSampleRate > 1000.0)
        capturedSampleRate.store(sourceSampleRate, std::memory_order_relaxed);

    float pk = 0.0f;
    for (int i = 0; i < numSamples; ++i)
        pk = std::max(pk, std::abs(monoSamples[i]));
    const float prevPk = liveInputPeak.load(std::memory_order_relaxed);
    liveInputPeak.store(std::max(pk, prevPk * 0.85f), std::memory_order_relaxed);

    if (!recordingFlag.load(std::memory_order_acquire))
        return;

    int wr = captureWritePos.load(std::memory_order_relaxed);
    const int avail = kMaxCaptureSamples - wr;
    const int toCopy = std::min(numSamples, avail);
    for (int i = 0; i < toCopy; ++i)
    {
        captureBuffer[static_cast<size_t>(wr)] = monoSamples[i];
        const int bin = juce::jlimit(0, kWaveformBins - 1, (wr * kWaveformBins) / kMaxCaptureSamples);
        const float curBin = waveformBins[static_cast<size_t>(bin)].load(std::memory_order_relaxed);
        const float a = std::abs(monoSamples[i]);
        if (a > curBin)
            waveformBins[static_cast<size_t>(bin)].store(a, std::memory_order_relaxed);
        ++wr;
    }
    captureWritePos.store(wr, std::memory_order_release);

    if (wr >= kMaxCaptureSamples)
        recordingFlag.store(false, std::memory_order_release);
}

void VocalSketchBuddyNode::processBlock(float* left, float* right, int numSamples) noexcept
{
    if (numSamples <= 0)
        return;

    // Riproduzione audio registrato con resampling lineare verso sampleRate dell'AudioEngine
    if (left != nullptr && playbackActive.load(std::memory_order_acquire))
    {
        const int total = std::min(captureWritePos.load(std::memory_order_acquire), kMaxCaptureSamples);
        const double capSr = std::max(8000.0, capturedSampleRate.load(std::memory_order_relaxed));
        const double outSr = std::max(8000.0, sampleRate);
        const double ratio = capSr / outSr;
        const float gain = playbackNormGain.load(std::memory_order_relaxed);

        for (int i = 0; i < numSamples; ++i)
        {
            float s = 0.0f;
            const int idx0 = static_cast<int>(playbackReadPosFloat);
            if (idx0 >= 0 && idx0 < total)
            {
                const int idx1 = std::min(total - 1, idx0 + 1);
                const float frac = static_cast<float>(playbackReadPosFloat - static_cast<double>(idx0));
                const float raw = captureBuffer[static_cast<size_t>(idx0)] * (1.0f - frac)
                                + captureBuffer[static_cast<size_t>(idx1)] * frac;
                s = juce::jlimit(-0.95f, 0.95f, raw * gain);
                playbackReadPosFloat += ratio;
            }
            left[i] = s;
            if (right != nullptr)
                right[i] = s;
        }
        if (static_cast<int>(playbackReadPosFloat) >= total)
            playbackActive.store(false, std::memory_order_release);
    }

    if (!transportPlaying.load(std::memory_order_acquire))
        return;

    if (statusAtomic.load(std::memory_order_acquire) != static_cast<int>(Status::Ready))
        return;

    const float bpm = std::max(30.0f, externalBpm.load(std::memory_order_relaxed));
    const double samplesPer16th = (60.0 / static_cast<double>(bpm)) * sampleRate * 0.25;
    stepSamplePhase += static_cast<double>(numSamples);

    if (stepSamplePhase >= samplesPer16th)
    {
        stepSamplePhase -= samplesPer16th;
        const juce::ScopedTryLock tl(resultLock);
        if (tl.isLocked() && lastResult.valid)
        {
            const int sc = std::max(1, lastResult.stepCount);
            const int step = (currentPlayStep.load(std::memory_order_relaxed) + 1) % sc;
            currentPlayStep.store(step, std::memory_order_relaxed);

            // Usa prima l'altezza multi-ottava fedele registrata per questo step
            const int fullMidi = fullOctaveStepMidi[static_cast<size_t>(step)];
            if (fullMidi >= 0)
            {
                pendingMidiNote.store(fullMidi, std::memory_order_relaxed);
                pendingMidiVel.store(0.85f, std::memory_order_relaxed);
            }
            else
            {
                for (int n = 0; n < 12; ++n)
                {
                    if (lastResult.melodyGrid[static_cast<size_t>(n)][static_cast<size_t>(step)])
                    {
                        const int midiN = juce::jlimit(0, 127, 36 + lastResult.octaveOffset * 12 + n);
                        pendingMidiNote.store(midiN, std::memory_order_relaxed);
                        pendingMidiVel.store(0.85f, std::memory_order_relaxed);
                        break;
                    }
                }
            }

            const int dStep = step % 16;
            for (int lane = 0; lane < 4; ++lane)
            {
                if (lastResult.drumGrid[static_cast<size_t>(lane)][static_cast<size_t>(dStep)])
                    pendingDrumTriggers[static_cast<size_t>(lane)].store(true, std::memory_order_relaxed);
            }
        }
    }
}

void VocalSketchBuddyNode::stopRecordingAndAnalyze()
{
    recordingFlag.store(false, std::memory_order_release);
    statusAtomic.store(static_cast<int>(Status::Processing), std::memory_order_release);
    if (analysisThread != nullptr)
    {
        analysisThread->stopThread(1000);
        analysisThread->startThread();
    }
}

void VocalSketchBuddyNode::runAnalysisOnBackgroundThread()
{
    const double capSr = std::max(8000.0, capturedSampleRate.load(std::memory_order_acquire));
    const int count = std::min(captureWritePos.load(std::memory_order_acquire), kMaxCaptureSamples);
    if (count < static_cast<int>(capSr * 0.25))
    {
        const juce::ScopedLock sl(resultLock);
        lastError = "Registrazione troppo breve: canticchia almeno 1 secondo.";
        statusAtomic.store(static_cast<int>(Status::Error), std::memory_order_release);
        return;
    }

    float maxAbs = 0.0f;
    for (int i = 0; i < count; ++i)
        maxAbs = std::max(maxAbs, std::abs(captureBuffer[static_cast<size_t>(i)]));

    if (maxAbs < 0.005f)
    {
        const juce::ScopedLock sl(resultLock);
        lastError = "Segnale microfono assente o troppo basso.";
        statusAtomic.store(static_cast<int>(Status::Error), std::memory_order_release);
        return;
    }

    std::vector<TranscribedRawNote> notesOut;
    std::vector<TranscribedRawHit> hitsOut;
    juce::String engineTag = "DSP";
    const auto mode = getMode();

    if (mode == SketchMode::Melody || mode == SketchMode::FullIdea)
    {
        const auto modelFile = VocalOnnxTranscriber::findDefaultModelFile();
        if (!VocalOnnxTranscriber::transcribeMelody(captureBuffer.data(), count, capSr, modelFile, notesOut, engineTag))
            extractRawMelody(captureBuffer.data(), count, capSr, notesOut);
    }

    if (mode == SketchMode::Beatbox || mode == SketchMode::FullIdea)
        extractRawBeatbox(captureBuffer.data(), count, capSr, hitsOut);

    if (notesOut.empty() && hitsOut.empty())
    {
        const juce::ScopedLock sl(resultLock);
        lastError = "Nessuna nota o ritmo rilevato: prova a cantare piu vicino al microfono.";
        statusAtomic.store(static_cast<int>(Status::Error), std::memory_order_release);
        return;
    }

    const float estBpm = estimateBpmFromOnsets(notesOut, hitsOut);

    {
        const juce::ScopedLock sl(resultLock);
        rawNotes = std::move(notesOut);
        rawHits = std::move(hitsOut);
        rawEstimatedBpm = estBpm;
        rawEngineTag = engineTag;
        buildGridFromRawLocked();
        inferHarmony(lastResult);
        inferBarChords(lastResult);
        updateSummaryText(lastResult);
        lastError.clear();
    }

    statusAtomic.store(static_cast<int>(Status::Ready), std::memory_order_release);
}

void VocalSketchBuddyNode::extractRawMelody(const float* data, int count, double sr, std::vector<TranscribedRawNote>& outNotes)
{
    mimo::PitchDetector detector;
    detector.prepare(sr);

    constexpr int kHop = 512;
    struct FrameNote { double timeSec; int midi; float env; };
    std::vector<FrameNote> rawFrames;
    rawFrames.reserve(static_cast<size_t>(count / kHop + 1));

    for (int pos = 0; pos + kHop <= count; pos += kHop)
    {
        const auto r = detector.processBlock(data + pos, kHop);
        if (r.isVoiced && r.midiNote >= 36 && r.midiNote <= 84 && r.envelopeCv > 0.03f)
            rawFrames.push_back({ static_cast<double>(pos) / sr, r.midiNote, r.envelopeCv });
    }

    if (rawFrames.size() < 2)
        return;

    // Filtro mediano a 3 frame + guardia continuità d'ottava
    std::vector<FrameNote> frames = rawFrames;
    for (size_t i = 1; i + 1 < rawFrames.size(); ++i)
    {
        int a = rawFrames[i - 1].midi;
        int b = rawFrames[i].midi;
        int c = rawFrames[i + 1].midi;
        if (a > b) std::swap(a, b);
        if (b > c) std::swap(b, c);
        if (a > b) std::swap(a, b);
        frames[i].midi = b;
    }
    for (size_t i = 1; i < frames.size(); ++i)
    {
        const int diff = frames[i].midi - frames[i - 1].midi;
        if (diff >= 10 && diff <= 14)       frames[i].midi -= 12;
        else if (diff <= -10 && diff >= -14) frames[i].midi += 12;
    }

    int curMidi = frames[0].midi;
    double curStart = frames[0].timeSec;
    float maxEnv = frames[0].env;
    float minEnvSincePeak = frames[0].env;
    int runFrames = 1;

    for (size_t i = 1; i < frames.size(); ++i)
    {
        const bool sameNote = (frames[i].midi == curMidi);
        const bool contiguous = (frames[i].timeSec - frames[i - 1].timeSec) < 0.06;
        const bool rearticulated = sameNote && contiguous
            && (minEnvSincePeak < maxEnv * 0.55f)
            && (frames[i].env > minEnvSincePeak * 1.45f)
            && (runFrames >= 2);

        if (sameNote && contiguous && !rearticulated)
        {
            maxEnv = std::max(maxEnv, frames[i].env);
            minEnvSincePeak = std::min(minEnvSincePeak, frames[i].env);
            ++runFrames;
        }
        else
        {
            if (runFrames >= 2)
                outNotes.push_back({ curStart, std::max(0.08, frames[i - 1].timeSec - curStart), curMidi, juce::jlimit(0.4f, 1.0f, maxEnv * 1.4f) });
            curMidi = frames[i].midi;
            curStart = frames[i].timeSec;
            maxEnv = frames[i].env;
            minEnvSincePeak = frames[i].env;
            runFrames = 1;
        }
    }
    if (runFrames >= 2)
        outNotes.push_back({ curStart, std::max(0.08, frames.back().timeSec - curStart), curMidi, juce::jlimit(0.4f, 1.0f, maxEnv * 1.4f) });
}

void VocalSketchBuddyNode::extractRawBeatbox(const float* data, int count, double sr, std::vector<TranscribedRawHit>& outHits)
{
    constexpr int kWin = 256;
    const int minRefractorySamples = static_cast<int>(sr * 0.09);
    float prevRms = 0.0f;
    int lastOnsetSample = -minRefractorySamples;

    for (int pos = 0; pos + kWin <= count; pos += kWin)
    {
        float sumSq = 0.0f;
        int zcr = 0;
        for (int i = 0; i < kWin; ++i)
        {
            const float s = data[pos + i];
            sumSq += s * s;
            if (i > 0 && ((s >= 0.0f) != (data[pos + i - 1] >= 0.0f)))
                ++zcr;
        }
        const float rms = std::sqrt(sumSq / static_cast<float>(kWin));

        if (rms > 0.045f && rms > prevRms * 1.65f && (pos - lastOnsetSample) >= minRefractorySamples)
        {
            lastOnsetSample = pos;
            const double tSec = static_cast<double>(pos) / sr;
            const float zcrRatio = static_cast<float>(zcr) / static_cast<float>(kWin);

            int lane = 0;
            if (zcrRatio > 0.28f)      lane = 3; // Hi-Hat
            else if (zcrRatio > 0.11f) lane = 1; // Snare
            else                       lane = 0; // Kick

            outHits.push_back({ tSec, lane, juce::jlimit(0.4f, 1.0f, rms * 2.5f) });
        }
        prevRms = prevRms * 0.75f + rms * 0.25f;
    }
}

float VocalSketchBuddyNode::estimateBpmFromOnsets(const std::vector<TranscribedRawNote>& notes,
                                                   const std::vector<TranscribedRawHit>& hits) const noexcept
{
    std::vector<double> times;
    times.reserve(notes.size() + hits.size());
    for (const auto& n : notes) times.push_back(n.startSec);
    for (const auto& h : hits)  times.push_back(h.timeSec);
    std::sort(times.begin(), times.end());

    if (times.size() < 3)
        return externalBpm.load(std::memory_order_relaxed);

    std::vector<float> ioiBpms;
    for (size_t i = 1; i < times.size(); ++i)
    {
        const double dt = times[i] - times[i - 1];
        if (dt < 0.14 || dt > 1.2) continue;
        float b = static_cast<float>(60.0 / dt);
        while (b < 80.0f)  b *= 2.0f;
        while (b > 160.0f) b *= 0.5f;
        ioiBpms.push_back(b);
    }

    if (ioiBpms.empty())
        return externalBpm.load(std::memory_order_relaxed);

    std::nth_element(ioiBpms.begin(), ioiBpms.begin() + ioiBpms.size() / 2, ioiBpms.end());
    return juce::jlimit(60.0f, 180.0f, std::round(ioiBpms[ioiBpms.size() / 2]));
}

void VocalSketchBuddyNode::buildGridFromRawLocked()
{
    const int prevRoot = lastResult.rootNote;
    const int prevScale = lastResult.scaleType;
    const bool hadValid = lastResult.valid;

    TranscriptionResult out;
    out.estimatedBpm = autoBpmEnabled.load(std::memory_order_relaxed)
        ? rawEstimatedBpm
        : externalBpm.load(std::memory_order_relaxed);
    out.engineTag = rawEngineTag;
    out.styleIdx = selectedStyleIdx.load(std::memory_order_relaxed);
    if (hadValid)
    {
        out.rootNote = prevRoot;
        out.scaleType = prevScale;
    }

    fullOctaveStepMidi.fill(-1);
    const double stepSec = 60.0 / (std::max(30.0f, out.estimatedBpm) * 4.0);
    const float q = quantizeAmount.load(std::memory_order_relaxed);

    if (!rawNotes.empty())
    {
        const double baseTime = rawNotes.front().startSec;
        std::vector<int> midis;
        for (const auto& ev : rawNotes) midis.push_back(ev.midiNote);
        std::nth_element(midis.begin(), midis.begin() + midis.size() / 2, midis.end());
        out.octaveOffset = juce::jlimit(0, 3, (midis[midis.size() / 2] - 36) / 12);

        const double totalDur = rawNotes.back().startSec - baseTime;
        const int neededSteps = static_cast<int>(std::ceil(totalDur / stepSec)) + 1;
        out.stepCount = (neededSteps > 32) ? 64 : ((neededSteps > 16) ? 32 : 16);

        for (const auto& ev : rawNotes)
        {
            const double exactStep = (ev.startSec - baseTime) / stepSec;
            const double roundedStep = std::round(exactStep);
            const int step = juce::jlimit(0, out.stepCount - 1,
                                          static_cast<int>(std::round(exactStep + q * (roundedStep - exactStep))));
            const int pc = ((ev.midiNote % 12) + 12) % 12;
            if (!out.melodyGrid[static_cast<size_t>(pc)][static_cast<size_t>(step)])
            {
                out.melodyGrid[static_cast<size_t>(pc)][static_cast<size_t>(step)] = true;
                fullOctaveStepMidi[static_cast<size_t>(step)] = ev.midiNote;
                ++out.noteCount;
            }
        }
    }

    if (!rawHits.empty())
    {
        const double baseHit = rawHits.front().timeSec;
        for (const auto& h : rawHits)
        {
            const double exactStep = (h.timeSec - baseHit) / stepSec;
            const double roundedStep = std::round(exactStep);
            const int step = juce::jlimit(0, 15,
                                          static_cast<int>(std::round(exactStep + q * (roundedStep - exactStep))) % 16);
            if (!out.drumGrid[static_cast<size_t>(h.lane)][static_cast<size_t>(step)])
            {
                out.drumGrid[static_cast<size_t>(h.lane)][static_cast<size_t>(step)] = true;
                ++out.drumHitCount;
            }
        }
    }

    out.valid = (out.noteCount > 0 || out.drumHitCount > 0);
    lastResult = std::move(out);
}

void VocalSketchBuddyNode::inferHarmony(TranscriptionResult& out)
{
    std::array<int, 12> hist {};
    for (int pc = 0; pc < 12; ++pc)
        for (int s = 0; s < out.stepCount; ++s)
            if (out.melodyGrid[static_cast<size_t>(pc)][static_cast<size_t>(s)])
                ++hist[static_cast<size_t>(pc)];

    static constexpr int kMaj[7] = { 0, 2, 4, 5, 7, 9, 11 };
    static constexpr int kMin[7] = { 0, 2, 3, 5, 7, 8, 10 };

    int bestScore = -1;
    for (int root = 0; root < 12; ++root)
    {
        for (int mode = 0; mode < 2; ++mode)
        {
            int score = 0;
            const int* scale = (mode == 0) ? kMaj : kMin;
            for (int i = 0; i < 7; ++i)
            {
                const int pc = (root + scale[i]) % 12;
                score += hist[static_cast<size_t>(pc)] * (i == 0 ? 3 : (i == 4 ? 2 : 1));
            }
            if (score > bestScore)
            {
                bestScore = score;
                out.rootNote = root;
                out.scaleType = mode;
            }
        }
    }
}

void VocalSketchBuddyNode::inferBarChords(TranscriptionResult& out)
{
    static constexpr int kMajDegrees[7] = { 0, 2, 4, 5, 7, 9, 11 };
    static constexpr int kMajQuals[7]   = { 0, 1, 1, 0, 0, 1, 6 }; // Maj, Min, Min, Maj, Maj, Min, Dim
    static constexpr int kMinDegrees[7] = { 0, 2, 3, 5, 7, 8, 10 };
    static constexpr int kMinQuals[7]   = { 1, 6, 0, 1, 1, 0, 0 }; // Min, Dim, Maj, Min, Min, Maj, Maj

    const int* degs  = (out.scaleType == 0) ? kMajDegrees : kMinDegrees;
    const int* quals = (out.scaleType == 0) ? kMajQuals   : kMinQuals;
    const int stepsPerBar = std::max(1, out.stepCount / 4);

    for (int bar = 0; bar < 4; ++bar)
    {
        const int sStart = bar * stepsPerBar;
        const int sEnd = std::min(out.stepCount, (bar + 1) * stepsPerBar);
        std::array<int, 12> barHist {};
        int barNotes = 0;
        for (int s = sStart; s < sEnd; ++s)
        {
            for (int pc = 0; pc < 12; ++pc)
            {
                if (out.melodyGrid[static_cast<size_t>(pc)][static_cast<size_t>(s)])
                {
                    ++barHist[static_cast<size_t>(pc)];
                    ++barNotes;
                }
            }
        }

        if (barNotes == 0)
        {
            const int fallbackDeg = (bar == 0) ? 0 : (bar == 1 ? 3 : (bar == 2 ? 4 : 0));
            out.barChordRoots[static_cast<size_t>(bar)] = (out.rootNote + degs[fallbackDeg]) % 12;
            out.barChordTypes[static_cast<size_t>(bar)] = quals[fallbackDeg];
            continue;
        }

        int bestDeg = 0;
        int bestScore = -1;
        for (int d = 0; d < 7; ++d)
        {
            const int cRoot = (out.rootNote + degs[d]) % 12;
            const int third = (cRoot + (quals[d] == 0 ? 4 : 3)) % 12;
            const int fifth = (cRoot + (quals[d] == 6 ? 6 : 7)) % 12;
            int score = barHist[static_cast<size_t>(cRoot)] * 3
                      + barHist[static_cast<size_t>(third)] * 2
                      + barHist[static_cast<size_t>(fifth)] * 2;
            if (d == 0 && bar == 0) score += 2;
            if (score > bestScore)
            {
                bestScore = score;
                bestDeg = d;
            }
        }
        out.barChordRoots[static_cast<size_t>(bar)] = (out.rootNote + degs[bestDeg]) % 12;
        out.barChordTypes[static_cast<size_t>(bar)] = quals[bestDeg];
    }
}

void VocalSketchBuddyNode::updateSummaryText(TranscriptionResult& out)
{
    static const char* kNoteNames[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    out.summaryText = juce::String(out.noteCount) + " note | "
                    + juce::String(out.drumHitCount) + " colpi | "
                    + juce::String(kNoteNames[out.rootNote % 12]) + (out.scaleType == 0 ? " Magg" : " Min")
                    + " @ " + juce::String(juce::roundToInt(out.estimatedBpm)) + " BPM";
}

float VocalSketchBuddyNode::getRecordedSeconds() const noexcept
{
    const int samples = captureWritePos.load(std::memory_order_acquire);
    const double capSr = std::max(8000.0, capturedSampleRate.load(std::memory_order_relaxed));
    return static_cast<float>(samples) / static_cast<float>(capSr);
}

float VocalSketchBuddyNode::getWaveformBin(int idx) const noexcept
{
    if (idx < 0 || idx >= kWaveformBins)
        return 0.0f;
    return waveformBins[static_cast<size_t>(idx)].load(std::memory_order_relaxed);
}

juce::String VocalSketchBuddyNode::getErrorMessage() const
{
    const juce::ScopedLock sl(resultLock);
    return lastError;
}

VocalSketchBuddyNode::TranscriptionResult VocalSketchBuddyNode::getResultSnapshot() const
{
    const juce::ScopedLock sl(resultLock);
    return lastResult;
}

void VocalSketchBuddyNode::setResultRootAndScale(int newRoot, int newScaleType)
{
    const juce::ScopedLock sl(resultLock);
    lastResult.rootNote = ((newRoot % 12) + 12) % 12;
    lastResult.scaleType = juce::jlimit(0, 1, newScaleType);
    inferBarChords(lastResult);
    updateSummaryText(lastResult);
}

bool VocalSketchBuddyNode::pullMidiNote(int& outMidiNote, float& outVel) noexcept
{
    const int n = pendingMidiNote.exchange(-1, std::memory_order_relaxed);
    if (n >= 0)
    {
        outMidiNote = n;
        outVel = pendingMidiVel.load(std::memory_order_relaxed);
        return true;
    }
    return false;
}

bool VocalSketchBuddyNode::pullDrumTrigger(int lane) noexcept
{
    if (lane < 0 || lane >= 4)
        return false;
    return pendingDrumTriggers[static_cast<size_t>(lane)].exchange(false, std::memory_order_relaxed);
}

} // namespace mimo::dsp
