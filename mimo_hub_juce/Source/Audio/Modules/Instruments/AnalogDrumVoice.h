#pragma once

#include "../../DSPUtils.h"
#include "../../NodeAudioProcessor.h"
#include "../Effects/SVFFilter.h"
#include <cmath>

namespace mimo::dsp
{

// ============================================================================
// Generatore Percussivo "Percussioni" (ins-drum-analog) + 8 Voci Singole (Fase 7)
// Riferimenti: Émilie Gillet (Mutable Plaits/Anushri) & Roland TR-808/909
// Supporta sia il Kit Completo a 4 voci che 8 Voci Singole pre-configurate:
//   - Kick808 (TR-808 Sub Kick)
//   - KickAcoustic (Punchy Studio Kick)
//   - Snare (Analog Snare 909)
//   - Clap (808/909 Multi-Burst Handclap)
//   - HiHat (Metallic 6-Osc Cymbal/Hi-Hat)
//   - Tom (Analog Melodic Tom / Conga)
//   - Cymbal (Crash / Ride Shimmer Cymbal)
//   - WoodShaker (Organic Woodblock & Maraca Shaker)
// ============================================================================
class AnalogDrumKit : public mimo::audio::NodeAudioProcessor
{
public:
    enum class Preset
    {
        Roland808 = 0,
        AcousticWarm = 1,
        ElectroTight = 2,
        LofiDust = 3,
        Custom = 4
    };

    enum class SingleVoiceMode
    {
        FullKit = 0,
        Kick808,
        KickAcoustic,
        Snare,
        Clap,
        HiHat,
        Tom,
        Cymbal,
        WoodShaker
    };

    void setSingleVoiceMode(SingleVoiceMode mode) noexcept
    {
        voiceMode = mode;
        switch (mode)
        {
            case SingleVoiceMode::Kick808:
                loadPreset(Preset::Roland808);
                kickPitchBase = 45.0f;
                kickPunchAmount = 0.90f;
                kickDecayTime = 0.85f;
                break;
            case SingleVoiceMode::KickAcoustic:
                loadPreset(Preset::AcousticWarm);
                kickPitchBase = 58.0f;
                kickPunchAmount = 1.45f;
                kickDecayTime = 0.28f;
                break;
            case SingleVoiceMode::Snare:
                loadPreset(Preset::Roland808);
                snareToneHz = 185.0f;
                snareSnappyAmount = 1.25f;
                snareDecayTime = 0.22f;
                break;
            case SingleVoiceMode::Clap:
                clapSpreadMs = 11.5f;
                clapDecayTime = 0.28f;
                clapCutoffHz = 1350.0f;
                break;
            case SingleVoiceMode::HiHat:
                hatCutoffHz = 8200.0f;
                hatSizzleQ = 1.45f;
                hatDecayTime = 0.065f;
                break;
            case SingleVoiceMode::Tom:
                tomPitchHz = 105.0f;
                tomDecayTime = 0.42f;
                break;
            case SingleVoiceMode::Cymbal:
                cymbalCutoffHz = 5400.0f;
                cymbalDecayTime = 1.35f;
                break;
            case SingleVoiceMode::WoodShaker:
                woodPitchHz = 680.0f;
                woodDecayTime = 0.095f;
                break;
            case SingleVoiceMode::FullKit:
            default:
                break;
        }
        updateCoefficients();
    }

    SingleVoiceMode getSingleVoiceMode() const noexcept { return voiceMode; }

    void reset(double sampleRate) noexcept override
    {
        sr = std::max(8000.0, sampleRate);
        invSr = 1.0f / static_cast<float>(sr);

        filterKick.reset(sr);
        filterSnare.reset(sr);
        filterHat.reset(sr);
        filterClap.reset(sr);
        filterWood.reset(sr);
        rng = 123456789u;

        kickEnv = 0.0f;
        kickPitch = 0.0f;
        kickPhase = 0.0f;

        snareEnv = 0.0f;
        snarePhase = 0.0f;

        hatEnv = 0.0f;
        hatPhase = 0.0f;

        tomEnv = 0.0f;
        tomPhase = 0.0f;

        clapEnv = 0.0f;
        clapTimeSec = 10.0f;

        cymbalEnv = 0.0f;
        cymbalPhase = 0.0f;

        woodEnv = 0.0f;
        woodPhase = 0.0f;

        if (voiceMode == SingleVoiceMode::FullKit)
            loadPreset(currentPreset);
        else
            setSingleVoiceMode(voiceMode);
    }

