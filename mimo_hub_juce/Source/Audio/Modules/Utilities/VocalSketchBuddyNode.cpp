#include "VocalSketchBuddyNode.h"
#include "../../SampleBufferCache.h"
#include <algorithm>
#include <cmath>
#include <numeric>

namespace mimo::dsp
{

namespace
{
inline void fftRadix2(std::array<float, 512>& real, std::array<float, 512>& imag) noexcept
{
    constexpr int N = 512;
    int j = 0;
    for (int i = 1; i < N; ++i)
    {
        int bit = N >> 1;
        for (; j & bit; bit >>= 1)
            j ^= bit;
        j ^= bit;
        if (i < j)
        {
            std::swap(real[static_cast<size_t>(i)], real[static_cast<size_t>(j)]);
            std::swap(imag[static_cast<size_t>(i)], imag[static_cast<size_t>(j)]);
        }
    }

    for (int len = 2; len <= N; len <<= 1)
    {
        const float ang = -2.0f * juce::MathConstants<float>::pi / static_cast<float>(len);
        const float wlenR = std::cos(ang);
        const float wlenI = std::sin(ang);
        for (int i = 0; i < N; i += len)
        {
            float wR = 1.0f;
            float wI = 0.0f;
            const int half = len >> 1;
            for (int k = 0; k < half; ++k)
            {
                const int idx1 = i + k;
                const int idx2 = idx1 + half;
                const float uR = real[static_cast<size_t>(idx1)];
                const float uI = imag[static_cast<size_t>(idx1)];
                const float vR = real[static_cast<size_t>(idx2)] * wR - imag[static_cast<size_t>(idx2)] * wI;
                const float vI = real[static_cast<size_t>(idx2)] * wI + imag[static_cast<size_t>(idx2)] * wR;
                real[static_cast<size_t>(idx1)] = uR + vR;
                imag[static_cast<size_t>(idx1)] = uI + vI;
                real[static_cast<size_t>(idx2)] = uR - vR;
                imag[static_cast<size_t>(idx2)] = uI - vI;
                const float nextWR = wR * wlenR - wI * wlenI;
                wI = wR * wlenI + wI * wlenR;
                wR = nextWR;
            }
        }
    }
}

struct SpectralSummary
{
    float rms = 0.0f;
    float zcrRatio = 0.0f;
    float centroidHz = 0.0f;
    float eSub = 0.0f;
    float eLowMid = 0.0f;
    float eMid = 0.0f;
    float eHigh = 0.0f;
    float totalE = 1.0e-9f;
    std::array<float, 256> mag {};
};

inline SpectralSummary analyzeWindow512(const float* data, double sr) noexcept
{
    SpectralSummary out;
    std::array<float, 512> re {};
    std::array<float, 512> im {};

    double sumSq = 0.0;
    int zcr = 0;
    for (int i = 0; i < 512; ++i)
    {
        const float s = data[i];
        sumSq += static_cast<double>(s) * static_cast<double>(s);
        if (i > 0 && ((s >= 0.0f) != (data[i - 1] >= 0.0f)))
            ++zcr;
        const float win = 0.5f * (1.0f - std::cos(2.0f * juce::MathConstants<float>::pi * static_cast<float>(i) / 511.0f));
        re[static_cast<size_t>(i)] = s * win;
    }

    out.rms = static_cast<float>(std::sqrt(sumSq / 512.0));
    out.zcrRatio = static_cast<float>(zcr) / 511.0f;

    fftRadix2(re, im);

    const float binHz = static_cast<float>(sr) / 512.0f;
    double weightedFreq = 0.0;
    double sumMag = 0.0;

    for (int b = 1; b < 256; ++b)
    {
        const float m = std::sqrt(re[static_cast<size_t>(b)] * re[static_cast<size_t>(b)]
                                + im[static_cast<size_t>(b)] * im[static_cast<size_t>(b)]);
        out.mag[static_cast<size_t>(b)] = m;
        const float e = m * m;
        const float hz = static_cast<float>(b) * binHz;
        weightedFreq += static_cast<double>(hz) * static_cast<double>(m);
        sumMag += static_cast<double>(m);
        out.totalE += e;

        if (hz < 180.0f)       out.eSub += e;
        else if (hz < 650.0f)  out.eLowMid += e;
        else if (hz < 3500.0f) out.eMid += e;
        else                   out.eHigh += e;
    }

    out.centroidHz = (sumMag > 1.0e-7) ? static_cast<float>(weightedFreq / sumMag) : 0.0f;
    return out;
}

inline int classifyBeatboxHit(const SpectralSummary& s, const VocalSketchBuddyNode::BeatboxCalibProfile& calib) noexcept
{
    const float subRatio = s.eSub / s.totalE;
    const float lowMidRatio = s.eLowMid / s.totalE;
    const float midRatio = s.eMid / s.totalE;
    const float highRatio = s.eHigh / s.totalE;

    if (s.centroidHz < calib.kickMaxCentroidHz || (subRatio > 0.42f && s.zcrRatio < 0.14f))
        return 0; // Kick
    if (s.centroidHz >= calib.hatMinCentroidHz || highRatio > 0.68f || s.zcrRatio > 0.36f)
        return 3; // Hi-Hat
    if (lowMidRatio > 0.44f && s.zcrRatio < 0.16f && s.centroidHz < 1600.0f)
        return 4; // Perc / Tom
    if (s.centroidHz >= calib.snareMaxCentroidHz * 0.92f && midRatio > 0.48f)
        return 2; // Clap
    return 1;     // Snare
}
} // namespace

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
    livePitchDetector.prepare(48000.0);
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
    livePitchDetector.prepare(sampleRate);
}

void VocalSketchBuddyNode::setParameter(const juce::String& paramKey, float normalizedValue)
{
    const float v = juce::jlimit(0.0f, 1.0f, normalizedValue);
    if (paramKey == "quantize")
        setQuantizeAmount(v);
    else if (paramKey == "mode")
        modeAtomic.store(juce::jlimit(0, 3, static_cast<int>(std::round(v * 3.0f))), std::memory_order_release);
    else if (paramKey == "bpm")
        externalBpm.store(30.0f + v * 270.0f);
    else if (paramKey == "style")
        setSelectedStyleIdx(static_cast<int>(std::round(v * static_cast<float>(styles::getStyleCount()))) - 1);
}

void VocalSketchBuddyNode::setQuantizeAmount(float q)
{
    quantizeAmount.store(juce::jlimit(0.0f, 1.0f, q), std::memory_order_relaxed);
    const juce::ScopedLock sl(resultLock);
    if (!rawNotes.empty() || !rawHits.empty())
    {
        buildGridFromRawLocked();
        inferMelodicFeatures(lastResult);
        inferBarChords(lastResult);
        updateSummaryText(lastResult);
        syncPreviewTableLocked();
    }
}

void VocalSketchBuddyNode::setAutoBpmEnabled(bool enabled)
{
    autoBpmEnabled.store(enabled, std::memory_order_relaxed);
    const juce::ScopedLock sl(resultLock);
    if (!rawNotes.empty() || !rawHits.empty())
    {
        buildGridFromRawLocked();
        inferMelodicFeatures(lastResult);
        inferBarChords(lastResult);
        updateSummaryText(lastResult);
        syncPreviewTableLocked();
    }
}

void VocalSketchBuddyNode::setSelectedStyleIdx(int idx)
{
    const int maxS = std::max(0, styles::getStyleCount() - 1);
    const int clamped = juce::jlimit(-1, maxS, idx);
    selectedStyleIdx.store(clamped, std::memory_order_relaxed);
    const juce::ScopedLock sl(resultLock);
    lastResult.styleIdx = clamped;
}

