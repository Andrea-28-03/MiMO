#pragma once

#include "VocalSketchBuddyNode.h"
#include "MusicStyleGrammar.h"
#include "MusicStylePresets.h"
#include <array>
#include <vector>
#include <algorithm>
#include <cmath>

namespace mimo::dsp
{

struct StyleMatchEntry
{
    int styleIdx = 0;
    juce::String name;
    int score0to100 = 0;
};

struct BuddyMatchReport
{
    std::array<StyleMatchEntry, 3> topStyles {};
    int numTopStyles = 0;
    bool isOriginalIdea = false;

    float drummerComplexity = 0.45f;
    float drummerEnergy     = 0.65f;
    int bassLineStyle       = 0;
    float bassKickLock      = 0.70f;
    int pianoComping        = 1;
    int pianoVoicing        = 1;
    int guitarTech          = 0;
    int melodyContour       = 0;
    float melodyDensity     = 0.48f;
    float melodySpace       = 0.35f;

    juce::String melodyInstId = "ins-cat-01";
    juce::String pianoInstId  = "ins-cat-02";
    juce::String bassInstId   = "ins-cat-06";
    juce::String guitarInstId = "ins-cat-05";
    juce::String drumInstId   = "ins-cat-12";
};

/**
 * VocalBuddyMatcher
 * Confronta ciò che l'utente ha cantato / fischiato / fatto in beatbox
 * con tutti gli stili di StyleRegistry (inclusi eventuali stili custom)
 * e decide quando consigliare una Band Buddy 2.0 o segnalare un'idea originale "Da Zero".
 */
class VocalBuddyMatcher
{
public:
    static BuddyMatchReport analyze(const VocalSketchBuddyNode::TranscriptionResult& res)
    {
        BuddyMatchReport report;
        const int numStyles = std::max(1, styles::getStyleCount());

        // Maschere 16 step dal beatbox dell'utente (se presente)
        uint16_t userKick = 0, userSnare = 0, userHat = 0;
        for (int s = 0; s < 16; ++s)
        {
            if (res.drumGrid[0][static_cast<size_t>(s)]) userKick  |= static_cast<uint16_t>(1u << s);
            if (res.drumGrid[1][static_cast<size_t>(s)] || res.drumGrid[2][static_cast<size_t>(s)])
                userSnare |= static_cast<uint16_t>(1u << s);
            if (res.drumGrid[3][static_cast<size_t>(s)]) userHat   |= static_cast<uint16_t>(1u << s);
        }

        auto maskSimilarity = [](uint16_t a, uint16_t b) noexcept -> float
        {
            if (a == 0u && b == 0u) return 1.0f;
            if (a == 0u || b == 0u) return 0.15f;
            int inter = 0;
            int uni = 0;
            for (int bit = 0; bit < 16; ++bit)
            {
                const bool ha = ((a >> bit) & 1u) != 0u;
                const bool hb = ((b >> bit) & 1u) != 0u;
                if (ha && hb) ++inter;
                if (ha || hb) ++uni;
            }
            return (uni > 0) ? (static_cast<float>(inter) / static_cast<float>(uni)) : 0.0f;
        };

        const bool userIsMinor = (res.scaleType == 1 || res.scaleType == 2 || res.scaleType == 3
                                  || res.scaleType == 4 || res.scaleType == 6 || res.scaleType == 7);

        std::vector<StyleMatchEntry> scored;
        scored.reserve(static_cast<size_t>(numStyles));

        for (int idx = 0; idx < numStyles; ++idx)
        {
            const auto& d = styles::getStyleDescriptor(idx);
            const float refBpm = std::max(40.0f, d.defaultBpm);

            // 1. Tempo (0..30) con tolleranza 0.5x / 2x
            const float e1 = std::abs(res.estimatedBpm - refBpm) / refBpm;
            const float e2 = std::abs(res.estimatedBpm * 2.0f - refBpm) / refBpm * 1.18f;
            const float e3 = std::abs(res.estimatedBpm * 0.5f - refBpm) / refBpm * 1.18f;
            const float bestBpmErr = std::min({ e1, e2, e3 });
            const float tempoScore = 30.0f * std::max(0.0f, 1.0f - bestBpmErr / 0.38f);

            // 2. Swing (0..15)
            const float swingScore = 15.0f * std::max(0.0f, 1.0f - std::abs(res.estimatedSwing - d.defaultSwing) / 0.28f);

            // 3. Scala / Modalita (0..15)
            const bool styleIsMinor = (d.defaultScaleIdx == 1 || d.defaultScaleIdx == 2 || d.defaultScaleIdx == 3
                                       || d.defaultScaleIdx == 4 || d.defaultScaleIdx == 6 || d.defaultScaleIdx == 7);
            float scaleScore = 4.0f;
            if (res.scaleType == d.defaultScaleIdx)
                scaleScore = 15.0f;
            else if (userIsMinor == styleIsMinor)
                scaleScore = 10.5f;

            // 4. Groove batteria (0..25)
            float drumScore = 12.5f;
            if (res.drumHitCount > 0)
            {
                const auto& l1 = d.drumLevels[1];
                const auto& l2 = d.drumLevels[2];
                const float sim1 = 0.45f * maskSimilarity(userKick, l1.kickMask)
                                 + 0.35f * maskSimilarity(userSnare, static_cast<uint16_t>(l1.snareMask | l1.clapMask))
                                 + 0.20f * maskSimilarity(userHat, l1.hatMask);
                const float sim2 = 0.45f * maskSimilarity(userKick, l2.kickMask)
                                 + 0.35f * maskSimilarity(userSnare, static_cast<uint16_t>(l2.snareMask | l2.clapMask))
                                 + 0.20f * maskSimilarity(userHat, l2.hatMask);
                drumScore = 25.0f * std::max(sim1, sim2);
            }

            // 5. Carattere melodico (0..15)
            float melScore = 7.5f;
            if (res.noteCount > 0)
            {
                const float cScore = (res.detectedContour == d.defaultMelodyContour) ? 6.0f : 2.0f;
                const float dScore = 4.5f * std::max(0.0f, 1.0f - std::abs(res.detectedDensity - d.defaultMelodyDensity) / 0.6f);
                const float sScore = 4.5f * std::max(0.0f, 1.0f - std::abs(res.detectedSpace - d.defaultMelodySpace) / 0.6f);
                melScore = cScore + dScore + sScore;
            }

            const int total = juce::jlimit(0, 100, juce::roundToInt(tempoScore + swingScore + scaleScore + drumScore + melScore));
            scored.push_back({ idx, juce::String(d.name), total });
        }

        std::stable_sort(scored.begin(), scored.end(), [](const StyleMatchEntry& a, const StyleMatchEntry& b) {
            return a.score0to100 > b.score0to100;
        });

        report.numTopStyles = std::min(3, static_cast<int>(scored.size()));
        for (int i = 0; i < report.numTopStyles; ++i)
            report.topStyles[static_cast<size_t>(i)] = scored[static_cast<size_t>(i)];

        const int bestStyle = (res.styleIdx >= 0 && res.styleIdx < numStyles)
            ? res.styleIdx
            : (report.numTopStyles > 0 ? report.topStyles[0].styleIdx : 0);
        const int bestScore = (report.numTopStyles > 0) ? report.topStyles[0].score0to100 : 0;

        const int pitchSpan = std::max(0, res.maxMidiNote - res.minMidiNote);
        report.isOriginalIdea = (bestScore < 60) || (res.stepCount > 16) || (pitchSpan > 15);

        const auto& desc = styles::getStyleDescriptor(bestStyle);
        report.drummerComplexity = juce::jlimit(0.20f, 0.90f, res.drumHitCount > 8 ? 0.68f : 0.45f);
        report.drummerEnergy     = juce::jlimit(0.35f, 0.95f, res.detectedDensity * 0.6f + 0.35f);
        report.bassLineStyle     = desc.defaultBassStyle;
        report.bassKickLock      = desc.defaultKickLock;
        report.pianoComping      = desc.defaultPianoComping;
        report.pianoVoicing      = desc.defaultPianoVoicing;
        report.guitarTech        = desc.defaultGuitarTech;
        report.melodyContour     = (res.noteCount > 0) ? res.detectedContour : desc.defaultMelodyContour;
        report.melodyDensity     = (res.noteCount > 0) ? res.detectedDensity : desc.defaultMelodyDensity;
        report.melodySpace       = (res.noteCount > 0) ? res.detectedSpace : desc.defaultMelodySpace;

        // Scelta strumenti coerenti con ruolo & stile
        report.bassInstId   = "ins-cat-06";
        report.guitarInstId = "ins-cat-05";
        report.drumInstId   = "ins-cat-12";
        report.pianoInstId  = (bestStyle == 0 || bestStyle == 2 || bestStyle == 4 || bestStyle == 7 || bestStyle == 8)
                            ? "ins-cat-02" : "ins-cat-01";

        if (res.detectedRole == VocalSketchBuddyNode::DetectedRole::Bass)
            report.melodyInstId = "ins-cat-06";
        else if (res.whistleDetected)
            report.melodyInstId = "ins-cat-08"; // Fiati & Legni (perfetto per fischio!)
        else if (bestStyle == 0 || bestStyle == 1 || bestStyle == 3)
            report.melodyInstId = "ins-cat-10"; // Synth Lead
        else if (bestStyle == 6 || bestStyle == 7)
            report.melodyInstId = "ins-cat-02"; // Electric Keys
        else
            report.melodyInstId = "ins-cat-01"; // Piano

        return report;
    }

