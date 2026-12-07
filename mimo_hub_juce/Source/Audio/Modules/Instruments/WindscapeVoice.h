#pragma once

#include "../../DSPUtils.h"
#include "../../NodeAudioProcessor.h"
#include "../Effects/SVFFilter.h"
#include <array>
#include <atomic>
#include <cmath>
#include <algorithm>

namespace mimo::dsp
{

// ============================================================================
// Windscape 3D (ins-wind-theremin) — Categoria "Eolo & Vento"
// Clean-room procedural gestural wind & bioacoustic landscape:
// - 5-layer wind synthesis (Breeze, Gust/Leaf Whoosh, Strouhal Aeolian Howl,
//   Air Pressure Rumble, Procedural Birdsong + Startle Wing-Flutter)
// - Multi-input: 3D Hand Tracking (MediaPipe), on-card XY Pad, MIDI, Mic Breath
// - Directional stereo spatialization (equal-power pan + ITD + head-shadow LPF)
// - Stillness detection -> birds emerge in calm; fast gusts startle & flee
// ============================================================================
class WindscapeVoice : public mimo::audio::NodeAudioProcessor
{
public:
    static constexpr int kItdBufferSize = 64; // > 0.6 ms at 96 kHz

    void reset(double sampleRate) noexcept override
    {
        sr = std::max(8000.0, sampleRate);
        invSr = 1.0f / static_cast<float>(sr);

        posXSmoother.reset(sr, 0.045f);
        posYSmoother.reset(sr, 0.045f);
        posZSmoother.reset(sr, 0.055f);
        gustSmoother.reset(sr, 0.030f);
        breezeParamSmoother.reset(sr, 0.040f);
        gustParamSmoother.reset(sr, 0.040f);
        birdsParamSmoother.reset(sr, 0.050f);
        spaceParamSmoother.reset(sr, 0.045f);
        micEnvSmoother.reset(sr, 0.050f);
        midiEnvSmoother.reset(sr, 0.040f);
        birdPresenceSmoother.reset(sr, 0.850f);
        fistSmoother.reset(sr, 0.035f);
        tiltSmoother.reset(sr, 0.035f);
        for (size_t f = 0; f < fingerSmoothers.size(); ++f)
        {
            fingerSmoothers[f].reset(sr, 0.025f);
            fingerSmoothers[f].setCurrentAndTarget(0.0f);
            prevFingerVals[f] = 0.0f;
        }
        fistSmoother.setCurrentAndTarget(0.0f);
        tiltSmoother.setCurrentAndTarget(0.5f);
        fingerActivityEnergy = 0.0f;
        smoothFist = 0.0f;
        smoothTilt = 0.5f;

        posXSmoother.setCurrentAndTarget(0.5f);
        posYSmoother.setCurrentAndTarget(0.35f);
        posZSmoother.setCurrentAndTarget(0.35f);
        gustSmoother.setCurrentAndTarget(0.0f);
        breezeParamSmoother.setCurrentAndTarget(breezeFloor.load(std::memory_order_acquire));
        gustParamSmoother.setCurrentAndTarget(gustSens.load(std::memory_order_acquire));
        birdsParamSmoother.setCurrentAndTarget(birdsAmount.load(std::memory_order_acquire));
        spaceParamSmoother.setCurrentAndTarget(spaceAmount.load(std::memory_order_acquire));
        micEnvSmoother.setCurrentAndTarget(0.0f);
        midiEnvSmoother.setCurrentAndTarget(0.0f);
        birdPresenceSmoother.setCurrentAndTarget(0.0f);

        breezeLpfL.reset(sr);
        breezeLpfR.reset(sr);
        gustBpfL.reset(sr);
        gustBpfR.reset(sr);
        leafHpf.reset(sr);
        howlBpf1.reset(sr);
        howlBpf2.reset(sr);
        rumbleLpf.reset(sr);
        flutterBpf.reset(sr);
        shadowLpfL.reset(sr);
        shadowLpfR.reset(sr);

        breezeLpfL.setParameters(360.0f, 0.7f, SVF_ZDF::Mode::LowPass);
        breezeLpfR.setParameters(420.0f, 0.7f, SVF_ZDF::Mode::LowPass);
        gustBpfL.setParameters(720.0f, 1.4f, SVF_ZDF::Mode::BandPass);
        gustBpfR.setParameters(860.0f, 1.4f, SVF_ZDF::Mode::BandPass);
        leafHpf.setParameters(3400.0f, 0.9f, SVF_ZDF::Mode::BandPass);
        howlBpf1.setParameters(340.0f, 10.5f, SVF_ZDF::Mode::BandPass);
        howlBpf2.setParameters(610.0f, 9.0f, SVF_ZDF::Mode::BandPass);
        rumbleLpf.setParameters(92.0f, 0.7f, SVF_ZDF::Mode::LowPass);
        flutterBpf.setParameters(1450.0f, 1.8f, SVF_ZDF::Mode::BandPass);
        shadowLpfL.setParameters(14000.0f, 0.7f, SVF_ZDF::Mode::LowPass);
        shadowLpfR.setParameters(14000.0f, 0.7f, SVF_ZDF::Mode::LowPass);

        itdBufL.fill(0.0f);
        itdBufR.fill(0.0f);
        itdWriteIdx = 0;

        pinkB0 = pinkB1 = pinkB2 = pinkB3 = pinkB4 = pinkB5 = pinkB6 = 0.0f;
        pinkR0 = pinkR1 = pinkR2 = 0.0f;
        brownState = 0.0f;

        lfoPhase1 = 0.0f;
        lfoPhase2 = 0.27f;
        lfoPhase3 = 0.61f;
        howlOscPhase = 0.0f;
        flutterLfoPhase = 0.0f;

        prevTrackX = targetX.load(std::memory_order_acquire);
        prevTrackY = targetY.load(std::memory_order_acquire);
        prevTrackZ = targetZ.load(std::memory_order_acquire);
        gustEnergy = 0.0f;
        stillnessSec = 0.0f;
        startleTimer = 0.0f;
        startlePan = 0.75f;
        controlSubCounter = 0;

        for (size_t b = 0; b < birds.size(); ++b)
        {
            auto& bv = birds[b];
            bv.active = false;
            bv.phase = 0.0f;
            bv.modPhase = 0.0f;
            bv.chirpPos = 0.0f;
            bv.chirpDur = 0.11f;
            bv.chirpsRemaining = 0;
            bv.gapTimer = (b == 0) ? 0.4f : 1.5f;
            bv.baseFreq = (b == 0) ? 2850.0f : 3420.0f;
            bv.endFreq = bv.baseFreq * 1.25f;
            bv.pan = (b == 0) ? 0.28f : 0.72f;
            bv.trillRate = (b == 0) ? 31.0f : 38.0f;
        }
        alarmActive = false;
        alarmPhase = 0.0f;
        alarmPos = 0.0f;
        alarmCount = 0;

        telemetryX.store(0.5f, std::memory_order_relaxed);
        telemetryY.store(0.35f, std::memory_order_relaxed);
        telemetryWind.store(0.0f, std::memory_order_relaxed);
        telemetryGust.store(0.0f, std::memory_order_relaxed);
        telemetryBirdPresence.store(0.0f, std::memory_order_relaxed);
        telemetryStartleFlash.store(0.0f, std::memory_order_relaxed);
        telemetryBirdChirpPulse.store(0.0f, std::memory_order_relaxed);
        telemetryFingerActivity.store(0.0f, std::memory_order_relaxed);
    }

