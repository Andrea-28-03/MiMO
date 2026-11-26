#include "DesignWorkbenchInspector.h"
#include "DesignWorkbenchView.h"
#include "DesignWorkbenchLogic.h"
#include "MainComponent.h"
#include "MiMOLookAndFeel.h"
#include "ThemeManager.h"
#include <algorithm>

namespace mimo
{

namespace
{
struct TextFieldRect
{
    juce::String id;
    juce::Rectangle<float> rect;
    juce::String label;
    juce::String value;
    bool multiline = false;
};

void commitEditingField(DesignWorkbenchState& st)
{
    if (st.editingFieldId.isEmpty())
        return;

    DesignWorkbenchLogic::pushUndoSnapshot(st);
    auto& m = st.currentManifest;
    const juce::String txt = st.editingText.trim();
    const juce::String fid = st.editingFieldId;

    if (fid == "mod:name" && txt.isNotEmpty())
    {
        m.name = txt;
        st.isDirty = true;
    }
    else if (fid == "mod:id" && txt.isNotEmpty())
    {
        m.id = txt.replaceCharacter(' ', '-');
        st.isDirty = true;
    }
    else if (fid == "mod:summary")
    {
        m.summary = txt;
        st.isDirty = true;
    }
    else if (st.selectedWidgetIdx >= 0 && st.selectedWidgetIdx < static_cast<int>(m.layout.widgets.size()))
    {
        auto& w = m.layout.widgets[static_cast<size_t>(st.selectedWidgetIdx)];
        auto* ps = w.paramKey.isNotEmpty() ? const_cast<mimo::data::MimoParamSpec*>(m.findParameter(w.paramKey)) : nullptr;

        if (fid == "ctrl:label" && txt.isNotEmpty())
        {
            w.label = txt;
            if (ps != nullptr)
                ps->label = txt;
            st.isDirty = true;
        }
        else if (fid == "ctrl:key" && txt.isNotEmpty())
        {
            const juce::String cleanKey = txt.replaceCharacter(' ', '_');
            if (ps != nullptr && cleanKey != ps->key && m.findParameter(cleanKey) == nullptr)
            {
                const juce::String oldKey = ps->key;
                ps->key = cleanKey;
                w.paramKey = cleanKey;
                w.id = "w_" + cleanKey;
                const int mIdx = m.rockpiMacros.indexOf(oldKey);
                if (mIdx >= 0)
                    m.rockpiMacros.set(mIdx, cleanKey);
                st.isDirty = true;
            }
        }
        else if (ps != nullptr && fid == "ctrl:min")
        {
            ps->minVal = txt.getFloatValue();
            if (ps->maxVal <= ps->minVal) ps->maxVal = ps->minVal + 1.0f;
            ps->defaultVal = juce::jlimit(ps->minVal, ps->maxVal, ps->defaultVal);
            st.isDirty = true;
        }
        else if (ps != nullptr && fid == "ctrl:max")
        {
            ps->maxVal = std::max(ps->minVal + 0.01f, txt.getFloatValue());
            ps->defaultVal = juce::jlimit(ps->minVal, ps->maxVal, ps->defaultVal);
            st.isDirty = true;
        }
        else if (ps != nullptr && fid == "ctrl:default")
        {
            ps->defaultVal = juce::jlimit(ps->minVal, ps->maxVal, txt.getFloatValue());
            st.isDirty = true;
        }
        else if (ps != nullptr && fid == "ctrl:unit")
        {
            ps->unit = txt;
            st.isDirty = true;
        }
        else if (ps != nullptr && fid == "ctrl:desc")
        {
            ps->description = txt;
            st.isDirty = true;
        }
    }

    st.editingFieldId.clear();
    st.editingText.clear();
}

void drawEditableField(juce::Graphics& g, const DesignWorkbenchState& st, const TextFieldRect& tf, juce::Colour famCol, int seed)
{
    const bool isEditing = (st.editingFieldId == tf.id);
    g.setColour(MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font(9.2f, juce::Font::bold));
    g.drawText(tf.label, static_cast<int>(tf.rect.getX()), static_cast<int>(tf.rect.getY() - 13.0f),
               static_cast<int>(tf.rect.getWidth()), 13, juce::Justification::centredLeft, true);

    MiMOLookAndFeel::drawSketchBox(g, tf.rect, seed,
                                   isEditing ? MiMOLookAndFeel::focusRing : famCol,
                                   isEditing ? 0.25f : 0.10f,
                                   isEditing ? MiMOLookAndFeel::focusRing : juce::Colours::transparentBlack,
                                   isEditing ? 1.8f : 1.0f,
                                   false, MiMOLookAndFeel::paperCard);

    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(10.2f, isEditing ? juce::Font::bold : juce::Font::plain));
    const juce::String disp = isEditing ? (st.editingText + "|") : (tf.value.isNotEmpty() ? tf.value : "-");
    if (tf.multiline)
        g.drawFittedText(disp, tf.rect.reduced(6.0f, 3.0f).toNearestInt(), juce::Justification::topLeft, 3);
    else
        g.drawText(disp, tf.rect.reduced(6.0f, 1.0f).toNearestInt(), juce::Justification::centredLeft, true);
}

struct ModuleInspectorRects
{
    std::vector<TextFieldRect> fields;
    juce::Rectangle<float> famBtns[6];
    juce::Rectangle<float> engBtns[5];
    juce::Rectangle<float> rhythmicBtn;
    float contentH = 420.0f;
};

ModuleInspectorRects layoutModuleInspector(const mimo::data::MimoModManifest& m, const juce::Rectangle<float>& body, float scrollY)
{
    ModuleInspectorRects r;
    const float x = body.getX();
    const float w = body.getWidth();
    float y = body.getY() + 16.0f - scrollY;

    r.fields.push_back({ "mod:name", { x, y, w, 24.0f }, "Nome Modulo", m.name, false });
    y += 40.0f;
    r.fields.push_back({ "mod:id", { x, y, w, 24.0f }, "ID .mimomod", m.id, false });
    y += 38.0f;

    // 6 Famiglie Colore (3x2)
    y += 14.0f;
    const float fw = (w - 8.0f) / 3.0f;
    for (int i = 0; i < 6; ++i)
        r.famBtns[i] = { x + static_cast<float>(i % 3) * (fw + 4.0f), y + static_cast<float>(i / 3) * 26.0f, fw, 22.0f };
    y += 58.0f;

    // 5 Motori (3+2)
    y += 14.0f;
    const float ew = (w - 8.0f) / 3.0f;
    for (int i = 0; i < 5; ++i)
        r.engBtns[i] = { x + static_cast<float>(i % 3) * (ew + 4.0f), y + static_cast<float>(i / 3) * 24.0f, ew, 20.0f };
    y += 54.0f;

    // Switch Sync Ritmico
    r.rhythmicBtn = { x, y, w, 26.0f };
    y += 46.0f;

    r.fields.push_back({ "mod:summary", { x, y, w, 56.0f }, "Descrizione Funzionale Modulo", m.summary, true });
    y += 68.0f;
    r.contentH = (y + scrollY) - body.getY() + 90.0f;
    return r;
}

struct ControlInspectorRects
{
    std::vector<TextFieldRect> fields;
    juce::Rectangle<float> tierBtn;
    juce::Rectangle<float> modBtn;
    juce::Rectangle<float> macroBtn;
    juce::Rectangle<float> curveBtns[4];
    juce::Rectangle<float> deleteBtn;
    float contentH = 440.0f;
};

ControlInspectorRects layoutControlInspector(const mimo::data::MimoModManifest& m, int widgetIdx,
                                             const juce::Rectangle<float>& body, float scrollY)
{
    ControlInspectorRects r;
    if (widgetIdx < 0 || widgetIdx >= static_cast<int>(m.layout.widgets.size()))
        return r;

    const auto& w = m.layout.widgets[static_cast<size_t>(widgetIdx)];
    const auto* ps = w.paramKey.isNotEmpty() ? m.findParameter(w.paramKey) : nullptr;
    const float x = body.getX();
    const float bw = body.getWidth();
    float y = body.getY() + 16.0f - scrollY;

    const float halfW = (bw - 6.0f) * 0.5f;
    r.fields.push_back({ "ctrl:label", { x, y, halfW, 24.0f }, "Etichetta", w.label.isNotEmpty() ? w.label : w.id, false });
    r.fields.push_back({ "ctrl:key", { x + halfW + 6.0f, y, halfW, 24.0f }, "Chiave Param", w.paramKey, false });
    y += 40.0f;

    if (ps != nullptr)
    {
        const float qW = (bw - 12.0f) * 0.25f;
        r.fields.push_back({ "ctrl:min",     { x,                   y, qW, 24.0f }, "Min",   juce::String(ps->minVal, 1), false });
        r.fields.push_back({ "ctrl:max",     { x + (qW + 4.0f),     y, qW, 24.0f }, "Max",   juce::String(ps->maxVal, 1), false });
        r.fields.push_back({ "ctrl:default", { x + 2 * (qW + 4.0f), y, qW, 24.0f }, "Def",   juce::String(ps->defaultVal, 1), false });
        r.fields.push_back({ "ctrl:unit",    { x + 3 * (qW + 4.0f), y, qW, 24.0f }, "Unit",  ps->unit, false });
        y += 34.0f;

        r.tierBtn  = { x, y, halfW, 24.0f };
        r.modBtn   = { x + halfW + 6.0f, y, halfW, 24.0f };
        y += 30.0f;

        r.macroBtn = { x, y, bw, 24.0f };
        y += 42.0f;

        const float cw = (bw - 12.0f) * 0.25f;
        for (int i = 0; i < 4; ++i)
            r.curveBtns[i] = { x + static_cast<float>(i) * (cw + 4.0f), y, cw, 22.0f };
        y += 42.0f;

        r.fields.push_back({ "ctrl:desc", { x, y, bw, 62.0f }, "Spiegazione Funzionale (Utente & AI)", ps->description, true });
        y += 72.0f;
    }

    r.deleteBtn = { x, y + 4.0f, bw, 28.0f };
    y += 40.0f;
    r.contentH = (y + scrollY) - body.getY();
    return r;
}
} // namespace

