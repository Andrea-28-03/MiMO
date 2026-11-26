#pragma once

#include "../../DSPUtils.h"
#include "../Effects/SVFFilter.h"
#include <array>
#include <cmath>
#include <cstdint>

namespace mimo::dsp::ct200
{

// ============================================================================
// Batteria Multi-Kit dedicata CT-S200 (Toni 395..400):
//   0: Standard Set 1  (Studio acustico bilanciato)
//   1: Standard Set 2  (Live pop brillante e reattivo)
//   2: Room Set        (Stanza acustica ampia, risonanza calda)
//   3: Power Set       (Rock potente, kick/snare saturi e compressi)
//   4: Electronic Set  (808/909 analogica classica)
//   5: Dance/SFX Set   (EDM/Trap sub kick, clap larghi, riser/zap SFX)
// Zero allocazioni heap sul thread audio.
// ============================================================================
class CT200DrumKit
{
public:
    void reset(double sampleRate) noexcept
    {
        sr = std::max(8000.0, sampleRate);
        invSr = 1.0f / static_cast<float>(sr);
        rng = 0x517cc1b7u;

        kickEnv = 0.0f; kickPitch = 0.0f; kickPhase = 0.0f;
        snareEnv = 0.0f; snareNoiseEnv = 0.0f; snarePhase = 0.0f;
        clapEnv = 0.0f; clapTimeSec = 10.0f;
        hatEnv = 0.0f; hatPhase = 0.0f;
        tomEnv = 0.0f; tomPhase = 0.0f; tomBaseHz = 110.0f;
        cymEnv = 0.0f; cymPhase = 0.0f;
        percEnv = 0.0f; percPhase = 0.0f; percPhase2 = 0.0f;
        sfxEnv = 0.0f; sfxPhase = 0.0f; sfxTimeSec = 0.0f;

        snareFilter.reset(sr);
        hatFilter.reset(sr);
        cymFilter.reset(sr);
        percFilter.reset(sr);
        masterFilterL.reset(sr);
        masterFilterR.reset(sr);
        applyKitProfile();
    }

    void setKitIndex(int idx) noexcept
    {
        kitIndex = std::clamp(idx, 0, 5);
        applyKitProfile();
    }

    void setControls(float cutoffHz, float decayScale) noexcept
    {
        macroCutoffHz = std::clamp(cutoffHz, 80.0f, 16000.0f);
        macroDecayScale = std::clamp(decayScale, 0.25f, 3.0f);
    }

    bool isAnyActive() const noexcept
    {
        return kickEnv > 0.0005f || snareEnv > 0.0005f || snareNoiseEnv > 0.0005f
            || clapEnv > 0.0005f || hatEnv > 0.0005f || tomEnv > 0.0005f
            || cymEnv > 0.0005f || percEnv > 0.0005f || sfxEnv > 0.0005f;
    }

    void triggerVoice(int subVoice, float velocity) noexcept
    {
        const float v = std::clamp(velocity, 0.05f, 1.0f);
        switch (std::clamp(subVoice, 0, 5))
        {
            case 0: triggerKick(v); break;
            case 1: triggerSnare(v); break;
            case 2: triggerHat(v, false); break;
            case 3: triggerClap(v); break;
            case 4: triggerTom(v, 115.0f); break;
            case 5: default: triggerCymbal(v, false); break;
        }
    }