    void setHandFingers(const std::array<float, 5>& fingers,
                        float fistVal,
                        float tiltVal,
                        bool isPresent) noexcept
    {
        if (isPresent)
        {
            for (size_t i = 0; i < 5; ++i)
                targetFingers[i].store(juce::jlimit(0.0f, 1.0f, fingers[i]), std::memory_order_release);
            targetFist.store(juce::jlimit(0.0f, 1.0f, fistVal), std::memory_order_release);
            targetTilt.store(juce::jlimit(0.0f, 1.0f, tiltVal), std::memory_order_release);
            fingersPresent.store(true, std::memory_order_release);
        }
        else
        {
            fingersPresent.store(false, std::memory_order_release);
            for (size_t i = 0; i < 5; ++i)
                targetFingers[i].store(0.0f, std::memory_order_release);
            targetFist.store(0.0f, std::memory_order_release);
            targetTilt.store(0.5f, std::memory_order_release);
        }
    }

    void setFingerModEnabled(bool enabled) noexcept
    {
        fingerModEnabled.store(enabled, std::memory_order_release);
        if (!enabled)
            telemetryFingerActivity.store(0.0f, std::memory_order_relaxed);
    }

    bool isFingerModEnabled() const noexcept { return fingerModEnabled.load(std::memory_order_acquire); }
    bool areFingersPresent() const noexcept  { return fingersPresent.load(std::memory_order_acquire); }

    // ------------------------------------------------------------------------
    // Input Handlers (3D Hand, XY Pad, MIDI, Mic Breath)
    // ------------------------------------------------------------------------
    void setHand3D(float x, float y, float z, bool isPresent) noexcept
    {
        if (isPresent)
        {
            targetX.store(juce::jlimit(0.0f, 1.0f, x), std::memory_order_release);
            targetY.store(juce::jlimit(0.0f, 1.0f, y), std::memory_order_release);
            targetZ.store(juce::jlimit(0.0f, 1.0f, z), std::memory_order_release);
            handActive.store(true, std::memory_order_release);
            activeSourceCode.store(2, std::memory_order_release);
        }
        else
        {
            const bool wasActive = handActive.exchange(false, std::memory_order_acq_rel);
            if (wasActive && !padInteracting.load(std::memory_order_acquire)
                && !midiActive.load(std::memory_order_acquire))
            {
                activeSourceCode.store(micBreathEnabled.load(std::memory_order_acquire) ? 4 : 0,
                                       std::memory_order_release);
            }
        }
    }

    void setPadXY(float x, float y, bool interacting) noexcept
    {
        const float cx = juce::jlimit(0.0f, 1.0f, x);
        const float cy = juce::jlimit(0.0f, 1.0f, y);
        targetX.store(cx, std::memory_order_release);
        targetY.store(cy, std::memory_order_release);
        padInteracting.store(interacting, std::memory_order_release);

        if (interacting)
        {
            targetZ.store(0.65f, std::memory_order_release);
            activeSourceCode.store(1, std::memory_order_release);
        }
        else if (!handActive.load(std::memory_order_acquire)
                 && !midiActive.load(std::memory_order_acquire))
        {
            activeSourceCode.store(micBreathEnabled.load(std::memory_order_acquire) ? 4 : 0,
                                   std::memory_order_release);
        }
    }

    void pushMicBlock(const float* mono, int numSamples) noexcept
    {
        if (mono == nullptr || numSamples <= 0 || !micBreathEnabled.load(std::memory_order_acquire))
        {
            micTargetEnv.store(0.0f, std::memory_order_release);
            return;
        }

        double sumSq = 0.0;
        for (int i = 0; i < numSamples; ++i)
        {
            const double s = static_cast<double>(mono[i]);
            sumSq += s * s;
        }
        const float rms = static_cast<float>(std::sqrt(sumSq / static_cast<double>(numSamples)));
        // Soglia anti-rumore ambientale (~0.015), scaling reattivo al soffio
        const float gated = std::max(0.0f, rms - 0.015f) * 4.8f;
        const float clamped = juce::jlimit(0.0f, 1.0f, gated);
        micTargetEnv.store(clamped, std::memory_order_release);

        if (clamped > 0.06f && !handActive.load(std::memory_order_acquire)
            && !padInteracting.load(std::memory_order_acquire))
        {
            activeSourceCode.store(4, std::memory_order_release);
        }
    }

    void trigger(int voiceIndex, float velocity) noexcept override
    {
        const float v = juce::jlimit(0.15f, 1.0f, velocity);
        const float panGuess = juce::jlimit(0.1f, 0.9f, static_cast<float>(voiceIndex % 12) / 11.0f);
        targetX.store(panGuess, std::memory_order_release);
        pendingTriggerImpulse.store(std::max(pendingTriggerImpulse.load(std::memory_order_relaxed), v),
                                    std::memory_order_release);
    }

