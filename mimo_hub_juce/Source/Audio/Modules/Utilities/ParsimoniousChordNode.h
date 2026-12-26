#pragma once

#include "../../NodeAudioProcessor.h"
#include "MusicStylePresets.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <vector>
#include <cmath>
#include <array>
#include <algorithm>

namespace mimo::dsp
{

/**
 * ParsimoniousChordNode - Intelligent Voice-Leading Harmony Companion
 * Algoritmo di conduzione delle voci con parsimonia (Neo-Riemannian voice leading).
 * Supporta 10 stili (Pop, Neo-Soul, Ambient, Cinematic, House, Techno, Hip-Hop, Trap, Lo-Fi, Afro),
 * progressioni custom a 4 accordi (es. da Vocal Sketch Buddy), 4 groove ritmici di comping
 * ed emissione sync:chord per guidare gli altri Buddy sul Canvas.
 */
class ParsimoniousChordNode : public mimo::audio::NodeAudioProcessor
{
public:
    static constexpr int kNumStyles = 10;
    static constexpr int kNumRhythmModes = 4;

    ParsimoniousChordNode()
    {
        currentVoices = { 48, 55, 60, 64 };
        targetVoices  = { 48, 55, 60, 64 };
        for (int v = 0; v < 4; ++v)
        {
            voiceOscPhase[v] = 0.0f;
            voiceEnvs[v] = 0.0f;
            atomicVoices[static_cast<size_t>(v)].store(currentVoices[static_cast<size_t>(v)]);
        }
    }

    ~ParsimoniousChordNode() override = default;

    void reset(double newSampleRate) noexcept override
    {
        sampleRate = (newSampleRate > 1000.0) ? newSampleRate : 48000.0;
        phase = 0.0;
        grooveSubPhase = 0.0;
        lastGrooveTick = -1;
        chordIndex = 0;
        chordTriggered.store(false);
        for (int v = 0; v < 4; ++v)
        {
            voiceOscPhase[v] = 0.0f;
            voiceEnvs[v] = 0.0f;
        }
        setOutputGain(1.0f);
    }

    void setBpm(float newBpm) override { bpmParam.store(juce::jlimit(30.0f, 300.0f, newBpm)); }
    float getBpm() const noexcept override { return bpmParam.load(); }
    void setSteps(int newSteps) override { stepsPerChord.store(juce::jlimit(1, 64, newSteps), std::memory_order_release); }
    int getSteps() const noexcept override { return stepsPerChord.load(std::memory_order_acquire); }

    void setTransportPlaying(bool isPlaying) noexcept override { transportRunning.store(isPlaying); }
    void rewindTransport() noexcept override
    {
        phase = 0.0;
        grooveSubPhase = 0.0;
        lastGrooveTick = -1;
        chordIndex = 0;
        chordTriggered.store(false, std::memory_order_release);
    }
    void syncToTransportBeat(double beatPos, float newBpm) noexcept override
    {
        bpmParam.store(juce::jlimit(30.0f, 300.0f, newBpm));
        const double barFloat = std::max(0.0, beatPos) * 0.25;
        const long long barIdx = static_cast<long long>(std::floor(barFloat + 1e-9));
        chordIndex = static_cast<int>(barIdx % 4);
        chordIndexAtomic.store(chordIndex, std::memory_order_release);
        phase = barFloat - std::floor(barFloat);
        grooveSubPhase = std::fmod(phase * 4.0, 1.0);
        lastGrooveTick = -1;
        chordTriggered.store(false, std::memory_order_release);
        computeNextChord(typeParam.load(), chordIndex);
    }

    void setChord(int newRootNote, int typeIdx) override
    {
        mimo::audio::NodeAudioProcessor::setChord(newRootNote, typeIdx);
        const int curStyle = typeParam.load();
        if (curStyle < 4 && !useCustomProg.load(std::memory_order_acquire))
        {
            const int t = juce::jlimit(0, 7, typeIdx);
            int mappedStyle = curStyle;
            if (t == 1 || t == 3 || t == 4) mappedStyle = 1;      // Neo-Soul/Min7
            else if (t == 2 || t == 6 || t == 7) mappedStyle = 3; // Cinematic/Min
            else if (t == 5) mappedStyle = 2;                     // Ambient/Sus4
            typeParam.store(mappedStyle);
        }
        computeNextChord(typeParam.load(), chordIndex);
    }