    void triggerMidiNote(int midiNote, float velocity) noexcept
    {
        const float v = std::clamp(velocity, 0.05f, 1.0f);
        switch (midiNote)
        {
            case 35: case 36: triggerKick(v * (midiNote == 35 ? 0.92f : 1.0f)); break;
            case 37: triggerPerc(v, 440.0f, true); break; // Rimshot
            case 38: case 40: triggerSnare(v); break;
            case 39: triggerClap(v); break;
            case 41: triggerTom(v, 76.0f); break;
            case 43: triggerTom(v, 94.0f); break;
            case 45: triggerTom(v, 114.0f); break;
            case 47: triggerTom(v, 138.0f); break;
            case 48: triggerTom(v, 168.0f); break;
            case 50: triggerTom(v, 205.0f); break;
            case 42: case 44: triggerHat(v, false); break;
            case 46: triggerHat(v, true); break;
            case 49: case 52: case 55: case 57: triggerCymbal(v, false); break;
            case 51: case 53: case 59: triggerCymbal(v, true); break;
            case 54: triggerHat(v * 0.78f, true); break; // Tambourine
            case 56: triggerPerc(v, 540.0f, false); break; // Cowbell
            case 60: case 62: triggerPerc(v, 360.0f, false); break;
            case 61: case 63: case 64: triggerPerc(v, 240.0f, false); break;
            case 75: triggerPerc(v, 1850.0f, true); break; // Claves
            default:
                if (kitIndex == 5 && midiNote >= 72)
                    triggerSfx(v, midiNote);
                else
                {
                    const int slot = ((midiNote % 6) + 6) % 6;
                    triggerVoice(slot, v);
                }
                break;
        }
    }

