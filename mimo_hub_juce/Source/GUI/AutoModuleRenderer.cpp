#include "AutoModuleRenderer.h"
#include "MainComponent.h"
#include "MiMOLookAndFeel.h"
#include "ThemeManager.h"
#include <algorithm>
#include <cmath>

namespace mimo
{

namespace
{
KnobParam* findNodeParam(CanvasNode& node, const juce::String& key) noexcept
{
    for (auto& p : node.directParams)
        if (p.key == key)
            return &p;
    return nullptr;
}

const KnobParam* findNodeParamConst(const CanvasNode& node, const juce::String& key) noexcept
{
    for (const auto& p : node.directParams)
        if (p.key == key)
            return &p;
    return nullptr;
}

juce::Colour getPortColour(const mimo::data::MimoPortSpec& port, mimo::ModuleFamily fam) noexcept
{
    switch (port.shapeType)
    {
        case PinShapeType::VisualHexagon:  return MiMOLookAndFeel::familyVisual;
        case PinShapeType::SyncSquare:     return port.id.startsWith("sync:chord") ? MiMOLookAndFeel::familyMix : MiMOLookAndFeel::familyTempo;
        case PinShapeType::MidiPentagon:   return MiMOLookAndFeel::familyInstrument;
        case PinShapeType::TriggerDiamond: return MiMOLookAndFeel::familyTempo;
        case PinShapeType::ModulationTri:  return MiMOLookAndFeel::familyInput;
        case PinShapeType::AudioCircle:
            if (port.id.startsWith("inst:"))
                return MiMOLookAndFeel::familyInstrument;
            return MiMOLookAndFeel::fountainInk;
        default:
            return MiMOLookAndFeel::familyColour(fam);
    }
}

void drawSliderWidget(juce::Graphics& g, const juce::Rectangle<float>& r, float normVal,
                      juce::Colour accent, const juce::String& label, const juce::String& valTxt,
                      bool isModulated, juce::Colour modCol)
{
    const float clamped = juce::jlimit(0.0f, 1.0f, normVal);
    const bool horizontal = (r.getWidth() > r.getHeight() * 1.15f);

    if (horizontal)
    {
        const juce::Rectangle<float> track(r.getX() + 6.0f, r.getY() + 18.0f, r.getWidth() - 12.0f, 12.0f);
        if (isModulated)
        {
            g.setColour(modCol);
            g.drawRoundedRectangle(track.expanded(2.0f), 5.0f, 1.6f);
        }
        g.setColour(MiMOLookAndFeel::paperBg);
        g.fillRoundedRectangle(track, 5.0f);
        if (clamped > 0.01f)
        {
            g.setColour(accent.withAlpha(0.85f));
            g.fillRoundedRectangle(track.withWidth(std::max(6.0f, track.getWidth() * clamped)), 5.0f);
        }
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.drawRoundedRectangle(track, 5.0f, 1.3f);

        const float thumbX = track.getX() + track.getWidth() * clamped;
        g.setColour(MiMOLookAndFeel::paperCard);
        g.fillEllipse(thumbX - 6.0f, track.getCentreY() - 6.0f, 12.0f, 12.0f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.drawEllipse(thumbX - 6.0f, track.getCentreY() - 6.0f, 12.0f, 12.0f, 1.4f);

        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(11.0f, juce::Font::bold));
        g.drawText(label, static_cast<int>(r.getX() + 6), static_cast<int>(r.getY()), static_cast<int>(r.getWidth() * 0.55f), 16, juce::Justification::centredLeft, true);
        g.setColour(MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font(10.5f, juce::Font::plain));
        g.drawText(valTxt, static_cast<int>(r.getX() + r.getWidth() * 0.5f), static_cast<int>(r.getY()), static_cast<int>(r.getWidth() * 0.5f - 6), 16, juce::Justification::centredRight, true);
    }
    else
    {
        const float trW = 14.0f;
        const float trH = std::max(28.0f, r.getHeight() - 32.0f);
        const juce::Rectangle<float> track(r.getCentreX() - trW * 0.5f, r.getY() + 4.0f, trW, trH);
        if (isModulated)
        {
            g.setColour(modCol);
            g.drawRoundedRectangle(track.expanded(2.0f), 5.0f, 1.6f);
        }
        g.setColour(MiMOLookAndFeel::paperBg);
        g.fillRoundedRectangle(track, 5.0f);
        const float fillH = trH * clamped;
        if (fillH > 2.0f)
        {
            g.setColour(accent.withAlpha(0.85f));
            g.fillRoundedRectangle(track.getX(), track.getBottom() - fillH, trW, fillH, 5.0f);
        }
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.drawRoundedRectangle(track, 5.0f, 1.3f);

        const int textY = static_cast<int>(track.getBottom() + 3.0f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(11.5f, juce::Font::bold));
        g.drawFittedText(label, static_cast<int>(r.getX()), textY, static_cast<int>(r.getWidth()), 14, juce::Justification::centred, 1);
        g.setColour(MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font(10.5f, juce::Font::plain));
        g.drawFittedText(valTxt, static_cast<int>(r.getX()), textY + 13, static_cast<int>(r.getWidth()), 13, juce::Justification::centred, 1);
    }
}

void drawToggleWidget(juce::Graphics& g, const juce::Rectangle<float>& r, int seed, bool isOn,
                      juce::Colour accent, const juce::String& label)
{
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(10.5f, juce::Font::bold));
    g.drawText(label, static_cast<int>(r.getX()), static_cast<int>(r.getY()), static_cast<int>(r.getWidth()), 14, juce::Justification::centred, true);