    void triggerMidiNote(int midiNote, float velocity) noexcept override
    {
        const int clamped = juce::jlimit(0, 127, midiNote);
        targetMidiNote.store(clamped, std::memory_order_release);
        const float vel = juce::jlimit(0.1f, 1.0f, velocity);

        // Mappa la nota MIDI su direzione X e registro Y dello whistle
        const float normNote = juce::jlimit(0.0f, 1.0f, static_cast<float>(clamped - 36) / 48.0f);
        targetX.store(0.12f + normNote * 0.76f, std::memory_order_release);
        targetY.store(0.20f + normNote * 0.72f, std::memory_order_release);
        midiNoteFreqHz.store(440.0f * std::pow(2.0f, (static_cast<float>(clamped) - 69.0f) / 12.0f),
                             std::memory_order_release);
        midiVelocityEnv.store(vel, std::memory_order_release);
        midiActive.store(true, std::memory_order_release);
        activeSourceCode.store(3, std::memory_order_release);
        pendingTriggerImpulse.store(std::max(pendingTriggerImpulse.load(std::memory_order_relaxed), vel * 0.85f),
                                    std::memory_order_release);
    }

    void releaseMidiNote(int /*midiNote*/) noexcept override
    {
        midiActive.store(false, std::memory_order_release);
        midiVelocityEnv.store(0.0f, std::memory_order_release);
        if (!handActive.load(std::memory_order_acquire) && !padInteracting.load(std::memory_order_acquire))
            activeSourceCode.store(micBreathEnabled.load(std::memory_order_acquire) ? 4 : 0,
                                   std::memory_order_release);
    }

    void noteOff() noexcept override
    {
        midiActive.store(false, std::memory_order_release);
        midiVelocityEnv.store(0.0f, std::memory_order_release);
    }

    void allNotesOffPanic() noexcept override
    {
        midiActive.store(false, std::memory_order_release);
        midiVelocityEnv.store(0.0f, std::memory_order_release);
        handActive.store(false, std::memory_order_release);
        fingersPresent.store(false, std::memory_order_release);
        padInteracting.store(false, std::memory_order_release);
        micTargetEnv.store(0.0f, std::memory_order_release);
        pendingTriggerImpulse.store(0.0f, std::memory_order_release);
        gustEnergy = 0.0f;
        fingerActivityEnergy = 0.0f;
        telemetryFingerActivity.store(0.0f, std::memory_order_relaxed);
        startleTimer = 0.0f;
        alarmActive = false;
        for (auto& bv : birds)
            bv.active = false;
        activeSourceCode.store(0, std::memory_order_release);
    }

    void setParameter(const juce::String& paramKey, float normalizedValue) override
    {
        const float v = juce::jlimit(0.0f, 1.0f, normalizedValue);

        if (paramKey == "vol" || paramKey == "volume")
        {
            setOutputGain(v * 1.5f);
        }
        else if (paramKey == "breeze")
        {
            breezeFloor.store(v, std::memory_order_release);
        }
        else if (paramKey == "gust")
        {
            gustSens.store(v, std::memory_order_release);
        }
        else if (paramKey == "birds")
        {
            birdsAmount.store(v, std::memory_order_release);
        }
        else if (paramKey == "space")
        {
            spaceAmount.store(v, std::memory_order_release);
        }
        else if (paramKey == "pad_x" || paramKey == "mod:x" || paramKey == "x")
        {
            targetX.store(v, std::memory_order_release);
        }
        else if (paramKey == "pad_y" || paramKey == "mod:y" || paramKey == "y")
        {
            targetY.store(v, std::memory_order_release);
        }
        else if (paramKey == "mod:z" || paramKey == "z")
        {
            targetZ.store(v, std::memory_order_release);
        }
        else if (paramKey == "mic_breath")
        {
            const bool en = (v >= 0.5f);
            micBreathEnabled.store(en, std::memory_order_release);
            if (!en)
                micTargetEnv.store(0.0f, std::memory_order_release);
        }
        else if (paramKey == "finger_mod")
        {
            setFingerModEnabled(v >= 0.5f);
        }
        else if (paramKey == "calm_reset")
        {
            if (v >= 0.5f)
            {
                targetX.store(0.5f, std::memory_order_release);
                targetY.store(0.35f, std::memory_order_release);
                targetZ.store(0.25f, std::memory_order_release);
                gustEnergy = 0.0f;
                startleTimer = 0.0f;
            }
        }
    }

    void setMicBreathEnabled(bool enabled) noexcept
    {
        micBreathEnabled.store(enabled, std::memory_order_release);
        if (!enabled)
        {
            micTargetEnv.store(0.0f, std::memory_order_release);
            if (activeSourceCode.load(std::memory_order_acquire) == 4)
                activeSourceCode.store(0, std::memory_order_release);
        }
    }

    bool isMicBreathEnabled() const noexcept { return micBreathEnabled.load(std::memory_order_acquire); }