    void renderSample(float& outL, float& outR) noexcept
    {
        float mixL = 0.0f;
        float mixR = 0.0f;

        // 1. Kick
        if (kickEnv > 0.0005f)
        {
            const float f = kickBaseHz + kickPitch * kickSweepHz;
            kickPhase += f * invSr;
            if (kickPhase >= 1.0f) kickPhase -= 1.0f;

            float k = std::sin(kickPhase * juce::MathConstants<float>::twoPi);
            if (kickDrive > 0.01f)
                k = mimo::dsp::softClipTanh(k * (1.0f + kickDrive * 2.2f));
            k += (nextNoise() * 0.14f) * kickPitch * kickPitch; // click pelle
            k *= kickEnv * 0.92f;
            mixL += k;
            mixR += k;
            kickEnv *= kickDecayCoeff;
            kickPitch *= kickPitchCoeff;
        }

        // 2. Snare
        if (snareEnv > 0.0005f || snareNoiseEnv > 0.0005f)
        {
            snarePhase += snareBodyHz * invSr;
            if (snarePhase >= 1.0f) snarePhase -= 1.0f;
            const float tone = std::sin(snarePhase * juce::MathConstants<float>::twoPi) * 0.65f
                             + std::sin(snarePhase * juce::MathConstants<float>::twoPi * 1.62f) * 0.25f;
            const float wires = snareFilter.process(nextNoise()) * snareSnapGain;
            float s = tone * snareEnv + wires * snareNoiseEnv;
            if (snareDrive > 0.01f)
                s = mimo::dsp::softClipTanh(s * (1.0f + snareDrive));
            mixL += s * 0.72f;
            mixR += s * 0.72f;
            snareEnv *= snareBodyDecayCoeff;
            snareNoiseEnv *= snareWireDecayCoeff;
        }

        // 3. Clap
        if (clapEnv > 0.0005f)
        {
            clapTimeSec += invSr;
            const float burstMs = clapTimeSec * 1000.0f;
            const float burst = (burstMs < 36.0f) ? (std::fmod(burstMs, clapSpreadMs) < 3.6f ? 1.0f : 0.15f) : 1.0f;
            const float c = snareFilter.process(nextNoise()) * clapEnv * burst * 0.78f;
            mixL += c * 1.04f;
            mixR += c * 0.96f;
            clapEnv *= clapDecayCoeff;
        }

        // 4. Hi-Hat
        if (hatEnv > 0.0005f)
        {
            hatPhase += 412.0f * invSr;
            if (hatPhase >= 1.0f) hatPhase -= 1.0f;
            const float metal = ((hatPhase < 0.5f) ? 0.5f : -0.5f)
                              + ((std::fmod(hatPhase * 1.48f, 1.0f) < 0.5f) ? 0.45f : -0.45f)
                              + nextNoise() * 0.85f;
            const float h = hatFilter.process(metal) * hatEnv * 0.44f;
            mixL += h * 1.12f;
            mixR += h * 0.88f;
            hatEnv *= hatCurDecayCoeff;
        }

        // 5. Tom
        if (tomEnv > 0.0005f)
        {
            const float tf = tomBaseHz * (1.0f + 0.42f * tomEnv * tomEnv);
            tomPhase += tf * invSr;
            if (tomPhase >= 1.0f) tomPhase -= 1.0f;
            const float t = std::sin(tomPhase * juce::MathConstants<float>::twoPi) * tomEnv * 0.72f;
            mixL += t * 0.85f;
            mixR += t * 1.15f;
            tomEnv *= tomDecayCoeff;
        }

        // 6. Cymbal
        if (cymEnv > 0.0005f)
        {
            cymPhase += 530.0f * invSr;
            if (cymPhase >= 1.0f) cymPhase -= 1.0f;
            const float metal = ((cymPhase < 0.5f) ? 0.5f : -0.5f)
                              + ((std::fmod(cymPhase * 1.71f, 1.0f) < 0.5f) ? 0.45f : -0.45f)
                              + nextNoise() * 0.90f;
            const float cy = cymFilter.process(metal) * cymEnv * 0.36f;
            mixL += cy * 0.82f;
            mixR += cy * 1.18f;
            cymEnv *= cymCurDecayCoeff;
        }

        // 7. Perc / Cowbell / Rim / Conga
        if (percEnv > 0.0005f)
        {
            percPhase += percFreq * invSr;
            if (percPhase >= 1.0f) percPhase -= 1.0f;
            percPhase2 += percFreq * 1.483f * invSr;
            if (percPhase2 >= 1.0f) percPhase2 -= 1.0f;
            const float rawP = percMetallic
                ? ((percPhase < 0.5f ? 0.55f : -0.55f) + (percPhase2 < 0.5f ? 0.45f : -0.45f) + nextNoise() * 0.2f)
                : (std::sin(percPhase * juce::MathConstants<float>::twoPi) + nextNoise() * 0.25f * percEnv);
            const float p = percFilter.process(rawP) * percEnv * 0.52f;
            mixL += p * 1.08f;
            mixR += p * 0.92f;
            percEnv *= percDecayCoeff;
        }

        // 8. Dance/SFX kit zap/riser hit
        if (sfxEnv > 0.0005f)
        {
            sfxTimeSec += invSr;
            const float sf = sfxStartHz * std::exp(-sfxTimeSec * 12.0f) + 60.0f;
            sfxPhase += sf * invSr;
            if (sfxPhase >= 1.0f) sfxPhase -= 1.0f;
            const float z = (2.0f * sfxPhase - 1.0f) * 0.55f + nextNoise() * 0.25f;
            mixL += z * sfxEnv * 0.50f;
            mixR += z * sfxEnv * 0.50f;
            sfxEnv *= 0.9988f;
        }

        if (macroCutoffHz < 13500.0f)
        {
            masterFilterL.setParameters(macroCutoffHz, 0.85f, SVF_ZDF::Mode::LowPass);
            masterFilterR.setParameters(macroCutoffHz, 0.85f, SVF_ZDF::Mode::LowPass);
            outL = masterFilterL.process(mixL);
            outR = masterFilterR.process(mixR);
        }
        else
        {
            outL = mixL;
            outR = mixR;
        }
    }

private:
    float nextNoise() noexcept
    {
        rng = rng * 1664525u + 1013904223u;
        return static_cast<float>(static_cast<int32_t>(rng)) * (1.0f / 2147483648.0f);
    }