    const juce::Rectangle<float> pill(r.getX() + 4.0f, r.getY() + 16.0f, r.getWidth() - 8.0f, std::max(20.0f, r.getHeight() - 18.0f));
    MiMOLookAndFeel::drawSketchBox(g, pill, seed, isOn ? accent : MiMOLookAndFeel::paperBg, isOn ? 0.55f : 0.70f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(10.5f, juce::Font::bold));
    g.drawText(isOn ? "ON" : "OFF", pill.toNearestInt(), juce::Justification::centred);
}

void drawDropdownWidget(juce::Graphics& g, const juce::Rectangle<float>& r, int seed,
                        juce::Colour accent, const juce::String& label, const juce::String& valTxt)
{
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(10.5f, juce::Font::bold));
    g.drawText(label, static_cast<int>(r.getX()), static_cast<int>(r.getY()), static_cast<int>(r.getWidth()), 14, juce::Justification::centredLeft, true);

    const juce::Rectangle<float> box(r.getX(), r.getY() + 15.0f, r.getWidth(), std::max(22.0f, r.getHeight() - 17.0f));
    MiMOLookAndFeel::drawSketchBox(g, box, seed, accent, 0.22f, juce::Colours::transparentBlack, 1.2f, false, MiMOLookAndFeel::paperBg);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(10.5f, juce::Font::bold));
    g.drawText(valTxt, static_cast<int>(box.getX() + 6), static_cast<int>(box.getY()), static_cast<int>(box.getWidth() - 20), static_cast<int>(box.getHeight()), juce::Justification::centredLeft, true);
    g.drawText("v", static_cast<int>(box.getRight() - 16), static_cast<int>(box.getY()), 14, static_cast<int>(box.getHeight()), juce::Justification::centred);
}

