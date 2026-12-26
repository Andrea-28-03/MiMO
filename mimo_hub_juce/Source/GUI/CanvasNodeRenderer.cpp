#include "CanvasRenderer.h"
#include "AutoModuleRenderer.h"
#include "CanvasNodeRenderer_Advanced.h"
#include "CanvasStage14Modules.h"
#include "VocalSketchModuleUi.h"
#include "SamplerModuleUi.h"
#include "AudioTrackModuleUi.h"
#include "SamplerRackUi.h"
#include "LibraryDeckUi.h"
#include "MixingEffectsUi.h"
#include "VisualModuleUi.h"
#include "RhythmSeqModuleUi.h"
#include "BuddyBandUi.h"
#include "WindModuleUi.h"
#include "PluginBridgeUi.h"
#include "ScriptNodeUi.h"
#include "MainComponent.h"
#include "MiMOLookAndFeel.h"
#include "ThemeManager.h"
#include <algorithm>

namespace mimo
{

void CanvasRenderer::drawMuteLed(juce::Graphics& g, float cx, float cy, bool isBypassed, int /*seed*/)
{
    // Fase 12.1.2: Pallino/LED Mute-Bypass sulla sinistra subito prima del titolo
    const juce::Rectangle<float> led(cx - 5.5f, cy - 5.5f, 11.0f, 11.0f);
    g.setColour(isBypassed ? juce::Colour(0xFF4A443F) : juce::Colour(0xFF1E3A24));
    g.fillEllipse(led);
    g.setColour(MiMOLookAndFeel::isComicStyle
                    ? MiMOLookAndFeel::comicInkColour()
                    : (isBypassed ? juce::Colour(0xFF888888) : juce::Colour(0xFF43A047)));
    g.drawEllipse(led, MiMOLookAndFeel::isComicStyle ? 1.9f : 1.2f);

    const juce::Colour glowCol = isBypassed ? juce::Colour(0xFF666666) : juce::Colour(0xFF69F0AE);
    g.setColour(glowCol);
    g.fillEllipse(led.reduced(2.0f));

    if (!isBypassed)
    {
        g.setColour(juce::Colours::white.withAlpha(0.85f));
        g.fillEllipse(cx - 2.5f, cy - 2.5f, 2.5f, 2.5f);
    }
}

void CanvasRenderer::paintCanvasNode(juce::Graphics& g, MainComponent& comp, const CanvasNode& node)
{
    const juce::Rectangle<float> box(node.pos.x, node.pos.y, node.size.x, node.size.y);
    const int seed = node.id.hashCode();
    const bool isNodeSelected = comp.isNodeSelected(node.id);
    const juce::Colour glow = isNodeSelected ? MiMOLookAndFeel::crayonCherry
                                             : ((node.id == comp.hoveredHwNodeId) ? MiMOLookAndFeel::crayonOchre : juce::Colours::transparentBlack);

    juce::Graphics::ScopedSaveState sss(g);
    if (node.isBypassed && node.type != NodeType::RockPiCentral)
        g.setOpacity(0.58f);

    if (AutoModuleRenderer::paintNodeIfHandled(g, comp, node, box, seed, isNodeSelected, glow))
    {
        return;
    }
    if (BuddyBandUi::paintIfHandled(g, comp, node, box, seed, isNodeSelected, glow))
    {
        return;
    }
    if (RhythmSeqModuleUi::paintIfHandled(g, comp, node, box, seed, isNodeSelected, glow))
    {
        return;
    }
    if (WindModuleUi::paintIfHandled(g, comp, node, box, seed, isNodeSelected, glow))
    {
        return;
    }
    else if (node.id.startsWith("hw-midi-keyboard"))
    {
        CanvasNodeRenderer_Advanced::paintMidiKeyboardNode(g, comp, node, box, seed, isNodeSelected, glow);
    }
    else if (node.id.startsWith("hw-midi-controller"))
    {
        CanvasNodeRenderer_Advanced::paintMidiControllerNode(g, comp, node, box, seed, isNodeSelected, glow);
    }
    else if (node.id.startsWith("node-submaster"))
    {
        CanvasNodeRenderer_Advanced::paintSubMasterNode(g, comp, node, box, seed, isNodeSelected, glow);
    }
    else if (node.id.startsWith("util-circle-sequencer"))
    {
        CanvasNodeRenderer_Advanced::paintCircleSequencerNode(g, comp, node, box, seed, isNodeSelected, glow);
    }
    else if (node.id.startsWith("util-drum-grid-sequencer"))
    {
        CanvasNodeRenderer_Advanced::paintDrumGridSequencerNode(g, comp, node, box, seed, isNodeSelected, glow);
    }
    else if (node.id.startsWith("util-piano-roll"))
    {
        CanvasNodeRenderer_Advanced::paintPianoRollNode(g, comp, node, box, seed, isNodeSelected, glow);
    }
    else if (node.id.startsWith("buddy-bpm"))
    {
        CanvasNodeRenderer_Advanced::paintBuddyBpmNode(g, comp, node, box, seed, isNodeSelected, glow);
    }
    else if (node.id.startsWith("buddy-steps"))
    {
        CanvasNodeRenderer_Advanced::paintBuddyStepsNode(g, comp, node, box, seed, isNodeSelected, glow);
    }
    else if (CanvasStage14Modules::paintNodeIfHandled(g, comp, node, box, seed, isNodeSelected, glow))
    {
        return;
    }
    else if (VocalSketchModuleUi::paintIfHandled(g, comp, node, box, seed, isNodeSelected, glow))
    {
        return;
    }
    else if (SamplerModuleUi::isSingleSamplerId(node.id))
    {
        SamplerModuleUi::paintSingleSamplerNode(g, comp, node, box, seed, isNodeSelected, glow);
        return;
    }
    else if (AudioTrackModuleUi::isVocalTrackId(node.id))
    {
        AudioTrackModuleUi::paintVocalTrackNode(g, comp, node, box, seed, isNodeSelected, glow);
        return;
    }
    else if (SamplerModuleUi::isFolderSamplerId(node.id))
    {
        SamplerModuleUi::paintFolderSamplerNode(g, comp, node, box, seed, isNodeSelected, glow);
        return;
    }
    else if (SamplerRackUi::isHandledId(node.id))
    {
        SamplerRackUi::paintIfHandled(g, comp, node, box, seed, isNodeSelected, glow);
        return;
    }
    else if (LibraryDeckUi::isHandledId(node.id))
    {
        LibraryDeckUi::paintIfHandled(g, comp, node, box, seed, isNodeSelected, glow);
        return;
    }
    else if (MixingEffectsUi::isHandledId(node.id))
    {
        MixingEffectsUi::paintIfHandled(g, comp, node, box, seed, isNodeSelected, glow);
        return;
    }
    else if (VisualModuleUi::isHandledId(node.id))
    {
        VisualModuleUi::paintIfHandled(g, comp, node, box, seed, isNodeSelected, glow);
        return;
    }
    else if (node.id.startsWith("buddy-chord"))
    {
        CanvasNodeRenderer_Advanced::paintBuddyChordNode(g, comp, node, box, seed, isNodeSelected, glow);
    }
    else if (node.id.startsWith("buddy-math"))
    {
        CanvasNodeRenderer_Advanced::paintBuddyMathNode(g, comp, node, box, seed, isNodeSelected, glow);
    }
    else if (node.id.startsWith("buddy-invert"))
    {
        CanvasNodeRenderer_Advanced::paintBuddyInvertNode(g, comp, node, box, seed, isNodeSelected, glow);
    }
    else if (node.type == NodeType::SongMixer || node.id.startsWith("node-song-mixer") || node.id.startsWith("mixer"))
    {
        CanvasNodeRenderer_Advanced::paintSongMixerNode(g, comp, node, box, seed, isNodeSelected, glow);
    }
    else if (node.type == NodeType::RockPiCentral)
    {
        paintRockPiNode(g, comp, node, box, seed, isNodeSelected, glow);
    }
    else if (node.type == NodeType::HardwareModule)
    {
        paintHardwareNode(g, comp, node, box, seed, isNodeSelected, glow);
    }
    else if (node.type == NodeType::NestedEffect)
    {
        paintNestedEffectNode(g, comp, node, box, seed, isNodeSelected, glow);
    }
    else if (node.type == NodeType::InstrumentNode)
    {
        paintInstrumentNode(g, comp, node, box, seed, isNodeSelected, glow);
    }
    else if (node.type == NodeType::MasterOut)
    {
        paintMasterOutNode(g, comp, node, box, seed, isNodeSelected, glow);
    }
}

void CanvasRenderer::paintRockPiNode(juce::Graphics& g, MainComponent& comp, const CanvasNode& node,
                                     const juce::Rectangle<float>& box, int seed, bool /*isNodeSelected*/, juce::Colour glow)
{
    if (comp.mimoImage.isValid())
    {
        if (node.id == comp.hoveredHwNodeId)
        {
            g.setColour(glow.withAlpha(0.35f));
            g.fillRoundedRectangle(box.expanded(8.0f), 18.0f);
        }

        if (MiMOLookAndFeel::isComicStyle)
        {
            const juce::Colour inkCol = MiMOLookAndFeel::comicInkColour();
            g.setColour(MiMOLookAndFeel::comicShadowColour().withAlpha(comp.isDarkMode ? 0.54f : 0.25f));
            g.fillRoundedRectangle(box.translated(5.0f, 6.5f), 16.0f);

            const auto backBox = box.translated(-3.5f, -4.0f);
            g.setColour(MiMOLookAndFeel::familyInstrument.interpolatedWith(MiMOLookAndFeel::familyTempo, 0.35f));
            g.fillRoundedRectangle(backBox, 16.0f);
            g.setColour(inkCol);
            g.drawRoundedRectangle(backBox, 16.0f, 2.2f);

            g.setColour(juce::Colour(0xFF1E1E1E));
            g.fillRoundedRectangle(box.reduced(1.0f), 15.0f);
        }
        else
        {
            g.setColour(juce::Colours::black.withAlpha(comp.isDarkMode ? 0.45f : 0.22f));
            g.fillRoundedRectangle(box.translated(0.0f, 6.0f).reduced(2.0f), 16.0f);

            g.setColour(juce::Colour(0xFF1E1E1E));
            g.fillRoundedRectangle(box.reduced(1.0f), 14.0f);

            if (comp.isDarkMode)
            {
                g.setColour(juce::Colours::white.withAlpha(0.15f));
                g.drawRoundedRectangle(box.expanded(1.0f), 16.0f, 1.2f);
            }
        }

        g.setOpacity(1.0f);
        g.drawImage(comp.mimoImage, box, juce::RectanglePlacement::stretchToFit);

        if (MiMOLookAndFeel::isComicStyle)
        {
            g.setColour(MiMOLookAndFeel::comicInkColour());
            g.drawRoundedRectangle(box.reduced(0.5f), 15.0f, 2.4f);
        }

        static constexpr float keyXFractions[5] = { 0.1490f, 0.2958f, 0.4426f, 0.5895f, 0.7349f };
        for (int i = 0; i < 5; ++i)
        {
            const float cx = box.getX() + box.getWidth() * keyXFractions[i];
            const float cy = box.getBottom() + 4.0f;
            const juce::String portPinId = "audio:p" + juce::String(i + 1);

            bool isConnected = false;
            juce::Colour connColour = MiMOLookAndFeel::crayonOchre;
            for (const auto& c : comp.cables)
            {
                if (c.targetNodeId == "rockpi" && c.targetPinId == portPinId)
                {
                    isConnected = true;
                    for (const auto& n : comp.nodes)
                    {
                        if (n.id == c.sourceNodeId)
                        {
                            connColour = n.hasInstrument ? n.crayonColour : MiMOLookAndFeel::crayonOchre;
                            break;
                        }
                    }
                    break;
                }
            }

            g.setColour(isConnected ? connColour : MiMOLookAndFeel::inkMuted);
            g.setFont(juce::Font(9.5f, juce::Font::bold));
            g.drawText("P" + juce::String(i + 1), static_cast<int>(cx - 12), static_cast<int>(cy + 8), 24, 12, juce::Justification::centred);
        }

        const float outX = box.getRight() + 4.0f;
        const float outY = box.getY() + box.getHeight() * 0.52f;
        g.setColour(MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font(9.0f, juce::Font::bold));
        g.drawText("OUT", static_cast<int>(outX - 12), static_cast<int>(outY + 8), 24, 12, juce::Justification::centred);
    }
    else
    {
        MiMOLookAndFeel::drawSketchBox(g, box, seed, MiMOLookAndFeel::crayonOchre, 0.25f, glow, 2.2f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(15.0f, juce::Font::bold));
        g.drawText("MiMO Central Hub", box.reduced(10).toNearestInt(), juce::Justification::centred);
    }
}

void CanvasRenderer::paintNestedEffectNode(juce::Graphics& g, MainComponent& comp, const CanvasNode& node,
                                           const juce::Rectangle<float>& box, int seed, bool isNodeSelected, juce::Colour glow)
{
    MiMOLookAndFeel::drawNeutralFamilyCard(g, box, seed, ModuleFamily::Effect, node.crayonColour,
                                           node.isBypassed, isNodeSelected, glow);

    if (node.isVerticalFlow)
    {
        juce::Rectangle<float> topPlug(box.getX() + 18.0f, box.getY() - 4.0f, 22.0f, 8.0f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.fillRoundedRectangle(topPlug, 2.0f);

        juce::Rectangle<float> botPlug(box.getX() + 18.0f, box.getBottom() - 4.0f, 22.0f, 8.0f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.fillRoundedRectangle(botPlug, 2.0f);
    }

    g.setFont(juce::Font(9.5f, juce::Font::bold));
    g.setColour(MiMOLookAndFeel::inkMuted);
    g.drawText("IN", static_cast<int>(box.getX() + 8), static_cast<int>(box.getY() + 26), 24, 14, juce::Justification::centredLeft);
    g.drawText("OUT", static_cast<int>(box.getRight() - 32), static_cast<int>(box.getY() + 26), 24, 14, juce::Justification::centredRight);

    drawMuteLed(g, box.getX() + 16.0f, box.getY() + 18.0f, node.isBypassed, seed);

    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(14.0f, juce::Font::bold));
    g.drawText(node.label, static_cast<int>(box.getX() + 28), static_cast<int>(box.getY() + 8), static_cast<int>(box.getWidth() - 95), 20, juce::Justification::centredLeft);
    g.setColour(MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font(11.0f, juce::Font::plain));
    g.drawText(node.subtitle, static_cast<int>(box.getX() + 28), static_cast<int>(box.getY() + 26), static_cast<int>(box.getWidth() - 95), 16, juce::Justification::centredLeft);

    juce::Rectangle<float> closeBtn(box.getRight() - 25.0f, box.getY() + 8.0f, 18.0f, 18.0f);
    MiMOLookAndFeel::drawSketchBox(g, closeBtn, seed + 99, MiMOLookAndFeel::crayonCherry, 0.40f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(10.5f, juce::Font::bold));
    g.drawText("X", closeBtn.toNearestInt(), juce::Justification::centred);

    juce::Rectangle<float> pwrBtn(box.getRight() - 48.0f, box.getY() + 8.0f, 18.0f, 18.0f);
    MiMOLookAndFeel::drawSketchBox(g, pwrBtn, seed + 98, node.isBypassed ? MiMOLookAndFeel::paperBg : MiMOLookAndFeel::crayonSage,
                                   node.isBypassed ? 0.35f : 0.70f);
    g.setColour(node.isBypassed ? MiMOLookAndFeel::inkMuted : MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(9.0f, juce::Font::bold));
    g.drawText(node.isBypassed ? "BYP" : "ON", pwrBtn.toNearestInt(), juce::Justification::centred);

    if (PluginBridgeUi::isVst3Node(node))
        PluginBridgeUi::paintVst3Controls(g, comp, node, box, seed);

    const auto canvasKnobs = comp.collectCanvasKnobs();
    for (const auto& kh : canvasKnobs)
    {
        if (kh.nodeId != node.id) continue;
        bool found = false;
        for (const auto& b : node.innerBlocks)
        {
            if (b.id != kh.blockId) continue;
            for (const auto& p : b.params)
            {
                if (p.key != kh.paramKey) continue;
                bool isModulated = false;
                juce::Colour modCol = MiMOLookAndFeel::crayonOchre;
                const juce::String targetPin = "param:" + b.id + "." + p.key;
                for (const auto& c : comp.cables)
                    if (c.targetNodeId == node.id && (c.targetPinId == targetPin || c.targetPinId == ("mod:" + p.key))) { isModulated = true; modCol = c.colour; break; }
                if (p.key == "mod_wheel")
                    MiMOLookAndFeel::drawModWheel(g, kh.worldBounds, p.getNormalized(), MiMOLookAndFeel::crayonOchre, p.label, p.getFormattedValue(), isModulated, modCol);
                else if (p.controlStyle == KnobParam::ControlStyle::ToggleButton)
                    MiMOLookAndFeel::drawCrayonToggleButton(g, kh.worldBounds, p.getNormalized() >= 0.5f, node.crayonColour, p.label, (node.id + p.key).hashCode(), isModulated, modCol);
                else if (p.controlStyle == KnobParam::ControlStyle::Fader)
                    MiMOLookAndFeel::drawCrayonFader(g, kh.worldBounds, p.getNormalized(), node.crayonColour, p.label, p.getFormattedValue(), (node.id + p.key).hashCode(), isModulated, modCol);
                else
                    MiMOLookAndFeel::drawCrayonKnob(g, kh.worldBounds, p.getNormalized(), node.crayonColour, p.label, p.getFormattedValue(), (node.id + p.key).hashCode(), isModulated, modCol);
                found = true; break;
            }
            if (found) break;
        }
        if (!found)
        {
            for (const auto& p : node.directParams)
            {
                if (p.key != kh.paramKey) continue;
                bool isModulated = false;
                juce::Colour modCol = MiMOLookAndFeel::crayonCyan;
                const juce::String targetPin = "param:direct." + p.key;
                for (const auto& c : comp.cables)
                    if (c.targetNodeId == node.id && (c.targetPinId == targetPin || c.targetPinId == ("mod:" + p.key))) { isModulated = true; modCol = c.colour; break; }
                if (p.key == "mod_wheel")
                    MiMOLookAndFeel::drawModWheel(g, kh.worldBounds, p.getNormalized(), MiMOLookAndFeel::crayonOchre, p.label, p.getFormattedValue(), isModulated, modCol);
                else if (p.controlStyle == KnobParam::ControlStyle::ToggleButton)
                    MiMOLookAndFeel::drawCrayonToggleButton(g, kh.worldBounds, p.getNormalized() >= 0.5f, node.crayonColour, p.label, (node.id + p.key).hashCode(), isModulated, modCol);
                else if (p.controlStyle == KnobParam::ControlStyle::Fader)
                    MiMOLookAndFeel::drawCrayonFader(g, kh.worldBounds, p.getNormalized(), node.crayonColour, p.label, p.getFormattedValue(), (node.id + p.key).hashCode(), isModulated, modCol);
                else
                    MiMOLookAndFeel::drawCrayonKnob(g, kh.worldBounds, p.getNormalized(), node.crayonColour, p.label, p.getFormattedValue(), (node.id + p.key).hashCode(), isModulated, modCol);
                break;
            }
        }
    }

    juce::Rectangle<float> sigBar(box.getX() + 14.0f, box.getBottom() - 10.0f, box.getWidth() - 28.0f, 4.5f);
    g.setColour(juce::Colour(0xFF1E222A));
    g.fillRoundedRectangle(sigBar, 2.0f);
    const float fxRatio = node.isBypassed ? 0.03f : juce::jlimit(0.08f, 1.0f, std::max(0.14f, node.peakLevel));
    g.setColour(fxRatio > 0.78f ? MiMOLookAndFeel::crayonCherry : juce::Colour(0xFF4ADE80));
    g.fillRoundedRectangle(sigBar.withWidth(sigBar.getWidth() * fxRatio), 2.0f);
}

void CanvasRenderer::paintMasterOutNode(juce::Graphics& g, MainComponent& /*comp*/, const CanvasNode& node,
                                        const juce::Rectangle<float>& box, int seed, bool isNodeSelected, juce::Colour glow)
{
    MiMOLookAndFeel::drawNeutralFamilyCard(g, box, seed, ModuleFamily::MixOutput, MiMOLookAndFeel::familyMix,
                                           node.isBypassed, isNodeSelected, glow);

    g.setFont(juce::Font(9.5f, juce::Font::bold));
    g.setColour(MiMOLookAndFeel::inkMuted);
    g.drawText("IN", static_cast<int>(box.getX() + 8), static_cast<int>(box.getY() + 26), 24, 14, juce::Justification::centredLeft);

    drawMuteLed(g, box.getX() + 16.0f, box.getY() + 18.0f, node.isBypassed, seed);

    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(14.0f, juce::Font::bold));
    g.drawText(node.label, static_cast<int>(box.getX() + 26), static_cast<int>(box.getY() + 10), static_cast<int>(box.getWidth() - 32), 18, juce::Justification::centred);
    g.setColour(MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font(11.0f, juce::Font::plain));
    g.drawText(node.subtitle, static_cast<int>(box.getX() + 12), static_cast<int>(box.getY() + 27), 140, 15, juce::Justification::centred);

    if (!node.directParams.empty())
    {
        const auto& p = node.directParams[0];
        juce::Rectangle<float> kb(box.getX() + 25.0f, box.getY() + 52.0f, box.getWidth() - 50.0f, 88.0f);
        MiMOLookAndFeel::drawCrayonKnob(g, kb, p.getNormalized(), node.crayonColour,
                                        p.label, p.getFormattedValue(), seed + 9);
    }
}

} // namespace mimo