    void loadPreset(Preset p) noexcept
    {
        currentPreset = p;
        switch (p)
        {
            case Preset::Roland808:
                kickPitchBase = 44.0f;
                kickPunchAmount = 0.85f;
                kickDecayTime = 0.85f;
                snareToneHz = 180.0f;
                snareSnappyAmount = 1.15f;
                snareDecayTime = 0.18f;
                hatCutoffHz = 8200.0f;
                hatSizzleQ = 1.4f;
                hatDecayTime = 0.045f;
                tomPitchHz = 82.0f;
                tomDecayTime = 0.45f;
                drive = 0.20f;
                break;

            case Preset::AcousticWarm:
                kickPitchBase = 58.0f;
                kickPunchAmount = 1.35f;
                kickDecayTime = 0.28f;
                snareToneHz = 215.0f;
                snareSnappyAmount = 0.85f;
                snareDecayTime = 0.22f;
                hatCutoffHz = 6200.0f;
                hatSizzleQ = 1.1f;
                hatDecayTime = 0.09f;
                tomPitchHz = 130.0f;
                tomDecayTime = 0.32f;
                drive = 0.10f;
                break;

            case Preset::ElectroTight:
                kickPitchBase = 68.0f;
                kickPunchAmount = 1.70f;
                kickDecayTime = 0.16f;
                snareToneHz = 245.0f;
                snareSnappyAmount = 1.55f;
                snareDecayTime = 0.12f;
                hatCutoffHz = 9800.0f;
                hatSizzleQ = 2.0f;
                hatDecayTime = 0.03f;
                tomPitchHz = 160.0f;
                tomDecayTime = 0.18f;
                drive = 0.42f;
                break;

            case Preset::LofiDust:
                kickPitchBase = 46.0f;
                kickPunchAmount = 0.55f;
                kickDecayTime = 0.38f;
                snareToneHz = 160.0f;
                snareSnappyAmount = 0.65f;
                snareDecayTime = 0.28f;
                hatCutoffHz = 4800.0f;
                hatSizzleQ = 0.85f;
                hatDecayTime = 0.065f;
                tomPitchHz = 95.0f;
                tomDecayTime = 0.50f;
                drive = 0.30f;
                break;

            case Preset::Custom:
            default:
                break;
        }
        updateCoefficients();
    }

    void triggerMidiNote(int midiNote, float velocity) noexcept override
    {
        const int clamped = juce::jlimit(0, 127, midiNote);
        targetMidiNote.store(clamped);
        if (voiceMode != SingleVoiceMode::FullKit)
        {
            const float norm = juce::jlimit(0.0f, 1.0f, 0.5f + static_cast<float>(clamped - 48) / 24.0f);
            setParameter("pitch", norm);
            trigger(0, velocity);
            return;
        }
        static constexpr int pcToVoice[12] = { 0, 0, 1, 1, 2, 3, 2, 3, 2, 3, 2, 4 };
        int voice = pcToVoice[clamped % 12];
        if (clamped == 35 || clamped == 36) voice = 0;
        else if (clamped == 38 || clamped == 40) voice = 1;
        else if (clamped == 42 || clamped == 44 || clamped == 46) voice = 2;
        else if (clamped == 41 || clamped == 43 || clamped == 45 || clamped == 47 || clamped == 48 || clamped == 50) voice = 3;
        else if (clamped == 39) voice = 4;
        const float octShift = juce::jlimit(0.2f, 0.8f, 0.5f + static_cast<float>((clamped / 12) - 4) * 0.12f);
        setParameter("pitch", octShift);
        trigger(voice, velocity);
    }