    void setCustomProgression(const std::array<int, 4>& roots, const std::array<int, 4>& types)
    {
        for (int i = 0; i < 4; ++i)
        {
            customRoots[static_cast<size_t>(i)].store(((roots[static_cast<size_t>(i)] % 12) + 12) % 12, std::memory_order_relaxed);
            customTypes[static_cast<size_t>(i)].store(juce::jlimit(0, 7, types[static_cast<size_t>(i)]), std::memory_order_relaxed);
        }
        useCustomProg.store(true, std::memory_order_release);
        chordIndex = 0;
        computeNextChord(typeParam.load(), chordIndex);
    }

    void clearCustomProgression() noexcept
    {
        useCustomProg.store(false, std::memory_order_release);
    }

    bool isUsingCustomProgression() const noexcept { return useCustomProg.load(std::memory_order_acquire); }

    void setStyleIdx(int idx)
    {
        useCustomProg.store(false, std::memory_order_release);
        const int nextStyle = juce::jlimit(0, kNumStyles - 1, idx);
        typeParam.store(nextStyle, std::memory_order_release);
        computeNextChord(nextStyle, chordIndex);
    }

    int getStyleIdx() const noexcept { return typeParam.load(std::memory_order_acquire); }
    void cycleStyle() { setStyleIdx((typeParam.load() + 1) % kNumStyles); }

    void setRhythmMode(int mode) noexcept { rhythmModeParam.store(juce::jlimit(0, kNumRhythmModes - 1, mode), std::memory_order_release); }
    int getRhythmMode() const noexcept { return rhythmModeParam.load(std::memory_order_acquire); }
    void cycleRhythmMode() noexcept { setRhythmMode((rhythmModeParam.load() + 1) % kNumRhythmModes); }

    juce::String getStyleName() const
    {
        if (useCustomProg.load(std::memory_order_acquire))
            return "Vocal Fit";
        static const char* kNames[kNumStyles] = {
            "Pop", "Neo-Soul", "Ambient", "Cinematic",
            "House", "Techno", "Hip-Hop", "Trap", "Lo-Fi", "Afro"
        };
        return kNames[juce::jlimit(0, kNumStyles - 1, typeParam.load())];
    }

    juce::String getRhythmName() const
    {
        static const char* kRhythms[kNumRhythmModes] = { "Pad", "Piano", "Stab", "Pulse" };
        return kRhythms[juce::jlimit(0, kNumRhythmModes - 1, rhythmModeParam.load())];
    }

    int getChordIndex() const noexcept { return chordIndexAtomic.load(std::memory_order_acquire); }
    int getActiveChordRoot() const noexcept { return activeChordRoot.load(std::memory_order_acquire); }
    int getActiveChordType() const noexcept { return activeChordType.load(std::memory_order_acquire); }

