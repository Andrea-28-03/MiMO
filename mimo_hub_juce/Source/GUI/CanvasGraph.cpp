#include "CanvasGraph.h"
#include "AutoModuleRenderer.h"
#include "CanvasStage14Modules.h"
#include "../Audio/Modules/Instruments/CT200SoundBank.h"
#include "../Audio/Modules/Instruments/MiMOSoundBank.h"
#include "../Audio/Modules/Utilities/BuddyMathNode.h"

namespace mimo
{

// =============================================================================
// KnobParam
// =============================================================================
float KnobParam::getNormalized() const
{
    if (maxVal <= minVal)
        return 0.0f;
    if (unit.trim() == "Hz" && minVal > 0.0f)
        return std::log(value / minVal) / std::log(maxVal / minVal);
    return (value - minVal) / (maxVal - minVal);
}

void KnobParam::setFromNormalized(float norm)
{
    const float n = juce::jlimit(0.0f, 1.0f, norm);
    if (unit.trim() == "Hz" && minVal > 0.0f)
        value = minVal * std::pow(maxVal / minVal, n);
    else
        value = minVal + n * (maxVal - minVal);
}

juce::String KnobParam::getFormattedValue() const
{
    if (key == "wave" || key == "shape")
    {
        const int s = juce::jlimit(0, 3, juce::roundToInt(value));
        static const char* shapes[] = { "Sin", "Tri", "Saw", "S&H" };
        return shapes[s];
    }
    if (key == "program" || key == "tone_num")
    {
        const int v = juce::jlimit(1, juce::jmax(1, juce::roundToInt(maxVal)), juce::roundToInt(value));
        return "#" + juce::String(v).paddedLeft('0', maxVal >= 100.0f ? 3 : 2);
    }
    if (key == "bank" && (unit.trim() == "CAT" || unit.trim() == "CT-BK"))
    {
        const int maxB = juce::jmax(1, juce::roundToInt(maxVal));
        const int bk = juce::jlimit(1, maxB, juce::roundToInt(value));
        return (unit.trim() == "CAT" ? "C" : "B") + juce::String(bk).paddedLeft('0', 2);
    }
    const float span = maxVal - minVal;
    if (span >= 100.0f)
        return juce::String(juce::roundToInt(value)) + unit;
    if (span >= 10.0f)
        return juce::String(value, 1) + unit;
    return juce::String(value, 2) + unit;
}

// =============================================================================
// CanvasGeometry
// =============================================================================
juce::Point<float> CanvasGeometry::screenToWorld(juce::Point<float> screenPt, juce::Point<float> offset, float zoom) noexcept
{
    return (screenPt - offset) / zoom;
}

juce::Point<float> CanvasGeometry::worldToScreen(juce::Point<float> worldPt, juce::Point<float> offset, float zoom) noexcept
{
    return worldPt * zoom + offset;
}

juce::Rectangle<float> CanvasGeometry::worldToScreenRect(juce::Rectangle<float> worldRect, juce::Point<float> offset, float zoom) noexcept
{
    const auto tl = worldToScreen(worldRect.getTopLeft(), offset, zoom);
    return { tl.x, tl.y, worldRect.getWidth() * zoom, worldRect.getHeight() * zoom };
}

float CanvasGeometry::getNodeCalculatedHeight(const CanvasNode& node)
{
    if (node.mimoModId.isNotEmpty())
    {
        if (const auto opt = mimo::data::MimoModRegistry::instance().findById(node.mimoModId))
            return AutoModuleRenderer::computeCardSize(*opt, node.showExpertParams).y;
    }
    if (node.id.startsWith("hw-midi-keyboard"))
        return 188.0f;
    if (node.id.startsWith("hw-midi-controller"))
        return 165.0f;
    if (node.id.startsWith("buddy-bpm"))
        return 160.0f;
    if (node.id.startsWith("buddy-steps"))
        return 160.0f;
    if (node.id.startsWith("buddy-chord"))
        return 160.0f;
    if (node.id.startsWith("buddy-math"))
        return 193.0f;
    if (node.id.startsWith("buddy-invert"))
        return 160.0f;
    if (node.id.startsWith("buddy-vocal-sketch"))
        return node.showExpertParams ? 468.0f : 392.0f;
    if (node.id.startsWithIgnoreCase("buddy-style-director"))
        return 284.0f;
    if (node.id.startsWithIgnoreCase("buddy-drummer")
        || node.id.startsWithIgnoreCase("buddy-bass")
        || node.id.startsWithIgnoreCase("buddy-piano")
        || node.id.startsWithIgnoreCase("buddy-guitar")
        || node.id.startsWithIgnoreCase("buddy-melody"))
        return 294.0f;
    if (node.type == NodeType::SongMixer || node.id.startsWith("node-song-mixer") || node.id.startsWith("song-mixer"))
        return 496.0f;
    if (node.id.startsWith("node-submaster"))
        return 180.0f;
    if (node.id.startsWith("util-circle-sequencer"))
        return 285.0f;
    if (node.id.startsWith("util-drum-grid-sequencer"))
        return 185.0f;
    if (node.id.startsWith("util-piano-roll"))
        return 210.0f;
    if (CanvasStage14Modules::isHarmonicDirectorId(node.id))
        return 290.0f;
    if (CanvasStage14Modules::isClockedMasterId(node.id))
        return 252.0f;
    if (CanvasStage14Modules::isPhraseDirectorId(node.id))
        return 256.0f;
    if (CanvasGraphHelper::isLuaScriptNodeId(node.id))
        return 236.0f;
    if (node.id.startsWithIgnoreCase("ins-single-sampler"))
        return 246.0f;
    if (node.id.startsWithIgnoreCase("inst-vocal-track"))
        return 204.0f;
    if (node.id.startsWithIgnoreCase("ins-folder-sampler"))
        return 256.0f;
    if (node.id.startsWithIgnoreCase("ins-pad-rack"))
        return 248.0f;
    if (node.id.startsWithIgnoreCase("ins-beat-slicer"))
        return 242.0f;
    if (node.id.startsWithIgnoreCase("ins-granular-cloud"))
        return 246.0f;
    if (node.id.startsWithIgnoreCase("util-midi-player") || node.id.startsWithIgnoreCase("fx-ir-convolver")
        || node.id.startsWithIgnoreCase("ins-wavetable-synth"))
        return 236.0f;
    if (node.id.startsWithIgnoreCase("ins-wind-theremin")
        || node.id.startsWithIgnoreCase("ins-aeolian-harp")
        || node.id.startsWithIgnoreCase("ins-wind-hybrid"))
        return 268.0f;
    if (node.id.startsWithIgnoreCase("fx-compressor"))
        return node.showExpertParams ? 286.0f : 206.0f;
    if (node.id.startsWithIgnoreCase("fx-parametric-eq"))
        return 294.0f;
    if (CanvasGraphHelper::isVisualNodeId(node.id))
        return 246.0f;

    if (node.id == "hw-drum")
    {
        float h = 72.0f;
        const int count = !node.outputGroups.empty() ? static_cast<int>(node.outputGroups.size()) : 4;
        for (int i = 0; i < count; ++i)
        {
            h += 28.0f;
            if (i < static_cast<int>(node.outputGroups.size()) && node.outputGroups[static_cast<size_t>(i)].isExpanded)
                h += 50.0f;
        }
        h += 12.0f;
        return std::max(h, 110.0f);
    }

    if (node.type != NodeType::HardwareModule || node.outputGroups.empty())
        return node.size.y;

    const bool isEye = node.isAnyVisionNode();
    const bool isMic = (node.isIntegratedMic || node.id == "hw-mic");

    float h = isEye ? CanvasNode::kVisionOutputsTopOffset : (isMic ? 104.0f : 96.0f);

    for (size_t gIdx = 0; gIdx < node.outputGroups.size(); ++gIdx)
    {
        const auto& grp = node.outputGroups[gIdx];
        if (!grp.parentGroup.isEmpty())
            continue; // Subgroup conteggiato sotto al proprio genitore

        h += 26.0f; // Top-Level Header
        if (grp.items.empty()) // Ha sottogruppi
        {
            if (grp.isExpanded)
            {
                for (size_t sIdx = 0; sIdx < node.outputGroups.size(); ++sIdx)
                {
                    const auto& sub = node.outputGroups[sIdx];
                    if (sub.parentGroup == grp.id)
                    {
                        h += 23.0f; // Subheader
                        if (sub.isExpanded)
                            h += static_cast<float>(sub.items.size()) * 24.0f;
                    }
                }
            }
        }
        else // Gruppo lineare diretto
        {
            if (grp.isExpanded)
                h += static_cast<float>(grp.items.size()) * 24.0f;
        }
        h += 4.0f;
    }

    if (isEye || isMic)
        h += 34.0f; // Barra dropdown selettore in basso

    h += 8.0f;
    return std::max(h, isEye ? 240.0f : 180.0f);
}

std::vector<KnobHit> CanvasGeometry::collectCanvasKnobs(const std::vector<CanvasNode>& nodes)
{
    std::vector<KnobHit> list;

    for (const auto& node : nodes)
    {
        if (AutoModuleRenderer::collectKnobsForNode(node, list))
            continue;
        if (node.type == NodeType::NestedEffect)
        {
            if (node.id.startsWithIgnoreCase("fx-compressor"))
            {
                const int maxVisible = node.showExpertParams ? std::min(8, static_cast<int>(node.directParams.size()))
                                                             : std::min(4, static_cast<int>(node.directParams.size()));
                for (int i = 0; i < maxVisible; ++i)
                {
                    const int row = i / 4;
                    const int col = i % 4;
                    const float kx = node.pos.x + 14.0f + static_cast<float>(col) * 64.0f;
                    const float ky = node.pos.y + (row == 0 ? 62.0f : 152.0f);
                    list.push_back({ node.id, "direct",
                                     node.directParams[static_cast<size_t>(i)].key,
                                     { kx, ky, 62.0f, 84.0f } });
                }
                continue;
            }
            if (node.id.startsWithIgnoreCase("fx-parametric-eq"))
            {
                const int count = std::min(2, static_cast<int>(node.directParams.size()));
                for (int i = 0; i < count; ++i)
                {
                    const float kx = node.pos.x + 282.0f + static_cast<float>(i) * 62.0f;
                    const float ky = node.pos.y + 220.0f;
                    list.push_back({ node.id, "direct",
                                     node.directParams[static_cast<size_t>(i)].key,
                                     { kx, ky, 58.0f, 66.0f } });
                }
                continue;
            }
            if (!node.directParams.empty())
            {
                const bool isVst3Fx = CanvasGraphHelper::isVst3NodeId(node.id);
                const bool isIrDeck = node.id.startsWithIgnoreCase("fx-ir-convolver");
                const int count = static_cast<int>(node.directParams.size());
                const float marginL = isVst3Fx ? 34.0f : (isIrDeck ? 14.0f : 10.0f);
                const float marginR = isVst3Fx ? 12.0f : (isIrDeck ? 14.0f : 10.0f);
                const float slotW = (node.size.x - marginL - marginR) / static_cast<float>(count);
                const float ky = isIrDeck ? (node.pos.y + 126.0f) : (isVst3Fx ? (node.pos.y + 72.0f) : (node.pos.y + 62.0f));
                for (int i = 0; i < count; ++i)
                {
                    const float kx = node.pos.x + marginL + static_cast<float>(i) * slotW;
                    list.push_back({ node.id, "direct",
                                     node.directParams[static_cast<size_t>(i)].key,
                                     { kx, ky, slotW, 88.0f } });
                }
            }
            else
            {
                std::vector<std::pair<juce::String, const KnobParam*>> exposed;
                for (const auto& b : node.innerBlocks)
                    for (const auto& p : b.params)
                        if (p.isExposed)
                            exposed.push_back({ b.id, &p });

                const int count = std::max(1, static_cast<int>(exposed.size()));
                const float slotW = (node.size.x - 20.0f) / static_cast<float>(count);
                for (int i = 0; i < static_cast<int>(exposed.size()); ++i)
                {
                    const float kx = node.pos.x + 10.0f + static_cast<float>(i) * slotW;
                    const float ky = node.pos.y + 62.0f;
                    list.push_back({ node.id, exposed[static_cast<size_t>(i)].first,
                                     exposed[static_cast<size_t>(i)].second->key,
                                     { kx, ky, slotW, 88.0f } });
                }
            }
        }
        else if (node.type == NodeType::HardwareModule && node.id.startsWithIgnoreCase("track-node") && !node.directParams.empty())
        {
            const int count = static_cast<int>(node.directParams.size());
            const float availW = node.size.x - 44.0f;
            const float slotW = availW / static_cast<float>(count);
            for (int i = 0; i < count; ++i)
            {
                const float kx = node.pos.x + 22.0f + static_cast<float>(i) * slotW;
                list.push_back({ node.id, "direct",
                                 node.directParams[static_cast<size_t>(i)].key,
                                 { kx, node.pos.y + 124.0f, slotW, 84.0f } });
            }
        }
        else if (node.type == NodeType::HardwareModule && node.id.startsWithIgnoreCase("node-submaster") && !node.directParams.empty())
        {
            const int count = static_cast<int>(node.directParams.size());
            const float availW = node.size.x - 36.0f;
            const float slotW = availW / static_cast<float>(count);
            for (int i = 0; i < count; ++i)
            {
                const float kx = node.pos.x + 18.0f + static_cast<float>(i) * slotW;
                list.push_back({ node.id, "direct",
                                 node.directParams[static_cast<size_t>(i)].key,
                                 { kx, node.pos.y + 62.0f, slotW, 88.0f } });
            }
        }
        else if (node.type == NodeType::InstrumentNode && !node.directParams.empty())
        {
            const bool isCircleSeq = node.id.containsIgnoreCase("circle-sequencer") || node.id.containsIgnoreCase("circle_seq");
            const bool isDrumGrid = node.id.containsIgnoreCase("drum-grid") || node.id.containsIgnoreCase("drum_grid");
            const bool isPianoRoll = node.id.containsIgnoreCase("piano-roll") || node.id.containsIgnoreCase("piano_roll");
            if (isCircleSeq || isDrumGrid || isPianoRoll)
                continue;

            if (node.id.startsWithIgnoreCase("buddy-chord"))
            {
                list.push_back({ node.id, "direct", "root",
                                 { node.pos.x + 12.0f, node.pos.y + 44.0f, 78.0f, 102.0f } });
                continue;
            }
            if (node.id.startsWithIgnoreCase("buddy-math") || node.id.startsWithIgnoreCase("buddy-invert"))
            {
                // Buddy Math usa slider inline Blender-style che spariscono quando il pin ha un cavo
                continue;
            }
            if (node.id.startsWithIgnoreCase("buddy-number"))
            {
                list.push_back({ node.id, "direct", "val",
                                 { node.pos.x + 14.0f, node.pos.y + 52.0f, 84.0f, 96.0f } });
                continue;
            }
            if (node.id.startsWithIgnoreCase("util-trig-router"))
            {
                list.push_back({ node.id, "direct", "prob",
                                 { node.pos.x + 16.0f, node.pos.y + 122.0f, 80.0f, 84.0f } });
                continue;
            }
            if (node.id.startsWithIgnoreCase("buddy-style-director"))
            {
                const int count = static_cast<int>(node.directParams.size());
                const float marginL = 14.0f;
                const float slotW = (node.size.x - 28.0f) / static_cast<float>(std::max(1, count));
                for (int i = 0; i < count; ++i)
                    list.push_back({ node.id, "direct", node.directParams[static_cast<size_t>(i)].key,
                                     { node.pos.x + marginL + static_cast<float>(i) * slotW, node.pos.y + 190.0f, slotW, 86.0f } });
                continue;
            }
            if (node.id.startsWithIgnoreCase("buddy-drummer")
                || node.id.startsWithIgnoreCase("buddy-bass")
                || node.id.startsWithIgnoreCase("buddy-piano")
                || node.id.startsWithIgnoreCase("buddy-guitar")
                || node.id.startsWithIgnoreCase("buddy-melody"))
            {
                const int count = static_cast<int>(node.directParams.size());
                const float marginL = 12.0f;
                const float slotW = (node.size.x - 24.0f) / static_cast<float>(std::max(1, count));
                for (int i = 0; i < count; ++i)
                    list.push_back({ node.id, "direct", node.directParams[static_cast<size_t>(i)].key,
                                     { node.pos.x + marginL + static_cast<float>(i) * slotW, node.pos.y + 194.0f, slotW, 90.0f } });
                continue;
            }
            if (CanvasStage14Modules::collectKnobs(node, list))
                continue;
            if (node.id.startsWithIgnoreCase("ins-wind-theremin")
                || node.id.startsWithIgnoreCase("ins-aeolian-harp")
                || node.id.startsWithIgnoreCase("ins-wind-hybrid"))
            {
                const int count = static_cast<int>(node.directParams.size());
                const float marginL = 12.0f;
                const float marginR = 12.0f;
                const float slotW = (node.size.x - marginL - marginR) / static_cast<float>(std::max(1, count));
                for (int i = 0; i < count; ++i)
                    list.push_back({ node.id, "direct", node.directParams[static_cast<size_t>(i)].key,
                                     { node.pos.x + marginL + static_cast<float>(i) * slotW, node.pos.y + 174.0f, slotW, 86.0f } });
                continue;
            }
            if (node.id.startsWithIgnoreCase("ins-single-sampler") || node.id.startsWithIgnoreCase("ins-folder-sampler")
                || node.id.startsWithIgnoreCase("ins-beat-slicer") || node.id.startsWithIgnoreCase("ins-granular-cloud")
                || node.id.startsWithIgnoreCase("util-midi-player") || node.id.startsWithIgnoreCase("ins-wavetable-synth")
                || CanvasGraphHelper::isVisualNodeId(node.id))
            {
                const int count = static_cast<int>(node.directParams.size());
                const float marginL = 14.0f;
                const float marginR = 14.0f;
                const float slotW = (node.size.x - marginL - marginR) / static_cast<float>(std::max(1, count));
                const float ky = node.id.startsWithIgnoreCase("ins-folder-sampler")
                    ? (node.pos.y + 144.0f)
                    : (CanvasGraphHelper::isVisualNodeId(node.id)
                        ? (node.pos.y + 138.0f)
                        : ((node.id.startsWithIgnoreCase("util-midi-player") || node.id.startsWithIgnoreCase("ins-wavetable-synth"))
                            ? (node.pos.y + 126.0f)
                            : (node.pos.y + 136.0f)));
                for (int i = 0; i < count; ++i)
                    list.push_back({ node.id, "direct", node.directParams[static_cast<size_t>(i)].key,
                                     { node.pos.x + marginL + static_cast<float>(i) * slotW, ky, slotW, 92.0f } });
                continue;
            }

            const int count = static_cast<int>(node.directParams.size());
            const bool isFullDrumKit = (node.id.startsWithIgnoreCase("ins-drum") || (node.id.containsIgnoreCase("drum") && !node.id.startsWithIgnoreCase("drum-voice-")));
            const bool isLooper = node.id.containsIgnoreCase("looper");
            const bool isGenerative = node.id.containsIgnoreCase("grids") || node.id.containsIgnoreCase("marbles")
                                   || node.id.containsIgnoreCase("stochas") || node.id.containsIgnoreCase("parsimonious");
            const bool isEuclidean = node.id.startsWithIgnoreCase("buddy-euclidean");
            const bool isArp = node.id.containsIgnoreCase("arpeggiat");
            const bool isScale = node.id.containsIgnoreCase("scale") || node.id.containsIgnoreCase("quantiz");
            const bool isSeq = node.id.containsIgnoreCase("sequencer") && !isGenerative;
            const bool isLfo = (node.id.containsIgnoreCase("lfo") || node.id.containsIgnoreCase("mod_lfo"));
            const bool isCtTone = CanvasGraphHelper::supportsCt200ToneSelector(node);
            const bool isVst3Inst = CanvasGraphHelper::isVst3NodeId(node.id);
            const bool isLuaInst = CanvasGraphHelper::isLuaScriptNodeId(node.id);
            const float marginL = isFullDrumKit ? 60.0f
                                : (isGenerative ? 14.0f
                                : ((isEuclidean || isArp || isScale || isLfo) ? 16.0f
                                : ((isCtTone || isVst3Inst || isLuaInst) ? 42.0f : 36.0f)));
            const float marginR = (isLfo || isGenerative || isEuclidean || isArp || isScale) ? 14.0f : 18.0f;
            const float availW = node.size.x - marginL - marginR;
            const float slotW = availW / static_cast<float>(count);
            const float ky = isFullDrumKit
                ? (node.isDrumAdvanced ? (node.pos.y + 92.0f) : (node.pos.y + 72.0f))
                : (isLooper ? (node.pos.y + 148.0f)
                : (isGenerative ? (node.pos.y + 162.0f)
                : (isEuclidean ? (node.pos.y + 140.0f)
                : (isScale ? (node.pos.y + 144.0f)
                : (isArp ? (node.pos.y + 150.0f)
                : (isSeq ? (node.pos.y + 158.0f)
                : (isLfo ? (node.pos.y + 56.0f)
                : ((isCtTone || isVst3Inst) ? (node.pos.y + 88.0f)
                : (isLuaInst ? (node.pos.y + 84.0f) : (node.pos.y + 66.0f))))))))));
            const float kh = (isGenerative || isEuclidean || isArp || isScale || isSeq) ? 78.0f : 84.0f;
            for (int i = 0; i < count; ++i)
            {
                const float kx = node.pos.x + marginL + static_cast<float>(i) * slotW;
                list.push_back({ node.id, "direct",
                                 node.directParams[static_cast<size_t>(i)].key,
                                 { kx, ky, slotW, kh } });
            }
        }
        else if (node.type == NodeType::MasterOut && !node.directParams.empty())
        {
            list.push_back({ node.id, "direct", node.directParams[0].key,
                             { node.pos.x + 25.0f, node.pos.y + 52.0f, node.size.x - 50.0f, 88.0f } });
        }
        else if (node.type == NodeType::SongMixer)
        {
            const int numChannels = static_cast<int>(node.mixerChannels.size());
            const float chW = 86.0f;
            for (int i = 0; i < numChannels; ++i)
            {
                const float cx = node.pos.x + 10.0f + static_cast<float>(i) * (chW + 6.0f);
                const juce::String pfx = "ch" + juce::String(i + 1) + ".";
                list.push_back({ node.id, "mixer", pfx + "low",  { cx + 6.0f, node.pos.y + 64.0f,  74.0f, 74.0f } });
                list.push_back({ node.id, "mixer", pfx + "mid",  { cx + 6.0f, node.pos.y + 140.0f, 74.0f, 74.0f } });
                list.push_back({ node.id, "mixer", pfx + "high", { cx + 6.0f, node.pos.y + 216.0f, 74.0f, 74.0f } });
                list.push_back({ node.id, "mixer", pfx + "pan",  { cx + 6.0f, node.pos.y + 292.0f, 74.0f, 74.0f } });
                list.push_back({ node.id, "mixer", pfx + "vol",  { cx + 6.0f, node.pos.y + 394.0f, 74.0f, 76.0f } });
            }
            const float mx = node.pos.x + 10.0f + static_cast<float>(numChannels) * (chW + 6.0f) + 4.0f;
            list.push_back({ node.id, "mixer", "master", { mx + 6.0f, node.pos.y + 216.0f, 74.0f, 76.0f } });
        }
    }
    return list;
}

bool CanvasGeometry::arePinsCompatible(const PinHit& pinA, const PinHit& pinB)
{
    if (pinA.nodeId.isEmpty() || pinB.nodeId.isEmpty() || pinA.nodeId == pinB.nodeId)
        return false;
    if (pinA.isOutput == pinB.isOutput)
        return false;

    const PinHit& outPin = pinA.isOutput ? pinA : pinB;
    const PinHit& inPin  = pinA.isOutput ? pinB : pinA;

    auto normalizeId = [](const juce::String& id) -> juce::String
    {
        return (id == "note:out") ? juce::String("midi:out") : id;
    };

    const juce::String outId = normalizeId(outPin.pinId);
    const juce::String inId  = normalizeId(inPin.pinId);

    // Regola ferrea: i pin MIDI (note/midi) non possono MAI collegarsi a prese Strumento (inst:*) e viceversa
    const bool outIsMidi = (outId == "midi:out" || outId == "midi:in" || outId == "note:out" || outId == "note:in" ||
                            outPin.shapeType == MiMOLookAndFeel::PinShapeType::MidiPentagon);
    const bool inIsMidi  = (inId == "midi:out" || inId == "midi:in" || inId == "note:out" || inId == "note:in" ||
                            inPin.shapeType == MiMOLookAndFeel::PinShapeType::MidiPentagon);
    const bool outIsInst = outId.startsWith("inst:");
    const bool inIsInst  = inId.startsWith("inst:");
    if ((outIsMidi && inIsInst) || (inIsMidi && outIsInst))
        return false;

    // 1. Hardware -> Instrument link (Corallo Strumenti riservato inst:*)
    if (outIsInst || inIsInst)
        return outIsInst && inIsInst && outId != "inst:in" && inId == "inst:in";

    // 2. Tutte le altre famiglie devono condividere identica forma geometrica (inviolabile tra temi)
    const auto outShape = (outPin.pinId == "note:out") ? MiMOLookAndFeel::PinShapeType::MidiPentagon : outPin.shapeType;
    const auto inShape  = inPin.shapeType;
    if (outShape != inShape)
        return false;

    // 3. SYNC (Quadrato): deve combaciare sottotipo semantico (bpm, steps, chord)
    if (outShape == MiMOLookAndFeel::PinShapeType::SyncSquare)
        return outId.startsWith("sync:") && inId == outId;

    // 4. MIDI NOTE (Pentagono): solo midi:out / note:out <-> midi:in
    if (outShape == MiMOLookAndFeel::PinShapeType::MidiPentagon)
        return (outId == "midi:out" || outId == "note:out") && inId == "midi:in";

    // 5. TRIGGER (Rombo): trigger:* <-> trigger:*
    if (outShape == MiMOLookAndFeel::PinShapeType::TriggerDiamond)
        return outId.startsWith("trigger:") && inId.startsWith("trigger:");

    // 6. CV / MODULAZIONE (Triangolo): uscite CV <-> ingressi param:* o mod:* o cv:*
    if (outShape == MiMOLookAndFeel::PinShapeType::ModulationTri)
    {
        const bool outIsCv = outPin.isMod || outId.startsWith("mod:") || outId.startsWith("cv:");
        const bool inIsCv  = inPin.isMod || inId.startsWith("param:") || inId.startsWith("mod:") || inId.startsWith("cv:");
        return outIsCv && inIsCv;
    }

    // 7. VISUAL / LUCI (Esagono): visual:* / dmx:* <-> visual:* / dmx:*
    if (outShape == MiMOLookAndFeel::PinShapeType::VisualHexagon)
    {
        const bool outIsVis = outId.startsWith("visual:") || outId.startsWith("dmx:") || outId.startsWith("video:");
        const bool inIsVis  = inId.startsWith("visual:") || inId.startsWith("dmx:") || inId.startsWith("video:");
        return outIsVis && inIsVis;
    }

    // 8. AUDIO STEREO (Cerchio): audio:* <-> audio:* (mai collegare uno Strumento grezzo direttamente a MiMO Core)
    if (outShape == MiMOLookAndFeel::PinShapeType::AudioCircle)
    {
        if (inPin.nodeId == "rockpi" &&
            (outPin.nodeId.startsWithIgnoreCase("ins-") ||
             outPin.nodeId.startsWithIgnoreCase("drum-voice-") ||
             outPin.nodeId.startsWithIgnoreCase("inst-")))
            return false;
        return outId.startsWith("audio:") && inId.startsWith("audio:");
    }

    return false;
}

std::vector<PinHit> CanvasGeometry::collectAllPins(const std::vector<CanvasNode>& nodes)
{
    std::vector<PinHit> pins;

    for (const auto& node : nodes)
    {
        if (AutoModuleRenderer::collectPinsForNode(node, pins))
            continue;
        if (node.type == NodeType::RockPiCentral)
        {
            // 5 Prese di connessione sotto ciascuno dei 5 tasti fisici
            static constexpr float keyXFractions[5] = { 0.1490f, 0.2958f, 0.4426f, 0.5895f, 0.7349f };
            for (int i = 0; i < 5; ++i)
            {
                const float cx = node.pos.x + node.size.x * keyXFractions[i];
                pins.push_back({ node.id, "audio:p" + juce::String(i + 1), false, false,
                                 MiMOLookAndFeel::fountainInk, { cx, node.pos.y + node.size.y + 4.0f },
                                 { 0.0f, 1.0f }, MiMOLookAndFeel::PinShapeType::AudioCircle });
            }
            pins.push_back({ node.id, "audio:out", true, false,
                             MiMOLookAndFeel::fountainInk, { node.pos.x + node.size.x + 4.0f, node.pos.y + node.size.y * 0.52f },
                             { 1.0f, 0.0f }, MiMOLookAndFeel::PinShapeType::AudioCircle });
        }
        else if (node.type == NodeType::HardwareModule)
        {
            if (node.id == "hw-drum")
            {
                // Presa verso MiMO
                pins.push_back({ node.id, "audio:out", true, false,
                                 MiMOLookAndFeel::fountainInk, { node.pos.x + 29.0f, node.pos.y },
                                 { 0.0f, -1.0f }, MiMOLookAndFeel::PinShapeType::AudioCircle });

                float py = node.pos.y + 72.0f;
                const int numPads = !node.outputGroups.empty() ? static_cast<int>(node.outputGroups.size()) : 4;
                for (int i = 0; i < numPads; ++i)
                {
                    const bool isExp = (i < static_cast<int>(node.outputGroups.size())) ? node.outputGroups[static_cast<size_t>(i)].isExpanded : false;

                    pins.push_back({ node.id, "trigger:piezo" + juce::String(i + 1), true, false,
                                     juce::Colour(0xFFFF7A18), { node.pos.x + node.size.x, py + 13.0f },
                                     { 1.0f, 0.0f }, MiMOLookAndFeel::PinShapeType::TriggerDiamond });
                    py += 28.0f;

                    if (isExp)
                    {
                        pins.push_back({ node.id, "mod:piezo_vel_" + juce::String(i + 1), true, true,
                                         MiMOLookAndFeel::crayonCherry, { node.pos.x + node.size.x, py + 11.0f },
                                         { 1.0f, 0.0f }, MiMOLookAndFeel::PinShapeType::ModulationTri });
                        py += 24.0f;

                        pins.push_back({ node.id, "audio:piezo_raw_" + juce::String(i + 1), true, false,
                                         MiMOLookAndFeel::fountainInk, { node.pos.x + node.size.x, py + 11.0f },
                                         { 1.0f, 0.0f }, MiMOLookAndFeel::PinShapeType::AudioCircle });
                        py += 26.0f;
                    }
                }
                continue;
            }
            else if (node.id.startsWith("hw-midi-keyboard"))
            {
                pins.push_back({ node.id, "audio:out", true, false, MiMOLookAndFeel::fountainInk,
                                 { node.pos.x + node.size.x, node.pos.y + 38.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::AudioCircle });
                pins.push_back({ node.id, "midi:out", true, false, MiMOLookAndFeel::crayonLilac,
                                 { node.pos.x + node.size.x, node.pos.y + 64.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::MidiPentagon });
                pins.push_back({ node.id, "trigger:out", true, false, juce::Colour(0xFFFF7A18),
                                 { node.pos.x + node.size.x, node.pos.y + 90.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::TriggerDiamond });
                pins.push_back({ node.id, "cv:pitch", true, true, MiMOLookAndFeel::crayonCyan,
                                 { node.pos.x + node.size.x, node.pos.y + 116.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::ModulationTri });
                pins.push_back({ node.id, "mod:gate", true, true, MiMOLookAndFeel::crayonSage,
                                 { node.pos.x + node.size.x, node.pos.y + 142.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::ModulationTri });
                pins.push_back({ node.id, "mod:vel", true, true, MiMOLookAndFeel::crayonCherry,
                                 { node.pos.x + node.size.x, node.pos.y + 168.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::ModulationTri });
                continue;
            }
            else if (node.id.startsWith("hw-midi-controller"))
            {
                for (int i = 0; i < 4; ++i)
                {
                    pins.push_back({ node.id, "mod:cc" + juce::String(i + 1), true, true,
                                     MiMOLookAndFeel::crayonPeach,
                                     { node.pos.x + node.size.x, node.pos.y + 59.0f + static_cast<float>(i) * 26.0f },
                                     { 1.0f, 0.0f }, MiMOLookAndFeel::PinShapeType::ModulationTri });
                }
                continue;
            }
            else if (node.id.startsWith("node-submaster"))
            {
                pins.push_back({ node.id, "audio:in", false, false, MiMOLookAndFeel::fountainInk,
                                 { node.pos.x, node.pos.y + node.size.y * 0.5f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::AudioCircle });
                pins.push_back({ node.id, "audio:out", true, false, MiMOLookAndFeel::fountainInk,
                                 { node.pos.x + node.size.x, node.pos.y + node.size.y * 0.5f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::AudioCircle });
                continue;
            }

            // Presa fisica di connessione sul bordo superiore del modulo (audio out verso MiMO)
            pins.push_back({ node.id, "audio:out", true, false,
                             MiMOLookAndFeel::fountainInk, { node.pos.x + 29.0f, node.pos.y },
                             { 0.0f, -1.0f }, MiMOLookAndFeel::PinShapeType::AudioCircle });

            // Task 4.5: Presa fisica in alto a destra verso strumenti sonori (Pallino Rosso)
            pins.push_back({ node.id, "inst:out", true, false,
                             MiMOLookAndFeel::crayonCherry, { node.pos.x + node.size.x, node.pos.y + 17.0f },
                             { 1.0f, 0.0f }, MiMOLookAndFeel::PinShapeType::AudioCircle });

            // Fase 7.3: Traccia Canzone / Pattern ha Trigger/Clock In, Sync BPM & Steps a sinistra e Trig Out / Pitch CV Out a destra
            if (node.id.startsWithIgnoreCase("track-node"))
            {
                pins.push_back({ node.id, "trigger:in", false, false, juce::Colour(0xFFFF7A18),
                                 { node.pos.x, node.pos.y + 28.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::TriggerDiamond });
                pins.push_back({ node.id, "sync:bpm", false, false, MiMOLookAndFeel::crayonOchre,
                                 { node.pos.x, node.pos.y + 56.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::SyncSquare });
                pins.push_back({ node.id, "sync:steps", false, false, MiMOLookAndFeel::crayonLilac,
                                 { node.pos.x, node.pos.y + 84.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::SyncSquare });
                pins.push_back({ node.id, "trigger:out", true, false, juce::Colour(0xFFFF7A18),
                                 { node.pos.x + node.size.x, node.pos.y + 44.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::TriggerDiamond });
                pins.push_back({ node.id, "mod:out", true, true, MiMOLookAndFeel::crayonCyan,
                                 { node.pos.x + node.size.x, node.pos.y + 72.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::ModulationTri });
            }

            if (!node.outputGroups.empty())
            {
                const bool isEye = node.isAnyVisionNode();
                const bool isMic = (node.isIntegratedMic || node.id == "hw-mic");
                float curY = isEye ? (node.pos.y + CanvasNode::kVisionOutputsTopOffset)
                                   : (isMic ? (node.pos.y + 104.0f) : (node.pos.y + 96.0f));

                for (size_t gIdx = 0; gIdx < node.outputGroups.size(); ++gIdx)
                {
                    const auto& grp = node.outputGroups[gIdx];
                    if (!grp.parentGroup.isEmpty())
                        continue; // Processato nel contenitore genitore

                    const float topHeaderCentreY = curY + 12.0f;
                    curY += 26.0f;

                    if (grp.id == "eye_dx" || grp.id == "brows_dx" || grp.id == "eyes_dx" || grp.id == "body_arm_dx" || grp.id == "gh_dx")
                    {
                        pins.push_back({ node.id, "inst:dx", true, false,
                                         MiMOLookAndFeel::crayonCherry, { node.pos.x + node.size.x, topHeaderCentreY },
                                         { 1.0f, 0.0f }, MiMOLookAndFeel::PinShapeType::AudioCircle });
                    }
                    else if (grp.id == "eye_sx" || grp.id == "brows_sx" || grp.id == "eyes_sx" || grp.id == "body_arm_sx" || grp.id == "gh_sx")
                    {
                        pins.push_back({ node.id, "inst:sx", true, false,
                                         MiMOLookAndFeel::crayonCherry, { node.pos.x + node.size.x, topHeaderCentreY },
                                         { 1.0f, 0.0f }, MiMOLookAndFeel::PinShapeType::AudioCircle });
                    }

                    if (grp.items.empty()) // Contenitore con sottogruppi (Mano DX / Mano SX)
                    {
                        // Quando il gruppo principale è chiuso: tutti i nodi interni sono nascosti
                        if (grp.isExpanded)
                        {
                            for (size_t sIdx = 0; sIdx < node.outputGroups.size(); ++sIdx)
                            {
                                const auto& sub = node.outputGroups[sIdx];
                                if (sub.parentGroup != grp.id)
                                    continue;

                                const float subHeaderCentreY = curY + 11.0f;
                                curY += 23.0f;

                                // Quando il sottogruppo è aperto: emetti i pin per ciascun item, perfettamente allineati
                                if (sub.isExpanded)
                                {
                                    for (const auto& item : sub.items)
                                    {
                                        const float rowCentreY = curY + 11.0f;
                                        const auto shape = item.isTrigger ? MiMOLookAndFeel::PinShapeType::TriggerDiamond
                                                                          : MiMOLookAndFeel::PinShapeType::ModulationTri;
                                        pins.push_back({ node.id, item.pinId, true, !item.isTrigger,
                                                         item.colour, { node.pos.x + node.size.x, rowCentreY },
                                                         { 1.0f, 0.0f }, shape });
                                        curY += 24.0f;
                                    }
                                }
                                // Quando il sottogruppo è chiuso: i pin interni sono nascosti
                            }
                        }
                    }
                    else // Gruppo lineare diretto
                    {
                        if (grp.isExpanded)
                        {
                            for (const auto& item : grp.items)
                            {
                                const float rowCentreY = curY + 11.0f;
                                const auto shape = item.isTrigger ? MiMOLookAndFeel::PinShapeType::TriggerDiamond
                                                                  : MiMOLookAndFeel::PinShapeType::ModulationTri;
                                pins.push_back({ node.id, item.pinId, true, !item.isTrigger,
                                                 item.colour, { node.pos.x + node.size.x, rowCentreY },
                                                 { 1.0f, 0.0f }, shape });
                                curY += 24.0f;
                            }
                        }
                        // Quando chiuso: i nodi interni sono nascosti
                    }
                    curY += 4.0f;
                }
            }

            if (node.outputGroups.empty())
            {
                if (node.id == "hw-mic" || node.isIntegratedMic)
                {
                    // Trigger Out (Impulso Colpo / Clock) -> Rombo Arancio Fiamma
                    pins.push_back({ node.id, "trigger:out", true, false,
                                     juce::Colour(0xFFFF7A18), { node.pos.x + node.size.x, node.pos.y + 108.0f },
                                     { 1.0f, 0.0f }, MiMOLookAndFeel::PinShapeType::TriggerDiamond });

                    // Modulazioni CV (Pitch CV, Dynamic Envelope, Gate Voce)
                    float my = node.pos.y + 136.0f;
                    for (const auto& m : node.modOutputs)
                    {
                        pins.push_back({ node.id, "mod:" + m.key, true, true, m.colour,
                                         { node.pos.x + node.size.x, my },
                                         { 1.0f, 0.0f }, MiMOLookAndFeel::PinShapeType::ModulationTri });
                        my += 28.0f;
                    }
                }
                else if (node.id == "hw-drum")
                {
                    // 1 a 5 sensori piezo indipendenti (Task 4.4)
                    for (int p = 0; p < 5; ++p)
                    {
                        pins.push_back({ node.id, "trigger:piezo" + juce::String(p + 1), true, false,
                                         juce::Colour(0xFFFF7A18), { node.pos.x + node.size.x, node.pos.y + 85.0f + static_cast<float>(p) * 30.0f },
                                         { 1.0f, 0.0f }, MiMOLookAndFeel::PinShapeType::TriggerDiamond });
                    }

                    // Modulazione Velocity Dinamica
                    pins.push_back({ node.id, "mod:vel", true, true, MiMOLookAndFeel::crayonCherry,
                                     { node.pos.x + node.size.x, node.pos.y + 85.0f + 5.0f * 30.0f + 14.0f },
                                     { 1.0f, 0.0f }, MiMOLookAndFeel::PinShapeType::ModulationTri });
                }
                else if (node.isAnyVisionNode())
                {
                    // Modulo Occhio: Uscite assi MediaPipe
                    float my = node.pos.y + 138.0f + 12.5f;
                    for (const auto& m : node.modOutputs)
                    {
                        pins.push_back({ node.id, "mod:" + m.key, true, true, m.colour,
                                         { node.pos.x + node.size.x, my },
                                         { 1.0f, 0.0f }, MiMOLookAndFeel::PinShapeType::ModulationTri });
                        my += 30.0f;
                    }
                }
                else
                {
                    float my = node.pos.y + 118.0f;
                    for (const auto& m : node.modOutputs)
                    {
                        pins.push_back({ node.id, "mod:" + m.key, true, true, m.colour,
                                         { node.pos.x + node.size.x, my },
                                         { 1.0f, 0.0f }, MiMOLookAndFeel::PinShapeType::ModulationTri });
                        my += 28.0f;
                    }
                }
            }
        }
        else if (node.type == NodeType::NestedEffect)
        {
            if (node.isVerticalFlow)
            {
                pins.push_back({ node.id, "audio:in",  false, false, MiMOLookAndFeel::fountainInk,
                                 { node.pos.x + 29.0f, node.pos.y + node.size.y }, { 0.0f, 1.0f },
                                 MiMOLookAndFeel::PinShapeType::AudioCircle });
                pins.push_back({ node.id, "audio:out", true,  false, MiMOLookAndFeel::fountainInk,
                                 { node.pos.x + 29.0f, node.pos.y }, { 0.0f, -1.0f },
                                 MiMOLookAndFeel::PinShapeType::AudioCircle });
            }
            else
            {
                pins.push_back({ node.id, "audio:in",  false, false, MiMOLookAndFeel::fountainInk,
                                 { node.pos.x, node.pos.y + 32.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::AudioCircle });
                pins.push_back({ node.id, "audio:out", true,  false, MiMOLookAndFeel::fountainInk,
                                 { node.pos.x + node.size.x, node.pos.y + 32.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::AudioCircle });
            }
            const bool isDelayOrShuf = (node.id.containsIgnoreCase("shuffler") || node.id.containsIgnoreCase("delay") || node.id.containsIgnoreCase("eco"));
            bool hasBpm = isDelayOrShuf;
            if (!hasBpm) { for (const auto& p : node.directParams) if (p.key.equalsIgnoreCase("bpm")) { hasBpm = true; break; } }
            if (!hasBpm) { for (const auto& b : node.innerBlocks) for (const auto& p : b.params) if (p.key.equalsIgnoreCase("bpm")) { hasBpm = true; break; } }
            if (hasBpm) { pins.push_back({ node.id, "sync:bpm", false, false, MiMOLookAndFeel::crayonOchre, { node.pos.x, node.pos.y + 60.0f }, { -1.0f, 0.0f }, MiMOLookAndFeel::PinShapeType::SyncSquare }); }
            if (node.id.startsWithIgnoreCase("fx-compressor"))
            {
                pins.push_back({ node.id, "audio:sidechain", false, false, MiMOLookAndFeel::familyInput,
                                 { node.pos.x, node.pos.y + 66.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::AudioCircle });
            }
            else if (node.id.startsWithIgnoreCase("fx-parametric-eq"))
            {
                pins.push_back({ node.id, "audio:ref", false, false, MiMOLookAndFeel::familyInput,
                                 { node.pos.x, node.pos.y + 66.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::AudioCircle });
            }
            if (CanvasGraphHelper::isVst3NodeId(node.id))
            {
                pins.push_back({ node.id, "midi:in", false, false, MiMOLookAndFeel::crayonLilac,
                                 { node.pos.x, node.pos.y + 64.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::MidiPentagon });
            }
        }
        else if (node.type == NodeType::InstrumentNode)
        {
            const bool isScale = (node.id.containsIgnoreCase("scale") || node.id.containsIgnoreCase("quantiz"));
            const bool isFollower = (node.id.containsIgnoreCase("follower") || node.id.containsIgnoreCase("env"));
            const bool isLooper = (node.id.containsIgnoreCase("looper") || node.id.containsIgnoreCase("tape_loop"));
            const bool isLfo = (node.id.containsIgnoreCase("lfo") || node.id.containsIgnoreCase("mod_lfo"));
            const bool isCircleSeq = (node.id.containsIgnoreCase("circle-sequencer") || node.id.containsIgnoreCase("circle_seq"));
            const bool isDrumGrid = (node.id.containsIgnoreCase("drum-grid") || node.id.containsIgnoreCase("drum_grid"));
            const bool isPianoRoll = (node.id.containsIgnoreCase("piano-roll") || node.id.containsIgnoreCase("piano_roll"));
            const bool isGrids = node.id.containsIgnoreCase("grids");
            const bool isMarbles = node.id.containsIgnoreCase("marbles");
            const bool isStochas = node.id.containsIgnoreCase("stochas");
            const bool isParsimonious = node.id.containsIgnoreCase("parsimonious");
            const bool isSeq = node.id.containsIgnoreCase("sequencer") && !isCircleSeq && !isDrumGrid && !isStochas;
            const bool isArp = node.id.containsIgnoreCase("arpeggiat");
            const bool isChord = node.id.containsIgnoreCase("chord") && !isParsimonious;
            const bool isClock = node.id.containsIgnoreCase("clock");
            const bool isLua = CanvasGraphHelper::isLuaScriptNodeId(node.id);
            const bool isBuddyBpm = node.id.startsWithIgnoreCase("buddy-bpm");
            const bool isBuddySteps = node.id.startsWithIgnoreCase("buddy-steps");
            const bool isBuddyChord = node.id.startsWithIgnoreCase("buddy-chord");
            const bool isBuddyMath = node.id.startsWithIgnoreCase("buddy-math");
            const bool isBuddyInvert = node.id.startsWithIgnoreCase("buddy-invert");
            const bool isBuddyNumber = node.id.startsWithIgnoreCase("buddy-number");
            const juce::Colour chordGreen(0xFF34A853);

            if (CanvasGraphHelper::isVisualNodeId(node.id))
            {
                const bool isGen = node.id.startsWithIgnoreCase("vis-synth-gen");
                const bool isPal = node.id.startsWithIgnoreCase("vis-color-palette");
                const bool isMix = node.id.startsWithIgnoreCase("vis-layer-mixer");
                const bool hasVisIn = !node.id.startsWithIgnoreCase("vis-camera-in")
                    && !node.id.startsWithIgnoreCase("vis-folder-deck")
                    && !isGen && !isMix;
                const bool hasVisOut = node.id.startsWithIgnoreCase("vis-camera-in")
                    || node.id.startsWithIgnoreCase("vis-folder-deck")
                    || node.id.startsWithIgnoreCase("vis-isf-shader")
                    || node.id.startsWithIgnoreCase("vis-beat-pulse")
                    || isGen || isPal || isMix;
                const bool hasBeatSync = node.id.startsWithIgnoreCase("vis-isf-shader")
                    || node.id.startsWithIgnoreCase("vis-beat-pulse")
                    || isGen;
                if (isMix)
                {
                    pins.push_back({ node.id, "visual:in_a", false, false, MiMOLookAndFeel::familyVisual,
                                     { node.pos.x, node.pos.y + 52.0f }, { -1.0f, 0.0f },
                                     MiMOLookAndFeel::PinShapeType::VisualHexagon });
                    pins.push_back({ node.id, "visual:in_b", false, false, MiMOLookAndFeel::crayonCyan,
                                     { node.pos.x, node.pos.y + 92.0f }, { -1.0f, 0.0f },
                                     MiMOLookAndFeel::PinShapeType::VisualHexagon });
                }
                else if (hasVisIn)
                {
                    pins.push_back({ node.id, "visual:in", false, false, MiMOLookAndFeel::familyVisual,
                                     { node.pos.x, node.pos.y + 62.0f }, { -1.0f, 0.0f },
                                     MiMOLookAndFeel::PinShapeType::VisualHexagon });
                }
                if (hasBeatSync)
                {
                    pins.push_back({ node.id, "trigger:in", false, false, juce::Colour(0xFFFF7A18),
                                     { node.pos.x, node.pos.y + 102.0f }, { -1.0f, 0.0f },
                                     MiMOLookAndFeel::PinShapeType::TriggerDiamond });
                    pins.push_back({ node.id, "sync:bpm", false, false, MiMOLookAndFeel::crayonOchre,
                                     { node.pos.x, node.pos.y + 142.0f }, { -1.0f, 0.0f },
                                     MiMOLookAndFeel::PinShapeType::SyncSquare });
                }
                if (hasVisOut)
                {
                    pins.push_back({ node.id, "visual:out", true, false, MiMOLookAndFeel::familyVisual,
                                     { node.pos.x + node.size.x, node.pos.y + 62.0f }, { 1.0f, 0.0f },
                                     MiMOLookAndFeel::PinShapeType::VisualHexagon });
                }
            }
            else if (CanvasStage14Modules::isStage14ModuleId(node.id))
            {
                CanvasStage14Modules::collectPins(node, pins);
            }
            else if (isBuddyBpm)
            {
                pins.push_back({ node.id, "sync:bpm", true, false, MiMOLookAndFeel::crayonOchre,
                                 { node.pos.x + node.size.x, node.pos.y + 66.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::SyncSquare });
                pins.push_back({ node.id, "trigger:clock", true, false, juce::Colour(0xFFFF7A18),
                                 { node.pos.x + node.size.x, node.pos.y + 110.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::TriggerDiamond });
                pins.push_back({ node.id, "trigger:bar", true, false, juce::Colour(0xFFFF7A18),
                                 { node.pos.x + node.size.x, node.pos.y + 148.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::TriggerDiamond });
            }
            else if (isBuddySteps)
            {
                pins.push_back({ node.id, "sync:steps", true, false, MiMOLookAndFeel::crayonLilac,
                                 { node.pos.x + node.size.x, node.pos.y + 70.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::SyncSquare });
            }
            else if (isBuddyChord)
            {
                pins.push_back({ node.id, "sync:chord", true, false, chordGreen,
                                 { node.pos.x + node.size.x, node.pos.y + 70.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::SyncSquare });
            }
            else if (isBuddyMath)
            {
                int curOp = 0;
                for (const auto& p : node.directParams)
                    if (p.key == "op") { curOp = juce::jlimit(0, 15, juce::roundToInt(p.value)); break; }
                const int arity = dsp::BuddyMathNode::getInputArity(curOp);
                pins.push_back({ node.id, "mod:a", false, true, MiMOLookAndFeel::crayonCyan,
                                 { node.pos.x, node.pos.y + 104.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::ModulationTri });
                if (arity >= 2)
                {
                    pins.push_back({ node.id, "mod:b", false, true, MiMOLookAndFeel::crayonSage,
                                     { node.pos.x, node.pos.y + 134.0f }, { -1.0f, 0.0f },
                                     MiMOLookAndFeel::PinShapeType::ModulationTri });
                }
                if (arity >= 3)
                {
                    pins.push_back({ node.id, "mod:c", false, true, MiMOLookAndFeel::crayonPeach,
                                     { node.pos.x, node.pos.y + 164.0f }, { -1.0f, 0.0f },
                                     MiMOLookAndFeel::PinShapeType::ModulationTri });
                }
                pins.push_back({ node.id, "mod:out", true, true, MiMOLookAndFeel::crayonCyan,
                                 { node.pos.x + node.size.x, node.pos.y + 50.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::ModulationTri });
            }
            else if (isBuddyNumber)
            {
                pins.push_back({ node.id, "mod:out", true, true, MiMOLookAndFeel::crayonOchre,
                                 { node.pos.x + node.size.x, node.pos.y + 72.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::ModulationTri });
            }
            else if (node.id.startsWithIgnoreCase("buddy-style-director"))
            {
                const juce::Colour styleCol(0xFFE07A22);
                pins.push_back({ node.id, "mod:hand1", false, true, MiMOLookAndFeel::crayonCyan,
                                 { node.pos.x, node.pos.y + 84.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::ModulationTri });
                pins.push_back({ node.id, "mod:hand2", false, true, MiMOLookAndFeel::crayonSage,
                                 { node.pos.x, node.pos.y + 124.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::ModulationTri });
                pins.push_back({ node.id, "sync:style", true, false, styleCol,
                                 { node.pos.x + node.size.x, node.pos.y + 62.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::SyncSquare });
                pins.push_back({ node.id, "sync:bpm", true, false, MiMOLookAndFeel::crayonOchre,
                                 { node.pos.x + node.size.x, node.pos.y + 84.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::SyncSquare });
                pins.push_back({ node.id, "sync:steps", true, false, MiMOLookAndFeel::crayonLilac,
                                 { node.pos.x + node.size.x, node.pos.y + 106.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::SyncSquare });
                pins.push_back({ node.id, "sync:chord", true, false, chordGreen,
                                 { node.pos.x + node.size.x, node.pos.y + 128.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::SyncSquare });
                pins.push_back({ node.id, "mod:var", true, true, MiMOLookAndFeel::crayonCyan,
                                 { node.pos.x + node.size.x, node.pos.y + 150.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::ModulationTri });
                pins.push_back({ node.id, "mod:energy", true, true, MiMOLookAndFeel::crayonSage,
                                 { node.pos.x + node.size.x, node.pos.y + 172.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::ModulationTri });
            }
            else if (node.id.startsWithIgnoreCase("buddy-drummer"))
            {
                const juce::Colour styleCol(0xFFE07A22);
                pins.push_back({ node.id, "sync:style", false, false, styleCol,
                                 { node.pos.x, node.pos.y + 44.0f }, { -1.0f, 0.0f }, MiMOLookAndFeel::PinShapeType::SyncSquare });
                pins.push_back({ node.id, "sync:bpm", false, false, MiMOLookAndFeel::crayonOchre,
                                 { node.pos.x, node.pos.y + 72.0f }, { -1.0f, 0.0f }, MiMOLookAndFeel::PinShapeType::SyncSquare });
                pins.push_back({ node.id, "trigger:in", false, false, juce::Colour(0xFFFF7A18),
                                 { node.pos.x, node.pos.y + 100.0f }, { -1.0f, 0.0f }, MiMOLookAndFeel::PinShapeType::TriggerDiamond });

                pins.push_back({ node.id, "midi:out", true, false, MiMOLookAndFeel::crayonLilac,
                                 { node.pos.x + node.size.x, node.pos.y + 42.0f }, { 1.0f, 0.0f }, MiMOLookAndFeel::PinShapeType::MidiPentagon });
                pins.push_back({ node.id, "trigger:kick", true, false, juce::Colour(0xFFFF7A18),
                                 { node.pos.x + node.size.x, node.pos.y + 68.0f }, { 1.0f, 0.0f }, MiMOLookAndFeel::PinShapeType::TriggerDiamond });
                pins.push_back({ node.id, "trigger:snare", true, false, juce::Colour(0xFFFF7A18),
                                 { node.pos.x + node.size.x, node.pos.y + 92.0f }, { 1.0f, 0.0f }, MiMOLookAndFeel::PinShapeType::TriggerDiamond });
                pins.push_back({ node.id, "trigger:clap", true, false, juce::Colour(0xFFFF7A18),
                                 { node.pos.x + node.size.x, node.pos.y + 116.0f }, { 1.0f, 0.0f }, MiMOLookAndFeel::PinShapeType::TriggerDiamond });
                pins.push_back({ node.id, "trigger:hat", true, false, juce::Colour(0xFFFF7A18),
                                 { node.pos.x + node.size.x, node.pos.y + 140.0f }, { 1.0f, 0.0f }, MiMOLookAndFeel::PinShapeType::TriggerDiamond });
                pins.push_back({ node.id, "trigger:perc", true, false, juce::Colour(0xFFFF7A18),
                                 { node.pos.x + node.size.x, node.pos.y + 164.0f }, { 1.0f, 0.0f }, MiMOLookAndFeel::PinShapeType::TriggerDiamond });
            }
            else if (node.id.startsWithIgnoreCase("buddy-bass"))
            {
                const juce::Colour styleCol(0xFFE07A22);
                pins.push_back({ node.id, "sync:style", false, false, styleCol,
                                 { node.pos.x, node.pos.y + 44.0f }, { -1.0f, 0.0f }, MiMOLookAndFeel::PinShapeType::SyncSquare });
                pins.push_back({ node.id, "sync:chord", false, false, chordGreen,
                                 { node.pos.x, node.pos.y + 72.0f }, { -1.0f, 0.0f }, MiMOLookAndFeel::PinShapeType::SyncSquare });
                pins.push_back({ node.id, "sync:bpm", false, false, MiMOLookAndFeel::crayonOchre,
                                 { node.pos.x, node.pos.y + 100.0f }, { -1.0f, 0.0f }, MiMOLookAndFeel::PinShapeType::SyncSquare });
                pins.push_back({ node.id, "trigger:kick", false, false, juce::Colour(0xFFFF7A18),
                                 { node.pos.x, node.pos.y + 128.0f }, { -1.0f, 0.0f }, MiMOLookAndFeel::PinShapeType::TriggerDiamond });

                pins.push_back({ node.id, "midi:out", true, false, MiMOLookAndFeel::crayonLilac,
                                 { node.pos.x + node.size.x, node.pos.y + 52.0f }, { 1.0f, 0.0f }, MiMOLookAndFeel::PinShapeType::MidiPentagon });
                pins.push_back({ node.id, "trigger:out", true, false, juce::Colour(0xFFFF7A18),
                                 { node.pos.x + node.size.x, node.pos.y + 84.0f }, { 1.0f, 0.0f }, MiMOLookAndFeel::PinShapeType::TriggerDiamond });
                pins.push_back({ node.id, "mod:pitch", true, true, MiMOLookAndFeel::crayonCyan,
                                 { node.pos.x + node.size.x, node.pos.y + 116.0f }, { 1.0f, 0.0f }, MiMOLookAndFeel::PinShapeType::ModulationTri });
            }
            else if (node.id.startsWithIgnoreCase("buddy-piano")
                     || node.id.startsWithIgnoreCase("buddy-guitar")
                     || node.id.startsWithIgnoreCase("buddy-melody"))
            {
                const juce::Colour styleCol(0xFFE07A22);
                pins.push_back({ node.id, "sync:style", false, false, styleCol,
                                 { node.pos.x, node.pos.y + 44.0f }, { -1.0f, 0.0f }, MiMOLookAndFeel::PinShapeType::SyncSquare });
                pins.push_back({ node.id, "sync:chord", false, false, chordGreen,
                                 { node.pos.x, node.pos.y + 72.0f }, { -1.0f, 0.0f }, MiMOLookAndFeel::PinShapeType::SyncSquare });
                pins.push_back({ node.id, "sync:bpm", false, false, MiMOLookAndFeel::crayonOchre,
                                 { node.pos.x, node.pos.y + 100.0f }, { -1.0f, 0.0f }, MiMOLookAndFeel::PinShapeType::SyncSquare });
                pins.push_back({ node.id, "trigger:in", false, false, juce::Colour(0xFFFF7A18),
                                 { node.pos.x, node.pos.y + 128.0f }, { -1.0f, 0.0f }, MiMOLookAndFeel::PinShapeType::TriggerDiamond });

                pins.push_back({ node.id, "midi:out", true, false, MiMOLookAndFeel::crayonLilac,
                                 { node.pos.x + node.size.x, node.pos.y + 52.0f }, { 1.0f, 0.0f }, MiMOLookAndFeel::PinShapeType::MidiPentagon });
                if (node.id.startsWithIgnoreCase("buddy-piano"))
                {
                    pins.push_back({ node.id, "sync:chord", true, false, chordGreen,
                                     { node.pos.x + node.size.x, node.pos.y + 84.0f }, { 1.0f, 0.0f }, MiMOLookAndFeel::PinShapeType::SyncSquare });
                }
                else if (node.id.startsWithIgnoreCase("buddy-melody"))
                {
                    pins.push_back({ node.id, "trigger:out", true, false, juce::Colour(0xFFFF7A18),
                                     { node.pos.x + node.size.x, node.pos.y + 84.0f }, { 1.0f, 0.0f }, MiMOLookAndFeel::PinShapeType::TriggerDiamond });
                    pins.push_back({ node.id, "mod:pitch", true, true, MiMOLookAndFeel::crayonCyan,
                                     { node.pos.x + node.size.x, node.pos.y + 116.0f }, { 1.0f, 0.0f }, MiMOLookAndFeel::PinShapeType::ModulationTri });
                }
            }
            else if (isBuddyInvert)
            {
                // Ingresso: Segnale CV da invertire
                pins.push_back({ node.id, "mod:in", false, true, MiMOLookAndFeel::crayonPeach,
                                 { node.pos.x, node.pos.y + 70.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::ModulationTri });
                // Uscita: Segnale Invertito
                pins.push_back({ node.id, "mod:out", true, true, MiMOLookAndFeel::crayonPeach,
                                 { node.pos.x + node.size.x, node.pos.y + 70.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::ModulationTri });
            }
            else if (node.id.startsWithIgnoreCase("buddy-euclidean"))
            {
                pins.push_back({ node.id, "trigger:in", false, false, juce::Colour(0xFFFF7A18),
                                 { node.pos.x, node.pos.y + 32.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::TriggerDiamond });
                pins.push_back({ node.id, "sync:bpm", false, false, MiMOLookAndFeel::crayonOchre,
                                 { node.pos.x, node.pos.y + 66.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::SyncSquare });
                pins.push_back({ node.id, "sync:steps", false, false, MiMOLookAndFeel::crayonLilac,
                                 { node.pos.x, node.pos.y + 100.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::SyncSquare });
                pins.push_back({ node.id, "trigger:out", true, false, juce::Colour(0xFFFF7A18),
                                 { node.pos.x + node.size.x, node.pos.y + 66.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::TriggerDiamond });
            }
            else if (node.id.startsWithIgnoreCase("util-trig-button"))
            {
                pins.push_back({ node.id, "trigger:out", true, false, juce::Colour(0xFFFF7A18),
                                 { node.pos.x + node.size.x, node.pos.y + 46.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::TriggerDiamond });
                pins.push_back({ node.id, "mod:gate", true, false, MiMOLookAndFeel::crayonCyan,
                                 { node.pos.x + node.size.x, node.pos.y + 84.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::ModulationTri });
            }
            else if (node.id.startsWithIgnoreCase("buddy-vocal-sketch"))
            {
                pins.push_back({ node.id, "audio:in", false, false, MiMOLookAndFeel::fountainInk,
                                 { node.pos.x, node.pos.y + 66.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::AudioCircle });
                pins.push_back({ node.id, "sync:bpm", false, false, MiMOLookAndFeel::crayonOchre,
                                 { node.pos.x, node.pos.y + 106.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::SyncSquare });
                pins.push_back({ node.id, "midi:out", true, false, MiMOLookAndFeel::crayonLilac,
                                 { node.pos.x + node.size.x, node.pos.y + 52.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::MidiPentagon });
                pins.push_back({ node.id, "trigger:kick", true, false, juce::Colour(0xFFFF7A18),
                                 { node.pos.x + node.size.x, node.pos.y + 84.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::TriggerDiamond });
                pins.push_back({ node.id, "trigger:snare", true, false, juce::Colour(0xFFFF7A18),
                                 { node.pos.x + node.size.x, node.pos.y + 114.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::TriggerDiamond });
                pins.push_back({ node.id, "trigger:hat", true, false, juce::Colour(0xFFFF7A18),
                                 { node.pos.x + node.size.x, node.pos.y + 144.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::TriggerDiamond });
                pins.push_back({ node.id, "trigger:clap", true, false, juce::Colour(0xFFFF7A18),
                                 { node.pos.x + node.size.x, node.pos.y + 174.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::TriggerDiamond });
                pins.push_back({ node.id, "trigger:perc", true, false, juce::Colour(0xFFFF7A18),
                                 { node.pos.x + node.size.x, node.pos.y + 204.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::TriggerDiamond });
                pins.push_back({ node.id, "sync:chord", true, false, juce::Colour(0xFF34A853),
                                 { node.pos.x + node.size.x, node.pos.y + 236.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::SyncSquare });
            }
            else if (node.id.startsWithIgnoreCase("util-trig-router"))
            {
                pins.push_back({ node.id, "trigger:in", false, false, juce::Colour(0xFFFF7A18),
                                 { node.pos.x, node.pos.y + 66.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::TriggerDiamond });
                for (int o = 0; o < 4; ++o)
                {
                    pins.push_back({ node.id, "trigger:" + juce::String(o + 1), true, false, juce::Colour(0xFFFF7A18),
                                     { node.pos.x + node.size.x, node.pos.y + 42.0f + static_cast<float>(o) * 28.0f }, { 1.0f, 0.0f },
                                     MiMOLookAndFeel::PinShapeType::TriggerDiamond });
                }
            }
            else 
            if (isGrids)
            {
                pins.push_back({ node.id, "trigger:in", false, false, juce::Colour(0xFFFF7A18),
                                 { node.pos.x, node.pos.y + 28.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::TriggerDiamond });
                pins.push_back({ node.id, "sync:bpm", false, false, MiMOLookAndFeel::crayonOchre,
                                 { node.pos.x, node.pos.y + 56.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::SyncSquare });
                pins.push_back({ node.id, "sync:steps", false, false, MiMOLookAndFeel::crayonLilac,
                                 { node.pos.x, node.pos.y + 84.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::SyncSquare });
                pins.push_back({ node.id, "sync:chord", false, false, chordGreen,
                                 { node.pos.x, node.pos.y + 112.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::SyncSquare });
                pins.push_back({ node.id, "audio:out", true, false, MiMOLookAndFeel::fountainInk,
                                 { node.pos.x + node.size.x, node.pos.y + 24.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::AudioCircle });
                pins.push_back({ node.id, "trigger:kick", true, false, juce::Colour(0xFFFF7A18),
                                 { node.pos.x + node.size.x, node.pos.y + 54.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::TriggerDiamond });
                pins.push_back({ node.id, "trigger:snare", true, false, juce::Colour(0xFFFF7A18),
                                 { node.pos.x + node.size.x, node.pos.y + 84.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::TriggerDiamond });
                pins.push_back({ node.id, "trigger:hat", true, false, juce::Colour(0xFFFF7A18),
                                 { node.pos.x + node.size.x, node.pos.y + 114.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::TriggerDiamond });
                pins.push_back({ node.id, "mod:accent", true, true, MiMOLookAndFeel::crayonCyan,
                                 { node.pos.x + node.size.x, node.pos.y + 144.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::ModulationTri });
            }
            else if (isMarbles || isStochas)
            {
                pins.push_back({ node.id, "trigger:in", false, false, juce::Colour(0xFFFF7A18),
                                 { node.pos.x, node.pos.y + 28.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::TriggerDiamond });
                pins.push_back({ node.id, "sync:bpm", false, false, MiMOLookAndFeel::crayonOchre,
                                 { node.pos.x, node.pos.y + 56.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::SyncSquare });
                pins.push_back({ node.id, "sync:steps", false, false, MiMOLookAndFeel::crayonLilac,
                                 { node.pos.x, node.pos.y + 84.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::SyncSquare });
                pins.push_back({ node.id, "sync:chord", false, false, chordGreen,
                                 { node.pos.x, node.pos.y + 112.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::SyncSquare });
                pins.push_back({ node.id, "audio:out", true, false, MiMOLookAndFeel::fountainInk,
                                 { node.pos.x + node.size.x, node.pos.y + 24.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::AudioCircle });
                pins.push_back({ node.id, "midi:out", true, false, MiMOLookAndFeel::crayonLilac,
                                 { node.pos.x + node.size.x, node.pos.y + 54.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::MidiPentagon });
                pins.push_back({ node.id, "trigger:out", true, false, juce::Colour(0xFFFF7A18),
                                 { node.pos.x + node.size.x, node.pos.y + 84.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::TriggerDiamond });
                pins.push_back({ node.id, "cv:pitch", true, true, MiMOLookAndFeel::crayonCyan,
                                 { node.pos.x + node.size.x, node.pos.y + 114.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::ModulationTri });
                pins.push_back({ node.id, "mod:gate", true, true, MiMOLookAndFeel::crayonSage,
                                 { node.pos.x + node.size.x, node.pos.y + 144.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::ModulationTri });
            }
            else if (isParsimonious)
            {
                pins.push_back({ node.id, "sync:bpm", false, false, MiMOLookAndFeel::crayonOchre,
                                 { node.pos.x, node.pos.y + 56.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::SyncSquare });
                pins.push_back({ node.id, "sync:steps", false, false, MiMOLookAndFeel::crayonLilac,
                                 { node.pos.x, node.pos.y + 84.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::SyncSquare });
                pins.push_back({ node.id, "sync:chord", false, false, chordGreen,
                                 { node.pos.x, node.pos.y + 112.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::SyncSquare });
                pins.push_back({ node.id, "trigger:in", false, false, juce::Colour(0xFFFF7A18),
                                 { node.pos.x, node.pos.y + 28.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::TriggerDiamond });
                pins.push_back({ node.id, "audio:out", true, false, MiMOLookAndFeel::fountainInk,
                                 { node.pos.x + node.size.x, node.pos.y + 24.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::AudioCircle });
                pins.push_back({ node.id, "midi:out", true, false, MiMOLookAndFeel::crayonLilac,
                                 { node.pos.x + node.size.x, node.pos.y + 54.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::MidiPentagon });
                pins.push_back({ node.id, "trigger:out", true, false, juce::Colour(0xFFFF7A18),
                                 { node.pos.x + node.size.x, node.pos.y + 84.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::TriggerDiamond });
                pins.push_back({ node.id, "mod:chord", true, true, MiMOLookAndFeel::crayonLilac,
                                 { node.pos.x + node.size.x, node.pos.y + 114.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::ModulationTri });
                pins.push_back({ node.id, "sync:chord", true, false, chordGreen,
                                 { node.pos.x + node.size.x, node.pos.y + 142.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::SyncSquare });
            }
            else if (isScale)
            {
                pins.push_back({ node.id, "mod:in", false, true, MiMOLookAndFeel::crayonMint,
                                 { node.pos.x, node.pos.y + 32.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::ModulationTri });
                pins.push_back({ node.id, "midi:in", false, false, MiMOLookAndFeel::crayonLilac,
                                 { node.pos.x, node.pos.y + 62.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::MidiPentagon });
                pins.push_back({ node.id, "sync:chord", false, false, chordGreen,
                                 { node.pos.x, node.pos.y + 92.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::SyncSquare });
                pins.push_back({ node.id, "mod:out", true, true, MiMOLookAndFeel::crayonMint,
                                 { node.pos.x + node.size.x, node.pos.y + 32.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::ModulationTri });
                pins.push_back({ node.id, "midi:out", true, false, MiMOLookAndFeel::crayonLilac,
                                 { node.pos.x + node.size.x, node.pos.y + 62.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::MidiPentagon });
            }
            else if (isFollower)
            {
                pins.push_back({ node.id, "audio:in", false, false, MiMOLookAndFeel::fountainInk,
                                 { node.pos.x, node.pos.y + 28.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::AudioCircle });
                pins.push_back({ node.id, "mod:out", true, true, MiMOLookAndFeel::crayonOchre,
                                 { node.pos.x + node.size.x, node.pos.y + 36.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::ModulationTri });
            }
            else if (isLooper)
            {
                pins.push_back({ node.id, "sync:bpm", false, false, MiMOLookAndFeel::crayonOchre,
                                 { node.pos.x, node.pos.y + 88.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::SyncSquare });
                pins.push_back({ node.id, "audio:in", false, false, MiMOLookAndFeel::fountainInk,
                                 { node.pos.x, node.pos.y + 28.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::AudioCircle });
                pins.push_back({ node.id, "trigger:in", false, false, juce::Colour(0xFFFF7A18),
                                 { node.pos.x, node.pos.y + 58.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::TriggerDiamond });
                pins.push_back({ node.id, "audio:out", true, false, MiMOLookAndFeel::fountainInk,
                                 { node.pos.x + node.size.x, node.pos.y + 28.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::AudioCircle });
            }
            else if (isCircleSeq)
            {
                pins.push_back({ node.id, "sync:bpm", false, false, MiMOLookAndFeel::crayonOchre,
                                 { node.pos.x, node.pos.y + 56.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::SyncSquare });
                pins.push_back({ node.id, "sync:steps", false, false, MiMOLookAndFeel::crayonLilac,
                                 { node.pos.x, node.pos.y + 84.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::SyncSquare });
                pins.push_back({ node.id, "trigger:in", false, false, juce::Colour(0xFFFF7A18),
                                 { node.pos.x, node.pos.y + 28.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::TriggerDiamond });
                const int numRings = juce::jlimit(1, 8, node.circleRingCount);
                for (int r = 0; r < numRings; ++r)
                {
                    const float py = node.pos.y + 54.0f + static_cast<float>(r) * 48.0f + 27.0f;
                    pins.push_back({ node.id, "trigger:ring" + juce::String(r + 1), true, false,
                                     juce::Colour(0xFFFF7A18), { node.pos.x + node.size.x, py },
                                     { 1.0f, 0.0f }, MiMOLookAndFeel::PinShapeType::TriggerDiamond });
                }
            }
            else if (isDrumGrid)
            {
                pins.push_back({ node.id, "sync:bpm", false, false, MiMOLookAndFeel::crayonOchre,
                                 { node.pos.x, node.pos.y + 56.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::SyncSquare });
                pins.push_back({ node.id, "sync:steps", false, false, MiMOLookAndFeel::crayonLilac,
                                 { node.pos.x, node.pos.y + 84.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::SyncSquare });
                pins.push_back({ node.id, "trigger:in", false, false, juce::Colour(0xFFFF7A18),
                                 { node.pos.x, node.pos.y + 28.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::TriggerDiamond });
                pins.push_back({ node.id, "mod:var", false, true, MiMOLookAndFeel::crayonCyan,
                                 { node.pos.x, node.pos.y + 112.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::ModulationTri });
                pins.push_back({ node.id, "mod:swing", false, true, MiMOLookAndFeel::crayonSage,
                                 { node.pos.x, node.pos.y + 140.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::ModulationTri });
                static const char* trkPinIds[] = { "trigger:kick", "trigger:snare", "trigger:clap", "trigger:hat" };
                for (int t = 0; t < 4; ++t)
                {
                    pins.push_back({ node.id, trkPinIds[t], true, false, juce::Colour(0xFFFF7A18),
                                     { node.pos.x + node.size.x, node.pos.y + 72.0f + static_cast<float>(t) * 28.0f },
                                     { 1.0f, 0.0f }, MiMOLookAndFeel::PinShapeType::TriggerDiamond });
                }
            }
            else if (isLua)
            {
                pins.push_back({ node.id, "midi:in", false, false, MiMOLookAndFeel::crayonLilac,
                                 { node.pos.x, node.pos.y + 32.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::MidiPentagon });
                pins.push_back({ node.id, "trigger:in", false, false, juce::Colour(0xFFFF7A18),
                                 { node.pos.x, node.pos.y + 62.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::TriggerDiamond });
                pins.push_back({ node.id, "trigger:reset", false, false, juce::Colour(0xFFFF7A18),
                                 { node.pos.x, node.pos.y + 92.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::TriggerDiamond });
                pins.push_back({ node.id, "sync:bpm", false, false, MiMOLookAndFeel::crayonOchre,
                                 { node.pos.x, node.pos.y + 122.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::SyncSquare });

                pins.push_back({ node.id, "midi:out", true, false, MiMOLookAndFeel::crayonLilac,
                                 { node.pos.x + node.size.x, node.pos.y + 32.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::MidiPentagon });
                pins.push_back({ node.id, "trigger:out", true, false, juce::Colour(0xFFFF7A18),
                                 { node.pos.x + node.size.x, node.pos.y + 62.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::TriggerDiamond });
                pins.push_back({ node.id, "trigger:accent", true, false, juce::Colour(0xFFFF7A18),
                                 { node.pos.x + node.size.x, node.pos.y + 92.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::TriggerDiamond });
                pins.push_back({ node.id, "mod:out", true, true, MiMOLookAndFeel::crayonMint.darker(0.30f),
                                 { node.pos.x + node.size.x, node.pos.y + 122.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::ModulationTri });
            }
            else if (node.id.startsWithIgnoreCase("util-midi-player"))
            {
                pins.push_back({ node.id, "sync:bpm", false, false, MiMOLookAndFeel::crayonOchre,
                                 { node.pos.x, node.pos.y + 56.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::SyncSquare });
                pins.push_back({ node.id, "midi:out", true, false, MiMOLookAndFeel::crayonLilac,
                                 { node.pos.x + node.size.x, node.pos.y + 42.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::MidiPentagon });
                pins.push_back({ node.id, "trigger:out", true, false, juce::Colour(0xFFFF7A18),
                                 { node.pos.x + node.size.x, node.pos.y + 76.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::TriggerDiamond });
                pins.push_back({ node.id, "mod:out", true, true, MiMOLookAndFeel::crayonCyan,
                                 { node.pos.x + node.size.x, node.pos.y + 110.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::ModulationTri });
            }
            else if (isPianoRoll)
            {
                pins.push_back({ node.id, "sync:bpm", false, false, MiMOLookAndFeel::crayonOchre,
                                 { node.pos.x, node.pos.y + 56.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::SyncSquare });
                pins.push_back({ node.id, "sync:steps", false, false, MiMOLookAndFeel::crayonLilac,
                                 { node.pos.x, node.pos.y + 84.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::SyncSquare });
                pins.push_back({ node.id, "sync:chord", false, false, chordGreen,
                                 { node.pos.x, node.pos.y + 112.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::SyncSquare });
                pins.push_back({ node.id, "trigger:in", false, false, juce::Colour(0xFFFF7A18),
                                 { node.pos.x, node.pos.y + 28.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::TriggerDiamond });
                pins.push_back({ node.id, "midi:out", true, false, MiMOLookAndFeel::crayonLilac,
                                 { node.pos.x + node.size.x, node.pos.y + 62.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::MidiPentagon });
                pins.push_back({ node.id, "trigger:out", true, false, juce::Colour(0xFFFF7A18),
                                 { node.pos.x + node.size.x, node.pos.y + 98.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::TriggerDiamond });
                pins.push_back({ node.id, "cv:pitch", true, true, MiMOLookAndFeel::crayonCyan,
                                 { node.pos.x + node.size.x, node.pos.y + 134.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::ModulationTri });
                pins.push_back({ node.id, "mod:gate", true, true, MiMOLookAndFeel::crayonSage,
                                 { node.pos.x + node.size.x, node.pos.y + 170.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::ModulationTri });
            }
            else if (isSeq || isArp)
            {
                float ly = node.pos.y + 28.0f;
                if (isArp)
                {
                    pins.push_back({ node.id, "midi:in", false, false, MiMOLookAndFeel::crayonLilac,
                                     { node.pos.x, ly }, { -1.0f, 0.0f },
                                     MiMOLookAndFeel::PinShapeType::MidiPentagon });
                    ly += 28.0f;
                }
                pins.push_back({ node.id, "trigger:in", false, false, juce::Colour(0xFFFF7A18),
                                 { node.pos.x, ly }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::TriggerDiamond });
                ly += 28.0f;
                pins.push_back({ node.id, "sync:bpm", false, false, MiMOLookAndFeel::crayonOchre,
                                 { node.pos.x, ly }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::SyncSquare });
                ly += 28.0f;
                pins.push_back({ node.id, "sync:steps", false, false, MiMOLookAndFeel::crayonLilac,
                                 { node.pos.x, ly }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::SyncSquare });
                ly += 28.0f;
                pins.push_back({ node.id, "sync:chord", false, false, chordGreen,
                                 { node.pos.x, ly }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::SyncSquare });

                pins.push_back({ node.id, "midi:out", true, false, MiMOLookAndFeel::crayonLilac,
                                 { node.pos.x + node.size.x, node.pos.y + 28.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::MidiPentagon });
                pins.push_back({ node.id, "trigger:out", true, false, juce::Colour(0xFFFF7A18),
                                 { node.pos.x + node.size.x, node.pos.y + 58.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::TriggerDiamond });
                pins.push_back({ node.id, isSeq ? "cv:pitch" : "mod:out", true, true, node.crayonColour,
                                 { node.pos.x + node.size.x, node.pos.y + 88.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::ModulationTri });
                if (isSeq)
                {
                    pins.push_back({ node.id, "mod:vel", true, true, MiMOLookAndFeel::crayonPeach,
                                     { node.pos.x + node.size.x, node.pos.y + 118.0f }, { 1.0f, 0.0f },
                                     MiMOLookAndFeel::PinShapeType::ModulationTri });
                    pins.push_back({ node.id, "mod:gate", true, true, MiMOLookAndFeel::crayonSage,
                                     { node.pos.x + node.size.x, node.pos.y + 148.0f }, { 1.0f, 0.0f },
                                     MiMOLookAndFeel::PinShapeType::ModulationTri });
                }
            }
            else if (isChord)
            {
                pins.push_back({ node.id, "midi:in", false, false, MiMOLookAndFeel::crayonLilac,
                                 { node.pos.x, node.pos.y + 28.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::MidiPentagon });
                pins.push_back({ node.id, "trigger:in", false, false, juce::Colour(0xFFFF7A18),
                                 { node.pos.x, node.pos.y + 56.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::TriggerDiamond });
                pins.push_back({ node.id, "sync:bpm", false, false, MiMOLookAndFeel::crayonOchre,
                                 { node.pos.x, node.pos.y + 84.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::SyncSquare });
                pins.push_back({ node.id, "sync:steps", false, false, MiMOLookAndFeel::crayonLilac,
                                 { node.pos.x, node.pos.y + 112.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::SyncSquare });
                pins.push_back({ node.id, "sync:chord", false, false, chordGreen,
                                 { node.pos.x, node.pos.y + 140.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::SyncSquare });
                pins.push_back({ node.id, "audio:out", true, false, MiMOLookAndFeel::fountainInk,
                                 { node.pos.x + node.size.x, node.pos.y + 24.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::AudioCircle });
                pins.push_back({ node.id, "midi:out", true, false, MiMOLookAndFeel::crayonLilac,
                                 { node.pos.x + node.size.x, node.pos.y + 54.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::MidiPentagon });
                pins.push_back({ node.id, "mod:out", true, true, MiMOLookAndFeel::crayonLilac,
                                 { node.pos.x + node.size.x, node.pos.y + 84.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::ModulationTri });
            }
            else if (isClock)
            {
                pins.push_back({ node.id, "sync:bpm", false, false, MiMOLookAndFeel::crayonOchre,
                                 { node.pos.x, node.pos.y + 56.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::SyncSquare });
                pins.push_back({ node.id, "trigger:in", false, false, juce::Colour(0xFFFF7A18),
                                 { node.pos.x, node.pos.y + 28.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::TriggerDiamond });
                pins.push_back({ node.id, "trigger:out", true, false, juce::Colour(0xFFFF7A18),
                                 { node.pos.x + node.size.x, node.pos.y + 28.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::TriggerDiamond });
                pins.push_back({ node.id, "mod:out", true, true, MiMOLookAndFeel::crayonSage,
                                 { node.pos.x + node.size.x, node.pos.y + 58.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::ModulationTri });
            }
            else if (isLfo)
            {
                pins.push_back({ node.id, "sync:bpm", false, false, MiMOLookAndFeel::crayonOchre,
                                 { node.pos.x, node.pos.y + 28.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::SyncSquare });
                pins.push_back({ node.id, "mod:out", true, true, juce::Colour(0xFFFF9840),
                                 { node.pos.x + node.size.x, node.pos.y + 38.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::ModulationTri });
                pins.push_back({ node.id, "trigger:out", true, false, juce::Colour(0xFFFF7A18),
                                 { node.pos.x + node.size.x, node.pos.y + 72.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::TriggerDiamond });
            }
            else
            {
                const bool isFullDrumKit = (node.id.startsWithIgnoreCase("ins-drum") ||
                                           node.id.startsWithIgnoreCase("ins-cat-12") ||
                                           (node.id.containsIgnoreCase("drum") && !node.id.startsWithIgnoreCase("drum-voice-")));
                if (isFullDrumKit)
                {
                    // Presa Strumento (Ciliegia) + 5 Pin Jack TRIG Arancio + Ingresso MIDI IN (Pentagono Lilla)
                    pins.push_back({ node.id, "inst:in", false, false, MiMOLookAndFeel::crayonCherry,
                                     { node.pos.x, node.pos.y + 18.0f }, { -1.0f, 0.0f },
                                     MiMOLookAndFeel::PinShapeType::AudioCircle });
                    static const char* drumPinIds[5] = { "trigger:kick", "trigger:snare", "trigger:clap", "trigger:hat", "trigger:tom" };
                    for (int d = 0; d < 5; ++d)
                    {
                        pins.push_back({ node.id, drumPinIds[d], false, false, juce::Colour(0xFFFF7A18),
                                         { node.pos.x, node.pos.y + 42.0f + static_cast<float>(d) * 24.0f },
                                         { -1.0f, 0.0f }, MiMOLookAndFeel::PinShapeType::TriggerDiamond });
                    }
                    pins.push_back({ node.id, "midi:in", false, false, MiMOLookAndFeel::crayonLilac,
                                     { node.pos.x, node.pos.y + 166.0f }, { -1.0f, 0.0f },
                                     MiMOLookAndFeel::PinShapeType::MidiPentagon });
                    if (!node.hasHardwareInstLink)
                    {
                        pins.push_back({ node.id, "audio:out", true, false, MiMOLookAndFeel::fountainInk,
                                         { node.pos.x + node.size.x, node.pos.y + 24.0f }, { 1.0f, 0.0f },
                                         MiMOLookAndFeel::PinShapeType::AudioCircle });
                    }
                }
                else if (node.id.startsWithIgnoreCase("ins-pad-rack"))
                {
                    pins.push_back({ node.id, "inst:in", false, false, MiMOLookAndFeel::crayonCherry,
                                     { node.pos.x, node.pos.y + 18.0f }, { -1.0f, 0.0f },
                                     MiMOLookAndFeel::PinShapeType::AudioCircle });
                    const int padCnt = (node.samplerSliceCount >= 8) ? 8 : 4;
                    for (int p = 0; p < padCnt; ++p)
                    {
                        pins.push_back({ node.id, "trigger:pad" + juce::String(p + 1), false, false, juce::Colour(0xFFFF7A18),
                                         { node.pos.x, node.pos.y + 44.0f + static_cast<float>(p) * 20.0f },
                                         { -1.0f, 0.0f }, MiMOLookAndFeel::PinShapeType::TriggerDiamond });
                    }
                    pins.push_back({ node.id, "midi:in", false, false, MiMOLookAndFeel::crayonLilac,
                                     { node.pos.x, node.pos.y + 216.0f }, { -1.0f, 0.0f },
                                     MiMOLookAndFeel::PinShapeType::MidiPentagon });
                    if (!node.hasHardwareInstLink)
                    {
                        pins.push_back({ node.id, "audio:out", true, false, MiMOLookAndFeel::fountainInk,
                                         { node.pos.x + node.size.x, node.pos.y + 24.0f }, { 1.0f, 0.0f },
                                         MiMOLookAndFeel::PinShapeType::AudioCircle });
                    }
                }
                else
                {
                    // Presa Strumento (Ciliegia) sopra a TRIG (Rombo Arancio) e MIDI IN (Pentagono Lilla)
                    pins.push_back({ node.id, "inst:in", false, false, MiMOLookAndFeel::crayonCherry,
                                     { node.pos.x, node.pos.y + 24.0f }, { -1.0f, 0.0f },
                                     MiMOLookAndFeel::PinShapeType::AudioCircle });
                    pins.push_back({ node.id, "trigger:in", false, false, juce::Colour(0xFFFF7A18),
                                     { node.pos.x, node.pos.y + 52.0f }, { -1.0f, 0.0f },
                                     MiMOLookAndFeel::PinShapeType::TriggerDiamond });
                    pins.push_back({ node.id, "midi:in", false, false, MiMOLookAndFeel::crayonLilac,
                                     { node.pos.x, node.pos.y + 80.0f }, { -1.0f, 0.0f },
                                     MiMOLookAndFeel::PinShapeType::MidiPentagon });
                    if (node.id.startsWithIgnoreCase("ins-aeolian-harp")
                        || node.id.startsWithIgnoreCase("ins-wind-hybrid"))
                    {
                        pins.push_back({ node.id, "sync:chord", false, false, juce::Colour(0xFF34A853),
                                         { node.pos.x, node.pos.y + 108.0f }, { -1.0f, 0.0f },
                                         MiMOLookAndFeel::PinShapeType::SyncSquare });
                    }
                    if (!node.hasHardwareInstLink)
                    {
                        pins.push_back({ node.id, "audio:out", true, false, MiMOLookAndFeel::fountainInk,
                                         { node.pos.x + node.size.x, node.pos.y + 24.0f }, { 1.0f, 0.0f },
                                         MiMOLookAndFeel::PinShapeType::AudioCircle });
                    }
                }
            }
        }
        else if (node.type == NodeType::SongMixer)
        {
            const int numChannels = static_cast<int>(node.mixerChannels.size());
            const float chW = 86.0f;
            // Ingresso dedicato per MiMO Core sul bordo sinistro
            pins.push_back({ node.id, "audio:mimo", false, false,
                             MiMOLookAndFeel::fountainInk,
                             { node.pos.x, node.pos.y + 80.0f },
                             { -1.0f, 0.0f }, MiMOLookAndFeel::PinShapeType::AudioCircle });

            int openIdx = 1;
            for (int i = 0; i < numChannels; ++i)
            {
                const auto& ch = node.mixerChannels[static_cast<size_t>(i)];
                if (ch.isAutoMimo) continue;

                const juce::String pinId = ch.inputPinId.isNotEmpty()
                                             ? ch.inputPinId
                                             : ("audio:ch" + juce::String(openIdx));
                openIdx++;
                const float cx = node.pos.x + 10.0f + static_cast<float>(i) * (chW + 6.0f);
                pins.push_back({ node.id, pinId, false, false,
                                 MiMOLookAndFeel::fountainInk, { cx + chW * 0.5f, node.pos.y + node.size.y },
                                 { 0.0f, 1.0f }, MiMOLookAndFeel::PinShapeType::AudioCircle });
            }
            pins.push_back({ node.id, "audio:out", true, false,
                             MiMOLookAndFeel::fountainInk,
                             { node.pos.x + node.size.x, node.pos.y + node.size.y * 0.5f },
                             { 1.0f, 0.0f }, MiMOLookAndFeel::PinShapeType::AudioCircle });
        }
        else if (node.type == NodeType::MasterOut)
        {
            pins.push_back({ node.id, "audio:in", false, false, MiMOLookAndFeel::fountainInk,
                             { node.pos.x, node.pos.y + 32.0f }, { -1.0f, 0.0f },
                             MiMOLookAndFeel::PinShapeType::AudioCircle });
        }
    }

    // Pin di ingresso modulazione per ciascuna manopola esposta (Ciano Input V4)
    for (const auto& kh : collectCanvasKnobs(nodes))
    {
        for (const auto& n : nodes)
        {
            if (n.id == kh.nodeId)
            {
                const juce::String pinId = "param:" + kh.blockId + "." + kh.paramKey;
                const juce::Colour pinCol = MiMOLookAndFeel::familyInput;

                if (kh.blockId == "mixer")
                {
                    // Sul Mixer le manopole sono impilate in verticale: posiziona il triangolo di modulazione a sinistra di ogni manopola
                    pins.push_back({ kh.nodeId, pinId, false, true, pinCol,
                                     { kh.worldBounds.getX() + 2.0f, kh.worldBounds.getCentreY() },
                                     { -1.0f, 0.0f }, MiMOLookAndFeel::PinShapeType::ModulationTri });
                }
                else
                {
                    pins.push_back({ kh.nodeId, pinId, false, true, pinCol,
                                     { kh.worldBounds.getCentreX(), n.pos.y + n.size.y },
                                     { 0.0f, 1.0f }, MiMOLookAndFeel::PinShapeType::ModulationTri });
                }
                break;
            }
        }
    }

    return pins;
}

juce::Point<float> CanvasGeometry::getPinWorldPos(const std::vector<CanvasNode>& nodes, const juce::String& nodeId, const juce::String& pinId)
{
    for (const auto& p : collectAllPins(nodes))
        if (p.nodeId == nodeId && p.pinId == pinId)
            return p.worldPos;
    return {};
}

juce::Point<float> CanvasGeometry::getPinNormal(const std::vector<CanvasNode>& nodes, const juce::String& nodeId, const juce::String& pinId)
{
    for (const auto& p : collectAllPins(nodes))
        if (p.nodeId == nodeId && p.pinId == pinId)
            return p.normal;
    return { 0.0f, 0.0f };
}

juce::String CanvasGeometry::findHwModuleAt(const std::vector<CanvasNode>& nodes, juce::Point<float> worldPt)
{
    for (const auto& n : nodes)
        if (n.type == NodeType::HardwareModule)
            if (juce::Rectangle<float>(n.pos.x, n.pos.y, n.size.x, n.size.y).contains(worldPt))
                return n.id;
    return {};
}

juce::String CanvasGeometry::findAudioCableNear(const std::vector<CanvasCable>& cables, const std::vector<CanvasNode>& nodes,
                                                juce::Point<float> worldPt, float maxDist)
{
    float closestDist = maxDist;
    juce::String closestId;
    const auto allPins = collectAllPins(nodes);

    auto findPinInfo = [&allPins](const juce::String& nId, const juce::String& pId,
                                  juce::Point<float>& outPos, juce::Point<float>& outNorm) -> bool
    {
        for (const auto& p : allPins)
        {
            if (p.nodeId == nId && p.pinId == pId)
            {
                outPos = p.worldPos;
                outNorm = p.normal;
                return true;
            }
        }
        return false;
    };

    for (const auto& c : cables)
    {
        juce::Point<float> p1, p2, n1, n2;
        if (!findPinInfo(c.sourceNodeId, c.sourcePinId, p1, n1)
            || !findPinInfo(c.targetNodeId, c.targetPinId, p2, n2))
            continue;

        const auto allPins_check = true; (void)allPins_check;
        if (c.isWirelessBus)
        {
            const juce::Point<float> dir1 = (n1.getDistanceFromOrigin() > 0.1f) ? n1 : juce::Point<float>(1.0f, 0.0f);
            const juce::Point<float> dir2 = (n2.getDistanceFromOrigin() > 0.1f) ? n2 : juce::Point<float>(-1.0f, 0.0f);
            const juce::Rectangle<float> b1(p1.x + dir1.x * 48.0f - 42.0f, p1.y + dir1.y * 20.0f - 10.0f, 84.0f, 20.0f);
            const juce::Rectangle<float> b2(p2.x + dir2.x * 48.0f - 42.0f, p2.y + dir2.y * 20.0f - 10.0f, 84.0f, 20.0f);
            if (b1.expanded(4.0f).contains(worldPt) || b2.expanded(4.0f).contains(worldPt))
                return c.id;
            continue;
        }

        const float dist = std::max(40.0f, p1.getDistanceFrom(p2) * 0.45f);
        const auto cp1 = p1 + n1 * dist;
        const auto cp2 = p2 + n2 * dist;

        constexpr int kSteps = 16;
        juce::Point<float> prev = p1;
        for (int s = 1; s <= kSteps; ++s)
        {
            const float t = static_cast<float>(s) / static_cast<float>(kSteps);
            const float u = 1.0f - t;
            const juce::Point<float> cur = p1 * (u * u * u)
                                         + cp1 * (3.0f * u * u * t)
                                         + cp2 * (3.0f * u * t * t)
                                         + p2 * (t * t * t);

            const float dx = cur.x - prev.x;
            const float dy = cur.y - prev.y;
            const float lenSq = dx * dx + dy * dy;
            const float segT = (lenSq > 0.001f)
                ? juce::jlimit(0.0f, 1.0f, ((worldPt.x - prev.x) * dx + (worldPt.y - prev.y) * dy) / lenSq)
                : 0.0f;
            const float d = worldPt.getDistanceFrom(prev + juce::Point<float>(dx * segT, dy * segT));
            if (d < closestDist)
            {
                closestDist = d;
                closestId = c.id;
            }
            prev = cur;
        }
    }
    return closestId;
}

// =============================================================================
// Helper interno per idratare nodi pilota .mimomod (V4.2.4)
// =============================================================================
namespace
{
bool applyMimoModIfRegistered(CanvasNode& node, const juce::String& catalogId)
{
    const auto opt = mimo::data::MimoModRegistry::instance().findById(catalogId);
    if (!opt.has_value())
        return false;

    const auto& manifest = *opt;
    node.mimoModId = manifest.id;
    node.showExpertParams = false;
    node.label = manifest.name;
    if (manifest.summary.isNotEmpty())
        node.subtitle = manifest.summary;
    if (node.crayonColour.isTransparent())
        node.crayonColour = MiMOLookAndFeel::familyColour(manifest.family);
    node.directParams.clear();
    for (const auto& ps : manifest.parameters)
    {
        KnobParam kp;
        kp.key = ps.key;
        kp.label = ps.label;
        kp.minVal = ps.minVal;
        kp.maxVal = ps.maxVal;
        kp.value = ps.defaultVal;
        kp.defaultVal = ps.defaultVal;
        kp.unit = ps.unit;
        kp.isExposed = true;
        node.directParams.push_back(std::move(kp));
    }
    node.size = AutoModuleRenderer::computeCardSize(manifest, false);
    return true;
}
} // namespace

// =============================================================================
// CanvasGraphHelper
// =============================================================================
CanvasNode CanvasGraphHelper::createFxNodeFromCatalog(const CatalogItem& fx, juce::Point<float> worldPos, int uniqueSeed, bool isVertical)
{
    CanvasNode node;
    node.id = fx.id + "-" + juce::String(uniqueSeed);
    node.type = NodeType::NestedEffect;
    node.label = fx.name;
    node.subtitle = fx.category.isNotEmpty() ? (fx.category + " - " + fx.hint) : "Effetto Modulare V2";
    node.pos = worldPos;
    node.targetPos = worldPos;
    node.isAnimatingPos = false;
    node.isVerticalFlow = isVertical;
    node.crayonColour = fx.colour;
    node.directParams.clear();
    for (const auto& blk : fx.templateBlocks)
    {
        for (auto p : blk.params)
        {
            p.isExposed = true;
            node.directParams.push_back(p);
        }
    }
    node.innerBlocks.clear();
    node.originalBlocks.clear();
    if (isVst3NodeId(fx.id))
    {
        node.vst3PluginId = fx.vst3PluginId;
        node.vst3PluginPath = fx.vst3PluginPath;
        node.vst3MacroCount = 4;
        node.directParams = {
            { "vol",    "Volume",  0.0f, 1.5f, 1.0f, 1.0f, "",  true },
            { "mix",    "Mix",     0.0f, 1.0f, 1.0f, 1.0f, "",  true },
            { "macro1", "Macro 1", 0.0f, 1.0f, 0.5f, 0.5f, "",  true },
            { "macro2", "Macro 2", 0.0f, 1.0f, 0.5f, 0.5f, "",  true },
            { "macro3", "Macro 3", 0.0f, 1.0f, 0.5f, 0.5f, "",  true },
            { "macro4", "Macro 4", 0.0f, 1.0f, 0.5f, 0.5f, "",  true }
        };
        node.size = { 420.0f, 214.0f };
    }
    else if (fx.id.startsWithIgnoreCase("fx-ir-convolver"))
    {
        node.directParams = {
            { "vol",    "Volume", 0.0f, 1.5f, 1.0f, 1.0f, "", true },
            { "ir_idx", "IR",     0.0f, 1.0f, 0.0f, 0.0f, "", true },
            { "mix",    "Mix",    0.0f, 1.0f, 0.35f, 0.35f, "", true }
        };
        node.size = { 296.0f, 236.0f };
    }
    else if (fx.id.startsWithIgnoreCase("fx-compressor"))
    {
        node.size = { 306.0f, 206.0f };
    }
    else if (fx.id.startsWithIgnoreCase("fx-parametric-eq"))
    {
        node.directParams = {
            { "vol", "Volume", 0.0f, 150.0f, 100.0f, 100.0f, " %", true },
            { "mix", "Mix",    0.0f, 100.0f, 100.0f, 100.0f, " %", true }
        };
        node.size = { 416.0f, 294.0f };
    }
    else
    {
        const int numKnobs = std::max(1, static_cast<int>(node.directParams.size()));
        const float dynW = std::max(isVertical ? 245.0f : 265.0f, 24.0f + static_cast<float>(numKnobs) * 62.0f);
        node.size = { dynW, 195.0f };
        applyMimoModIfRegistered(node, fx.id);
    }
    node.isBypassed = false;
    node.peakLevel = 0.0f;
    return node;
}

CanvasNode CanvasGraphHelper::createInstrumentNodeFromCatalog(const CatalogItem& item, juce::Point<float> worldPos, int uniqueSeed)
{
    CanvasNode node;
    node.id = item.id + "-" + juce::String(uniqueSeed);

    if (item.id.startsWithIgnoreCase("hw-midi-keyboard"))
    {
        node.type = NodeType::HardwareModule;
        node.portBadge = "KBD";
        node.label = "Tastiera MIDI / PC";
        node.subtitle = "Tastiera PC + USB MIDI";
        node.pcKeyboardMode = true;
        node.pos = worldPos;
        node.targetPos = worldPos;
        node.size = { 324.0f, 188.0f };
        node.crayonColour = item.colour;
        node.hasInstrument = false;
        node.directParams = {
            { "note", "Nota MIDI", 0.0f, 127.0f, 48.0f, 48.0f, "", false },
            { "pitch_cv", "Pitch CV", 0.0f, 1.0f, 0.25f, 0.25f, "", false },
            { "vel", "Velocity", 0.0f, 1.0f, 0.85f, 0.85f, "", false }
        };
        return node;
    }
    if (item.id.startsWithIgnoreCase("hw-midi-controller"))
    {
        node.type = NodeType::HardwareModule;
        node.portBadge = "CTL";
        node.label = "Controller MIDI Macro";
        node.subtitle = "4 Fader Macro CV";
        node.pos = worldPos;
        node.targetPos = worldPos;
        node.size = { 275.0f, 165.0f };
        node.crayonColour = item.colour;
        node.hasInstrument = false;
        node.directParams = {
            { "cc1", "Macro CC 1", 0.0f, 1.0f, 0.5f, 0.5f, " %", true },
            { "cc2", "Macro CC 2", 0.0f, 1.0f, 0.5f, 0.5f, " %", true },
            { "cc3", "Macro CC 3", 0.0f, 1.0f, 0.5f, 0.5f, " %", true },
            { "cc4", "Macro CC 4", 0.0f, 1.0f, 0.5f, 0.5f, " %", true }
        };
        return node;
    }
    if (item.id.startsWithIgnoreCase("vis-camera-in"))
    {
        node.type = NodeType::InstrumentNode;
        node.label = item.name.isNotEmpty() ? item.name : "Camera / Video In";
        node.subtitle = "Visual & Luci";
        node.pos = worldPos;
        node.targetPos = worldPos;
        node.size = { 300.0f, 246.0f };
        node.crayonColour = MiMOLookAndFeel::familyVisual;
        node.hasInstrument = false;
        return node;
    }
    if (item.id.startsWithIgnoreCase("vis-folder-deck"))
    {
        node.type = NodeType::InstrumentNode;
        node.label = item.name.isNotEmpty() ? item.name : "Visual & Clip Folder Deck";
        node.subtitle = "Visual & Luci";
        node.pos = worldPos;
        node.targetPos = worldPos;
        node.size = { 300.0f, 246.0f };
        node.crayonColour = MiMOLookAndFeel::familyVisual;
        node.hasInstrument = false;
        node.directParams = {
            { "clip_idx", "Clip",  0.0f, 1.0f, 0.0f, 0.0f, "",  true },
            { "speed",    "Speed", 0.1f, 4.0f, 1.0f, 1.0f, "x", true }
        };
        return node;
    }
    if (item.id.startsWithIgnoreCase("vis-isf-shader"))
    {
        node.type = NodeType::InstrumentNode;
        node.label = item.name.isNotEmpty() ? item.name : "Shader ISF / GLSL";
        node.subtitle = "Visual & Luci";
        node.pos = worldPos;
        node.targetPos = worldPos;
        node.size = { 300.0f, 246.0f };
        node.crayonColour = MiMOLookAndFeel::familyVisual;
        node.hasInstrument = false;
        node.directParams = {
            { "intensity", "Intensita", 0.0f, 1.0f, 0.72f, 0.72f, "", true },
            { "speed",     "Speed",     0.1f, 4.0f, 1.00f, 1.00f, "x", true },
            { "hue_shift", "Hue Shift", 0.0f, 1.0f, 0.00f, 0.00f, "", true }
        };
        return node;
    }
    if (item.id.startsWithIgnoreCase("vis-beat-pulse"))
    {
        node.type = NodeType::InstrumentNode;
        node.label = item.name.isNotEmpty() ? item.name : "Visual Beat Pulse";
        node.subtitle = "Visual & Luci";
        node.pos = worldPos;
        node.targetPos = worldPos;
        node.size = { 300.0f, 246.0f };
        node.crayonColour = MiMOLookAndFeel::familyVisual;
        node.hasInstrument = false;
        node.visualAutoBeat = true;
        node.directParams = {
            { "intensity", "Intensita", 0.0f, 1.0f, 0.85f, 0.85f, "", true },
            { "decay",     "Decay",     0.02f, 0.25f, 0.08f, 0.08f, "", true },
            { "bpm",       "BPM Auto",  40.0f, 200.0f, 120.0f, 120.0f, "BPM", true }
        };
        return node;
    }
    if (item.id.startsWithIgnoreCase("vis-synth-gen"))
    {
        node.type = NodeType::InstrumentNode;
        node.label = item.name.isNotEmpty() ? item.name : "Generatore Scenico MiMO";
        node.subtitle = "Visual & Luci";
        node.pos = worldPos;
        node.targetPos = worldPos;
        node.size = { 296.0f, 246.0f };
        node.crayonColour = MiMOLookAndFeel::familyVisual;
        node.hasInstrument = false;
        node.directParams = {
            { "speed",  "Velocita", 0.1f, 3.0f,   1.0f,  1.0f,  "x",  true },
            { "energy", "Energia",  0.0f, 100.0f, 75.0f, 75.0f, " %", true },
            { "hue",    "Colore",   0.0f, 100.0f, 55.0f, 55.0f, " %", true }
        };
        return node;
    }
    if (item.id.startsWithIgnoreCase("vis-color-palette"))
    {
        node.type = NodeType::InstrumentNode;
        node.label = item.name.isNotEmpty() ? item.name : "Regia Colore & Atmosfera";
        node.subtitle = "Visual & Luci";
        node.pos = worldPos;
        node.targetPos = worldPos;
        node.size = { 296.0f, 246.0f };
        node.crayonColour = MiMOLookAndFeel::familyVisual;
        node.hasInstrument = false;
        node.directParams = {
            { "hue",    "Tinta",      -50.0f, 50.0f,  0.0f,   0.0f,   " %", true },
            { "sat",    "Saturaz.",    0.0f, 150.0f, 100.0f, 100.0f, " %", true },
            { "bright", "Luminos.",   20.0f, 150.0f, 100.0f, 100.0f, " %", true }
        };
        return node;
    }
    if (item.id.startsWithIgnoreCase("vis-layer-mixer"))
    {
        node.type = NodeType::InstrumentNode;
        node.label = item.name.isNotEmpty() ? item.name : "Video Mixer A/B & Blend";
        node.subtitle = "Visual & Luci";
        node.pos = worldPos;
        node.targetPos = worldPos;
        node.size = { 296.0f, 246.0f };
        node.crayonColour = MiMOLookAndFeel::familyVisual;
        node.hasInstrument = false;
        node.directParams = {
            { "crossfade", "Mix A/B",   0.0f, 100.0f,  50.0f,  50.0f, " %", true },
            { "opacity",   "Opacita",   0.0f, 100.0f, 100.0f, 100.0f, " %", true }
        };
        return node;
    }
    if (item.id.startsWithIgnoreCase("vis-stage-out"))
    {
        node.type = NodeType::InstrumentNode;
        node.label = item.name.isNotEmpty() ? item.name : "Stage Projector Out";
        node.subtitle = "Visual & Luci";
        node.pos = worldPos;
        node.targetPos = worldPos;
        node.size = { 300.0f, 246.0f };
        node.crayonColour = MiMOLookAndFeel::familyVisual;
        node.hasInstrument = false;
        return node;
    }
    if (item.id.startsWithIgnoreCase("vis-wled-out"))
    {
        node.type = NodeType::InstrumentNode;
        node.label = item.name.isNotEmpty() ? item.name : "WLED Wi-Fi LED";
        node.subtitle = "Visual & Luci";
        node.pos = worldPos;
        node.targetPos = worldPos;
        node.size = { 300.0f, 246.0f };
        node.crayonColour = MiMOLookAndFeel::familyVisual;
        node.hasInstrument = false;
        node.visualTargetIp = "192.168.4.1";
        node.directParams = {
            { "brightness", "Luminosita", 0.0f, 1.0f, 0.85f, 0.85f, "", true },
            { "speed",      "Velocita",   0.1f, 4.0f, 1.00f, 1.00f, "x", true }
        };
        return node;
    }
    if (item.id.startsWithIgnoreCase("vis-artnet-out"))
    {
        node.type = NodeType::InstrumentNode;
        node.label = item.name.isNotEmpty() ? item.name : "Art-Net / DMX Out";
        node.subtitle = "Visual & Luci";
        node.pos = worldPos;
        node.targetPos = worldPos;
        node.size = { 300.0f, 246.0f };
        node.crayonColour = MiMOLookAndFeel::familyVisual;
        node.hasInstrument = false;
        node.visualTargetIp = "255.255.255.255";
        node.directParams = {
            { "dimmer", "Dimmer", 0.0f, 1.0f, 0.90f, 0.90f, "", true },
            { "strobe", "Strobo", 0.0f, 1.0f, 0.00f, 0.00f, "", true }
        };
        return node;
    }
    if (item.id.startsWithIgnoreCase("util-midi-player"))
    {
        node.type = NodeType::InstrumentNode;
        node.label = item.name.isNotEmpty() ? item.name : "MIDI Groove & Chord Player";
        node.subtitle = "Tempo & Buddy";
        node.pos = worldPos;
        node.targetPos = worldPos;
        node.size = { 296.0f, 236.0f };
        node.crayonColour = item.colour.isTransparent() ? MiMOLookAndFeel::familyTempo : item.colour;
        node.hasInstrument = false;
        node.directParams = {
            { "pattern_idx", "Pattern", 0.0f, 1.0f, 0.0f, 0.0f, "", true },
            { "bpm",         "BPM",    30.0f, 300.0f, 120.0f, 120.0f, " BPM", true }
        };
        return node;
    }
    if (item.id.startsWithIgnoreCase("ins-wind-theremin"))
    {
        node.type = NodeType::InstrumentNode;
        node.label = item.name.isNotEmpty() ? item.name : "Windscape 3D";
        node.subtitle = "Eolo & Vento";
        node.instrumentName = node.label;
        node.instrumentEngine = "MiMO Eolo";
        node.pos = worldPos;
        node.targetPos = worldPos;
        node.size = { 312.0f, 268.0f };
        node.crayonColour = item.colour.isTransparent() ? juce::Colour(0xFF4BA3C7) : item.colour;
        node.hasInstrument = true;
        node.directParams = {
            { "vol",    "Volume",   0.0f, 1.5f,   1.0f,  1.0f,  "",   true },
            { "breeze", "Brezza",   0.0f, 100.0f, 35.0f, 35.0f, " %", true },
            { "gust",   "Raffiche", 0.0f, 100.0f, 68.0f, 68.0f, " %", true },
            { "birds",  "Uccelli",  0.0f, 100.0f, 70.0f, 70.0f, " %", true },
            { "space",  "Spazio",   0.0f, 100.0f, 80.0f, 80.0f, " %", true }
        };
        return node;
    }

    if (item.id.startsWithIgnoreCase("ins-aeolian-harp"))
    {
        node.type = NodeType::InstrumentNode;
        node.label = item.name.isNotEmpty() ? item.name : "Arpa Eolica";
        node.subtitle = "Eolo & Vento";
        node.instrumentName = node.label;
        node.instrumentEngine = "MiMO Eolo";
        node.pos = worldPos;
        node.targetPos = worldPos;
        node.size = { 312.0f, 268.0f };
        node.crayonColour = item.colour.isTransparent() ? juce::Colour(0xFF42B8A6) : item.colour;
        node.hasInstrument = true;
        node.directParams = {
            { "vol",       "Volume",    0.0f, 1.5f,   1.0f,  1.0f,  "",   true },
            { "breeze",    "Soffio",    0.0f, 100.0f, 42.0f, 42.0f, " %", true },
            { "harmonics", "Armonici",  0.0f, 100.0f, 58.0f, 58.0f, " %", true },
            { "sustain",   "Risonanza", 0.0f, 100.0f, 72.0f, 72.0f, " %", true },
            { "space",     "Spazio",    0.0f, 100.0f, 78.0f, 78.0f, " %", true }
        };
        return node;
    }

    if (item.id.startsWithIgnoreCase("ins-wind-hybrid"))
    {
        node.type = NodeType::InstrumentNode;
        node.label = item.name.isNotEmpty() ? item.name : "Eolo Hybrid";
        node.subtitle = "Eolo & Vento";
        node.instrumentName = node.label;
        node.instrumentEngine = "MiMO Eolo";
        node.pos = worldPos;
        node.targetPos = worldPos;
        node.size = { 312.0f, 268.0f };
        node.crayonColour = item.colour.isTransparent() ? juce::Colour(0xFF6B8CE8) : item.colour;
        node.hasInstrument = true;
        node.directParams = {
            { "vol",    "Volume",     0.0f, 1.5f,   1.0f,  1.0f,  "",   true },
            { "morph",  "Natura/Mus", 0.0f, 100.0f, 50.0f, 50.0f, " %", true },
            { "breeze", "Brezza",     0.0f, 100.0f, 38.0f, 38.0f, " %", true },
            { "gust",   "Raffiche",   0.0f, 100.0f, 62.0f, 62.0f, " %", true },
            { "space",  "Spazio",     0.0f, 100.0f, 80.0f, 80.0f, " %", true }
        };
        return node;
    }
    if (item.id.startsWithIgnoreCase("ins-wavetable-synth"))
    {
        node.type = NodeType::InstrumentNode;
        node.label = item.name.isNotEmpty() ? item.name : "Wavetable Morph Synth";
        node.subtitle = "Sampler & Audio";
        node.instrumentName = node.label;
        node.instrumentEngine = "MiMO Wavetable";
        node.pos = worldPos;
        node.targetPos = worldPos;
        node.size = { 296.0f, 236.0f };
        node.crayonColour = item.colour.isTransparent() ? MiMOLookAndFeel::crayonPeach : item.colour;
        node.hasInstrument = true;
        node.directParams = {
            { "vol",    "Volume", 0.0f, 1.5f, 1.0f, 1.0f, "",    true },
            { "morph",  "Morph",  0.0f, 1.0f, 0.25f, 0.25f, "",  true },
            { "cutoff", "Cutoff", 120.0f, 12000.0f, 6500.0f, 6500.0f, " Hz", true },
            { "decay",  "Decay",  0.04f, 4.0f, 0.9f, 0.9f, " s", true }
        };
        return node;
    }
    if (item.id.startsWithIgnoreCase("ins-pad-rack"))
    {
        node.type = NodeType::InstrumentNode;
        node.label = item.name.isNotEmpty() ? item.name : "Sample Pad Rack";
        node.subtitle = "Sampler & Audio";
        node.instrumentName = node.label;
        node.instrumentEngine = "MiMO Pad Rack";
        node.pos = worldPos;
        node.targetPos = worldPos;
        node.size = { 304.0f, 248.0f };
        node.crayonColour = item.colour.isTransparent() ? MiMOLookAndFeel::crayonCherry : item.colour;
        node.hasInstrument = true;
        node.samplerSliceCount = 4;
        return node;
    }
    if (item.id.startsWithIgnoreCase("ins-beat-slicer"))
    {
        node.type = NodeType::InstrumentNode;
        node.label = item.name.isNotEmpty() ? item.name : "Beat Slicer";
        node.subtitle = "Sampler & Audio";
        node.instrumentName = node.label;
        node.instrumentEngine = "MiMO Beat Slicer";
        node.pos = worldPos;
        node.targetPos = worldPos;
        node.size = { 296.0f, 242.0f };
        node.crayonColour = item.colour.isTransparent() ? MiMOLookAndFeel::crayonPeach : item.colour;
        node.hasInstrument = true;
        node.samplerSliceCount = 8;
        node.directParams = {
            { "vol",       "Volume", 0.0f, 1.5f, 1.0f, 1.0f, "",    true },
            { "slice_idx", "Slice",  0.0f, 1.0f, 0.0f, 0.0f, "",    true },
            { "pitch",     "Pitch", -12.0f, 12.0f, 0.0f, 0.0f, " st", true }
        };
        return node;
    }
    if (item.id.startsWithIgnoreCase("ins-granular-cloud"))
    {
        node.type = NodeType::InstrumentNode;
        node.label = item.name.isNotEmpty() ? item.name : "Granular Cloud";
        node.subtitle = "Sampler & Audio";
        node.instrumentName = node.label;
        node.instrumentEngine = "MiMO Granular";
        node.pos = worldPos;
        node.targetPos = worldPos;
        node.size = { 304.0f, 246.0f };
        node.crayonColour = item.colour.isTransparent() ? MiMOLookAndFeel::crayonCherry : item.colour;
        node.hasInstrument = true;
        node.directParams = {
            { "vol",        "Volume",    0.0f, 1.5f, 1.0f, 1.0f, "", true },
            { "pos",        "Posizione", 0.0f, 1.0f, 0.35f, 0.35f, "", true },
            { "density",    "Densita",   0.0f, 1.0f, 0.55f, 0.55f, "", true },
            { "grain_size", "Grano",     0.0f, 1.0f, 0.40f, 0.40f, "", true }
        };
        return node;
    }
    if (item.id.startsWithIgnoreCase("ins-folder-sampler"))
    {
        node.type = NodeType::InstrumentNode;
        node.label = item.name.isNotEmpty() ? item.name : "Folder Sampler";
        node.subtitle = "Sampler & Audio";
        node.instrumentName = node.label;
        node.instrumentEngine = "MiMO Folder Sampler";
        node.pos = worldPos;
        node.targetPos = worldPos;
        node.size = { 304.0f, 256.0f };
        node.crayonColour = item.colour.isTransparent() ? MiMOLookAndFeel::crayonCherry : item.colour;
        node.hasInstrument = true;
        node.directParams = {
            { "vol",        "Volume", 0.0f, 1.5f, 1.0f, 1.0f, "",    true },
            { "sample_idx", "Sample", 0.0f, 1.0f, 0.0f, 0.0f, "",    true },
            { "pitch",      "Pitch", -24.0f, 24.0f, 0.0f, 0.0f, " st", true },
            { "decay",      "Decay",  0.03f, 4.5f, 0.8f, 0.8f, " s",  true }
        };
        return node;
    }
    if (item.id.startsWithIgnoreCase("ins-single-sampler"))
    {
        node.type = NodeType::InstrumentNode;
        node.label = item.name.isNotEmpty() ? item.name : "Single Sampler";
        node.subtitle = "Sampler & Audio";
        node.instrumentName = node.label;
        node.instrumentEngine = "MiMO Sampler";
        node.pos = worldPos;
        node.targetPos = worldPos;
        node.size = { 296.0f, 246.0f };
        node.crayonColour = item.colour.isTransparent() ? MiMOLookAndFeel::crayonPeach : item.colour;
        node.hasInstrument = true;
        node.directParams = {
            { "vol",   "Volume", 0.0f, 1.5f, 1.0f, 1.0f, "",    true },
            { "pitch", "Pitch", -24.0f, 24.0f, 0.0f, 0.0f, " st", true },
            { "decay", "Decay",  0.03f, 4.5f, 0.8f, 0.8f, " s",  true },
            { "start", "Start",  0.0f, 0.95f, 0.0f, 0.0f, "",    true },
            { "end",   "End",    0.05f, 1.0f, 1.0f, 1.0f, "",    true }
        };
        return node;
    }
    if (item.id.startsWithIgnoreCase("inst-vocal-track"))
    {
        node.type = NodeType::InstrumentNode;
        node.label = item.name.isNotEmpty() ? item.name : "Vocal & Audio Track";
        node.subtitle = "Sampler & Audio";
        node.instrumentName = node.label;
        node.instrumentEngine = "MiMO Vocal Track";
        node.pos = worldPos;
        node.targetPos = worldPos;
        node.size = { 330.0f, 204.0f };
        node.crayonColour = item.colour.isTransparent() ? MiMOLookAndFeel::familyInstrument : item.colour;
        node.hasInstrument = true;
        return node;
    }
    if (item.id.startsWithIgnoreCase("buddy-bpm"))
    {
        node.type = NodeType::InstrumentNode;
        node.label = item.name;
        node.subtitle = "Master BPM & Clock Sync";
        node.pos = worldPos;
        node.targetPos = worldPos;
        node.size = { 260.0f, 160.0f };
        node.crayonColour = item.colour;
        node.hasInstrument = false;
        node.directParams = {
            { "bpm", "BPM", 30.0f, 300.0f, 120.0f, 120.0f, " BPM", true }
        };
        return node;
    }
    if (item.id.startsWithIgnoreCase("buddy-steps"))
    {
        node.type = NodeType::InstrumentNode;
        node.label = item.name;
        node.subtitle = "Master Steps Controller";
        node.pos = worldPos;
        node.targetPos = worldPos;
        node.size = { 260.0f, 160.0f };
        node.crayonColour = item.colour;
        node.hasInstrument = false;
        node.directParams = {
            { "steps", "STEPS", 1.0f, 64.0f, 16.0f, 16.0f, " STEPS", false }
        };
        return node;
    }
    if (item.id.startsWithIgnoreCase("buddy-chord"))
    {
        node.type = NodeType::InstrumentNode;
        node.label = item.name;
        node.subtitle = "Master Chord & Key Sync";
        node.pos = worldPos;
        node.targetPos = worldPos;
        node.size = { 260.0f, 160.0f };
        node.crayonColour = item.colour;
        node.hasInstrument = false;
        node.directParams = {
            { "root", "NOTA", 0.0f, 11.0f, 0.0f, 0.0f, "", true },
            { "type", "TIPO", 0.0f, 7.0f, 0.0f, 0.0f, "", false }
        };
        return node;
    }
    if (item.id.startsWithIgnoreCase("buddy-math"))
    {
        node.type = NodeType::InstrumentNode;
        node.label = item.name;
        node.subtitle = "Blender CV Math";
        node.pos = worldPos;
        node.targetPos = worldPos;
        node.size = { 216.0f, 168.0f };
        node.crayonColour = item.colour;
        node.hasInstrument = false;
        node.directParams = {
            { "op",    "MODO",  0.0f, 15.0f, 0.0f, 0.0f, "", false },
            { "a",     "VAL A", 0.0f, 1.0f,  0.5f, 0.5f, "", true },
            { "b",     "VAL B", 0.0f, 1.0f,  0.5f, 0.5f, "", true },
            { "c",     "VAL C", 0.0f, 1.0f,  0.0f, 0.0f, "", true },
            { "clamp", "CLAMP", 0.0f, 1.0f,  1.0f, 1.0f, "", false }
        };
        return node;
    }
    if (item.id.startsWithIgnoreCase("buddy-invert"))
    {
        node.type = NodeType::InstrumentNode;
        node.label = item.name;
        node.subtitle = "Invertitore Rapido Polarita";
        node.pos = worldPos;
        node.targetPos = worldPos;
        node.size = { 240.0f, 150.0f };
        node.crayonColour = item.colour;
        node.hasInstrument = false;
        node.directParams = {
            { "mode", "MODO", 0.0f, 1.0f, 0.0f, 0.0f, "", false }
        };
        return node;
    }
    if (item.id.startsWithIgnoreCase("buddy-number"))
    {
        node.type = NodeType::InstrumentNode;
        node.label = item.name;
        node.subtitle = "Macro & Value CV Hub";
        node.pos = worldPos;
        node.targetPos = worldPos;
        node.size = { 248.0f, 162.0f };
        node.crayonColour = item.colour;
        node.hasInstrument = false;
        node.directParams = {
            { "val", "MACRO", 0.0f, 1.0f, 0.5f, 0.5f, "", true }
        };
        return node;
    }
    if (item.id.startsWithIgnoreCase("buddy-style-director"))
    {
        node.type = NodeType::InstrumentNode;
        node.label = item.name;
        node.subtitle = "Band Buddy & Stile 2.0";
        node.pos = worldPos;
        node.targetPos = worldPos;
        node.size = { 350.0f, 284.0f };
        node.crayonColour = item.colour;
        node.hasInstrument = false;
        node.directParams = {
            { "style",   "Stile",   0.0f, 9.0f, 0.0f, 0.0f, "", false },
            { "root",    "Tonica",  0.0f, 11.0f, 0.0f, 0.0f, "", true },
            { "min_lim", "Min Lim", 0.0f, 0.9f, 0.15f, 0.15f, "", true },
            { "max_lim", "Max Lim", 0.1f, 1.0f, 0.85f, 0.85f, "", true }
        };
        return node;
    }
    if (item.id.startsWithIgnoreCase("buddy-drummer"))
    {
        node.type = NodeType::InstrumentNode;
        node.label = item.name;
        node.subtitle = "Band Buddy & Stile";
        node.pos = worldPos;
        node.targetPos = worldPos;
        node.size = { 348.0f, 294.0f };
        node.crayonColour = item.colour;
        node.hasInstrument = false;
        node.directParams = {
            { "complexity", "Compl.",  0.0f, 100.0f, 45.0f, 45.0f, " %", true },
            { "energy",     "Energia", 0.0f, 100.0f, 65.0f, 65.0f, " %", true },
            { "fill_mode",  "Fill",    0.0f, 3.0f,   1.0f,  1.0f,  "",   false },
            { "swing",      "Swing",   0.0f, 45.0f,  8.0f,  8.0f,  " %", true },
            { "perc",       "Perc.",   0.0f, 100.0f, 42.0f, 42.0f, " %", true }
        };
        return node;
    }
    if (item.id.startsWithIgnoreCase("buddy-bass"))
    {
        node.type = NodeType::InstrumentNode;
        node.label = item.name;
        node.subtitle = "Band Buddy & Stile";
        node.pos = worldPos;
        node.targetPos = worldPos;
        node.size = { 348.0f, 294.0f };
        node.crayonColour = item.colour;
        node.hasInstrument = false;
        node.directParams = {
            { "line_style", "Linea",     0.0f, 6.0f,   0.0f,  0.0f,  "",   false },
            { "kick_lock",  "Kick-Lock", 0.0f, 100.0f, 70.0f, 70.0f, " %", true },
            { "density",    "Densita",   0.0f, 100.0f, 55.0f, 55.0f, " %", true },
            { "approach",   "Approccio", 0.0f, 3.0f,   1.0f,  1.0f,  "",   false },
            { "octave",     "Ottava",    1.0f, 3.0f,   2.0f,  2.0f,  "",   false }
        };
        return node;
    }
    if (item.id.startsWithIgnoreCase("buddy-piano"))
    {
        node.type = NodeType::InstrumentNode;
        node.label = item.name;
        node.subtitle = "Band Buddy & Stile";
        node.pos = worldPos;
        node.targetPos = worldPos;
        node.size = { 348.0f, 294.0f };
        node.crayonColour = item.colour;
        node.hasInstrument = false;
        node.directParams = {
            { "comping",    "Comping",  0.0f, 6.0f,   1.0f,  1.0f,  "",   false },
            { "voicing",    "Voicing",  0.0f, 5.0f,   1.0f,  1.0f,  "",   false },
            { "voice_lead", "Fluidita", 0.0f, 100.0f, 80.0f, 80.0f, " %", true },
            { "strum",      "Strum",    0.0f, 100.0f, 25.0f, 25.0f, " %", true },
            { "octave",     "Ottava",   2.0f, 5.0f,   3.0f,  3.0f,  "",   false }
        };
        return node;
    }
    if (item.id.startsWithIgnoreCase("buddy-guitar"))
    {
        node.type = NodeType::InstrumentNode;
        node.label = item.name;
        node.subtitle = "Band Buddy & Stile";
        node.pos = worldPos;
        node.targetPos = worldPos;
        node.size = { 348.0f, 294.0f };
        node.crayonColour = item.colour;
        node.hasInstrument = false;
        node.directParams = {
            { "technique", "Tecnica",   0.0f, 5.0f,   0.0f,  0.0f,  "",   false },
            { "voicing",   "Voicing",   0.0f, 4.0f,   0.0f,  0.0f,  "",   false },
            { "strum_spd", "Pennata",   0.0f, 100.0f, 45.0f, 45.0f, " %", true },
            { "palm_mute", "Palm Mute", 0.0f, 100.0f, 15.0f, 15.0f, " %", true },
            { "humanize",  "Umano",     0.0f, 100.0f, 30.0f, 30.0f, " %", true }
        };
        return node;
    }
    if (item.id.startsWithIgnoreCase("buddy-melody"))
    {
        node.type = NodeType::InstrumentNode;
        node.label = item.name;
        node.subtitle = "Band Buddy & Stile";
        node.pos = worldPos;
        node.targetPos = worldPos;
        node.size = { 348.0f, 294.0f };
        node.crayonColour = item.colour;
        node.hasInstrument = false;
        node.directParams = {
            { "contour", "Contorno", 0.0f, 4.0f,   0.0f,  0.0f,  "",   false },
            { "density", "Densita",  0.0f, 100.0f, 48.0f, 48.0f, " %", true },
            { "space",   "Respiro",  0.0f, 100.0f, 35.0f, 35.0f, " %", true },
            { "tension", "Tensione", 0.0f, 100.0f, 28.0f, 28.0f, " %", true },
            { "dejavu",  "Deja Vu",  0.0f, 100.0f, 72.0f, 72.0f, " %", true }
        };
        return node;
    }
    if (CanvasStage14Modules::isStage14ModuleId(item.id))
    {
        node.type = NodeType::InstrumentNode;
        node.label = item.name;
        node.subtitle = item.hint;
        node.pos = worldPos;
        node.targetPos = worldPos;
        node.crayonColour = item.colour;
        node.hasInstrument = false;
        node.instrumentEngine = item.engine;
        CanvasStage14Modules::initCreatedNode(item, node);
        return node;
    }
    if (item.id.startsWithIgnoreCase("node-song-mixer"))
    {
        node.type = NodeType::SongMixer;
        node.label = item.name.isNotEmpty() ? item.name : "Song Part Mixer";
        node.subtitle = "Arrangiamento Canzone & Sommatore";
        node.pos = worldPos;
        node.targetPos = worldPos;
        node.crayonColour = item.colour;
        node.hasInstrument = false;
        node.mixerChannels = {
            { "Part A (Intro)",   0.0f, 0.0f, 0.0f, 1.0f,  false, false, 0.0f },
            { "Part B (Verse)",   0.0f, 0.0f, 0.0f, 1.0f,  false, false, 0.0f },
            { "Part C (Chorus)",  0.0f, 0.0f, 0.0f, 0.95f, false, false, 0.0f },
            { "Part D (Drop)",    0.0f, 0.0f, 0.0f, 0.90f, false, false, 0.0f }
        };
        node.size = { 10.0f + 4.0f * 86.0f + 4.0f + 68.0f + 14.0f, 240.0f };
        node.directParams = {
            { "vol", "Master Vol", 0.0f, 1.5f, 1.0f, 1.0f, "", true }
        };
        return node;
    }
    if (item.id.startsWithIgnoreCase("node-submaster"))
    {
        node.type = NodeType::HardwareModule;
        node.portBadge = "SUB";
        node.label = "Sub-Master Canzone";
        node.subtitle = "Mixer Stereo di Sezione";
        node.pos = worldPos;
        node.targetPos = worldPos;
        node.size = { 230.0f, 180.0f };
        node.crayonColour = item.colour;
        node.hasInstrument = false;
        node.directParams = {
            { "vol", "Volume", 0.0f, 1.5f, 1.0f, 1.0f, "", true },
            { "pan", "Pan", -1.0f, 1.0f, 0.0f, 0.0f, "", true }
        };
        return node;
    }
    if (item.id.startsWithIgnoreCase("util-circle-sequencer"))
    {
        node.type = NodeType::InstrumentNode;
        node.label = item.name;
        node.subtitle = "4 Anelli Poliritmici Pro";
        node.pos = worldPos;
        node.targetPos = worldPos;
        node.size = { 368.0f, 294.0f };
        node.crayonColour = item.colour;
        node.hasInstrument = false;
        return node;
    }
    if (item.id.startsWithIgnoreCase("util-drum-grid-sequencer"))
    {
        node.type = NodeType::InstrumentNode;
        node.label = item.name;
        node.subtitle = "Poliritmia 4 Tracce Pro";
        node.pos = worldPos;
        node.targetPos = worldPos;
        node.size = { 430.0f, 268.0f };
        node.crayonColour = item.colour;
        node.hasInstrument = false;
        return node;
    }
    if (item.id.startsWithIgnoreCase("util-piano-roll"))
    {
        node.type = NodeType::InstrumentNode;
        node.label = item.name;
        node.subtitle = "Piano Roll Studio";
        node.pos = worldPos;
        node.targetPos = worldPos;
        node.size = { 430.0f, 276.0f };
        node.crayonColour = item.colour;
        node.hasInstrument = false;
        return node;
    }
    if (item.id.startsWithIgnoreCase("buddy-euclidean"))
    {
        node.type = NodeType::InstrumentNode;
        node.label = item.name;
        node.subtitle = "Generatore Euclideo";
        node.pos = worldPos;
        node.targetPos = worldPos;
        node.size = { 320.0f, 228.0f };
        node.crayonColour = item.colour;
        node.hasInstrument = false;
        node.directParams = {
            { "pulses", "Impulsi", 0.0f, 32.0f, 5.0f, 5.0f, "", true },
            { "steps",  "Passi",   1.0f, 32.0f, 16.0f, 16.0f, "", true },
            { "rot",    "Rotaz.",  0.0f, 31.0f, 0.0f, 0.0f, "", true }
        };
        return node;
    }
    if (item.id.startsWithIgnoreCase("util-trig-button"))
    {
        node.type = NodeType::InstrumentNode;
        node.label = item.name.isNotEmpty() ? item.name : "Tasto Trigger";
        node.subtitle = "Trigger & Gate Manuale";
        node.pos = worldPos;
        node.targetPos = worldPos;
        node.size = { 176.0f, 128.0f };
        node.crayonColour = item.colour;
        node.hasInstrument = false;
        return node;
    }
    if (item.id.startsWithIgnoreCase("buddy-vocal-sketch"))
    {
        node.type = NodeType::InstrumentNode;
        node.label = item.name;
        node.subtitle = "Canticchia & Esplodi Canzone";
        node.pos = worldPos;
        node.targetPos = worldPos;
        node.size = { 368.0f, 392.0f };
        node.crayonColour = item.colour;
        node.hasInstrument = false;
        return node;
    }
    if (item.id.startsWithIgnoreCase("util-trig-router"))
    {
        node.type = NodeType::InstrumentNode;
        node.label = item.name;
        node.subtitle = "Smistatore & Bernoulli";
        node.pos = worldPos;
        node.targetPos = worldPos;
        node.size = { 290.0f, 216.0f };
        node.crayonColour = item.colour;
        node.hasInstrument = false;
        node.directParams = {
            { "prob", "Probab.", 0.0f, 1.0f, 1.0f, 1.0f, "", true }
        };
        return node;
    }

    // Fase 7.3: Traccia Canzone / Pattern è un Modulo Hardware virtuale rinominabile e collegabile al Master / RockPi
    if (item.id.startsWithIgnoreCase("track-node"))
    {
        node.type = NodeType::HardwareModule;
        node.portBadge = "TRK";
        node.label = "Traccia Pattern " + juce::String(uniqueSeed);
        node.subtitle = "Sequencer 8-Step & Hub Strumenti";
        node.pos = worldPos;
        node.targetPos = worldPos;
        node.size = { 285.0f, 215.0f };
        node.crayonColour = item.colour;
        node.hasInstrument = true;
        node.instrumentName = item.name;
        node.instrumentEngine = item.engine;
        node.directParams = {
            { "vol",   "Volume", 0.0f, 1.5f, 1.0f, 1.0f, "",     true },
            { "bpm",   "BPM",    40.0f, 240.0f, 120.0f, 120.0f, "", true },
            { "swing", "Swing",  0.0f, 100.0f, 15.0f, 15.0f, " %", true }
        };
        return node;
    }

    node.type = NodeType::InstrumentNode;
    node.label = item.name;
    node.subtitle = item.category + " (" + item.engine + ")";
    node.pos = worldPos;
    node.targetPos = worldPos;
    node.isAnimatingPos = false;
    node.isVerticalFlow = false;
    node.size = { 295.0f, 195.0f };
    node.crayonColour = item.colour;
    node.hasInstrument = true;
    node.instrumentName = item.name;
    node.instrumentEngine = item.engine;
    node.innerBlocks = item.templateBlocks;
    node.originalBlocks = item.templateBlocks;
    node.isBypassed = false;
    node.peakLevel = 0.0f;

    // Moduli C (15.3): Script Community Lua 5.4 (Sequencer / MIDI FX / Quantizer)
    if (isLuaScriptNodeId(item.id))
    {
        node.luaScriptPath = item.luaScriptPath;
        node.label = item.name;
        node.subtitle = item.luaScriptPath.isNotEmpty()
                            ? ("Lua 5.4 (" + juce::File(item.luaScriptPath).getFileName() + ")")
                            : "Lua 5.4 Sandbox";
        node.size = { 416.0f, 236.0f };
        node.directParams = {
            { "p1",    "Param 1", 0.0f, 1.0f, 0.50f, 0.50f, "", true },
            { "p2",    "Param 2", 0.0f, 1.0f, 0.50f, 0.50f, "", true },
            { "p3",    "Param 3", 0.0f, 1.0f, 0.50f, 0.50f, "", true },
            { "p4",    "Param 4", 0.0f, 1.0f, 0.50f, 0.50f, "", true },
            { "cv_in", "CV In",   0.0f, 1.0f, 0.00f, 0.00f, "", true }
        };
        return node;
    }

    // Moduli B (15.1): Bridge Plugin Esterno VST3 (Strumento)
    if (isVst3NodeId(item.id))
    {
        node.vst3PluginId = item.vst3PluginId;
        node.vst3PluginPath = item.vst3PluginPath;
        node.vst3MacroCount = 4;
        node.label = item.name;
        node.subtitle = item.vst3PluginPath.isNotEmpty()
            ? (item.hint.isNotEmpty() ? item.hint : "Strumento VST3")
            : "Plugin Bridge VST3 (vuoto)";
        node.size = { 416.0f, 226.0f };
        node.directParams = {
            { "vol",    "Volume",  0.0f, 1.5f, 1.0f, 1.0f, "", true },
            { "macro1", "Macro 1", 0.0f, 1.0f, 0.5f, 0.5f, "", true },
            { "macro2", "Macro 2", 0.0f, 1.0f, 0.5f, 0.5f, "", true },
            { "macro3", "Macro 3", 0.0f, 1.0f, 0.5f, 0.5f, "", true },
            { "macro4", "Macro 4", 0.0f, 1.0f, 0.5f, 0.5f, "", true }
        };
        return node;
    }

    // Banco Sonoro Curato MiMO (ALL SOUND BANK universale + 14 Moduli Categoria isolati .sf2)
    if (item.id.startsWithIgnoreCase("ins-bank-all") || item.id.startsWithIgnoreCase("ins-cat-")
        || item.id.startsWithIgnoreCase("ins-ct-") || item.engine.containsIgnoreCase("MiMO")
        || item.engine.containsIgnoreCase("CT-S200"))
    {
        auto& bank = mimo::dsp::MiMOSoundBank::instance();
        bank.rescanIfNeeded();

        const int lockedCatId = bank.resolveCatalogCategoryId(item.id);
        if (lockedCatId > 0 && bank.isAvailable())
        {
            const auto* cat = bank.findCategory(lockedCatId);
            const auto* pr  = (cat != nullptr && !cat->presets.empty()) ? &cat->presets.front() : nullptr;
            const int catCount = (cat != nullptr) ? juce::jmax(1, static_cast<int>(cat->presets.size())) : 12;
            const float defCutoff = pr ? pr->defaultCutoffHz : 13500.0f;
            const float defDecay  = pr ? pr->defaultDecaySec : 1.65f;

            const bool isPianoCat = item.id.startsWithIgnoreCase("ins-cat-01");
            node.toneNumber = 1;
            node.bankIndex = lockedCatId - 1;
            node.label = pr ? pr->displayName : item.name;
            node.subtitle = (cat != nullptr ? cat->shortName : item.name)
                          + " • #01/" + juce::String(catCount) + " (SF2)";
            node.size = { isPianoCat ? 403.0f : 352.0f, 226.0f };
            node.directParams = {
                { "vol",     "Volume",    0.0f, 1.5f, 1.0f, 1.0f, "", true },
                { "program", "Strumento", 1.0f, static_cast<float>(juce::jmax(2, catCount)), 1.0f, 1.0f, " SND", true },
                { "cutoff",  "Cutoff",    80.0f, 14000.0f, defCutoff, defCutoff, " Hz", true },
                { "decay",   "Decay",     0.05f, 4.2f, defDecay, defDecay, " s", true }
            };
            if (isPianoCat)
                node.directParams.push_back({ "pitch_bend", "Pitch", -2.0f, 2.0f, 0.0f, 0.0f, " st", true });
        }
        else if (bank.isAvailable())
        {
            const int totalPresets = juce::jmax(2, bank.getTotalPresetCount());
            const int numCats = juce::jmax(2, bank.getCategoryCount());
            const auto* pr = bank.findGlobalPreset(1);
            const auto* cat = (pr != nullptr) ? bank.findCategory(pr->categoryId) : bank.findCategory(1);
            const float defCutoff = pr ? pr->defaultCutoffHz : 13500.0f;
            const float defDecay  = pr ? pr->defaultDecaySec : 1.65f;

            node.toneNumber = 1;
            node.bankIndex = (cat != nullptr) ? (cat->id - 1) : 0;
            node.label = pr ? pr->displayName : "ALL SOUND BANK";
            node.subtitle = (cat != nullptr ? cat->name : "ALL SOUND BANK")
                          + " • #001/" + juce::String(totalPresets) + " (SF2)";
            node.size = { 404.0f, 226.0f };
            node.directParams = {
                { "vol",     "Volume",    0.0f, 1.5f, 1.0f, 1.0f, "", true },
                { "bank",    "Categoria", 1.0f, static_cast<float>(numCats), 1.0f, 1.0f, " CAT", true },
                { "program", "Strumento", 1.0f, static_cast<float>(totalPresets), 1.0f, 1.0f, " SND", true },
                { "cutoff",  "Cutoff",    80.0f, 14000.0f, defCutoff, defCutoff, " Hz", true },
                { "decay",   "Decay",     0.05f, 4.2f, defDecay, defDecay, " s", true }
            };
        }
        else
        {
            static constexpr int kCatFallbackCtTone[15] = {
                1, 1, 21, 41, 71, 105, 135, 155, 185, 243, 347, 203, 395, 371, 375
            };
            int initialTone = 1;
            if (lockedCatId >= 1 && lockedCatId <= 14)
                initialTone = kCatFallbackCtTone[lockedCatId];
            else
            {
                const int parsedTone = item.id.fromLastOccurrenceOf("-", false, false).getIntValue();
                initialTone = juce::jlimit(1, mimo::dsp::ct200::kTotalTones, parsedTone > 0 ? parsedTone : 1);
            }
            const auto& entry = mimo::dsp::ct200::findTone(initialTone);
            const auto& cat = mimo::dsp::ct200::getCategoryInfo(entry.categoryId);

            node.toneNumber = entry.toneNumber;
            node.bankIndex = entry.categoryId - 1;
            node.label = entry.name;
            node.subtitle = "CT #" + mimo::dsp::ct200::formatToneCode(entry.toneNumber) + " " + juce::String(cat.name);
            node.size = { 355.0f, 224.0f };
            node.directParams = {
                { "vol",     "Volume", 0.0f, 1.5f, 1.0f, 1.0f, "", true },
                { "bank",    "Categoria", 1.0f, 17.0f, static_cast<float>(entry.categoryId), static_cast<float>(entry.categoryId), " CT-BK", true },
                { "program", "Strumento", 1.0f, static_cast<float>(mimo::dsp::ct200::kTotalTones), static_cast<float>(entry.toneNumber), static_cast<float>(entry.toneNumber), " CT", true },
                { "cutoff",  "Cutoff", 80.0f, 14000.0f, entry.defaultCutoffHz, entry.defaultCutoffHz, " Hz", true },
                { "decay",   "Decay",  0.05f, 4.2f, entry.defaultDecaySec, entry.defaultDecaySec, " s", true }
            };
        }
    }
    // Fase 7.2: Voce Singola Pre-Configurata di Percussione
    else if (item.id.containsIgnoreCase("mvave") || item.id.containsIgnoreCase("fm1") || item.id.containsIgnoreCase("fm-1"))
    {
        node.label = item.name;
        node.subtitle = "Pocket Synth 4-Op FM USB";
        node.size = { 295.0f, 195.0f };
        node.directParams = {
            { "vol",    "Volume",    0.0f, 150.0f, 100.0f, 100.0f, " %", true },
            { "cutoff", "Brillanza", 0.0f, 127.0f, 64.0f, 64.0f, "",     true },
            { "res",    "Timbro/Res",0.0f, 127.0f, 40.0f, 40.0f, "",     true },
            { "decay",  "Decay",     0.0f, 127.0f, 70.0f, 70.0f, "",     true }
        };
    }
    else if (item.id.containsIgnoreCase("grids"))
    {
        node.label = item.name;
        node.subtitle = "Topographic Drummer (Mutable)";
        node.size = { 410.0f, 256.0f };
        node.directParams = {
            { "vol",     "Volume",  0.0f, 1.5f, 1.0f, 1.0f, "",      true },
            { "bpm",     "BPM",     40.0f, 240.0f, 120.0f, 120.0f, "", true },
            { "map_x",   "Mappa X", 0.0f, 100.0f, 35.0f, 35.0f, " %", true },
            { "map_y",   "Mappa Y", 0.0f, 100.0f, 40.0f, 40.0f, " %", true },
            { "density", juce::CharPointer_UTF8("Densità"), 0.0f, 100.0f, 65.0f, 65.0f, " %", true },
            { "chaos",   "Caos",    0.0f, 100.0f, 15.0f, 15.0f, " %", true },
            { "tone",    "Timbro",  0.0f, 100.0f, 50.0f, 50.0f, " %", true },
            { "decay",   "Decay",   10.0f, 100.0f, 55.0f, 55.0f, " %", true }
        };
    }
    else if (item.id.containsIgnoreCase("marbles"))
    {
        node.label = item.name;
        node.subtitle = "Melodic Companion (Mutable)";
        node.size = { 410.0f, 256.0f };
        node.directParams = {
            { "vol",    "Volume",  0.0f, 1.5f, 1.0f, 1.0f, "",      true },
            { "bpm",    "BPM",     40.0f, 240.0f, 120.0f, 120.0f, "", true },
            { "dejavu", juce::CharPointer_UTF8("Déjà Vu"), 0.0f, 100.0f, 85.0f, 85.0f, " %", true },
            { "length", "Passi",   1.0f, 16.0f, 8.0f, 8.0f, "",      true },
            { "spread", "Ottave",  1.0f, 4.0f, 2.0f, 2.0f, "",       true },
            { "scale",  "Scala",   0.0f, 4.0f, 3.0f, 3.0f, "",       true },
            { "timbre", "Timbro",  0.0f, 100.0f, 45.0f, 45.0f, " %", true },
            { "decay",  "Decay",   10.0f, 100.0f, 50.0f, 50.0f, " %", true }
        };
    }
    else if (item.id.containsIgnoreCase("stochas"))
    {
        node.label = item.name;
        node.subtitle = "Polyrhythmic Sequencer (Surge)";
        node.size = { 410.0f, 256.0f };
        node.directParams = {
            { "vol",    "Volume",  0.0f, 1.5f, 1.0f, 1.0f, "",      true },
            { "bpm",    "BPM",     40.0f, 240.0f, 120.0f, 120.0f, "", true },
            { "steps",  "Passi",   1.0f, 16.0f, 16.0f, 16.0f, "",   true },
            { "prob",   "Probab.", 0.0f, 100.0f, 85.0f, 85.0f, " %", true },
            { "swing",  "Swing",   0.0f, 100.0f, 15.0f, 15.0f, " %", true },
            { "cutoff", "Filtro",  150.0f, 8000.0f, 2400.0f, 2400.0f, " Hz", true },
            { "decay",  "Decay",   10.0f, 100.0f, 50.0f, 50.0f, " %", true }
        };
    }
    else if (item.id.containsIgnoreCase("parsimonious"))
    {
        node.label = item.name;
        node.subtitle = "Voice-Leading Harmonies (NeoRiem)";
        node.size = { 410.0f, 256.0f };
        node.directParams = {
            { "vol",    "Volume",  0.0f, 1.5f, 1.0f, 1.0f, "",      true },
            { "bpm",    "BPM",     40.0f, 240.0f, 120.0f, 120.0f, "", true },
            { "motion", juce::CharPointer_UTF8("Fluidità"), 0.0f, 100.0f, 90.0f, 90.0f, " %", true },
            { "type",   "Stile",   0.0f, 3.0f, 1.0f, 1.0f, "",      true },
            { "spread", "Voicing", 0.0f, 2.0f, 0.0f, 0.0f, "",      true },
            { "tone",   "Colore",  0.0f, 100.0f, 45.0f, 45.0f, " %", true }
        };
    }
    else if (item.id.containsIgnoreCase("daisy"))
    {
        node.label = item.name;
        node.subtitle = "Plaits Modeling Drum (DaisySP)";
        node.size = { 330.0f, 200.0f };
        node.directParams = {
            { "vol",   "Volume", 0.0f, 1.5f, 1.0f, 1.0f, "",     true },
            { "pitch", "Pitch", -12.0f, 12.0f, 0.0f, 0.0f, " st", true },
            { "decay", "Decay",  0.1f, 3.0f, 1.0f, 1.0f, " s",   true },
            { "punch", "Punch",  0.0f, 100.0f, 45.0f, 45.0f, " %", true }
        };
    }
    else if (item.id.startsWithIgnoreCase("drum-voice-"))
    {
        node.size = { 285.0f, 195.0f };
        node.directParams = {
            { "vol",   "Volume", 0.0f, 1.5f, 1.0f, 1.0f, "",     true },
            { "pitch", "Pitch", -12.0f, 12.0f, 0.0f, 0.0f, " st", true },
            { "decay", "Decay",  0.25f, 2.5f, 1.0f, 1.0f, " x",  true },
            { "drive", "Drive",  0.0f, 100.0f, 20.0f, 20.0f, " %", true }
        };
    }
    else if (item.category.containsIgnoreCase("Percuss") || item.id.containsIgnoreCase("kit") || item.id.containsIgnoreCase("drum"))
    {
        node.label = item.name;
        node.subtitle = "5 Voci discrete con trigger dedicati";
        node.size = { 340.0f, 205.0f };
        node.isDrumAdvanced = false;
        node.drumEditVoice = 0;
        node.drumPresetIdx = 0;
        node.directParams = {
            { "vol",   "Volume", 0.0f, 1.5f, 1.0f, 1.0f, "",     true },
            { "pitch", "Pitch", -12.0f, 12.0f, 0.0f, 0.0f, " st", true },
            { "decay", "Decay",  0.25f, 2.5f, 1.0f, 1.0f, " x",  true }
        };
    }
    else if (item.id.containsIgnoreCase("felt") || item.id.containsIgnoreCase("piano"))
    {
        node.directParams = {
            { "vol",    "Volume", 0.0f, 1.5f, 1.0f, 1.0f, "",     true },
            { "cutoff", "Cutoff", 200.0f, 12000.0f, 3600.0f, 3600.0f, " Hz", true },
            { "decay",  "Decay",  0.08f, 4.2f, 1.35f, 1.35f, " s",  true }
        };
    }
    else if (item.id.containsIgnoreCase("theremin"))
    {
        node.directParams = {
            { "vol",   "Volume", 0.0f, 1.5f, 1.0f, 1.0f, "",    true },
            { "scale", "Scala",  0.0f, 5.0f, 1.0f, 1.0f, "",    true },
            { "decay", "Glide",  0.01f, 0.2f, 0.045f, 0.045f, " s", true }
        };
    }
    else if (item.id.containsIgnoreCase("karplus") || item.id.containsIgnoreCase("pluck") || item.id.containsIgnoreCase("box"))
    {
        node.directParams = {
            { "vol",    "Volume",     0.0f, 1.5f, 1.0f, 1.0f, "",     true },
            { "decay",  "Damping",    0.1f, 4.0f, 1.5f, 1.5f, " s",   true },
            { "cutoff", "Brilliance", 200.0f, 12000.0f, 4500.0f, 4500.0f, " Hz", true }
        };
    }
    else if (item.id.containsIgnoreCase("scale") || item.id.containsIgnoreCase("quantiz"))
    {
        node.size = { 320.0f, 234.0f };
        node.directParams = {
            { "scale",   "Scala",   0.0f, 6.0f, 0.0f, 0.0f, "",   true },
            { "root",    "Tonica",  0.0f, 11.0f, 0.0f, 0.0f, "",  true },
            { "octaves", "Ottave",  1.0f, 4.0f, 2.0f, 2.0f, "",   true }
        };
    }
    else if (item.id.containsIgnoreCase("looper") || item.id.containsIgnoreCase("tape_loop"))
    {
        node.size = { 325.0f, 238.0f };
        node.directParams = {
            { "vol",      "Volume",  0.0f, 1.5f, 1.0f, 1.0f, "",   true },
            { "feedback", "Overdub", 0.0f, 100.0f, 85.0f, 85.0f, " %", true },
            { "mix",      "Mix",     0.0f, 100.0f, 100.0f, 100.0f, " %", true }
        };
    }
    else if (item.id.containsIgnoreCase("sequencer"))
    {
        node.size = { 390.0f, 248.0f };
        node.directParams = {
            { "bpm",   "BPM",   40.0f, 240.0f, 120.0f, 120.0f, "",  true },
            { "steps", "Passi", 8.0f, 16.0f, 16.0f, 16.0f, "",     true },
            { "swing", "Swing", 0.0f, 100.0f, 15.0f, 15.0f, " %",   true },
            { "gate",  "Gate",  10.0f, 95.0f, 55.0f, 55.0f, " %",   true }
        };
    }
    else if (item.id.containsIgnoreCase("arpeggiat"))
    {
        node.size = { 370.0f, 236.0f };
        node.directParams = {
            { "bpm",     "Rate BPM", 40.0f, 240.0f, 120.0f, 120.0f, "", true },
            { "mode",    "Modo Arp", 0.0f, 5.0f, 0.0f, 0.0f, "",        true },
            { "octaves", "Ottave",   1.0f, 3.0f, 2.0f, 2.0f, "",        true }
        };
    }
    else if (item.id.containsIgnoreCase("chord"))
    {
        // Fase 10.6: Volume sempre primo a sinistra
        node.directParams = {
            { "vol",    "Volume",  0.0f, 1.5f, 1.0f, 1.0f, "",      true },
            { "root",   "Tonica",  0.0f, 11.0f, 0.0f, 0.0f, "",     true },
            { "type",   "Accordo", 0.0f, 5.0f, 2.0f, 2.0f, "",      true },
            { "spread", "Spread",  0.0f, 100.0f, 35.0f, 35.0f, " %", true }
        };
    }
    else if (item.id.containsIgnoreCase("clock"))
    {
        node.directParams = {
            { "bpm",   "BPM",   40.0f, 240.0f, 120.0f, 120.0f, "", true },
            { "swing", "Swing", 0.0f, 100.0f, 0.0f, 0.0f, " %",    true }
        };
    }
    else if (item.id.containsIgnoreCase("follower") || item.id.containsIgnoreCase("env"))
    {
        // Fase 10.6: Gain/Sensibilità primo a sinistra
        node.directParams = {
            { "gain",    "Sensib.",  0.2f, 5.0f, 1.0f, 1.0f, " x", true },
            { "attack",  "Attacco",  1.0f, 100.0f, 10.0f, 10.0f, " ms", true },
            { "release", "Rilascio", 10.0f, 800.0f, 120.0f, 120.0f, " ms", true }
        };
    }
    else if (item.id.containsIgnoreCase("lfo") || item.id.containsIgnoreCase("mod_lfo"))
    {
        // Fase 10.5: Layout LFO Multi-Onda identico allo screenshot di riferimento
        node.label = "LFO Multi-Onda";
        node.subtitle = "Modulazione (Faust)";
        node.size = { 295.0f, 168.0f };
        node.directParams = {
            { "rate",  "Velocita", 0.05f, 20.0f, 0.7f, 0.7f, " Hz", true },
            { "wave",  "Forma",    0.0f, 3.0f, 0.0f, 0.0f, "",      true },
            { "depth", "Ampiezza", 0.0f, 100.0f, 80.0f, 80.0f, " %", true }
        };
    }
    else // Synth VA
    {
        node.directParams = {
            { "vol",    "Volume",    0.0f, 1.5f, 1.0f, 1.0f, "",     true },
            { "cutoff", "Cutoff",    40.0f, 14000.0f, 3200.0f, 3200.0f, " Hz", true },
            { "res",    "Risonanza", 0.1f, 10.0f, 1.4f, 1.4f, "",    true },
            { "decay",  "Decay",     0.05f, 3.0f, 0.65f, 0.65f, " s",  true }
        };
    }

    applyMimoModIfRegistered(node, item.id);

    if (node.innerBlocks.empty())
    {
        InnerFaustBlock blk;
        blk.id = "b0";
        blk.label = node.label + " DSP";
        blk.faustCode = "process = mimo_core;";
        blk.colour = node.crayonColour;
        blk.pos = { 320.0f, 150.0f };
        blk.params = node.directParams;
        node.innerBlocks.push_back(blk);
        node.originalBlocks = node.innerBlocks;
    }

    return node;
}

} // namespace mimo