    void trigger(int subVoice, float velocity) noexcept override
    {
        const float v = juce::jlimit(0.15f, 1.0f, velocity);

        if (voiceMode != SingleVoiceMode::FullKit)
        {
            switch (voiceMode)
            {
                case SingleVoiceMode::Kick808:
                case SingleVoiceMode::KickAcoustic:
                    kickEnv = v;
                    kickPitch = 1.0f;
                    kickPhase = 0.0f;
                    break;
                case SingleVoiceMode::Snare:
                    snareEnv = v;
                    snarePhase = 0.0f;
                    break;
                case SingleVoiceMode::Clap:
                    clapEnv = v;
                    clapTimeSec = 0.0f;
                    break;
                case SingleVoiceMode::HiHat:
                    hatEnv = v;
                    break;
                case SingleVoiceMode::Tom:
                    tomEnv = v;
                    tomPhase = 0.0f;
                    break;
                case SingleVoiceMode::Cymbal:
                    cymbalEnv = v;
                    break;
                case SingleVoiceMode::WoodShaker:
                    woodEnv = v;
                    woodPhase = 0.0f;
                    break;
                default:
                    break;
            }
            return;
        }

        switch (subVoice % 5)
        {
            case 0: // Cassa (Kick)
                kickEnv = v;
                kickPitch = 1.0f;
                kickPhase = 0.0f;
                break;
            case 1: // Rullante (Snare)
                snareEnv = v;
                snarePhase = 0.0f;
                break;
            case 2: // Hi-Hat
                hatEnv = v;
                break;
            case 3: // Tom / Percussione
                tomEnv = v;
                tomPhase = 0.0f;
                break;
            case 4: // Clap Stereo
            default:
                clapEnv = v;
                clapTimeSec = 0.0f;
                break;
        }
    }

    void setParameter(const juce::String& paramKey, float normalizedValue) override
    {
        const float v = juce::jlimit(0.0f, 1.0f, normalizedValue);

        if (paramKey == "vol" || paramKey == "volume")
        {
            masterVol = v * 1.5f;
        }
        else if (paramKey == "pitch" || paramKey == "tone" || paramKey == "cutoff")
        {
            globalPitchMult = std::pow(2.0f, (v - 0.5f) * 2.0f);
            if (voiceMode == SingleVoiceMode::Clap)
                clapCutoffHz = 500.0f + v * 3500.0f;
            else if (voiceMode == SingleVoiceMode::Cymbal)
                cymbalCutoffHz = 2500.0f + v * 8500.0f;
            else if (voiceMode == SingleVoiceMode::WoodShaker)
                woodPitchHz = 280.0f + v * 1200.0f;
        }
        else if (paramKey == "decay")
        {
            globalDecayMult = 0.25f + v * 2.25f;
            updateCoefficients();
        }
        else if (paramKey == "drive" || paramKey == "dist" || paramKey == "punch" || paramKey == "snappy")
        {
            drive = v * 0.90f;
            if (voiceMode == SingleVoiceMode::Kick808 || voiceMode == SingleVoiceMode::KickAcoustic)
                kickPunchAmount = 0.3f + v * 1.9f;
            else if (voiceMode == SingleVoiceMode::Snare)
                snareSnappyAmount = 0.2f + v * 1.8f;
            else if (voiceMode == SingleVoiceMode::Clap)
                clapSpreadMs = 4.0f + v * 22.0f;
            else if (voiceMode == SingleVoiceMode::HiHat || voiceMode == SingleVoiceMode::Cymbal)
                hatSizzleQ = 0.7f + v * 3.0f;
        }
        else if (paramKey == "preset")
        {
            const int pIdx = juce::roundToInt(v * 4.0f);
            loadPreset(static_cast<Preset>(juce::jlimit(0, 4, pIdx)));
        }
        else if (paramKey == "kick_pitch")
        {
            kickPitchBase = 35.0f + v * 85.0f;
        }
        else if (paramKey == "kick_punch")
        {
            kickPunchAmount = 0.2f + v * 2.0f;
        }
        else if (paramKey == "kick_decay")
        {
            kickDecayTime = 0.05f + v * 1.35f;
            updateCoefficients();
        }
        else if (paramKey == "snare_tone")
        {
            snareToneHz = 110.0f + v * 270.0f;
        }
        else if (paramKey == "snare_snappy")
        {
            snareSnappyAmount = v * 1.8f;
        }
        else if (paramKey == "snare_decay")
        {
            snareDecayTime = 0.04f + v * 0.65f;
            updateCoefficients();
        }
        else if (paramKey == "hat_cutoff")
        {
            hatCutoffHz = 3200.0f + v * 9000.0f;
        }
        else if (paramKey == "hat_sizzle")
        {
            hatSizzleQ = 0.6f + v * 3.2f;
        }
        else if (paramKey == "hat_decay")
        {
            hatDecayTime = 0.02f + v * 0.45f;
            updateCoefficients();
        }
        else if (paramKey == "tom_pitch")
        {
            tomPitchHz = 60.0f + v * 200.0f;
        }
        else if (paramKey == "tom_decay")
        {
            tomDecayTime = 0.08f + v * 1.10f;
            updateCoefficients();
        }
    }

