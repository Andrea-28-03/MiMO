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
// AeolianHarpVoice (ins-aeolian-harp) — Categoria "Eolo & Vento"
// Clean-room 6-string physically informed Aeolian Harp:
// - 6 modal waveguide strings tuned to MiMO Chord Sync (Maj/Min/7/Maj7/Min7/Sus4/Dim/Aug)
//   or live MIDI held notes
// - Non-linear wind vortex shedding excitation (Sweeps fundamentals -> 2nd/3rd/4th harmonics)
// - Multi-input: 3D Hand, toggleable Finger pluck/flutter (DITA), XY Pad, Mic Breath, TRIG, MIDI
// - Zero heap allocations in audio thread
// ============================================================================
class AeolianHarpVoice : public mimo::audio::NodeAudioProcessor
{
public:
    static constexpr int kNumStrings = 6;
    static constexpr int kMaxDelaySamples = 4096;

    void reset(double sampleRate) noexcept override
    {
        sr = std::max(8000.0, sampleRate);
        invSr = 1.0f / static_cast<float>(sr);

        posXSmoother.reset(sr, 0.040f);
        posYSmoother.reset(sr, 0.040f);
        posZSmoother.reset(sr, 0.050f);
        breezeParamSmoother.reset(sr, 0.040f);
        harmonicsParamSmoother.reset(sr, 0.040f);
        sustainParamSmoother.reset(sr, 0.045f);
        spaceParamSmoother.reset(sr, 0.045f);
        micEnvSmoother.reset(sr, 0.045f);
        fistSmoother.reset(sr, 0.035f);
        tiltSmoother.reset(sr, 0.035f);

        posXSmoother.setCurrentAndTarget(0.5f);
        posYSmoother.setCurrentAndTarget(0.45f);
        posZSmoother.setCurrentAndTarget(0.35f);
        breezeParamSmoother.setCurrentAndTarget(breezeFloor.load(std::memory_order_acquire));
        harmonicsParamSmoother.setCurrentAndTarget(harmonicsAmount.load(std::memory_order_acquire));
        sustainParamSmoother.setCurrentAndTarget(sustainAmount.load(std::memory_order_acquire));
        spaceParamSmoother.setCurrentAndTarget(spaceAmount.load(std::memory_order_acquire));
        micEnvSmoother.setCurrentAndTarget(0.0f);
        fistSmoother.setCurrentAndTarget(0.0f);
        tiltSmoother.setCurrentAndTarget(0.5f);

        for (size_t f = 0; f < 5; ++f)
        {
            fingerSmoothers[f].reset(sr, 0.022f);
            fingerSmoothers[f].setCurrentAndTarget(0.0f);
            prevFingerVals[f] = 0.0f;
        }

        airBedFilterL.reset(sr);
        airBedFilterR.reset(sr);
        airBedFilterL.setParameters(640.0f, 0.78f, SVF_ZDF::Mode::BandPass);
        airBedFilterR.setParameters(710.0f, 0.78f, SVF_ZDF::Mode::BandPass);

        for (int s = 0; s < kNumStrings; ++s)
        {
            auto& st = strings[static_cast<size_t>(s)];
            st.delayLine.fill(0.0f);
            st.writeIdx = 0;
            st.lpfState = 0.0f;
            st.dcPrevIn = 0.0f;
            st.dcPrevOut = 0.0f;
            st.exciterBpf.reset(sr);
            st.exciterBpf.setParameters(220.0f, 3.2f, SVF_ZDF::Mode::BandPass);
            st.freqSmoother.reset(sr, 0.060f);
            st.freqSmoother.setCurrentAndTarget(computeStringTargetFreq(s));
            st.energy = 0.0f;
            st.bowPhase = static_cast<float>(s) * 0.17f;
            telemetryStringEnergy[static_cast<size_t>(s)].store(0.0f, std::memory_order_relaxed);
        }

        pinkR0 = pinkR1 = pinkR2 = 0.0f;
        pinkL0 = pinkL1 = pinkL2 = 0.0f;
        prevTrackX = 0.5f;
        prevTrackY = 0.45f;
        prevTrackZ = 0.35f;
        gustEnergy = 0.0f;
        fingerActivityEnergy = 0.0f;
        smoothFist = 0.0f;
        smoothTilt = 0.5f;
        controlSubCounter = 0;
    }