    void applyKitProfile() noexcept
    {
        // Parametri caratteristici di ciascuno dei 6 Drum Set CT-S200
        switch (kitIndex)
        {
            case 1: // Standard Set 2 (pop vivo brillante)
                kickBaseHz = 56.0f; kickSweepHz = 175.0f; kickDecaySec = 0.26f; kickDrive = 0.25f;
                snareBodyHz = 212.0f; snareWireCutoff = 2600.0f; snareSnapGain = 1.25f; snareDrive = 0.20f;
                hatCutoff = 9200.0f; clapSpreadMs = 9.0f;
                break;
            case 2: // Room Set (ambiente caldo e coda lunga)
                kickBaseHz = 52.0f; kickSweepHz = 135.0f; kickDecaySec = 0.42f; kickDrive = 0.14f;
                snareBodyHz = 175.0f; snareWireCutoff = 1750.0f; snareSnapGain = 0.95f; snareDrive = 0.12f;
                hatCutoff = 6400.0f; clapSpreadMs = 15.0f;
                break;
            case 3: // Power Set (rock potente e saturo)
                kickBaseHz = 60.0f; kickSweepHz = 210.0f; kickDecaySec = 0.34f; kickDrive = 0.72f;
                snareBodyHz = 198.0f; snareWireCutoff = 2250.0f; snareSnapGain = 1.45f; snareDrive = 0.65f;
                hatCutoff = 8400.0f; clapSpreadMs = 11.0f;
                break;
            case 4: // Electronic Set (TR-808/909)
                kickBaseHz = 43.0f; kickSweepHz = 140.0f; kickDecaySec = 0.76f; kickDrive = 0.32f;
                snareBodyHz = 182.0f; snareWireCutoff = 2900.0f; snareSnapGain = 1.35f; snareDrive = 0.28f;
                hatCutoff = 9600.0f; clapSpreadMs = 10.5f;
                break;
            case 5: // Dance / SFX Set (club sub + crisp EDM)
                kickBaseHz = 46.0f; kickSweepHz = 225.0f; kickDecaySec = 0.58f; kickDrive = 0.85f;
                snareBodyHz = 225.0f; snareWireCutoff = 3200.0f; snareSnapGain = 1.50f; snareDrive = 0.48f;
                hatCutoff = 10800.0f; clapSpreadMs = 12.0f;
                break;
            case 0: // Standard Set 1 (bilanciato studio)
            default:
                kickBaseHz = 53.0f; kickSweepHz = 155.0f; kickDecaySec = 0.29f; kickDrive = 0.18f;
                snareBodyHz = 192.0f; snareWireCutoff = 2150.0f; snareSnapGain = 1.05f; snareDrive = 0.14f;
                hatCutoff = 7800.0f; clapSpreadMs = 10.0f;
                break;
        }
        snareFilter.setParameters(snareWireCutoff, 1.05f, SVF_ZDF::Mode::BandPass);
        hatFilter.setParameters(hatCutoff, 1.35f, SVF_ZDF::Mode::HighPass);
        cymFilter.setParameters(hatCutoff * 0.75f, 1.10f, SVF_ZDF::Mode::HighPass);
        percFilter.setParameters(1400.0f, 1.25f, SVF_ZDF::Mode::BandPass);
    }

    void triggerKick(float vel) noexcept
    {
        kickEnv = vel;
        kickPitch = 1.0f;
        kickPhase = 0.0f;
        const float dSec = std::max(0.08f, kickDecaySec * macroDecayScale);
        kickDecayCoeff = std::exp(-invSr / (dSec * 0.35f));
        kickPitchCoeff = std::exp(-invSr / 0.022f);
    }

    void triggerSnare(float vel) noexcept
    {
        snareEnv = vel;
        snareNoiseEnv = vel;
        snarePhase = 0.0f;
        const float bSec = (kitIndex == 2 ? 0.14f : 0.085f) * macroDecayScale;
        const float wSec = (kitIndex == 2 ? 0.30f : (kitIndex == 3 ? 0.24f : 0.17f)) * macroDecayScale;
        snareBodyDecayCoeff = std::exp(-invSr / bSec);
        snareWireDecayCoeff = std::exp(-invSr / wSec);
    }

