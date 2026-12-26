#include "SongProjectManager.h"
#include "../GUI/MainComponent.h"
#include "../GUI/CanvasGraph.h"
#include "../Audio/GlobalTransport.h"
#include "../Audio/AudioDSP.h"
#include <cmath>

namespace mimo::data
{

namespace
{

juce::String colourToHex(juce::Colour c)
{
    return c.toDisplayString(true);
}

juce::Colour hexToColour(const juce::var& v, juce::Colour fallback = juce::Colours::transparentBlack)
{
    const juce::String s = v.toString().trim();
    if (s.isEmpty()) return fallback;
    return juce::Colour::fromString(s.length() == 6 ? ("ff" + s) : s);
}

juce::var serializeKnob(const mimo::KnobParam& k)
{
    auto* o = new juce::DynamicObject();
    o->setProperty("key", k.key);
    o->setProperty("label", k.label);
    o->setProperty("minVal", k.minVal);
    o->setProperty("maxVal", k.maxVal);
    o->setProperty("value", k.value);
    o->setProperty("defaultVal", k.defaultVal);
    o->setProperty("unit", k.unit);
    o->setProperty("isExposed", k.isExposed);
    return juce::var(o);
}

mimo::KnobParam deserializeKnob(const juce::var& v)
{
    mimo::KnobParam k;
    if (auto* o = v.getDynamicObject())
    {
        k.key        = o->getProperty("key").toString();
        k.label      = o->getProperty("label").toString();
        k.minVal     = static_cast<float>(o->getProperty("minVal"));
        k.maxVal     = static_cast<float>(o->getProperty("maxVal"));
        k.value      = static_cast<float>(o->getProperty("value"));
        k.defaultVal = static_cast<float>(o->getProperty("defaultVal"));
        k.unit       = o->getProperty("unit").toString();
        k.isExposed  = static_cast<bool>(o->getProperty("isExposed"));
    }
    return k;
}

juce::var serializeNode(const mimo::CanvasNode& n)
{
    auto* o = new juce::DynamicObject();
    o->setProperty("id", n.id);
    o->setProperty("type", static_cast<int>(n.type));
    o->setProperty("label", n.label);
    o->setProperty("subtitle", n.subtitle);
    o->setProperty("portBadge", n.portBadge);
    o->setProperty("x", n.pos.x);
    o->setProperty("y", n.pos.y);
    o->setProperty("w", n.size.x);
    o->setProperty("h", n.size.y);
    o->setProperty("colour", colourToHex(n.crayonColour));
    o->setProperty("hasInstrument", n.hasInstrument);
    o->setProperty("instrumentName", n.instrumentName);
    o->setProperty("instrumentEngine", n.instrumentEngine);
    o->setProperty("isVerticalFlow", n.isVerticalFlow);
    o->setProperty("isIntegratedMic", n.isIntegratedMic);
    o->setProperty("isIntegratedCamera", n.isIntegratedCamera);
    o->setProperty("isBypassed", n.isBypassed);
    o->setProperty("isDrumAdvanced", n.isDrumAdvanced);
    o->setProperty("drumEditVoice", n.drumEditVoice);
    o->setProperty("drumPresetIdx", n.drumPresetIdx);
    o->setProperty("hasHardwareInstLink", n.hasHardwareInstLink);
    o->setProperty("triggerInResetMode", n.triggerInResetMode);
    o->setProperty("targetNote", n.targetNote);
    o->setProperty("toneNumber", n.toneNumber);
    o->setProperty("bankIndex", n.bankIndex);
    o->setProperty("sf2FilePath", n.sf2FilePath);
    o->setProperty("phraseBlockCount", n.phraseBlockCount);
    o->setProperty("mimoModId", n.mimoModId);
    o->setProperty("showExpertParams", n.showExpertParams);
    o->setProperty("sampleFilePath", n.sampleFilePath);
    o->setProperty("samplerMode", n.samplerMode);
    o->setProperty("samplerReverse", n.samplerReverse);
    o->setProperty("samplerLoop", n.samplerLoop);
    o->setProperty("samplerSliceCount", n.samplerSliceCount);
    o->setProperty("granularFreeze", n.granularFreeze);

    juce::Array<juce::var> pads;
    for (const auto& p : n.padSamplePaths) pads.add(p);
    o->setProperty("padSamplePaths", pads);

    o->setProperty("visualClipPath", n.visualClipPath);
    o->setProperty("visualPresetIdx", n.visualPresetIdx);
    o->setProperty("visualMirror", n.visualMirror);
    o->setProperty("visualOutputEnabled", n.visualOutputEnabled);
    o->setProperty("visualTargetIp", n.visualTargetIp);
    o->setProperty("visualUniverse", n.visualUniverse);
    o->setProperty("visualAutoBeat", n.visualAutoBeat);

    o->setProperty("vst3PluginId", n.vst3PluginId);
    o->setProperty("vst3PluginPath", n.vst3PluginPath);
    o->setProperty("vst3StateBase64", n.vst3StateBase64);
    o->setProperty("vst3MacroCount", n.vst3MacroCount);
    juce::Array<juce::var> vstIdx;
    for (int idx : n.vst3MacroParamIndices) vstIdx.add(idx);
    o->setProperty("vst3MacroParamIndices", vstIdx);

    o->setProperty("luaScriptPath", n.luaScriptPath);
    o->setProperty("luaScriptInline", n.luaScriptInline);
    o->setProperty("activePatternVariant", n.activePatternVariant);
    o->setProperty("pcKeyboardMode", n.pcKeyboardMode);
    juce::Array<juce::var> varSnaps;
    for (const auto& s : n.patternVariantSnapshots) varSnaps.add(s);
    o->setProperty("patternVariantSnapshots", varSnaps);

    juce::Array<juce::var> dParams;
    for (const auto& k : n.directParams) dParams.add(serializeKnob(k));
    o->setProperty("directParams", dParams);

    juce::Array<juce::var> blocks;
    for (const auto& b : n.innerBlocks)
    {
        auto* bo = new juce::DynamicObject();
        bo->setProperty("id", b.id);
        bo->setProperty("label", b.label);
        bo->setProperty("faustCode", b.faustCode);
        bo->setProperty("colour", colourToHex(b.colour));
        bo->setProperty("isLfo", b.isLfo);
        bo->setProperty("x", b.pos.x);
        bo->setProperty("y", b.pos.y);
        juce::Array<juce::var> bp;
        for (const auto& k : b.params) bp.add(serializeKnob(k));
        bo->setProperty("params", bp);
        blocks.add(juce::var(bo));
    }
    o->setProperty("innerBlocks", blocks);

    juce::Array<juce::var> mChs;
    for (const auto& ch : n.mixerChannels)
    {
        auto* co = new juce::DynamicObject();
        co->setProperty("id", ch.id);
        co->setProperty("label", ch.label);
        co->setProperty("volume", ch.volume);
        co->setProperty("pan", ch.pan);
        co->setProperty("eqLow", ch.eqLow);
        co->setProperty("eqMid", ch.eqMid);
        co->setProperty("eqHigh", ch.eqHigh);
        co->setProperty("mute", ch.mute);
        co->setProperty("solo", ch.solo);
        co->setProperty("isAutoMimo", ch.isAutoMimo);
        co->setProperty("boundSourceNodeId", ch.boundSourceNodeId);
        co->setProperty("inputPinId", ch.inputPinId);
        co->setProperty("colour", colourToHex(ch.colour));
        mChs.add(juce::var(co));
    }
    o->setProperty("mixerChannels", mChs);

    juce::Array<juce::var> mods;
    for (const auto& m : n.modOutputs)
    {
        auto* mo = new juce::DynamicObject();
        mo->setProperty("key", m.key);
        mo->setProperty("label", m.label);
        mo->setProperty("colour", colourToHex(m.colour));
        mods.add(juce::var(mo));
    }
    o->setProperty("modOutputs", mods);

    juce::Array<juce::var> outGroups;
    for (const auto& g : n.outputGroups)
    {
        auto* go = new juce::DynamicObject();
        go->setProperty("id", g.id);
        go->setProperty("name", g.name);
        go->setProperty("parentGroup", g.parentGroup);
        go->setProperty("isExpanded", g.isExpanded);
        go->setProperty("isEnabled", g.isEnabled);
        juce::Array<juce::var> items;
        for (const auto& it : g.items)
        {
            auto* io = new juce::DynamicObject();
            io->setProperty("pinId", it.pinId);
            io->setProperty("label", it.label);
            io->setProperty("colour", colourToHex(it.colour));
            io->setProperty("isTrigger", it.isTrigger);
            io->setProperty("hint", it.hint);
            io->setProperty("isEnabled", it.isEnabled);
            items.add(juce::var(io));
        }
        go->setProperty("items", items);
        outGroups.add(juce::var(go));
    }
    o->setProperty("outputGroups", outGroups);

    return juce::var(o);
}

mimo::CanvasNode deserializeNode(const juce::var& v, const juce::File& projectDir)
{
    mimo::CanvasNode n;
    auto* o = v.getDynamicObject();
    if (o == nullptr) return n;

    auto resolvePath = [&](const juce::String& raw) -> juce::String
    {
        if (raw.isEmpty()) return {};
        juce::File f(raw);
        if (f.existsAsFile()) return raw;
        if (projectDir.exists())
        {
            const auto rel = projectDir.getChildFile(raw);
            if (rel.existsAsFile()) return rel.getFullPathName();
        }
        return raw;
    };

    n.id                 = o->getProperty("id").toString();
    n.type               = static_cast<mimo::NodeType>(static_cast<int>(o->getProperty("type")));
    n.label              = o->getProperty("label").toString();
    n.subtitle           = o->getProperty("subtitle").toString();
    n.portBadge          = o->getProperty("portBadge").toString();
    n.pos                = { static_cast<float>(o->getProperty("x")), static_cast<float>(o->getProperty("y")) };
    n.targetPos          = n.pos;
    n.size               = { static_cast<float>(o->getProperty("w")), static_cast<float>(o->getProperty("h")) };
    n.crayonColour       = hexToColour(o->getProperty("colour"));
    n.hasInstrument      = static_cast<bool>(o->getProperty("hasInstrument"));
    n.instrumentName     = o->getProperty("instrumentName").toString();
    n.instrumentEngine   = o->getProperty("instrumentEngine").toString();
    n.isVerticalFlow     = static_cast<bool>(o->getProperty("isVerticalFlow"));
    n.isIntegratedMic    = static_cast<bool>(o->getProperty("isIntegratedMic"));
    n.isIntegratedCamera = static_cast<bool>(o->getProperty("isIntegratedCamera"));
    n.isBypassed         = static_cast<bool>(o->getProperty("isBypassed"));
    n.isDrumAdvanced     = static_cast<bool>(o->getProperty("isDrumAdvanced"));
    n.drumEditVoice      = static_cast<int>(o->getProperty("drumEditVoice"));
    n.drumPresetIdx      = static_cast<int>(o->getProperty("drumPresetIdx"));
    n.hasHardwareInstLink= static_cast<bool>(o->getProperty("hasHardwareInstLink"));
    n.triggerInResetMode = static_cast<bool>(o->getProperty("triggerInResetMode"));
    n.targetNote         = o->hasProperty("targetNote") ? static_cast<int>(o->getProperty("targetNote")) : 60;
    n.toneNumber         = static_cast<int>(o->getProperty("toneNumber"));
    n.bankIndex          = static_cast<int>(o->getProperty("bankIndex"));
    n.sf2FilePath        = resolvePath(o->getProperty("sf2FilePath").toString());
    n.phraseBlockCount   = o->hasProperty("phraseBlockCount") ? static_cast<int>(o->getProperty("phraseBlockCount")) : 4;
    n.mimoModId          = o->getProperty("mimoModId").toString();
    n.showExpertParams   = static_cast<bool>(o->getProperty("showExpertParams"));
    n.sampleFilePath     = resolvePath(o->getProperty("sampleFilePath").toString());
    n.samplerMode        = static_cast<int>(o->getProperty("samplerMode"));
    n.samplerReverse     = static_cast<bool>(o->getProperty("samplerReverse"));
    n.samplerLoop        = static_cast<bool>(o->getProperty("samplerLoop"));
    n.samplerSliceCount  = o->hasProperty("samplerSliceCount") ? static_cast<int>(o->getProperty("samplerSliceCount")) : 8;
    n.granularFreeze     = static_cast<bool>(o->getProperty("granularFreeze"));

    if (auto* pads = o->getProperty("padSamplePaths").getArray())
        for (int i = 0; i < juce::jmin(8, pads->size()); ++i)
            n.padSamplePaths[static_cast<size_t>(i)] = resolvePath((*pads)[i].toString());

    n.visualClipPath      = resolvePath(o->getProperty("visualClipPath").toString());
    n.visualPresetIdx     = static_cast<int>(o->getProperty("visualPresetIdx"));
    n.visualMirror        = static_cast<bool>(o->getProperty("visualMirror"));
    n.visualOutputEnabled = static_cast<bool>(o->getProperty("visualOutputEnabled"));
    n.visualTargetIp      = o->getProperty("visualTargetIp").toString();
    n.visualUniverse      = static_cast<int>(o->getProperty("visualUniverse"));
    n.visualAutoBeat      = o->hasProperty("visualAutoBeat") ? static_cast<bool>(o->getProperty("visualAutoBeat")) : true;

    n.vst3PluginId    = o->getProperty("vst3PluginId").toString();
    n.vst3PluginPath  = o->getProperty("vst3PluginPath").toString();
    n.vst3StateBase64 = o->getProperty("vst3StateBase64").toString();
    n.vst3MacroCount  = o->hasProperty("vst3MacroCount") ? static_cast<int>(o->getProperty("vst3MacroCount")) : 4;
    if (auto* vi = o->getProperty("vst3MacroParamIndices").getArray())
        for (int i = 0; i < juce::jmin(8, vi->size()); ++i)
            n.vst3MacroParamIndices[static_cast<size_t>(i)] = static_cast<int>((*vi)[i]);

    n.luaScriptPath   = resolvePath(o->getProperty("luaScriptPath").toString());
    n.luaScriptInline = o->getProperty("luaScriptInline").toString();
    n.activePatternVariant = o->hasProperty("activePatternVariant") ? juce::jlimit(0, 3, static_cast<int>(o->getProperty("activePatternVariant"))) : 0;
    n.pcKeyboardMode       = o->hasProperty("pcKeyboardMode") ? static_cast<bool>(o->getProperty("pcKeyboardMode")) : true;
    if (auto* vs = o->getProperty("patternVariantSnapshots").getArray())
        for (int i = 0; i < juce::jmin(4, vs->size()); ++i)
            n.patternVariantSnapshots[static_cast<size_t>(i)] = (*vs)[i].toString();

    if (auto* dp = o->getProperty("directParams").getArray())
        for (const auto& kv : *dp) n.directParams.push_back(deserializeKnob(kv));

    if (auto* bl = o->getProperty("innerBlocks").getArray())
    {
        for (const auto& bv : *bl)
        {
            if (auto* bo = bv.getDynamicObject())
            {
                mimo::InnerFaustBlock b;
                b.id        = bo->getProperty("id").toString();
                b.label     = bo->getProperty("label").toString();
                b.faustCode = bo->getProperty("faustCode").toString();
                b.colour    = hexToColour(bo->getProperty("colour"));
                b.isLfo     = static_cast<bool>(bo->getProperty("isLfo"));
                b.pos       = { static_cast<float>(bo->getProperty("x")), static_cast<float>(bo->getProperty("y")) };
                if (auto* bp = bo->getProperty("params").getArray())
                    for (const auto& kv : *bp) b.params.push_back(deserializeKnob(kv));
                n.innerBlocks.push_back(std::move(b));
            }
        }
    }

    if (auto* mChs = o->getProperty("mixerChannels").getArray())
    {
        for (const auto& cv : *mChs)
        {
            if (auto* co = cv.getDynamicObject())
            {
                mimo::MixerChannel ch;
                ch.id                = co->getProperty("id").toString();
                ch.label             = co->getProperty("label").toString();
                ch.volume            = static_cast<float>(co->getProperty("volume"));
                ch.pan               = static_cast<float>(co->getProperty("pan"));
                ch.eqLow             = static_cast<float>(co->getProperty("eqLow"));
                ch.eqMid             = static_cast<float>(co->getProperty("eqMid"));
                ch.eqHigh            = static_cast<float>(co->getProperty("eqHigh"));
                ch.mute              = static_cast<bool>(co->getProperty("mute"));
                ch.solo              = static_cast<bool>(co->getProperty("solo"));
                ch.isAutoMimo        = static_cast<bool>(co->getProperty("isAutoMimo"));
                ch.boundSourceNodeId = co->getProperty("boundSourceNodeId").toString();
                ch.inputPinId        = co->getProperty("inputPinId").toString();
                ch.colour            = hexToColour(co->getProperty("colour"), juce::Colour(0xFFE9B949));
                n.mixerChannels.push_back(std::move(ch));
            }
        }
    }

    if (auto* mods = o->getProperty("modOutputs").getArray())
    {
        for (const auto& mv : *mods)
        {
            if (auto* mo = mv.getDynamicObject())
                n.modOutputs.push_back({ mo->getProperty("key").toString(), mo->getProperty("label").toString(), hexToColour(mo->getProperty("colour")) });
        }
    }

    if (auto* ogs = o->getProperty("outputGroups").getArray())
    {
        for (const auto& gv : *ogs)
        {
            if (auto* go = gv.getDynamicObject())
            {
                mimo::NodeOutputGroup g;
                g.id          = go->getProperty("id").toString();
                g.name        = go->getProperty("name").toString();
                g.parentGroup = go->getProperty("parentGroup").toString();
                g.isExpanded  = static_cast<bool>(go->getProperty("isExpanded"));
                g.isEnabled   = static_cast<bool>(go->getProperty("isEnabled"));
                if (auto* items = go->getProperty("items").getArray())
                {
                    for (const auto& iv : *items)
                    {
                        if (auto* io = iv.getDynamicObject())
                            g.items.push_back({ io->getProperty("pinId").toString(), io->getProperty("label").toString(),
                                                hexToColour(io->getProperty("colour")), static_cast<bool>(io->getProperty("isTrigger")),
                                                io->getProperty("hint").toString(), static_cast<bool>(io->getProperty("isEnabled")) });
                    }
                }
                n.outputGroups.push_back(std::move(g));
            }
        }
    }

    return n;
}

juce::var serializeCable(const mimo::CanvasCable& c)
{
    auto* o = new juce::DynamicObject();
    o->setProperty("id", c.id);
    o->setProperty("sourceNodeId", c.sourceNodeId);
    o->setProperty("sourcePinId", c.sourcePinId);
    o->setProperty("targetNodeId", c.targetNodeId);
    o->setProperty("targetPinId", c.targetPinId);
    o->setProperty("isModulation", c.isModulation);
    o->setProperty("isTrigger", c.isTrigger);
    o->setProperty("isSync", c.isSync);
    o->setProperty("colour", colourToHex(c.colour));
    o->setProperty("isWirelessBus", c.isWirelessBus);
    o->setProperty("busName", c.busName);
    return juce::var(o);
}

mimo::CanvasCable deserializeCable(const juce::var& v)
{
    mimo::CanvasCable c;
    if (auto* o = v.getDynamicObject())
    {
        c.id           = o->getProperty("id").toString();
        c.sourceNodeId = o->getProperty("sourceNodeId").toString();
        c.sourcePinId  = o->getProperty("sourcePinId").toString();
        c.targetNodeId = o->getProperty("targetNodeId").toString();
        c.targetPinId  = o->getProperty("targetPinId").toString();
        c.isModulation = static_cast<bool>(o->getProperty("isModulation"));
        c.isTrigger    = static_cast<bool>(o->getProperty("isTrigger"));
        c.isSync       = static_cast<bool>(o->getProperty("isSync"));
        c.colour       = hexToColour(o->getProperty("colour"), mimo::MiMOLookAndFeel::fountainInk);
        c.isWirelessBus = static_cast<bool>(o->getProperty("isWirelessBus"));
        c.busName       = o->getProperty("busName").toString();
    }
    return c;
}

juce::var serializeGroup(const mimo::CanvasGroup& g)
{
    auto* o = new juce::DynamicObject();
    o->setProperty("id", g.id);
    o->setProperty("name", g.name);
    o->setProperty("x", g.bounds.getX());
    o->setProperty("y", g.bounds.getY());
    o->setProperty("w", g.bounds.getWidth());
    o->setProperty("h", g.bounds.getHeight());
    o->setProperty("colour", colourToHex(g.crayonColour));
    o->setProperty("isCollapsed", g.isCollapsed);
    o->setProperty("isMuted", g.isMuted);
    o->setProperty("isSoloed", g.isSoloed);
    o->setProperty("groupVolume", g.groupVolume);
    o->setProperty("expX", g.expandedBounds.getX());
    o->setProperty("expY", g.expandedBounds.getY());
    o->setProperty("expW", g.expandedBounds.getWidth());
    o->setProperty("expH", g.expandedBounds.getHeight());
    juce::Array<juce::var> mems, nids;
    for (const auto& id : g.memberNodeIds) mems.add(id);
    for (const auto& id : g.nodeIds) nids.add(id);
    o->setProperty("memberNodeIds", mems);
    o->setProperty("nodeIds", nids);
    return juce::var(o);
}

mimo::CanvasGroup deserializeGroup(const juce::var& v)
{
    mimo::CanvasGroup g;
    if (auto* o = v.getDynamicObject())
    {
        g.id     = o->getProperty("id").toString();
        g.name   = o->getProperty("name").toString();
        g.bounds = { static_cast<float>(o->getProperty("x")), static_cast<float>(o->getProperty("y")),
                     static_cast<float>(o->getProperty("w")), static_cast<float>(o->getProperty("h")) };
        g.crayonColour = hexToColour(o->getProperty("colour"), juce::Colour(0xFF8FB996));
        g.colour = g.crayonColour;
        g.isCollapsed = static_cast<bool>(o->getProperty("isCollapsed"));
        g.isMuted = static_cast<bool>(o->getProperty("isMuted"));
        g.isSoloed = static_cast<bool>(o->getProperty("isSoloed"));
        g.groupVolume = o->hasProperty("groupVolume") ? static_cast<float>(o->getProperty("groupVolume")) : 1.0f;
        if (o->hasProperty("expW"))
            g.expandedBounds = { static_cast<float>(o->getProperty("expX")), static_cast<float>(o->getProperty("expY")),
                                 static_cast<float>(o->getProperty("expW")), static_cast<float>(o->getProperty("expH")) };
        if (auto* mems = o->getProperty("memberNodeIds").getArray())
            for (const auto& m : *mems) g.memberNodeIds.push_back(m.toString());
        if (auto* nids = o->getProperty("nodeIds").getArray())
            for (const auto& nid : *nids) g.nodeIds.push_back(nid.toString());
    }
    return g;
}

juce::var serializePolaroid(const mimo::PolaroidItem& pol)
{
    auto* o = new juce::DynamicObject();
    o->setProperty("id", pol.id);
    o->setProperty("autoName", pol.autoName);
    o->setProperty("title", pol.title);
    o->setProperty("timestamp", pol.timestamp);
    o->setProperty("engineType", pol.engineType);
    o->setProperty("bpm", pol.bpm);
    o->setProperty("nodeCount", pol.nodeCount);
    o->setProperty("cableCount", pol.cableCount);
    o->setProperty("modCount", pol.modCount);
    o->setProperty("isValid", pol.isValid);

    juce::Array<juce::var> snNodes, snCables, snGroups;
    for (const auto& n : pol.snapshot.nodes) snNodes.add(serializeNode(n));
    for (const auto& c : pol.snapshot.cables) snCables.add(serializeCable(c));
    for (const auto& g : pol.snapshot.groups) snGroups.add(serializeGroup(g));
    auto* snap = new juce::DynamicObject();
    snap->setProperty("nodes", snNodes);
    snap->setProperty("cables", snCables);
    snap->setProperty("groups", snGroups);
    o->setProperty("snapshot", juce::var(snap));
    return juce::var(o);
}

mimo::PolaroidItem deserializePolaroid(const juce::var& v, const juce::File& projectDir)
{
    mimo::PolaroidItem pol;
    if (auto* o = v.getDynamicObject())
    {
        pol.id         = o->getProperty("id").toString();
        pol.autoName   = o->getProperty("autoName").toString();
        pol.title      = o->getProperty("title").toString();
        pol.timestamp  = o->getProperty("timestamp").toString();
        pol.engineType = o->getProperty("engineType").toString();
        pol.bpm        = static_cast<int>(o->getProperty("bpm"));
        pol.nodeCount  = static_cast<int>(o->getProperty("nodeCount"));
        pol.cableCount = static_cast<int>(o->getProperty("cableCount"));
        pol.modCount   = static_cast<int>(o->getProperty("modCount"));
        pol.isValid    = static_cast<bool>(o->getProperty("isValid"));

        if (auto* snap = o->getProperty("snapshot").getDynamicObject())
        {
            if (auto* na = snap->getProperty("nodes").getArray())
                for (const auto& nv : *na) pol.snapshot.nodes.push_back(deserializeNode(nv, projectDir));
            if (auto* ca = snap->getProperty("cables").getArray())
                for (const auto& cv : *ca) pol.snapshot.cables.push_back(deserializeCable(cv));
            if (auto* ga = snap->getProperty("groups").getArray())
                for (const auto& gv : *ga) pol.snapshot.groups.push_back(deserializeGroup(gv));
        }
    }
    return pol;
}

} // namespace

juce::File SongProjectManager::getDefaultSongsDirectory()
{
    auto dir = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("MiMO_Songs");
    if (!dir.exists()) dir.createDirectory();
    return dir;
}

juce::File SongProjectManager::getAutoSaveFile()
{
    const juce::String localApp = juce::SystemStats::getEnvironmentVariable("LOCALAPPDATA", "C:\\Users\\Utente\\AppData\\Local");
    auto dir = juce::File(localApp).getChildFile("MiMOHub").getChildFile("Autosave");
    if (!dir.exists()) dir.createDirectory();
    return dir.getChildFile("autosave_recovery.mimosong");
}

bool SongProjectManager::hasCrashRecovery()
{
    return getAutoSaveFile().existsAsFile();
}

void SongProjectManager::clearAutoSave()
{
    const auto f = getAutoSaveFile();
    if (f.existsAsFile()) f.deleteFile();
}

bool SongProjectManager::saveSong(mimo::MainComponent& comp, const juce::File& file, juce::String& outErr, bool isAutoSave)
{
    auto* root = new juce::DynamicObject();
    root->setProperty("schemaVersion", 1);
    root->setProperty("app", "MiMO Hub V4");
    root->setProperty("isAutoSave", isAutoSave);
    root->setProperty("savedAtIso", juce::Time::getCurrentTime().toISO8601(true));
    root->setProperty("projectName", isAutoSave ? comp.currentProjectName : file.getFileNameWithoutExtension());
    root->setProperty("versionCounter", comp.projectVersionCounter);
    if (comp.currentProjectFile.existsAsFile())
        root->setProperty("originalPath", comp.currentProjectFile.getFullPathName());

    const auto tSnap = comp.audioEngine.getGlobalTransport().getSnapshot();
    auto* tr = new juce::DynamicObject();
    tr->setProperty("bpm", tSnap.bpm);
    tr->setProperty("timeSigNum", tSnap.timeSigNum);
    tr->setProperty("timeSigDen", tSnap.timeSigDen);
    tr->setProperty("projectKeyRoot", tSnap.projectKeyRoot);
    tr->setProperty("projectScaleIdx", tSnap.projectScaleIdx);
    tr->setProperty("ambientSyncEnabled", tSnap.ambientSyncEnabled);
    tr->setProperty("loopEnabled", tSnap.loopEnabled);
    tr->setProperty("loopStartBar", tSnap.loopStartBar);
    tr->setProperty("loopEndBar", tSnap.loopEndBar);
    tr->setProperty("metronomeEnabled", tSnap.metronomeEnabled);
    tr->setProperty("countInBars", tSnap.countInBars);
    root->setProperty("transport", juce::var(tr));

    auto* cv = new juce::DynamicObject();
    cv->setProperty("offsetX", comp.canvasOffset.x);
    cv->setProperty("offsetY", comp.canvasOffset.y);
    cv->setProperty("zoom", comp.canvasZoom);
    cv->setProperty("fxCounter", comp.fxCounter);
    root->setProperty("canvas", juce::var(cv));

    juce::Array<juce::var> nodesArr, cablesArr, groupsArr;
    for (const auto& n : comp.nodes) nodesArr.add(serializeNode(n));
    for (const auto& c : comp.cables) cablesArr.add(serializeCable(c));
    for (const auto& g : comp.groups) groupsArr.add(serializeGroup(g));
    root->setProperty("nodes", nodesArr);
    root->setProperty("cables", cablesArr);
    root->setProperty("groups", groupsArr);

    auto* liveObj = new juce::DynamicObject();
    liveObj->setProperty("activeSceneSlot", comp.activeSceneSlot);
    juce::Array<juce::var> albumArr, slotsArr;
    for (const auto& pol : comp.photoAlbum) albumArr.add(serializePolaroid(pol));
    for (int i = 0; i < 5; ++i) slotsArr.add(serializePolaroid(comp.sceneSlots[i]));
    liveObj->setProperty("photoAlbum", albumArr);
    liveObj->setProperty("sceneSlots", slotsArr);
    root->setProperty("live", juce::var(liveObj));
    root->setProperty("timeline", comp.timeline.toVar());

    // Salva stato dettagliato Band Buddy (progressioni custom, modo, scale, Pin Lock degli step)
    {
        auto* bbObj = new juce::DynamicObject();
        for (const auto& gn : comp.audioEngine.getGraphNodesSnapshot())
        {
            if (gn->processor == nullptr) continue;
            if (auto* sd = dynamic_cast<mimo::dsp::BuddyStyleDirectorNode*>(gn->processor.get()))
            {
                auto* o = new juce::DynamicObject();
                o->setProperty("kind", "director");
                o->setProperty("style", sd->getStyleIdx());
                o->setProperty("root", sd->getBaseRoot());
                o->setProperty("scale", sd->getScaleIdx());
                o->setProperty("mode", sd->getModeIdx());
                o->setProperty("phraseBars", sd->getPhraseBars());
                o->setProperty("turnaround", sd->isTurnaroundEnabled());
                o->setProperty("swing", sd->getSwing());
                juce::Array<juce::var> offArr, typArr;
                for (int i = 0; i < 4; ++i) { offArr.add(sd->getProgSlotOffset(i)); typArr.add(sd->getProgSlotType(i)); }
                o->setProperty("progOffsets", offArr);
                o->setProperty("progTypes", typArr);
                bbObj->setProperty(gn->id, juce::var(o));
            }
            else if (auto* dr = dynamic_cast<mimo::dsp::BuddyDrummerNode*>(gn->processor.get()))
            {
                auto* o = new juce::DynamicObject();
                o->setProperty("kind", "drummer");
                o->setProperty("follow", dr->getFollowStyle());
                o->setProperty("locked", dr->isPatternLocked());
                juce::Array<juce::var> gArr, lArr;
                for (int t = 0; t < 5; ++t) { gArr.add(static_cast<int>(dr->getTrackGridMask(t))); lArr.add(static_cast<int>(dr->getTrackLockMask(t))); }
                o->setProperty("grid", gArr);
                o->setProperty("locks", lArr);
                bbObj->setProperty(gn->id, juce::var(o));
            }
            else if (auto* ba = dynamic_cast<mimo::dsp::BuddyBassistNode*>(gn->processor.get()))
            {
                auto* o = new juce::DynamicObject();
                o->setProperty("kind", "bassist");
                o->setProperty("follow", ba->getFollowStyle());
                o->setProperty("locked", ba->isPatternLocked());
                o->setProperty("lockMask", static_cast<int>(ba->getStepLockMask()));
                juce::Array<juce::var> dArr;
                for (const int d : ba->getStepDegreesSnapshot()) dArr.add(d);
                o->setProperty("steps", dArr);
                bbObj->setProperty(gn->id, juce::var(o));
            }
            else if (auto* pi = dynamic_cast<mimo::dsp::BuddyPianoNode*>(gn->processor.get()))
            {
                auto* o = new juce::DynamicObject();
                o->setProperty("kind", "piano");
                o->setProperty("follow", pi->getFollowStyle());
                o->setProperty("locked", pi->isPatternLocked());
                o->setProperty("lhBass", pi->getLhBassMode());
                o->setProperty("gridMask", static_cast<int>(pi->getRhythmMask()));
                o->setProperty("lockMask", static_cast<int>(pi->getStepLockMask()));
                bbObj->setProperty(gn->id, juce::var(o));
            }
            else if (auto* gu = dynamic_cast<mimo::dsp::BuddyGuitaristNode*>(gn->processor.get()))
            {
                auto* o = new juce::DynamicObject();
                o->setProperty("kind", "guitarist");
                o->setProperty("follow", gu->getFollowStyle());
                o->setProperty("locked", gu->isPatternLocked());
                o->setProperty("lockMask", static_cast<int>(gu->getStepLockMask()));
                juce::Array<juce::var> sArr;
                for (const int s : gu->getStepsSnapshot()) sArr.add(s);
                o->setProperty("steps", sArr);
                bbObj->setProperty(gn->id, juce::var(o));
            }
            else if (auto* me = dynamic_cast<mimo::dsp::BuddyMelodistNode*>(gn->processor.get()))
            {
                auto* o = new juce::DynamicObject();
                o->setProperty("kind", "melodist");
                o->setProperty("follow", me->getFollowStyle());
                o->setProperty("locked", me->isPatternLocked());
                o->setProperty("lockMask", static_cast<int>(me->getStepLockMask()));
                juce::Array<juce::var> mArr;
                for (const int m : me->getStepMidiSnapshot()) mArr.add(m);
                o->setProperty("steps", mArr);
                bbObj->setProperty(gn->id, juce::var(o));
            }
        }
        root->setProperty("buddyBandState", juce::var(bbObj));
    }

    file.getParentDirectory().createDirectory();
    const juce::String json = juce::JSON::toString(juce::var(root), true);
    if (!file.replaceWithText(json))
    {
        outErr = "Impossibile scrivere il file progetto: " + file.getFullPathName();
        return false;
    }

    if (!isAutoSave)
    {
        comp.currentProjectFile = file;
        comp.currentProjectName = file.getFileNameWithoutExtension();
        comp.projectDirty = false;
        comp.lastKnownTransportRev = comp.audioEngine.getGlobalTransport().getSyncRevision();
        clearAutoSave();
        comp.showProjectToast("Salvato: " + comp.currentProjectName + ".mimosong");
    }
    return true;
}

bool SongProjectManager::loadSong(mimo::MainComponent& comp, const juce::File& file, juce::String& outErr, bool isRecoveryLoad)
{
    if (!file.existsAsFile())
    {
        outErr = "File progetto non trovato.";
        return false;
    }

    const auto parsed = juce::JSON::parse(file.loadFileAsString());
    auto* root = parsed.getDynamicObject();
    if (root == nullptr)
    {
        outErr = "File .mimosong non valido o corrotto.";
        return false;
    }

    const juce::File projectDir = file.getParentDirectory();
    std::vector<mimo::CanvasNode> loadedNodes;
    std::vector<mimo::CanvasCable> loadedCables;
    std::vector<mimo::CanvasGroup> loadedGroups;

    if (auto* na = root->getProperty("nodes").getArray())
        for (const auto& nv : *na) loadedNodes.push_back(deserializeNode(nv, projectDir));
    if (auto* ca = root->getProperty("cables").getArray())
        for (const auto& cv : *ca) loadedCables.push_back(deserializeCable(cv));
    if (auto* ga = root->getProperty("groups").getArray())
        for (const auto& gv : *ga) loadedGroups.push_back(deserializeGroup(gv));

    comp.undoManager.clear();
    comp.clearNodeSelection();
    comp.nodes = std::move(loadedNodes);
    comp.cables = std::move(loadedCables);
    comp.groups = std::move(loadedGroups);

    if (auto* cv = root->getProperty("canvas").getDynamicObject())
    {
        comp.canvasOffset = { static_cast<float>(cv->getProperty("offsetX")), static_cast<float>(cv->getProperty("offsetY")) };
        comp.canvasZoom = juce::jlimit(0.35f, 2.2f, static_cast<float>(cv->getProperty("zoom")));
        if (cv->hasProperty("fxCounter")) comp.fxCounter = static_cast<int>(cv->getProperty("fxCounter"));
    }

    if (auto* tr = root->getProperty("transport").getDynamicObject())
    {
        auto& gt = comp.audioEngine.getGlobalTransport();
        gt.setBpm(static_cast<float>(tr->getProperty("bpm")));
        const int targetNum = static_cast<int>(tr->getProperty("timeSigNum"));
        for (int i = 0; i < 6 && gt.getTimeSigNum() != targetNum; ++i) gt.cycleTimeSignature();
        const int targetRoot = static_cast<int>(tr->getProperty("projectKeyRoot"));
        if (targetRoot != gt.getProjectKeyRoot()) gt.cycleKeyRoot(targetRoot - gt.getProjectKeyRoot());
        const int targetScale = static_cast<int>(tr->getProperty("projectScaleIdx"));
        if (targetScale != gt.getProjectScaleIdx()) gt.cycleScale(targetScale - gt.getProjectScaleIdx());
        if (static_cast<bool>(tr->getProperty("ambientSyncEnabled")) != gt.isAmbientSyncEnabled()) gt.toggleAmbientSync();
    }

    if (auto* liveObj = root->getProperty("live").getDynamicObject())
    {
        comp.activeSceneSlot = juce::jlimit(0, 4, static_cast<int>(liveObj->getProperty("activeSceneSlot")));
        if (auto* aa = liveObj->getProperty("photoAlbum").getArray())
        {
            comp.photoAlbum.clear();
            for (const auto& pv : *aa) comp.photoAlbum.push_back(deserializePolaroid(pv, projectDir));
        }
        if (auto* sa = liveObj->getProperty("sceneSlots").getArray())
        {
            for (int i = 0; i < juce::jmin(5, sa->size()); ++i)
                comp.sceneSlots[i] = deserializePolaroid((*sa)[i], projectDir);
        }
    }

    if (root->hasProperty("timeline"))
    {
        comp.timeline.fromVar(root->getProperty("timeline"));
    }
    else
    {
        comp.timeline.clearAndInitDefaults();
        comp.timeline.importLegacySongMapAndAutomation(
            root->getProperty("songMap"), root->getProperty("automation"));
    }
    comp.syncTimelineTracksWithStudio();
    comp.audioEngine.getTimelinePlaybackEngine().syncFromProject(comp.timeline);

    if (isRecoveryLoad)
    {
        const juce::String origPath = root->getProperty("originalPath").toString();
        comp.currentProjectFile = origPath.isNotEmpty() ? juce::File(origPath) : juce::File();
        comp.currentProjectName = root->getProperty("projectName").toString();
        if (comp.currentProjectName.isEmpty()) comp.currentProjectName = "Progetto Ripristinato";
        comp.projectDirty = true;
    }
    else
    {
        comp.currentProjectFile = file;
        comp.currentProjectName = file.getFileNameWithoutExtension();
        comp.projectVersionCounter = root->hasProperty("versionCounter") ? static_cast<int>(root->getProperty("versionCounter")) : 1;
        comp.projectDirty = false;
    }

    comp.lastKnownTransportRev = comp.audioEngine.getGlobalTransport().getSyncRevision();
    comp.syncAudioRoutes();

    if (auto* bb = root->getProperty("buddyBandState").getDynamicObject())
    {
        for (const auto& gn : comp.audioEngine.getGraphNodesSnapshot())
        {
            if (gn->processor == nullptr || !bb->hasProperty(gn->id)) continue;
            auto* o = bb->getProperty(gn->id).getDynamicObject();
            if (o == nullptr) continue;

            if (auto* sd = dynamic_cast<mimo::dsp::BuddyStyleDirectorNode*>(gn->processor.get()))
            {
                sd->setStyleIdx(static_cast<int>(o->getProperty("style")), false);
                sd->setBaseRoot(static_cast<int>(o->getProperty("root")));
                sd->setScaleIdx(static_cast<int>(o->getProperty("scale")));
                sd->setModeIdx(static_cast<int>(o->getProperty("mode")));
                sd->setPhraseBars(static_cast<int>(o->getProperty("phraseBars")));
                sd->setTurnaroundEnabled(static_cast<bool>(o->getProperty("turnaround")));
                sd->setSwing(static_cast<float>(o->getProperty("swing")));
                if (auto* offArr = o->getProperty("progOffsets").getArray())
                    if (auto* typArr = o->getProperty("progTypes").getArray())
                        for (int i = 0; i < std::min(4, std::min(offArr->size(), typArr->size())); ++i)
                            sd->setProgSlot(i, static_cast<int>((*offArr)[i]), static_cast<int>((*typArr)[i]));
            }
            else if (auto* dr = dynamic_cast<mimo::dsp::BuddyDrummerNode*>(gn->processor.get()))
            {
                dr->setFollowStyle(static_cast<bool>(o->getProperty("follow")));
                dr->setPatternLocked(static_cast<bool>(o->getProperty("locked")));
                if (auto* gArr = o->getProperty("grid").getArray())
                    if (auto* lArr = o->getProperty("locks").getArray())
                        for (int t = 0; t < std::min(5, std::min(gArr->size(), lArr->size())); ++t)
                            dr->restoreUserStepsAndLocks(t, static_cast<uint16_t>(static_cast<int>((*gArr)[t])),
                                                         static_cast<uint16_t>(static_cast<int>((*lArr)[t])));
            }
            else if (auto* ba = dynamic_cast<mimo::dsp::BuddyBassistNode*>(gn->processor.get()))
            {
                ba->setFollowStyle(static_cast<bool>(o->getProperty("follow")));
                ba->setPatternLocked(static_cast<bool>(o->getProperty("locked")));
                std::array<int, 16> degs {};
                if (auto* dArr = o->getProperty("steps").getArray())
                    for (int i = 0; i < std::min(16, dArr->size()); ++i) degs[static_cast<size_t>(i)] = static_cast<int>((*dArr)[i]);
                ba->restoreUserStepsAndLocks(degs, static_cast<uint16_t>(static_cast<int>(o->getProperty("lockMask"))));
            }
            else if (auto* pi = dynamic_cast<mimo::dsp::BuddyPianoNode*>(gn->processor.get()))
            {
                pi->setFollowStyle(static_cast<bool>(o->getProperty("follow")));
                pi->setPatternLocked(static_cast<bool>(o->getProperty("locked")));
                pi->setParameter("lh_bass", static_cast<float>(static_cast<int>(o->getProperty("lhBass"))));
                pi->restoreUserStepsAndLocks(static_cast<uint16_t>(static_cast<int>(o->getProperty("gridMask"))),
                                             static_cast<uint16_t>(static_cast<int>(o->getProperty("lockMask"))));
            }
            else if (auto* gu = dynamic_cast<mimo::dsp::BuddyGuitaristNode*>(gn->processor.get()))
            {
                gu->setFollowStyle(static_cast<bool>(o->getProperty("follow")));
                gu->setPatternLocked(static_cast<bool>(o->getProperty("locked")));
                std::array<int, 16> st {};
                if (auto* sArr = o->getProperty("steps").getArray())
                    for (int i = 0; i < std::min(16, sArr->size()); ++i) st[static_cast<size_t>(i)] = static_cast<int>((*sArr)[i]);
                gu->restoreUserStepsAndLocks(st, static_cast<uint16_t>(static_cast<int>(o->getProperty("lockMask"))));
            }
            else if (auto* me = dynamic_cast<mimo::dsp::BuddyMelodistNode*>(gn->processor.get()))
            {
                me->setFollowStyle(static_cast<bool>(o->getProperty("follow")));
                me->setPatternLocked(static_cast<bool>(o->getProperty("locked")));
                std::array<int, 16> notes {};
                if (auto* mArr = o->getProperty("steps").getArray())
                    for (int i = 0; i < std::min(16, mArr->size()); ++i) notes[static_cast<size_t>(i)] = static_cast<int>((*mArr)[i]);
                me->restoreUserStepsAndLocks(notes, static_cast<uint16_t>(static_cast<int>(o->getProperty("lockMask"))));
            }
        }
    }
    comp.updateHardwareDeviceStates();
    comp.showProjectToast(isRecoveryLoad ? "Sessione precedente ripristinata" : ("Caricato: " + comp.currentProjectName));
    comp.repaint();
    return true;
}

void SongProjectManager::createNewSong(mimo::MainComponent& comp)
{
    comp.undoManager.clear();
    comp.clearNodeSelection();
    comp.nodes.clear();
    comp.cables.clear();
    comp.groups.clear();
    comp.audioEngine.getTimelineRecorder().forceStop(comp.timeline, comp.audioEngine.getGlobalTransport().getContinuousBeatPos());
    comp.timeline.clearAndInitDefaults();
    comp.initDefaultStudioGraph();
    comp.initDefaultLivePresets();
    comp.canvasOffset = { 500.0f, 320.0f };
    comp.canvasZoom = 1.0f;
    comp.currentProjectFile = {};
    comp.currentProjectName = "Nuova Canzone";
    comp.projectVersionCounter = 1;
    comp.projectDirty = false;
    comp.lastKnownTransportRev = comp.audioEngine.getGlobalTransport().getSyncRevision();
    clearAutoSave();
    comp.syncAudioRoutes();
    comp.showProjectToast("Nuovo progetto canzone pronto");
    comp.repaint();
}

bool SongProjectManager::saveNewVersion(mimo::MainComponent& comp, juce::File& outSavedFile, juce::String& outErr)
{
    if (!comp.currentProjectFile.existsAsFile())
        return false;

    ++comp.projectVersionCounter;
    juce::String baseName = comp.currentProjectFile.getFileNameWithoutExtension();
    const int vIdx = baseName.lastIndexOf("_v");
    if (vIdx > 0 && baseName.substring(vIdx + 2).containsOnly("0123456789"))
        baseName = baseName.substring(0, vIdx);

    outSavedFile = comp.currentProjectFile.getParentDirectory().getChildFile(
        baseName + "_v" + juce::String(comp.projectVersionCounter) + ".mimosong");
    return saveSong(comp, outSavedFile, outErr, false);
}

bool SongProjectManager::collectAllAndSave(mimo::MainComponent& comp, const juce::File& targetSongFile, int& outCopiedFiles, juce::String& outErr)
{
    outCopiedFiles = 0;
    const juce::File projDir = targetSongFile.getParentDirectory();
    const juce::File audioDir = projDir.getChildFile("Audio");
    const juce::File visualDir = projDir.getChildFile("Visuals");
    const juce::File scriptDir = projDir.getChildFile("Scripts");

    auto collectFile = [&](juce::String& pathStr, const juce::File& destFolder)
    {
        if (pathStr.isEmpty()) return;
        juce::File src(pathStr);
        if (!src.existsAsFile()) return;
        destFolder.createDirectory();
        const juce::File dst = destFolder.getChildFile(src.getFileName());
        if (src != dst)
        {
            if (!dst.existsAsFile() || src.getSize() != dst.getSize())
            {
                if (src.copyFileTo(dst))
                    ++outCopiedFiles;
            }
        }
        pathStr = dst.getFullPathName();
    };

    for (auto& n : comp.nodes)
    {
        collectFile(n.sampleFilePath, audioDir);
        collectFile(n.sf2FilePath, audioDir);
        for (auto& p : n.padSamplePaths) collectFile(p, audioDir);
        collectFile(n.visualClipPath, visualDir);
        collectFile(n.luaScriptPath, scriptDir);
    }

    const juce::File takesDir = audioDir.getChildFile("Takes");
    for (auto& trk : comp.timeline.tracks)
        for (auto& clip : trk.clips)
            collectFile(clip.audioFilePath, takesDir);

    return saveSong(comp, targetSongFile, outErr, false);
}

void SongProjectManager::promptNewSong(mimo::MainComponent& comp)
{
    if (!comp.projectDirty) { createNewSong(comp); return; }

    juce::AlertWindow::showYesNoCancelBox(
        juce::MessageBoxIconType::QuestionIcon,
        "Nuovo Progetto Canzone",
        "Ci sono modifiche non salvate in \"" + comp.currentProjectName + "\". Vuoi salvare prima di creare un nuovo progetto?",
        "Salva e Nuovo", "Scarta Modifiche", "Annulla", &comp,
        juce::ModalCallbackFunction::create([&comp](int res)
        {
            if (res == 1)
            {
                if (comp.currentProjectFile.existsAsFile())
                {
                    juce::String err;
                    if (saveSong(comp, comp.currentProjectFile, err, false))
                        createNewSong(comp);
                }
                else
                {
                    saveCurrentOrPrompt(comp, true);
                }
            }
            else if (res == 2)
            {
                createNewSong(comp);
            }
        }));
}

void SongProjectManager::promptOpenSong(mimo::MainComponent& comp)
{
    comp.projectFileChooser = std::make_unique<juce::FileChooser>(
        "Apri Progetto Canzone (.mimosong)", getDefaultSongsDirectory(), "*.mimosong");
    comp.projectFileChooser->launchAsync(
        juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [&comp](const juce::FileChooser& chooser)
        {
            const auto f = chooser.getResult();
            comp.projectFileChooser.reset();
            if (!f.existsAsFile()) return;
            juce::String err;
            if (!loadSong(comp, f, err, false))
                comp.showProjectToast("Errore: " + err);
        });
}

void SongProjectManager::saveCurrentOrPrompt(mimo::MainComponent& comp, bool forceSaveAs)
{
    if (!forceSaveAs && comp.currentProjectFile.existsAsFile())
    {
        juce::String err;
        if (!saveSong(comp, comp.currentProjectFile, err, false))
            comp.showProjectToast("Errore: " + err);
        return;
    }

    const auto suggested = getDefaultSongsDirectory().getChildFile(comp.currentProjectName).getChildFile(comp.currentProjectName + ".mimosong");
    comp.projectFileChooser = std::make_unique<juce::FileChooser>(
        "Salva Progetto Canzone (.mimosong)", suggested, "*.mimosong");
    comp.projectFileChooser->launchAsync(
        juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
        [&comp](const juce::FileChooser& chooser)
        {
            auto f = chooser.getResult();
            comp.projectFileChooser.reset();
            if (f == juce::File()) return;
            if (!f.hasFileExtension("mimosong")) f = f.withFileExtension("mimosong");
            juce::String err;
            if (!saveSong(comp, f, err, false))
                comp.showProjectToast("Errore: " + err);
            comp.repaint();
        });
}

void SongProjectManager::promptCollectAllAndSave(mimo::MainComponent& comp)
{
    const auto suggested = comp.currentProjectFile.existsAsFile()
                               ? comp.currentProjectFile
                               : getDefaultSongsDirectory().getChildFile(comp.currentProjectName).getChildFile(comp.currentProjectName + ".mimosong");
    comp.projectFileChooser = std::make_unique<juce::FileChooser>(
        "Collect All & Save - Scegli file .mimosong nella cartella progetto", suggested, "*.mimosong");
    comp.projectFileChooser->launchAsync(
        juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
        [&comp](const juce::FileChooser& chooser)
        {
            auto f = chooser.getResult();
            comp.projectFileChooser.reset();
            if (f == juce::File()) return;
            if (!f.hasFileExtension("mimosong")) f = f.withFileExtension("mimosong");
            int copied = 0;
            juce::String err;
            if (collectAllAndSave(comp, f, copied, err))
                comp.showProjectToast("Collect All: " + juce::String(copied) + " file raccolti & salvati!");
            else
                comp.showProjectToast("Errore Collect All: " + err);
            comp.repaint();
        });
}

void SongProjectManager::confirmQuitIfDirty(mimo::MainComponent& comp, std::function<void(bool shouldQuit)> callback)
{
    if (!comp.projectDirty)
    {
        clearAutoSave();
        callback(true);
        return;
    }

    juce::AlertWindow::showYesNoCancelBox(
        juce::MessageBoxIconType::WarningIcon,
        "Modifiche non salvate",
        "Vuoi salvare \"" + comp.currentProjectName + "\" prima di chiudere MiMO Hub?",
        "Salva ed Esci", "Esci senza Salvare", "Annulla", &comp,
        juce::ModalCallbackFunction::create([&comp, callback](int res)
        {
            if (res == 1)
            {
                if (comp.currentProjectFile.existsAsFile())
                {
                    juce::String err;
                    if (saveSong(comp, comp.currentProjectFile, err, false))
                    {
                        clearAutoSave();
                        callback(true);
                        return;
                    }
                }
                saveCurrentOrPrompt(comp, true);
                callback(false);
            }
            else if (res == 2)
            {
                clearAutoSave();
                callback(true);
            }
            else
            {
                callback(false);
            }
        }));
}

void SongProjectManager::checkCrashRecoveryOnStartup(mimo::MainComponent& comp)
{
    if (!hasCrashRecovery()) return;

    juce::AlertWindow::showOkCancelBox(
        juce::MessageBoxIconType::QuestionIcon,
        "Ripristino Sessione (Auto-Save)",
        "È stato trovato un salvataggio automatico di una sessione chiusa in modo anomalo. Vuoi ripristinarlo?",
        "Ripristina Progetto", "Scarta", &comp,
        juce::ModalCallbackFunction::create([&comp](int res)
        {
            if (res == 1)
            {
                juce::String err;
                loadSong(comp, getAutoSaveFile(), err, true);
            }
            clearAutoSave();
        }));
}

} // namespace mimo::data
