#pragma once

#include "../../NodeAudioProcessor.h"
#include "MusicStylePresets.h"
#include <atomic>
#include <algorithm>
#include <cmath>

namespace mimo::dsp
{

// ============================================================================
// BuddyStyleDirectorNode ("buddy-style-director")
// Regia Musicale per Stile & Movimento Mani:
// - Seleziona uno Stile (House, Techno, Hip-Hop, Trap, Lo-Fi, Afro)
// - Mappa Mano 1 (mod:hand1) su Progressione Accordi in chiave + Variazione Pattern
// - Mappa Mano 2 (mod:hand2) su Energia / Densita / Ratchet
// - Limiti Min/Max configurabili per restare sempre in ambito sonoro orecchiabile
// ============================================================================
class BuddyStyleDirectorNode : public mimo::audio::NodeAudioProcessor
{
public:
    BuddyStyleDirectorNode()
    {
        recalculate();
    }

    void reset(double /*sampleRate*/) noexcept override { recalculate(); }
    void processBlock(float* /*left*/, float* /*right*/, int /*numSamples*/) noexcept override {}

    int getStyleIdx() const noexcept { return styleIdx.load(); }
    void setStyleIdx(int idx, bool syncTempo = true) noexcept
    {
        const int s = juce::jlimit(0, styles::kNumStyles - 1, idx);
        if (s != styleIdx.load())
        {
            styleIdx.store(s);
            chordDirty.store(true);
        }
        if (syncTempo)
        {
            const auto& def = styles::getStyleDef(s);
            targetBpm.store(def.defaultBpm);
            targetSteps.store(def.defaultSteps);
            bpmDirty.store(true);
            stepsDirty.store(true);
        }
        recalculate();
    }

    int getBaseRoot() const noexcept { return baseRoot.load(); }
    void setBaseRoot(int r) noexcept
    {
        baseRoot.store(((r % 12) + 12) % 12);
        chordDirty.store(true);
        recalculate();
    }

    float getMinLimit() const noexcept { return minLimit.load(); }
    float getMaxLimit() const noexcept { return maxLimit.load(); }
    float getHand1Raw() const noexcept { return hand1Raw.load(); }
    float getHand2Raw() const noexcept { return hand2Raw.load(); }
    float getVarCv() const noexcept { return outVarCv.load(); }
    float getEnergyCv() const noexcept { return outEnergyCv.load(); }
    int getActiveProgStep() const noexcept { return activeProgStep.load(); }
    int getOutChordRoot() const noexcept { return outChordRoot.load(); }
    int getOutChordType() const noexcept { return outChordType.load(); }
    float getTargetBpm() const noexcept { return targetBpm.load(); }
    int getTargetSteps() const noexcept { return targetSteps.load(); }

    bool pullChordSyncDirty(int& outRoot, int& outType) noexcept
    {
        if (!chordDirty.exchange(false))
            return false;
        outRoot = outChordRoot.load();
        outType = outChordType.load();
        return true;
    }

    bool pullBpmSyncDirty(float& outBpm) noexcept
    {
        if (!bpmDirty.exchange(false))
            return false;
        outBpm = targetBpm.load();
        return true;
    }

    bool pullStepsSyncDirty(int& outSteps) noexcept
    {
        if (!stepsDirty.exchange(false))
            return false;
        outSteps = targetSteps.load();
        return true;
    }

    void triggerStyleTempoSync() noexcept
    {
        const auto& def = styles::getStyleDef(styleIdx.load());
        targetBpm.store(def.defaultBpm);
        targetSteps.store(def.defaultSteps);
        bpmDirty.store(true);
        stepsDirty.store(true);
        chordDirty.store(true);
    }

    void setParameter(const juce::String& paramKey, float value) override
    {
        const float v = juce::jlimit(0.0f, 1.0f, value);
        if (paramKey == "style")
        {
            const int s = (value > 1.0f)
                ? juce::jlimit(0, styles::kNumStyles - 1, juce::roundToInt(value))
                : juce::jlimit(0, styles::kNumStyles - 1, juce::roundToInt(v * static_cast<float>(styles::kNumStyles - 1)));
            setStyleIdx(s, false);
        }
        else if (paramKey == "root")
        {
            const int r = (value > 1.0f)
                ? (juce::roundToInt(value) % 12)
                : juce::roundToInt(v * 11.0f);
            setBaseRoot(r);
        }
        else if (paramKey == "min_lim")
        {
            minLimit.store(juce::jlimit(0.0f, 0.90f, v));
            if (maxLimit.load() < minLimit.load() + 0.05f)
                maxLimit.store(std::min(1.0f, minLimit.load() + 0.05f));
            recalculate();
        }
        else if (paramKey == "max_lim")
        {
            maxLimit.store(juce::jlimit(0.10f, 1.0f, v));
            if (minLimit.load() > maxLimit.load() - 0.05f)
                minLimit.store(std::max(0.0f, maxLimit.load() - 0.05f));
            recalculate();
        }
        else if (paramKey == "hand1" || paramKey == "mod:hand1" || paramKey == "mod:in")
        {
            hand1Raw.store(v);
            recalculate();
        }
        else if (paramKey == "hand2" || paramKey == "mod:hand2")
        {
            hand2Raw.store(v);
            recalculate();
        }
    }

    float getModulationValue(const juce::String& pinId) const noexcept override
    {
        if (pinId == "mod:energy" || pinId == "energy")
            return outEnergyCv.load();
        return outVarCv.load();
    }

private:
    void recalculate() noexcept
    {
        const float lo = minLimit.load();
        const float hi = std::max(lo + 0.05f, maxLimit.load());
        const float span = hi - lo;

        const float h1 = hand1Raw.load();
        const float h2 = hand2Raw.load();

        const float clampedVar = juce::jlimit(0.0f, 1.0f, lo + h1 * span);
        const float clampedEng = juce::jlimit(0.0f, 1.0f, lo + h2 * span);
        outVarCv.store(clampedVar);
        outEnergyCv.store(clampedEng);

        const auto& def = styles::getStyleDef(styleIdx.load());
        const int progIdx = juce::jlimit(0, 3, static_cast<int>(clampedVar * 3.99f));
        const int prevProg = activeProgStep.exchange(progIdx);

        const int newRoot = (baseRoot.load() + def.progression[static_cast<size_t>(progIdx)].semitoneOffset) % 12;
        const int newType = def.progression[static_cast<size_t>(progIdx)].chordType;
        if (newRoot != outChordRoot.load() || newType != outChordType.load() || prevProg != progIdx)
        {
            outChordRoot.store(newRoot);
            outChordType.store(newType);
            chordDirty.store(true);
        }
    }

    std::atomic<int> styleIdx { 0 };
    std::atomic<int> baseRoot { 0 };
    std::atomic<float> minLimit { 0.15f };
    std::atomic<float> maxLimit { 0.85f };
    std::atomic<float> hand1Raw { 0.35f };
    std::atomic<float> hand2Raw { 0.50f };
    std::atomic<float> outVarCv { 0.40f };
    std::atomic<float> outEnergyCv { 0.50f };
    std::atomic<int> activeProgStep { 0 };
    std::atomic<int> outChordRoot { 0 };
    std::atomic<int> outChordType { 4 };
    std::atomic<float> targetBpm { 122.0f };
    std::atomic<int> targetSteps { 16 };
    std::atomic<bool> chordDirty { false };
    std::atomic<bool> bpmDirty { false };
    std::atomic<bool> stepsDirty { false };
};

} // namespace mimo::dsp
