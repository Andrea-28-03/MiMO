#define JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED 1
#define JUCE_STANDALONE_APPLICATION 1
#define JUCE_MODAL_LOOPS_PERMITTED 0

#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>

#include "../Source/Audio/MicCaptureBus.h"
#include "../Source/Audio/PitchDetector.h"
#include "../Source/Audio/Modules/Utilities/VocalSketchBuddyNode.h"
#include "../Source/Audio/Modules/Utilities/VocalBuddyMatcher.h"

#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>

namespace
{
constexpr double kPi = 3.14159265358979323846;

double estimateZeroCrossFreq(const float* buf, int n, double sr)
{
    int crossings = 0;
    int firstIdx = -1;
    int lastIdx = -1;
    for (int i = 1; i < n; ++i)
    {
        if (buf[i - 1] < 0.0f && buf[i] >= 0.0f)
        {
            if (firstIdx < 0) firstIdx = i;
            lastIdx = i;
            ++crossings;
        }
    }
    if (crossings <= 2 || lastIdx <= firstIdx)
        return 0.0;
    const double cycles = static_cast<double>(crossings - 1);
    const double sec = static_cast<double>(lastIdx - firstIdx) / sr;
    return cycles / sec;
}

void testMicCaptureBusResampling(double srcSr, double dstSr, int seconds)
{
    mimo::audio::MicCaptureBus bus;
    mimo::audio::MicCaptureBus::Consumer c1, c2, c3, c4;
    uint64_t rawCursor = 0;

    const double testFreq = 440.0;
    const int srcBlock = 256;
    const int dstBlock = 256;
    const int totalSrcSamples = static_cast<int>(srcSr * seconds);

    double srcPhase = 0.0;
    double dstClockAccum = 0.0;
    std::vector<float> inBuf(static_cast<size_t>(srcBlock), 0.0f);
    std::vector<float> out1(static_cast<size_t>(dstBlock), 0.0f);
    std::vector<float> out2(static_cast<size_t>(dstBlock), 0.0f);
    std::vector<float> out3(static_cast<size_t>(dstBlock), 0.0f);
    std::vector<float> out4(static_cast<size_t>(dstBlock), 0.0f);
    std::vector<float> rawOut(4096, 0.0f);

    std::vector<float> lastSecSamples;
    lastSecSamples.reserve(static_cast<size_t>(dstSr));

    int pushedTotal = 0;
    int goodBlocks = 0;
    int totalDstBlocks = 0;

    while (pushedTotal < totalSrcSamples)
    {
        for (int i = 0; i < srcBlock; ++i)
        {
            inBuf[static_cast<size_t>(i)] = 0.5f * static_cast<float>(std::sin(2.0 * kPi * testFreq * srcPhase / srcSr));
            srcPhase += 1.0;
        }
        const float* chans[1] = { inBuf.data() };
        bus.pushBlock(chans, 1, srcBlock, srcSr);
        pushedTotal += srcBlock;

        dstClockAccum += (static_cast<double>(srcBlock) / srcSr) * dstSr;
        while (dstClockAccum >= static_cast<double>(dstBlock))
        {
            dstClockAccum -= static_cast<double>(dstBlock);
            const int n1 = c1.readResampled(bus, out1.data(), dstBlock, dstSr);
            const int n2 = c2.readResampled(bus, out2.data(), dstBlock, dstSr);
            const int n3 = c3.readResampled(bus, out3.data(), dstBlock, dstSr);
            const int n4 = c4.readResampled(bus, out4.data(), dstBlock, dstSr);
            ++totalDstBlocks;
            if (n1 == dstBlock && n2 == dstBlock && n3 == dstBlock && n4 == dstBlock)
                ++goodBlocks;

            for (int i = 0; i < dstBlock; ++i)
            {
                assert(std::isfinite(out1[static_cast<size_t>(i)]));
                assert(std::abs(out1[static_cast<size_t>(i)] - out2[static_cast<size_t>(i)]) < 1.0e-5f);
            }

            if (pushedTotal > totalSrcSamples - static_cast<int>(srcSr * 1.2))
                lastSecSamples.insert(lastSecSamples.end(), out1.begin(), out1.end());
        }

        double outSr = 0.0;
        bus.readRaw(rawCursor, rawOut.data(), static_cast<int>(rawOut.size()), outSr);
        assert(std::abs(outSr - srcSr) < 1.0);
    }

    const double measuredFreq = estimateZeroCrossFreq(lastSecSamples.data(), static_cast<int>(lastSecSamples.size()), dstSr);
    const double relErr = std::abs(measuredFreq - testFreq) / testFreq;
    std::printf("[MicCaptureBus %.0f->%.0f] goodBlocks=%d/%d measuredFreq=%.2f Hz (err=%.3f%%)\n",
                srcSr, dstSr, goodBlocks, totalDstBlocks, measuredFreq, relErr * 100.0);
    assert(goodBlocks >= totalDstBlocks - 5);
    assert(relErr < 0.01);
}

void testMicCaptureBusAutoChannel()
{
    mimo::audio::MicCaptureBus bus;
    bus.setChannelMode(0); // Auto
    std::vector<float> ch0(512, 0.0f);
    std::vector<float> ch1(512, 0.0f);
    std::vector<float> mono(512, 0.0f);
    for (int i = 0; i < 512; ++i)
        ch1[static_cast<size_t>(i)] = 0.4f * static_cast<float>(std::sin(2.0 * kPi * 330.0 * i / 48000.0));

    const float* chans[2] = { ch0.data(), ch1.data() };
    for (int k = 0; k < 4; ++k)
        bus.pushBlock(chans, 2, 512, 48000.0, mono.data(), 512);

    float pk = 0.0f;
    for (float s : mono) pk = std::max(pk, std::abs(s));
    std::printf("[MicCaptureBus AutoCh2] monoPeak=%.3f\n", pk);
    assert(pk > 0.25f);
}

void testPitchDetectorCase(double freqHz, int expectedMidi, bool harmonicVoice, bool expectWhistle, double vibratoCents = 0.0)
{
    const double sr = 48000.0;
    mimo::PitchDetector pd;
    pd.prepare(sr);

    const int nTotal = 4096;
    std::vector<float> buf(static_cast<size_t>(nTotal), 0.0f);
    double phase = 0.0;
    for (int i = 0; i < nTotal; ++i)
    {
        const double vib = (vibratoCents > 0.0)
            ? std::pow(2.0, (vibratoCents * std::sin(2.0 * kPi * 5.5 * i / sr)) / 1200.0)
            : 1.0;
        const double f = freqHz * vib;
        phase += f / sr;
        double s = 0.55 * std::sin(2.0 * kPi * phase);
        if (harmonicVoice)
        {
            s += 0.25 * std::sin(2.0 * kPi * phase * 2.0);
            s += 0.12 * std::sin(2.0 * kPi * phase * 3.0);
        }
        buf[static_cast<size_t>(i)] = static_cast<float>(s);
    }

    mimo::PitchDetector::Result lastRes;
    for (int pos = 0; pos + 256 <= nTotal; pos += 256)
        lastRes = pd.processBlock(buf.data() + pos, 256);

    std::printf("[PitchDetector %.1f Hz] voiced=%d midi=%d (exp=%d) clarity=%.2f whistle=%d (exp=%d)\n",
                freqHz, lastRes.isVoiced ? 1 : 0, lastRes.midiNote, expectedMidi,
                lastRes.clarity, lastRes.isWhistle ? 1 : 0, expectWhistle ? 1 : 0);
    std::fflush(stdout);

    assert(lastRes.isVoiced);
    assert(lastRes.midiNote == expectedMidi);
    if (expectWhistle)
        assert(lastRes.isWhistle);
}

void testVocalSketchAndMatcher()
{
    mimo::dsp::VocalSketchBuddyNode node;
    const double sr = 48000.0;

    // 1. Melodia multi-ottava fedele: A3 (57) -> A4 (69) -> E5 (76) -> A3 (57), 0.5s ciascuna = 2.0s @ 120 BPM
    const int segLen = static_cast<int>(sr * 0.50);
    const std::array<double, 4> freqs { 220.0, 440.0, 659.255, 220.0 };
    const std::array<int, 4> expMidis { 57, 69, 76, 57 };
    std::vector<float> melBuf(static_cast<size_t>(segLen * 4), 0.0f);

    for (int seg = 0; seg < 4; ++seg)
    {
        const double f = freqs[static_cast<size_t>(seg)];
        for (int i = 0; i < segLen; ++i)
        {
            const double env = (i < 400) ? (i / 400.0) : ((i > segLen - 1200) ? (segLen - i) / 1200.0 : 1.0);
            const double s = env * (0.55 * std::sin(2.0 * kPi * f * i / sr)
                                  + 0.22 * std::sin(2.0 * kPi * f * 2.0 * i / sr));
            melBuf[static_cast<size_t>(seg * segLen + i)] = static_cast<float>(s);
        }
    }

    node.setMode(mimo::dsp::VocalSketchBuddyNode::SketchMode::Melody);
    node.analyzeBufferDirect(melBuf.data(), static_cast<int>(melBuf.size()), sr);
    const auto res = node.getResultSnapshot();

    std::printf("[VocalSketch Melody] valid=%d notes=%d minMidi=%d maxMidi=%d bpm=%.1f summary=%s\n",
                res.valid ? 1 : 0, res.noteCount, res.minMidiNote, res.maxMidiNote,
                res.estimatedBpm, res.summaryText.toRawUTF8());
    std::fflush(stdout);

    assert(res.valid);
    assert(res.noteCount >= 4);
    assert(res.maxMidiNote - res.minMidiNote >= 17); // Vero salto A3->E5 preservato senza folding!
    bool foundA3 = false, foundA4 = false, foundE5 = false;
    bool hasLongNote = false;
    for (const auto& n : res.notes)
    {
        if (n.midiNote == expMidis[0]) foundA3 = true;
        if (n.midiNote == expMidis[1]) foundA4 = true;
        if (n.midiNote == expMidis[2]) foundE5 = true;
        if (n.lengthSteps >= 2) hasLongNote = true;
    }
    assert(foundA3 && foundA4 && foundE5);
    assert(hasLongNote);

    const auto match = mimo::dsp::VocalBuddyMatcher::analyze(res);
    std::printf("[VocalBuddyMatcher] top=%s(%d%%) isOriginal=%d\n",
                match.topStyles[0].name.toRawUTF8(), match.topStyles[0].score0to100,
                match.isOriginalIdea ? 1 : 0);
    std::fflush(stdout);
    assert(match.numTopStyles >= 3);
    assert(match.isOriginalIdea); // span 19 semitones > 15 -> original idea

    // 2. Beatbox 5-lane test (Kick @ 75 Hz, Snare @ mid-noise ~1.6 kHz, Hi-Hat @ high-diff noise)
    std::vector<float> beatBuf(static_cast<size_t>(sr * 2.0), 0.0f);
    uint32_t rng = 9876543u;
    auto addKick = [&](int startIdx)
    {
        for (int i = 0; i < 4000; ++i)
        {
            const float env = std::exp(-static_cast<float>(i) / 900.0f);
            const float f = 65.0f + 70.0f * env;
            beatBuf[static_cast<size_t>(startIdx + i)] += 0.75f * env * std::sin(2.0f * static_cast<float>(kPi) * f * i / static_cast<float>(sr));
        }
    };
    auto addSnare = [&](int startIdx)
    {
        float lp1 = 0.0f, lp2 = 0.0f;
        for (int i = 0; i < 3200; ++i)
        {
            rng = rng * 1664525u + 1013904223u;
            const float n = (static_cast<float>(rng & 0xFFFFu) / 32768.0f) - 1.0f;
            lp1 = lp1 * 0.78f + n * 0.22f;
            lp2 = lp2 * 0.78f + lp1 * 0.22f; // mid-band snare burst + 190 Hz body
            const float body = 0.35f * std::sin(2.0f * static_cast<float>(kPi) * 190.0f * i / static_cast<float>(sr));
            const float env = std::exp(-static_cast<float>(i) / 700.0f);
            beatBuf[static_cast<size_t>(startIdx + i)] += env * (body + 0.95f * lp2);
        }
    };
    auto addHat = [&](int startIdx)
    {
        float prev = 0.0f;
        for (int i = 0; i < 1800; ++i)
        {
            rng = rng * 1664525u + 1013904223u;
            const float n = (static_cast<float>(rng & 0xFFFFu) / 32768.0f) - 1.0f;
            const float hp = n - prev * 0.95f; prev = n; // sharp HF
            const float env = std::exp(-static_cast<float>(i) / 350.0f);
            beatBuf[static_cast<size_t>(startIdx + i)] += 0.55f * env * hp;
        }
    };

    addKick(2000);
    addHat(14000);
    addSnare(26000);
    addHat(38000);
    addKick(50000);
    addSnare(74000);

    node.setMode(mimo::dsp::VocalSketchBuddyNode::SketchMode::Beatbox);
    node.analyzeBufferDirect(beatBuf.data(), static_cast<int>(beatBuf.size()), sr);
    const auto beatRes = node.getResultSnapshot();

    int kicks = 0, snares = 0, hats = 0;
    for (int s = 0; s < 32; ++s)
    {
        if (beatRes.drumGrid[0][static_cast<size_t>(s)]) ++kicks;
        if (beatRes.drumGrid[1][static_cast<size_t>(s)] || beatRes.drumGrid[2][static_cast<size_t>(s)]) ++snares;
        if (beatRes.drumGrid[3][static_cast<size_t>(s)]) ++hats;
    }
    std::printf("[VocalSketch Beatbox] hits=%d kicks=%d snares=%d hats=%d\n",
                beatRes.drumHitCount, kicks, snares, hats);
    std::fflush(stdout);
    assert(kicks >= 2);
    assert(snares >= 1);
    assert(hats >= 1);
}
} // namespace

int main()
{
    testMicCaptureBusResampling(44100.0, 48000.0, 60);
    testMicCaptureBusResampling(16000.0, 48000.0, 20);
    testMicCaptureBusAutoChannel();

    testPitchDetectorCase(82.41, 40, true, false);        // E2
    testPitchDetectorCase(220.0, 57, true, false);        // A3
    testPitchDetectorCase(440.0, 69, true, false, 25.0);  // A4 + vibrato
    testPitchDetectorCase(1396.91, 89, false, true);      // F6 whistle
    testPitchDetectorCase(2093.00, 96, false, true);      // C7 whistle
    testPitchDetectorCase(2637.02, 100, false, true);     // E7 whistle

    testVocalSketchAndMatcher();

    std::printf("\nALL TESTS PASSED 100%%\n");
    return 0;
}
