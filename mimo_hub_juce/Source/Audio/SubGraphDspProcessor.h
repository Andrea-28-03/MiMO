#pragma once

#include <juce_core/juce_core.h>
#include <array>
#include <atomic>
#include <cmath>
#include <algorithm>
#include <vector>

namespace mimo::dsp
{

/**
 * SubGraphDspProcessor (Fase V4.8.4)
 * Motore Micro-DSP reale ed eseguibile per il Sub-Canvas di ogni nodo.
 * Elabora o sintetizza in tempo reale la catena di blocchi (pal-osc, pal-noise,
 * pal-svf, pal-env, pal-sat, pal-dly, pal-lfo) senza allocazioni nel callback audio.
 */
class SubGraphDspProcessor
{
public:
    enum class BlockKind : int
    {
        None = 0,
        Oscillator = 1, // pal-osc
        Noise      = 2, // pal-noise
        SvfFilter  = 3, // pal-svf
        EnvVca     = 4, // pal-env
        Saturator  = 5, // pal-sat
        MicroDelay = 6, // pal-dly
        MicroLfo   = 7  // pal-lfo
    };

    static constexpr int kMaxMicroBlocks = 12;
    static constexpr int kDelayBufSize = 48000;

    struct MicroBlockState
    {
        std::atomic<int> kind { 0 };
        std::atomic<float> p0 { 0.5f }; // normalized/value param 0
        std::atomic<float> p1 { 0.5f }; // normalized/value param 1
    };

    SubGraphDspProcessor()
    {
        delayBufL.assign(kDelayBufSize, 0.0f);
        delayBufR.assign(kDelayBufSize, 0.0f);
    }

    void reset(double sampleRate) noexcept
    {
        sr = std::max(8000.0, sampleRate);
        oscPhase = 0.0f;
        lfoPhase = 0.0f;
        envLevel = 0.0f;
        svfIc1L = svfIc2L = svfIc1R = svfIc2R = 0.0f;
        noiseLp = 0.0f;
        delayWriteIdx = 0;
        std::fill(delayBufL.begin(), delayBufL.end(), 0.0f);
        std::fill(delayBufR.begin(), delayBufR.end(), 0.0f);
    }

    void triggerNote(int midiNote, float velocity) noexcept
    {
        noteFreqHz.store(440.0f * std::pow(2.0f, static_cast<float>(midiNote - 69) / 12.0f), std::memory_order_relaxed);
        noteVel.store(juce::jlimit(0.1f, 1.0f, velocity), std::memory_order_relaxed);
        envTrigPending.store(true, std::memory_order_release);
    }

    void setBlockCount(int count) noexcept
    {
        blockCount.store(juce::jlimit(0, kMaxMicroBlocks, count), std::memory_order_release);
    }

    void setBlock(int index, BlockKind kind, float param0, float param1) noexcept
    {
        if (index < 0 || index >= kMaxMicroBlocks) return;
        blocks[static_cast<size_t>(index)].kind.store(static_cast<int>(kind), std::memory_order_relaxed);
        blocks[static_cast<size_t>(index)].p0.store(param0, std::memory_order_relaxed);
        blocks[static_cast<size_t>(index)].p1.store(param1, std::memory_order_relaxed);
    }

    bool hasActiveBlocks() const noexcept
    {
        return blockCount.load(std::memory_order_acquire) > 0;
    }

