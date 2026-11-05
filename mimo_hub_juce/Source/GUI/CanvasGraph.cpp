#include "CanvasGraph.h"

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
    if (node.id.startsWith("hw-midi-keyboard"))
        return 140.0f;
    if (node.id.startsWith("hw-midi-controller"))
        return 165.0f;
    if (node.id.startsWith("node-submaster"))
        return 180.0f;
    if (node.id.startsWith("util-circle-sequencer"))
        return 285.0f;
    if (node.id.startsWith("util-drum-grid-sequencer"))
        return 185.0f;
    if (node.id.startsWith("util-piano-roll"))
        return 210.0f;

    if (node.id == "hw-drum")
    {
        float h = 80.0f;
        const int count = !node.outputGroups.empty() ? static_cast<int>(node.outputGroups.size()) : 4;
        for (int i = 0; i < count; ++i)
        {
            h += 28.0f;
            if (i < static_cast<int>(node.outputGroups.size()) && node.outputGroups[static_cast<size_t>(i)].isExpanded)
                h += 50.0f;
        }
        return std::max(h, 140.0f);
    }

    if (node.type != NodeType::HardwareModule || node.outputGroups.empty())
        return node.size.y;

    const bool isEye = (node.isIntegratedCamera || node.id == "hw-eye" || node.id == "hw-webcam");
    const bool isMic = (node.isIntegratedMic || node.id == "hw-mic" || node.id == "hw-drum");

    float h = isEye ? 168.0f : (isMic ? 104.0f : 96.0f);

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
                        h += 24.0f; // Subheader
                        if (sub.isExpanded)
                            h += static_cast<float>(sub.items.size()) * 26.0f;
                    }
                }
            }
        }
        else // Gruppo lineare diretto
        {
            if (grp.isExpanded)
                h += static_cast<float>(grp.items.size()) * 26.0f;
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
        if (node.type == NodeType::NestedEffect)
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
        else if (node.type == NodeType::InstrumentNode && !node.directParams.empty())
        {
            const int count = static_cast<int>(node.directParams.size());
            const bool isFullDrumKit = (node.id.startsWithIgnoreCase("ins-drum") || (node.id.containsIgnoreCase("drum") && !node.id.startsWithIgnoreCase("drum-voice-")));
            const bool isLooper = node.id.containsIgnoreCase("looper");
            const bool isSeq = node.id.containsIgnoreCase("sequencer");
            const bool isLfo = (node.id.containsIgnoreCase("lfo") || node.id.containsIgnoreCase("mod_lfo"));
            const float marginL = isFullDrumKit ? 60.0f : (isLfo ? 16.0f : 36.0f);
            const float marginR = isLfo ? 16.0f : 18.0f;
            const float availW = node.size.x - marginL - marginR;
            const float slotW = availW / static_cast<float>(count);
            const float ky = isFullDrumKit
                ? (node.isDrumAdvanced ? (node.pos.y + 92.0f) : (node.pos.y + 72.0f))
                : (isLooper ? (node.pos.y + 148.0f) : (isSeq ? (node.pos.y + 120.0f) : (isLfo ? (node.pos.y + 56.0f) : (node.pos.y + 66.0f))));
            for (int i = 0; i < count; ++i)
            {
                const float kx = node.pos.x + marginL + static_cast<float>(i) * slotW;
                list.push_back({ node.id, "direct",
                                 node.directParams[static_cast<size_t>(i)].key,
                                 { kx, ky, slotW, 84.0f } });
            }
        }
        else if (node.type == NodeType::MasterOut && !node.directParams.empty())
        {
            list.push_back({ node.id, "direct", node.directParams[0].key,
                             { node.pos.x + 25.0f, node.pos.y + 52.0f, node.size.x - 50.0f, 88.0f } });
        }
    }
    return list;
}