void VocalSketchBuddyNode::setUserOctaveShift(int shift)
{
    const int clamped = juce::jlimit(-2, 2, shift);
    userOctaveShift.store(clamped, std::memory_order_relaxed);
    octaveShiftAutoAssigned.store(true, std::memory_order_relaxed);
    const juce::ScopedLock sl(resultLock);
    if (!rawNotes.empty() || !rawHits.empty())
    {
        buildGridFromRawLocked();
        inferMelodicFeatures(lastResult);
        inferBarChords(lastResult);
        updateSummaryText(lastResult);
        syncPreviewTableLocked();
    }
}

bool VocalSketchBuddyNode::isMemberEnabled(int idx) const noexcept
{
    if (idx < 0 || idx >= 5) return false;
    return memberEnabled[static_cast<size_t>(idx)].load(std::memory_order_relaxed);
}

void VocalSketchBuddyNode::setMemberEnabled(int idx, bool enabled) noexcept
{
    if (idx >= 0 && idx < 5)
        memberEnabled[static_cast<size_t>(idx)].store(enabled, std::memory_order_relaxed);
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

void VocalSketchBuddyNode::startRecording(bool micCurrentlyRunning) noexcept
{
    playbackActive.store(false, std::memory_order_release);
    midiPreviewActive.store(false, std::memory_order_release);
    playbackResetPending.store(true, std::memory_order_release);
    auditionProgressNorm.store(0.0f, std::memory_order_relaxed);
    captureWritePos.store(0, std::memory_order_release);
    for (auto& b : waveformBins) b.store(0.0f, std::memory_order_relaxed);
    liveMidiNote.store(0, std::memory_order_relaxed);
    liveIsVoiced.store(false, std::memory_order_relaxed);
    liveIsWhistle.store(false, std::memory_order_relaxed);
    liveBeatboxLane.store(-1, std::memory_order_relaxed);

    if (countInEnabledAtomic.load(std::memory_order_relaxed))
    {
        countInBeatIdx = 0;
        countInSampleCounter = 0;
        countInBeepEnv = 1.0f;
        countInBeepPhase = 0.0f;
        countInActive.store(true, std::memory_order_release);
        armingFlag.store(true, std::memory_order_release);
        recordingFlag.store(false, std::memory_order_release);
        statusAtomic.store(static_cast<int>(Status::Arming), std::memory_order_release);
    }
    else if (!micCurrentlyRunning)
    {
        countInActive.store(false, std::memory_order_release);
        armingFlag.store(true, std::memory_order_release);
        recordingFlag.store(false, std::memory_order_release);
        statusAtomic.store(static_cast<int>(Status::Arming), std::memory_order_release);
    }
    else
    {
        countInActive.store(false, std::memory_order_release);
        armingFlag.store(false, std::memory_order_release);
        recordingFlag.store(true, std::memory_order_release);
        statusAtomic.store(static_cast<int>(Status::Recording), std::memory_order_release);
    }
}

void VocalSketchBuddyNode::clearSketch() noexcept
{
    playbackActive.store(false, std::memory_order_release);
    midiPreviewActive.store(false, std::memory_order_release);
    countInActive.store(false, std::memory_order_release);
    playbackResetPending.store(true, std::memory_order_release);
    auditionProgressNorm.store(0.0f, std::memory_order_relaxed);
    armingFlag.store(false, std::memory_order_release);
    recordingFlag.store(false, std::memory_order_release);
    captureWritePos.store(0, std::memory_order_release);
    for (auto& b : waveformBins) b.store(0.0f, std::memory_order_relaxed);
    fullOctaveStepMidi.fill(-1);
    octaveShiftAutoAssigned.store(false, std::memory_order_relaxed);
    userOctaveShift.store(0, std::memory_order_relaxed);
    {
        const juce::ScopedLock sl(resultLock);
        rawNotes.clear();
        rawHits.clear();
        lastResult = TranscriptionResult {};
        lastResult.styleIdx = selectedStyleIdx.load(std::memory_order_relaxed);
        lastError.clear();
        syncPreviewTableLocked();
    }
    statusAtomic.store(static_cast<int>(Status::Empty), std::memory_order_release);
}

void VocalSketchBuddyNode::togglePlaybackRecording() noexcept
{
    midiPreviewActive.store(false, std::memory_order_release);
    if (playbackActive.load(std::memory_order_acquire))
    {
        playbackActive.store(false, std::memory_order_release);
        auditionProgressNorm.store(0.0f, std::memory_order_relaxed);
        return;
    }
    const int count = std::min(captureWritePos.load(std::memory_order_acquire), kMaxCaptureSamples);
    if (count <= 1024)
        return;

    float maxAbs = 0.001f;
    for (int i = 0; i < count; ++i)
        maxAbs = std::max(maxAbs, std::abs(captureBuffer[static_cast<size_t>(i)]));
    playbackNormGain.store(juce::jlimit(0.5f, 3.5f, 0.78f / maxAbs), std::memory_order_relaxed);
    playbackResetPending.store(true, std::memory_order_release);
    playbackActive.store(true, std::memory_order_release);
}

void VocalSketchBuddyNode::stopPlaybackRecording() noexcept
{
    playbackActive.store(false, std::memory_order_release);
    auditionProgressNorm.store(0.0f, std::memory_order_relaxed);
}

void VocalSketchBuddyNode::togglePlaybackMidiPreview() noexcept
{
    playbackActive.store(false, std::memory_order_release);
    if (midiPreviewActive.load(std::memory_order_acquire))
    {
        midiPreviewActive.store(false, std::memory_order_release);
        auditionProgressNorm.store(0.0f, std::memory_order_relaxed);
        return;
    }
    const auto snap = getResultSnapshot();
    if (!snap.valid)
        return;
    midiPreviewResetPending.store(true, std::memory_order_release);
    midiPreviewActive.store(true, std::memory_order_release);
}

void VocalSketchBuddyNode::stopPlaybackMidiPreview() noexcept
{
    midiPreviewActive.store(false, std::memory_order_release);
    auditionProgressNorm.store(0.0f, std::memory_order_relaxed);
}

void VocalSketchBuddyNode::startBeatboxCalibration() noexcept
{
    calibStage.store(0, std::memory_order_relaxed);
    calibHitsInStage.store(0, std::memory_order_relaxed);
    calibSumCentroid.fill(0.0f);
    calibRefractorySamples = 0;
    calibPrevRms = 0.0f;
    calibActive.store(true, std::memory_order_release);
}

void VocalSketchBuddyNode::cancelBeatboxCalibration() noexcept
{
    calibActive.store(false, std::memory_order_release);
}

void VocalSketchBuddyNode::setCalibrationProfile(const BeatboxCalibProfile& p)
{
    const juce::ScopedLock sl(resultLock);
    calibProfile = p;
}

VocalSketchBuddyNode::BeatboxCalibProfile VocalSketchBuddyNode::getCalibrationProfile() const
{
    const juce::ScopedLock sl(resultLock);
    return calibProfile;
}

bool VocalSketchBuddyNode::pullCalibrationCompleted(BeatboxCalibProfile& outProfile)
{
    if (!calibCompletedPending.exchange(false, std::memory_order_acq_rel))
        return false;
    const juce::ScopedLock sl(resultLock);
    outProfile = calibProfile;
    return true;
}

void VocalSketchBuddyNode::feedCalibrationSample(const float* monoSamples, int numSamples, double sr) noexcept
{
    if (numSamples < 64 || monoSamples == nullptr)
        return;
    if (calibRefractorySamples > 0)
    {
        calibRefractorySamples -= numSamples;
        return;
    }

    float sumSq = 0.0f;
    int zcr = 0;
    for (int i = 0; i < numSamples; ++i)
    {
        sumSq += monoSamples[i] * monoSamples[i];
        if (i > 0 && ((monoSamples[i] >= 0.0f) != (monoSamples[i - 1] >= 0.0f)))
            ++zcr;
    }
    const float rms = std::sqrt(sumSq / static_cast<float>(numSamples));
    const float approxCentroid = (static_cast<float>(zcr) / static_cast<float>(std::max(1, numSamples - 1))) * static_cast<float>(sr * 0.5);

    if (rms > 0.045f && rms > calibPrevRms * 1.7f)
    {
        calibRefractorySamples = static_cast<int>(sr * 0.22);
        const int stage = juce::jlimit(0, 2, calibStage.load(std::memory_order_relaxed));
        calibSumCentroid[static_cast<size_t>(stage)] += approxCentroid;
        const int nextHits = calibHitsInStage.load(std::memory_order_relaxed) + 1;
        if (nextHits >= 3)
        {
            if (stage < 2)
            {
                calibStage.store(stage + 1, std::memory_order_relaxed);
                calibHitsInStage.store(0, std::memory_order_relaxed);
            }
            else
            {
                const float kickC  = calibSumCentroid[0] / 3.0f;
                const float snareC = calibSumCentroid[1] / 3.0f;
                const float hatC   = calibSumCentroid[2] / 3.0f;
                BeatboxCalibProfile prof;
                prof.kickMaxCentroidHz  = juce::jlimit(250.0f, 1200.0f, (kickC + snareC) * 0.5f);
                prof.snareMaxCentroidHz = juce::jlimit(1200.0f, 4500.0f, snareC * 1.15f);
                prof.hatMinCentroidHz   = juce::jlimit(2200.0f, 8000.0f, (snareC + hatC) * 0.5f);
                prof.isCalibrated = true;
                {
                    const juce::ScopedTryLock tl(resultLock);
                    if (tl.isLocked())
                        calibProfile = prof;
                }
                calibActive.store(false, std::memory_order_release);
                calibCompletedPending.store(true, std::memory_order_release);
            }
        }
        else
        {
            calibHitsInStage.store(nextHits, std::memory_order_relaxed);
        }
    }
    calibPrevRms = calibPrevRms * 0.7f + rms * 0.3f;
}

void VocalSketchBuddyNode::pushMicBlock(const float* monoSamples, int numSamples, double sourceSampleRate) noexcept
{
    if (monoSamples == nullptr || numSamples <= 0)
        return;

    if (sourceSampleRate > 1000.0)
    {
        const double prevSr = capturedSampleRate.exchange(sourceSampleRate, std::memory_order_relaxed);
        if (std::abs(prevSr - sourceSampleRate) > 1.0)
            livePitchDetector.prepare(sourceSampleRate);
    }

    float pk = 0.0f;
    float sumSq = 0.0f;
    int zcr = 0;
    for (int i = 0; i < numSamples; ++i)
    {
        const float a = std::abs(monoSamples[i]);
        pk = std::max(pk, a);
        sumSq += monoSamples[i] * monoSamples[i];
        if (i > 0 && ((monoSamples[i] >= 0.0f) != (monoSamples[i - 1] >= 0.0f)))
            ++zcr;
    }
    const float prevPk = liveInputPeak.load(std::memory_order_relaxed);
    liveInputPeak.store(std::max(pk, prevPk * 0.85f), std::memory_order_relaxed);

    if (calibActive.load(std::memory_order_acquire))
        feedCalibrationSample(monoSamples, numSamples, sourceSampleRate);

    // Se stavamo aspettando il microfono (e non siamo in count-in), appena arriva audio valido inizia subito!
    if (armingFlag.load(std::memory_order_acquire) && !countInActive.load(std::memory_order_acquire))
    {
        armingFlag.store(false, std::memory_order_release);
        recordingFlag.store(true, std::memory_order_release);
        statusAtomic.store(static_cast<int>(Status::Recording), std::memory_order_release);
    }

    if (!recordingFlag.load(std::memory_order_acquire))
        return;

    // Live pitch & beatbox detection for visual feedback while singing
    const auto pRes = livePitchDetector.processBlock(monoSamples, numSamples);
    liveIsVoiced.store(pRes.isVoiced, std::memory_order_relaxed);
    liveIsWhistle.store(pRes.isWhistle, std::memory_order_relaxed);
    if (pRes.isVoiced)
        liveMidiNote.store(pRes.midiNote, std::memory_order_relaxed);

    const float rms = std::sqrt(sumSq / static_cast<float>(numSamples));
    if (rms > 0.040f && rms > livePrevRms * 1.75f && !pRes.isWhistle)
    {
        const float zcrR = static_cast<float>(zcr) / static_cast<float>(std::max(1, numSamples - 1));
        int lane = (zcrR > 0.28f) ? 3 : (zcrR > 0.12f ? 1 : 0);
        liveBeatboxLane.store(lane, std::memory_order_relaxed);
        liveBeatboxHoldBlocks = 10;
    }
    else if (liveBeatboxHoldBlocks > 0)
    {
        if (--liveBeatboxHoldBlocks == 0)
            liveBeatboxLane.store(-1, std::memory_order_relaxed);
    }
    livePrevRms = livePrevRms * 0.72f + rms * 0.28f;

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

void VocalSketchBuddyNode::processInternalPreviewBlock(float* left, float* right, int numSamples) noexcept
{
    if (midiPreviewResetPending.exchange(false, std::memory_order_acq_rel))
    {
        previewCurrentStep = -1;
        previewSampleAcc = 0.0;
        pvEnv = 0.0f;
        pvGateSamplesLeft = 0;
        pvKickEnv = 0.0f;
        pvSnareEnv = 0.0f;
        pvHatEnv = 0.0f;
    }

    const int sc = std::clamp(previewStepCount.load(std::memory_order_relaxed), 1, kMaxSteps);
    const float bpm = std::max(30.0f, previewBpm.load(std::memory_order_relaxed));
    const double samplesPer16th = (60.0 / static_cast<double>(bpm)) * sampleRate * 0.25;

    for (int i = 0; i < numSamples; ++i)
    {
        if (previewCurrentStep < 0 || previewSampleAcc >= samplesPer16th)
        {
            if (previewCurrentStep >= 0)
                previewSampleAcc -= samplesPer16th;
            previewCurrentStep = (previewCurrentStep + 1) % sc;

            const auto& slot = previewSteps[static_cast<size_t>(previewCurrentStep)];
            const int mn = slot.midiNote.load(std::memory_order_relaxed);
            if (mn >= 0)
            {
                pvFreq = 440.0f * std::pow(2.0f, static_cast<float>(mn - 69) / 12.0f);
                pvEnv = juce::jlimit(0.25f, 1.0f, slot.velocity.load(std::memory_order_relaxed));
                const int lenSteps = std::clamp(slot.lengthSteps.load(std::memory_order_relaxed), 1, 16);
                pvGateSamplesLeft = static_cast<int>(samplesPer16th * static_cast<double>(lenSteps) * 0.92);
            }

            const uint8_t dMask = slot.drumMask.load(std::memory_order_relaxed);
            if ((dMask & 1u) != 0u) { pvKickEnv = 1.0f; pvKickPhase = 0.0f; }
            if ((dMask & 2u) != 0u || (dMask & 4u) != 0u) { pvSnareEnv = 0.9f; }
            if ((dMask & 8u) != 0u || (dMask & 16u) != 0u) { pvHatEnv = 0.65f; }
        }
        previewSampleAcc += 1.0;

        float sig = 0.0f;
        if (pvEnv > 0.0005f)
        {
            pvPhase1 += pvFreq / static_cast<float>(sampleRate);
            if (pvPhase1 >= 1.0f) pvPhase1 -= 1.0f;
            pvPhase2 += (pvFreq * 2.0f) / static_cast<float>(sampleRate);
            if (pvPhase2 >= 1.0f) pvPhase2 -= 1.0f;
            const float tone = 0.72f * std::sin(pvPhase1 * juce::MathConstants<float>::twoPi)
                             + 0.22f * std::sin(pvPhase2 * juce::MathConstants<float>::twoPi);
            sig += tone * pvEnv * 0.28f;
            if (pvGateSamplesLeft > 0)
            {
                --pvGateSamplesLeft;
                pvEnv *= 0.99985f;
            }
            else
            {
                pvEnv *= 0.9965f;
            }
        }

        pvRng = pvRng * 1664525u + 1013904223u;
        const float noise = (static_cast<float>(pvRng & 0xFFFFu) / 32768.0f) - 1.0f;

        if (pvKickEnv > 0.001f)
        {
            const float kf = 48.0f + pvKickEnv * 110.0f;
            pvKickPhase += kf / static_cast<float>(sampleRate);
            if (pvKickPhase >= 1.0f) pvKickPhase -= 1.0f;
            sig += std::sin(pvKickPhase * juce::MathConstants<float>::twoPi) * pvKickEnv * 0.38f;
            pvKickEnv *= 0.9985f;
        }
        if (pvSnareEnv > 0.001f)
        {
            sig += noise * pvSnareEnv * 0.22f;
            pvSnareEnv *= 0.9970f;
        }
        if (pvHatEnv > 0.001f)
        {
            sig += noise * pvHatEnv * 0.14f;
            pvHatEnv *= 0.9935f;
        }

        sig = juce::jlimit(-0.90f, 0.90f, sig);
        left[i] += sig;
        if (right != nullptr)
            right[i] += sig;
    }

    const float prog = (static_cast<float>(std::max(0, previewCurrentStep)) + static_cast<float>(previewSampleAcc / std::max(1.0, samplesPer16th)))
                     / static_cast<float>(sc);
    auditionProgressNorm.store(juce::jlimit(0.0f, 1.0f, prog), std::memory_order_relaxed);
}

void VocalSketchBuddyNode::processBlock(float* left, float* right, int numSamples) noexcept
{
    if (numSamples <= 0)
        return;

    // 0. Count-In metronomo 1 battuta (4 beat) prima della cattura reale
    if (countInActive.load(std::memory_order_acquire) && left != nullptr)
    {
        const float bpm = std::max(40.0f, externalBpm.load(std::memory_order_relaxed));
        const int samplesPerBeat = std::max(1024, static_cast<int>((60.0 / static_cast<double>(bpm)) * sampleRate));
        for (int i = 0; i < numSamples; ++i)
        {
            if (countInSampleCounter == 0 && countInBeatIdx < 4)
                countInBeepEnv = 1.0f;

            float clickSig = 0.0f;
            if (countInBeepEnv > 0.001f)
            {
                const float freq = (countInBeatIdx == 0) ? 1180.0f : 820.0f;
                countInBeepPhase += freq / static_cast<float>(sampleRate);
                if (countInBeepPhase >= 1.0f) countInBeepPhase -= 1.0f;
                clickSig = std::sin(countInBeepPhase * juce::MathConstants<float>::twoPi) * countInBeepEnv * 0.25f;
                countInBeepEnv *= 0.9975f;
            }
            left[i] += clickSig;
            if (right != nullptr) right[i] += clickSig;

            if (++countInSampleCounter >= samplesPerBeat)
            {
                countInSampleCounter = 0;
                if (++countInBeatIdx >= 4)
                {
                    countInActive.store(false, std::memory_order_release);
                    armingFlag.store(false, std::memory_order_release);
                    recordingFlag.store(true, std::memory_order_release);
                    statusAtomic.store(static_cast<int>(Status::Recording), std::memory_order_release);
                    break;
                }
            }
        }
    }

    // 1. Riproduzione A: Voce registrata fedele (resampling lineare/cubico verso AudioEngine)
    if (left != nullptr && playbackActive.load(std::memory_order_acquire))
    {
        if (playbackResetPending.exchange(false, std::memory_order_acq_rel))
            playbackReadPosFloat = 0.0;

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
            left[i] += s;
            if (right != nullptr)
                right[i] += s;
        }
        auditionProgressNorm.store(total > 0 ? juce::jlimit(0.0f, 1.0f, static_cast<float>(playbackReadPosFloat / static_cast<double>(total))) : 0.0f,
                                   std::memory_order_relaxed);
        if (static_cast<int>(playbackReadPosFloat) >= total)
        {
            playbackActive.store(false, std::memory_order_release);
            auditionProgressNorm.store(0.0f, std::memory_order_relaxed);
        }
    }
    // 2. Riproduzione B: Preview MIDI interna fedele
    else if (left != nullptr && midiPreviewActive.load(std::memory_order_acquire))
    {
        processInternalPreviewBlock(left, right, numSamples);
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

            const int fullMidi = fullOctaveStepMidi[static_cast<size_t>(step)];
            if (fullMidi >= 0)
            {
                pendingMidiNote.store(fullMidi, std::memory_order_relaxed);
                pendingMidiVel.store(0.85f, std::memory_order_relaxed);
            }

            const int dStep = step % 16;
            for (int lane = 0; lane < kNumDrumLanes; ++lane)
            {
                if (lastResult.drumGrid[static_cast<size_t>(lane)][static_cast<size_t>(dStep)])
                    pendingDrumTriggers[static_cast<size_t>(lane)].store(true, std::memory_order_relaxed);
            }
        }
    }
}