    void triggerClap(float vel) noexcept
    {
        clapEnv = vel;
        clapTimeSec = 0.0f;
        const float cSec = (kitIndex == 2 ? 0.38f : 0.25f) * macroDecayScale;
        clapDecayCoeff = std::exp(-invSr / cSec);
    }

    void triggerHat(float vel, bool open) noexcept
    {
        hatEnv = vel;
        const float hSec = (open ? 0.26f : (kitIndex >= 4 ? 0.042f : 0.058f)) * macroDecayScale;
        hatCurDecayCoeff = std::exp(-invSr / hSec);
    }

    void triggerTom(float vel, float hz) noexcept
    {
        tomEnv = vel;
        tomBaseHz = hz * (kitIndex >= 4 ? 1.10f : 1.0f);
        tomPhase = 0.0f;
        const float tSec = (kitIndex == 2 ? 0.36f : 0.25f) * macroDecayScale;
        tomDecayCoeff = std::exp(-invSr / tSec);
    }

    void triggerCymbal(float vel, bool ride) noexcept
    {
        cymEnv = vel;
        const float cSec = (ride ? 0.55f : 0.95f) * macroDecayScale;
        cymCurDecayCoeff = std::exp(-invSr / cSec);
    }

    void triggerPerc(float vel, float hz, bool metallic) noexcept
    {
        percEnv = vel;
        percFreq = hz;
        percMetallic = metallic;
        percPhase = 0.0f;
        percPhase2 = 0.0f;
        percFilter.setParameters(metallic ? hz * 1.4f : hz * 1.9f, metallic ? 2.1f : 1.2f, SVF_ZDF::Mode::BandPass);
        percDecayCoeff = std::exp(-invSr / ((metallic ? 0.065f : 0.115f) * macroDecayScale));
    }

    void triggerSfx(float vel, int midiNote) noexcept
    {
        sfxEnv = vel;
        sfxStartHz = 420.0f + static_cast<float>(midiNote - 70) * 65.0f;
        sfxTimeSec = 0.0f;
        sfxPhase = 0.0f;
    }

    double sr = 48000.0;
    float invSr = 1.0f / 48000.0f;
    uint32_t rng = 0x517cc1b7u;
    int kitIndex = 0;

    float macroCutoffHz = 9500.0f;
    float macroDecayScale = 1.0f;

    float kickBaseHz = 53.0f, kickSweepHz = 155.0f, kickDecaySec = 0.29f, kickDrive = 0.18f;
    float snareBodyHz = 192.0f, snareWireCutoff = 2150.0f, snareSnapGain = 1.05f, snareDrive = 0.14f;
    float hatCutoff = 7800.0f, clapSpreadMs = 10.0f;

    float kickEnv = 0.0f, kickPitch = 0.0f, kickPhase = 0.0f, kickDecayCoeff = 0.999f, kickPitchCoeff = 0.995f;
    float snareEnv = 0.0f, snareNoiseEnv = 0.0f, snarePhase = 0.0f, snareBodyDecayCoeff = 0.998f, snareWireDecayCoeff = 0.999f;
    float clapEnv = 0.0f, clapTimeSec = 10.0f, clapDecayCoeff = 0.999f;
    float hatEnv = 0.0f, hatPhase = 0.0f, hatCurDecayCoeff = 0.998f;
    float tomEnv = 0.0f, tomPhase = 0.0f, tomBaseHz = 110.0f, tomDecayCoeff = 0.999f;
    float cymEnv = 0.0f, cymPhase = 0.0f, cymCurDecayCoeff = 0.999f;
    float percEnv = 0.0f, percPhase = 0.0f, percPhase2 = 0.0f, percFreq = 440.0f, percDecayCoeff = 0.998f;
    bool percMetallic = false;
    float sfxEnv = 0.0f, sfxPhase = 0.0f, sfxTimeSec = 0.0f, sfxStartHz = 900.0f;

    SVF_ZDF snareFilter, hatFilter, cymFilter, percFilter, masterFilterL, masterFilterR;
};

} // namespace mimo::dsp::ct200