    // ------------------------------------------------------------------------
    // Input Handlers (Hand 3D, Fingers, Pad XY, Mic, TRIG, MIDI, Chord Sync)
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
                && heldMidiCount.load(std::memory_order_acquire) == 0)
            {
                activeSourceCode.store(micBreathEnabled.load(std::memory_order_acquire) ? 4 : 0,
                                       std::memory_order_release);
            }
        }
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

    void setPadXY(float x, float y, bool interacting) noexcept
    {
        targetX.store(juce::jlimit(0.0f, 1.0f, x), std::memory_order_release);
        targetY.store(juce::jlimit(0.0f, 1.0f, y), std::memory_order_release);
        padInteracting.store(interacting, std::memory_order_release);

        if (interacting)
        {
            targetZ.store(0.68f, std::memory_order_release);
            activeSourceCode.store(1, std::memory_order_release);
        }
        else if (!handActive.load(std::memory_order_acquire)
                 && heldMidiCount.load(std::memory_order_acquire) == 0)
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
        const float clamped = juce::jlimit(0.0f, 1.0f, std::max(0.0f, rms - 0.015f) * 5.0f);
        micTargetEnv.store(clamped, std::memory_order_release);

        if (clamped > 0.06f && !handActive.load(std::memory_order_acquire)
            && !padInteracting.load(std::memory_order_acquire))
        {
            activeSourceCode.store(4, std::memory_order_release);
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

    void setChord(int rootNote, int chordTypeIndex) noexcept override
    {
        const int r = ((rootNote % 12) + 12) % 12;
        const int t = juce::jlimit(0, 7, chordTypeIndex);
        chordRoot.store(r, std::memory_order_release);
        chordType.store(t, std::memory_order_release);
    }

    void trigger(int voiceIndex, float velocity) noexcept override
    {
        const float vel = juce::jlimit(0.15f, 1.0f, velocity);
        const int idx = ((voiceIndex % kNumStrings) + kNumStrings) % kNumStrings;
        pendingStringPluck[static_cast<size_t>(idx)].store(
            std::max(pendingStringPluck[static_cast<size_t>(idx)].load(std::memory_order_relaxed), vel),
            std::memory_order_release);
        pendingSweepImpulse.store(std::max(pendingSweepImpulse.load(std::memory_order_relaxed), vel * 0.65f),
                                  std::memory_order_release);
    }

    void triggerMidiNote(int midiNote, float velocity) noexcept override
    {
        const int clamped = juce::jlimit(24, 108, midiNote);
        const float vel = juce::jlimit(0.12f, 1.0f, velocity);

        int slot = -1;
        for (int i = 0; i < kNumStrings; ++i)
        {
            const int cur = heldNotes[static_cast<size_t>(i)].load(std::memory_order_acquire);
            if (cur == clamped) { slot = i; break; }
            if (cur < 0 && slot < 0) slot = i;
        }
        if (slot < 0)
            slot = clamped % kNumStrings;

        heldNotes[static_cast<size_t>(slot)].store(clamped, std::memory_order_release);
        recountHeldNotes();
        pendingStringPluck[static_cast<size_t>(slot)].store(
            std::max(pendingStringPluck[static_cast<size_t>(slot)].load(std::memory_order_relaxed), vel),
            std::memory_order_release);
        activeSourceCode.store(3, std::memory_order_release);
    }

    void releaseMidiNote(int midiNote) noexcept override
    {
        const int clamped = juce::jlimit(24, 108, midiNote);
        for (int i = 0; i < kNumStrings; ++i)
        {
            if (heldNotes[static_cast<size_t>(i)].load(std::memory_order_acquire) == clamped)
                heldNotes[static_cast<size_t>(i)].store(-1, std::memory_order_release);
        }
        recountHeldNotes();
        if (heldMidiCount.load(std::memory_order_acquire) == 0
            && !handActive.load(std::memory_order_acquire)
            && !padInteracting.load(std::memory_order_acquire))
        {
            activeSourceCode.store(micBreathEnabled.load(std::memory_order_acquire) ? 4 : 0,
                                   std::memory_order_release);
        }
    }

    void noteOff() noexcept override
    {
        for (int i = 0; i < kNumStrings; ++i)
            heldNotes[static_cast<size_t>(i)].store(-1, std::memory_order_release);
        heldMidiCount.store(0, std::memory_order_release);
    }

    void allNotesOffPanic() noexcept override
    {
        noteOff();
        handActive.store(false, std::memory_order_release);
        fingersPresent.store(false, std::memory_order_release);
        padInteracting.store(false, std::memory_order_release);
        micTargetEnv.store(0.0f, std::memory_order_release);
        gustEnergy = 0.0f;
        fingerActivityEnergy = 0.0f;
        for (int s = 0; s < kNumStrings; ++s)
        {
            pendingStringPluck[static_cast<size_t>(s)].store(0.0f, std::memory_order_release);
            strings[static_cast<size_t>(s)].delayLine.fill(0.0f);
            strings[static_cast<size_t>(s)].energy = 0.0f;
            telemetryStringEnergy[static_cast<size_t>(s)].store(0.0f, std::memory_order_relaxed);
        }
        activeSourceCode.store(0, std::memory_order_release);
    }

    void setParameter(const juce::String& paramKey, float normalizedValue) override
    {
        const float v = juce::jlimit(0.0f, 1.0f, normalizedValue);

        if (paramKey == "vol" || paramKey == "volume")
            setOutputGain(v * 1.5f);
        else if (paramKey == "breeze")
            breezeFloor.store(v, std::memory_order_release);
        else if (paramKey == "harmonics" || paramKey == "gust")
            harmonicsAmount.store(v, std::memory_order_release);
        else if (paramKey == "sustain" || paramKey == "resonance")
            sustainAmount.store(v, std::memory_order_release);
        else if (paramKey == "space")
            spaceAmount.store(v, std::memory_order_release);
        else if (paramKey == "pad_x" || paramKey == "mod:x" || paramKey == "x")
            targetX.store(v, std::memory_order_release);
        else if (paramKey == "pad_y" || paramKey == "mod:y" || paramKey == "y")
            targetY.store(v, std::memory_order_release);
        else if (paramKey == "mod:z" || paramKey == "z")
            targetZ.store(v, std::memory_order_release);
        else if (paramKey == "mic_breath")
            setMicBreathEnabled(v >= 0.5f);
        else if (paramKey == "finger_mod")
            setFingerModEnabled(v >= 0.5f);
        else if (paramKey == "calm_reset" && v >= 0.5f)
        {
            targetX.store(0.5f, std::memory_order_release);
            targetY.store(0.45f, std::memory_order_release);
            targetZ.store(0.30f, std::memory_order_release);
            gustEnergy = 0.0f;
        }
    }

    // ------------------------------------------------------------------------
    // Audio Block Processing (Real-time Safe, Zero Heap Allocations)
    // ------------------------------------------------------------------------
    void processBlock(float* left, float* right, int numSamples) noexcept override
    {
        if (numSamples <= 0)
            return;

        breezeParamSmoother.setTarget(breezeFloor.load(std::memory_order_acquire));
        harmonicsParamSmoother.setTarget(harmonicsAmount.load(std::memory_order_acquire));
        sustainParamSmoother.setTarget(sustainAmount.load(std::memory_order_acquire));
        spaceParamSmoother.setTarget(spaceAmount.load(std::memory_order_acquire));

        posXSmoother.setTarget(targetX.load(std::memory_order_acquire));
        posYSmoother.setTarget(targetY.load(std::memory_order_acquire));
        posZSmoother.setTarget(targetZ.load(std::memory_order_acquire));

        micEnvSmoother.setTarget(micBreathEnabled.load(std::memory_order_acquire)
                                     ? micTargetEnv.load(std::memory_order_acquire)
                                     : 0.0f);

        const bool useFingers = fingerModEnabled.load(std::memory_order_acquire)
                             && fingersPresent.load(std::memory_order_acquire);
        for (size_t f = 0; f < 5; ++f)
            fingerSmoothers[f].setTarget(useFingers ? targetFingers[f].load(std::memory_order_acquire) : 0.0f);
        fistSmoother.setTarget(useFingers ? targetFist.load(std::memory_order_acquire) : 0.0f);
        tiltSmoother.setTarget(useFingers ? targetTilt.load(std::memory_order_acquire) : 0.5f);

        const float sweepImpulse = pendingSweepImpulse.exchange(0.0f, std::memory_order_acq_rel);
        if (sweepImpulse > 0.01f)
            gustEnergy = std::max(gustEnergy, sweepImpulse);

        std::array<float, kNumStrings> pluckAdd {};
        for (int s = 0; s < kNumStrings; ++s)
            pluckAdd[static_cast<size_t>(s)] = pendingStringPluck[static_cast<size_t>(s)].exchange(0.0f, std::memory_order_acq_rel);

        for (int i = 0; i < numSamples; ++i)
        {
            const float px = posXSmoother.getNextValue();
            const float py = posYSmoother.getNextValue();
            const float pz = posZSmoother.getNextValue();
            const float breezeLvl = breezeParamSmoother.getNextValue();
            const float harmLvl = harmonicsParamSmoother.getNextValue();
            const float sustainLvl = sustainParamSmoother.getNextValue();
            const float spaceLvl = spaceParamSmoother.getNextValue();
            const float micEnv = micEnvSmoother.getNextValue();

            std::array<float, 5> curFingers {};
            for (size_t f = 0; f < 5; ++f)
                curFingers[f] = fingerSmoothers[f].getNextValue();
            smoothFist = fistSmoother.getNextValue();
            smoothTilt = tiltSmoother.getNextValue();

            if ((controlSubCounter++ & 31) == 0)
            {
                const float dt = 32.0f * invSr;
                const float dx = px - prevTrackX;
                const float dy = py - prevTrackY;
                const float dz = pz - prevTrackZ;
                const float speed = std::sqrt(dx * dx + dy * dy + 0.4f * dz * dz) / std::max(1.0e-4f, dt);

                prevTrackX = px;
                prevTrackY = py;
                prevTrackZ = pz;

                float fingerVelSum = 0.0f;
                for (size_t f = 0; f < 5; ++f)
                {
                    const float df = std::abs(curFingers[f] - prevFingerVals[f]);
                    fingerVelSum += df;
                    if (useFingers && df > 0.045f)
                        strings[f].fingerExcite = std::max(strings[f].fingerExcite, juce::jlimit(0.0f, 1.0f, df * 9.5f));
                    prevFingerVals[f] = curFingers[f];
                }
                if (useFingers && fingerVelSum > 0.08f)
                    strings[5].fingerExcite = std::max(strings[5].fingerExcite, juce::jlimit(0.0f, 1.0f, fingerVelSum * 3.5f));

                const float rawFingerAct = useFingers
                    ? juce::jlimit(0.0f, 1.0f, (fingerVelSum / (std::max(1.0e-4f, dt) * 6.0f)) + smoothFist * 0.2f)
                    : 0.0f;
                const float fAtk = 1.0f - std::exp(-dt / 0.018f);
                const float fRel = 1.0f - std::exp(-dt / 0.250f);
                fingerActivityEnergy += (rawFingerAct - fingerActivityEnergy)
                                        * ((rawFingerAct > fingerActivityEnergy) ? fAtk : fRel);

                const float motionGust = juce::jlimit(0.0f, 1.0f, (speed - 0.05f) / 1.75f);
                const float inputGust = std::max({ motionGust, micEnv, useFingers ? (fingerActivityEnergy * 0.55f) : 0.0f });
                const float gAtk = 1.0f - std::exp(-dt / 0.025f);
                const float gRel = 1.0f - std::exp(-dt / 0.450f);
                gustEnergy += (inputGust - gustEnergy) * ((inputGust > gustEnergy) ? gAtk : gRel);

                const float windTotal = juce::jlimit(0.0f, 1.0f, breezeLvl * 0.55f + gustEnergy * 0.85f);
                const float tiltShift = useFingers ? ((smoothTilt - 0.5f) * 0.9f) : 0.0f;

                // Aggiorna tuning corde (Accordo o MIDI) + frequenza di eccitazione armonica eolica
                for (int s = 0; s < kNumStrings; ++s)
                {
                    auto& st = strings[static_cast<size_t>(s)];
                    st.freqSmoother.setTarget(computeStringTargetFreq(s));

                    // Posizione X focalizza un'area delle corde; Y + Armonici + Vento spingono i nodi armonici (1..4)
                    const float stringPos = static_cast<float>(s) / static_cast<float>(kNumStrings - 1);
                    const float distFromX = std::abs(px - stringPos);
                    st.spatialWeight = std::exp(-distFromX * distFromX * (4.5f + smoothFist * 5.0f)) * 0.72f + 0.28f;

                    const float overtoneScore = juce::jlimit(
                        0.0f, 3.0f,
                        harmLvl * 1.9f + py * 1.35f + windTotal * 1.15f + tiltShift - static_cast<float>(s) * 0.08f);
                    const int overtoneOrder = 1 + static_cast<int>(std::round(overtoneScore));
                    const float f0 = st.freqSmoother.getCurrentValue();
                    const float excFreq = juce::jlimit(80.0f, static_cast<float>(sr * 0.40), f0 * static_cast<float>(overtoneOrder));
                    st.exciterBpf.setParameters(excFreq, 5.5f + harmLvl * 6.5f, SVF_ZDF::Mode::BandPass);

                    st.fingerExcite *= std::exp(-dt / 0.14f);
                }

                airBedFilterL.setParameters(juce::jlimit(180.0f, 2400.0f, 280.0f + py * 750.0f + windTotal * 620.0f), 0.75f, SVF_ZDF::Mode::BandPass);
                airBedFilterR.setParameters(juce::jlimit(180.0f, 2400.0f, 330.0f + py * 780.0f + windTotal * 650.0f), 0.75f, SVF_ZDF::Mode::BandPass);

                telemetryX.store(px, std::memory_order_relaxed);
                telemetryY.store(py, std::memory_order_relaxed);
                telemetryWind.store(windTotal, std::memory_order_relaxed);
                telemetryFingerActivity.store(useFingers ? fingerActivityEnergy : 0.0f, std::memory_order_relaxed);
                for (int s = 0; s < kNumStrings; ++s)
                    telemetryStringEnergy[static_cast<size_t>(s)].store(
                        juce::jlimit(0.0f, 1.0f, strings[static_cast<size_t>(s)].energy),
                        std::memory_order_relaxed);
            }

            const float wL = nextWhite();
            const float wR = nextWhite();
            const float pinkL = nextPinkL(wL);
            const float pinkR = nextPinkR(wR);

            const float windTotal = juce::jlimit(0.0f, 1.0f, breezeLvl * 0.55f + gustEnergy * 0.85f);
            const float loopGain = 0.935f + sustainLvl * 0.056f; // <= 0.991: sempre stabile
            const float loopDamp = 0.22f + (1.0f - harmLvl) * 0.48f; // low-pass damping nell'anello

            float sumL = airBedFilterL.process(pinkL) * (0.04f + windTotal * 0.08f);
            float sumR = airBedFilterR.process(pinkR) * (0.04f + windTotal * 0.08f);

            for (int s = 0; s < kNumStrings; ++s)
            {
                auto& st = strings[static_cast<size_t>(s)];
                const float f0 = std::max(30.0f, st.freqSmoother.getNextValue());
                const float delaySamples = juce::jlimit(2.0f, static_cast<float>(kMaxDelaySamples - 4),
                                                        static_cast<float>(sr) / f0 - 0.5f);

                // Lettura frazionaria lineare dal waveguide circolare
                float readPos = static_cast<float>(st.writeIdx) - delaySamples;
                while (readPos < 0.0f) readPos += static_cast<float>(kMaxDelaySamples);
                const int idx0 = static_cast<int>(readPos) % kMaxDelaySamples;
                const int idx1 = (idx0 + 1) % kMaxDelaySamples;
                const float frac = readPos - std::floor(readPos);
                const float delayed = st.delayLine[static_cast<size_t>(idx0)] * (1.0f - frac)
                                    + st.delayLine[static_cast<size_t>(idx1)] * frac;

                // Filtro damping 1-pole nel loop + DC blocker per prevenire drift
                st.lpfState = sanitizeSample(st.lpfState * loopDamp + delayed * (1.0f - loopDamp));
                const float dcOut = sanitizeSample(st.lpfState - st.dcPrevIn + 0.995f * st.dcPrevOut);
                st.dcPrevIn = st.lpfState;
                st.dcPrevOut = dcOut;

                // Eccitazione: vortice d'aria filtrato sulla corda + modulazione slow bow + impulse pluck
                st.bowPhase += (0.28f + static_cast<float>(s) * 0.07f + windTotal * 0.65f) * invSr;
                if (st.bowPhase >= 1.0f) st.bowPhase -= 1.0f;
                const float bowWave = 0.45f + 0.55f * std::max(0.0f, std::sin(st.bowPhase * juce::MathConstants<float>::twoPi));

                const float noiseSrc = (s % 2 == 0) ? pinkL : pinkR;
                const float fingerBoost = useFingers ? (st.fingerExcite * 0.36f) : 0.0f;
                const float driveAmp = (windTotal * 0.11f * bowWave * st.spatialWeight) + fingerBoost;
                float excitation = st.exciterBpf.process(noiseSrc) * driveAmp;

                if (i == 0 && pluckAdd[static_cast<size_t>(s)] > 0.01f)
                    excitation += ((s % 2 == 0) ? wL : wR) * pluckAdd[static_cast<size_t>(s)] * 0.85f;

                const float nextIn = sanitizeSample(softClipTanh(dcOut * loopGain + excitation));
                st.delayLine[static_cast<size_t>(st.writeIdx)] = nextIn;
                st.writeIdx = (st.writeIdx + 1) % kMaxDelaySamples;

                // Tracker inviluppo per la GUI (vibrazione corde)
                const float absSig = std::abs(dcOut);
                st.energy += (std::min(1.0f, absSig * 3.8f) - st.energy) * (absSig > st.energy ? 0.02f : 0.0005f);

                const float basePan = static_cast<float>(s) / static_cast<float>(kNumStrings - 1); // 0..1
                const float sPan = juce::jlimit(0.08f, 0.92f, 0.5f + (basePan - 0.5f) * (0.25f + spaceLvl * 0.75f));
                const float gainS = 0.24f;
                sumL += dcOut * gainS * std::cos(sPan * juce::MathConstants<float>::halfPi);
                sumR += dcOut * gainS * std::sin(sPan * juce::MathConstants<float>::halfPi);
            }

            const float outL = sanitizeSample(softClipTanh(sumL * 0.95f));
            const float outR = sanitizeSample(softClipTanh(sumR * 0.95f));
            if (left != nullptr)  left[i] = outL;
            if (right != nullptr) right[i] = outR;
        }
    }

    // ------------------------------------------------------------------------
    // Telemetria 60 FPS per WindModuleUi
    // ------------------------------------------------------------------------
    float getTelemetryX() const noexcept            { return telemetryX.load(std::memory_order_relaxed); }
    float getTelemetryY() const noexcept            { return telemetryY.load(std::memory_order_relaxed); }
    float getTelemetryWind() const noexcept         { return telemetryWind.load(std::memory_order_relaxed); }
    int   getTelemetrySourceCode() const noexcept   { return activeSourceCode.load(std::memory_order_relaxed); }
    int   getTelemetryChordRoot() const noexcept    { return chordRoot.load(std::memory_order_relaxed); }
    int   getTelemetryChordType() const noexcept    { return chordType.load(std::memory_order_relaxed); }
    float getTelemetryFingerActivity() const noexcept { return telemetryFingerActivity.load(std::memory_order_relaxed); }

    float getStringEnergy(int s) const noexcept
    {
        if (s < 0 || s >= kNumStrings) return 0.0f;
        return telemetryStringEnergy[static_cast<size_t>(s)].load(std::memory_order_relaxed);
    }

    float getTelemetryFinger(int idx) const noexcept
    {
        if (idx < 0 || idx >= 5) return 0.0f;
        return fingerModEnabled.load(std::memory_order_acquire)
            ? targetFingers[static_cast<size_t>(idx)].load(std::memory_order_relaxed)
            : 0.0f;
    }

private:
    struct HarpString
    {
        std::array<float, kMaxDelaySamples> delayLine {};
        int writeIdx = 0;
        float lpfState = 0.0f;
        float dcPrevIn = 0.0f;
        float dcPrevOut = 0.0f;
        SVF_ZDF exciterBpf;
        OnePoleSmoother freqSmoother;
        float spatialWeight = 1.0f;
        float energy = 0.0f;
        float bowPhase = 0.0f;
        float fingerExcite = 0.0f;
    };

    void recountHeldNotes() noexcept
    {
        int cnt = 0;
        for (int i = 0; i < kNumStrings; ++i)
            if (heldNotes[static_cast<size_t>(i)].load(std::memory_order_acquire) >= 0)
                ++cnt;
        heldMidiCount.store(cnt, std::memory_order_release);
    }

    float computeStringTargetFreq(int stringIdx) const noexcept
    {
        // Se ci sono note MIDI tenute, accorda le 6 corde sulle note MIDI attive (ciclando le ottave)
        std::array<int, kNumStrings> activeMidi {};
        int count = 0;
        for (int i = 0; i < kNumStrings; ++i)
        {
            const int n = heldNotes[static_cast<size_t>(i)].load(std::memory_order_acquire);
            if (n >= 0)
                activeMidi[static_cast<size_t>(count++)] = n;
        }
        if (count > 0)
        {
            const int chosen = activeMidi[static_cast<size_t>(stringIdx % count)];
            return 440.0f * std::pow(2.0f, (static_cast<float>(chosen) - 69.0f) / 12.0f);
        }

        // Altrimenti usa l'accordo armonico di Sync (8 tipi MiMO)
        static constexpr std::array<std::array<int, kNumStrings>, 8> kChordVoicings {{
            { 0, 4, 7, 12, 16, 19 }, // 0: Maj
            { 0, 3, 7, 12, 15, 19 }, // 1: Min
            { 0, 4, 7, 10, 14, 19 }, // 2: 7
            { 0, 4, 7, 11, 14, 19 }, // 3: Maj7
            { 0, 3, 7, 10, 14, 19 }, // 4: Min7
            { 0, 5, 7, 12, 17, 19 }, // 5: Sus4
            { 0, 3, 6, 12, 15, 18 }, // 6: Dim
            { 0, 4, 8, 12, 16, 20 }  // 7: Aug
        }};
        const int r = juce::jlimit(0, 11, chordRoot.load(std::memory_order_acquire));
        const int t = juce::jlimit(0, 7, chordType.load(std::memory_order_acquire));
        const int midi = 48 + r + kChordVoicings[static_cast<size_t>(t)][static_cast<size_t>(stringIdx)];
        return 440.0f * std::pow(2.0f, (static_cast<float>(midi) - 69.0f) / 12.0f);
    }

    float nextWhite() noexcept
    {
        rngState ^= rngState << 13;
        rngState ^= rngState >> 17;
        rngState ^= rngState << 5;
        return static_cast<float>(static_cast<int32_t>(rngState)) * 4.65661287e-10f;
    }

    float nextPinkL(float w) noexcept
    {
        pinkL0 = 0.99765f * pinkL0 + w * 0.0990460f;
        pinkL1 = 0.96300f * pinkL1 + w * 0.2965164f;
        pinkL2 = 0.57000f * pinkL2 + w * 1.0526913f;
        return (pinkL0 + pinkL1 + pinkL2 + w * 0.1848f) * 0.22f;
    }

    float nextPinkR(float w) noexcept
    {
        pinkR0 = 0.99765f * pinkR0 + w * 0.0990460f;
        pinkR1 = 0.96300f * pinkR1 + w * 0.2965164f;
        pinkR2 = 0.57000f * pinkR2 + w * 1.0526913f;
        return (pinkR0 + pinkR1 + pinkR2 + w * 0.1848f) * 0.22f;
    }

    double sr = 48000.0;
    float invSr = 1.0f / 48000.0f;

    std::atomic<float> targetX { 0.5f };
    std::atomic<float> targetY { 0.45f };
    std::atomic<float> targetZ { 0.35f };
    std::atomic<bool> handActive { false };
    std::atomic<bool> padInteracting { false };
    std::atomic<bool> micBreathEnabled { false };
    std::atomic<float> micTargetEnv { 0.0f };
    std::atomic<bool> fingerModEnabled { true };
    std::atomic<bool> fingersPresent { false };
    std::array<std::atomic<float>, 5> targetFingers {};
    std::atomic<float> targetFist { 0.0f };
    std::atomic<float> targetTilt { 0.5f };

    std::atomic<int> chordRoot { 0 }; // C
    std::atomic<int> chordType { 0 }; // Maj
    std::array<std::atomic<int>, kNumStrings> heldNotes {{ -1, -1, -1, -1, -1, -1 }};
    std::atomic<int> heldMidiCount { 0 };
    std::array<std::atomic<float>, kNumStrings> pendingStringPluck {};
    std::atomic<float> pendingSweepImpulse { 0.0f };

    std::atomic<float> breezeFloor { 0.42f };
    std::atomic<float> harmonicsAmount { 0.58f };
    std::atomic<float> sustainAmount { 0.72f };
    std::atomic<float> spaceAmount { 0.78f };

    std::atomic<float> telemetryX { 0.5f };
    std::atomic<float> telemetryY { 0.45f };
    std::atomic<float> telemetryWind { 0.0f };
    std::atomic<float> telemetryFingerActivity { 0.0f };
    std::array<std::atomic<float>, kNumStrings> telemetryStringEnergy {};
    std::atomic<int> activeSourceCode { 0 };

    OnePoleSmoother posXSmoother, posYSmoother, posZSmoother;
    OnePoleSmoother breezeParamSmoother, harmonicsParamSmoother, sustainParamSmoother, spaceParamSmoother;
    OnePoleSmoother micEnvSmoother, fistSmoother, tiltSmoother;
    std::array<OnePoleSmoother, 5> fingerSmoothers {};

    SVF_ZDF airBedFilterL, airBedFilterR;
    std::array<HarpString, kNumStrings> strings {};

    uint32_t rngState = 0x7A4B91C3u;
    float pinkL0 = 0.0f, pinkL1 = 0.0f, pinkL2 = 0.0f;
    float pinkR0 = 0.0f, pinkR1 = 0.0f, pinkR2 = 0.0f;
    float prevTrackX = 0.5f, prevTrackY = 0.45f, prevTrackZ = 0.35f;
    float gustEnergy = 0.0f;
    std::array<float, 5> prevFingerVals {};
    float fingerActivityEnergy = 0.0f;
    float smoothFist = 0.0f;
    float smoothTilt = 0.5f;
    int controlSubCounter = 0;
};

} // namespace mimo::dsp