void VocalSketchBuddyNode::stopRecordingAndAnalyze()
{
    armingFlag.store(false, std::memory_order_release);
    countInActive.store(false, std::memory_order_release);
    recordingFlag.store(false, std::memory_order_release);
    statusAtomic.store(static_cast<int>(Status::Processing), std::memory_order_release);
    if (analysisThread != nullptr)
    {
        analysisThread->stopThread(1500);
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
        lastError = "Registrazione troppo breve: canta o fai beatbox almeno 1 secondo.";
        statusAtomic.store(static_cast<int>(Status::Error), std::memory_order_release);
        return;
    }

    analysisBuffer.assign(captureBuffer.begin(), captureBuffer.begin() + count);
    analyzeBufferDirect(analysisBuffer.data(), count, capSr);
}

void VocalSketchBuddyNode::analyzeBufferDirect(const float* samples, int count, double sr)
{
    if (samples == nullptr || count <= 0 || sr < 8000.0)
    {
        const juce::ScopedLock sl(resultLock);
        lastError = "Buffer audio non valido.";
        statusAtomic.store(static_cast<int>(Status::Error), std::memory_order_release);
        return;
    }

    float maxAbs = 0.0f;
    for (int i = 0; i < count; ++i)
        maxAbs = std::max(maxAbs, std::abs(samples[i]));

    if (maxAbs < 0.004f)
    {
        const juce::ScopedLock sl(resultLock);
        lastError = "Segnale microfono assente o troppo basso — prova ad avvicinarti o alzare il Gain.";
        statusAtomic.store(static_cast<int>(Status::Error), std::memory_order_release);
        return;
    }

    std::vector<TranscribedRawNote> notesOut;
    std::vector<TranscribedRawHit> hitsOut;
    juce::String engineTag = "MPM-DSP";
    bool whistleDetected = false;
    const auto mode = getMode();

    BeatboxCalibProfile calibSnapshot;
    {
        const juce::ScopedLock sl(resultLock);
        calibSnapshot = calibProfile;
    }

    if (mode == SketchMode::Melody || mode == SketchMode::Bass || mode == SketchMode::FullIdea)
    {
        const auto modelFile = VocalOnnxTranscriber::findDefaultModelFile();
        if (!VocalOnnxTranscriber::transcribeMelody(samples, count, sr, modelFile, notesOut, engineTag))
            extractRawMelody(samples, count, sr, notesOut, whistleDetected);
    }

    if (mode == SketchMode::Beatbox || mode == SketchMode::FullIdea)
        extractRawBeatbox(samples, count, sr, calibSnapshot, hitsOut);

    if (mode == SketchMode::FullIdea && !notesOut.empty() && !hitsOut.empty())
    {
        // Separa note melodiche molto brevi che coincidono con transienti di beatbox non vocalizzati
        notesOut.erase(std::remove_if(notesOut.begin(), notesOut.end(), [&](const TranscribedRawNote& n)
        {
            if (n.durationSec > 0.075)
                return false;
            for (const auto& h : hitsOut)
                if (std::abs(h.timeSec - n.startSec) < 0.045)
                    return true;
            return false;
        }), notesOut.end());
    }

    if (notesOut.empty() && hitsOut.empty())
    {
        const juce::ScopedLock sl(resultLock);
        lastError = "Nessuna nota o colpo rilevato — controlla il livello Mic in alto.";
        statusAtomic.store(static_cast<int>(Status::Error), std::memory_order_release);
        return;
    }

    const float estBpm = estimateBpmFromOnsets(notesOut, hitsOut);
    const float estSwing = estimateSwingFromHits(notesOut, hitsOut, estBpm);

    if (whistleDetected && !octaveShiftAutoAssigned.load(std::memory_order_relaxed))
    {
        userOctaveShift.store(-2, std::memory_order_relaxed);
        octaveShiftAutoAssigned.store(true, std::memory_order_relaxed);
    }

    {
        const juce::ScopedLock sl(resultLock);
        rawNotes = std::move(notesOut);
        rawHits = std::move(hitsOut);
        rawEstimatedBpm = estBpm;
        rawEstimatedSwing = estSwing;
        rawWhistleDetected = whistleDetected;
        rawAudioDurationSec = static_cast<double>(count) / sr;
        rawEngineTag = engineTag;

        // Ripristina scala auto prima di ri-inferire
        lastResult.valid = false;
        buildGridFromRawLocked();
        inferHarmony(lastResult);
        inferBarChords(lastResult);
        inferMelodicFeatures(lastResult);
        updateSummaryText(lastResult);
        syncPreviewTableLocked();
        lastError.clear();

        // Imposta toggle default dei compagni in base al ruolo rilevato
        if (lastResult.detectedRole == DetectedRole::Bass)
        {
            memberEnabled[0].store(true, std::memory_order_relaxed);  // Drum
            memberEnabled[1].store(true, std::memory_order_relaxed);  // Bass
            memberEnabled[2].store(true, std::memory_order_relaxed);  // Piano
            memberEnabled[3].store(false, std::memory_order_relaxed); // Guitar
            memberEnabled[4].store(false, std::memory_order_relaxed); // Melody
        }
        else if (lastResult.detectedRole == DetectedRole::Beatbox)
        {
            memberEnabled[0].store(true, std::memory_order_relaxed);
            memberEnabled[1].store(true, std::memory_order_relaxed);
            memberEnabled[2].store(false, std::memory_order_relaxed);
            memberEnabled[3].store(false, std::memory_order_relaxed);
            memberEnabled[4].store(false, std::memory_order_relaxed);
        }
        else
        {
            memberEnabled[0].store(true, std::memory_order_relaxed);
            memberEnabled[1].store(true, std::memory_order_relaxed);
            memberEnabled[2].store(true, std::memory_order_relaxed);
            memberEnabled[3].store(false, std::memory_order_relaxed);
            memberEnabled[4].store(true, std::memory_order_relaxed);
        }
    }

    statusAtomic.store(static_cast<int>(Status::Ready), std::memory_order_release);
}