    static styles::StyleDescriptor buildCustomStyleFromResult(const VocalSketchBuddyNode::TranscriptionResult& res,
                                                              const juce::String& customName = {})
    {
        styles::StyleDescriptor desc;
        const juce::String finalName = customName.isNotEmpty()
            ? customName
            : ("Mia Idea " + juce::String(juce::roundToInt(res.estimatedBpm)) + " BPM");
        desc.name = finalName.toStdString();
        desc.defaultBpm = juce::jlimit(50.0f, 200.0f, res.estimatedBpm);
        desc.defaultSwing = juce::jlimit(0.0f, 0.38f, res.estimatedSwing);
        desc.defaultSteps = 16;
        desc.defaultScaleIdx = juce::jlimit(0, theory::kNumScales - 1, res.scaleType);
        desc.defaultPhraseBars = 4;
        desc.defaultTurnaround = true;

        for (int i = 0; i < 4; ++i)
        {
            const int off = ((res.barChordRoots[static_cast<size_t>(i)] - res.rootNote) % 12 + 12) % 12;
            const int ct = juce::jlimit(0, 7, res.barChordTypes[static_cast<size_t>(i)]);
            desc.progressions[0][static_cast<size_t>(i)] = { off, ct };
            desc.progressions[1][static_cast<size_t>(i)] = { (off + ((i == 0) ? 5 : 0)) % 12, ct };
        }

        uint16_t kMask = 0, sMask = 0, cMask = 0, hMask = 0, pMask = 0;
        for (int s = 0; s < 16; ++s)
        {
            const uint16_t bit = static_cast<uint16_t>(1u << s);
            if (res.drumGrid[0][static_cast<size_t>(s)]) kMask |= bit;
            if (res.drumGrid[1][static_cast<size_t>(s)]) sMask |= bit;
            if (res.drumGrid[2][static_cast<size_t>(s)]) cMask |= bit;
            if (res.drumGrid[3][static_cast<size_t>(s)]) hMask |= bit;
            if (res.drumGrid[4][static_cast<size_t>(s)]) pMask |= bit;
        }
        if (kMask == 0u && sMask == 0u && hMask == 0u)
        {
            kMask = 0x0101u;
            sMask = 0x1010u;
            hMask = 0x5555u;
        }
        desc.drumLevels[0] = { kMask, sMask, 0x0000u, static_cast<uint16_t>(hMask & 0x5555u), 0u, 0u };
        desc.drumLevels[1] = { kMask, sMask, cMask, hMask, 0u, pMask };
        desc.drumLevels[2] = { kMask, sMask, cMask, static_cast<uint16_t>(hMask | 0x5555u), 0u, pMask };
        desc.drumLevels[3] = { static_cast<uint16_t>(kMask | 0x2000u), sMask, cMask, 0xFFFFu, 0x8000u, pMask };

        desc.defaultMelodyContour = res.detectedContour;
        desc.defaultMelodyDensity = res.detectedDensity;
        desc.defaultMelodySpace   = res.detectedSpace;
        desc.defaultMelodyTension = 0.25f;
        return desc;
    }
};

} // namespace mimo::dsp