void drawLcdNumericWidget(juce::Graphics& g, const juce::Rectangle<float>& r, int seed,
                          juce::Colour accent, const juce::String& label, const juce::String& valTxt)
{
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(10.5f, juce::Font::bold));
    g.drawText(label, static_cast<int>(r.getX()), static_cast<int>(r.getY()), static_cast<int>(r.getWidth()), 14, juce::Justification::centred, true);

    const float rowY = r.getY() + 16.0f;
    const float rowH = std::max(24.0f, r.getHeight() - 18.0f);
    const juce::Rectangle<float> minusR(r.getX(), rowY, 20.0f, rowH);
    const juce::Rectangle<float> plusR(r.getRight() - 20.0f, rowY, 20.0f, rowH);
    const juce::Rectangle<float> lcdR(minusR.getRight() + 2.0f, rowY, std::max(20.0f, plusR.getX() - minusR.getRight() - 4.0f), rowH);

    MiMOLookAndFeel::drawSketchBox(g, minusR, seed + 1, accent, 0.28f);
    MiMOLookAndFeel::drawSketchBox(g, plusR,  seed + 2, accent, 0.28f);
    g.setColour(juce::Colour(0xFF141820));
    g.fillRoundedRectangle(lcdR, 4.0f);
    g.setColour(accent);
    g.drawRoundedRectangle(lcdR, 4.0f, 1.1f);
    g.setFont(juce::Font(11.5f, juce::Font::bold));
    g.drawText(valTxt, lcdR.toNearestInt(), juce::Justification::centred, true);

    g.setColour(MiMOLookAndFeel::fountainInk);
    g.drawText("-", minusR.toNearestInt(), juce::Justification::centred);
    g.drawText("+", plusR.toNearestInt(), juce::Justification::centred);
}

void drawWaveformWidget(juce::Graphics& g, const juce::Rectangle<float>& r, juce::Colour accent, float phaseHint)
{
    g.setColour(MiMOLookAndFeel::paperBg);
    g.fillRoundedRectangle(r, 5.0f);
    g.setColour(MiMOLookAndFeel::borderSubtle);
    g.drawRoundedRectangle(r, 5.0f, 1.1f);

    juce::Path wave;
    const int steps = 28;
    for (int i = 0; i <= steps; ++i)
    {
        const float t = static_cast<float>(i) / static_cast<float>(steps);
        const float px = r.getX() + 4.0f + t * (r.getWidth() - 8.0f);
        const float env = std::sin(t * juce::MathConstants<float>::pi);
        const float py = r.getCentreY() - std::sin((t * 4.0f + phaseHint) * juce::MathConstants<float>::twoPi) * (r.getHeight() * 0.34f * env);
        if (i == 0) wave.startNewSubPath(px, py);
        else        wave.lineTo(px, py);
    }
    g.setColour(accent);
    g.strokePath(wave, juce::PathStrokeType(1.8f));
}

void drawDrumPadWidget(juce::Graphics& g, const juce::Rectangle<float>& r, int seed, juce::Colour accent, const juce::String& label, float peak)
{
    const float glowAlpha = juce::jlimit(0.28f, 0.85f, 0.28f + peak * 0.55f);
    MiMOLookAndFeel::drawSketchBox(g, r, seed, accent, glowAlpha, juce::Colours::transparentBlack, 1.5f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(11.0f, juce::Font::bold));
    g.drawText(label.isNotEmpty() ? label : "TEST", r.toNearestInt(), juce::Justification::centred, true);
}
} // namespace

juce::Point<float> AutoModuleRenderer::computeCardSize(const mimo::data::MimoModManifest& manifest, bool showExpert)
{
    const float baseW = std::max(264.0f, static_cast<float>(manifest.layout.widthUnits) * 112.0f);
    const float padX = manifest.inputs.empty() ? 0.0f : 16.0f;
    const float rightPad = manifest.outputs.empty() ? 24.0f : 48.0f;
    float maxY = 148.0f;
    float maxX = baseW;

    for (const auto& w : manifest.layout.widgets)
    {
        if (!isWidgetVisible(manifest, w, showExpert))
            continue;
        if (w.control == mimo::data::ControlWidgetKind::VuMeter)
            continue;
        maxX = std::max(maxX, static_cast<float>(w.x + w.w) + padX + rightPad);
        maxY = std::max(maxY, static_cast<float>(w.y + w.h + 24));
    }

    const int portRows = static_cast<int>(std::max(manifest.inputs.size(), manifest.outputs.size()));
    const float minPortsH = 52.0f + static_cast<float>(portRows) * 24.0f + 16.0f;
    const float finalW = static_cast<float>(((static_cast<int>(std::ceil(maxX)) + 7) / 8) * 8);
    const float finalH = static_cast<float>(((static_cast<int>(std::ceil(std::max(maxY, minPortsH))) + 7) / 8) * 8);
    return { finalW, finalH };
}