void DesignWorkbenchInspector::paint(juce::Graphics& g, MainComponent& comp, const juce::Rectangle<float>& inspectorBody)
{
    const auto& st = DesignWorkbenchView::getState(comp);
    const auto& m = st.currentManifest;
    const juce::Colour famCol = MiMOLookAndFeel::familyColour(m.family);
    const bool showModule = st.inspectorOnModule || st.selectedWidgetIdx < 0
                         || st.selectedWidgetIdx >= static_cast<int>(m.layout.widgets.size());

    g.saveState();
    g.reduceClipRegion(inspectorBody.toNearestInt());

    if (showModule)
    {
        const auto lay = layoutModuleInspector(m, inspectorBody, st.rightScrollY);
        for (size_t i = 0; i < lay.fields.size(); ++i)
            drawEditableField(g, st, lay.fields[i], famCol, 9810 + static_cast<int>(i));

        g.setColour(MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font(9.2f, juce::Font::bold));
        g.drawText("Famiglia (Automazione Porte & Mix)", static_cast<int>(inspectorBody.getX()),
                   static_cast<int>(lay.famBtns[0].getY() - 14.0f), static_cast<int>(inspectorBody.getWidth()), 13,
                   juce::Justification::centredLeft);

        for (int i = 0; i < 6; ++i)
        {
            const auto fam = static_cast<mimo::ModuleFamily>(i);
            const bool active = (m.family == fam);
            const juce::Colour fc = MiMOLookAndFeel::familyColour(fam);
            MiMOLookAndFeel::drawSketchBox(g, lay.famBtns[i], 9820 + i, fc, active ? 0.72f : 0.25f,
                                           active ? MiMOLookAndFeel::fountainInk : juce::Colours::transparentBlack,
                                           active ? 1.6f : 1.0f, false, MiMOLookAndFeel::paperCard);
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(8.8f, active ? juce::Font::bold : juce::Font::plain));
            g.drawText(ThemeManager::getFamilyBadge(fam), lay.famBtns[i].toNearestInt(), juce::Justification::centred, true);
        }

        g.setColour(MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font(9.2f, juce::Font::bold));
        g.drawText("Motore Target", static_cast<int>(inspectorBody.getX()),
                   static_cast<int>(lay.engBtns[0].getY() - 14.0f), static_cast<int>(inspectorBody.getWidth()), 13,
                   juce::Justification::centredLeft);

        const char* engLabels[5] = { "C++ Nativo", "VST3/CLAP", "Lua 5.4", "Cmajor JIT", "ISF/GLSL" };
        for (int i = 0; i < 5; ++i)
        {
            const bool active = (static_cast<int>(m.engine) == i);
            MiMOLookAndFeel::drawSketchBox(g, lay.engBtns[i], 9830 + i, active ? famCol : MiMOLookAndFeel::paperCard,
                                           active ? 0.55f : 0.75f);
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(8.8f, active ? juce::Font::bold : juce::Font::plain));
            g.drawText(engLabels[i], lay.engBtns[i].toNearestInt(), juce::Justification::centred, true);
        }

        const bool rhythmic = DesignWorkbenchLogic::isRhythmic(m);
        MiMOLookAndFeel::drawSketchBox(g, lay.rhythmicBtn, 9840,
                                       rhythmic ? MiMOLookAndFeel::familyTempo : MiMOLookAndFeel::paperCard,
                                       rhythmic ? 0.65f : 0.75f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(9.8f, juce::Font::bold));
        g.drawText(rhythmic ? juce::String::fromUTF8("\xe2\x96\xa0 Modulo Ritmico: Aggancia sync:bpm (ON)")
                            : juce::String::fromUTF8("\xe2\x96\xa1 Modulo Ritmico: sync:bpm (OFF)"),
                   lay.rhythmicBtn.toNearestInt(), juce::Justification::centred, true);

        const float infoY = lay.fields.back().rect.getBottom() + 8.0f;
        g.setColour(MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font(9.2f, juce::Font::plain));
        g.drawFittedText("Input: " + juce::String(static_cast<int>(m.inputs.size()))
                             + "  |  Output: " + juce::String(static_cast<int>(m.outputs.size()))
                             + "  |  Macro Rock Pi: " + juce::String(m.rockpiMacros.size()) + "/8\n"
                             + "Click su un campo per modificare, Invio conferma.",
                         juce::Rectangle<int>(static_cast<int>(inspectorBody.getX()), static_cast<int>(infoY),
                                              static_cast<int>(inspectorBody.getWidth()), 48),
                         juce::Justification::topLeft, 3);
    }
    else
    {
        const auto lay = layoutControlInspector(m, st.selectedWidgetIdx, inspectorBody, st.rightScrollY);
        const auto& w = m.layout.widgets[static_cast<size_t>(st.selectedWidgetIdx)];
        const auto* ps = w.paramKey.isNotEmpty() ? m.findParameter(w.paramKey) : nullptr;

        for (size_t i = 0; i < lay.fields.size(); ++i)
            drawEditableField(g, st, lay.fields[i], famCol, 9850 + static_cast<int>(i));

        if (ps != nullptr)
        {
            const bool isBasic = (ps->tier == mimo::data::ParamTier::Basic);
            MiMOLookAndFeel::drawSketchBox(g, lay.tierBtn, 9860, isBasic ? famCol : MiMOLookAndFeel::crayonOchre, 0.50f);
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(9.5f, juce::Font::bold));
            g.drawText(isBasic ? "Livello: BASE" : "Livello: ESPERTO", lay.tierBtn.toNearestInt(), juce::Justification::centred);

            MiMOLookAndFeel::drawSketchBox(g, lay.modBtn, 9861,
                                           ps->modulatable ? MiMOLookAndFeel::familyInput : MiMOLookAndFeel::paperCard,
                                           ps->modulatable ? 0.55f : 0.70f);
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.drawText(ps->modulatable ? juce::String::fromUTF8("\xe2\x96\xb2 Pin mod: ON")
                                       : juce::String::fromUTF8("\xe2\x96\xb3 Pin mod: OFF"),
                       lay.modBtn.toNearestInt(), juce::Justification::centred);

            const int macroIdx = m.rockpiMacros.indexOf(ps->key);
            MiMOLookAndFeel::drawSketchBox(g, lay.macroBtn, 9862,
                                           macroIdx >= 0 ? MiMOLookAndFeel::familyMix : MiMOLookAndFeel::paperCard,
                                           macroIdx >= 0 ? 0.55f : 0.70f);
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.drawText(macroIdx >= 0 ? ("Slot Rock Pi: M" + juce::String(macroIdx + 1) + " (Attivo)")
                                     : ("Assegna a Macro Rock Pi (" + juce::String(m.rockpiMacros.size()) + "/8)"),
                       lay.macroBtn.toNearestInt(), juce::Justification::centred);

            g.setColour(MiMOLookAndFeel::inkMuted);
            g.setFont(juce::Font(9.2f, juce::Font::bold));
            g.drawText("Curva Risposta", static_cast<int>(inspectorBody.getX()),
                       static_cast<int>(lay.curveBtns[0].getY() - 14.0f), static_cast<int>(inspectorBody.getWidth()), 13,
                       juce::Justification::centredLeft);

            const char* curveNames[4] = { "Linear", "Exp", "Log", "Stepped" };
            for (int c = 0; c < 4; ++c)
            {
                const bool active = (static_cast<int>(ps->curve) == c);
                MiMOLookAndFeel::drawSketchBox(g, lay.curveBtns[c], 9870 + c, active ? famCol : MiMOLookAndFeel::paperCard, active ? 0.60f : 0.75f);
                g.setColour(MiMOLookAndFeel::fountainInk);
                g.setFont(juce::Font(8.8f, active ? juce::Font::bold : juce::Font::plain));
                g.drawText(curveNames[c], lay.curveBtns[c].toNearestInt(), juce::Justification::centred);
            }
        }

        MiMOLookAndFeel::drawSketchBox(g, lay.deleteBtn, 9880, MiMOLookAndFeel::alarmRed, 0.45f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(10.0f, juce::Font::bold));
        g.drawText("Elimina controllo", lay.deleteBtn.toNearestInt(), juce::Justification::centred);
    }

    g.restoreState();
}

