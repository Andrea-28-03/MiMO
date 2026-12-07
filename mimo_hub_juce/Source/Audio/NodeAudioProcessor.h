#pragma once

#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include "DSPUtils.h"
#include "Modules/Utilities/MusicStyleGrammar.h"
#include <atomic>
#include <vector>

namespace mimo::audio
{

// ============================================================================
// Interfaccia Base Polimorfica per Tutti i Moduli Audio di MiMO (Standard V2)
// ============================================================================
class NodeAudioProcessor
{
public:
    virtual ~NodeAudioProcessor() = default;

    // Reset del motore DSP alla frequenza di campionamento corrente
    virtual void reset(double sampleRate) = 0;

    // Elaborazione a blocchi di campioni stereo in-place pura dell'algoritmo
    virtual void processBlock(float* left, float* right, int numSamples) = 0;

    // Ricezione di impulsi / colpi (da piezo batteria, pinch dell'occhio o sequencer)
    virtual void trigger(int voiceIndex, float velocity) {}

    // Rilascio nota per strumenti con inviluppo sustain
    virtual void noteOff() {}

    // Impostazione di un parametro o modulazione CV continua (valore normalizzato 0.0 - 1.0)
    virtual void setParameter(const juce::String& paramKey, float normalizedValue) {}

    // Sincronizzazione Tempo BPM Globale
    virtual void setBpm(float newBpm)
    {
        const float b = juce::jlimit(30.0f, 300.0f, newBpm);
        setParameter("bpm", (b - 30.0f) / 270.0f);
    }
    virtual float getBpm() const noexcept { return 120.0f; }

    // Sincronizzazione Numero di Passi dei Sequencer (P.5)
    virtual void setSteps(int newSteps)
    {
        setParameter("steps", static_cast<float>(juce::jlimit(1, 64, newSteps) - 1) / 63.0f);
    }
    virtual int getSteps() const noexcept { return 16; }

    // Sincronizzazione Accordo / Tonalità (Buddy Accordo - sync:chord)
    virtual void setChord(int rootNote, int typeIdx)
    {
        chordRoot.store(juce::jlimit(0, 11, rootNote), std::memory_order_release);
        chordType.store(juce::jlimit(0, 7, typeIdx), std::memory_order_release);
        targetMidiNote.store(48 + chordRoot.load(std::memory_order_acquire));
        setParameter("chord_root", static_cast<float>(chordRoot.load()) / 11.0f);
        setParameter("chord_type", static_cast<float>(chordType.load()) / 7.0f);
    }
    virtual int getChordRoot() const noexcept { return chordRoot.load(std::memory_order_acquire); }
    virtual int getChordType() const noexcept { return chordType.load(std::memory_order_acquire); }

    // Impostazione Nota Musicale Precisa (MIDI Note 0-127) (P.10)
    virtual void setTargetMidiNote(int midiNote)
    {
        targetMidiNote.store(juce::jlimit(0, 127, midiNote));
        const float norm = juce::jlimit(0.0f, 1.0f, static_cast<float>(midiNote) / 127.0f);
        setParameter("pitch", norm);
        setParameter("note", norm);
    }
    virtual int getTargetMidiNote() const noexcept { return targetMidiNote.load(); }

    virtual void triggerMidiNote(int midiNote, float velocity) noexcept
    {
        const int clamped = juce::jlimit(0, 127, midiNote);
        setTargetMidiNote(clamped);
        trigger(clamped % 12, velocity);
    }

    virtual void releaseMidiNote(int /*midiNote*/) noexcept
    {
        noteOff();
    }

    // Modalità di ingresso del pin trigger:in (false = avanza di 1 step, true = reset al primo step)
    virtual void setTriggerIsReset(bool resetMode) noexcept
    {
        triggerInResetMode.store(resetMode, std::memory_order_release);
    }
    virtual bool isTriggerResetMode() const noexcept
    {
        return triggerInResetMode.load(std::memory_order_acquire);
    }

    // Hook Trasporto Globale & "Aria Condivisa" (Fase V4.7.1)
    virtual void setTransportPlaying(bool /*isPlaying*/) noexcept {}
    virtual void rewindTransport() noexcept {}
    virtual void syncToTransportBeat(double /*beatPos*/, float /*bpm*/) noexcept {}
    virtual void allNotesOffPanic() noexcept { noteOff(); }
    virtual bool shouldResetOnPanic() const noexcept { return true; }

    // Isolamento STUDIO vs TIMELINE: sopprime l'avanzamento autonomo dei sequencer in TIMELINE
    virtual void setSequencerClockSuppressed(bool suppressed) noexcept
    {
        sequencerClockSuppressed.store(suppressed, std::memory_order_release);
    }
    bool isSequencerClockSuppressed() const noexcept
    {
        return sequencerClockSuppressed.load(std::memory_order_acquire);
    }

    // Bus Stile & Struttura (Buddy Style & Band Director 2.0 -> sync:style)
    virtual void setStyleContext(const mimo::dsp::styles::StyleContextSnapshot& /*ctx*/) noexcept {}
    virtual bool isStyleFollower() const noexcept { return false; }