    // ------------------------------------------------------------------------
    // Audio Processing Block (Real-time Safe, Zero Allocations)
    // ------------------------------------------------------------------------
    void processBlock(float* left, float* right, int numSamples) noexcept override
    {
        if (numSamples <= 0)
            return;

        breezeParamSmoother.setTarget(breezeFloor.load(std::memory_order_acquire));
        gustParamSmoother.setTarget(gustSens.load(std::memory_order_acquire));
        birdsParamSmoother.setTarget(birdsAmount.load(std::memory_order_acquire));
        spaceParamSmoother.setTarget(spaceAmount.load(std::memory_order_acquire));

        const float tx = targetX.load(std::memory_order_acquire);
        const float ty = targetY.load(std::memory_order_acquire);
        const float tz = targetZ.load(std::memory_order_acquire);
        posXSmoother.setTarget(tx);
        posYSmoother.setTarget(ty);
        posZSmoother.setTarget(tz);

        micEnvSmoother.setTarget(micBreathEnabled.load(std::memory_order_acquire)
                                     ? micTargetEnv.load(std::memory_order_acquire)
                                     : 0.0f);
        midiEnvSmoother.setTarget(midiActive.load(std::memory_order_acquire)
                                      ? midiVelocityEnv.load(std::memory_order_acquire)
                                      : 0.0f);

        const bool useFingers = fingerModEnabled.load(std::memory_order_acquire)
                             && fingersPresent.load(std::memory_order_acquire);
        for (size_t f = 0; f < 5; ++f)
            fingerSmoothers[f].setTarget(useFingers ? targetFingers[f].load(std::memory_order_acquire) : 0.0f);
        fistSmoother.setTarget(useFingers ? targetFist.load(std::memory_order_acquire) : 0.0f);
        tiltSmoother.setTarget(useFingers ? targetTilt.load(std::memory_order_acquire) : 0.5f);

        const float trigPulse = pendingTriggerImpulse.exchange(0.0f, std::memory_order_acq_rel);
        if (trigPulse > 0.01f)
            gustEnergy = std::max(gustEnergy, trigPulse * 0.9f);

        const bool isHandOrPadActive = handActive.load(std::memory_order_acquire)
                                    || padInteracting.load(std::memory_order_acquire);
        const bool isMidiOn = midiActive.load(std::memory_order_acquire);
        const float midiHz = midiNoteFreqHz.load(std::memory_order_acquire);

        float chirpPulsePeak = 0.0f;

        for (int i = 0; i < numSamples; ++i)
        {
            const float px = posXSmoother.getNextValue();
            const float py = posYSmoother.getNextValue();
            const float pz = posZSmoother.getNextValue();
            const float breezeLvl = breezeParamSmoother.getNextValue();
            const float gustLvl = gustParamSmoother.getNextValue();
            const float birdsLvl = birdsParamSmoother.getNextValue();
            const float spaceLvl = spaceParamSmoother.getNextValue();
            const float micEnv = micEnvSmoother.getNextValue();
            const float midiEnv = midiEnvSmoother.getNextValue();
            std::array<float, 5> curFingers {};
            for (size_t f = 0; f < 5; ++f)
                curFingers[f] = fingerSmoothers[f].getNextValue();
            smoothFist = fistSmoother.getNextValue();
            smoothTilt = tiltSmoother.getNextValue();

            // Aggiorna cinematica movimento & filtri ogni 32 campioni (~0.66 ms a 48 kHz)
            if ((controlSubCounter++ & 31) == 0)
            {
                const float dt = 32.0f * invSr;
                const float dx = px - prevTrackX;
                const float dy = py - prevTrackY;
                const float dz = pz - prevTrackZ;
                const float horzVel = dx / std::max(1.0e-4f, dt);
                const float speed = std::sqrt(dx * dx + dy * dy + 0.45f * dz * dz) / std::max(1.0e-4f, dt);

                prevTrackX = px;
                prevTrackY = py;
                prevTrackZ = pz;

                float fingerVelSum = 0.0f;
                for (size_t f = 0; f < 5; ++f)
                {
                    fingerVelSum += std::abs(curFingers[f] - prevFingerVals[f]);
                    prevFingerVals[f] = curFingers[f];
                }
                const float rawFingerActivity = useFingers
                    ? juce::jlimit(0.0f, 1.0f, (fingerVelSum / (std::max(1.0e-4f, dt) * 6.5f)) + smoothFist * 0.25f)
                    : 0.0f;
                const float fAtk = 1.0f - std::exp(-dt / 0.020f);
                const float fRel = 1.0f - std::exp(-dt / 0.260f);
                fingerActivityEnergy += (rawFingerActivity - fingerActivityEnergy)
                                        * ((rawFingerActivity > fingerActivityEnergy) ? fAtk : fRel);

                // Velocità gestuale normalizzata: 0.15 u/s ~ movimento lento, 2.2 u/s ~ raffica intensa
                const float rawMotionGust = juce::jlimit(0.0f, 1.0f, (speed - 0.06f) / 1.85f);
                const float fingerGust = useFingers ? (fingerActivityEnergy * 0.48f) : 0.0f;
                const float inputGust = std::max({ rawMotionGust, fingerGust, micEnv * 0.95f, midiEnv * 0.80f });

                const float attackCoeff = 1.0f - std::exp(-dt / 0.025f);
                const float releaseCoeff = 1.0f - std::exp(-dt / 0.420f);
                const float c = (inputGust > gustEnergy) ? attackCoeff : releaseCoeff;
                gustEnergy += (inputGust - gustEnergy) * c;

                const float effectiveWind = juce::jlimit(
                    0.0f, 1.0f,
                    breezeLvl * 0.50f + gustEnergy * (0.45f + gustLvl * 0.80f));

                // Macchina a stati Quiete <-> Spavento Uccelli
                const bool calmNow = (gustEnergy < 0.22f) && (micEnv < 0.14f) && !isMidiOn;
                if (calmNow)
                {
                    stillnessSec = std::min(12.0f, stillnessSec + dt);
                }
                else
                {
                    // Se ero in quiete con uccelli presenti e arriva una raffica brusca -> SPAVENTO!
                    const float birdNow = birdPresenceSmoother.getCurrentValue();
                    if (birdNow > 0.20f && (gustEnergy > 0.44f || rawMotionGust > 0.52f))
                    {
                        startleTimer = 0.58f;
                        startlePan = (px < 0.5f) ? 0.84f : 0.16f;
                        stillnessSec = 0.0f;
                        birdPresenceSmoother.setCurrentAndTarget(0.0f);
                        telemetryStartleFlash.store(1.0f, std::memory_order_release);

                        // Ferma canti tranquilli e avvia 2 cinguettii d'allarme in fuga
                        for (auto& bv : birds)
                            bv.active = false;
                        alarmActive = true;
                        alarmPhase = 0.0f;
                        alarmPos = 0.0f;
                        alarmCount = 2;
                    }
                    else if (gustEnergy > 0.28f)
                    {
                        stillnessSec = std::max(0.0f, stillnessSec - dt * 3.5f);
                    }
                }

                if (startleTimer > 0.0f)
                    startleTimer = std::max(0.0f, startleTimer - dt);

                const float targetBirdPresence = (stillnessSec > 2.2f && startleTimer <= 0.0f)
                    ? juce::jlimit(0.0f, 1.0f, (stillnessSec - 2.2f) / 2.2f) * birdsLvl
                    : 0.0f;
                birdPresenceSmoother.setTarget(targetBirdPresence);

                // Aggiorna parametri filtri per i 4 strati di vento
                const float dopplerShift = juce::jlimit(-0.22f, 0.22f, horzVel * 0.08f);
                const float lfo1 = std::sin(lfoPhase1 * juce::MathConstants<float>::twoPi);
                const float lfo2 = std::sin(lfoPhase2 * juce::MathConstants<float>::twoPi);
                const float lfo3 = std::sin(lfoPhase3 * juce::MathConstants<float>::twoPi);

                const float breezeCutL = juce::jlimit(140.0f, 1600.0f, 210.0f + breezeLvl * 420.0f + lfo1 * 95.0f + py * 260.0f);
                const float breezeCutR = juce::jlimit(140.0f, 1600.0f, 240.0f + breezeLvl * 450.0f + lfo2 * 105.0f + py * 280.0f);
                breezeLpfL.setParameters(breezeCutL, 0.72f, SVF_ZDF::Mode::LowPass);
                breezeLpfR.setParameters(breezeCutR, 0.72f, SVF_ZDF::Mode::LowPass);

                const float gustFreqBase = (340.0f + effectiveWind * 2600.0f + py * 950.0f) * (1.0f + dopplerShift);
                const float gustCutL = juce::jlimit(120.0f, static_cast<float>(sr * 0.42), gustFreqBase * (0.94f + 0.08f * lfo1));
                const float gustCutR = juce::jlimit(120.0f, static_cast<float>(sr * 0.42), gustFreqBase * (1.05f + 0.08f * lfo3));
                gustBpfL.setParameters(gustCutL, 1.15f + effectiveWind * 1.4f, SVF_ZDF::Mode::BandPass);
                gustBpfR.setParameters(gustCutR, 1.15f + effectiveWind * 1.4f, SVF_ZDF::Mode::BandPass);

                const float tiltNorm = useFingers ? ((smoothTilt - 0.5f) * 2.0f) : 0.0f;
                const float leafCut = juce::jlimit(1600.0f, static_cast<float>(sr * 0.42),
                                                   2600.0f + effectiveWind * 3200.0f
                                                   + (useFingers ? fingerActivityEnergy * 1800.0f + tiltNorm * 450.0f : 0.0f));
                leafHpf.setParameters(leafCut, 0.95f + (useFingers ? fingerActivityEnergy * 0.45f : 0.0f), SVF_ZDF::Mode::BandPass);

                // Numero di Strouhal semplificato f_s = St * v / d -> pitch ululato guidato da vento + asse Y (o MIDI)
                const float fingerFistSpread = useFingers ? (smoothFist * 5.0f) : 0.0f;
                const float baseWhistleHz = isMidiOn
                    ? midiHz
                    : (175.0f + std::pow(py, 1.35f) * 820.0f + effectiveWind * 420.0f + lfo2 * 38.0f + tiltNorm * 135.0f);
                const float howlF1 = juce::jlimit(80.0f, static_cast<float>(sr * 0.42), baseWhistleHz);
                const float howlF2 = juce::jlimit(120.0f, static_cast<float>(sr * 0.42), baseWhistleHz * 1.62f + lfo3 * 22.0f);
                const float howlQ = 7.5f + effectiveWind * 6.5f + fingerFistSpread;
                howlBpf1.setParameters(howlF1, howlQ, SVF_ZDF::Mode::BandPass);
                howlBpf2.setParameters(howlF2, howlQ * 0.85f, SVF_ZDF::Mode::BandPass);
                currentHowlHz = howlF1;

                rumbleLpf.setParameters(58.0f + effectiveWind * 75.0f, 0.72f, SVF_ZDF::Mode::LowPass);

                // Head-shadow LPF per enfatizzare la direzione sinistra/destra
                const float panOffset = (px - 0.5f) * 2.0f * spaceLvl; // -1..+1
                const float farCutL = (panOffset > 0.0f) ? (15000.0f - panOffset * 10500.0f) : 15000.0f;
                const float farCutR = (panOffset < 0.0f) ? (15000.0f + panOffset * 10500.0f) : 15000.0f;
                shadowLpfL.setParameters(juce::jlimit(1800.0f, 16000.0f, farCutL), 0.65f, SVF_ZDF::Mode::LowPass);
                shadowLpfR.setParameters(juce::jlimit(1800.0f, 16000.0f, farCutR), 0.65f, SVF_ZDF::Mode::LowPass);

                // Telemetria GUI
                telemetryX.store(px, std::memory_order_relaxed);
                telemetryY.store(py, std::memory_order_relaxed);
                telemetryWind.store(effectiveWind, std::memory_order_relaxed);
                telemetryGust.store(gustEnergy, std::memory_order_relaxed);
                telemetryBirdPresence.store(birdPresenceSmoother.getCurrentValue(), std::memory_order_relaxed);
                telemetryFingerActivity.store(useFingers ? fingerActivityEnergy : 0.0f, std::memory_order_relaxed);

                const float prevFlash = telemetryStartleFlash.load(std::memory_order_relaxed);
                if (prevFlash > 0.001f)
                    telemetryStartleFlash.store(std::max(0.0f, prevFlash - dt * 1.8f), std::memory_order_relaxed);
            }

            // Avanza LFO lenti asincroni
            lfoPhase1 += 0.11f * invSr; if (lfoPhase1 >= 1.0f) lfoPhase1 -= 1.0f;
            lfoPhase2 += 0.19f * invSr; if (lfoPhase2 >= 1.0f) lfoPhase2 -= 1.0f;
            lfoPhase3 += 0.31f * invSr; if (lfoPhase3 >= 1.0f) lfoPhase3 -= 1.0f;

            // Generatore rumore PRNG veloce -> Bianco, Rosa (Paul Kellet), Marrone
            const float wL = nextWhite();
            const float wR = nextWhite();
            const float pinkL = nextPinkL(wL);
            const float pinkR = nextPinkR(wR);
            brownState = sanitizeSample(brownState * 0.9965f + wL * 0.045f);

            const float effectiveWind = juce::jlimit(
                0.0f, 1.0f,
                breezeLvl * 0.50f + gustEnergy * (0.45f + gustLvl * 0.80f));

            // Strato 1: Brezza morbida stereo
            const float breezeAmp = 0.08f + breezeLvl * 0.22f + (isHandOrPadActive ? pz * 0.07f : 0.0f);
            const float breezeOutL = breezeLpfL.process(pinkL) * breezeAmp;
            const float breezeOutR = breezeLpfR.process(pinkR) * breezeAmp;

            // Strato 2: Raffica & fruscio foglie (cambia molto con la velocità del gesto)
            const float gustAmp = std::pow(gustEnergy, 1.15f) * (0.45f + gustLvl * 0.95f);
            const float gustMod = 0.72f + 0.28f * std::sin(lfoPhase3 * juce::MathConstants<float>::twoPi * 3.7f);
            const float gustOutL = gustBpfL.process(pinkL * 0.75f + wL * 0.25f) * gustAmp * gustMod;
            const float gustOutR = gustBpfR.process(pinkR * 0.75f + wR * 0.25f) * gustAmp * gustMod;
            const float leafRustleBoost = useFingers ? (1.0f + fingerActivityEnergy * 1.35f) : 1.0f;
            const float leafRustle = leafHpf.process(wL - wR) * std::pow(gustEnergy, 1.4f) * 0.24f * leafRustleBoost;

            // Strato 3: Ululato / Fischio Eolico di Strouhal
            const float howlThreshold = std::max(0.0f, effectiveWind - 0.22f) / 0.78f;
            const float howlAmp = std::pow(howlThreshold, 1.35f) * (0.28f + py * 0.35f + (isMidiOn ? 0.35f : 0.0f));
            howlOscPhase += currentHowlHz * invSr;
            if (howlOscPhase >= 1.0f) howlOscPhase -= 1.0f;
            const float howlSin = std::sin(howlOscPhase * juce::MathConstants<float>::twoPi);
            const float howlFiltered = (howlBpf1.process(pinkL) * 0.65f + howlBpf2.process(pinkR) * 0.45f);
            const float howlTone = (howlFiltered * 0.78f + howlSin * 0.14f) * howlAmp;

            // Strato 4: Rombo pressione d'aria grave
            const float rumbleOut = rumbleLpf.process(brownState) * (effectiveWind * effectiveWind) * 0.85f;

            // Mix base vento con spazializzazione direzionale (equal-power + ITD micro-delay + head-shadow)
            const float monoFocusL = breezeOutL + gustOutL + leafRustle * 0.5f + howlTone + rumbleOut;
            const float monoFocusR = breezeOutR + gustOutR - leafRustle * 0.5f + howlTone + rumbleOut;

            const float pan = juce::jlimit(0.05f, 0.95f, 0.5f + (px - 0.5f) * spaceLvl);
            const float panGainL = std::cos(pan * juce::MathConstants<float>::halfPi) * 1.4142f;
            const float panGainR = std::sin(pan * juce::MathConstants<float>::halfPi) * 1.4142f;

            itdBufL[static_cast<size_t>(itdWriteIdx)] = monoFocusL * panGainL;
            itdBufR[static_cast<size_t>(itdWriteIdx)] = monoFocusR * panGainR;

            const float maxItdSamples = std::min(static_cast<float>(kItdBufferSize - 2), 0.00055f * static_cast<float>(sr));
            const float panNorm = (pan - 0.5f) * 2.0f; // -1 (SX) .. +1 (DX)
            const int delayL = (panNorm > 0.0f) ? static_cast<int>(panNorm * maxItdSamples) : 0;
            const int delayR = (panNorm < 0.0f) ? static_cast<int>(-panNorm * maxItdSamples) : 0;

            const int readIdxL = (itdWriteIdx - delayL + kItdBufferSize) % kItdBufferSize;
            const int readIdxR = (itdWriteIdx - delayR + kItdBufferSize) % kItdBufferSize;
            itdWriteIdx = (itdWriteIdx + 1) % kItdBufferSize;

            float windL = shadowLpfL.process(itdBufL[static_cast<size_t>(readIdxL)]);
            float windR = shadowLpfR.process(itdBufR[static_cast<size_t>(readIdxR)]);

            // Strato 5: Uccellini procedurali nella quiete + frullo d'ali di fuga allo spavento
            const float birdPres = birdPresenceSmoother.getNextValue();
            float birdL = 0.0f;
            float birdR = 0.0f;
            float instChirp = 0.0f;

            if (birdPres > 0.01f)
            {
                for (size_t b = 0; b < birds.size(); ++b)
                {
                    const float sig = processBirdVoice(birds[b]);
                    if (sig != 0.0f)
                    {
                        const float bPan = juce::jlimit(0.1f, 0.9f, 0.5f + (birds[b].pan - 0.5f) * spaceLvl);
                        const float gL = std::cos(bPan * juce::MathConstants<float>::halfPi);
                        const float gR = std::sin(bPan * juce::MathConstants<float>::halfPi);
                        const float amp = birdPres * 0.34f;
                        birdL += sig * gL * amp;
                        birdR += sig * gR * amp;
                        instChirp = std::max(instChirp, std::abs(sig) * birdPres);
                    }
                }
            }

            // Frullo d'ali + cinguettio breve d'allarme quando si spaventano
            if (startleTimer > 0.0f)
            {
                flutterLfoPhase += 17.5f * invSr;
                if (flutterLfoPhase >= 1.0f) flutterLfoPhase -= 1.0f;
                const float wingPulse = std::pow(std::max(0.0f, std::sin(flutterLfoPhase * juce::MathConstants<float>::twoPi)), 2.0f);
                const float flutterEnv = juce::jlimit(0.0f, 1.0f, startleTimer / 0.58f) * birdsLvl;
                const float wingNoise = flutterBpf.process(wL) * wingPulse * flutterEnv * 0.48f;

                float alarmSig = 0.0f;
                if (alarmActive)
                {
                    alarmPos += invSr;
                    constexpr float alarmDur = 0.065f;
                    if (alarmPos >= alarmDur)
                    {
                        alarmPos = 0.0f;
                        alarmCount--;
                        if (alarmCount <= 0)
                            alarmActive = false;
                    }
                    else
                    {
                        const float u = alarmPos / alarmDur;
                        const float env = std::sin(u * juce::MathConstants<float>::pi);
                        const float fHz = 3600.0f + u * 1450.0f;
                        alarmPhase += fHz * invSr;
                        if (alarmPhase >= 1.0f) alarmPhase -= 1.0f;
                        alarmSig = std::sin(alarmPhase * juce::MathConstants<float>::twoPi) * env * flutterEnv * 0.25f;
                    }
                }

                const float fPan = juce::jlimit(0.08f, 0.92f, startlePan);
                birdL += (wingNoise + alarmSig) * std::cos(fPan * juce::MathConstants<float>::halfPi);
                birdR += (wingNoise + alarmSig) * std::sin(fPan * juce::MathConstants<float>::halfPi);
            }

            chirpPulsePeak = std::max(chirpPulsePeak, instChirp);

            const float outSampleL = sanitizeSample(softClipTanh((windL + birdL) * 0.92f));
            const float outSampleR = sanitizeSample(softClipTanh((windR + birdR) * 0.92f));

            if (left != nullptr)  left[i] = outSampleL;
            if (right != nullptr) right[i] = outSampleR;
        }

        const float prevChirp = telemetryBirdChirpPulse.load(std::memory_order_relaxed);
        telemetryBirdChirpPulse.store(std::max(chirpPulsePeak, prevChirp * 0.84f), std::memory_order_relaxed);
    }

