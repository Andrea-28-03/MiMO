#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>
#include "../../NodeAudioProcessor.h"
#include <atomic>
#include <cmath>

namespace mimo::dsp
{

/**
 * @brief BuddyStepsNode (P.5)
 * Modulo Companion dedicato al controllo del numero di Step dei Sequencer.
 * Fornisce manopola rotativa, display LCD modificabile da tastiera,
 * pulsanti di incremento/decremento [ < ] e [ > ], e pin jack di sincronizzazione passi (sync:steps).
 */
class BuddyStepsNode : public mimo::audio::NodeAudioProcessor
{
public:
    BuddyStepsNode()
    {
        steps.store(16);
    }

    void reset(double newSampleRate) override
    {
        sampleRate = std::max(8000.0, newSampleRate);
    }

    void setSteps(int newSteps) override
    {
        steps.store(juce::jlimit(1, 64, newSteps), std::memory_order_release);
    }

    int getSteps() const noexcept override
    {
        return steps.load(std::memory_order_acquire);
    }

    void incrementSteps(int delta) noexcept
    {
        const int cur = steps.load(std::memory_order_relaxed);
        setSteps(cur + delta);
    }

    void processBlock(float* /*left*/, float* /*right*/, int /*numSamples*/) override
    {
        // Modulo di controllo puro (zero carico CPU nel callback audio)
    }

    void setParameter(const juce::String& paramKey, float normalizedValue) override
    {
        if (paramKey == "steps" || paramKey == "step" || paramKey == "length")
        {
            const int s = 1 + juce::roundToInt(juce::jlimit(0.0f, 1.0f, normalizedValue) * 63.0f);
            setSteps(s);
        }
    }

    float getParameter(const juce::String& paramKey) const
    {
        if (paramKey == "steps" || paramKey == "step" || paramKey == "length")
        {
            return static_cast<float>(steps.load() - 1) / 63.0f;
        }
        return 0.0f;
    }

private:
    double sampleRate = 44100.0;
    std::atomic<int> steps { 16 };
};

} // namespace mimo::dsp