juce::Rectangle<float> AutoModuleRenderer::getTierToggleBounds(const juce::Rectangle<float>& box) noexcept
{
    return { box.getRight() - 92.0f, box.getY() + 8.0f, 38.0f, 18.0f };
}

juce::Rectangle<float> AutoModuleRenderer::getBypassPillBounds(const juce::Rectangle<float>& box) noexcept
{
    return { box.getRight() - 50.0f, box.getY() + 8.0f, 22.0f, 18.0f };
}

juce::Rectangle<float> AutoModuleRenderer::getCloseBtnBounds(const juce::Rectangle<float>& box) noexcept
{
    return { box.getRight() - 24.0f, box.getY() + 8.0f, 18.0f, 18.0f };
}

bool AutoModuleRenderer::isWidgetVisible(const mimo::data::MimoModManifest& manifest,
                                         const mimo::data::MimoLayoutWidget& widget,
                                         bool showExpert)
{
    if (showExpert || widget.paramKey.isEmpty())
        return true;
    const auto* p = manifest.findParameter(widget.paramKey);
    if (p == nullptr)
        return true;
    return p->tier == mimo::data::ParamTier::Basic;
}

juce::Rectangle<float> AutoModuleRenderer::getWidgetWorldBounds(const CanvasNode& node,
                                                                  const mimo::data::MimoModManifest& manifest,
                                                                  const mimo::data::MimoLayoutWidget& widget,
                                                                  bool /*showExpert*/)
{
    if (widget.control == mimo::data::ControlWidgetKind::VuMeter)
        return { node.pos.x + 16.0f, node.pos.y + node.size.y - 12.0f, node.size.x - 32.0f, 5.0f };

    const float padX = manifest.inputs.empty() ? 0.0f : 16.0f;
    return { node.pos.x + static_cast<float>(widget.x) + padX,
             node.pos.y + static_cast<float>(widget.y),
             static_cast<float>(widget.w),
             static_cast<float>(widget.h) };
}

