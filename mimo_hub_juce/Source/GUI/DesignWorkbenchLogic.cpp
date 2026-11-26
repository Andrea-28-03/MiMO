#include "DesignWorkbenchLogic.h"
#include "DesignWorkbenchView.h"
#include "../Data/LibraryManager.h"
#include "MainComponent.h"
#include "PresetCatalog.h"
#include "AutoModuleRenderer.h"
#include "ThemeManager.h"
#include <algorithm>
#include <cmath>

namespace mimo
{

namespace
{
mimo::ModuleFamily classifyCatalogItem(const CatalogItem& it) noexcept
{
    if (it.id.startsWith("hw-") || it.id == "integrated-mic")
        return mimo::ModuleFamily::InputSensor;
    if (it.isEffect || it.id.startsWith("fx-"))
        return mimo::ModuleFamily::Effect;
    if (it.id.contains("mixer") || it.id.startsWith("track-") || it.id.contains("looper") || it.id.contains("submaster"))
        return mimo::ModuleFamily::MixOutput;
    if (CanvasGraphHelper::isUtilityNodeId(it.id))
        return mimo::ModuleFamily::TempoBuddy;
    return mimo::ModuleFamily::Instrument;
}

void buildCanonicalPortsForFamily(mimo::ModuleFamily fam, bool keepRhythmic,
                                  std::vector<mimo::data::MimoPortSpec>& inputs,
                                  std::vector<mimo::data::MimoPortSpec>& outputs)
{
    inputs.clear();
    outputs.clear();
    switch (fam)
    {
        case mimo::ModuleFamily::InputSensor:
            outputs.push_back({ "mod:out", "mod", "CV Out", true, mimo::PinShapeType::ModulationTri });
            break;
        case mimo::ModuleFamily::Instrument:
            inputs.push_back({ "midi:in", "midi", "MIDI", false, mimo::PinShapeType::MidiPentagon });
            inputs.push_back({ "trigger:in", "trigger", "TRIG", false, mimo::PinShapeType::TriggerDiamond });
            outputs.push_back({ "audio:out", "audio", "OUT", true, mimo::PinShapeType::AudioCircle });
            break;
        case mimo::ModuleFamily::Effect:
            inputs.push_back({ "audio:in", "audio", "IN", false, mimo::PinShapeType::AudioCircle });
            outputs.push_back({ "audio:out", "audio", "OUT", true, mimo::PinShapeType::AudioCircle });
            break;
        case mimo::ModuleFamily::TempoBuddy:
            inputs.push_back({ "sync:bpm", "sync", "BPM", false, mimo::PinShapeType::SyncSquare });
            outputs.push_back({ "sync:bpm", "sync", "SYNC", true, mimo::PinShapeType::SyncSquare });
            outputs.push_back({ "trigger:out", "trigger", "TRIG", true, mimo::PinShapeType::TriggerDiamond });
            break;
        case mimo::ModuleFamily::MixOutput:
            inputs.push_back({ "audio:in", "audio", "IN", false, mimo::PinShapeType::AudioCircle });
            outputs.push_back({ "audio:out", "audio", "OUT", true, mimo::PinShapeType::AudioCircle });
            break;
        case mimo::ModuleFamily::VisualLight:
            inputs.push_back({ "mod:in", "mod", "MOD", false, mimo::PinShapeType::ModulationTri });
            outputs.push_back({ "visual:out", "visual", "VIS", true, mimo::PinShapeType::VisualHexagon });
            break;
    }

    if (keepRhythmic && fam != mimo::ModuleFamily::TempoBuddy)
        inputs.push_back({ "sync:bpm", "sync", "BPM", false, mimo::PinShapeType::SyncSquare });
}

bool widgetsOverlap(const mimo::data::MimoLayoutWidget& a, const mimo::data::MimoLayoutWidget& b) noexcept
{
    const juce::Rectangle<int> ra(a.x, a.y, a.w, a.h);
    const juce::Rectangle<int> rb(b.x, b.y, b.w, b.h);
    return ra.expanded(6, 10).intersects(rb);
}

void placeWidgetWithoutOverlap(mimo::data::MimoModManifest& m, mimo::data::MimoLayoutWidget& target, int ignoreIdx = -1)
{
    using K = mimo::data::ControlWidgetKind;
    if (target.control == K::GroupBox || target.control == K::VuMeter)
        return;

    const int padX = m.inputs.empty() ? 0 : 16;
    const int rightPad = m.outputs.empty() ? 16 : 48;
    const int innerW = std::max(264, m.layout.widthUnits * 112) - padX - rightPad;
    const int maxX = std::max(8, innerW - target.w);

    auto hitsAny = [&](const mimo::data::MimoLayoutWidget& cand) noexcept
    {
        for (int i = 0; i < static_cast<int>(m.layout.widgets.size()); ++i)
        {
            if (i == ignoreIdx)
                continue;
            const auto& ex = m.layout.widgets[static_cast<size_t>(i)];
            if (ex.control == K::GroupBox || ex.control == K::VuMeter)
                continue;
            if (widgetsOverlap(cand, ex))
                return true;
        }
        return false;
    };

    if (!hitsAny(target) && target.x >= 8 && target.y >= 40)
        return;

    for (int testY = 48; testY <= 720; testY += 8)
    {
        for (int testX = 8; testX <= maxX; testX += 8)
        {
            target.x = testX;
            target.y = testY;
            if (!hitsAny(target))
                return;
        }
    }
}

juce::String makeDefaultWidgetLabel(mimo::data::ControlWidgetKind k, int num)
{
    using K = mimo::data::ControlWidgetKind;
    switch (k)
    {
        case K::Knob:       return "Param " + juce::String(num);
        case K::Slider:     return "Fader " + juce::String(num);
        case K::Toggle:     return "Switch " + juce::String(num);
        case K::Dropdown:   return "Modo " + juce::String(num);
        case K::LcdNumeric: return "Val " + juce::String(num);
        case K::Waveform:   return "Onda";
        case K::DrumPad:    return "Pad " + juce::String(num);
        case K::VuMeter:    return "Livello";
        case K::GroupBox:   return "Gruppo " + juce::String(num);
        default:            return "Ctrl " + juce::String(num);
    }
}

juce::String makeDefaultWidgetKeyPrefix(mimo::data::ControlWidgetKind k)
{
    using K = mimo::data::ControlWidgetKind;
    switch (k)
    {
        case K::Knob:       return "knob";
        case K::Slider:     return "slider";
        case K::Toggle:     return "switch";
        case K::Dropdown:   return "mode";
        case K::LcdNumeric: return "steps";
        case K::DrumPad:    return "pad";
        default:            return "ctrl";
    }
}
} // namespace

std::vector<DesignModuleListEntry> DesignWorkbenchLogic::buildModuleList(const MainComponent& comp)
{
    std::vector<DesignModuleListEntry> list;
    juce::StringArray seen;

    for (const auto& m : mimo::data::MimoModRegistry::instance().getAllManifests())
    {
        seen.add(m.id);
        list.push_back({ m.id, m.name, m.family, true, ".mimomod v" + m.schemaVersion });
    }

    auto appendCatalog = [&](const std::vector<CatalogItem>& cat)
    {
        for (const auto& it : cat)
        {
            if (seen.contains(it.id))
                continue;
            seen.add(it.id);
            list.push_back({ it.id, it.name, classifyCatalogItem(it), false, it.subCategory.isNotEmpty() ? it.subCategory : it.category });
        }
    };

    appendCatalog(PresetCatalog::getHardwareCatalog());
    appendCatalog(comp.instrumentCatalog);
    appendCatalog(comp.effectCatalog);
    appendCatalog(comp.utilityCatalog);
    return list;
}

mimo::data::MimoModManifest DesignWorkbenchLogic::loadOrSynthesizeManifest(const MainComponent& comp, const juce::String& modId)
{
    if (const auto existing = mimo::data::MimoModRegistry::instance().findById(modId); existing.has_value())
        return *existing;

    return buildFactoryDefaultManifest(comp, modId, mimo::ModuleFamily::Instrument);
}

mimo::data::MimoModManifest DesignWorkbenchLogic::createTemplateManifest(mimo::ModuleFamily family)
{
    mimo::data::MimoModManifest m;
    m.schemaVersion = "4.0";
    m.family = family;
    m.isValid = true;

    const juce::String tag = ThemeManager::familyToString(family);
    const int stamp = static_cast<int>(juce::Time::currentTimeMillis() % 1000);
    m.id = "mod." + tag + ".custom-" + juce::String(stamp);

    switch (family)
    {
        case mimo::ModuleFamily::InputSensor:
            m.name = "Nuovo Sensore CV";
            m.engine = mimo::data::MimoEngineKind::LuaScript;
            m.entry = "engine.lua";
            m.summary = "Trasforma ingressi fisici o controller in modulazione continua.";
            break;
        case mimo::ModuleFamily::Instrument:
            m.name = "Nuovo Strumento";
            m.engine = mimo::data::MimoEngineKind::CmajorDsp;
            m.entry = "engine.cmajor";
            m.summary = "Sintetizzatore polifonico controllato da note e trigger.";
            break;
        case mimo::ModuleFamily::Effect:
            m.name = "Nuovo Effetto Audio";
            m.engine = mimo::data::MimoEngineKind::CmajorDsp;
            m.entry = "engine.cmajor";
            m.summary = "Processore audio stereo con mix Dry/Wet modulabile.";
            break;
        case mimo::ModuleFamily::TempoBuddy:
            m.name = "Nuovo Buddy Ritmico";
            m.engine = mimo::data::MimoEngineKind::LuaScript;
            m.entry = "engine.lua";
            m.summary = "Generatore ritmico e melodico sincronizzato al Master BPM.";
            break;
        case mimo::ModuleFamily::MixOutput:
            m.name = "Nuovo Modulo Mix";
            m.engine = mimo::data::MimoEngineKind::NativeCpp;
            m.summary = "Canale di somma e controllo dinamico verso Master Out.";
            break;
        case mimo::ModuleFamily::VisualLight:
            m.name = "Nuovo Shader Visual";
            m.engine = mimo::data::MimoEngineKind::IsfGlslShader;
            m.entry = "shader.fs";
            m.summary = "Effetto visuale ISF/GLSL reattivo al suono ed ai sensori.";
            break;
    }

    buildCanonicalPortsForFamily(family, false, m.inputs, m.outputs);

    if (family == mimo::ModuleFamily::Effect || family == mimo::ModuleFamily::MixOutput)
    {
        m.parameters.push_back({ "mix", "Mix Dry/Wet", mimo::data::ParamTier::Basic, mimo::data::ControlWidgetKind::Slider,
                                 0.0f, 100.0f, 50.0f, "%", mimo::data::ParamCurve::Linear, true,
                                 "Bilanciamento tra segnale originale ed elaborato.", {} });
    }
    m.parameters.push_back({ "tone", "Timbro", mimo::data::ParamTier::Basic, mimo::data::ControlWidgetKind::Knob,
                             0.0f, 100.0f, 60.0f, "%", mimo::data::ParamCurve::Linear, true,
                             "Carattere timbrico principale del modulo.", {} });
    m.parameters.push_back({ "level", "Livello", mimo::data::ParamTier::Basic, mimo::data::ControlWidgetKind::Knob,
                             0.0f, 150.0f, 100.0f, "%", mimo::data::ParamCurve::Linear, true,
                             "Volume di uscita del modulo.", {} });

    mimo::data::MimoModParser::autoGenerateLayout(m);
    mimo::data::MimoModParser::validateAndSanitize(m);
    return m;
}

juce::Point<float> DesignWorkbenchLogic::computeCanvasCardSize(const mimo::data::MimoModManifest& m, bool showExpert)
{
    return AutoModuleRenderer::computeCardSize(m, showExpert);
}

void DesignWorkbenchLogic::clampAndSnapWidget(mimo::data::MimoModManifest& m, mimo::data::MimoLayoutWidget& w, bool showExpert)
{
    juce::ignoreUnused(showExpert);
    using K = mimo::data::ControlWidgetKind;
    int minW = 32;
    int minH = 32;
    if (w.control == K::DrumPad)
    {
        minW = 48;
        minH = 48;
    }
    else if (w.control == K::VuMeter)
    {
        minW = 32;
        minH = 8;
    }
    else if (w.control == K::GroupBox)
    {
        minW = 48;
        minH = 48;
    }
    else if (w.control == K::Knob)
    {
        minW = 48;
        minH = 64;
    }
    else if (w.control == K::Slider)
    {
        minW = 40;
        minH = 40;
    }

    w.w = std::max(minW, mimo::data::MimoModParser::snapToGrid8(w.w));
    w.h = std::max(minH, mimo::data::MimoModParser::snapToGrid8(w.h));

    const int padX = m.inputs.empty() ? 0 : 16;
    const int rightPad = m.outputs.empty() ? 16 : 48;
    const int maxUnitW = 4 * 112;
    int curInnerW = std::max(264, m.layout.widthUnits * 112) - padX - rightPad;

    w.x = std::max(8, mimo::data::MimoModParser::snapToGrid8(w.x));
    if (w.x + w.w > curInnerW && m.layout.widthUnits < 4)
    {
        m.layout.widthUnits = juce::jlimit(1, 4, ((w.x + w.w + padX + rightPad + 111) / 112));
        curInnerW = std::max(264, m.layout.widthUnits * 112) - padX - rightPad;
    }
    const int maxAllowedX = std::max(8, mimo::data::MimoModParser::snapToGrid8(std::max(curInnerW, maxUnitW - padX - rightPad) - w.w));
    w.x = juce::jlimit(8, maxAllowedX, w.x);
    w.y = juce::jlimit(40, 720, mimo::data::MimoModParser::snapToGrid8(w.y));
}

void DesignWorkbenchLogic::syncCardUnitsToWidgets(mimo::data::MimoModManifest& m)
{
    const int padX = m.inputs.empty() ? 0 : 16;
    const int rightPad = m.outputs.empty() ? 24 : 48;
    int maxRight = 0;
    int maxBottom = 0;
    for (const auto& w : m.layout.widgets)
    {
        if (w.control == mimo::data::ControlWidgetKind::VuMeter)
            continue;
        maxRight = std::max(maxRight, w.x + w.w + padX + rightPad);
        maxBottom = std::max(maxBottom, w.y + w.h + 24);
    }
    if (maxRight > m.layout.widthUnits * 112)
        m.layout.widthUnits = juce::jlimit(1, 4, (maxRight + 111) / 112);
    if (maxBottom > m.layout.heightUnits * 100)
        m.layout.heightUnits = juce::jlimit(1, 4, (maxBottom + 99) / 100);
}

void DesignWorkbenchLogic::resolveWidgetCollisions(mimo::data::MimoModManifest& m, int movedIdx, int& inOutOrigX, int& inOutOrigY)
{
    using K = mimo::data::ControlWidgetKind;
    auto isMovableControl = [](const mimo::data::MimoLayoutWidget& w) noexcept
    {
        return w.control != K::GroupBox && w.control != K::VuMeter;
    };

    const int n = static_cast<int>(m.layout.widgets.size());
    const int padX = m.inputs.empty() ? 0 : 16;
    const int rightPad = m.outputs.empty() ? 16 : 48;
    const int innerW = std::max(264, m.layout.widthUnits * 112) - padX - rightPad;

    // 1. Tentativo di Swap deterministico se l'elemento spostato va sopra ad un altro controllo
    if (movedIdx >= 0 && movedIdx < n && isMovableControl(m.layout.widgets[static_cast<size_t>(movedIdx)]))
    {
        const auto& moved = m.layout.widgets[static_cast<size_t>(movedIdx)];
        for (int i = 0; i < n; ++i)
        {
            if (i == movedIdx || !isMovableControl(m.layout.widgets[static_cast<size_t>(i)]))
                continue;
            auto& other = m.layout.widgets[static_cast<size_t>(i)];
            if (!widgetsOverlap(moved, other))
                continue;

            mimo::data::MimoLayoutWidget candidate = other;
            candidate.x = std::max(8, mimo::data::MimoModParser::snapToGrid8(inOutOrigX));
            candidate.y = std::max(40, mimo::data::MimoModParser::snapToGrid8(inOutOrigY));
            clampAndSnapWidget(m, candidate, true);

            bool cleanSwap = !widgetsOverlap(candidate, moved);
            if (cleanSwap)
            {
                for (int j = 0; j < n; ++j)
                {
                    if (j == i || j == movedIdx || !isMovableControl(m.layout.widgets[static_cast<size_t>(j)]))
                        continue;
                    if (widgetsOverlap(candidate, m.layout.widgets[static_cast<size_t>(j)]))
                    {
                        cleanSwap = false;
                        break;
                    }
                }
            }
            if (cleanSwap)
            {
                other.x = candidate.x;
                other.y = candidate.y;
                inOutOrigX = moved.x;
                inOutOrigY = moved.y;
                break;
            }
        }
    }

    // 2. Push / Reflow deterministico per ogni controllo ancora in conflitto (mantiene fisso movedIdx)
    std::vector<int> placed;
    if (movedIdx >= 0 && movedIdx < n && isMovableControl(m.layout.widgets[static_cast<size_t>(movedIdx)]))
        placed.push_back(movedIdx);

    for (int i = 0; i < n; ++i)
    {
        if (i == movedIdx || !isMovableControl(m.layout.widgets[static_cast<size_t>(i)]))
            continue;

        auto& cur = m.layout.widgets[static_cast<size_t>(i)];
        auto hitsAnyPlaced = [&](const mimo::data::MimoLayoutWidget& cand) noexcept
        {
            for (int pIdx : placed)
                if (widgetsOverlap(cand, m.layout.widgets[static_cast<size_t>(pIdx)]))
                    return true;
            return false;
        };

        if (hitsAnyPlaced(cur))
        {
            bool found = false;
            const int maxX = std::max(8, innerW - cur.w);
            for (int testY = 48; testY <= 720 && !found; testY += 8)
            {
                for (int testX = 8; testX <= maxX && !found; testX += 8)
                {
                    mimo::data::MimoLayoutWidget cand = cur;
                    cand.x = testX;
                    cand.y = testY;
                    if (!hitsAnyPlaced(cand))
                    {
                        cur.x = testX;
                        cur.y = testY;
                        found = true;
                    }
                }
            }
        }
        placed.push_back(i);
    }

    syncCardUnitsToWidgets(m);
}

void DesignWorkbenchLogic::pushUndoSnapshot(DesignWorkbenchState& st)
{
    if (!st.hasLoadedManifest)
        return;
    st.undoStack.push_back(st.currentManifest);
    if (st.undoStack.size() > 50)
        st.undoStack.erase(st.undoStack.begin());
    st.redoStack.clear();
}

bool DesignWorkbenchLogic::performUndo(DesignWorkbenchState& st)
{
    if (st.undoStack.empty())
        return false;
    st.redoStack.push_back(st.currentManifest);
    st.currentManifest = std::move(st.undoStack.back());
    st.undoStack.pop_back();
    if (st.selectedWidgetIdx >= static_cast<int>(st.currentManifest.layout.widgets.size()))
        st.selectedWidgetIdx = -1;
    if (st.selectedWidgetIdx < 0)
        st.inspectorOnModule = true;
    st.editingFieldId.clear();
    st.editingText.clear();
    st.pendingResetConfirm = false;
    st.isDirty = true;
    return true;
}

bool DesignWorkbenchLogic::performRedo(DesignWorkbenchState& st)
{
    if (st.redoStack.empty())
        return false;
    st.undoStack.push_back(st.currentManifest);
    st.currentManifest = std::move(st.redoStack.back());
    st.redoStack.pop_back();
    if (st.selectedWidgetIdx >= static_cast<int>(st.currentManifest.layout.widgets.size()))
        st.selectedWidgetIdx = -1;
    if (st.selectedWidgetIdx < 0)
        st.inspectorOnModule = true;
    st.editingFieldId.clear();
    st.editingText.clear();
    st.pendingResetConfirm = false;
    st.isDirty = true;
    return true;
}

bool DesignWorkbenchLogic::copySelectedWidget(DesignWorkbenchState& st)
{
    const auto& m = st.currentManifest;
    if (st.selectedWidgetIdx < 0 || st.selectedWidgetIdx >= static_cast<int>(m.layout.widgets.size()))
        return false;

    const auto& w = m.layout.widgets[static_cast<size_t>(st.selectedWidgetIdx)];
    st.clipboardWidget = w;
    st.hasClipboardWidget = true;
    st.clipboardHasParam = false;
    st.clipboardWasRockPiMacro = false;

    if (w.paramKey.isNotEmpty())
    {
        if (const auto* ps = m.findParameter(w.paramKey))
        {
            st.clipboardParam = *ps;
            st.clipboardHasParam = true;
            st.clipboardWasRockPiMacro = m.rockpiMacros.contains(ps->key);
        }
    }
    return true;
}

int DesignWorkbenchLogic::pasteClipboardWidget(DesignWorkbenchState& st)
{
    if (!st.hasClipboardWidget)
        return -1;

    pushUndoSnapshot(st);
    auto& m = st.currentManifest;
    auto newW = st.clipboardWidget;

    if (st.clipboardHasParam)
    {
        auto newP = st.clipboardParam;
        juce::String baseKey = newP.key;
        int suffix = 2;
        while (m.findParameter(baseKey + "_" + juce::String(suffix)) != nullptr)
            suffix++;
        if (m.findParameter(baseKey) != nullptr)
        {
            newP.key = baseKey + "_" + juce::String(suffix);
            newP.label = st.clipboardParam.label + " " + juce::String(suffix);
            newW.label = newP.label;
        }
        newW.paramKey = newP.key;
        newW.id = "w_" + newP.key;
        m.parameters.push_back(newP);
        if (st.clipboardWasRockPiMacro && m.rockpiMacros.size() < 8)
            m.rockpiMacros.addIfNotAlreadyThere(newP.key);
    }
    else
    {
        newW.id = newW.id + "_" + juce::String(static_cast<int>(m.layout.widgets.size()) + 1);
    }

    newW.x += 16;
    newW.y += 16;
    clampAndSnapWidget(m, newW, true);
    placeWidgetWithoutOverlap(m, newW);
    m.layout.widgets.push_back(std::move(newW));
    const int newIdx = static_cast<int>(m.layout.widgets.size()) - 1;
    syncCardUnitsToWidgets(m);
    st.selectedWidgetIdx = newIdx;
    st.inspectorOnModule = false;
    st.isDirty = true;
    return newIdx;
}

int DesignWorkbenchLogic::duplicateSelectedWidget(DesignWorkbenchState& st)
{
    if (!copySelectedWidget(st))
        return -1;
    return pasteClipboardWidget(st);
}

bool DesignWorkbenchLogic::cutSelectedWidget(DesignWorkbenchState& st)
{
    if (!copySelectedWidget(st))
        return false;
    pushUndoSnapshot(st);
    removeWidgetAndCleanup(st.currentManifest, st.selectedWidgetIdx);
    st.selectedWidgetIdx = -1;
    st.inspectorOnModule = true;
    st.isDirty = true;
    return true;
}

mimo::data::MimoModManifest DesignWorkbenchLogic::buildFactoryDefaultManifest(const MainComponent& comp, const juce::String& modId, mimo::ModuleFamily fallbackFamily)
{
    const CatalogItem* foundItem = nullptr;
    auto findIn = [&](const std::vector<CatalogItem>& cat)
    {
        for (const auto& it : cat)
            if (it.id == modId) { foundItem = &it; return true; }
        return false;
    };

    if (!findIn(PresetCatalog::getHardwareCatalog()))
        if (!findIn(comp.instrumentCatalog))
            if (!findIn(comp.effectCatalog))
                findIn(comp.utilityCatalog);

    if (foundItem == nullptr)
    {
        auto tmpl = createTemplateManifest(fallbackFamily);
        if (modId.isNotEmpty())
            tmpl.id = modId;
        return tmpl;
    }

    mimo::data::MimoModManifest m;
    m.schemaVersion = "4.0";
    m.id = foundItem->id;
    m.name = foundItem->name;
    m.family = classifyCatalogItem(*foundItem);
    m.engine = mimo::data::MimoEngineKind::NativeCpp;
    m.summary = foundItem->hint.isNotEmpty() ? foundItem->hint : foundItem->category;
    buildCanonicalPortsForFamily(m.family, false, m.inputs, m.outputs);

    CanvasNode tmpNode = foundItem->isEffect
        ? CanvasGraphHelper::createFxNodeFromCatalog(*foundItem, { 0.0f, 0.0f }, 1)
        : CanvasGraphHelper::createInstrumentNodeFromCatalog(*foundItem, { 0.0f, 0.0f }, 1);

    for (const auto& kp : tmpNode.directParams)
    {
        mimo::data::MimoParamSpec ps;
        ps.key = kp.key;
        ps.label = kp.label;
        ps.tier = mimo::data::ParamTier::Basic;
        ps.control = (kp.key == "mix") ? mimo::data::ControlWidgetKind::Slider : mimo::data::ControlWidgetKind::Knob;
        ps.minVal = kp.minVal;
        ps.maxVal = kp.maxVal;
        ps.defaultVal = kp.defaultVal;
        ps.unit = kp.unit;
        ps.modulatable = kp.isExposed;
        ps.description = juce::String::fromUTF8("Controllo ") + kp.label + " del modulo " + m.name + ".";
        m.parameters.push_back(std::move(ps));
    }

    if (m.parameters.empty() && !tmpNode.innerBlocks.empty())
    {
        for (const auto& kp : tmpNode.innerBlocks.front().params)
        {
            mimo::data::MimoParamSpec ps;
            ps.key = kp.key;
            ps.label = kp.label;
            ps.tier = mimo::data::ParamTier::Basic;
            ps.control = mimo::data::ControlWidgetKind::Knob;
            ps.minVal = kp.minVal;
            ps.maxVal = kp.maxVal;
            ps.defaultVal = kp.defaultVal;
            ps.unit = kp.unit;
            ps.modulatable = true;
            ps.description = juce::String::fromUTF8("Parametro ") + kp.label + ".";
            m.parameters.push_back(std::move(ps));
        }
    }

    mimo::data::MimoModParser::autoGenerateLayout(m);
    m.isValid = true;
    mimo::data::MimoModParser::validateAndSanitize(m);
    return m;
}

void DesignWorkbenchLogic::resetCurrentToDefault(MainComponent& comp)
{
    auto& st = DesignWorkbenchView::getState(comp);
    pushUndoSnapshot(st);
    const auto prevDir = st.currentManifest.sourceDir;
    st.currentManifest = buildFactoryDefaultManifest(comp, st.currentManifest.id, st.currentManifest.family);
    st.currentManifest.sourceDir = prevDir;
    st.selectedWidgetIdx = -1;
    st.inspectorOnModule = true;
    st.editingFieldId.clear();
    st.editingText.clear();
    st.pendingResetConfirm = false;
    st.isDirty = true;
}

bool DesignWorkbenchLogic::isRhythmic(const mimo::data::MimoModManifest& m) noexcept
{
    for (const auto& p : m.inputs)
        if (p.id == "sync:bpm" || p.kind == "sync")
            return true;
    return false;
}

void DesignWorkbenchLogic::setRhythmicAutomation(mimo::data::MimoModManifest& m, bool rhythmic)
{
    auto& ins = m.inputs;
    ins.erase(std::remove_if(ins.begin(), ins.end(), [](const mimo::data::MimoPortSpec& p) {
        return p.id == "sync:bpm" || p.kind == "sync";
    }), ins.end());

    if (rhythmic)
        ins.push_back({ "sync:bpm", "sync", "BPM", false, mimo::PinShapeType::SyncSquare });
}

void DesignWorkbenchLogic::applyFamilyAutomation(mimo::data::MimoModManifest& m, mimo::ModuleFamily newFamily)
{
    const bool keepRhythmic = isRhythmic(m);
    m.family = newFamily;
    buildCanonicalPortsForFamily(newFamily, keepRhythmic, m.inputs, m.outputs);

    if (newFamily == mimo::ModuleFamily::Effect && m.findParameter("mix") == nullptr)
    {
        addWidgetWithAutomation(m, mimo::data::ControlWidgetKind::Slider);
        if (!m.parameters.empty() && !m.layout.widgets.empty())
        {
            const juce::String oldKey = m.parameters.back().key;
            m.rockpiMacros.removeString(oldKey);
            auto& ps = m.parameters.back();
            ps.key = "mix";
            ps.label = "Mix Dry/Wet";
            ps.defaultVal = 45.0f;
            ps.description = "Bilanciamento tra segnale originale ed effetto.";
            m.layout.widgets.back().id = "w_mix";
            m.layout.widgets.back().paramKey = "mix";
            m.layout.widgets.back().label = "Mix Dry/Wet";
            if (m.rockpiMacros.size() < 8)
                m.rockpiMacros.addIfNotAlreadyThere("mix");
        }
    }

    mimo::data::MimoModParser::validateAndSanitize(m);
}

int DesignWorkbenchLogic::addWidgetWithAutomation(mimo::data::MimoModManifest& m, mimo::data::ControlWidgetKind kind)
{
    using K = mimo::data::ControlWidgetKind;
    int idx = 1;
    const juce::String prefix = makeDefaultWidgetKeyPrefix(kind);
    juce::String key;
    if (kind != K::Waveform && kind != K::VuMeter && kind != K::GroupBox)
    {
        while (m.findParameter(prefix + "_" + juce::String(idx)) != nullptr)
            idx++;
        key = prefix + "_" + juce::String(idx);
    }
    else
    {
        idx = static_cast<int>(m.layout.widgets.size()) + 1;
    }

    const juce::String label = makeDefaultWidgetLabel(kind, idx);
    if (key.isNotEmpty())
    {
        mimo::data::MimoParamSpec ps;
        ps.key = key;
        ps.label = label;
        ps.tier = mimo::data::ParamTier::Basic;
        ps.control = kind;
        ps.minVal = 0.0f;
        ps.maxVal = (kind == K::Toggle) ? 1.0f : (kind == K::Dropdown ? 3.0f : 100.0f);
        ps.defaultVal = (kind == K::Toggle || kind == K::Dropdown) ? 0.0f : 50.0f;
        ps.unit = (kind == K::Toggle || kind == K::Dropdown) ? "" : "%";
        ps.curve = (kind == K::Toggle || kind == K::Dropdown || kind == K::LcdNumeric)
            ? mimo::data::ParamCurve::Stepped
            : mimo::data::ParamCurve::Linear;
        ps.modulatable = (kind == K::Knob || kind == K::Slider);
        ps.description = juce::String::fromUTF8("Controllo ") + label + " configurabile nel workbench.";
        if (kind == K::Dropdown)
            ps.options = { "Modo A", "Modo B", "Modo C", "Modo D" };
        m.parameters.push_back(std::move(ps));

        if (m.rockpiMacros.size() < 8)
            m.rockpiMacros.addIfNotAlreadyThere(key);
    }

    mimo::data::MimoLayoutWidget w;
    w.id = "w_" + (key.isNotEmpty() ? key : (prefix + "_" + juce::String(idx)));
    w.paramKey = key;
    w.control = kind;
    w.label = label;
    w.w = (kind == K::VuMeter) ? 192 : (kind == K::Waveform ? 160 : (kind == K::DrumPad ? 56 : (kind == K::Knob ? 64 : 72)));
    w.h = (kind == K::VuMeter) ? 8 : (kind == K::Waveform ? 56 : (kind == K::DrumPad ? 56 : ((kind == K::Toggle || kind == K::Dropdown || kind == K::LcdNumeric) ? 40 : 80)));
    w.x = 16;
    w.y = 48;

    clampAndSnapWidget(m, w, true);
    placeWidgetWithoutOverlap(m, w);
    m.layout.widgets.push_back(std::move(w));
    syncCardUnitsToWidgets(m);
    return static_cast<int>(m.layout.widgets.size()) - 1;
}

void DesignWorkbenchLogic::syncParamTierAutomation(mimo::data::MimoModManifest& m, const juce::String& key, mimo::data::ParamTier newTier)
{
    for (auto& p : m.parameters)
    {
        if (p.key == key)
        {
            p.tier = newTier;
            if (newTier == mimo::data::ParamTier::Basic && m.rockpiMacros.size() < 8)
                m.rockpiMacros.addIfNotAlreadyThere(key);
            break;
        }
    }
}

void DesignWorkbenchLogic::removeWidgetAndCleanup(mimo::data::MimoModManifest& m, int widgetIdx)
{
    if (widgetIdx < 0 || widgetIdx >= static_cast<int>(m.layout.widgets.size()))
        return;

    const juce::String key = m.layout.widgets[static_cast<size_t>(widgetIdx)].paramKey;
    m.layout.widgets.erase(m.layout.widgets.begin() + widgetIdx);

    if (key.isNotEmpty())
    {
        const bool stillUsed = std::any_of(m.layout.widgets.begin(), m.layout.widgets.end(),
                                           [&](const auto& w) { return w.paramKey == key; });
        if (!stillUsed)
        {
            m.parameters.erase(std::remove_if(m.parameters.begin(), m.parameters.end(),
                                              [&](const auto& p) { return p.key == key; }),
                               m.parameters.end());
            m.rockpiMacros.removeString(key);
        }
    }
}

void DesignWorkbenchLogic::triggerLiveAudition(MainComponent& comp, const mimo::data::MimoModManifest& m, juce::String& outMsg, bool& outIsError)
{
    for (const auto& n : comp.nodes)
    {
        if (n.type == NodeType::InstrumentNode && !n.isBypassed && (n.mimoModId == m.id || n.id.startsWith(m.id)))
        {
            comp.audioEngine.triggerInstrument(n.id, 0, 0.88f);
            outMsg = "Prova suono live inviata al modulo '" + n.label + "' in STUDIO.";
            outIsError = false;
            return;
        }
    }

    for (const auto& n : comp.nodes)
    {
        if (n.type == NodeType::InstrumentNode && !n.isBypassed)
        {
            comp.audioEngine.triggerInstrument(n.id, 0, 0.85f);
            outMsg = "Nota test suonata su '" + n.label + "' (collega un modulo in STUDIO per ascolto dedicato).";
            outIsError = false;
            return;
        }
    }

    comp.audioEngine.triggerSoundById(0, 0.80f);
    outMsg = "Segnale di test inviato al motore audio (aggiungi uno strumento in STUDIO per test timbrico completo).";
    outIsError = false;
}

juce::File DesignWorkbenchLogic::resolveSaveDirectory(const mimo::data::MimoModManifest& m)
{
    if (m.sourceDir.isDirectory())
        return m.sourceDir;

    juce::String safeId;
    for (int i = 0; i < m.id.length(); ++i)
    {
        const auto ch = m.id[i];
        if (juce::CharacterFunctions::isLetterOrDigit(ch) || ch == '-' || ch == '_' || ch == '.')
            safeId += ch;
        else
            safeId += '-';
    }
    if (safeId.isEmpty())
        safeId = "custom-module";

    const auto exeDir = juce::File::getSpecialLocation(juce::File::currentApplicationFile).getParentDirectory();
    const auto cwd = juce::File::getCurrentWorkingDirectory();
    const std::array<juce::File, 4> projectRoots = {
        cwd.getChildFile("mimo_hub_juce/Resources/modules"),
        cwd.getChildFile("Resources/modules"),
        exeDir.getChildFile("Resources/modules"),
        exeDir.getParentDirectory().getParentDirectory().getParentDirectory().getChildFile("Resources/modules")
    };
    for (const auto& root : projectRoots)
    {
        if (root.isDirectory())
            return root.getChildFile(safeId + ".mimomod");
    }

    auto fallback = mimo::data::LibraryManager::instance().getRootDirectory().getChildFile("Community");
    return fallback.getChildFile(safeId + ".mimomod");
}

bool DesignWorkbenchLogic::saveManifestToProject(mimo::data::MimoModManifest& m, MainComponent& comp, juce::String& outMessage)
{
    mimo::data::MimoModParser::validateAndSanitize(m);

    const juce::File targetDir = resolveSaveDirectory(m);
    if (!targetDir.createDirectory())
    {
        outMessage = "Impossibile creare la cartella del modulo: " + targetDir.getFullPathName()
                   + ". Verifica i permessi di scrittura.";
        return false;
    }

    const juce::File manifestFile = targetDir.getChildFile("manifest.json");
    const juce::File layoutFile = targetDir.getChildFile("layout.json");
    const juce::String manifestJson = mimo::data::MimoModParser::toManifestJson(m);
    const juce::String layoutJson = mimo::data::MimoModParser::toLayoutJson(m.layout);

    if (!manifestFile.replaceWithText(manifestJson) || !layoutFile.replaceWithText(layoutJson))
    {
        outMessage = "Errore durante la scrittura di manifest.json o layout.json in " + targetDir.getFullPathName();
        return false;
    }

    m.sourceDir = targetDir;
    m.isValid = true;
    mimo::data::MimoModRegistry::instance().registerManifest(m);

    // Sincronizzazione immediata su eventuali nodi gia presenti nel canvas STUDIO
    int syncedNodes = 0;
    for (auto& n : comp.nodes)
    {
        if (n.mimoModId == m.id || n.id == m.id || n.id.startsWith(m.id + "-"))
        {
            n.label = m.name;
            n.mimoModId = m.id;
            std::vector<KnobParam> updatedParams;
            for (const auto& ps : m.parameters)
            {
                KnobParam kp;
                kp.key = ps.key;
                kp.label = ps.label;
                kp.minVal = ps.minVal;
                kp.maxVal = ps.maxVal;
                kp.defaultVal = ps.defaultVal;
                kp.value = ps.defaultVal;
                kp.unit = ps.unit;
                kp.isExposed = ps.modulatable;
                for (const auto& oldKp : n.directParams)
                {
                    if (oldKp.key == ps.key)
                    {
                        kp.value = juce::jlimit(kp.minVal, kp.maxVal, oldKp.value);
                        break;
                    }
                }
                updatedParams.push_back(std::move(kp));
            }
            n.directParams = std::move(updatedParams);
            n.size = AutoModuleRenderer::computeCardSize(m, n.showExpertParams);
            syncedNodes++;
        }
    }
    comp.repaint();

    outMessage = "Salvato in " + targetDir.getFileName()
               + (syncedNodes > 0 ? (" (" + juce::String(syncedNodes) + " nodi aggiornati in STUDIO).") : ".");
    return true;
}

juce::String DesignWorkbenchLogic::buildAiSpecPrompt(const mimo::data::MimoModManifest& m)
{
    juce::String s;
    s << "# Specifica Modulo MiMO Hub V4 " << juce::String::fromUTF8("\xe2\x80\x94 ") << m.name << "\n\n";
    s << "- **ID Modulo:** `" << m.id << "`\n";
    s << "- **Famiglia Funzionale:** `" << ThemeManager::familyToString(m.family) << "` ("
      << ThemeManager::getFamilyLabel(m.family) << ")\n";
    s << "- **Motore Target:** `" << mimo::data::MimoModParser::engineKindToString(m.engine) << "`\n";
    if (m.entry.isNotEmpty())
        s << "- **Entry File:** `" << m.entry << "`\n";
    s << "- **Descrizione:** " << (m.summary.isNotEmpty() ? m.summary : "-") << "\n\n";

    s << "## Porte I/O (Codifica Forma + Colore Inviolabile)\n";
    for (const auto& p : m.inputs)
        s << "- INPUT `" << p.id << "` (kind: `" << p.kind << "`, label: `" << p.label << "`)\n";
    for (const auto& p : m.outputs)
        s << "- OUTPUT `" << p.id << "` (kind: `" << p.kind << "`, label: `" << p.label << "`)\n";
    s << "\n## Parametri & Spiegazioni Funzionali\n";
    for (const auto& p : m.parameters)
    {
        s << "- **`" << p.key << "`** (" << p.label << ") — "
          << "tier: `" << mimo::data::MimoModParser::paramTierToString(p.tier) << "`, "
          << "range: `" << juce::String(p.minVal, 2) << " .. " << juce::String(p.maxVal, 2) << " " << p.unit << "`, "
          << "default: `" << juce::String(p.defaultVal, 2) << "`, "
          << "modulabile: `" << (p.modulatable ? "true" : "false") << "`"
          << "\n  - Spiegazione: " << (p.description.isNotEmpty() ? p.description : "-") << "\n";
    }

    s << "\n## Macro Hardware Rock Pi 3.5\" (Max 8)\n";
    if (m.rockpiMacros.isEmpty())
        s << "- Nessuna macro assegnata.\n";
    else
        for (int i = 0; i < m.rockpiMacros.size(); ++i)
            s << "- M" << (i + 1) << ": `" << m.rockpiMacros[i] << "`\n";

    s << "\n## Vincoli Tecnici di Implementazione MiMO\n";
    s << "- Audio DSP 48 kHz real-time: **zero allocazioni** (`new`, `push_back`) e **zero lock/mutex** nel callback audio.\n";
    s << "- Compatibilita motore `" << mimo::data::MimoModParser::engineKindToString(m.engine)
      << "` (Lua 5.4 sandboxed senza `os`/`io`, Cmajor JIT self-contained, oppure ISF/GLSL JSON header).\n\n";

    s << "## `manifest.json`\n```json\n" << mimo::data::MimoModParser::toManifestJson(m) << "\n```\n\n";
    s << "## `layout.json`\n```json\n" << mimo::data::MimoModParser::toLayoutJson(m.layout) << "\n```\n";
    return s;
}

} // namespace mimo