    // ------------------------------------------------------------------------
    // Telemetria 60 FPS per WindModuleUi
    // ------------------------------------------------------------------------
    float getTelemetryX() const noexcept            { return telemetryX.load(std::memory_order_relaxed); }
    float getTelemetryY() const noexcept            { return telemetryY.load(std::memory_order_relaxed); }
    float getTelemetryWind() const noexcept         { return telemetryWind.load(std::memory_order_relaxed); }
    float getTelemetryGust() const noexcept         { return telemetryGust.load(std::memory_order_relaxed); }
    float getTelemetryBirdPresence() const noexcept { return telemetryBirdPresence.load(std::memory_order_relaxed); }
    float getTelemetryStartleFlash() const noexcept { return telemetryStartleFlash.load(std::memory_order_relaxed); }
    float getTelemetryBirdChirpPulse() const noexcept { return telemetryBirdChirpPulse.load(std::memory_order_relaxed); }
    int   getTelemetrySourceCode() const noexcept   { return activeSourceCode.load(std::memory_order_relaxed); }
    float getTelemetryFingerActivity() const noexcept { return telemetryFingerActivity.load(std::memory_order_relaxed); }
    float getTelemetryFinger(int idx) const noexcept
    {
        if (idx < 0 || idx >= 5) return 0.0f;
        return fingerModEnabled.load(std::memory_order_acquire)
            ? targetFingers[static_cast<size_t>(idx)].load(std::memory_order_relaxed)
            : 0.0f;
    }

private:
    struct BirdVoice
    {
        bool active = false;
        float phase = 0.0f;
        float modPhase = 0.0f;
        float chirpPos = 0.0f;
        float chirpDur = 0.11f;
        int chirpsRemaining = 0;
        float gapTimer = 1.0f;
        float baseFreq = 3000.0f;
        float endFreq = 3800.0f;
        float trillRate = 32.0f;
        float pan = 0.3f;
    };

