#pragma once

#include "../../DSPUtils.h"
#include "../../NodeAudioProcessor.h"
#include <vector>
#include <atomic>
#include <cmath>
#include <algorithm>

namespace mimo::dsp
{

// ============================================================================
// Reel-to-Reel Tape Looper Station (Sound-on-Sound) (ut-looper-tape) (Fase 8.1)
// Riferimenti: Udo Zölzer ("DAFX", Sound-on-Sound Tape Looping) & Nagra / Revox
// Supporta: Rec, Play, Overdub, Stop, Reverse (-1x), Half-Speed (0.5x) e Playhead normalizzata
// ============================================================================
class TapeLooperProcessor : public mimo::audio::NodeAudioProcessor
{
public:
    enum class State
    {
        Empty = 0,
        RecordingFirstLoop = 1,
        Playing = 2,
        Overdubbing = 3,
        Stopped = 4
    };

    TapeLooperProcessor() = default;

    void reset(double sampleRate) noexcept override
    {
        sr = std::max(8000.0, sampleRate);
        const int maxSamples = static_cast<int>(sr * 16.0); // Massimo 16 secondi di nastro

        bufferL.assign(maxSamples, 0.0f);
        bufferR.assign(maxSamples, 0.0f);

        loopLengthSamples = 0;
        recordHead = 0;
        playHead = 0.0;
        currentState.store(static_cast<int>(State::Empty));
        overdubFeedback.store(0.88f);
        reverseMode.store(false);
        halfSpeedMode.store(false);
        playheadNorm.store(0.0f);
    }

    void trigger(int subVoice, float /*velocity*/) noexcept override
    {
        if (subVoice == 1) { setTransportAction(1); return; } // REC
        if (subVoice == 2) { setTransportAction(2); return; } // PLAY
        if (subVoice == 3) { setTransportAction(3); return; } // OVERDUB
        if (subVoice == 4) { setTransportAction(4); return; } // STOP
        if (subVoice == 5) { reverseMode.store(!reverseMode.load()); return; } // REV
        if (subVoice == 6) { halfSpeedMode.store(!halfSpeedMode.load()); return; } // 1/2X

        // Azione 1-Button Looper (Standard Looper Pedal Workflow):
        const auto st = static_cast<State>(currentState.load());
        switch (st)
        {
            case State::Empty:
            case State::Stopped:
                if (loopLengthSamples <= 0)
                {
                    recordHead = 0;
                    playHead = 0.0;
                    loopLengthSamples = 0;
                    currentState.store(static_cast<int>(State::RecordingFirstLoop));
                }
                else
                {
                    currentState.store(static_cast<int>(State::Playing));
                }
                break;

            case State::RecordingFirstLoop:
                loopLengthSamples = std::max(1024, recordHead);
                playHead = 0.0;
                currentState.store(static_cast<int>(State::Playing));
                break;

            case State::Playing:
                currentState.store(static_cast<int>(State::Overdubbing));
                break;

            case State::Overdubbing:
                currentState.store(static_cast<int>(State::Playing));
                break;
        }
    }

    void setTransportAction(int actionCode) noexcept
    {
        switch (actionCode)
        {
            case 0: // CLEAR
                clearLoop();
                break;
            case 1: // REC (nuova registrazione o chiusura)
                if (static_cast<State>(currentState.load()) == State::RecordingFirstLoop)
                {
                    loopLengthSamples = std::max(1024, recordHead);
                    playHead = 0.0;
                    currentState.store(static_cast<int>(State::Playing));
                }
                else
                {
                    recordHead = 0;
                    playHead = 0.0;
                    loopLengthSamples = 0;
                    std::fill(bufferL.begin(), bufferL.end(), 0.0f);
                    std::fill(bufferR.begin(), bufferR.end(), 0.0f);
                    currentState.store(static_cast<int>(State::RecordingFirstLoop));
                }
                break;
            case 2: // PLAY
                if (static_cast<State>(currentState.load()) == State::RecordingFirstLoop)
                    loopLengthSamples = std::max(1024, recordHead);
                if (loopLengthSamples > 0)
                    currentState.store(static_cast<int>(State::Playing));
                break;
            case 3: // OVERDUB
                if (static_cast<State>(currentState.load()) == State::RecordingFirstLoop)
                    loopLengthSamples = std::max(1024, recordHead);
                if (loopLengthSamples > 0)
                    currentState.store(static_cast<int>(State::Overdubbing));
                else
                {
                    recordHead = 0;
                    playHead = 0.0;
                    currentState.store(static_cast<int>(State::RecordingFirstLoop));
                }
                break;
            case 4: // STOP
                if (static_cast<State>(currentState.load()) == State::RecordingFirstLoop && recordHead > 1024)
                    loopLengthSamples = recordHead;
                currentState.store(loopLengthSamples > 0 ? static_cast<int>(State::Stopped) : static_cast<int>(State::Empty));
                break;
            default:
                break;
        }
    }

    void clearLoop() noexcept
    {
        currentState.store(static_cast<int>(State::Empty));
        loopLengthSamples = 0;
        recordHead = 0;
        playHead = 0.0;
        playheadNorm.store(0.0f);
        std::fill(bufferL.begin(), bufferL.end(), 0.0f);
        std::fill(bufferR.begin(), bufferR.end(), 0.0f);
    }

    void setBpm(float newBpm) override { bpm.store(juce::jlimit(30.0f, 300.0f, newBpm)); }
    float getBpm() const noexcept override { return bpm.load(); }
    void setTransportPlaying(bool isPlaying) noexcept override
    {
        const auto st = static_cast<State>(currentState.load());
        if (!isPlaying && (st == State::Playing || st == State::Overdubbing || st == State::RecordingFirstLoop))
            setTransportAction(4);
        else if (isPlaying && st == State::Stopped && loopLengthSamples > 0)
            setTransportAction(2);
    }
    void rewindTransport() noexcept override
    {
        playHead = 0.0;
        playheadNorm.store(0.0f);
    }