    // ========================================================================
    // Standard V2: Controlli Universali di Nodo (Bypass, Volume, Mix Dry/Wet, VU-Meter)
    // ========================================================================
    void setOutputGain(float linearGain) noexcept { outputGain.store(juce::jlimit(0.0f, 4.0f, linearGain)); }
    float getOutputGain() const noexcept { return outputGain.load(); }

    void setDryWet(float mixNorm) noexcept { dryWetMix.store(juce::jlimit(0.0f, 1.0f, mixNorm)); }
    float getDryWet() const noexcept { return dryWetMix.load(); }

    void setBypassed(bool bypass) noexcept { isBypassed.store(bypass); }
    void setBypass(bool bypass) noexcept { setBypassed(bypass); }
    bool getBypassed() const noexcept { return isBypassed.load(); }

    float getPeakLevel() const noexcept { return peakLevel.load(); }

    // Valore di modulazione CV esposto dal nodo (0.0 - 1.0)
    virtual float getModulationValue(const juce::String& /*pinId*/ = "mod:out") const noexcept { return getPeakLevel(); }

    // Ingressi ausiliari Sidechain / Reference Audio per Compressor (audio:sidechain) ed EQ Anti-Mascheramento (audio:ref)
    virtual void setSidechainBlock(const float* /*scL*/, const float* /*scR*/, int /*numSamples*/, bool /*hasSidechain*/) noexcept {}
    virtual void getReferenceNodeId(char* outBuf, size_t maxLen) const noexcept { if (outBuf != nullptr && maxLen > 0) outBuf[0] = '\0'; }

    // Wrapper completo che applica Bypass, Dry/Wet, Output Volume e calcola il Peak per il VU-Meter
    void processNode(float* left, float* right, int numSamples, bool isEffect = false)
    {
        if (numSamples <= 0)
            return;

        if (isBypassed.load())
        {
            if (!isEffect)
            {
                // Se uno strumento è spento/bypassato, non genera suono
                if (left != nullptr)  juce::FloatVectorOperations::clear(left, numSamples);
                if (right != nullptr) juce::FloatVectorOperations::clear(right, numSamples);
                peakLevel.store(0.0f);
            }
            else
            {
                // Se un effetto è bypassato, lascia passare il segnale inalterato
                float p = 0.0f;
                for (int i = 0; i < numSamples; ++i)
                {
                    if (left != nullptr)  p = std::max(p, std::abs(left[i]));
                    if (right != nullptr) p = std::max(p, std::abs(right[i]));
                }
                const float prev = peakLevel.load();
                peakLevel.store(std::max(p, prev * 0.88f));
            }
            return;
        }

        const float mix = isEffect ? dryWetMix.load() : 1.0f;
        const float gain = outputGain.load();

        if (isEffect && mix < 0.999f)
        {
            // Salva campioni Dry in uno scratch buffer locale (massimo 1024 campioni su stack)
            constexpr int kMaxScratch = 1024;
            const int procCount = std::min(numSamples, kMaxScratch);
            float dryL[kMaxScratch];
            float dryR[kMaxScratch];

            if (left != nullptr)  std::memcpy(dryL, left, sizeof(float) * static_cast<size_t>(procCount));
            if (right != nullptr) std::memcpy(dryR, right, sizeof(float) * static_cast<size_t>(procCount));

            processBlock(left, right, procCount);

            float p = 0.0f;
            for (int i = 0; i < procCount; ++i)
            {
                if (left != nullptr)
                {
                    const float wetVal = left[i];
                    left[i] = (dryL[i] * (1.0f - mix) + wetVal * mix) * gain;
                    p = std::max(p, std::abs(left[i]));
                }
                if (right != nullptr)
                {
                    const float wetVal = right[i];
                    right[i] = (dryR[i] * (1.0f - mix) + wetVal * mix) * gain;
                    p = std::max(p, std::abs(right[i]));
                }
            }
            const float prev = peakLevel.load();
            peakLevel.store(std::max(p, prev * 0.88f));
        }
        else
        {
            processBlock(left, right, numSamples);

            float p = 0.0f;
            for (int i = 0; i < numSamples; ++i)
            {
                if (left != nullptr)
                {
                    left[i] *= gain;
                    p = std::max(p, std::abs(left[i]));
                }
                if (right != nullptr)
                {
                    right[i] *= gain;
                    p = std::max(p, std::abs(right[i]));
                }
            }
            const float prev = peakLevel.load();
            peakLevel.store(std::max(p, prev * 0.88f));
        }
    }

protected:
    std::atomic<float> outputGain { 1.0f };
    std::atomic<float> dryWetMix { 1.0f };
    std::atomic<bool> isBypassed { false };
    std::atomic<float> peakLevel { 0.0f };
    std::atomic<int> targetMidiNote { 60 };
    std::atomic<int> chordRoot { 0 };
    std::atomic<int> chordType { 0 };
    std::atomic<bool> triggerInResetMode { false };
    std::atomic<bool> sequencerClockSuppressed { false };
};

} // namespace mimo::audio

namespace mimo::dsp
{
    using NodeAudioProcessor = mimo::audio::NodeAudioProcessor;
}