    float nextWhite() noexcept
    {
        rngState ^= rngState << 13;
        rngState ^= rngState >> 17;
        rngState ^= rngState << 5;
        return static_cast<float>(static_cast<int32_t>(rngState)) * 4.65661287e-10f;
    }

    float nextUniform01() noexcept
    {
        rngState ^= rngState << 13;
        rngState ^= rngState >> 17;
        rngState ^= rngState << 5;
        return static_cast<float>(rngState & 0x00FFFFFFu) / static_cast<float>(0x01000000u);
    }

    // Filtro rosa 7-stadi (Paul Kellet) + variante economica 3-stadi per canale destro decorrelato
    float nextPinkL(float white) noexcept
    {
        pinkB0 = 0.99886f * pinkB0 + white * 0.0555179f;
        pinkB1 = 0.99332f * pinkB1 + white * 0.0750759f;
        pinkB2 = 0.96900f * pinkB2 + white * 0.1538520f;
        pinkB3 = 0.86650f * pinkB3 + white * 0.3104856f;
        pinkB4 = 0.55000f * pinkB4 + white * 0.5329522f;
        pinkB5 = -0.7616f * pinkB5 - white * 0.0168980f;
        const float out = pinkB0 + pinkB1 + pinkB2 + pinkB3 + pinkB4 + pinkB5 + pinkB6 + white * 0.5362f;
        pinkB6 = white * 0.115926f;
        return out * 0.11f;
    }