    void processBlock(float* left, float* right, int numSamples) noexcept
    {
        const int count = juce::jlimit(0, kMaxMicroBlocks, blockCount.load(std::memory_order_acquire));
        if (count <= 0 || left == nullptr || numSamples <= 0)
            return;

        if (envTrigPending.exchange(false, std::memory_order_acq_rel))
            envLevel = noteVel.load(std::memory_order_relaxed);

        const float baseFreq = noteFreqHz.load(std::memory_order_relaxed);

        for (int i = 0; i < numSamples; ++i)
        {
            float sigL = left[i];
            float sigR = (right != nullptr) ? right[i] : sigL;
            float lfoVal = 0.0f;

            for (int b = 0; b < count; ++b)
            {
                const auto& blk = blocks[static_cast<size_t>(b)];
                const auto kind = static_cast<BlockKind>(blk.kind.load(std::memory_order_relaxed));
                const float p0 = blk.p0.load(std::memory_order_relaxed);
                const float p1 = blk.p1.load(std::memory_order_relaxed);

                switch (kind)
                {
                    case BlockKind::MicroLfo:
                    {
                        const float rate = juce::jlimit(0.1f, 20.0f, p0);
                        const float depth = juce::jlimit(0.0f, 1.0f, p1 / 100.0f);
                        lfoPhase += rate / static_cast<float>(sr);
                        if (lfoPhase >= 1.0f) lfoPhase -= 1.0f;
                        lfoVal = std::sin(lfoPhase * 6.2831853f) * depth;
                        break;
                    }
                    case BlockKind::Oscillator:
                    {
                        const float semi = juce::jlimit(-24.0f, 24.0f, p0);
                        const int wave = juce::roundToInt(juce::jlimit(0.0f, 3.0f, p1));
                        const float f = baseFreq * std::pow(2.0f, (semi + lfoVal * 2.0f) / 12.0f);
                        oscPhase += f / static_cast<float>(sr);
                        if (oscPhase >= 1.0f) oscPhase -= 1.0f;
                        float osc = 0.0f;
                        if (wave == 0) osc = 2.0f * oscPhase - 1.0f; // Saw
                        else if (wave == 1) osc = (oscPhase < 0.5f) ? 0.8f : -0.8f; // Square
                        else if (wave == 2) osc = std::sin(oscPhase * 6.2831853f); // Sine
                        else osc = 1.0f - 4.0f * std::abs(oscPhase - 0.5f); // Tri
                        sigL += osc * 0.35f;
                        sigR += osc * 0.35f;
                        break;
                    }
                    case BlockKind::Noise:
                    {
                        rng = rng * 1664525u + 1013904223u;
                        const float white = (static_cast<float>(rng & 0xFFFFu) / 32768.0f) - 1.0f;
                        const float toneHz = juce::jlimit(100.0f, 16000.0f, p0);
                        const float alpha = juce::jlimit(0.01f, 0.99f, toneHz / static_cast<float>(sr * 0.5));
                        noiseLp += alpha * (white - noiseLp);
                        sigL += noiseLp * 0.25f;
                        sigR += noiseLp * 0.25f;
                        break;
                    }
                    case BlockKind::SvfFilter:
                    {
                        const float cut = juce::jlimit(40.0f, 16000.0f, p0 * (1.0f + lfoVal * 0.5f));
                        const float res = juce::jlimit(0.1f, 10.0f, p1);
                        const float g = std::tan(3.14159265f * std::min(0.45f, cut / static_cast<float>(sr)));
                        const float k = 1.0f / std::max(0.5f, res);
                        const float a1 = 1.0f / (1.0f + g * (g + k));
                        const float a2 = g * a1;
                        const float a3 = g * a2;

                        const float v3L = sigL - svfIc2L;
                        const float v1L = a1 * svfIc1L + a2 * v3L;
                        const float v2L = svfIc2L + a2 * svfIc1L + a3 * v3L;
                        svfIc1L = 2.0f * v1L - svfIc1L;
                        svfIc2L = 2.0f * v2L - svfIc2L;
                        sigL = v2L;

                        const float v3R = sigR - svfIc2R;
                        const float v1R = a1 * svfIc1R + a2 * v3R;
                        const float v2R = svfIc2R + a2 * svfIc1R + a3 * v3R;
                        svfIc1R = 2.0f * v1R - svfIc1R;
                        svfIc2R = 2.0f * v2R - svfIc2R;
                        sigR = v2R;
                        break;
                    }
                    case BlockKind::EnvVca:
                    {
                        const float vol = juce::jlimit(0.0f, 1.5f, p0);
                        const float decaySec = juce::jlimit(0.02f, 4.0f, p1);
                        const float decayCoef = std::exp(-1.0f / (decaySec * static_cast<float>(sr)));
                        envLevel *= decayCoef;
                        const float vca = vol * (0.25f + 0.75f * envLevel);
                        sigL *= vca;
                        sigR *= vca;
                        break;
                    }
                    case BlockKind::Saturator:
                    {
                        const float driveDb = juce::jlimit(0.0f, 36.0f, p0);
                        const float drive = std::pow(10.0f, driveDb / 20.0f);
                        sigL = std::tanh(sigL * drive);
                        sigR = std::tanh(sigR * drive);
                        break;
                    }
                    case BlockKind::MicroDelay:
                    {
                        const float dMs = juce::jlimit(5.0f, 600.0f, p0);
                        const float fb = juce::jlimit(0.0f, 0.92f, p1 / 100.0f);
                        const int dSamp = juce::jlimit(1, kDelayBufSize - 1, juce::roundToInt(dMs * 0.001f * static_cast<float>(sr)));
                        const int rIdx = (delayWriteIdx - dSamp + kDelayBufSize) % kDelayBufSize;
                        const float dL = delayBufL[static_cast<size_t>(rIdx)];
                        const float dR = delayBufR[static_cast<size_t>(rIdx)];
                        delayBufL[static_cast<size_t>(delayWriteIdx)] = sigL + dL * fb;
                        delayBufR[static_cast<size_t>(delayWriteIdx)] = sigR + dR * fb;
                        delayWriteIdx = (delayWriteIdx + 1) % kDelayBufSize;
                        sigL = sigL * 0.75f + dL * 0.45f;
                        sigR = sigR * 0.75f + dR * 0.45f;
                        break;
                    }
                    default:
                        break;
                }
            }

            left[i] = sigL;
            if (right != nullptr) right[i] = sigR;
        }
    }

private:
    double sr = 48000.0;
    float oscPhase = 0.0f;
    float lfoPhase = 0.0f;
    float envLevel = 1.0f;
    float svfIc1L = 0.0f, svfIc2L = 0.0f, svfIc1R = 0.0f, svfIc2R = 0.0f;
    float noiseLp = 0.0f;
    uint32_t rng = 0x91A753u;
    int delayWriteIdx = 0;
    std::vector<float> delayBufL;
    std::vector<float> delayBufR;

    std::atomic<int> blockCount { 0 };
    std::array<MicroBlockState, kMaxMicroBlocks> blocks;
    std::atomic<float> noteFreqHz { 261.63f };
    std::atomic<float> noteVel { 0.85f };
    std::atomic<bool> envTrigPending { false };
};

} // namespace mimo::dsp