    void processBlock(float* left, float* right, int numSamples) noexcept override
    {
        renderNextBlock(left, right, numSamples, masterVol);
    }

    void renderNextBlock(float* left, float* right, int numSamples, float gain = 1.0f) noexcept
    {
        renderNextBlockWithSplit(left, right, nullptr, numSamples, gain);
    }

    float renderNextBlockWithSplit(float* left, float* right, float* piezoOuts[5], int numSamples, float gain = 1.0f) noexcept
    {
        if (numSamples <= 0)
            return 0.0f;

        if (kickEnv <= 0.0005f && snareEnv <= 0.0005f && hatEnv <= 0.0005f && tomEnv <= 0.0005f &&
            clapEnv <= 0.0005f && cymbalEnv <= 0.0005f && woodEnv <= 0.0005f)
            return 0.0f;

        filterHat.setParameters(hatCutoffHz * globalPitchMult, hatSizzleQ, SVF_ZDF::Mode::HighPass);
        filterClap.setParameters(clapCutoffHz * globalPitchMult, 1.85f, SVF_ZDF::Mode::BandPass);
        filterWood.setParameters(woodPitchHz * globalPitchMult, 6.5f, SVF_ZDF::Mode::BandPass);

        float maxPeak = 0.0f;
        const float driveMult = (drive > 0.02f) ? (1.0f + drive * 1.8f) : 1.0f;

        for (int i = 0; i < numSamples; ++i)
        {
            float vKick = 0.0f, vSnare = 0.0f, vHat = 0.0f, vTom = 0.0f, vClap = 0.0f;
            float smpExtra = 0.0f;

            // --- 1. CASSA (KICK 808 / ACUSTICA) ---
            if (kickEnv > 0.0005f)
            {
                const float instantPitch = (kickPitchBase + kickPitch * 115.0f * kickPunchAmount) * globalPitchMult;
                kickPhase += instantPitch * invSr;
                if (kickPhase >= 1.0f) kickPhase -= 1.0f;

                const float click = (kickPitch > 0.7f) ? (kickPitch * 0.35f * kickPunchAmount) : 0.0f;
                const float rawKick = std::sin(kickPhase * juce::MathConstants<float>::twoPi) + click;
                vKick = softClipTanh(rawKick * (1.2f + drive * 1.5f)) * kickEnv * 1.15f;

                kickPitch *= kickPitchRate;
                kickEnv *= kickEnvCoeff;
            }

            // --- 2. RULLANTE (SNARE) ---
            if (snareEnv > 0.0005f)
            {
                snarePhase += (snareToneHz * globalPitchMult) * invSr;
                if (snarePhase >= 1.0f) snarePhase -= 1.0f;
                const float body = std::sin(snarePhase * juce::MathConstants<float>::twoPi) * 0.45f;

                rng = rng * 1664525u + 1013904223u;
                const float white = (static_cast<float>(rng & 0xFFFFu) / 32768.0f) - 1.0f;
                filterSnare.setParameters(snareToneHz * 7.5f * globalPitchMult, 1.6f, SVF_ZDF::Mode::BandPass);
                const float rattle = filterSnare.process(white) * snareSnappyAmount;

                vSnare = (body + rattle) * snareEnv * 0.95f;
                snareEnv *= snareEnvCoeff;
            }

            // --- 3. CHARLESTON (HI-HAT) ---
            if (hatEnv > 0.0005f)
            {
                hatPhase += 385.0f * invSr;
                if (hatPhase >= 1.0f) hatPhase -= 1.0f;

                float metal = 0.0f;
                metal += (std::fmod(hatPhase * 1.00f, 1.0f) > 0.5f ? 1.0f : -1.0f);
                metal += (std::fmod(hatPhase * 1.34f, 1.0f) > 0.5f ? 1.0f : -1.0f);
                metal += (std::fmod(hatPhase * 1.78f, 1.0f) > 0.5f ? 1.0f : -1.0f);
                metal += (std::fmod(hatPhase * 2.24f, 1.0f) > 0.5f ? 1.0f : -1.0f);

                const float filteredHat = filterHat.process(metal * 0.25f);
                vHat = filteredHat * hatEnv * 0.75f;
                hatEnv *= hatEnvCoeff;
            }

            // --- 4. TOM MELODICO / CONGA ---
            if (tomEnv > 0.0005f)
            {
                const float pitchBend = 1.0f + tomEnv * 0.42f;
                tomPhase += (tomPitchHz * pitchBend * globalPitchMult) * invSr;
                if (tomPhase >= 1.0f) tomPhase -= 1.0f;
                const float tomWave = std::sin(tomPhase * juce::MathConstants<float>::twoPi)
                                    + 0.22f * std::sin(tomPhase * juce::MathConstants<float>::twoPi * 2.0f);
                vTom = tomWave * tomEnv * 0.88f;
                tomEnv *= tomEnvCoeff;
            }

            // --- 5. CLAP ANALOGICO MULTI-BURST (TR-808/909) ---
            if (clapEnv > 0.0005f)
            {
                rng = rng * 1664525u + 1013904223u;
                const float white = (static_cast<float>(rng & 0xFFFFu) / 32768.0f) - 1.0f;
                const float spreadSec = clapSpreadMs * 0.001f;
                float burstGain = clapEnv;
                if (clapTimeSec < spreadSec * 3.0f)
                {
                    const float burstPhase = std::fmod(clapTimeSec, spreadSec) / std::max(0.001f, spreadSec);
                    burstGain = (1.0f - burstPhase * 0.82f) * 1.15f;
                }
                const float clapSig = filterClap.process(white) * burstGain;
                vClap = clapSig * 1.05f;
                clapTimeSec += invSr;
                clapEnv *= clapEnvCoeff;
            }

            // --- 6. PIATTO CRASH / RIDE METALLICO (CYMBAL) ---
            if (cymbalEnv > 0.0005f)
            {
                cymbalPhase += (312.0f * globalPitchMult) * invSr;
                if (cymbalPhase >= 1.0f) cymbalPhase -= 1.0f;

                float shimmer = 0.0f;
                shimmer += (std::fmod(cymbalPhase * 1.00f, 1.0f) > 0.5f ? 1.0f : -1.0f);
                shimmer += (std::fmod(cymbalPhase * 1.47f, 1.0f) > 0.5f ? 1.0f : -1.0f);
                shimmer += (std::fmod(cymbalPhase * 2.11f, 1.0f) > 0.5f ? 1.0f : -1.0f);
                shimmer += (std::fmod(cymbalPhase * 2.89f, 1.0f) > 0.5f ? 1.0f : -1.0f);
                shimmer += (std::fmod(cymbalPhase * 3.63f, 1.0f) > 0.5f ? 1.0f : -1.0f);

                rng = rng * 1664525u + 1013904223u;
                const float air = ((static_cast<float>(rng & 0xFFFFu) / 32768.0f) - 1.0f) * 0.35f;
                const float cymOut = filterHat.process(shimmer * 0.18f + air);
                smpExtra += cymOut * cymbalEnv * 0.85f;
                cymbalEnv *= cymbalEnvCoeff;
            }

            // --- 7. PERCUSSIONE ORGANICA LEGNO & SHAKER (WOODSHAKER) ---
            if (woodEnv > 0.0005f)
            {
                woodPhase += (woodPitchHz * globalPitchMult) * invSr;
                if (woodPhase >= 1.0f) woodPhase -= 1.0f;

                rng = rng * 1664525u + 1013904223u;
                const float grain = (static_cast<float>(rng & 0xFFFFu) / 32768.0f) - 1.0f;
                const float woodBody = std::sin(woodPhase * juce::MathConstants<float>::twoPi) * 0.65f;
                const float shaker = filterWood.process(grain) * 0.70f;
                smpExtra += (woodBody + shaker) * woodEnv * 0.95f;
                woodEnv *= woodEnvCoeff;
            }

            if (piezoOuts != nullptr)
            {
                const float g = gain * masterVol;
                if (piezoOuts[0] != nullptr) piezoOuts[0][i] += sanitizeSample(vKick  * g);
                if (piezoOuts[1] != nullptr) piezoOuts[1][i] += sanitizeSample(vSnare * g);
                if (piezoOuts[2] != nullptr) piezoOuts[2][i] += sanitizeSample(vHat   * g);
                if (piezoOuts[3] != nullptr) piezoOuts[3][i] += sanitizeSample(vTom   * g);
                if (piezoOuts[4] != nullptr) piezoOuts[4][i] += sanitizeSample(vClap  * g);
            }

            float smp = vKick + vSnare + vHat + vTom + vClap + smpExtra;
            if (drive > 0.02f)
                smp = softClipTanh(smp * driveMult);

            smp = sanitizeSample(smp * gain);
            maxPeak = std::max(maxPeak, std::abs(smp));
            if (left != nullptr)  left[i]  += smp;
            if (right != nullptr) right[i] += smp;
        }
        return maxPeak;
    }

