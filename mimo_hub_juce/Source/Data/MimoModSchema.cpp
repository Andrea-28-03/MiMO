#include "MimoModSchema.h"
#include "LibraryManager.h"
#include <algorithm>

namespace mimo::data
{

bool MimoModManifest::hasExpertParameters() const noexcept
{
    for (const auto& p : parameters)
        if (p.tier == ParamTier::Expert)
            return true;
    return false;
}

const MimoParamSpec* MimoModManifest::findParameter(const juce::String& key) const noexcept
{
    for (const auto& p : parameters)
        if (p.key == key)
            return &p;
    return nullptr;
}

int MimoModParser::snapToGrid8(int v) noexcept
{
    return ((v + 4) / 8) * 8;
}

MimoEngineKind MimoModParser::parseEngineKind(const juce::String& s) noexcept
{
    const auto k = s.trim().toLowerCase();
    if (k == "vst3_clap_bridge" || k == "vst3" || k == "clap") return MimoEngineKind::Vst3ClapBridge;
    if (k == "lua_script" || k == "lua")                        return MimoEngineKind::LuaScript;
    if (k == "cmajor_dsp" || k == "cmajor")                     return MimoEngineKind::CmajorDsp;
    if (k == "isf_glsl_shader" || k == "isf" || k == "glsl")    return MimoEngineKind::IsfGlslShader;
    return MimoEngineKind::NativeCpp;
}

juce::String MimoModParser::engineKindToString(MimoEngineKind k)
{
    switch (k)
    {
        case MimoEngineKind::NativeCpp:      return "native_cpp";
        case MimoEngineKind::Vst3ClapBridge: return "vst3_clap_bridge";
        case MimoEngineKind::LuaScript:      return "lua_script";
        case MimoEngineKind::CmajorDsp:      return "cmajor_dsp";
        case MimoEngineKind::IsfGlslShader:  return "isf_glsl_shader";
        default:                             return "native_cpp";
    }
}

ParamTier MimoModParser::parseParamTier(const juce::String& s) noexcept
{
    return s.trim().equalsIgnoreCase("expert") ? ParamTier::Expert : ParamTier::Basic;
}

juce::String MimoModParser::paramTierToString(ParamTier t)
{
    return (t == ParamTier::Expert) ? "expert" : "basic";
}

ParamCurve MimoModParser::parseParamCurve(const juce::String& s) noexcept
{
    const auto k = s.trim().toLowerCase();
    if (k == "exp" || k == "exponential") return ParamCurve::Exp;
    if (k == "log" || k == "logarithmic") return ParamCurve::Log;
    if (k == "stepped" || k == "int")     return ParamCurve::Stepped;
    return ParamCurve::Linear;
}

juce::String MimoModParser::paramCurveToString(ParamCurve c)
{
    switch (c)
    {
        case ParamCurve::Linear:  return "linear";
        case ParamCurve::Exp:     return "exp";
        case ParamCurve::Log:     return "log";
        case ParamCurve::Stepped: return "stepped";
        default:                  return "linear";
    }
}

ControlWidgetKind MimoModParser::parseControlKind(const juce::String& s) noexcept
{
    const auto k = s.trim().toLowerCase();
    if (k == "slider" || k == "fader")       return ControlWidgetKind::Slider;
    if (k == "toggle" || k == "switch")      return ControlWidgetKind::Toggle;
    if (k == "dropdown" || k == "select")    return ControlWidgetKind::Dropdown;
    if (k == "lcd" || k == "lcd_numeric")    return ControlWidgetKind::LcdNumeric;
    if (k == "waveform" || k == "wave")      return ControlWidgetKind::Waveform;
    if (k == "pad" || k == "drum_pad")       return ControlWidgetKind::DrumPad;
    if (k == "vu" || k == "vu_meter")        return ControlWidgetKind::VuMeter;
    if (k == "group" || k == "group_box")    return ControlWidgetKind::GroupBox;
    return ControlWidgetKind::Knob;
}

juce::String MimoModParser::controlKindToString(ControlWidgetKind w)
{
    switch (w)
    {
        case ControlWidgetKind::Knob:       return "knob";
        case ControlWidgetKind::Slider:     return "slider";
        case ControlWidgetKind::Toggle:     return "toggle";
        case ControlWidgetKind::Dropdown:   return "dropdown";
        case ControlWidgetKind::LcdNumeric: return "lcd_numeric";
        case ControlWidgetKind::Waveform:   return "waveform";
        case ControlWidgetKind::DrumPad:    return "drum_pad";
        case ControlWidgetKind::VuMeter:    return "vu_meter";
        case ControlWidgetKind::GroupBox:   return "group_box";
        default:                            return "knob";
    }
}

namespace
{
mimo::PinShapeType resolvePortShape(const juce::String& portId, const juce::String& kind) noexcept
{
    if (kind.equalsIgnoreCase("visual") || kind.equalsIgnoreCase("dmx"))
        return mimo::PinShapeType::VisualHexagon;
    if (kind.equalsIgnoreCase("sync"))
        return mimo::PinShapeType::SyncSquare;
    if (kind.equalsIgnoreCase("midi") || kind.equalsIgnoreCase("note"))
        return mimo::PinShapeType::MidiPentagon;
    if (kind.equalsIgnoreCase("trigger") || kind.equalsIgnoreCase("trig"))
        return mimo::PinShapeType::TriggerDiamond;
    if (kind.equalsIgnoreCase("mod") || kind.equalsIgnoreCase("cv"))
        return mimo::PinShapeType::ModulationTri;
    return mimo::ThemeManager::getCanonicalPinShape(portId);
}

void parsePortArray(const juce::var& arrVar, bool isOutput, std::vector<MimoPortSpec>& outPorts)
{
    if (!arrVar.isArray())
        return;

    for (const auto& item : *arrVar.getArray())
    {
        if (!item.isObject())
            continue;
        MimoPortSpec p;
        p.id = item[juce::Identifier("id")].toString().trim();
        if (p.id.isEmpty())
            continue;
        p.kind = item[juce::Identifier("kind")].toString().trim();
        if (p.kind.isEmpty())
            p.kind = p.id.upToFirstOccurrenceOf(":", false, false);
        p.label = item[juce::Identifier("label")].toString().trim();
        p.isOutput = isOutput;
        p.shapeType = resolvePortShape(p.id, p.kind);
        outPorts.push_back(std::move(p));
    }
}
} // namespace

MimoModManifest MimoModParser::loadFromDirectory(const juce::File& modDir)
{
    MimoModManifest m;
    m.sourceDir = modDir;

    const auto manifestFile = modDir.getChildFile("manifest.json");
    if (!manifestFile.existsAsFile())
    {
        m.validationWarnings.add("manifest.json mancante in " + modDir.getFullPathName());
        return m;
    }

    const auto root = juce::JSON::parse(manifestFile.loadFileAsString());
    if (!root.isObject())
    {
        m.validationWarnings.add("JSON non valido in " + manifestFile.getFullPathName());
        return m;
    }

    m.schemaVersion = root.hasProperty("schema_version") ? root[juce::Identifier("schema_version")].toString() : "4.0";
    m.id            = root[juce::Identifier("id")].toString().trim();
    m.name          = root[juce::Identifier("name")].toString().trim();
    m.family        = mimo::ThemeManager::parseFamilyString(root[juce::Identifier("family")].toString());
    m.engine        = parseEngineKind(root[juce::Identifier("engine")].toString());
    m.entry         = root[juce::Identifier("entry")].toString().trim();
    m.summary       = root[juce::Identifier("summary")].toString().trim();

    if (m.id.isEmpty())
        m.id = modDir.getFileNameWithoutExtension();
    if (m.name.isEmpty())
        m.name = m.id;

    const auto portsVar = root[juce::Identifier("ports")];
    if (portsVar.isObject())
    {
        parsePortArray(portsVar[juce::Identifier("inputs")],  false, m.inputs);
        parsePortArray(portsVar[juce::Identifier("outputs")], true,  m.outputs);
    }

    const auto paramsVar = root[juce::Identifier("parameters")];
    if (paramsVar.isArray())
    {
        for (const auto& pv : *paramsVar.getArray())
        {
            if (!pv.isObject())
                continue;
            MimoParamSpec ps;
            ps.key   = pv[juce::Identifier("key")].toString().trim();
            if (ps.key.isEmpty())
                continue;
            ps.label = pv[juce::Identifier("label")].toString().trim();
            if (ps.label.isEmpty())
                ps.label = ps.key;
            ps.tier        = parseParamTier(pv[juce::Identifier("tier")].toString());
            ps.control     = parseControlKind(pv[juce::Identifier("control")].toString());
            ps.minVal      = pv.hasProperty("min")     ? static_cast<float>(pv[juce::Identifier("min")])     : 0.0f;
            ps.maxVal      = pv.hasProperty("max")     ? static_cast<float>(pv[juce::Identifier("max")])     : 1.0f;
            ps.defaultVal  = pv.hasProperty("default") ? static_cast<float>(pv[juce::Identifier("default")]) : ps.minVal;
            ps.unit        = pv[juce::Identifier("unit")].toString();
            ps.curve       = parseParamCurve(pv[juce::Identifier("curve")].toString());
            ps.modulatable = pv.hasProperty("modulatable") ? static_cast<bool>(pv[juce::Identifier("modulatable")]) : true;
            ps.description = pv[juce::Identifier("description")].toString();

            const auto opts = pv[juce::Identifier("options")];
            if (opts.isArray())
            {
                for (const auto& ov : *opts.getArray())
                    ps.options.add(ov.toString());
            }

            m.parameters.push_back(std::move(ps));
        }
    }

    auto macrosVar = root[juce::Identifier("console_macros")];
    if (!macrosVar.isArray())
        macrosVar = root[juce::Identifier("rockpi_macros")];
    if (macrosVar.isArray())
    {
        for (const auto& mv : *macrosVar.getArray())
            m.rockpiMacros.addIfNotAlreadyThere(mv.toString().trim());
    }

    const auto layoutFile = modDir.getChildFile("layout.json");
    bool loadedLayout = false;
    if (layoutFile.existsAsFile())
    {
        const auto lRoot = juce::JSON::parse(layoutFile.loadFileAsString());
        if (lRoot.isObject())
        {
            if (lRoot.hasProperty("width_units"))  m.layout.widthUnits  = static_cast<int>(lRoot[juce::Identifier("width_units")]);
            if (lRoot.hasProperty("height_units")) m.layout.heightUnits = static_cast<int>(lRoot[juce::Identifier("height_units")]);
            if (lRoot.hasProperty("grid_step_px")) m.layout.gridStepPx  = static_cast<int>(lRoot[juce::Identifier("grid_step_px")]);

            const auto wArr = lRoot[juce::Identifier("widgets")];
            if (wArr.isArray())
            {
                for (const auto& wv : *wArr.getArray())
                {
                    if (!wv.isObject())
                        continue;
                    MimoLayoutWidget w;
                    w.id       = wv[juce::Identifier("id")].toString().trim();
                    w.paramKey = wv[juce::Identifier("param")].toString().trim();
                    w.control  = parseControlKind(wv[juce::Identifier("control")].toString());
                    w.label    = wv[juce::Identifier("label")].toString().trim();
                    w.x        = static_cast<int>(wv[juce::Identifier("x")]);
                    w.y        = static_cast<int>(wv[juce::Identifier("y")]);
                    w.w        = static_cast<int>(wv[juce::Identifier("w")]);
                    w.h        = static_cast<int>(wv[juce::Identifier("h")]);
                    if (w.id.isEmpty())
                        w.id = w.paramKey.isNotEmpty() ? ("w_" + w.paramKey) : ("w_" + juce::String(m.layout.widgets.size()));
                    m.layout.widgets.push_back(std::move(w));
                }
                loadedLayout = !m.layout.widgets.empty();
            }
        }
    }

    if (!loadedLayout)
        autoGenerateLayout(m);

    m.isValid = true;
    validateAndSanitize(m);
    return m;
}

void MimoModParser::autoGenerateLayout(MimoModManifest& manifest)
{
    manifest.layout.widgets.clear();
    manifest.layout.gridStepPx = 8;

    const int nParams = static_cast<int>(manifest.parameters.size());
    const int cols = juce::jlimit(2, 4, nParams > 0 ? std::min(4, nParams) : 2);
    manifest.layout.widthUnits = juce::jlimit(2, 4, (cols <= 2) ? 2 : 3);
    manifest.layout.heightUnits = juce::jlimit(1, 4, (nParams <= 4) ? 2 : 3);

    int curX = 16;
    int curY = 48;
    int col = 0;

    for (const auto& p : manifest.parameters)
    {
        MimoLayoutWidget w;
        w.id = "w_" + p.key;
        w.paramKey = p.key;
        w.control = p.control;
        w.label = p.label;
        w.x = snapToGrid8(curX);
        w.y = snapToGrid8(curY);
        w.w = 72;
        w.h = (p.control == ControlWidgetKind::Toggle || p.control == ControlWidgetKind::Dropdown) ? 40 : 80;
        manifest.layout.widgets.push_back(std::move(w));

        col++;
        if (col >= cols)
        {
            col = 0;
            curX = 16;
            curY += 88;
        }
        else
        {
            curX += 80;
        }
    }

    MimoLayoutWidget vu;
    vu.id = "w_vu";
    vu.control = ControlWidgetKind::VuMeter;
    vu.label = "Signal";
    vu.x = 16;
    vu.y = snapToGrid8(curY + (col > 0 ? 88 : 0));
    vu.w = (manifest.layout.widthUnits * 112) - 32;
    vu.h = 8;
    manifest.layout.widgets.push_back(std::move(vu));
}

void MimoModParser::validateAndSanitize(MimoModManifest& manifest)
{
    manifest.layout.widthUnits  = juce::jlimit(1, 4, manifest.layout.widthUnits);
    manifest.layout.heightUnits = juce::jlimit(1, 4, manifest.layout.heightUnits);
    manifest.layout.gridStepPx  = 8;

    // Chiavi parametri univoche e range validi
    juce::StringArray seenKeys;
    std::vector<MimoParamSpec> cleanParams;
    for (auto p : manifest.parameters)
    {
        if (seenKeys.contains(p.key))
        {
            manifest.validationWarnings.add("Chiave parametro duplicata rimossa: " + p.key);
            continue;
        }
        seenKeys.add(p.key);
        if (p.maxVal <= p.minVal)
            p.maxVal = p.minVal + 1.0f;
        p.defaultVal = juce::jlimit(p.minVal, p.maxVal, p.defaultVal);
        cleanParams.push_back(std::move(p));
    }
    manifest.parameters = std::move(cleanParams);

    // Max 8 macro Rock Pi valide
    juce::StringArray validMacros;
    for (const auto& mk : manifest.rockpiMacros)
    {
        if (validMacros.size() >= 8)
            break;
        if (seenKeys.contains(mk))
            validMacros.addIfNotAlreadyThere(mk);
    }
    if (validMacros.isEmpty())
    {
        for (const auto& p : manifest.parameters)
        {
            if (validMacros.size() >= 8)
                break;
            if (p.tier == ParamTier::Basic)
                validMacros.add(p.key);
        }
    }
    manifest.rockpiMacros = std::move(validMacros);

    // Snap widget su griglia 8px
    for (auto& w : manifest.layout.widgets)
    {
        w.x = std::max(8, snapToGrid8(w.x));
        w.y = std::max(32, snapToGrid8(w.y));
        w.w = std::max(24, snapToGrid8(w.w));
        w.h = std::max(8, snapToGrid8(w.h));
    }
}

juce::String MimoModParser::toManifestJson(const MimoModManifest& m)
{
    auto* root = new juce::DynamicObject();
    root->setProperty("schema_version", m.schemaVersion);
    root->setProperty("id", m.id);
    root->setProperty("name", m.name);
    root->setProperty("family", mimo::ThemeManager::familyToString(m.family));
    root->setProperty("engine", engineKindToString(m.engine));
    root->setProperty("entry", m.entry);
    root->setProperty("summary", m.summary);

    auto makePortArr = [](const std::vector<MimoPortSpec>& list)
    {
        juce::Array<juce::var> arr;
        for (const auto& p : list)
        {
            auto* po = new juce::DynamicObject();
            po->setProperty("id", p.id);
            po->setProperty("kind", p.kind);
            if (p.label.isNotEmpty())
                po->setProperty("label", p.label);
            arr.add(juce::var(po));
        }
        return arr;
    };

    auto* portsObj = new juce::DynamicObject();
    portsObj->setProperty("inputs", makePortArr(m.inputs));
    portsObj->setProperty("outputs", makePortArr(m.outputs));
    root->setProperty("ports", juce::var(portsObj));

    juce::Array<juce::var> paramsArr;
    for (const auto& p : m.parameters)
    {
        auto* po = new juce::DynamicObject();
        po->setProperty("key", p.key);
        po->setProperty("label", p.label);
        po->setProperty("tier", paramTierToString(p.tier));
        po->setProperty("control", controlKindToString(p.control));
        po->setProperty("min", p.minVal);
        po->setProperty("max", p.maxVal);
        po->setProperty("default", p.defaultVal);
        po->setProperty("unit", p.unit);
        po->setProperty("curve", paramCurveToString(p.curve));
        po->setProperty("modulatable", p.modulatable);
        po->setProperty("description", p.description);
        if (!p.options.isEmpty())
        {
            juce::Array<juce::var> opts;
            for (const auto& o : p.options)
                opts.add(o);
            po->setProperty("options", opts);
        }
        paramsArr.add(juce::var(po));
    }
    root->setProperty("parameters", paramsArr);

    juce::Array<juce::var> macroArr;
    for (const auto& mk : m.rockpiMacros)
        macroArr.add(mk);
    root->setProperty("console_macros", macroArr);
    root->setProperty("rockpi_macros", macroArr);

    return juce::JSON::toString(juce::var(root), false);
}

juce::String MimoModParser::toLayoutJson(const MimoModLayout& layout)
{
    auto* root = new juce::DynamicObject();
    root->setProperty("width_units", layout.widthUnits);
    root->setProperty("height_units", layout.heightUnits);
    root->setProperty("grid_step_px", layout.gridStepPx);

    juce::Array<juce::var> wArr;
    for (const auto& w : layout.widgets)
    {
        auto* wo = new juce::DynamicObject();
        wo->setProperty("id", w.id);
        if (w.paramKey.isNotEmpty())
            wo->setProperty("param", w.paramKey);
        wo->setProperty("control", controlKindToString(w.control));
        if (w.label.isNotEmpty())
            wo->setProperty("label", w.label);
        wo->setProperty("x", w.x);
        wo->setProperty("y", w.y);
        wo->setProperty("w", w.w);
        wo->setProperty("h", w.h);
        wArr.add(juce::var(wo));
    }
    root->setProperty("widgets", wArr);

    return juce::JSON::toString(juce::var(root), false);
}

MimoModRegistry& MimoModRegistry::instance()
{
    static MimoModRegistry reg;
    return reg;
}

MimoModRegistry::MimoModRegistry()
{
    rescan();
}

std::vector<juce::File> MimoModRegistry::discoverModuleDirs() const
{
    std::vector<juce::File> roots;
    const auto exeDir = juce::File::getSpecialLocation(juce::File::currentApplicationFile).getParentDirectory();
    const auto cwd    = juce::File::getCurrentWorkingDirectory();

    roots.push_back(exeDir.getChildFile("Resources/modules"));
    roots.push_back(cwd.getChildFile("Resources/modules"));
    roots.push_back(cwd.getChildFile("mimo_hub_juce/Resources/modules"));
    roots.push_back(exeDir.getParentDirectory().getParentDirectory().getParentDirectory().getChildFile("Resources/modules"));

    for (const auto& cd : LibraryManager::instance().getFolders(LibraryAssetKind::Community))
    {
        const juce::File f(cd);
        if (f.isDirectory())
            roots.push_back(f);
    }

    std::vector<juce::File> modDirs;
    juce::StringArray seen;
    for (const auto& r : roots)
    {
        if (!r.isDirectory())
            continue;
        for (const auto& sub : r.findChildFiles(juce::File::findDirectories, true, "*.mimomod"))
        {
            const auto norm = sub.getFullPathName().toLowerCase();
            if (!seen.contains(norm))
            {
                seen.add(norm);
                modDirs.push_back(sub);
            }
        }
    }
    return modDirs;
}

void MimoModRegistry::rescan()
{
    std::vector<MimoModManifest> loaded;
    juce::StringArray seenIds;

    for (const auto& dir : discoverModuleDirs())
    {
        auto m = MimoModParser::loadFromDirectory(dir);
        if (m.isValid && !seenIds.contains(m.id))
        {
            seenIds.add(m.id);
            loaded.push_back(std::move(m));
        }
    }

    const std::lock_guard<std::mutex> lock(mutex);
    manifests = std::move(loaded);
}

void MimoModRegistry::registerManifest(MimoModManifest manifest)
{
    MimoModParser::validateAndSanitize(manifest);
    const std::lock_guard<std::mutex> lock(mutex);
    for (auto& existing : manifests)
    {
        if (existing.id == manifest.id)
        {
            existing = std::move(manifest);
            return;
        }
    }
    manifests.push_back(std::move(manifest));
}

std::optional<MimoModManifest> MimoModRegistry::findById(const juce::String& modId) const
{
    const std::lock_guard<std::mutex> lock(mutex);
    for (const auto& m : manifests)
        if (m.id == modId)
            return m;
    return std::nullopt;
}

std::vector<MimoModManifest> MimoModRegistry::getAllManifests() const
{
    const std::lock_guard<std::mutex> lock(mutex);
    return manifests;
}

bool MimoModRegistry::contains(const juce::String& modId) const
{
    const std::lock_guard<std::mutex> lock(mutex);
    for (const auto& m : manifests)
        if (m.id == modId)
            return true;
    return false;
}

} // namespace mimo::data