    void getProgressionLabels(std::array<juce::String, 4>& outLabels) const
    {
        static const char* kRoots[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        static const char* kTypes[8]  = { "", "m", "7", "maj7", "m7", "sus4", "dim", "aug" };
        for (int i = 0; i < 4; ++i)
        {
            int r = 0, t = 0;
            getStepRootAndType(typeParam.load(), i, r, t);
            outLabels[static_cast<size_t>(i)] = juce::String(kRoots[r % 12]) + kTypes[juce::jlimit(0, 7, t)];
        }
    }

    void setParameter(const juce::String& paramKey, float normalizedValue) override
    {
        if (paramKey == "vol" || paramKey == "volume")
        {
            volParam.store(juce::jlimit(0.0f, 1.5f, normalizedValue > 1.0f ? normalizedValue : normalizedValue * 1.5f));
            setOutputGain(volParam.load());
        }
        else if (paramKey == "bpm")
        {
            bpmParam.store(normalizedValue > 1.0f ? juce::jlimit(40.0f, 240.0f, normalizedValue)
                                                  : 40.0f + normalizedValue * 200.0f);
        }
        else if (paramKey == "motion" || paramKey == "smooth")
        {
            motionParam.store(normalizedValue > 1.0f ? juce::jlimit(0.0f, 100.0f, normalizedValue) * 0.01f
                                                     : juce::jlimit(0.0f, 1.0f, normalizedValue));
        }
        else if (paramKey == "type" || paramKey == "style")
        {
            const float scaled = (normalizedValue > 1.0f) ? juce::jlimit(0.0f, static_cast<float>(kNumStyles - 1), normalizedValue)
                                                          : juce::jlimit(0.0f, 1.0f, normalizedValue) * static_cast<float>(kNumStyles - 1);
            const int nextStyle = static_cast<int>(std::round(scaled));
            if (nextStyle != typeParam.load())
                setStyleIdx(nextStyle);
        }
        else if (paramKey == "rhythm" || paramKey == "groove")
        {
            const float scaled = (normalizedValue > 1.0f) ? juce::jlimit(0.0f, 3.0f, normalizedValue)
                                                          : juce::jlimit(0.0f, 1.0f, normalizedValue) * 3.0f;
            setRhythmMode(static_cast<int>(std::round(scaled)));
        }
        else if (paramKey == "spread" || paramKey == "voicing")
        {
            const float scaled = (normalizedValue > 1.0f) ? juce::jlimit(0.0f, 2.0f, normalizedValue)
                                                          : juce::jlimit(0.0f, 1.0f, normalizedValue) * 2.0f;
            const int nextSpread = static_cast<int>(std::round(scaled));
            if (nextSpread != spreadParam.load())
            {
                spreadParam.store(nextSpread);
                computeNextChord(typeParam.load(), chordIndex);
            }
        }
        else if (paramKey == "tone")
        {
            toneParam.store(normalizedValue > 1.0f ? juce::jlimit(0.0f, 100.0f, normalizedValue) * 0.01f
                                                   : juce::jlimit(0.0f, 1.0f, normalizedValue));
        }
    }

    float getParam(const juce::String& key) const
    {
        if (key == "vol")    return volParam.load();
        if (key == "motion") return motionParam.load() * 100.0f;
        if (key == "type")   return static_cast<float>(typeParam.load());
        if (key == "spread") return static_cast<float>(spreadParam.load());
        if (key == "rhythm") return static_cast<float>(rhythmModeParam.load());
        return 0.0f;
    }

    void trigger(int /*voiceIndex*/, float /*velocity*/) noexcept override
    {
        phase = 0.0;
        if (isTriggerResetMode())
        {
            chordIndex = 0;
            chordIndexAtomic.store(0, std::memory_order_release);
            computeNextChord(typeParam.load(), chordIndex);
            return;
        }
        triggerNextChord();
    }

    void triggerNextChord()
    {
        const int style = typeParam.load();
        chordIndex = (chordIndex + 1) % 4;
        chordIndexAtomic.store(chordIndex, std::memory_order_release);
        computeNextChord(style, chordIndex);
    }

    const std::array<int, 4>& getCurrentVoices() const noexcept { return currentVoices; }

    bool pullChordTrigger() noexcept { return chordTriggered.exchange(false); }

    void getChordMidiNotes(int outNotes[4]) const noexcept
    {
        for (int v = 0; v < 4; ++v)
            outNotes[v] = atomicVoices[static_cast<size_t>(v)].load(std::memory_order_acquire);
    }

    float getModulationValue(const juce::String& /*pinId*/ = "mod:out") const noexcept override
    {
        return static_cast<float>(chordIndexAtomic.load(std::memory_order_relaxed)) / 3.0f;
    }

    void processBlock(float* left, float* right, int numSamples) noexcept override
    {
        if (numSamples <= 0 || !transportRunning.load(std::memory_order_acquire))
            return;

        const float vol = volParam.load();
        const int style = typeParam.load();
        const float bpm = bpmParam.load();
        const float motion = motionParam.load();
        const float tone = toneParam.load();
        const int rhythm = rhythmModeParam.load();

        // Cambio accordo proporzionale agli step di sync (default 16 step = 4 battiti)
        const double baseBeats = static_cast<double>(juce::jlimit(1, 64, stepsPerChord.load(std::memory_order_acquire))) * 0.25;
        const double beatsPerChord = (rhythm <= 1) ? baseBeats : (baseBeats * 0.5);
        const double chordDurationSamples = (60.0 / static_cast<double>(bpm)) * beatsPerChord * sampleRate;
        const double phaseInc = 1.0 / std::max(100.0, chordDurationSamples);
        const double subTicks = (rhythm == 0) ? 1.0 : ((rhythm == 1) ? 4.0 : 8.0);
        const float glideAlpha = (motion > 0.05f) ? (0.002f / (0.1f + motion * 1.8f)) : 1.0f;
        const float decayRate = (rhythm == 0) ? 0.99992f : ((rhythm == 1) ? 0.99965f : ((rhythm == 2) ? 0.99915f : 0.99935f));

        for (int i = 0; i < numSamples; ++i)
        {
            phase += phaseInc;
            if (phase >= 1.0)
            {
                phase -= 1.0;
                lastGrooveTick = -1;
                chordIndex = (chordIndex + 1) % 4;
                chordIndexAtomic.store(chordIndex, std::memory_order_release);
                computeNextChord(style, chordIndex);
            }

            if (rhythm > 0)
            {
                const int tick = static_cast<int>(phase * subTicks);
                if (tick != lastGrooveTick)
                {
                    lastGrooveTick = tick;
                    const bool fire = (rhythm == 1 && (tick % 2 == 0))
                                   || (rhythm == 2 && (tick == 0 || tick == 3 || tick == 6))
                                   || (rhythm == 3);
                    if (fire)
                    {
                        if (rhythm == 3)
                        {
                            const int v = tick % 4;
                            voiceEnvs[v] = 0.95f;
                        }
                        else
                        {
                            for (int v = 0; v < 4; ++v) voiceEnvs[v] = 0.90f;
                            chordTriggered.store(true, std::memory_order_release);
                        }
                    }
                }
            }

            float polySynth = 0.0f;
            for (int v = 0; v < 4; ++v)
            {
                const float midi = static_cast<float>(currentVoices[static_cast<size_t>(v)]);
                const float targetHz = 440.0f * std::pow(2.0f, (midi - 69.0f) / 12.0f);
                if (voiceCurrentHz[v] <= 1.0f) voiceCurrentHz[v] = targetHz;
                voiceCurrentHz[v] += glideAlpha * (targetHz - voiceCurrentHz[v]);

                voiceOscPhase[v] += voiceCurrentHz[v] * (juce::MathConstants<float>::twoPi / static_cast<float>(sampleRate));
                if (voiceOscPhase[v] >= juce::MathConstants<float>::twoPi)
                    voiceOscPhase[v] -= juce::MathConstants<float>::twoPi;

                const float osc = std::sin(voiceOscPhase[v])
                                + tone * 0.50f * std::sin(voiceOscPhase[v] * 2.0f)
                                + tone * 0.20f * std::sin(voiceOscPhase[v] * 3.0f);

                if (rhythm == 0)
                    voiceEnvs[v] += 0.0008f * (1.0f - voiceEnvs[v]);
                else
                    voiceEnvs[v] *= decayRate;

                polySynth += osc * voiceEnvs[v] * 0.20f;
            }

            const float sampleVal = polySynth * vol;
            if (left)  left[i] += sampleVal;
            if (right) right[i] += sampleVal;
        }
    }

private:
    void getStepRootAndType(int style, int idx, int& outRoot, int& outType) const noexcept
    {
        const int safeIdx = juce::jlimit(0, 3, idx);
        if (useCustomProg.load(std::memory_order_acquire))
        {
            outRoot = customRoots[static_cast<size_t>(safeIdx)].load(std::memory_order_relaxed) % 12;
            outType = customTypes[static_cast<size_t>(safeIdx)].load(std::memory_order_relaxed);
            return;
        }

        const int rootShift = (chordRoot.load(std::memory_order_acquire) % 12 + 12) % 12;
        const int safeStyle = juce::jlimit(0, kNumStyles - 1, style);
        if (safeStyle >= 4)
        {
            const auto& def = styles::getStyleDef(safeStyle - 4);
            const auto& step = def.progression[static_cast<size_t>(safeIdx)];
            outRoot = (rootShift + step.semitoneOffset) % 12;
            outType = step.chordType;
            return;
        }

        static constexpr int kClassicRoots[4][4] = {
            { 0, 7, 9, 5 },  // Pop: I - V - vi - IV
            { 2, 7, 0, 9 },  // Neo-Soul: ii7 - V7 - Imaj7 - vi7
            { 0, 10, 5, 0 }, // Ambient: I - bVII - IV - I
            { 9, 5, 0, 7 }   // Cinematic: i - VI - III - VII
        };
        static constexpr int kClassicTypes[4][4] = {
            { 0, 0, 1, 0 },
            { 4, 2, 3, 4 },
            { 0, 0, 0, 0 },
            { 1, 0, 0, 0 }
        };
        outRoot = (rootShift + kClassicRoots[safeStyle][safeIdx]) % 12;
        outType = kClassicTypes[safeStyle][safeIdx];
    }

    static void buildFourVoices(int rootPc, int typeIdx, int outVoices[4]) noexcept
    {
        // 0:Maj, 1:Min, 2:7, 3:Maj7, 4:Min7, 5:Sus4, 6:Dim, 7:Aug
        static constexpr int kIntervals[8][4] = {
            { 0, 4, 7, 12 }, // Maj
            { 0, 3, 7, 12 }, // Min
            { 0, 4, 7, 10 }, // 7
            { 0, 4, 7, 11 }, // Maj7
            { 0, 3, 7, 10 }, // Min7
            { 0, 5, 7, 12 }, // Sus4
            { 0, 3, 6, 9 },  // Dim7
            { 0, 4, 8, 12 }  // Aug
        };
        const int t = juce::jlimit(0, 7, typeIdx);
        const int base = 48 + (rootPc % 12);
        for (int i = 0; i < 4; ++i)
            outVoices[i] = base + kIntervals[t][i];
    }

    void computeNextChord(int style, int idx)
    {
        int r = 0, t = 0;
        getStepRootAndType(style, idx, r, t);
        activeChordRoot.store(r, std::memory_order_release);
        activeChordType.store(t, std::memory_order_release);

        int rawTargets[4] {};
        buildFourVoices(r, t, rawTargets);

        // Conduzione parsimoniosa (Parsimonious Voice Leading)
        std::array<int, 4> newVoices;
        std::array<bool, 4> noteUsed = { false, false, false, false };

        for (int v = 0; v < 4; ++v)
        {
            int bestTargetIdx = -1;
            int minDistance = 999;
            for (int k = 0; k < 4; ++k)
            {
                if (noteUsed[static_cast<size_t>(k)]) continue;
                const int dist = std::abs(currentVoices[static_cast<size_t>(v)] - rawTargets[k]);
                if (dist < minDistance)
                {
                    minDistance = dist;
                    bestTargetIdx = k;
                }
            }
            if (bestTargetIdx >= 0)
            {
                newVoices[static_cast<size_t>(v)] = rawTargets[bestTargetIdx];
                noteUsed[static_cast<size_t>(bestTargetIdx)] = true;
            }
            else
            {
                newVoices[static_cast<size_t>(v)] = rawTargets[v];
            }
        }

        const int spread = spreadParam.load();
        if (spread == 1)
            newVoices[2] -= 12;
        else if (spread == 2)
        {
            newVoices[0] -= 12;
            newVoices[3] += 12;
        }

        currentVoices = newVoices;
        for (int v = 0; v < 4; ++v)
        {
            const int clamped = juce::jlimit(24, 108, currentVoices[static_cast<size_t>(v)]);
            currentVoices[static_cast<size_t>(v)] = clamped;
            atomicVoices[static_cast<size_t>(v)].store(clamped, std::memory_order_release);
            voiceEnvs[v] = 0.85f;
        }
        chordTriggered.store(true, std::memory_order_release);
    }

    double sampleRate = 48000.0;
    double phase = 0.0;
    double grooveSubPhase = 0.0;
    int lastGrooveTick = -1;
    int chordIndex = 0;

    std::array<int, 4> currentVoices;
    std::array<int, 4> targetVoices;
    float voiceOscPhase[4] = {};
    float voiceEnvs[4] = {};
    float voiceCurrentHz[4] = {};

    std::atomic<float> volParam { 1.0f };
    std::atomic<float> bpmParam { 120.0f };
    std::atomic<float> motionParam { 0.90f };
    std::atomic<int>   typeParam { 1 };
    std::atomic<int>   stepsPerChord { 16 };
    std::atomic<int>   rhythmModeParam { 0 };
    std::atomic<int>   spreadParam { 0 };
    std::atomic<float> toneParam { 0.45f };
    std::atomic<int>   chordIndexAtomic { 0 };
    std::atomic<int>   activeChordRoot { 0 };
    std::atomic<int>   activeChordType { 4 };
    std::atomic<bool>  useCustomProg { false };
    std::array<std::atomic<int>, 4> customRoots {};
    std::array<std::atomic<int>, 4> customTypes {};
    std::array<std::atomic<int>, 4> atomicVoices {};
    std::atomic<bool> chordTriggered { false };
    std::atomic<bool> transportRunning { true };
};

} // namespace mimo::dsp