bool DesignWorkbenchInspector::handleMouseDown(MainComponent& comp, const juce::Rectangle<float>& inspectorBody, const juce::Point<float>& pt)
{
    if (!inspectorBody.contains(pt))
        return false;

    auto& st = DesignWorkbenchView::getState(comp);
    auto& m = st.currentManifest;
    const bool showModule = st.inspectorOnModule || st.selectedWidgetIdx < 0
                         || st.selectedWidgetIdx >= static_cast<int>(m.layout.widgets.size());

    commitEditingField(st);

    if (showModule)
    {
        const auto lay = layoutModuleInspector(m, inspectorBody, st.rightScrollY);
        for (const auto& tf : lay.fields)
        {
            if (tf.rect.contains(pt))
            {
                st.editingFieldId = tf.id;
                st.editingText = tf.value;
                comp.repaint();
                return true;
            }
        }
        for (int i = 0; i < 6; ++i)
        {
            if (lay.famBtns[i].contains(pt))
            {
                DesignWorkbenchLogic::pushUndoSnapshot(st);
                DesignWorkbenchLogic::applyFamilyAutomation(m, static_cast<mimo::ModuleFamily>(i));
                st.isDirty = true;
                comp.repaint();
                return true;
            }
        }
        for (int i = 0; i < 5; ++i)
        {
            if (lay.engBtns[i].contains(pt))
            {
                DesignWorkbenchLogic::pushUndoSnapshot(st);
                m.engine = static_cast<mimo::data::MimoEngineKind>(i);
                st.isDirty = true;
                comp.repaint();
                return true;
            }
        }
        if (lay.rhythmicBtn.contains(pt))
        {
            DesignWorkbenchLogic::pushUndoSnapshot(st);
            DesignWorkbenchLogic::setRhythmicAutomation(m, !DesignWorkbenchLogic::isRhythmic(m));
            st.isDirty = true;
            comp.repaint();
            return true;
        }
    }
    else
    {
        const auto lay = layoutControlInspector(m, st.selectedWidgetIdx, inspectorBody, st.rightScrollY);
        auto& w = m.layout.widgets[static_cast<size_t>(st.selectedWidgetIdx)];
        auto* ps = w.paramKey.isNotEmpty() ? const_cast<mimo::data::MimoParamSpec*>(m.findParameter(w.paramKey)) : nullptr;

        for (const auto& tf : lay.fields)
        {
            if (tf.rect.contains(pt))
            {
                st.editingFieldId = tf.id;
                st.editingText = tf.value;
                comp.repaint();
                return true;
            }
        }

        if (ps != nullptr)
        {
            if (lay.tierBtn.contains(pt))
            {
                DesignWorkbenchLogic::pushUndoSnapshot(st);
                const auto next = (ps->tier == mimo::data::ParamTier::Basic) ? mimo::data::ParamTier::Expert : mimo::data::ParamTier::Basic;
                DesignWorkbenchLogic::syncParamTierAutomation(m, ps->key, next);
                st.isDirty = true;
                comp.repaint();
                return true;
            }
            if (lay.modBtn.contains(pt))
            {
                DesignWorkbenchLogic::pushUndoSnapshot(st);
                ps->modulatable = !ps->modulatable;
                st.isDirty = true;
                comp.repaint();
                return true;
            }
            if (lay.macroBtn.contains(pt))
            {
                DesignWorkbenchLogic::pushUndoSnapshot(st);
                if (m.rockpiMacros.contains(ps->key))
                    m.rockpiMacros.removeString(ps->key);
                else if (m.rockpiMacros.size() < 8)
                    m.rockpiMacros.add(ps->key);
                st.isDirty = true;
                comp.repaint();
                return true;
            }
            for (int c = 0; c < 4; ++c)
            {
                if (lay.curveBtns[c].contains(pt))
                {
                    DesignWorkbenchLogic::pushUndoSnapshot(st);
                    ps->curve = static_cast<mimo::data::ParamCurve>(c);
                    st.isDirty = true;
                    comp.repaint();
                    return true;
                }
            }
        }

        if (lay.deleteBtn.contains(pt))
        {
            DesignWorkbenchLogic::pushUndoSnapshot(st);
            DesignWorkbenchLogic::removeWidgetAndCleanup(m, st.selectedWidgetIdx);
            st.selectedWidgetIdx = -1;
            st.inspectorOnModule = true;
            st.isDirty = true;
            comp.repaint();
            return true;
        }
    }

    comp.repaint();
    return true;
}

