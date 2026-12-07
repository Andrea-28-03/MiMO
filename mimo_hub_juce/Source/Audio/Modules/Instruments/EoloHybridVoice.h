#pragma once

#include "WindscapeVoice.h"
#include "AeolianHarpVoice.h"
#include <array>
#include <atomic>
#include <cmath>
#include <algorithm>

namespace mimo::dsp
{

// ============================================================================
// EoloHybridVoice (ins-wind-hybrid) — Categoria "Eolo & Vento"
// Combina WindscapeVoice (Natura: vento, foglie, uccellini) + AeolianHarpVoice
// (Musica: 6 corde armoniche accordate sul progetto) con Morph continuo.
// ============================================================================
class EoloHybridVoice : public mimo::audio::NodeAudioProcessor
{
public:
    static constexpr int kChunkSize = 2048;

    void reset(double sampleRate) noexcept override
    {
        wind.reset(sampleRate);
        harp.reset(sampleRate);
        morphSmoother.reset(std::max(8000.0, sampleRate), 0.035f);
        morphSmoother.setCurrentAndTarget(morphTarget.load(std::memory_order_acquire));
        windBufL.fill(0.0f);
        windBufR.fill(0.0f);
        harpBufL.fill(0.0f);
        harpBufR.fill(0.0f);
    }

    void setHand3D(float x, float y, float z, bool isPresent) noexcept
    {
        wind.setHand3D(x, y, z, isPresent);
        harp.setHand3D(x, y, z, isPresent);
    }

    void setHandFingers(const std::array<float, 5>& fingers,
                        float fistVal,
                        float tiltVal,
                        bool isPresent) noexcept
    {
        wind.setHandFingers(fingers, fistVal, tiltVal, isPresent);
        harp.setHandFingers(fingers, fistVal, tiltVal, isPresent);
    }

    void setFingerModEnabled(bool enabled) noexcept
    {
        wind.setFingerModEnabled(enabled);
        harp.setFingerModEnabled(enabled);
    }

    bool isFingerModEnabled() const noexcept { return wind.isFingerModEnabled(); }

    void setPadXY(float x, float y, bool interacting) noexcept
    {
        wind.setPadXY(x, y, interacting);
        harp.setPadXY(x, y, interacting);
    }

    void pushMicBlock(const float* mono, int numSamples) noexcept
    {
        wind.pushMicBlock(mono, numSamples);
        harp.pushMicBlock(mono, numSamples);
    }

    void setMicBreathEnabled(bool enabled) noexcept
    {
        wind.setMicBreathEnabled(enabled);
        harp.setMicBreathEnabled(enabled);
    }

    bool isMicBreathEnabled() const noexcept { return wind.isMicBreathEnabled(); }

    void setChord(int rootNote, int chordTypeIndex) noexcept override
    {
        harp.setChord(rootNote, chordTypeIndex);
    }

    void trigger(int voiceIndex, float velocity) noexcept override
    {
        wind.trigger(voiceIndex, velocity);
        harp.trigger(voiceIndex, velocity);
    }

    void triggerMidiNote(int midiNote, float velocity) noexcept override
    {
        wind.triggerMidiNote(midiNote, velocity);
        harp.triggerMidiNote(midiNote, velocity);
    }

    void releaseMidiNote(int midiNote) noexcept override
    {
        wind.releaseMidiNote(midiNote);
        harp.releaseMidiNote(midiNote);
    }

    void noteOff() noexcept override
    {
        wind.noteOff();
        harp.noteOff();
    }

    void allNotesOffPanic() noexcept override
    {
        wind.allNotesOffPanic();
        harp.allNotesOffPanic();
    }

