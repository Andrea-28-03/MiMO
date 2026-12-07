#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <vector>
#include <cmath>
#include <algorithm>

namespace mimo
{

/**
 * PitchDetector (MPM / Normalized Square Difference Function)
 * Monophonic pitch detector and dynamic envelope follower optimized for:
 * - Singing & humming (55 Hz .. 1000 Hz)
 * - Whistling (750 Hz .. 3600 Hz)
 * - Unpitched/transient rejection via MPM clarity + spectral centroid
 * Real-time safe: zero heap allocations in processBlock().
 */
class PitchDetector
{
public:
    static constexpr int kRingSize = 8192;
    static constexpr int kWindowSize = 1024;
    static constexpr int kLinearCap = 3072;

    PitchDetector()
    {
        buffer.assign(kRingSize, 0.0f);
        nsdf.assign(2048, 0.0f);
    }

    void prepare(double sampleRate)
    {
        sr = sampleRate > 1000.0 ? sampleRate : 48000.0;
        bufferWritePos = 0;
        std::fill(buffer.begin(), buffer.end(), 0.0f);
        std::fill(nsdf.begin(), nsdf.end(), 0.0f);
        envelope = 0.0f;
        lastFrequency = 0.0f;
        lastMidiFloat = 0.0f;
        lastNoteName = "--";
        samplesAccumulated = 0;
    }

    struct Result
    {
        float frequencyHz = 0.0f;
        int midiNote = 0;
        float midiFloat = 0.0f;      // Continuous MIDI note for vibrato/cents tracking
        float clarity = 0.0f;        // 0.0 .. 1.0 MPM periodicity confidence
        float normalizedCv = 0.0f;   // 0.0 to 1.0 (covering MIDI 36 / C2 to MIDI 84 / C6)
        float envelopeCv = 0.0f;     // 0.0 to 1.0 (smooth RMS / peak envelope)
        float spectralCentroidHz = 0.0f;
        float lowBandRatio = 0.0f;   // Energy below ~350 Hz relative to total
        juce::String noteName;       // e.g. "A3", "C6"
        bool isVoiced = false;
        bool isWhistle = false;      // Pure high-clarity sinusoidal whistle (>= 750 Hz)
    };

