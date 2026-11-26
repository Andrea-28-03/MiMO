#pragma once

#include "CT200SoundBank.h"
#include "CT200ToneProfiles.h"
#include "../../DSPUtils.h"
#include "../Effects/SVFFilter.h"
#include <array>
#include <cstdint>

namespace mimo::dsp::ct200
{

// ============================================================================
// Motore Polifonico Multi-Sintesi CT-S200 (Zero Allocazioni in Audio Thread)
// ============================================================================
class CT200PolyVoice
{
public:
    static constexpr int kKarplusMaxDelay = 2048;

    void resetVoice(double sampleRate) noexcept;
    void noteOn(int note, float velocity, const ToneEntry& tone, double sampleRate,
                float macroCutoffHz, float macroDecaySec, float macroReso, float macroMorph,
                uint32_t& rng, float autoGateSec = -1.0f) noexcept;
    void noteOffVoice() noexcept;

    void renderSample(const ToneEntry& tone, double sampleRate,
                      float macroCutoffHz, float macroDecaySec, float macroReso, float macroMorph,
                      float& outL, float& outR, uint32_t& rng) noexcept;

    bool isActive() const noexcept { return active; }
    int getMidiNote() const noexcept { return midiNote; }
    float getAge() const noexcept { return age; }

private:
    static float polyBlep(float t, float dt) noexcept;
    static float polySaw(float p, float dt) noexcept;
    static float polyPulse(float p, float dt, float duty) noexcept;
    static float nextRandBipolar(uint32_t& rng) noexcept;

    float readKarplusFrac(float delaySamples) const noexcept;
    float renderKarplusStep(float cutoffHz, float dampGain, float drive, float feedbackMod = 0.0f) noexcept;

    bool active = false;
    int midiNote = -1;
    float freq = 220.0f;
    float vel = 0.8f;
    float age = 0.0f;
    float panL = 0.707f;
    float panR = 0.707f;

    float phase = 0.0f;
    float phase2 = 0.0f;
    float phase3 = 0.0f;
    float phase4 = 0.0f;
    float modPhase = 0.0f;
    float lfoPhase = 0.0f;
    float pitchEnv = 0.0f;
    float filterEnv = 0.0f;
    float transientBurst = 0.0f;

    AnalogADSR adsr;

    // Linea di ritardo Karplus-Strong con lettura frazionaria (intonazione esatta)
    std::array<float, kKarplusMaxDelay> delayLine {};
    float delaySamplesF = 128.0f;
    int delayWritePos = 0;
    float lpState = 0.0f;
    float pluckLastOut = 0.0f;
    float pluckDamp = 0.992f;

    // Filtri TPT Zavalishin per forma spettrale e formanti reali per strumento
    SVF_ZDF voiceFilter;
    SVF_ZDF formant1;
    SVF_ZDF formant2;
    SVF_ZDF breathFilter;

    // Stato filtri 1-polo leggeri
    float dcPrevIn = 0.0f;
    float dcPrevOut = 0.0f;
    float smoothEnv = 0.0f;
    float autoGateTargetSec = -1.0f;
};

} // namespace mimo::dsp::ct200