    float nextPinkR(float white) noexcept
    {
        pinkR0 = 0.99765f * pinkR0 + white * 0.0990460f;
        pinkR1 = 0.96300f * pinkR1 + white * 0.2965164f;
        pinkR2 = 0.57000f * pinkR2 + white * 1.0526913f;
        return (pinkR0 + pinkR1 + pinkR2 + white * 0.1848f) * 0.16f;
    }

    float processBirdVoice(BirdVoice& bv) noexcept
    {
        if (!bv.active)
        {
            bv.gapTimer -= invSr;
            if (bv.gapTimer <= 0.0f)
            {
                if (bv.chirpsRemaining <= 0)
                {
                    bv.chirpsRemaining = 2 + static_cast<int>(nextUniform01() * 3.9f);
                    bv.pan = juce::jlimit(0.12f, 0.88f, 0.22f + nextUniform01() * 0.56f);
                }
                bv.active = true;
                bv.chirpPos = 0.0f;
                bv.chirpDur = 0.065f + nextUniform01() * 0.095f;
                bv.baseFreq = 2200.0f + nextUniform01() * 2100.0f;
                const float sweepMul = (nextUniform01() > 0.35f) ? (1.18f + nextUniform01() * 0.32f)
                                                                 : (0.72f + nextUniform01() * 0.18f);
                bv.endFreq = juce::jlimit(1800.0f, 5400.0f, bv.baseFreq * sweepMul);
                bv.trillRate = 24.0f + nextUniform01() * 22.0f;
                bv.chirpsRemaining--;
            }
            return 0.0f;
        }

        bv.chirpPos += invSr;
        if (bv.chirpPos >= bv.chirpDur)
        {
            bv.active = false;
            bv.gapTimer = (bv.chirpsRemaining > 0)
                ? (0.045f + nextUniform01() * 0.085f)
                : (1.1f + nextUniform01() * 2.8f);
            return 0.0f;
        }

        const float u = bv.chirpPos / bv.chirpDur;
        // Curva amp Hanning-like dolce senza click
        const float env = std::sin(u * juce::MathConstants<float>::pi);
        const float envShaped = env * std::sqrt(std::max(0.0f, env));

        // Contorno pitch + leggero trillo della siringe
        bv.modPhase += bv.trillRate * invSr;
        if (bv.modPhase >= 1.0f) bv.modPhase -= 1.0f;
        const float trill = std::sin(bv.modPhase * juce::MathConstants<float>::twoPi) * 0.045f;
        const float instFreq = (bv.baseFreq + (bv.endFreq - bv.baseFreq) * std::pow(u, 0.72f)) * (1.0f + trill);

        bv.phase += instFreq * invSr;
        if (bv.phase >= 1.0f) bv.phase -= 1.0f;
        const float fundamental = std::sin(bv.phase * juce::MathConstants<float>::twoPi);
        const float harmonic2 = std::sin(bv.phase * juce::MathConstants<float>::twoPi * 2.0f) * 0.16f;
        return (fundamental + harmonic2) * envShaped;
    }