bool AutoModuleRenderer::paintNodeIfHandled(juce::Graphics& g, MainComponent& comp, const CanvasNode& node,
                                            const juce::Rectangle<float>& box, int seed,
                                            bool isNodeSelected, juce::Colour glow)
{
    if (node.mimoModId.isEmpty())
        return false;

    const auto optManifest = mimo::data::MimoModRegistry::instance().findById(node.mimoModId);
    if (!optManifest.has_value())
        return false;

    const auto& manifest = *optManifest;
    const juce::Colour famCol = node.crayonColour.isTransparent()
                                    ? MiMOLookAndFeel::familyColour(manifest.family)
                                    : node.crayonColour;
    const juce::Colour sigCol = node.isBypassed ? famCol.withSaturation(0.08f).withAlpha(0.50f) : famCol;

    MiMOLookAndFeel::drawNeutralFamilyCard(g, box, seed, manifest.family, famCol,
                                           node.isBypassed, isNodeSelected, glow);

    // Pallino LED Mute/Bypass a sinistra
    const juce::Rectangle<float> led(box.getX() + 10.0f, box.getY() + 11.0f, 11.0f, 11.0f);
    g.setColour(node.isBypassed ? juce::Colour(0xFF4A443F) : MiMOLookAndFeel::familyMix.darker(0.35f));
    g.fillEllipse(led);
    g.setColour(node.isBypassed ? juce::Colour(0xFF888888) : MiMOLookAndFeel::familyMix);
    g.fillEllipse(led.reduced(2.0f));

    // Badge Famiglia + Titolo + Sommario
    const int titleRightPad = manifest.hasExpertParameters() ? 100 : 58;
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(13.5f, juce::Font::bold));
    g.drawText(node.label.isNotEmpty() ? node.label : manifest.name,
               static_cast<int>(box.getX() + 26), static_cast<int>(box.getY() + 7),
               static_cast<int>(box.getWidth() - 26 - titleRightPad), 18, juce::Justification::centredLeft, true);

    g.setColour(MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font(9.8f, juce::Font::plain));
    g.drawText(ThemeManager::getFamilyBadge(manifest.family) + juce::String(juce::CharPointer_UTF8(" \xe2\x80\xa2 .mimomod")),
               static_cast<int>(box.getX() + 26), static_cast<int>(box.getY() + 23),
               static_cast<int>(box.getWidth() - 26 - titleRightPad), 14, juce::Justification::centredLeft, true);

    // Toggle Base / Esperto (Progressive Disclosure)
    if (manifest.hasExpertParameters())
    {
        const auto tierB = getTierToggleBounds(box);
        MiMOLookAndFeel::drawSketchBox(g, tierB, seed + 70,
                                       node.showExpertParams ? famCol : MiMOLookAndFeel::paperBg,
                                       node.showExpertParams ? 0.45f : 0.65f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(8.8f, juce::Font::bold));
        g.drawText(node.showExpertParams ? "ESP" : "BASE", tierB.toNearestInt(), juce::Justification::centred);
    }

    // Toggle Bypass [ON/BYP] & [X]
    const auto bypB = getBypassPillBounds(box);
    MiMOLookAndFeel::drawSketchBox(g, bypB, seed + 98,
                                   node.isBypassed ? MiMOLookAndFeel::paperBg : MiMOLookAndFeel::familyMix,
                                   node.isBypassed ? 0.35f : 0.48f);
    g.setColour(node.isBypassed ? MiMOLookAndFeel::inkMuted : MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(8.5f, juce::Font::bold));
    g.drawText(node.isBypassed ? "BYP" : "ON", bypB.toNearestInt(), juce::Justification::centred);

    const auto closeB = getCloseBtnBounds(box);
    MiMOLookAndFeel::drawSketchBox(g, closeB, seed + 99, MiMOLookAndFeel::crayonCherry, 0.40f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(10.0f, juce::Font::bold));
    g.drawText("X", closeB.toNearestInt(), juce::Justification::centred);

    // Etichette Porte Input / Output
    g.setFont(juce::Font(7.8f, juce::Font::bold));
    for (size_t i = 0; i < manifest.inputs.size(); ++i)
    {
        const auto& port = manifest.inputs[i];
        const float py = box.getY() + 48.0f + static_cast<float>(i) * 24.0f;
        g.setColour(getPortColour(port, manifest.family));
        g.drawText(port.label.isNotEmpty() ? port.label : port.kind.toUpperCase(),
                   static_cast<int>(box.getX() + 7), static_cast<int>(py - 7.0f), 34, 14, juce::Justification::centredLeft, true);
    }
    for (size_t i = 0; i < manifest.outputs.size(); ++i)
    {
        const auto& port = manifest.outputs[i];
        if (node.hasHardwareInstLink && port.id == "audio:out")
            continue;
        const float py = box.getY() + 48.0f + static_cast<float>(i) * 24.0f;
        g.setColour(getPortColour(port, manifest.family));
        g.drawText(port.label.isNotEmpty() ? port.label : port.kind.toUpperCase(),
                   static_cast<int>(box.getRight() - 40), static_cast<int>(py - 7.0f), 33, 14, juce::Justification::centredRight, true);
    }

    // Mattoncini UI da layout.json
    bool hasVuWidget = false;
    for (size_t wi = 0; wi < manifest.layout.widgets.size(); ++wi)
    {
        const auto& w = manifest.layout.widgets[wi];
        if (!isWidgetVisible(manifest, w, node.showExpertParams))
            continue;

        const auto wb = getWidgetWorldBounds(node, manifest, w, node.showExpertParams);
        const auto* prm = w.paramKey.isNotEmpty() ? findNodeParamConst(node, w.paramKey) : nullptr;
        const auto* spec = w.paramKey.isNotEmpty() ? manifest.findParameter(w.paramKey) : nullptr;
        const float normVal = prm ? prm->getNormalized() : 0.5f;
        const juce::String lbl = w.label.isNotEmpty() ? w.label : (prm ? prm->label : w.id);
        const juce::String valStr = prm ? prm->getFormattedValue() : "";

        bool isModulated = false;
        juce::Colour modCol = MiMOLookAndFeel::familyInput;
        if (w.paramKey.isNotEmpty())
        {
            const juce::String targetPin = "param:direct." + w.paramKey;
            for (const auto& c : comp.cables)
            {
                if (c.targetNodeId == node.id && (c.targetPinId == targetPin || c.targetPinId == ("mod:" + w.paramKey)))
                {
                    isModulated = true;
                    modCol = c.colour;
                    break;
                }
            }
        }

        switch (w.control)
        {
            case mimo::data::ControlWidgetKind::Knob:
                MiMOLookAndFeel::drawCrayonKnob(g, wb, normVal, sigCol, lbl, valStr, (node.id + w.id).hashCode(), isModulated, modCol);
                break;
            case mimo::data::ControlWidgetKind::Slider:
                drawSliderWidget(g, wb, normVal, sigCol, lbl, valStr, isModulated, modCol);
                break;
            case mimo::data::ControlWidgetKind::Toggle:
                drawToggleWidget(g, wb, seed + 200 + static_cast<int>(wi), normVal >= 0.5f, sigCol, lbl);
                break;
            case mimo::data::ControlWidgetKind::Dropdown:
            {
                juce::String optStr = valStr;
                if (spec != nullptr && !spec->options.isEmpty() && prm != nullptr)
                {
                    const int idx = juce::jlimit(0, spec->options.size() - 1, juce::roundToInt(prm->value));
                    optStr = spec->options[idx];
                }
                drawDropdownWidget(g, wb, seed + 250 + static_cast<int>(wi), sigCol, lbl, optStr);
                break;
            }
            case mimo::data::ControlWidgetKind::LcdNumeric:
                drawLcdNumericWidget(g, wb, seed + 300 + static_cast<int>(wi), sigCol, lbl, valStr);
                break;
            case mimo::data::ControlWidgetKind::Waveform:
                drawWaveformWidget(g, wb, sigCol, normVal);
                break;
            case mimo::data::ControlWidgetKind::DrumPad:
                drawDrumPadWidget(g, wb, seed + 350 + static_cast<int>(wi), sigCol, lbl, node.peakLevel);
                break;
            case mimo::data::ControlWidgetKind::GroupBox:
                MiMOLookAndFeel::drawSketchBox(g, wb, seed + 400 + static_cast<int>(wi), sigCol, 0.12f, juce::Colours::transparentBlack, 1.0f, true);
                break;
            case mimo::data::ControlWidgetKind::VuMeter:
            {
                hasVuWidget = true;
                g.setColour(juce::Colour(0xFF1E222A));
                g.fillRoundedRectangle(wb, 2.0f);
                float ratio = node.isBypassed ? 0.03f : juce::jlimit(0.08f, 1.0f, std::max(0.12f, node.peakLevel));
                if (manifest.family == mimo::ModuleFamily::TempoBuddy)
                    ratio = node.isBypassed ? 0.04f : juce::jlimit(0.08f, 1.0f, comp.audioEngine.getNodeModulationValue(node.id, "mod:out"));
                g.setColour(ratio > 0.82f ? MiMOLookAndFeel::alarmRed : MiMOLookAndFeel::familyMix);
                g.fillRoundedRectangle(wb.withWidth(wb.getWidth() * ratio), 2.0f);
                break;
            }
        }
    }

    if (!hasVuWidget)
    {
        const juce::Rectangle<float> sigBar(box.getX() + 14.0f, box.getBottom() - 10.0f, box.getWidth() - 28.0f, 4.5f);
        g.setColour(juce::Colour(0xFF1E222A));
        g.fillRoundedRectangle(sigBar, 2.0f);
        const float ratio = node.isBypassed ? 0.03f : juce::jlimit(0.08f, 1.0f, std::max(0.12f, node.peakLevel));
        g.setColour(ratio > 0.82f ? MiMOLookAndFeel::alarmRed : MiMOLookAndFeel::familyMix);
        g.fillRoundedRectangle(sigBar.withWidth(sigBar.getWidth() * ratio), 2.0f);
    }

    return true;
}