    Preset getPreset() const noexcept { return currentPreset; }

private:
    void updateCoefficients() noexcept
    {
        const float effKickDecay = std::max(0.02f, kickDecayTime * globalDecayMult);
        const float effSnareDecay = std::max(0.02f, snareDecayTime * globalDecayMult);
        const float effHatDecay = std::max(0.01f, hatDecayTime * globalDecayMult);
        const float effTomDecay = std::max(0.03f, tomDecayTime * globalDecayMult);
        const float effClapDecay = std::max(0.04f, clapDecayTime * globalDecayMult);
        const float effCymbalDecay = std::max(0.08f, cymbalDecayTime * globalDecayMult);
        const float effWoodDecay = std::max(0.015f, woodDecayTime * globalDecayMult);

        kickEnvCoeff = std::exp(-invSr / effKickDecay);
        kickPitchRate = std::exp(-invSr * 28.0f);
        snareEnvCoeff = std::exp(-invSr / effSnareDecay);
        hatEnvCoeff = std::exp(-invSr / effHatDecay);
        tomEnvCoeff = std::exp(-invSr / effTomDecay);
        clapEnvCoeff = std::exp(-invSr / effClapDecay);
        cymbalEnvCoeff = std::exp(-invSr / effCymbalDecay);
        woodEnvCoeff = std::exp(-invSr / effWoodDecay);
    }

