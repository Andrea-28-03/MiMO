#pragma once

#include "../../NodeAudioProcessor.h"
#include "../../DSPUtils.h"
#include <daisysp.h>
#include <atomic>
#include <cmath>

namespace mimo::dsp
{

// ============================================================================
// DaisyDrumVoice: Motore Percussivo ad Alta Fedeltà basato su DaisySP
// Modelli derivati dal codice Eurorack Mutable Instruments (Plaits) di Émilie Gillet:
//   - AnalogBassDrum (Roland TR-808 Sub Kick modellato a ponte-T)
//   - AnalogSnareDrum (TR-808/909 Snare a doppio oscillatore + rumore modellato)
//   - HiHat (Banco a 6 oscillatori ad onda quadra disarmonica con choke)
//   - SynthBassDrum (Kick punchy acustico con transiente netto)
// ============================================================================
class DaisyDrumVoice : public mimo::audio::NodeAudioProcessor
{
public:
    enum class SubVoice
    {
        Kick808 = 0,
        Snare = 1,
        HiHat = 2,
        PunchKick = 3,
        FullKit = 4
    };

    DaisyDrumVoice() = default;
    ~DaisyDrumVoice() override = default;

    void setMode(SubVoice m) noexcept { mode = m; }
    SubVoice getMode() const noexcept { return mode; }

    void reset(double sampleRate) noexcept override
    {
        const float sr = static_cast<float>(std::max(8000.0, sampleRate));

        kick808.Init(sr);
        kick808.SetFreq(52.0f);
        kick808.SetDecay(0.65f);
        kick808.SetTone(0.35f);
        kick808.SetAttackFmAmount(0.60f);
        kick808.SetSelfFmAmount(0.85f);

        snare.Init(sr);
        snare.SetFreq(195.0f);
        snare.SetDecay(0.35f);
        snare.SetTone(0.45f);
        snare.SetSnappy(0.65f);

        hihat.Init(sr);
        hihat.SetFreq(8500.0f);
        hihat.SetDecay(0.20f);
        hihat.SetTone(0.55f);
        hihat.SetNoisiness(0.75f);

        punchKick.Init(sr);
        punchKick.SetFreq(65.0f);
        punchKick.SetDecay(0.40f);
        punchKick.SetTone(0.60f);
        punchKick.SetDirtiness(0.15f);

        setOutputGain(1.0f);
    }

    void triggerMidiNote(int midiNote, float velocity) noexcept override
    {
        const int clamped = juce::jlimit(0, 127, midiNote);
        targetMidiNote.store(clamped);
        if (mode != SubVoice::FullKit)
        {
            const float norm = juce::jlimit(0.0f, 1.0f, 0.5f + static_cast<float>(clamped - 48) / 24.0f);
            setParameter("pitch", norm);
            trigger(0, velocity);
            return;
        }
        static constexpr int pcToVoice[12] = { 0, 3, 1, 1, 2, 0, 2, 1, 2, 3, 2, 1 };
        int voice = pcToVoice[clamped % 12];
        if (clamped == 35 || clamped == 36) voice = 0;
        else if (clamped == 38 || clamped == 40) voice = 1;
        else if (clamped == 42 || clamped == 44 || clamped == 46) voice = 2;
        const float octShift = juce::jlimit(0.2f, 0.8f, 0.5f + static_cast<float>((clamped / 12) - 4) * 0.12f);
        setParameter("pitch", octShift);
        trigger(voice, velocity);
    }

    void trigger(int voiceIndex, float velocity) noexcept override
    {
        const float vel = juce::jlimit(0.1f, 1.0f, velocity);

        if (mode == SubVoice::FullKit)
        {
            switch (voiceIndex % 5)
            {
                case 0:
                    kick808.SetAccent(vel);
                    kick808.Trig();
                    break;
                case 1:
                case 4: // Clap / Rim accentato su Snare con tono brillante
                    snare.SetAccent(voiceIndex == 4 ? juce::jlimit(0.1f, 1.0f, vel * 1.15f) : vel);
                    snare.Trig();
                    break;
                case 2:
                    hihat.SetAccent(vel);
                    hihat.Trig();
                    break;
                case 3:
                default:
                    punchKick.SetAccent(vel);
                    punchKick.Trig();
                    break;
            }
            return;
        }

        switch (mode)
        {
            case SubVoice::Kick808:
                kick808.SetAccent(vel);
                kick808.Trig();
                break;
            case SubVoice::Snare:
                snare.SetAccent(vel);
                snare.Trig();
                break;
            case SubVoice::HiHat:
                hihat.SetAccent(vel);
                hihat.Trig();
                break;
            case SubVoice::PunchKick:
                punchKick.SetAccent(vel);
                punchKick.Trig();
                break;
            default:
                break;
        }
    }

    void setParameter(const juce::String& paramKey, float normalizedValue) override
    {
        const float v = juce::jlimit(0.0f, 1.0f, normalizedValue);

        if (paramKey == "vol" || paramKey == "volume")
        {
            setOutputGain(v * 1.5f);
        }
        else if (paramKey == "pitch" || paramKey == "tune" || paramKey == "tone")
        {
            const float mult = std::pow(2.0f, (v - 0.5f) * 1.5f);
            kick808.SetFreq(52.0f * mult);
            snare.SetFreq(195.0f * mult);
            hihat.SetFreq(5000.0f + v * 6000.0f);
            punchKick.SetFreq(65.0f * mult);

            kick808.SetTone(0.1f + v * 0.8f);
            snare.SetTone(0.1f + v * 0.8f);
            hihat.SetTone(v);
        }
        else if (paramKey == "decay")
        {
            kick808.SetDecay(0.15f + v * 0.80f);
            snare.SetDecay(0.10f + v * 0.70f);
            hihat.SetDecay(0.05f + v * 0.65f);
            punchKick.SetDecay(0.10f + v * 0.80f);
        }
        else if (paramKey == "punch" || paramKey == "snappy" || paramKey == "drive")
        {
            kick808.SetAttackFmAmount(v);
            kick808.SetSelfFmAmount(v * 1.2f);
            snare.SetSnappy(v);
            punchKick.SetDirtiness(v * 0.8f);
        }
    }

    void processBlock(float* left, float* right, int numSamples) noexcept override
    {
        if (numSamples <= 0 || left == nullptr)
            return;

        for (int i = 0; i < numSamples; ++i)
        {
            float smp = 0.0f;

            if (mode == SubVoice::FullKit)
            {
                smp += kick808.Process();
                smp += snare.Process();
                smp += hihat.Process();
                smp += punchKick.Process();
            }
            else
            {
                switch (mode)
                {
                    case SubVoice::Kick808:    smp = kick808.Process(); break;
                    case SubVoice::Snare:      smp = snare.Process(); break;
                    case SubVoice::HiHat:      smp = hihat.Process(); break;
                    case SubVoice::PunchKick:  smp = punchKick.Process(); break;
                    default: break;
                }
            }

            // Saturazione morbida anti-clipping tanh
            smp = std::tanh(smp * 1.15f);

            left[i] = smp;
            if (right != nullptr)
                right[i] = smp;
        }
    }

private:
    SubVoice mode { SubVoice::FullKit };

    daisysp::AnalogBassDrum kick808;
    daisysp::AnalogSnareDrum snare;
    daisysp::HiHat<> hihat;
    daisysp::SyntheticBassDrum punchKick;
};

} // namespace mimo::dsp
