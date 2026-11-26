#pragma once

#include "../../NodeAudioProcessor.h"
#include "../../DSPUtils.h"
#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>
#include <memory>

namespace mimo::dsp
{

// ============================================================================
// MvaveFm1Bridge: Modulo Hardware Bridge per M-VAVE FM-1 Pocket Synthesizer
// Protocollo: USB-MIDI bidirezionale + SysEx + Audio Return Loop
//
// Funzionalità:
//  - Riconoscimento automatico del dispositivo USB-MIDI "FM-1" / "M-VAVE"
//  - Invio eventi Note On / Note Off con velocity da colpi piezo e gesti MediaPipe
//  - Mapping macro delle manopole pastello su MIDI CC hardware:
//      * Cutoff / Brillanza (CC 74)
//      * Risonanza / Timbro (CC 71)
//      * Decadimento / Release (CC 72)
//      * Indice Modulazione FM (CC 1)
//      * FX Reverb / Spazio (CC 91)
//  - Pass-through del segnale audio analogico di ritorno dal line-in del PC
// ============================================================================
class MvaveFm1Bridge : public mimo::audio::NodeAudioProcessor
{
public:
    MvaveFm1Bridge()
    {
        refreshDevice();
    }

    ~MvaveFm1Bridge() override
    {
        if (midiOut != nullptr)
        {
            midiOut->stopBackgroundThread();
            midiOut.reset();
        }
    }

    void refreshDevice()
    {
        const auto devices = juce::MidiOutput::getAvailableDevices();
        for (const auto& dev : devices)
        {
            if (dev.name.containsIgnoreCase("FM-1") ||
                dev.name.containsIgnoreCase("FM1") ||
                dev.name.containsIgnoreCase("M-VAVE") ||
                dev.name.containsIgnoreCase("MVAVE") ||
                dev.name.containsIgnoreCase("Cuvave"))
            {
                deviceName = dev.name;
                midiOut = juce::MidiOutput::openDevice(dev.identifier);
                if (midiOut != nullptr)
                {
                    midiOut->startBackgroundThread();
                    isConnected.store(true);
                    return;
                }
            }
        }
        isConnected.store(false);
    }

    bool isHardwareConnected() const noexcept { return isConnected.load(); }
    juce::String getHardwareDeviceName() const { return deviceName; }

    void reset(double sampleRate) noexcept override
    {
        currentSampleRate = std::max(8000.0, sampleRate);
        allNotesOff();
    }

    void triggerMidiNote(int midiNote, float velocity) noexcept override
    {
        const int note = juce::jlimit(0, 127, midiNote);
        const int midiVel = juce::jlimit(1, 127, static_cast<int>(juce::jlimit(0.1f, 1.0f, velocity) * 127.0f));
        lastNote.store(note);
        if (midiOut != nullptr && isConnected.load())
            midiOut->sendMessageNow(juce::MidiMessage::noteOn(1, note, static_cast<juce::uint8>(midiVel)));
    }

    void trigger(int voiceIndex, float velocity) noexcept override
    {
        const float vel = juce::jlimit(0.1f, 1.0f, velocity);
        const int midiVel = juce::jlimit(1, 127, static_cast<int>(vel * 127.0f));

        // Scala Pentatonica C3 (60, 62, 64, 67, 69, 72, 74, 76)
        constexpr int scaleNotes[8] = { 60, 62, 64, 67, 69, 72, 74, 76 };
        const int note = scaleNotes[juce::jlimit(0, 7, voiceIndex % 8)];

        lastNote.store(note);

        if (midiOut != nullptr && isConnected.load())
        {
            auto msg = juce::MidiMessage::noteOn(1, note, static_cast<juce::uint8>(midiVel));
            midiOut->sendMessageNow(msg);
        }
    }

    void noteOff() noexcept override
    {
        const int note = lastNote.load();
        if (note >= 0 && midiOut != nullptr && isConnected.load())
        {
            auto msg = juce::MidiMessage::noteOff(1, note);
            midiOut->sendMessageNow(msg);
        }
    }

    void setParameter(const juce::String& paramKey, float normalizedValue) override
    {
        const float v = juce::jlimit(0.0f, 1.0f, normalizedValue);

        if (paramKey == "vol" || paramKey == "volume")
        {
            setOutputGain(v * 1.5f);
            sendCc(7, static_cast<int>(v * 127.0f)); // Channel Volume
        }
        else if (paramKey == "pitch" || paramKey == "tone" || paramKey == "cutoff")
        {
            sendCc(74, static_cast<int>(v * 127.0f)); // Brightness / Cutoff
        }
        else if (paramKey == "res" || paramKey == "resonance" || paramKey == "timbre")
        {
            sendCc(71, static_cast<int>(v * 127.0f)); // Harmonic Content / Resonance
        }
        else if (paramKey == "decay" || paramKey == "release")
        {
            sendCc(72, static_cast<int>(v * 127.0f)); // Release Time
        }
        else if (paramKey == "fm_index" || paramKey == "mod")
        {
            sendCc(1, static_cast<int>(v * 127.0f)); // Modulation Wheel / FM Index
        }
        else if (paramKey == "reverb" || paramKey == "fx")
        {
            sendCc(91, static_cast<int>(v * 127.0f)); // Reverb Send
        }
    }

    void processBlock(float* left, float* right, int numSamples) noexcept override
    {
        // Se il modulo riceve audio analogico di ritorno dall'hardware line-in,
        // lo lascia scorrere applicando il guadagno d'uscita impostato.
        if (numSamples <= 0 || left == nullptr)
            return;

        const float gain = getOutputGain();
        for (int i = 0; i < numSamples; ++i)
        {
            left[i] *= gain;
            if (right != nullptr)
                right[i] *= gain;
        }
    }

private:
    void sendCc(int ccNumber, int value)
    {
        if (midiOut != nullptr && isConnected.load())
        {
            const auto msg = juce::MidiMessage::controllerEvent(1, ccNumber, juce::jlimit(0, 127, value));
            midiOut->sendMessageNow(msg);
        }
    }

    void allNotesOff()
    {
        if (midiOut != nullptr && isConnected.load())
        {
            auto msg = juce::MidiMessage::allNotesOff(1);
            midiOut->sendMessageNow(msg);
        }
    }

    std::unique_ptr<juce::MidiOutput> midiOut;
    std::atomic<bool> isConnected { false };
    std::atomic<int> lastNote { -1 };
    double currentSampleRate { 44100.0 };
    juce::String deviceName { "Non collegato" };
};

} // namespace mimo::dsp