    void setParameter(const juce::String& paramKey, float normalizedValue) override
    {
        const float v = juce::jlimit(0.0f, 1.0f, normalizedValue);

        if (paramKey == "bpm" || paramKey == "tempo")
            bpm.store(30.0f + v * 270.0f);
        else if (paramKey == "fb" || paramKey == "feedback" || paramKey == "overdub")
            overdubFeedback.store(v * 0.99f);
        else if (paramKey == "mix" || paramKey == "drywet")
            setDryWet(v);
        else if (paramKey == "vol" || paramKey == "volume")
            setOutputGain(v * 1.5f);
        else if (paramKey == "rev" || paramKey == "reverse")
            reverseMode.store(v >= 0.5f);
        else if (paramKey == "half" || paramKey == "speed")
            halfSpeedMode.store(v >= 0.5f);
        else if (paramKey == "state" || paramKey == "mode")
        {
            const int mode = juce::roundToInt(v * 4.0f);
            setTransportAction(mode);
        }
    }

    void processBlock(float* left, float* right, int numSamples) noexcept override
    {
        if (bufferL.empty() || (left == nullptr && right == nullptr))
            return;
        if (isSequencerClockSuppressed())
            return;

        const int maxCapacity = static_cast<int>(bufferL.size());
        const auto st = static_cast<State>(currentState.load());
        const float fb = overdubFeedback.load();
        const double step = (halfSpeedMode.load() ? 0.5 : 1.0) * (reverseMode.load() ? -1.0 : 1.0);

        for (int i = 0; i < numSamples; ++i)
        {
            const float inL = (left != nullptr) ? left[i] : 0.0f;
            const float inR = (right != nullptr) ? right[i] : inL;

            float tapeOutL = 0.0f;
            float tapeOutR = 0.0f;

            if (st == State::RecordingFirstLoop)
            {
                if (recordHead < maxCapacity)
                {
                    bufferL[static_cast<size_t>(recordHead)] = inL;
                    bufferR[static_cast<size_t>(recordHead)] = inR;
                    recordHead++;
                }
                else
                {
                    loopLengthSamples = maxCapacity;
                    currentState.store(static_cast<int>(State::Playing));
                    playHead = 0.0;
                }
                tapeOutL = inL;
                tapeOutR = inR;
                playheadNorm.store(static_cast<float>(recordHead) / static_cast<float>(std::max(1, maxCapacity)));
            }
            else if ((st == State::Playing || st == State::Overdubbing) && loopLengthSamples > 0)
            {
                const int idx0 = juce::jlimit(0, loopLengthSamples - 1, static_cast<int>(playHead));
                const int idx1 = (idx0 + 1) % loopLengthSamples;
                const float frac = static_cast<float>(playHead - std::floor(playHead));

                tapeOutL = bufferL[static_cast<size_t>(idx0)] * (1.0f - frac) + bufferL[static_cast<size_t>(idx1)] * frac;
                tapeOutR = bufferR[static_cast<size_t>(idx0)] * (1.0f - frac) + bufferR[static_cast<size_t>(idx1)] * frac;

                if (st == State::Overdubbing)
                {
                    bufferL[static_cast<size_t>(idx0)] = dsp::softClipTanh(bufferL[static_cast<size_t>(idx0)] * fb + inL);
                    bufferR[static_cast<size_t>(idx0)] = dsp::softClipTanh(bufferR[static_cast<size_t>(idx0)] * fb + inR);
                }

                playHead += step;
                if (playHead >= static_cast<double>(loopLengthSamples))
                    playHead -= static_cast<double>(loopLengthSamples);
                else if (playHead < 0.0)
                    playHead += static_cast<double>(loopLengthSamples);

                playheadNorm.store(static_cast<float>(playHead / static_cast<double>(std::max(1, loopLengthSamples))));
            }

            // Pass-through input + nastro riprodotto (Sound-on-Sound monitoring)
            if (left != nullptr)  left[i]  = (st == State::RecordingFirstLoop) ? tapeOutL : (inL + tapeOutL);
            if (right != nullptr) right[i] = (st == State::RecordingFirstLoop) ? tapeOutR : (inR + tapeOutR);
        }
    }

    State getLoopState() const noexcept { return static_cast<State>(currentState.load()); }
    int getLoopLength() const noexcept { return loopLengthSamples; }
    float getPlayheadNormalized() const noexcept { return playheadNorm.load(); }
    bool isReverse() const noexcept { return reverseMode.load(); }
    bool isHalfSpeed() const noexcept { return halfSpeedMode.load(); }
    void toggleReverse() noexcept { reverseMode.store(!reverseMode.load()); }
    void toggleHalfSpeed() noexcept { halfSpeedMode.store(!halfSpeedMode.load()); }

private:
    double sr = 48000.0;
    std::vector<float> bufferL;
    std::vector<float> bufferR;

    int loopLengthSamples = 0;
    int recordHead = 0;
    double playHead = 0.0;

    std::atomic<float> bpm { 120.0f };
    std::atomic<int> currentState { static_cast<int>(State::Empty) };
    std::atomic<float> overdubFeedback { 0.88f };
    std::atomic<bool> reverseMode { false };
    std::atomic<bool> halfSpeedMode { false };
    std::atomic<float> playheadNorm { 0.0f };
};

} // namespace mimo::dsp
