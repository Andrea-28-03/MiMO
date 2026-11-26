#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>
#include "../../NodeAudioProcessor.h"
#include <atomic>
#include <algorithm>

namespace mimo::dsp
{

/**
 * @brief BuddyChordNode
 * Modulo Companion dedicato al controllo dell'Accordo / Tonalità (Root + Tipo Accordo).
 * Fornisce manopola rotativa per la Tonica (C..B), display LCD con frecce [<] [>] per il Tipo
 * (Maj, Min, 7, Maj7, Min7, Sus4, Dim, Aug) e pin jack quadrato verde (sync:chord).
 */
class BuddyChordNode : public mimo::audio::NodeAudioProcessor
{
public:
    BuddyChordNode()
    {
        chordRoot.store(0); // C
        chordType.store(0); // Maj
    }

    void reset(double newSampleRate) override
    {
        sampleRate = std::max(8000.0, newSampleRate);
    }

    void setChord(int rootNote, int typeIdx) override
    {
        chordRoot.store(juce::jlimit(0, 11, rootNote), std::memory_order_release);
        chordType.store(juce::jlimit(0, 7, typeIdx), std::memory_order_release);
    }

    int getChordRoot() const noexcept override
    {
        return chordRoot.load(std::memory_order_acquire);
    }

    int getChordType() const noexcept override
    {
        return chordType.load(std::memory_order_acquire);
    }

    void processBlock(float* /*left*/, float* /*right*/, int /*numSamples*/) override
    {
        // Modulo di controllo puro
    }

    void setParameter(const juce::String& paramKey, float normalizedValue) override
    {
        const float v = juce::jlimit(0.0f, 1.0f, normalizedValue);
        if (paramKey == "root" || paramKey == "chord_root")
            chordRoot.store(juce::jlimit(0, 11, juce::roundToInt(v * 11.0f)), std::memory_order_release);
        else if (paramKey == "type" || paramKey == "chord_type")
            chordType.store(juce::jlimit(0, 7, juce::roundToInt(v * 7.0f)), std::memory_order_release);
    }

    static juce::String getChordDisplayName(int root, int type)
    {
        static const char* kRoots[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        static const char* kTypes[8]  = { "Maj", "Min", "7", "Maj7", "Min7", "Sus4", "Dim", "Aug" };
        return juce::String(kRoots[juce::jlimit(0, 11, root)]) + " " + kTypes[juce::jlimit(0, 7, type)];
    }

private:
    double sampleRate = 48000.0;
};

} // namespace mimo::dsp