bool AutoModuleRenderer::collectPinsForNode(const CanvasNode& node, std::vector<PinHit>& outPins)
{
    if (node.mimoModId.isEmpty())
        return false;
    const auto optManifest = mimo::data::MimoModRegistry::instance().findById(node.mimoModId);
    if (!optManifest.has_value())
        return false;

    const auto& manifest = *optManifest;
    for (size_t i = 0; i < manifest.inputs.size(); ++i)
    {
        const auto& p = manifest.inputs[i];
        const float py = node.pos.y + 48.0f + static_cast<float>(i) * 24.0f;
        const bool isMod = (p.shapeType == PinShapeType::ModulationTri);
        outPins.push_back({ node.id, p.id, false, isMod, getPortColour(p, manifest.family),
                            { node.pos.x, py }, { -1.0f, 0.0f }, p.shapeType });
    }

    for (size_t i = 0; i < manifest.outputs.size(); ++i)
    {
        const auto& p = manifest.outputs[i];
        if (node.hasHardwareInstLink && p.id == "audio:out")
            continue;
        const float py = node.pos.y + 48.0f + static_cast<float>(i) * 24.0f;
        const bool isMod = (p.shapeType == PinShapeType::ModulationTri);
        outPins.push_back({ node.id, p.id, true, isMod, getPortColour(p, manifest.family),
                            { node.pos.x + node.size.x, py }, { 1.0f, 0.0f }, p.shapeType });
    }

    return true;
}

