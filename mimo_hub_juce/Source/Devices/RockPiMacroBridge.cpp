#include "RockPiMacroBridge.h"
#include "../GUI/MainComponent.h"
#include "../Data/MimoModSchema.h"
#include "../GUI/MiMOLookAndFeel.h"

namespace mimo
{

juce::String MimoLiteCompatibilityReport::getBadgeText() const
{
    if (standaloneReady)
        return "MiMO Lite Offline: OK";
    return "Richiede PC (" + reasons.joinIntoString(" + ") + ")";
}

std::vector<RockPiMacroSlot> RockPiMacroBridge::collectUnifiedMacros(const std::vector<CanvasNode>& nodes)
{
    std::vector<RockPiMacroSlot> slots;
    slots.reserve(8);

    auto appendParam = [&](const CanvasNode& n, const KnobParam& p, const juce::String& forcedLabel = {})
    {
        if (static_cast<int>(slots.size()) >= 8)
            return;
        for (const auto& existing : slots)
            if (existing.nodeId == n.id && existing.paramKey == p.key)
                return;

        RockPiMacroSlot s;
        s.index = static_cast<int>(slots.size());
        s.nodeId = n.id;
        s.paramKey = p.key;
        s.label = forcedLabel.isNotEmpty() ? forcedLabel : p.label;
        s.normalizedValue = p.getNormalized();
        s.formattedValue = p.getFormattedValue();
        s.colour = n.crayonColour.isTransparent() ? MiMOLookAndFeel::crayonOchre : n.crayonColour;
        slots.push_back(std::move(s));
    };

    // Pass 1: .mimomod explicit rockpiMacros (highest priority)
    for (const auto& n : nodes)
    {
        if (n.mimoModId.isEmpty())
            continue;
        if (const auto opt = mimo::data::MimoModRegistry::instance().findById(n.mimoModId))
        {
            for (const auto& key : opt->rockpiMacros)
            {
                if (static_cast<int>(slots.size()) >= 8) break;
                for (const auto& p : n.directParams)
                    if (p.key == key) { appendParam(n, p); break; }
                for (const auto& blk : n.innerBlocks)
                    for (const auto& p : blk.params)
                        if (p.key == key) { appendParam(n, p); break; }
            }
        }
    }

    // Pass 2: External VST3 macros
    for (const auto& n : nodes)
    {
        if (!CanvasGraphHelper::isVst3NodeId(n.id))
            continue;
        for (const auto& p : n.directParams)
        {
            if (static_cast<int>(slots.size()) >= 8) break;
            if (p.key.startsWith("macro"))
                appendParam(n, p);
        }
    }

    // Pass 3: Sampler, Instrument, Effect & Visual directParams
    for (const auto& n : nodes)
    {
        if (n.type == NodeType::RockPiCentral || n.type == NodeType::MasterOut)
            continue;
        for (const auto& p : n.directParams)
        {
            if (static_cast<int>(slots.size()) >= 8) break;
            if (p.isExposed)
                appendParam(n, p);
        }
        for (const auto& blk : n.innerBlocks)
        {
            for (const auto& p : blk.params)
            {
                if (static_cast<int>(slots.size()) >= 8) break;
                if (p.isExposed)
                    appendParam(n, p);
            }
        }
    }

    return slots;
}

MimoLiteCompatibilityReport RockPiMacroBridge::inspectStandaloneCompatibility(const std::vector<CanvasNode>& nodes)
{
    MimoLiteCompatibilityReport rep;
    for (const auto& n : nodes)
    {
        if (CanvasGraphHelper::isVst3NodeId(n.id))
            rep.vst3Count++;
        if (n.id.startsWithIgnoreCase("vis-stage-out") || n.id.startsWithIgnoreCase("vis-isf-shader"))
            rep.heavyVisualCount++;
    }
    if (rep.vst3Count > 0)
    {
        rep.standaloneReady = false;
        rep.reasons.add(juce::String(rep.vst3Count) + " VST3/CLAP");
    }
    if (rep.heavyVisualCount > 0)
    {
        rep.standaloneReady = false;
        rep.reasons.add(juce::String(rep.heavyVisualCount) + " Video HD");
    }
    return rep;
}

bool RockPiMacroBridge::sendDisplaySnapshotUdp(const std::vector<RockPiMacroSlot>& slots,
                                               const juce::String& sceneName,
                                               const juce::String& host,
                                               int port)
{
    auto* root = new juce::DynamicObject();
    root->setProperty("type", "rockpi_macro_frame");
    root->setProperty("scene", sceneName.isNotEmpty() ? sceneName : "MiMO Live");

    juce::Array<juce::var> arr;
    for (const auto& s : slots)
    {
        auto* o = new juce::DynamicObject();
        o->setProperty("idx", s.index);
        o->setProperty("label", s.label);
        o->setProperty("val", s.normalizedValue);
        o->setProperty("text", s.formattedValue);
        arr.add(juce::var(o));
    }
    root->setProperty("macros", arr);

    const juce::String json = juce::JSON::toString(juce::var(root), true);
    const juce::MemoryBlock mb(json.toRawUTF8(), json.getNumBytesAsUTF8());

    juce::DatagramSocket sock(false);
    sock.bindToPort(0);
    return sock.write(host, port, mb.getData(), static_cast<int>(mb.getSize())) > 0;
}

bool RockPiMacroBridge::applyHardwareEncoderDelta(MainComponent& comp, int slotIndex, float deltaNorm)
{
    const auto slots = collectUnifiedMacros(comp.nodes);
    if (slotIndex < 0 || slotIndex >= static_cast<int>(slots.size()))
        return false;

    const auto& target = slots[static_cast<size_t>(slotIndex)];
    for (auto& n : comp.nodes)
    {
        if (n.id != target.nodeId)
            continue;
        auto updateParam = [&](KnobParam& p)
        {
            const float nextNorm = juce::jlimit(0.0f, 1.0f, p.getNormalized() + deltaNorm);
            p.setFromNormalized(nextNorm);
            comp.audioEngine.setModulation(n.id, p.key, nextNorm);
        };
        for (auto& p : n.directParams)
        {
            if (p.key == target.paramKey)
            {
                updateParam(p);
                comp.repaint();
                return true;
            }
        }
        for (auto& blk : n.innerBlocks)
        {
            for (auto& p : blk.params)
            {
                if (p.key == target.paramKey)
                {
                    updateParam(p);
                    comp.repaint();
                    return true;
                }
            }
        }
    }
    return false;
}

} // namespace mimo