    Result processBlock(const float* inputSamples, int numSamples)
    {
        Result res;
        if (inputSamples == nullptr || numSamples <= 0)
            return res;

        // 1. Dynamic Envelope Follower + Ring accumulation
        float peak = 0.0f;
        double sumSq = 0.0;
        int zcr = 0;
        float prevS = 0.0f;
        for (int i = 0; i < numSamples; ++i)
        {
            const float s = std::isfinite(inputSamples[i]) ? inputSamples[i] : 0.0f;
            const float absVal = std::abs(s);
            if (absVal > peak)
                peak = absVal;
            sumSq += static_cast<double>(s) * static_cast<double>(s);
            if (i > 0 && ((s >= 0.0f) != (prevS >= 0.0f)))
                ++zcr;
            prevS = s;

            buffer[static_cast<size_t>(bufferWritePos)] = s;
            bufferWritePos = (bufferWritePos + 1) % kRingSize;
        }
        samplesAccumulated = std::min(kRingSize, samplesAccumulated + numSamples);

        const float rms = static_cast<float>(std::sqrt(sumSq / static_cast<double>(numSamples)));
        const float levelMetric = std::max(peak * 0.7f, rms * 1.4f);
        const float attackCoeff = 0.50f;
        const float releaseCoeff = 0.10f;
        if (levelMetric > envelope)
            envelope = envelope + attackCoeff * (levelMetric - envelope);
        else
            envelope = envelope + releaseCoeff * (levelMetric - envelope);

        res.envelopeCv = juce::jlimit(0.0f, 1.0f, envelope * 2.4f);
        res.spectralCentroidHz = static_cast<float>((static_cast<double>(zcr) / std::max(1, numSamples - 1)) * (sr * 0.5));

        if (envelope < 0.010f || samplesAccumulated < kWindowSize)
        {
            lastFrequency = 0.0f;
            lastMidiFloat = 0.0f;
            lastNoteName = "--";
            res.noteName = "--";
            res.isVoiced = false;
            return res;
        }

        // 2. Copia lineare con rimozione media DC locale sulla finestra
        const int minLag = std::max(8, static_cast<int>(sr / 3600.0)); // fino a ~3600 Hz (fischio acuto)
        const int maxLag = std::min(1900, static_cast<int>(sr / 55.0)); // fino a ~55 Hz (A1) anche a 96 kHz
        const int winN = std::min(kWindowSize, kLinearCap - maxLag - 2);
        const int totalNeeded = winN + maxLag + 1;
        if (winN < 256 || totalNeeded > kLinearCap)
            return res;

        float linearBuf[kLinearCap] {};
        const int startRead = (bufferWritePos - totalNeeded + kRingSize) % kRingSize;
        double mean = 0.0;
        for (int i = 0; i < totalNeeded; ++i)
        {
            const float s = buffer[static_cast<size_t>((startRead + i) % kRingSize)];
            linearBuf[i] = s;
            mean += static_cast<double>(s);
        }
        const float dc = static_cast<float>(mean / static_cast<double>(totalNeeded));
        for (int i = 0; i < totalNeeded; ++i)
            linearBuf[i] -= dc;

        // Stima rapida energia bassa (< ~350 Hz) via differenza 1° ordine per distinguere fischio da voce
        double totalE = 1e-9;
        double diffE = 1e-9;
        for (int i = 1; i < winN; ++i)
        {
            const double x = static_cast<double>(linearBuf[i]);
            const double d = static_cast<double>(linearBuf[i] - linearBuf[i - 1]);
            totalE += x * x;
            diffE += d * d;
        }
        const float highRatio = static_cast<float>(std::clamp(diffE / (4.0 * totalE), 0.0, 1.0));
        res.lowBandRatio = 1.0f - highRatio;

        // 3. McLeod Pitch Method (NSDF):
        // nsdf(tau) = 2 * sum(x[i] * x[i+tau]) / (sum(x[i]^2) + sum(x[i+tau]^2))
        // Calcoliamo da lag=1 per rilevare con certezza l'uscita dal lobo a lag=0 (evita falsi picchi su basse freq).
        double sumSq0 = 0.0;
        for (int i = 0; i < winN; ++i)
            sumSq0 += static_cast<double>(linearBuf[i]) * static_cast<double>(linearBuf[i]);

        if (sumSq0 < 1e-7)
        {
            res.noteName = "--";
            return res;
        }

        for (int lag = 0; lag <= maxLag + 1; ++lag)
            nsdf[static_cast<size_t>(lag)] = 0.0f;

        float maxNsdf = -1.0f;
        bool passedZeroForMax = false;
        for (int lag = 1; lag <= maxLag + 1; ++lag)
        {
            double acf = 0.0;
            double sumSqLag = 0.0;
            for (int i = 0; i < winN; ++i)
            {
                const double a = static_cast<double>(linearBuf[i]);
                const double b = static_cast<double>(linearBuf[i + lag]);
                acf += a * b;
                sumSqLag += b * b;
            }
            const double denom = sumSq0 + sumSqLag;
            const float val = (denom > 1e-9) ? static_cast<float>((2.0 * acf) / denom) : 0.0f;
            nsdf[static_cast<size_t>(lag)] = val;
            if (!passedZeroForMax && val <= 0.0f)
                passedZeroForMax = true;
            if (passedZeroForMax && lag >= minLag && lag <= maxLag && val > maxNsdf)
                maxNsdf = val;
        }

        // 4. Key-maximum peak picking (MPM) dopo uscita dal lobo principale:
        int bestLag = -1;
        float bestPeak = -1.0f;
        const float pickThreshold = std::max(0.55f, maxNsdf * 0.86f);

        bool passedZero = false;
        bool inPositiveLobe = false;
        int lobeMaxLag = -1;
        float lobeMaxVal = -1.0f;

        for (int lag = 1; lag <= maxLag; ++lag)
        {
            const float v = nsdf[static_cast<size_t>(lag)];
            if (!passedZero)
            {
                if (v <= 0.0f)
                    passedZero = true;
                continue;
            }

            if (v > 0.0f)
            {
                if (!inPositiveLobe)
                {
                    inPositiveLobe = true;
                    lobeMaxLag = lag;
                    lobeMaxVal = v;
                }
                else if (v > lobeMaxVal)
                {
                    lobeMaxVal = v;
                    lobeMaxLag = lag;
                }
            }
            else if (inPositiveLobe)
            {
                if (lobeMaxLag >= minLag && lobeMaxVal >= pickThreshold)
                {
                    bestLag = lobeMaxLag;
                    bestPeak = lobeMaxVal;
                    break;
                }
                inPositiveLobe = false;
            }
        }
        if (bestLag < 0 && inPositiveLobe && lobeMaxLag >= minLag && lobeMaxVal >= pickThreshold)
        {
            bestLag = lobeMaxLag;
            bestPeak = lobeMaxVal;
        }

        res.clarity = juce::jlimit(0.0f, 1.0f, bestPeak > 0.0f ? bestPeak : maxNsdf);

        // Soglia chiarezza: rumori/consonanti/beatbox hanno clarity bassa (< 0.56)
        if (bestLag > 0 && bestPeak >= 0.56f)
        {
            float refinedLag = static_cast<float>(bestLag);
            if (bestLag > minLag && bestLag < maxLag)
            {
                const float yL = nsdf[static_cast<size_t>(bestLag - 1)];
                const float yC = nsdf[static_cast<size_t>(bestLag)];
                const float yR = nsdf[static_cast<size_t>(bestLag + 1)];
                const float denom = 2.0f * (2.0f * yC - yL - yR);
                if (std::abs(denom) > 1e-5f)
                {
                    const float delta = (yR - yL) / denom;
                    if (std::abs(delta) < 1.0f)
                        refinedLag += delta;
                }
            }

            const float rawFreq = static_cast<float>(sr / std::max(1.0f, refinedLag));
            // Smooth solo se dentro +-2 semitoni per evitare lag sugli intervalli rapidi
            if (lastFrequency > 20.0f && std::abs(std::log2(rawFreq / lastFrequency)) < 0.16f)
                lastFrequency = lastFrequency * 0.30f + rawFreq * 0.70f;
            else
                lastFrequency = rawFreq;

            res.frequencyHz = lastFrequency;
            const float midiFloat = 69.0f + 12.0f * std::log2(std::max(1.0f, lastFrequency) / 440.0f);
            lastMidiFloat = midiFloat;
            res.midiFloat = midiFloat;
            res.midiNote = juce::jlimit(24, 108, static_cast<int>(std::round(midiFloat)));
            res.normalizedCv = juce::jlimit(0.0f, 1.0f, (midiFloat - 36.0f) / 48.0f);

            static const char* noteNames[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
            const int noteIdx = (res.midiNote % 12 + 12) % 12;
            const int octave = (res.midiNote / 12) - 1;
            res.noteName = juce::String(noteNames[noteIdx]) + juce::String(octave);
            lastNoteName = res.noteName;
            res.isVoiced = true;
            const double wNorm = juce::MathConstants<double>::pi * static_cast<double>(lastFrequency) / sr;
            const double expectedSineRatio = std::max(1.0e-5, std::sin(wNorm) * std::sin(wNorm));
            const float relHigh = static_cast<float>(std::clamp(static_cast<double>(highRatio) / expectedSineRatio, 0.0, 1.0));
            res.lowBandRatio = 1.0f - relHigh;
            res.isWhistle = (lastFrequency >= 720.0f && res.clarity >= 0.78f && res.lowBandRatio < 0.35f);
        }
        else
        {
            res.frequencyHz = lastFrequency;
            res.midiFloat = lastMidiFloat;
            res.noteName = lastNoteName.isNotEmpty() ? lastNoteName : "--";
            res.isVoiced = false;
            res.isWhistle = false;
        }

        return res;
    }

private:
    std::vector<float> buffer;
    std::vector<float> nsdf;
    int bufferWritePos = 0;
    int samplesAccumulated = 0;
    double sr = 48000.0;
    float envelope = 0.0f;
    float lastFrequency = 0.0f;
    float lastMidiFloat = 0.0f;
    juce::String lastNoteName = "--";
};

} // namespace mimo