bool AutoModuleRenderer::collectKnobsForNode(const CanvasNode& node, std::vector<KnobHit>& outKnobs)
{
    if (node.mimoModId.isEmpty())
        return false;
    const auto optManifest = mimo::data::MimoModRegistry::instance().findById(node.mimoModId);
    if (!optManifest.has_value())
        return false;

    const auto& manifest = *optManifest;
    for (const auto& w : manifest.layout.widgets)
    {
        if (!isWidgetVisible(manifest, w, node.showExpertParams))
            continue;
        if (w.paramKey.isEmpty())
            continue;
        if (w.control == mimo::data::ControlWidgetKind::Knob || w.control == mimo::data::ControlWidgetKind::Slider)
        {
            outKnobs.push_back({ node.id, "direct", w.paramKey,
                                 getWidgetWorldBounds(node, manifest, w, node.showExpertParams) });
        }
    }
    return true;
}

bool AutoModuleRenderer::handleMouseDown(MainComponent& comp, CanvasNode& node,
                                           const juce::Point<float>& worldPt, const juce::MouseEvent& e)
{
    if (node.mimoModId.isEmpty())
        return false;
    const auto optManifest = mimo::data::MimoModRegistry::instance().findById(node.mimoModId);
    if (!optManifest.has_value())
        return false;

    const auto& manifest = *optManifest;
    const juce::Rectangle<float> box(node.pos.x, node.pos.y, node.size.x, node.size.y);

    if (manifest.hasExpertParameters() && getTierToggleBounds(box).contains(worldPt))
    {
        comp.pushUndoSnapshot();
        node.showExpertParams = !node.showExpertParams;
        node.size = computeCardSize(manifest, node.showExpertParams);
        comp.repaint();
        return true;
    }

    if (getBypassPillBounds(box).contains(worldPt))
    {
        comp.pushUndoSnapshot();
        node.isBypassed = !node.isBypassed;
        comp.syncAudioRoutes();
        comp.repaint();
        return true;
    }

    for (const auto& w : manifest.layout.widgets)
    {
        if (!isWidgetVisible(manifest, w, node.showExpertParams))
            continue;
        const auto wb = getWidgetWorldBounds(node, manifest, w, node.showExpertParams);
        if (!wb.contains(worldPt))
            continue;

        if (w.control == mimo::data::ControlWidgetKind::DrumPad)
        {
            comp.selectedNodeId = node.id;
            comp.lastTriggerSourceCode.store(4);
            comp.triggerPulseAlpha.store(1.0f);
            comp.audioEngine.triggerInstrument(node.id, 0, 0.90f);
            comp.repaint();
            return true;
        }

        auto* prm = findNodeParam(node, w.paramKey);
        if (prm == nullptr)
            continue;

        if (w.control == mimo::data::ControlWidgetKind::Toggle)
        {
            comp.pushUndoSnapshot();
            prm->value = (prm->getNormalized() >= 0.5f) ? prm->minVal : prm->maxVal;
            comp.audioEngine.setModulation(node.id, prm->key, prm->getNormalized());
            comp.repaint();
            return true;
        }

        if (w.control == mimo::data::ControlWidgetKind::Dropdown)
        {
            const auto* spec = manifest.findParameter(w.paramKey);
            const int optCount = (spec != nullptr && !spec->options.isEmpty())
                                   ? spec->options.size()
                                   : juce::jmax(2, juce::roundToInt(prm->maxVal - prm->minVal) + 1);
            int cur = juce::jlimit(0, optCount - 1, juce::roundToInt(prm->value - prm->minVal));
            cur = e.mods.isRightButtonDown() ? ((cur - 1 + optCount) % optCount) : ((cur + 1) % optCount);
            comp.pushUndoSnapshot();
            prm->value = juce::jlimit(prm->minVal, prm->maxVal, prm->minVal + static_cast<float>(cur));
            comp.audioEngine.setModulation(node.id, prm->key, prm->getNormalized());
            comp.repaint();
            return true;
        }

        if (w.control == mimo::data::ControlWidgetKind::LcdNumeric)
        {
            const float rowY = wb.getY() + 16.0f;
            const float rowH = std::max(24.0f, wb.getHeight() - 18.0f);
            const juce::Rectangle<float> minusR(wb.getX(), rowY, 20.0f, rowH);
            const juce::Rectangle<float> plusR(wb.getRight() - 20.0f, rowY, 20.0f, rowH);
            const float step = (prm->maxVal - prm->minVal) > 20.0f ? 1.0f : (prm->maxVal - prm->minVal) * 0.05f;
            if (minusR.contains(worldPt))
            {
                comp.pushUndoSnapshot();
                prm->value = juce::jlimit(prm->minVal, prm->maxVal, prm->value - step);
                comp.audioEngine.setModulation(node.id, prm->key, prm->getNormalized());
                comp.repaint();
                return true;
            }
            if (plusR.contains(worldPt))
            {
                comp.pushUndoSnapshot();
                prm->value = juce::jlimit(prm->minVal, prm->maxVal, prm->value + step);
                comp.audioEngine.setModulation(node.id, prm->key, prm->getNormalized());
                comp.repaint();
                return true;
            }
        }
    }

    return false;
}

bool AutoModuleRenderer::handleDoubleClick(MainComponent& comp, CanvasNode& node, const juce::Point<float>& worldPt)
{
    if (node.mimoModId.isEmpty())
        return false;
    const auto optManifest = mimo::data::MimoModRegistry::instance().findById(node.mimoModId);
    if (!optManifest.has_value())
        return false;

    const auto& manifest = *optManifest;
    for (const auto& w : manifest.layout.widgets)
    {
        if (!isWidgetVisible(manifest, w, node.showExpertParams) || w.paramKey.isEmpty())
            continue;
        if (w.control == mimo::data::ControlWidgetKind::Knob || w.control == mimo::data::ControlWidgetKind::Slider)
        {
            if (getWidgetWorldBounds(node, manifest, w, node.showExpertParams).contains(worldPt))
            {
                if (auto* prm = findNodeParam(node, w.paramKey))
                {
                    comp.pushUndoSnapshot();
                    prm->value = prm->defaultVal;
                    comp.audioEngine.setModulation(node.id, prm->key, prm->getNormalized());
                    comp.repaint();
                    return true;
                }
            }
        }
    }
    return false;
}

} // namespace mimo