void VocalSketchBuddyNode::extractRawMelody(const float* data,
                                            int count,
                                            double sr,
                                            std::vector<TranscribedRawNote>& outNotes,
                                            bool& outWhistleDetected)
{
    outNotes.clear();
    outWhistleDetected = false;

    mimo::PitchDetector detector;
    detector.prepare(sr);

    const int hop = std::max(128, static_cast<int>(sr * 0.0055)); // ~5.5 ms hop
    struct FrameNote
    {
        double timeSec = 0.0;
        float midiFloat = 60.0f;
        int midi = 60;
        float env = 0.0f;
        float clarity = 0.0f;
        bool isWhistle = false;
    };

    std::vector<FrameNote> rawFrames;
    rawFrames.reserve(static_cast<size_t>(count / hop + 1));

    int whistleCount = 0;
    for (int pos = 0; pos + hop <= count; pos += hop)
    {
        const auto r = detector.processBlock(data + pos, hop);
        if (r.isVoiced && r.clarity >= 0.56f && r.midiNote >= 28 && r.midiNote <= 106 && r.envelopeCv > 0.025f)
        {
            rawFrames.push_back({ static_cast<double>(pos) / sr, r.midiFloat, r.midiNote, r.envelopeCv, r.clarity, r.isWhistle });
            if (r.isWhistle)
                ++whistleCount;
        }
    }

    if (rawFrames.size() < 3)
        return;

    outWhistleDetected = (whistleCount >= static_cast<int>(rawFrames.size()) * 35 / 100);

    // Pulizia outlier isolati (solo spike di 1 frame, NON piega mai veri salti d'ottava!)
    std::vector<FrameNote> frames = rawFrames;
    for (size_t i = 1; i + 1 < rawFrames.size(); ++i)
    {
        const int dPrev = std::abs(rawFrames[i].midi - rawFrames[i - 1].midi);
        const int dNext = std::abs(rawFrames[i].midi - rawFrames[i + 1].midi);
        const int dSpan = std::abs(rawFrames[i - 1].midi - rawFrames[i + 1].midi);
        if (dPrev >= 10 && dNext >= 10 && dSpan <= 3)
        {
            frames[i].midi = (rawFrames[i - 1].midi + rawFrames[i + 1].midi) / 2;
            frames[i].midiFloat = 0.5f * (rawFrames[i - 1].midiFloat + rawFrames[i + 1].midiFloat);
        }
    }

    // Filtro mediano a 3 frame per stabilizzare micro-jitter
    std::vector<int> smoothMidi(frames.size());
    smoothMidi[0] = frames[0].midi;
    smoothMidi.back() = frames.back().midi;
    for (size_t i = 1; i + 1 < frames.size(); ++i)
    {
        int a = frames[i - 1].midi;
        int b = frames[i].midi;
        int c = frames[i + 1].midi;
        if (a > b) std::swap(a, b);
        if (b > c) std::swap(b, c);
        if (a > b) std::swap(a, b);
        smoothMidi[i] = b;
    }

    double curStart = frames[0].timeSec;
    float curMidiSum = frames[0].midiFloat;
    float maxEnv = frames[0].env;
    float minEnvSincePeak = frames[0].env;
    int runFrames = 1;
    std::vector<int> runPitches { smoothMidi[0] };

    auto flushNote = [&](double endSec)
    {
        const double dur = std::max(0.055, endSec - curStart);
        if (runFrames >= 3 || (runFrames >= 2 && dur >= 0.055))
        {
            std::nth_element(runPitches.begin(), runPitches.begin() + runPitches.size() / 2, runPitches.end());
            const int medMidi = runPitches[runPitches.size() / 2];
            outNotes.push_back({ curStart, dur, medMidi, juce::jlimit(0.35f, 1.0f, maxEnv * 1.25f) });
        }
    };

    for (size_t i = 1; i < frames.size(); ++i)
    {
        const float runAvgMidi = curMidiSum / static_cast<float>(runFrames);
        const bool contiguous = (frames[i].timeSec - frames[i - 1].timeSec) < 0.068;
        const bool samePitch = std::abs(frames[i].midiFloat - runAvgMidi) <= 0.72f;
        const bool rearticulated = contiguous && samePitch
            && (minEnvSincePeak < maxEnv * 0.50f)
            && (frames[i].env > minEnvSincePeak * 1.52f)
            && (runFrames >= 4);

        if (contiguous && samePitch && !rearticulated)
        {
            curMidiSum += frames[i].midiFloat;
            maxEnv = std::max(maxEnv, frames[i].env);
            minEnvSincePeak = std::min(minEnvSincePeak, frames[i].env);
            runPitches.push_back(smoothMidi[i]);
            ++runFrames;
        }
        else
        {
            flushNote(frames[i - 1].timeSec + static_cast<double>(hop) / sr);
            curStart = frames[i].timeSec;
            curMidiSum = frames[i].midiFloat;
            maxEnv = frames[i].env;
            minEnvSincePeak = frames[i].env;
            runFrames = 1;
            runPitches.assign(1, smoothMidi[i]);
        }
    }
    flushNote(frames.back().timeSec + static_cast<double>(hop) / sr);
}