    void setParameter(const juce::String& paramKey, float normalizedValue) override
    {
        const float v = juce::jlimit(0.0f, 1.0f, normalizedValue);

        if (paramKey == "vol" || paramKey == "volume")
        {
            setOutputGain(v * 1.5f);
        }
        else if (paramKey == "morph")
        {
            morphTarget.store(v, std::memory_order_release);
        }
        else if (paramKey == "breeze")
        {
            wind.setParameter("breeze", v);
            harp.setParameter("breeze", v);
        }
        else if (paramKey == "gust")
        {
            wind.setParameter("gust", v);
            harp.setParameter("harmonics", v);
        }
        else if (paramKey == "harmonics")
        {
            harp.setParameter("harmonics", v);
        }
        else if (paramKey == "birds")
        {
            wind.setParameter("birds", v);
        }
        else if (paramKey == "sustain")
        {
            harp.setParameter("sustain", v);
        }
        else if (paramKey == "space")
        {
            wind.setParameter("space", v);
            harp.setParameter("space", v);
        }
        else
        {
            wind.setParameter(paramKey, v);
            harp.setParameter(paramKey, v);
        }
    }

    void processBlock(float* left, float* right, int numSamples) noexcept override
    {
        if (numSamples <= 0)
            return;

        morphSmoother.setTarget(morphTarget.load(std::memory_order_acquire));

        int offset = 0;
        int remaining = numSamples;
        while (remaining > 0)
        {
            const int chunk = std::min(kChunkSize, remaining);
            wind.processBlock(windBufL.data(), windBufR.data(), chunk);
            harp.processBlock(harpBufL.data(), harpBufR.data(), chunk);

            for (int i = 0; i < chunk; ++i)
            {
                const float m = morphSmoother.getNextValue();
                const float wGain = std::cos(m * juce::MathConstants<float>::halfPi) * 1.12f;
                const float hGain = std::sin(m * juce::MathConstants<float>::halfPi) * 1.12f;

                const float mixL = windBufL[static_cast<size_t>(i)] * wGain
                                 + harpBufL[static_cast<size_t>(i)] * hGain;
                const float mixR = windBufR[static_cast<size_t>(i)] * wGain
                                 + harpBufR[static_cast<size_t>(i)] * hGain;

                if (left != nullptr)  left[offset + i]  = sanitizeSample(softClipTanh(mixL * 0.92f));
                if (right != nullptr) right[offset + i] = sanitizeSample(softClipTanh(mixR * 0.92f));
            }

            offset += chunk;
            remaining -= chunk;
        }
    }

    // ------------------------------------------------------------------------
    // Telemetria Unificata 60 FPS
    // ------------------------------------------------------------------------
    float getTelemetryX() const noexcept            { return wind.getTelemetryX(); }
    float getTelemetryY() const noexcept            { return wind.getTelemetryY(); }
    float getTelemetryWind() const noexcept         { return std::max(wind.getTelemetryWind(), harp.getTelemetryWind()); }
    float getTelemetryGust() const noexcept         { return wind.getTelemetryGust(); }
    float getTelemetryBirdPresence() const noexcept { return wind.getTelemetryBirdPresence(); }
    float getTelemetryStartleFlash() const noexcept { return wind.getTelemetryStartleFlash(); }
    float getTelemetryBirdChirpPulse() const noexcept { return wind.getTelemetryBirdChirpPulse(); }
    float getTelemetryMorph() const noexcept        { return morphTarget.load(std::memory_order_relaxed); }
    int   getTelemetrySourceCode() const noexcept   { return wind.getTelemetrySourceCode(); }
    int   getTelemetryChordRoot() const noexcept    { return harp.getTelemetryChordRoot(); }
    int   getTelemetryChordType() const noexcept    { return harp.getTelemetryChordType(); }
    float getStringEnergy(int s) const noexcept     { return harp.getStringEnergy(s); }
    float getTelemetryFingerActivity() const noexcept { return std::max(wind.getTelemetryFingerActivity(), harp.getTelemetryFingerActivity()); }
    float getTelemetryFinger(int idx) const noexcept { return wind.getTelemetryFinger(idx); }

private:
    WindscapeVoice wind;
    AeolianHarpVoice harp;
    std::atomic<float> morphTarget { 0.50f };
    OnePoleSmoother morphSmoother;

    std::array<float, kChunkSize> windBufL {};
    std::array<float, kChunkSize> windBufR {};
    std::array<float, kChunkSize> harpBufL {};
    std::array<float, kChunkSize> harpBufR {};
};

} // namespace mimo::dsp