    double sr = 48000.0;
    float invSr = 1.0f / 48000.0f;
    uint32_t rng = 123456789u;

    SingleVoiceMode voiceMode = SingleVoiceMode::FullKit;

    SVF_ZDF filterKick;
    SVF_ZDF filterSnare;
    SVF_ZDF filterHat;
    SVF_ZDF filterClap;
    SVF_ZDF filterWood;

    // Inviluppi e Fasi
    float kickEnv = 0.0f;
    float kickPitch = 0.0f;
    float kickPhase = 0.0f;

    float snareEnv = 0.0f;
    float snarePhase = 0.0f;

    float hatEnv = 0.0f;
    float hatPhase = 0.0f;

    float tomEnv = 0.0f;
    float tomPhase = 0.0f;

    float clapEnv = 0.0f;
    float clapTimeSec = 10.0f;

    float cymbalEnv = 0.0f;
    float cymbalPhase = 0.0f;

    float woodEnv = 0.0f;
    float woodPhase = 0.0f;

    // Coefficienti calcolati
    float kickEnvCoeff = 0.999f;
    float kickPitchRate = 0.995f;
    float snareEnvCoeff = 0.998f;
    float hatEnvCoeff = 0.995f;
    float tomEnvCoeff = 0.999f;
    float clapEnvCoeff = 0.9985f;
    float cymbalEnvCoeff = 0.9995f;
    float woodEnvCoeff = 0.996f;

    // Parametri Specifici Voci
    Preset currentPreset = Preset::Roland808;

    float kickPitchBase = 44.0f;
    float kickPunchAmount = 0.85f;
    float kickDecayTime = 0.85f;

    float snareToneHz = 180.0f;
    float snareSnappyAmount = 1.15f;
    float snareDecayTime = 0.18f;

    float hatCutoffHz = 8200.0f;
    float hatSizzleQ = 1.4f;
    float hatDecayTime = 0.045f;

    float tomPitchHz = 82.0f;
    float tomDecayTime = 0.45f;

    float clapSpreadMs = 11.5f;
    float clapDecayTime = 0.28f;
    float clapCutoffHz = 1350.0f;

    float cymbalCutoffHz = 5400.0f;
    float cymbalDecayTime = 1.35f;

    float woodPitchHz = 680.0f;
    float woodDecayTime = 0.095f;

    // Macro Globali
    float masterVol = 1.0f;
    float globalPitchMult = 1.0f;
    float globalDecayMult = 1.0f;
    float drive = 0.20f;
};

} // namespace mimo::dsp