void VocalSketchBuddyNode::extractRawBeatbox(const float* data,
                                             int count,
                                             double sr,
                                             const BeatboxCalibProfile& calib,
                                             std::vector<TranscribedRawHit>& outHits)
{
    outHits.clear();
    constexpr int kWin = 512;
    constexpr int kHop = 128;
    if (count < kWin)
        return;

    const int minRefractorySamples = static_cast<int>(sr * 0.065);
    std::array<float, 256> prevMag {};
    float runningFluxMean = 0.02f;
    float prevRms = 0.0f;
    int lastOnsetSample = -minRefractorySamples;

    for (int pos = 0; pos + kWin <= count; pos += kHop)
    {
        const auto spec = analyzeWindow512(data + pos, sr);
        float flux = 0.0f;
        for (int b = 1; b < 256; ++b)
        {
            const float diff = spec.mag[static_cast<size_t>(b)] - prevMag[static_cast<size_t>(b)];
            if (diff > 0.0f)
            {
                const float hfWeight = 1.0f + (static_cast<float>(b) / 256.0f);
                flux += diff * hfWeight;
            }
            prevMag[static_cast<size_t>(b)] = spec.mag[static_cast<size_t>(b)];
        }
        flux /= 256.0f;

        const bool isOnset = (spec.rms > 0.032f)
                          && (spec.rms > prevRms * 1.45f || flux > runningFluxMean * 2.15f + 0.015f)
                          && ((pos - lastOnsetSample) >= minRefractorySamples);

        if (isOnset)
        {
            lastOnsetSample = pos;
            // Analizza una finestra leggermente centrata sul corpo del colpo se disponibile
            const int bodyPos = std::min(count - kWin, pos + 128);
            const auto bodySpec = (bodyPos > pos) ? analyzeWindow512(data + bodyPos, sr) : spec;
            const int lane = classifyBeatboxHit(bodySpec, calib);
            const double tSec = static_cast<double>(pos) / sr;
            outHits.push_back({ tSec, lane, juce::jlimit(0.38f, 1.0f, spec.rms * 2.6f) });
        }

        runningFluxMean = runningFluxMean * 0.88f + flux * 0.12f;
        prevRms = prevRms * 0.72f + spec.rms * 0.28f;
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

    // Istogramma pesato per candidati BPM [68..172] con tolleranza armonica (1x, 0.5x, 2x)
    float bestBpm = externalBpm.load(std::memory_order_relaxed);
    float bestScore = -1.0f;

    std::vector<double> iois;
    for (size_t i = 0; i < times.size(); ++i)
    {
        for (size_t j = i + 1; j < std::min(times.size(), i + 4); ++j)
        {
            const double dt = times[j] - times[i];
            if (dt >= 0.14 && dt <= 1.8)
                iois.push_back(dt);
        }
    }

    if (iois.empty())
        return bestBpm;

    for (int cand = 68; cand <= 172; ++cand)
    {
        const double beatSec = 60.0 / static_cast<double>(cand);
        float score = 0.0f;
        for (double dt : iois)
        {
            // Controlla multipli 0.25x (16th), 0.5x (8th), 1x (quarter), 2x (half)
            static constexpr double kMults[4] = { 0.25, 0.5, 1.0, 2.0 };
            static constexpr float kWeights[4] = { 0.35f, 0.75f, 1.0f, 0.65f };
            for (int m = 0; m < 4; ++m)
            {
                const double target = beatSec * kMults[m];
                const double relErr = std::abs(dt - target) / target;
                if (relErr < 0.08)
                    score += kWeights[m] * static_cast<float>(1.0 - relErr / 0.08);
            }
        }
        // Leggero bias verso range musicale 82..138 BPM per evitare raddoppi inutili
        if (cand >= 82 && cand <= 138)
            score *= 1.06f;

        if (score > bestScore)
        {
            bestScore = score;
            bestBpm = static_cast<float>(cand);
        }
    }

    return juce::jlimit(60.0f, 180.0f, bestBpm);
}

float VocalSketchBuddyNode::estimateSwingFromHits(const std::vector<TranscribedRawNote>& notes,
                                                  const std::vector<TranscribedRawHit>& hits,
                                                  float bpm) const noexcept
{
    std::vector<double> times;
    for (const auto& h : hits)  times.push_back(h.timeSec);
    for (const auto& n : notes) times.push_back(n.startSec);
    if (times.size() < 4)
        return 0.06f;
    std::sort(times.begin(), times.end());

    const double baseTime = times.front();
    const double stepSec = 60.0 / (std::max(40.0f, bpm) * 4.0);

    double delaySum = 0.0;
    int offbeatCount = 0;
    for (double t : times)
    {
        const double exactStep = (t - baseTime) / stepSec;
        const int nearest = static_cast<int>(std::round(exactStep));
        if ((nearest & 1) == 1)
        {
            const double offset = exactStep - static_cast<double>(nearest);
            if (offset > 0.02 && offset < 0.42)
            {
                delaySum += offset;
                ++offbeatCount;
            }
        }
    }

    if (offbeatCount < 2)
        return 0.04f;
    return juce::jlimit(0.0f, 0.36f, static_cast<float>(delaySum / static_cast<double>(offbeatCount)));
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
    out.estimatedSwing = rawEstimatedSwing;
    out.whistleDetected = rawWhistleDetected;
    out.octaveShift = userOctaveShift.load(std::memory_order_relaxed);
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

    double anchorTime = 0.0;
    if (!rawNotes.empty() && !rawHits.empty())
        anchorTime = std::min(rawNotes.front().startSec, rawHits.front().timeSec);
    else if (!rawNotes.empty())
        anchorTime = rawNotes.front().startSec;
    else if (!rawHits.empty())
        anchorTime = rawHits.front().timeSec;

    if (!rawNotes.empty())
    {
        int minM = 127;
        int maxM = 0;
        for (const auto& ev : rawNotes)
        {
            const int shifted = theory::clampMidi(ev.midiNote + out.octaveShift * 12, 24, 108);
            minM = std::min(minM, shifted);
            maxM = std::max(maxM, shifted);
        }
        out.minMidiNote = minM;
        out.maxMidiNote = maxM;

        // Scegli octaveOffset (0..3 -> finestra 36 pitch da 24 + offset*12 a +35) ottimale per PianoRollNode
        int bestOctOffset = 1;
        int bestInRange = -1;
        for (int oct = 0; oct <= 3; ++oct)
        {
            const int lo = 24 + oct * 12;
            const int hi = lo + 35;
            int inRange = 0;
            for (const auto& ev : rawNotes)
            {
                const int m = theory::clampMidi(ev.midiNote + out.octaveShift * 12, 24, 108);
                if (m >= lo && m <= hi)
                    ++inRange;
            }
            if (inRange > bestInRange)
            {
                bestInRange = inRange;
                bestOctOffset = oct;
            }
        }
        out.octaveOffset = bestOctOffset;

        const double totalEnd = rawNotes.back().startSec + rawNotes.back().durationSec - anchorTime;
        const int neededSteps = static_cast<int>(std::ceil(totalEnd / stepSec));
        out.stepCount = (neededSteps > 32) ? 64 : ((neededSteps > 16) ? 32 : 16);

        for (const auto& ev : rawNotes)
        {
            const double exactStep = (ev.startSec - anchorTime) / stepSec;
            const double roundedStep = std::round(exactStep);
            const double blendedStep = exactStep + static_cast<double>(q) * (roundedStep - exactStep);
            const int step = juce::jlimit(0, out.stepCount - 1, static_cast<int>(std::round(blendedStep)));
            const float micro = juce::jlimit(-0.4f, 0.4f, static_cast<float>((exactStep - static_cast<double>(step)) * (1.0f - q)));
            const int lenSteps = juce::jlimit(1, 16, static_cast<int>(std::round(ev.durationSec / stepSec)));
            const int shiftedMidi = theory::clampMidi(ev.midiNote + out.octaveShift * 12, 24, 108);

            TranscribedNoteEvent ne;
            ne.step = step;
            ne.lengthSteps = lenSteps;
            ne.midiNote = shiftedMidi;
            ne.velocity = ev.velocity;
            ne.microOffset = micro;
            ne.startSec = ev.startSec;
            ne.durationSec = ev.durationSec;
            out.notes.push_back(ne);

            const int pc = ((shiftedMidi % 12) + 12) % 12;
            out.melodyGrid[static_cast<size_t>(pc)][static_cast<size_t>(step)] = true;
            if (fullOctaveStepMidi[static_cast<size_t>(step)] < 0)
                fullOctaveStepMidi[static_cast<size_t>(step)] = shiftedMidi;

            const float denomDur = static_cast<float>(std::max(0.4, rawAudioDurationSec));
            const float sNorm = juce::jlimit(0.0f, 1.0f, static_cast<float>(ev.startSec / denomDur));
            const float eNorm = juce::jlimit(sNorm + 0.012f, 1.0f, static_cast<float>((ev.startSec + ev.durationSec) / denomDur));
            const float pNorm = juce::jlimit(0.05f, 0.95f, static_cast<float>(shiftedMidi - 36) / 48.0f);
            out.overlayNotes.push_back({ sNorm, eNorm, pNorm });
        }
        out.noteCount = static_cast<int>(out.notes.size());
    }

    if (!rawHits.empty())
    {
        for (const auto& h : rawHits)
        {
            const double exactStep = (h.timeSec - anchorTime) / stepSec;
            const double roundedStep = std::round(exactStep);
            const int step = juce::jlimit(0, 31, static_cast<int>(std::round(exactStep + static_cast<double>(q) * (roundedStep - exactStep))));
            const int lane = juce::jlimit(0, kNumDrumLanes - 1, h.lane);
            if (!out.drumGrid[static_cast<size_t>(lane)][static_cast<size_t>(step)])
            {
                out.drumGrid[static_cast<size_t>(lane)][static_cast<size_t>(step)] = true;
                out.drumVel[static_cast<size_t>(lane)][static_cast<size_t>(step)] = h.velocity;
                ++out.drumHitCount;
            }
            const float denomDur = static_cast<float>(std::max(0.4, rawAudioDurationSec));
            out.overlayHits.push_back({ juce::jlimit(0.0f, 1.0f, static_cast<float>(h.timeSec / denomDur)), lane });
        }
    }

    // Rilevamento ruolo musicale
    if (getMode() == SketchMode::Beatbox || (out.noteCount == 0 && out.drumHitCount > 0))
    {
        out.detectedRole = DetectedRole::Beatbox;
    }
    else if (getMode() == SketchMode::Bass || (out.noteCount > 0 && out.maxMidiNote <= 52 && out.drumHitCount == 0))
    {
        out.detectedRole = DetectedRole::Bass;
    }
    else if (out.noteCount > 0 && out.drumHitCount >= 3)
    {
        out.detectedRole = DetectedRole::Hybrid;
    }
    else
    {
        out.detectedRole = DetectedRole::Melody;
    }

    out.valid = (out.noteCount > 0 || out.drumHitCount > 0);
    lastResult = std::move(out);
}

void VocalSketchBuddyNode::inferHarmony(TranscriptionResult& out)
{
    if (out.notes.empty())
        return;

    std::array<float, 12> hist {};
    for (const auto& n : out.notes)
    {
        const int pc = ((n.midiNote % 12) + 12) % 12;
        const float weight = static_cast<float>(std::max(0.1, n.durationSec))
                           * ((n.step % 4 == 0) ? 1.45f : 1.0f);
        hist[static_cast<size_t>(pc)] += weight;
    }

    int bestScoreRoot = 0;
    int bestScale = 0;
    float bestScore = -1.0f;

    for (int root = 0; root < 12; ++root)
    {
        for (int sIdx = 0; sIdx < theory::kNumScales; ++sIdx)
        {
            const auto& sd = theory::getScaleDef(sIdx);
            float score = 0.0f;
            float inScaleSum = 0.0f;
            float totalSum = 0.001f;
            for (int pc = 0; pc < 12; ++pc)
                totalSum += hist[static_cast<size_t>(pc)];

            for (int i = 0; i < sd.length; ++i)
            {
                const int pc = (root + sd.intervals[static_cast<size_t>(i)]) % 12;
                const float w = hist[static_cast<size_t>(pc)];
                inScaleSum += w;
                score += w * (i == 0 ? 2.4f : (i == 4 || (sd.length == 5 && i == 3) ? 1.6f : 1.0f));
            }
            // Penalizza leggermente note fuori scala e preferisci scale a 7 note in caso di parità con pentatonica
            const float outPenalty = (totalSum - inScaleSum) * 1.8f;
            const float prior = (sIdx <= 1) ? 0.15f : (sIdx == 3 || sIdx == 5 ? 0.08f : 0.0f);
            const float finalScore = score - outPenalty + prior;

            if (finalScore > bestScore)
            {
                bestScore = finalScore;
                bestScoreRoot = root;
                bestScale = sIdx;
            }
        }
    }

    out.rootNote = bestScoreRoot;
    out.scaleType = bestScale;
}

void VocalSketchBuddyNode::inferBarChords(TranscriptionResult& out)
{
    const auto& sd = theory::getScaleDef(out.scaleType);
    const bool isMinorFamily = (out.scaleType == 1 || out.scaleType == 2 || out.scaleType == 3
                                || out.scaleType == 4 || out.scaleType == 6 || out.scaleType == 7);

    // Qualità diatoniche standard: 0=Maj, 1=Min, 2=7, 3=Maj7, 4=Min7, 5=Sus4, 6=Dim
    static constexpr std::array<int, 7> kMajQuals { 0, 1, 1, 0, 2, 1, 6 };
    static constexpr std::array<int, 7> kMinQuals { 1, 6, 0, 1, 1, 0, 0 };

    const int stepsPerBar = std::max(1, out.stepCount / 4);
    for (int bar = 0; bar < 4; ++bar)
    {
        const int sStart = bar * stepsPerBar;
        const int sEnd = std::min(out.stepCount, (bar + 1) * stepsPerBar);
        std::array<float, 12> barHist {};
        float barNotesWeight = 0.0f;

        for (const auto& n : out.notes)
        {
            if (n.step >= sStart && n.step < sEnd)
            {
                const int pc = ((n.midiNote % 12) + 12) % 12;
                const float w = static_cast<float>(std::max(0.1, n.durationSec));
                barHist[static_cast<size_t>(pc)] += w;
                barNotesWeight += w;
            }
        }

        if (barNotesWeight < 0.05f)
        {
            const int fallbackDeg = (bar == 0) ? 0 : (bar == 1 ? std::min(sd.length - 1, 3) : (bar == 2 ? std::min(sd.length - 1, 4) : 0));
            out.barChordRoots[static_cast<size_t>(bar)] = (out.rootNote + sd.intervals[static_cast<size_t>(fallbackDeg)]) % 12;
            out.barChordTypes[static_cast<size_t>(bar)] = isMinorFamily ? kMinQuals[static_cast<size_t>(fallbackDeg % 7)]
                                                                        : kMajQuals[static_cast<size_t>(fallbackDeg % 7)];
            continue;
        }

        int bestDeg = 0;
        float bestScore = -1.0f;
        for (int d = 0; d < sd.length; ++d)
        {
            const int cRoot = (out.rootNote + sd.intervals[static_cast<size_t>(d)]) % 12;
            const int qual = isMinorFamily ? kMinQuals[static_cast<size_t>(d % 7)] : kMajQuals[static_cast<size_t>(d % 7)];
            const int third = (cRoot + (qual == 0 || qual == 2 || qual == 3 ? 4 : 3)) % 12;
            const int fifth = (cRoot + (qual == 6 ? 6 : 7)) % 12;
            float score = barHist[static_cast<size_t>(cRoot)] * 3.0f
                        + barHist[static_cast<size_t>(third)] * 2.0f
                        + barHist[static_cast<size_t>(fifth)] * 1.8f;
            if (d == 0 && bar == 0)
                score += 1.5f;
            if (score > bestScore)
            {
                bestScore = score;
                bestDeg = d;
            }
        }
        out.barChordRoots[static_cast<size_t>(bar)] = (out.rootNote + sd.intervals[static_cast<size_t>(bestDeg)]) % 12;
        out.barChordTypes[static_cast<size_t>(bar)] = isMinorFamily ? kMinQuals[static_cast<size_t>(bestDeg % 7)]
                                                                    : kMajQuals[static_cast<size_t>(bestDeg % 7)];
    }
}

void VocalSketchBuddyNode::inferMelodicFeatures(TranscriptionResult& out)
{
    if (out.notes.empty())
    {
        out.detectedDensity = 0.35f;
        out.detectedSpace = 0.45f;
        out.detectedContour = 0;
        return;
    }

    const float sc = static_cast<float>(std::max(1, out.stepCount));
    out.detectedDensity = juce::jlimit(0.15f, 0.95f, static_cast<float>(out.notes.size()) / sc * 2.1f);

    int coveredSteps = 0;
    for (const auto& n : out.notes)
        coveredSteps += n.lengthSteps;
    out.detectedSpace = juce::jlimit(0.10f, 0.85f, 1.0f - static_cast<float>(std::min(out.stepCount, coveredSteps)) / sc);

    if (out.notes.size() >= 3)
    {
        const size_t n = out.notes.size();
        const int firstP = out.notes.front().midiNote;
        const int midP = out.notes[n / 2].midiNote;
        const int lastP = out.notes.back().midiNote;

        if (midP > firstP + 2 && midP > lastP + 2)
            out.detectedContour = 0; // Arco
        else if (lastP > firstP + 3)
            out.detectedContour = 1; // Ascendente
        else if (firstP > lastP + 3)
            out.detectedContour = 2; // Discendente
        else
            out.detectedContour = (n >= 6) ? 4 : 3; // Call & Response / Onda
    }
}

void VocalSketchBuddyNode::updateSummaryText(TranscriptionResult& out)
{
    static const char* kRoleTags[4] = { "Melodia", "Basso", "Beatbox", "Idea" };
    const juce::String keyName = juce::String(theory::getNoteName(out.rootNote)) + " " + juce::String(theory::getScaleName(out.scaleType));
    out.summaryText = juce::String(kRoleTags[static_cast<int>(out.detectedRole)]) + ": "
                    + juce::String(out.noteCount) + " note"
                    + (out.drumHitCount > 0 ? (" • " + juce::String(out.drumHitCount) + " colpi") : "")
                    + " • " + keyName
                    + " • " + juce::String(juce::roundToInt(out.estimatedBpm)) + " BPM";
}

void VocalSketchBuddyNode::syncPreviewTableLocked()
{
    previewStepCount.store(std::clamp(lastResult.stepCount, 1, kMaxSteps), std::memory_order_relaxed);
    previewBpm.store(std::max(30.0f, lastResult.estimatedBpm), std::memory_order_relaxed);

    for (int s = 0; s < kMaxSteps; ++s)
    {
        previewSteps[static_cast<size_t>(s)].midiNote.store(-1, std::memory_order_relaxed);
        previewSteps[static_cast<size_t>(s)].velocity.store(0.85f, std::memory_order_relaxed);
        previewSteps[static_cast<size_t>(s)].lengthSteps.store(1, std::memory_order_relaxed);
        uint8_t dMask = 0u;
        const int ds = s % 32;
        for (int lane = 0; lane < kNumDrumLanes; ++lane)
            if (lastResult.drumGrid[static_cast<size_t>(lane)][static_cast<size_t>(ds)])
                dMask |= static_cast<uint8_t>(1u << lane);
        previewSteps[static_cast<size_t>(s)].drumMask.store(dMask, std::memory_order_relaxed);
    }

    for (const auto& n : lastResult.notes)
    {
        const int s = juce::jlimit(0, kMaxSteps - 1, n.step);
        previewSteps[static_cast<size_t>(s)].midiNote.store(n.midiNote, std::memory_order_relaxed);
        previewSteps[static_cast<size_t>(s)].velocity.store(n.velocity, std::memory_order_relaxed);
        previewSteps[static_cast<size_t>(s)].lengthSteps.store(n.lengthSteps, std::memory_order_relaxed);
    }
}

int VocalSketchBuddyNode::exportBeatboxSlicesToCache(const juce::String& keyPrefix,
                                                     std::array<juce::String, kNumDrumLanes>& outKeys) const
{
    const juce::ScopedLock sl(resultLock);
    const int totalSamples = std::min(captureWritePos.load(std::memory_order_acquire), kMaxCaptureSamples);
    const double sr = std::max(8000.0, capturedSampleRate.load(std::memory_order_acquire));
    if (totalSamples < 512 || rawHits.empty())
        return 0;

    std::array<const TranscribedRawHit*, kNumDrumLanes> bestHits {};
    for (const auto& h : rawHits)
    {
        if (h.lane < 0 || h.lane >= kNumDrumLanes) continue;
        auto*& cur = bestHits[static_cast<size_t>(h.lane)];
        if (cur == nullptr || h.velocity > cur->velocity)
            cur = &h;
    }

    int exported = 0;
    const int sliceLen = std::max(256, static_cast<int>(sr * 0.24)); // 240 ms per colpo
    const int fadeIn = std::max(16, static_cast<int>(sr * 0.002));
    const int fadeOut = std::max(64, static_cast<int>(sr * 0.025));

    for (int lane = 0; lane < kNumDrumLanes; ++lane)
    {
        if (bestHits[static_cast<size_t>(lane)] == nullptr)
            continue;
        const int center = static_cast<int>(bestHits[static_cast<size_t>(lane)]->timeSec * sr);
        const int startIdx = std::max(0, center - static_cast<int>(sr * 0.008));
        const int endIdx = std::min(totalSamples, startIdx + sliceLen);
        const int n = endIdx - startIdx;
        if (n < 128)
            continue;

        juce::AudioBuffer<float> buf(1, n);
        float* dst = buf.getWritePointer(0);
        float pk = 0.001f;
        for (int i = 0; i < n; ++i)
        {
            const float s = captureBuffer[static_cast<size_t>(startIdx + i)];
            dst[i] = s;
            pk = std::max(pk, std::abs(s));
        }
        const float norm = std::min(4.0f, 0.86f / pk);
        for (int i = 0; i < n; ++i)
        {
            float env = 1.0f;
            if (i < fadeIn)
                env = static_cast<float>(i) / static_cast<float>(fadeIn);
            else if (i >= n - fadeOut)
                env = static_cast<float>(n - i) / static_cast<float>(fadeOut);
            dst[i] = juce::jlimit(-0.98f, 0.98f, dst[i] * norm * env);
        }

        const juce::String key = keyPrefix + "-lane" + juce::String(lane);
        mimo::audio::SampleBufferCache::instance().storeRecordedSample(key, buf, sr);
        outKeys[static_cast<size_t>(lane)] = key;
        ++exported;
    }
    return exported;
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
    lastResult.scaleType = juce::jlimit(0, theory::kNumScales - 1, newScaleType);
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
    if (lane < 0 || lane >= kNumDrumLanes)
        return false;
    return pendingDrumTriggers[static_cast<size_t>(lane)].exchange(false, std::memory_order_relaxed);
}

} // namespace mimo::dsp