bool DesignWorkbenchInspector::handleMouseWheel(MainComponent& comp, const juce::Rectangle<float>& inspectorBody, float deltaY)
{
    auto& st = DesignWorkbenchView::getState(comp);
    const auto& m = st.currentManifest;
    const bool showModule = st.inspectorOnModule || st.selectedWidgetIdx < 0;
    const float ch = showModule ? layoutModuleInspector(m, inspectorBody, st.rightScrollY).contentH
                                : layoutControlInspector(m, st.selectedWidgetIdx, inspectorBody, st.rightScrollY).contentH;
    const float maxScroll = std::max(0.0f, ch - inspectorBody.getHeight() + 12.0f);
    st.rightScrollY = juce::jlimit(0.0f, maxScroll, st.rightScrollY - deltaY * 48.0f);
    comp.repaint();
    return true;
}

bool DesignWorkbenchInspector::handleKeyPressed(MainComponent& comp, const juce::KeyPress& key)
{
    auto& st = DesignWorkbenchView::getState(comp);
    if (st.editingFieldId.isEmpty())
        return false;

    if (key == juce::KeyPress::returnKey)
    {
        commitEditingField(st);
        comp.repaint();
        return true;
    }
    if (key == juce::KeyPress::escapeKey)
    {
        st.editingFieldId.clear();
        st.editingText.clear();
        comp.repaint();
        return true;
    }
    if (key == juce::KeyPress::backspaceKey)
    {
        if (st.editingText.isNotEmpty())
            st.editingText = st.editingText.dropLastCharacters(1);
        comp.repaint();
        return true;
    }
    const juce::juce_wchar ch = key.getTextCharacter();
    if (ch >= 32)
    {
        st.editingText += juce::String::charToString(ch);
        comp.repaint();
        return true;
    }
    return true;
}

} // namespace mimo