std::vector<PinHit> CanvasGeometry::collectAllPins(const std::vector<CanvasNode>& nodes)
{
    std::vector<PinHit> pins;

    for (const auto& node : nodes)
    {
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
                                         MiMOLookAndFeel::crayonSage, { node.pos.x + node.size.x, py + 11.0f },
                                         { 1.0f, 0.0f }, MiMOLookAndFeel::PinShapeType::AudioCircle });
                        py += 26.0f;
                    }
                }
                continue;
            }
            else if (node.id.startsWith("hw-midi-keyboard"))
            {
                pins.push_back({ node.id, "trigger:out", true, false, juce::Colour(0xFFFF7A18),
                                 { node.pos.x + node.size.x, node.pos.y + 35.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::TriggerDiamond });
                pins.push_back({ node.id, "note:out", true, false, MiMOLookAndFeel::crayonLilac,
                                 { node.pos.x + node.size.x, node.pos.y + 58.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::AudioCircle });
                pins.push_back({ node.id, "cv:pitch", true, true, MiMOLookAndFeel::crayonCyan,
                                 { node.pos.x + node.size.x, node.pos.y + 80.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::ModulationTri });
                pins.push_back({ node.id, "mod:gate", true, true, MiMOLookAndFeel::crayonSage,
                                 { node.pos.x + node.size.x, node.pos.y + 102.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::ModulationTri });
                pins.push_back({ node.id, "mod:vel", true, true, MiMOLookAndFeel::crayonCherry,
                                 { node.pos.x + node.size.x, node.pos.y + 124.0f }, { 1.0f, 0.0f },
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

            // Fase 7.3: Traccia Canzone / Pattern ha anche Trigger/Clock In a sinistra e Pitch CV Out a destra
            if (node.id.startsWithIgnoreCase("track-node"))
            {
                pins.push_back({ node.id, "trigger:in", false, false, juce::Colour(0xFFFF7A18),
                                 { node.pos.x, node.pos.y + 28.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::TriggerDiamond });
                pins.push_back({ node.id, "mod:out", true, true, MiMOLookAndFeel::crayonCyan,
                                 { node.pos.x + node.size.x, node.pos.y + 44.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::ModulationTri });
            }

            if (!node.outputGroups.empty())
            {
                const bool isEye = (node.isIntegratedCamera || node.id == "hw-webcam" || node.id == "hw-eye");
                const bool isMic = (node.isIntegratedMic || node.id == "hw-mic" || node.id == "hw-drum");
                float curY = isEye ? (node.pos.y + 168.0f) : (isMic ? (node.pos.y + 104.0f) : (node.pos.y + 96.0f));

                for (size_t gIdx = 0; gIdx < node.outputGroups.size(); ++gIdx)
                {
                    const auto& grp = node.outputGroups[gIdx];
                    if (!grp.parentGroup.isEmpty())
                        continue; // Processato nel contenitore genitore

                    const float topHeaderCentreY = curY + 13.0f;
                    curY += 26.0f;

                    if (grp.id == "eye_dx")
                    {
                        pins.push_back({ node.id, "inst:dx", true, false,
                                         MiMOLookAndFeel::crayonCherry, { node.pos.x + node.size.x, topHeaderCentreY },
                                         { 1.0f, 0.0f }, MiMOLookAndFeel::PinShapeType::AudioCircle });
                    }
                    else if (grp.id == "eye_sx")
                    {
                        pins.push_back({ node.id, "inst:sx", true, false,
                                         MiMOLookAndFeel::crayonCherry, { node.pos.x + node.size.x, topHeaderCentreY },
                                         { 1.0f, 0.0f }, MiMOLookAndFeel::PinShapeType::AudioCircle });
                    }

                    if (grp.items.empty()) // Contenitore con sottogruppi (Mano DX / Mano SX)
                    {
                        if (!grp.isExpanded)
                        {
                            // Gruppo principale chiuso: tutti i pin dei sottogruppi si attestano sull'header principale
                            for (size_t sIdx = 0; sIdx < node.outputGroups.size(); ++sIdx)
                            {
                                const auto& sub = node.outputGroups[sIdx];
                                if (sub.parentGroup == grp.id)
                                {
                                    for (const auto& item : sub.items)
                                    {
                                        const auto shape = item.isTrigger ? MiMOLookAndFeel::PinShapeType::TriggerDiamond
                                                                          : MiMOLookAndFeel::PinShapeType::ModulationTri;
                                        pins.push_back({ node.id, item.pinId, true, !item.isTrigger,
                                                         item.colour, { node.pos.x + node.size.x, topHeaderCentreY },
                                                         { 1.0f, 0.0f }, shape });
                                    }
                                }
                            }
                        }
                        else
                        {
                            // Gruppo principale aperto: scorri i singoli sottogruppi
                            for (size_t sIdx = 0; sIdx < node.outputGroups.size(); ++sIdx)
                            {
                                const auto& sub = node.outputGroups[sIdx];
                                if (sub.parentGroup != grp.id)
                                    continue;

                                const float subHeaderCentreY = curY + 12.0f;
                                curY += 24.0f;

                                if (sub.isExpanded)
                                {
                                    for (const auto& item : sub.items)
                                    {
                                        const float rowCentreY = curY + 13.0f;
                                        const auto shape = item.isTrigger ? MiMOLookAndFeel::PinShapeType::TriggerDiamond
                                                                          : MiMOLookAndFeel::PinShapeType::ModulationTri;
                                        pins.push_back({ node.id, item.pinId, true, !item.isTrigger,
                                                         item.colour, { node.pos.x + node.size.x, rowCentreY },
                                                         { 1.0f, 0.0f }, shape });
                                        curY += 26.0f;
                                    }
                                }
                                else
                                {
                                    // Sottogruppo chiuso: i suoi pin si attestano sul sub-header
                                    for (const auto& item : sub.items)
                                    {
                                        const auto shape = item.isTrigger ? MiMOLookAndFeel::PinShapeType::TriggerDiamond
                                                                          : MiMOLookAndFeel::PinShapeType::ModulationTri;
                                        pins.push_back({ node.id, item.pinId, true, !item.isTrigger,
                                                         item.colour, { node.pos.x + node.size.x, subHeaderCentreY },
                                                         { 1.0f, 0.0f }, shape });
                                    }
                                }
                            }
                        }
                    }
                    else // Gruppo lineare diretto (es. Modulo Batteria)
                    {
                        if (grp.isExpanded)
                        {
                            for (const auto& item : grp.items)
                            {
                                const float rowCentreY = curY + 13.0f;
                                const auto shape = item.isTrigger ? MiMOLookAndFeel::PinShapeType::TriggerDiamond
                                                                  : MiMOLookAndFeel::PinShapeType::ModulationTri;
                                pins.push_back({ node.id, item.pinId, true, !item.isTrigger,
                                                 item.colour, { node.pos.x + node.size.x, rowCentreY },
                                                 { 1.0f, 0.0f }, shape });
                                curY += 26.0f;
                            }
                        }
                        else
                        {
                            for (const auto& item : grp.items)
                            {
                                const auto shape = item.isTrigger ? MiMOLookAndFeel::PinShapeType::TriggerDiamond
                                                                  : MiMOLookAndFeel::PinShapeType::ModulationTri;
                                pins.push_back({ node.id, item.pinId, true, !item.isTrigger,
                                                 item.colour, { node.pos.x + node.size.x, topHeaderCentreY },
                                                 { 1.0f, 0.0f }, shape });
                            }
                        }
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
                else if (node.isIntegratedCamera || node.id == "hw-webcam" || node.id == "hw-eye")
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
        }
        else if (node.type == NodeType::InstrumentNode)
        {
            const bool isScale = (node.id.containsIgnoreCase("scale") || node.id.containsIgnoreCase("quantiz"));
            const bool isFollower = (node.id.containsIgnoreCase("follower") || node.id.containsIgnoreCase("env"));
            const bool isLooper = (node.id.containsIgnoreCase("looper") || node.id.containsIgnoreCase("tape_loop"));
            const bool isLfo = (node.id.containsIgnoreCase("lfo") || node.id.containsIgnoreCase("mod_lfo"));
            const bool isSeq = node.id.containsIgnoreCase("sequencer");
            const bool isArp = node.id.containsIgnoreCase("arpeggiat");
            const bool isChord = node.id.containsIgnoreCase("chord");
            const bool isClock = node.id.containsIgnoreCase("clock");

            if (isScale)
            {
                pins.push_back({ node.id, "mod:in", false, true, MiMOLookAndFeel::crayonMint,
                                 { node.pos.x, node.pos.y + 36.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::ModulationTri });
                pins.push_back({ node.id, "mod:out", true, true, MiMOLookAndFeel::crayonMint,
                                 { node.pos.x + node.size.x, node.pos.y + 36.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::ModulationTri });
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
            else if (isSeq || isArp)
            {
                pins.push_back({ node.id, "trigger:in", false, false, juce::Colour(0xFFFF7A18),
                                 { node.pos.x, node.pos.y + 28.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::TriggerDiamond });
                pins.push_back({ node.id, "trigger:out", true, false, juce::Colour(0xFFFF7A18),
                                 { node.pos.x + node.size.x, node.pos.y + 28.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::TriggerDiamond });
                pins.push_back({ node.id, "mod:out", true, true, node.crayonColour,
                                 { node.pos.x + node.size.x, node.pos.y + 58.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::ModulationTri });
            }
            else if (isChord)
            {
                pins.push_back({ node.id, "trigger:in", false, false, juce::Colour(0xFFFF7A18),
                                 { node.pos.x, node.pos.y + 28.0f }, { -1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::TriggerDiamond });
                pins.push_back({ node.id, "audio:out", true, false, MiMOLookAndFeel::fountainInk,
                                 { node.pos.x + node.size.x, node.pos.y + 28.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::AudioCircle });
                pins.push_back({ node.id, "mod:out", true, true, MiMOLookAndFeel::crayonLilac,
                                 { node.pos.x + node.size.x, node.pos.y + 58.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::ModulationTri });
            }
            else if (isClock)
            {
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
                pins.push_back({ node.id, "mod:out", true, true, juce::Colour(0xFFFF9840),
                                 { node.pos.x + node.size.x, node.pos.y + 38.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::ModulationTri });
                pins.push_back({ node.id, "trigger:out", true, false, juce::Colour(0xFFFF7A18),
                                 { node.pos.x + node.size.x, node.pos.y + 72.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::TriggerDiamond });
            }
            else if (node.id.containsIgnoreCase("circle-sequencer") || node.id.containsIgnoreCase("circle_seq"))
            {
                static const juce::Colour ringCols[] = { MiMOLookAndFeel::crayonSage, MiMOLookAndFeel::crayonOchre, MiMOLookAndFeel::crayonCyan, MiMOLookAndFeel::crayonCherry };
                for (int r = 0; r < 4; ++r)
                {
                    pins.push_back({ node.id, "trigger:ring" + juce::String(r + 1), true, false,
                                     ringCols[r], { node.pos.x + node.size.x, node.pos.y + 70.0f + static_cast<float>(r) * 42.0f },
                                     { 1.0f, 0.0f }, MiMOLookAndFeel::PinShapeType::TriggerDiamond });
                }
            }
            else if (node.id.containsIgnoreCase("drum-grid") || node.id.containsIgnoreCase("drum_grid"))
            {
                static const char* trkPinIds[] = { "trigger:kick", "trigger:snare", "trigger:clap", "trigger:hat" };
                static const juce::Colour trkCols[] = { MiMOLookAndFeel::crayonCherry, MiMOLookAndFeel::crayonOchre, MiMOLookAndFeel::crayonSage, MiMOLookAndFeel::crayonCyan };
                for (int t = 0; t < 4; ++t)
                {
                    pins.push_back({ node.id, trkPinIds[t], true, false, trkCols[t],
                                     { node.pos.x + node.size.x, node.pos.y + 60.0f + static_cast<float>(t) * 29.0f },
                                     { 1.0f, 0.0f }, MiMOLookAndFeel::PinShapeType::TriggerDiamond });
                }
            }
            else if (node.id.containsIgnoreCase("piano-roll") || node.id.containsIgnoreCase("piano_roll"))
            {
                pins.push_back({ node.id, "trigger:out", true, false, juce::Colour(0xFFFF7A18),
                                 { node.pos.x + node.size.x, node.pos.y + 65.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::TriggerDiamond });
                pins.push_back({ node.id, "cv:pitch", true, true, MiMOLookAndFeel::crayonCyan,
                                 { node.pos.x + node.size.x, node.pos.y + 110.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::ModulationTri });
                pins.push_back({ node.id, "mod:gate", true, true, MiMOLookAndFeel::crayonSage,
                                 { node.pos.x + node.size.x, node.pos.y + 155.0f }, { 1.0f, 0.0f },
                                 MiMOLookAndFeel::PinShapeType::ModulationTri });
            }
            else
            {
                const bool isFullDrumKit = (node.id.startsWithIgnoreCase("ins-drum") ||
                                           (node.id.containsIgnoreCase("drum") && !node.id.startsWithIgnoreCase("drum-voice-")));
                if (isFullDrumKit)
                {
                    // Presa Strumento (Pallino Rosso) in alto a sinistra + 5 Pin Jack TRIG dedicati + Ingresso MIDI IN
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
                    pins.push_back({ node.id, "midi:in", false, false, MiMOLookAndFeel::crayonCyan,
                                     { node.pos.x, node.pos.y + 166.0f }, { -1.0f, 0.0f },
                                     MiMOLookAndFeel::PinShapeType::AudioCircle });
                }
                else
                {
                    // Presa Strumento (Pallino Rosso) sopra a TRIG (Rombo) e MIDI IN (Cerchio Ciano)
                    pins.push_back({ node.id, "inst:in", false, false, MiMOLookAndFeel::crayonCherry,
                                     { node.pos.x, node.pos.y + 24.0f }, { -1.0f, 0.0f },
                                     MiMOLookAndFeel::PinShapeType::AudioCircle });
                    pins.push_back({ node.id, "trigger:in", false, false, juce::Colour(0xFFFF7A18),
                                     { node.pos.x, node.pos.y + 52.0f }, { -1.0f, 0.0f },
                                     MiMOLookAndFeel::PinShapeType::TriggerDiamond });
                    pins.push_back({ node.id, "midi:in", false, false, MiMOLookAndFeel::crayonCyan,
                                     { node.pos.x, node.pos.y + 80.0f }, { -1.0f, 0.0f },
                                     MiMOLookAndFeel::PinShapeType::AudioCircle });
                }
            }
        }
        else if (node.type == NodeType::MasterOut)
        {
            pins.push_back({ node.id, "audio:in", false, false, MiMOLookAndFeel::fountainInk,
                             { node.pos.x, node.pos.y + 32.0f }, { -1.0f, 0.0f },
                             MiMOLookAndFeel::PinShapeType::AudioCircle });
        }
    }

    // Pin di ingresso modulazione sotto a ciascuna manopola esposta
    for (const auto& kh : collectCanvasKnobs(nodes))
    {
        for (const auto& n : nodes)
        {
            if (n.id == kh.nodeId)
            {
                const juce::String pinId = "param:" + kh.blockId + "." + kh.paramKey;
                const juce::Colour pinCol = juce::Colour(0xFFA09B91);

                pins.push_back({ kh.nodeId, pinId, false, true, pinCol,
                                 { kh.worldBounds.getCentreX(), n.pos.y + n.size.y },
                                 { 0.0f, 1.0f }, MiMOLookAndFeel::PinShapeType::ModulationTri });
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

    auto findPinPos = [&allPins](const juce::String& nId, const juce::String& pId) -> juce::Point<float>
    {
        for (const auto& p : allPins)
            if (p.nodeId == nId && p.pinId == pId)
                return p.worldPos;
        return {};
    };

    for (const auto& c : cables)
    {
        const auto p1 = findPinPos(c.sourceNodeId, c.sourcePinId);
        const auto p2 = findPinPos(c.targetNodeId, c.targetPinId);
        const float dx = p2.x - p1.x;
        const float dy = p2.y - p1.y;
        const float lenSq = dx * dx + dy * dy;
        if (lenSq < 1.0f)
            continue;

        const float t = juce::jlimit(0.0f, 1.0f, ((worldPt.x - p1.x) * dx + (worldPt.y - p1.y) * dy) / lenSq);
        const juce::Point<float> proj = p1 + juce::Point<float>(dx * t, dy * t);
        const float d = worldPt.getDistanceFrom(proj);
        if (d < closestDist)
        {
            closestDist = d;
            closestId = c.id;
        }
    }
    return closestId;
}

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
    node.size = isVertical ? juce::Point<float>{ 245.0f, 195.0f } : juce::Point<float>{ 265.0f, 195.0f };
    node.crayonColour = fx.colour;
    node.innerBlocks = fx.templateBlocks;
    node.originalBlocks = fx.templateBlocks;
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
        node.label = "Tastiera MIDI USB";
        node.subtitle = "Interfaccia DIN / USB";
        node.pos = worldPos;
        node.targetPos = worldPos;
        node.size = { 275.0f, 140.0f };
        node.crayonColour = item.colour;
        node.hasInstrument = false;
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
        node.subtitle = "4 Anelli Poliritmici";
        node.pos = worldPos;
        node.targetPos = worldPos;
        node.size = { 285.0f, 285.0f };
        node.crayonColour = item.colour;
        node.hasInstrument = false;
        return node;
    }
    if (item.id.startsWithIgnoreCase("util-drum-grid-sequencer"))
    {
        node.type = NodeType::InstrumentNode;
        node.label = item.name;
        node.subtitle = "16 Step Drum Machine";
        node.pos = worldPos;
        node.targetPos = worldPos;
        node.size = { 340.0f, 185.0f };
        node.crayonColour = item.colour;
        node.hasInstrument = false;
        return node;
    }
    if (item.id.startsWithIgnoreCase("util-piano-roll"))
    {
        node.type = NodeType::InstrumentNode;
        node.label = item.name;
        node.subtitle = "Piano Roll Melodico";
        node.pos = worldPos;
        node.targetPos = worldPos;
        node.size = { 340.0f, 210.0f };
        node.crayonColour = item.colour;
        node.hasInstrument = false;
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

    // Fase 7.2: Voce Singola Pre-Configurata di Percussione
    if (item.id.startsWithIgnoreCase("drum-voice-"))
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
        node.directParams = {
            { "scale",   "Scala",   0.0f, 6.0f, 0.0f, 0.0f, "",   true },
            { "root",    "Tonica",  0.0f, 11.0f, 0.0f, 0.0f, "",  true },
            { "octaves", "Ottave",  1.0f, 4.0f, 2.0f, 2.0f, "",   true }
        };
    }
    else if (item.id.containsIgnoreCase("looper") || item.id.containsIgnoreCase("tape_loop"))
    {
        node.size = { 315.0f, 238.0f };
        node.directParams = {
            { "vol",      "Volume",  0.0f, 1.5f, 1.0f, 1.0f, "",   true },
            { "feedback", "Overdub", 0.0f, 100.0f, 85.0f, 85.0f, " %", true }
        };
    }
    else if (item.id.containsIgnoreCase("sequencer"))
    {
        node.size = { 305.0f, 215.0f };
        node.directParams = {
            { "bpm",   "BPM",   40.0f, 240.0f, 120.0f, 120.0f, "",  true },
            { "swing", "Swing", 0.0f, 100.0f, 15.0f, 15.0f, " %",   true },
            { "gate",  "Gate",  10.0f, 95.0f, 55.0f, 55.0f, " %",   true }
        };
    }
    else if (item.id.containsIgnoreCase("arpeggiat"))
    {
        node.directParams = {
            { "bpm",     "Rate BPM", 40.0f, 240.0f, 120.0f, 120.0f, "", true },
            { "mode",    "Modo Arp", 0.0f, 3.0f, 0.0f, 0.0f, "",        true },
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