    double sr = 48000.0;
    float invSr = 1.0f / 48000.0f;

    // Atomici lock-free di input e parametri
    std::atomic<float> targetX { 0.5f };
    std::atomic<float> targetY { 0.35f };
    std::atomic<float> targetZ { 0.35f };
    std::atomic<bool> handActive { false };
    std::atomic<bool> padInteracting { false };
    std::atomic<bool> midiActive { false };
    std::atomic<float> midiNoteFreqHz { 329.63f };
    std::atomic<float> midiVelocityEnv { 0.0f };
    std::atomic<bool> micBreathEnabled { false };
    std::atomic<float> micTargetEnv { 0.0f };
    std::atomic<float> pendingTriggerImpulse { 0.0f };
    std::atomic<bool> fingerModEnabled { true };
    std::atomic<bool> fingersPresent { false };
    std::array<std::atomic<float>, 5> targetFingers {};
    std::atomic<float> targetFist { 0.0f };
    std::atomic<float> targetTilt { 0.5f };

    std::atomic<float> breezeFloor { 0.35f };
    std::atomic<float> gustSens { 0.68f };
    std::atomic<float> birdsAmount { 0.70f };
    std::atomic<float> spaceAmount { 0.80f };

    // Telemetria 60 FPS
    std::atomic<float> telemetryX { 0.5f };
    std::atomic<float> telemetryY { 0.35f };
    std::atomic<float> telemetryWind { 0.0f };
    std::atomic<float> telemetryGust { 0.0f };
    std::atomic<float> telemetryBirdPresence { 0.0f };
    std::atomic<float> telemetryStartleFlash { 0.0f };
    std::atomic<float> telemetryBirdChirpPulse { 0.0f };
    std::atomic<float> telemetryFingerActivity { 0.0f };
    std::atomic<int>   activeSourceCode { 0 }; // 0=Brezza, 1=Pad XY, 2=Mano 3D, 3=MIDI, 4=Mic

    // Smoothers & Filtri
    OnePoleSmoother posXSmoother, posYSmoother, posZSmoother;
    OnePoleSmoother gustSmoother;
    OnePoleSmoother breezeParamSmoother, gustParamSmoother, birdsParamSmoother, spaceParamSmoother;
    OnePoleSmoother micEnvSmoother, midiEnvSmoother, birdPresenceSmoother;
    std::array<OnePoleSmoother, 5> fingerSmoothers {};
    OnePoleSmoother fistSmoother, tiltSmoother;

    SVF_ZDF breezeLpfL, breezeLpfR;
    SVF_ZDF gustBpfL, gustBpfR;
    SVF_ZDF leafHpf;
    SVF_ZDF howlBpf1, howlBpf2;
    SVF_ZDF rumbleLpf;
    SVF_ZDF flutterBpf;
    SVF_ZDF shadowLpfL, shadowLpfR;

    std::array<float, kItdBufferSize> itdBufL {};
    std::array<float, kItdBufferSize> itdBufR {};
    int itdWriteIdx = 0;

    // Stato rumore & LFO
    uint32_t rngState = 0x5A17E010u;
    float pinkB0 = 0.0f, pinkB1 = 0.0f, pinkB2 = 0.0f, pinkB3 = 0.0f, pinkB4 = 0.0f, pinkB5 = 0.0f, pinkB6 = 0.0f;
    float pinkR0 = 0.0f, pinkR1 = 0.0f, pinkR2 = 0.0f;
    float brownState = 0.0f;
    float lfoPhase1 = 0.0f, lfoPhase2 = 0.27f, lfoPhase3 = 0.61f;
    float howlOscPhase = 0.0f;
    float currentHowlHz = 340.0f;
    float flutterLfoPhase = 0.0f;

    // Cinematica & stato uccelli
    float prevTrackX = 0.5f, prevTrackY = 0.35f, prevTrackZ = 0.35f;
    float gustEnergy = 0.0f;
    float stillnessSec = 0.0f;
    float startleTimer = 0.0f;
    float startlePan = 0.75f;
    int controlSubCounter = 0;
    std::array<float, 5> prevFingerVals {};
    float fingerActivityEnergy = 0.0f;
    float smoothFist = 0.0f;
    float smoothTilt = 0.5f;

    std::array<BirdVoice, 2> birds {};
    bool alarmActive = false;
    float alarmPhase = 0.0f;
    float alarmPos = 0.0f;
    int alarmCount = 0;
};

} // namespace mimo::dsp
