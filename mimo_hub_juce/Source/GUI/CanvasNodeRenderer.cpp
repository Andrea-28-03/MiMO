#include "CanvasRenderer.h"
#include "CanvasNodeRenderer_Advanced.h"
#include "CanvasStage14Modules.h"
#include "PluginBridgeUi.h"
#include "ScriptNodeUi.h"
#include "MainComponent.h"
#include "MiMOLookAndFeel.h"
#include "MiMOEyeDrawer.h"
#include "../Audio/Modules/Instruments/MiMOSoundBank.h"
#include <algorithm>

namespace mimo
{

static void drawMuteLed(juce::Graphics& g, float cx, float cy, bool isBypassed, int seed)
{
    // Fase 12.1.2: Pallino/LED Mute-Bypass sulla sinistra subito prima del titolo
    const juce::Rectangle<float> led(cx - 5.5f, cy - 5.5f, 11.0f, 11.0f);
    g.setColour(isBypassed ? juce::Colour(0xFF4A443F) : juce::Colour(0xFF1E3A24));
    g.fillEllipse(led);
    g.setColour(isBypassed ? juce::Colour(0xFF888888) : juce::Colour(0xFF43A047));
    g.drawEllipse(led, 1.2f);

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
        g.setOpacity(0.55f);

    if (node.id.startsWith("hw-midi-keyboard"))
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

        g.setColour(juce::Colours::black.withAlpha(comp.isDarkMode ? 0.45f : 0.22f));
        g.fillRoundedRectangle(box.translated(0.0f, 6.0f).reduced(2.0f), 16.0f);

        g.setColour(juce::Colour(0xFF1E1E1E));
        g.fillRoundedRectangle(box.reduced(1.0f), 14.0f);

        if (comp.isDarkMode)
        {
            g.setColour(juce::Colours::white.withAlpha(0.15f));
            g.drawRoundedRectangle(box.expanded(1.0f), 16.0f, 1.2f);
        }

        g.setOpacity(1.0f);
        g.drawImage(comp.mimoImage, box, juce::RectanglePlacement::stretchToFit);

        // Badge porte P1..P5 sotto ai tasti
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

        // Badge OUT sul lato destro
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

void CanvasRenderer::paintHardwareNode(juce::Graphics& g, MainComponent& comp, const CanvasNode& node,
                                       const juce::Rectangle<float>& box, int seed, bool isNodeSelected, juce::Colour glow)
{
    g.setColour(MiMOLookAndFeel::paperCard);
    g.fillRoundedRectangle(box.reduced(1.0f), 8.0f);

    const juce::Colour fillCol = node.hasInstrument ? node.crayonColour : juce::Colours::transparentBlack;
    MiMOLookAndFeel::drawSketchBox(g, box, seed, fillCol, node.hasInstrument ? 0.72f : 0.0f, glow, isNodeSelected ? 3.0f : 2.0f, false, MiMOLookAndFeel::paperCard);

    // Presa fisica superiore verso MiMO
    juce::Rectangle<float> plug(box.getX() + 18.0f, box.getY() - 4.0f, 22.0f, 8.0f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.fillRoundedRectangle(plug, 2.0f);

    // Pallino LED Mute/Bypass (Fase 12.1.2) — pillola P1/P2 rimossa per pulizia
    drawMuteLed(g, box.getX() + 18.0f, box.getY() + 18.0f, node.isBypassed, seed);

    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(14.0f, juce::Font::bold));
    g.drawText(node.label, static_cast<int>(box.getX() + 30), static_cast<int>(box.getY() + 8), 165, 20, juce::Justification::centredLeft, true);
    g.setColour(MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font(11.0f, juce::Font::plain));
    g.drawText(node.subtitle, static_cast<int>(box.getX() + 30), static_cast<int>(box.getY() + 25), 168, 16, juce::Justification::centredLeft, true);

    // Pulsante di eliminazione [X] per TUTTI i moduli hardware
    juce::Rectangle<float> closeBtn(box.getRight() - 25.0f, box.getY() + 8.0f, 18.0f, 18.0f);
    MiMOLookAndFeel::drawSketchBox(g, closeBtn, seed + 99, MiMOLookAndFeel::crayonCherry, 0.40f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(10.5f, juce::Font::bold));
    g.drawText("X", closeBtn.toNearestInt(), juce::Justification::centred);

    // Moduli Vision AI: pulsanti CFG (Vision Studio) e VID / IA
    if (node.isAnyVisionNode())
    {
        const auto cfgBtn = MiMOEyeDrawer::getEyeCardConfigButtonBounds(box);
        MiMOLookAndFeel::drawSketchBox(g, cfgBtn, seed + 98, MiMOLookAndFeel::crayonCyan, 0.50f);
        g.setColour(MiMOLookAndFeel::fountainInk); g.setFont(juce::Font(8.5f, juce::Font::bold));
        g.drawText("CFG", cfgBtn.toNearestInt(), juce::Justification::centred);

        const auto vidBtn = MiMOEyeDrawer::getEyeCardViewToggleButtonBounds(box);
        MiMOLookAndFeel::drawSketchBox(g, vidBtn, seed + 97, comp.eyeShowVideo ? MiMOLookAndFeel::crayonSage : MiMOLookAndFeel::paperBg, comp.eyeShowVideo ? 0.60f : 0.40f);
        g.setColour(MiMOLookAndFeel::fountainInk); g.setFont(juce::Font(8.0f, juce::Font::bold));
        const juce::String vidLabel = comp.eyeShowVideo
            ? "VID"
            : (node.isFaceVisionNode() ? "IA" : (node.isBodyVisionNode() ? "BODY" : "SKEL"));
        g.drawText(vidLabel, vidBtn.toNearestInt(), juce::Justification::centred);
    }

    if (node.isIntegratedMic || node.id == "hw-mic")
    {
        juce::Rectangle<float> vuBox(box.getX() + 12.0f, box.getY() + 46.0f, box.getWidth() - 24.0f, 22.0f);
        MiMOLookAndFeel::drawSketchBox(g, vuBox, seed + 101, comp.micTriggerFired ? MiMOLookAndFeel::crayonCherry : MiMOLookAndFeel::paperBg,
                                       comp.micTriggerFired ? 0.75f : 0.35f, juce::Colours::transparentBlack, 1.2f);
        if (comp.micTriggerFired)
        {
            g.setColour(MiMOLookAndFeel::polaroidWhite); g.setFont(juce::Font(10.0f, juce::Font::bold));
            g.drawText("TRIG! COLPO RILEVATO", vuBox.toNearestInt(), juce::Justification::centred);
        }
        else
        {
            const float curLevel = comp.realMicLevel.load();
            const float lvlW = (vuBox.getWidth() - 4.0f) * juce::jlimit(0.0f, 1.0f, curLevel);
            if (lvlW > 1.0f)
            {
                g.setColour(curLevel > 0.65f ? MiMOLookAndFeel::crayonCherry : (curLevel > 0.40f ? MiMOLookAndFeel::crayonOchre : MiMOLookAndFeel::crayonSage));
                g.fillRoundedRectangle(vuBox.getX() + 2.0f, vuBox.getY() + 2.0f, lvlW, vuBox.getHeight() - 4.0f, 2.0f);
            }
            const float thX = vuBox.getX() + 2.0f + (vuBox.getWidth() - 4.0f) * comp.getMicThreshold();
            g.setColour(MiMOLookAndFeel::crayonCherry);
            g.drawLine(thX, vuBox.getY() + 1.0f, thX, vuBox.getBottom() - 1.0f, 2.5f);
            juce::Path notch;
            notch.addTriangle(thX - 4.0f, vuBox.getY() + 1.0f, thX + 4.0f, vuBox.getY() + 1.0f, thX, vuBox.getY() + 6.0f);
            notch.addTriangle(thX - 4.0f, vuBox.getBottom() - 1.0f, thX + 4.0f, vuBox.getBottom() - 1.0f, thX, vuBox.getBottom() - 6.0f);
            g.fillPath(notch);
            g.setColour(MiMOLookAndFeel::fountainInk); g.setFont(juce::Font(8.5f, juce::Font::bold));
            g.drawText("LIVE: " + juce::String(static_cast<int>(curLevel * 100)) + "%", static_cast<int>(vuBox.getX() + 6), static_cast<int>(vuBox.getY()), 65, static_cast<int>(vuBox.getHeight()), juce::Justification::centredLeft);
            g.drawText("SOGLIA: " + juce::String(static_cast<int>(comp.getMicThreshold() * 100)) + "%", static_cast<int>(vuBox.getRight() - 75), static_cast<int>(vuBox.getY()), 70, static_cast<int>(vuBox.getHeight()), juce::Justification::centredRight);
        }

        const float rowY = box.getY() + 72.0f;
        const bool isClock = comp.micContinuousRetrigger.load();
        juce::Rectangle<float> modeBtn(box.getX() + 12.0f, rowY, 108.0f, 20.0f);
        MiMOLookAndFeel::drawSketchBox(g, modeBtn, seed + 102, isClock ? MiMOLookAndFeel::crayonCherry : MiMOLookAndFeel::crayonOchre, isClock ? 0.65f : 0.40f);
        g.setColour(MiMOLookAndFeel::fountainInk); g.setFont(juce::Font(9.0f, juce::Font::bold));
        g.drawText(isClock ? "MODO: CLOCK 120" : "MODO: COLPO (HIT)", modeBtn.toNearestInt(), juce::Justification::centred);

        juce::Rectangle<float> voxBox(modeBtn.getRight() + 6.0f, rowY, box.getWidth() - 24.0f - 114.0f, 20.0f);
        g.setColour(MiMOLookAndFeel::paperBg); g.fillRoundedRectangle(voxBox, 3.0f);
        g.setColour(comp.micIsVoiced.load() ? MiMOLookAndFeel::crayonCyan : MiMOLookAndFeel::inkMuted); g.drawRoundedRectangle(voxBox, 3.0f, 1.0f);
        juce::String voxText = "VOX: " + comp.micCurrentNoteName + (comp.micIsVoiced.load()
            ? (" (" + juce::String(static_cast<int>(comp.micDetectedPitchHz.load())) + "Hz)")
            : (" | ENV " + juce::String(static_cast<int>(comp.micDynamicEnvelope.load() * 100)) + "%"));
        g.setColour(comp.micIsVoiced.load() ? MiMOLookAndFeel::fountainInk : MiMOLookAndFeel::inkMuted); g.setFont(juce::Font(9.0f, juce::Font::bold));
        g.drawText(voxText, voxBox.toNearestInt(), juce::Justification::centred);

        juce::Rectangle<float> trigRow(box.getX() + 12.0f, box.getY() + 96.0f, box.getWidth() - 24.0f, 24.0f);
        g.setColour(juce::Colour(0xFFFF7A18).withAlpha(0.18f)); g.fillRoundedRectangle(trigRow, 4.0f);
        g.setColour(juce::Colour(0xFFFF7A18)); g.drawRoundedRectangle(trigRow, 4.0f, 1.2f);
        g.setFont(juce::Font(10.5f, juce::Font::bold));
        g.drawText(isClock ? "Clock Out (Impulsi)" : "Trigger Colpo", static_cast<int>(trigRow.getX() + 8), static_cast<int>(trigRow.getY()), 130, static_cast<int>(trigRow.getHeight()), juce::Justification::centredLeft);

        juce::Rectangle<float> testBtn(trigRow.getRight() - 50.0f, trigRow.getY() + 2.0f, 44.0f, 20.0f);
        MiMOLookAndFeel::drawSketchBox(g, testBtn, seed + 105, MiMOLookAndFeel::crayonOchre, 0.40f);
        g.setColour(MiMOLookAndFeel::fountainInk); g.setFont(juce::Font(9.0f, juce::Font::bold));
        g.drawText("TEST", testBtn.toNearestInt(), juce::Justification::centred);

        float my = box.getY() + 124.0f;
        for (const auto& m : node.modOutputs)
        {
            juce::Rectangle<float> row(box.getX() + 12.0f, my, box.getWidth() - 24.0f, 24.0f);
            g.setColour(m.colour.withAlpha(0.20f)); g.fillRoundedRectangle(row, 4.0f);
            g.setColour(MiMOLookAndFeel::fountainInk); g.drawRoundedRectangle(row, 4.0f, 1.0f);
            g.setFont(juce::Font(10.0f, juce::Font::bold));
            g.drawText(m.label, static_cast<int>(row.getX() + 8), static_cast<int>(row.getY()), 130, static_cast<int>(row.getHeight()), juce::Justification::centredLeft);
            for (const auto& c : comp.cables)
                if (c.sourceNodeId == node.id && (c.sourcePinId == m.key || c.sourcePinId == "mod:" + m.key))
                {
                    juce::Rectangle<float> discBtn(row.getRight() - 36.0f, row.getY() + 3.0f, 18.0f, 18.0f);
                    MiMOLookAndFeel::drawSketchBox(g, discBtn, seed + 888, MiMOLookAndFeel::crayonCherry, 0.40f);
                    g.setColour(MiMOLookAndFeel::fountainInk); g.setFont(juce::Font(8.5f, juce::Font::bold));
                    g.drawText("X", discBtn.toNearestInt(), juce::Justification::centred);
                    break;
                }
            my += 28.0f;
        }
    }
    else if (node.isAnyVisionNode())
    {
        juce::Rectangle<float> camBox(box.getX() + 12.0f, box.getY() + 46.0f, box.getWidth() - 24.0f, CanvasNode::kVisionCamBoxHeight);
        MiMOLookAndFeel::drawSketchBox(g, camBox, seed + 201, MiMOLookAndFeel::paperBg, 0.85f, juce::Colours::transparentBlack, 1.3f);

        juce::Image camFrame;
        {
            const juce::ScopedLock sl(comp.cameraLock);
            camFrame = comp.latestWebcamImage;
        }

        const auto innerCamBox = camBox.reduced(2.0f);
        const bool isHand = node.isHandVisionNode();
        const bool isBody = node.isBodyVisionNode();
        const bool isGest = node.isGestureVisionNode();
        const bool hasOverlayData = isHand ? (comp.latestEyeState.hasHand || comp.latestEyeState.hasSecondaryHand)
                                  : isBody ? comp.latestBodyState.detected
                                  : isGest ? (comp.latestEyeState.hasHand || comp.latestEyeState.hasSecondaryHand
                                              || !comp.latestEyeState.extraHands.empty()
                                              || comp.latestFaceState.detected || comp.latestBodyState.detected
                                              || !comp.latestGestureState.touchLinks.empty())
                                           : comp.latestFaceState.detected;

        auto drawOverlayForNode = [&](juce::Rectangle<float> targetArea, bool overVid)
        {
            if (isHand || node.id == "hw-gest-hands")
            {
                MiMOEyeDrawer::drawHandSkeleton(g, targetArea, comp.latestEyeState, overVid,
                                                comp.isHandEnabled(false), comp.isHandEnabled(true),
                                                comp.isHandTriggersEnabled(false), comp.isHandTriggersEnabled(true));
                MiMOEyeDrawer::drawSocialTouchOverlay(g, targetArea, comp.latestGestureState, overVid);
            }
            else if (isBody || node.id == "hw-gest-body")
            {
                MiMOEyeDrawer::drawBodySkeletonOverlay(g, targetArea, comp.latestBodyState, overVid);
            }
            else if (node.id == "hw-gest-social")
            {
                MiMOEyeDrawer::drawBodySkeletonOverlay(g, targetArea, comp.latestBodyState, overVid);
                MiMOEyeDrawer::drawHandSkeleton(g, targetArea, comp.latestEyeState, overVid,
                                                true, true, false, false);
                MiMOEyeDrawer::drawSocialTouchOverlay(g, targetArea, comp.latestGestureState, overVid);
            }
            else if (node.id == "hw-gest-face")
            {
                MiMOEyeDrawer::drawFaceModuleOverlay(g, targetArea, "hw-eyes", comp.latestFaceState, overVid);
                MiMOEyeDrawer::drawFaceModuleOverlay(g, targetArea, "hw-smile", comp.latestFaceState, overVid);
            }
            else
            {
                MiMOEyeDrawer::drawFaceModuleOverlay(g, targetArea, node.id, comp.latestFaceState, overVid);
            }
        };

        const bool camErrored = (comp.cameraState.load() == static_cast<int>(HwState::Error));
        const bool workerErrored = (comp.eyeServer != nullptr &&
                                    comp.eyeServer->getWorkerState() == mimo::MiMOEyeServer::WorkerState::Error);

        if (comp.eyeShowVideo && camFrame.isValid())
        {
            const float imgW = static_cast<float>(camFrame.getWidth());
            const float imgH = static_cast<float>(camFrame.getHeight());
            const auto videoBox = juce::RectanglePlacement(juce::RectanglePlacement::centred)
                .appliedTo(juce::Rectangle<float>(0.0f, 0.0f, imgW, imgH), innerCamBox);

            g.saveState();
            g.reduceClipRegion(innerCamBox.toNearestInt());
            g.setColour(juce::Colour(0xff14161c));
            g.fillRect(innerCamBox);
            g.setImageResamplingQuality(juce::Graphics::lowResamplingQuality);
            g.drawImageWithin(camFrame,
                              static_cast<int>(innerCamBox.getX()), static_cast<int>(innerCamBox.getY()),
                              static_cast<int>(innerCamBox.getWidth()), static_cast<int>(innerCamBox.getHeight()),
                              juce::RectanglePlacement::centred);
            drawOverlayForNode(videoBox, true);
            g.restoreState();
        }
        else if (hasOverlayData)
        {
            g.saveState();
            g.reduceClipRegion(innerCamBox.toNearestInt());
            drawOverlayForNode(innerCamBox, false);
            g.restoreState();
        }
        else
        {
            g.setColour(camErrored ? MiMOLookAndFeel::crayonCherry : MiMOLookAndFeel::inkMuted);
            g.setFont(juce::Font(9.5f, camErrored ? juce::Font::bold : juce::Font::italic));
            const juce::String msg = (workerErrored && !camErrored)
                ? comp.eyeServer->getWorkerStatusText()
                : comp.getCameraStatusText();
            g.drawFittedText(msg, camBox.reduced(6.0f).toNearestInt(), juce::Justification::centred, 3);
        }

        if (workerErrored && camFrame.isValid())
        {
            const juce::Rectangle<float> warnStrip(innerCamBox.getX() + 3.0f, innerCamBox.getY() + 3.0f,
                                                   innerCamBox.getWidth() - 6.0f, 15.0f);
            g.setColour(MiMOLookAndFeel::crayonCherry.withAlpha(0.88f));
            g.fillRoundedRectangle(warnStrip, 3.0f);
            g.setColour(juce::Colours::white);
            g.setFont(juce::Font(8.2f, juce::Font::bold));
            g.drawText("AI Errore: clicca CFG per dettagli", warnStrip.toNearestInt(), juce::Justification::centred);
        }

        // Barra info risoluzione/latenza + pulsante ESPANDI FULL sotto l'anteprima
        const float stripY = box.getY() + 153.0f;
        juce::Rectangle<float> infoStrip(box.getX() + 12.0f, stripY, box.getWidth() - 110.0f, 19.0f);
        const int fpsVal = (comp.eyeServer != nullptr) ? comp.eyeServer->getClientFps() : 0;
        const float infMs = (comp.eyeServer != nullptr) ? comp.eyeServer->getInferenceMs() : 0.0f;
        juce::String infoTxt = camFrame.isValid()
            ? (juce::String(camFrame.getWidth()) + "x" + juce::String(camFrame.getHeight()) + " · "
               + (infMs > 0.1f ? (juce::String(juce::roundToInt(infMs)) + "ms ") : juce::String())
               + (fpsVal > 0 ? (juce::String(fpsVal) + "fps") : "LIVE"))
            : "Camera in attesa...";
        g.setColour(MiMOLookAndFeel::paperBg.withAlpha(0.6f));
        g.fillRoundedRectangle(infoStrip, 3.0f);
        g.setColour(MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font(8.5f, juce::Font::bold));
        g.drawText(infoTxt, infoStrip.reduced(5.0f, 0.0f).toNearestInt(), juce::Justification::centredLeft, true);

        const auto fullBtn = MiMOEyeDrawer::getEyeCardFullMonitorButtonBounds(box);
        MiMOLookAndFeel::drawSketchBox(g, fullBtn, seed + 209, MiMOLookAndFeel::crayonCyan, 0.42f, juce::Colours::transparentBlack, 1.0f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(8.4f, juce::Font::bold));
        g.drawText("ESPANDI FULL", fullBtn.toNearestInt(), juce::Justification::centred);

        // Render uscite modulo
        if (!node.outputGroups.empty())
        {
            auto drawOutputItemRow = [&](const NodeOutputDef& item, juce::Rectangle<float> row, bool groupActive)
            {
                const bool itemActive = groupActive && item.isEnabled;
                const bool trigPulse = item.isTrigger && itemActive
                                       && (comp.lastTriggerPinId == item.pinId)
                                       && (comp.triggerPulseAlpha.load() > 0.08f);

                g.setColour(trigPulse ? juce::Colour(0xFFFF7A18).withAlpha(0.45f)
                                      : item.colour.withAlpha(itemActive ? 0.18f : 0.05f));
                g.fillRoundedRectangle(row, 3.0f);
                g.setColour(comp.isDarkMode ? juce::Colours::white.withAlpha(itemActive ? 0.16f : 0.05f)
                                            : juce::Colours::black.withAlpha(itemActive ? 0.12f : 0.04f));
                g.drawRoundedRectangle(row, 3.0f, 0.8f);

                const float labelMaxW = row.getWidth() - (node.isAnyVisionNode() ? 72.0f : 44.0f);
                g.setFont(juce::Font(9.5f, juce::Font::bold));
                g.setColour(itemActive ? MiMOLookAndFeel::fountainInk : MiMOLookAndFeel::inkMuted);
                g.drawText(item.label, static_cast<int>(row.getX() + 6), static_cast<int>(row.getY()),
                           static_cast<int>(std::max(40.0f, labelMaxW)), static_cast<int>(row.getHeight()),
                           juce::Justification::centredLeft, true);

                if (node.isAnyVisionNode())
                {
                    juce::Rectangle<float> itemSw(row.getRight() - 66.0f, row.getY() + 3.0f, 24.0f, 16.0f);
                    g.setColour(itemActive ? juce::Colour(0xFF2E8540) : juce::Colour(0xFF3A3F4B));
                    g.fillRoundedRectangle(itemSw, 4.0f);
                    g.setColour(itemActive ? juce::Colour(0xFF6CF08B).withAlpha(0.55f) : juce::Colours::white.withAlpha(0.14f));
                    g.drawRoundedRectangle(itemSw, 4.0f, 0.8f);
                    g.setColour(itemActive ? juce::Colours::white : juce::Colour(0xFFB4BAC6));
                    g.setFont(juce::Font(7.4f, juce::Font::bold));
                    g.drawText(item.isEnabled ? "ON" : "OFF", itemSw.toNearestInt(), juce::Justification::centred);
                }

                bool isConn = false;
                for (const auto& c : comp.cables)
                {
                    if (c.sourceNodeId == node.id && c.sourcePinId == item.pinId)
                    {
                        isConn = true;
                        break;
                    }
                }

                if (isConn)
                {
                    juce::Rectangle<float> discBtn(row.getRight() - 38.0f, row.getY() + 3.0f, 16.0f, 16.0f);
                    g.setColour(MiMOLookAndFeel::crayonCherry.withAlpha(0.70f));
                    g.fillRoundedRectangle(discBtn, 2.0f);
                    g.setColour(MiMOLookAndFeel::polaroidWhite);
                    g.setFont(juce::Font(9.0f, juce::Font::bold));
                    g.drawText("X", discBtn.toNearestInt(), juce::Justification::centred);
                }
            };

            float curY = box.getY() + CanvasNode::kVisionOutputsTopOffset;
            for (size_t gIdx = 0; gIdx < node.outputGroups.size(); ++gIdx)
            {
                const auto& grp = node.outputGroups[gIdx];
                if (!grp.parentGroup.isEmpty())
                    continue;

                const bool hasSubgroups = grp.items.empty();
                const bool handOn = grp.isEnabled;
                juce::Rectangle<float> hdrBox(box.getX() + 8.0f, curY, box.getWidth() - 16.0f, 24.0f);

                int totalItemsInTree = 0;
                int activeCablesInTree = 0;

                if (hasSubgroups)
                {
                    for (size_t sIdx = 0; sIdx < node.outputGroups.size(); ++sIdx)
                    {
                        const auto& sub = node.outputGroups[sIdx];
                        if (sub.parentGroup == grp.id)
                        {
                            totalItemsInTree += static_cast<int>(sub.items.size());
                            for (const auto& item : sub.items)
                                for (const auto& c : comp.cables)
                                    if (c.sourceNodeId == node.id && c.sourcePinId == item.pinId)
                                        activeCablesInTree++;
                        }
                    }
                }
                else
                {
                    totalItemsInTree = static_cast<int>(grp.items.size());
                    for (const auto& item : grp.items)
                        for (const auto& c : comp.cables)
                            if (c.sourceNodeId == node.id && c.sourcePinId == item.pinId)
                                activeCablesInTree++;
                }

                // Top-Level Header
                g.setColour(juce::Colour(0xFF1E2129));
                g.fillRoundedRectangle(hdrBox, 4.0f);
                g.setColour(activeCablesInTree > 0 ? MiMOLookAndFeel::crayonOchre : (comp.isDarkMode ? juce::Colours::white.withAlpha(0.24f) : juce::Colours::black.withAlpha(0.20f)));
                g.drawRoundedRectangle(hdrBox, 4.0f, 1.2f);

                // Interruttore ON/OFF
                const juce::Rectangle<float> switchBox(hdrBox.getX() + 5.0f, hdrBox.getCentreY() - 7.0f, 29.0f, 14.0f);
                g.setColour(handOn ? juce::Colour(0xFF2E8540) : juce::Colour(0xFF333842));
                g.fillRoundedRectangle(switchBox, 7.0f);
                g.setColour(handOn ? juce::Colour(0xFF55E678).withAlpha(0.6f) : juce::Colours::white.withAlpha(0.15f));
                g.drawRoundedRectangle(switchBox, 7.0f, 1.0f);

                const float knobRadius = 5.0f;
                const float knobX = handOn ? (switchBox.getRight() - knobRadius - 2.0f) : (switchBox.getX() + knobRadius + 2.0f);
                g.setColour(handOn ? juce::Colours::white : juce::Colour(0xFF888E9B));
                g.fillEllipse(knobX - knobRadius, switchBox.getCentreY() - knobRadius, knobRadius * 2.0f, knobRadius * 2.0f);

                g.setFont(juce::Font(7.5f, juce::Font::bold));
                g.setColour(handOn ? juce::Colours::white : juce::Colour(0xFF757B85));
                if (handOn)
                    g.drawText("ON", static_cast<int>(switchBox.getX() + 2), static_cast<int>(switchBox.getY()), 13, static_cast<int>(switchBox.getHeight()), juce::Justification::centred);
                else
                    g.drawText("OFF", static_cast<int>(switchBox.getRight() - 15), static_cast<int>(switchBox.getY()), 13, static_cast<int>(switchBox.getHeight()), juce::Justification::centred);

                // Freccia toggle espandi/comprimi
                const juce::Rectangle<float> chevBox(switchBox.getRight() + 4.0f, hdrBox.getY(), 13.0f, hdrBox.getHeight());
                g.setColour(handOn ? MiMOLookAndFeel::crayonOchre : MiMOLookAndFeel::inkMuted);
                g.setFont(juce::Font(10.0f, juce::Font::bold));
                g.drawText(grp.isExpanded ? juce::String::charToString(0x25BC) : juce::String::charToString(0x25B6),
                           chevBox.toNearestInt(), juce::Justification::centred);

                const float titleX = chevBox.getRight() + 3.0f;
                g.setColour(handOn ? MiMOLookAndFeel::fountainInk : MiMOLookAndFeel::inkMuted);
                g.setFont(juce::Font(10.5f, juce::Font::bold));
                juce::String mainTitle = grp.name;
                if (!handOn)
                    mainTitle += " (SPENTA)";
                g.drawText(mainTitle, static_cast<int>(titleX), static_cast<int>(hdrBox.getY()),
                           static_cast<int>(hdrBox.getWidth() - 95.0f), static_cast<int>(hdrBox.getHeight()), juce::Justification::centredLeft);

                g.setColour(MiMOLookAndFeel::inkMuted);
                g.setFont(juce::Font(9.0f, juce::Font::plain));
                g.drawText("(" + juce::String(totalItemsInTree) + ")",
                           static_cast<int>(hdrBox.getRight() - 52), static_cast<int>(hdrBox.getY()), 24, static_cast<int>(hdrBox.getHeight()), juce::Justification::centredRight);

                if (!grp.isExpanded && activeCablesInTree > 0)
                {
                    g.setColour(MiMOLookAndFeel::crayonOchre);
                    g.setFont(juce::Font(8.5f, juce::Font::bold));
                    g.drawText(juce::String(activeCablesInTree) + " cavi",
                               static_cast<int>(hdrBox.getRight() - 28), static_cast<int>(hdrBox.getY()), 26, static_cast<int>(hdrBox.getHeight()), juce::Justification::centred);
                }

                curY += 26.0f;

                if (hasSubgroups)
                {
                    if (grp.isExpanded)
                    {
                        for (size_t sIdx = 0; sIdx < node.outputGroups.size(); ++sIdx)
                        {
                            const auto& sub = node.outputGroups[sIdx];
                            if (sub.parentGroup != grp.id)
                                continue;

                            juce::Rectangle<float> subHdrBox(box.getX() + 14.0f, curY, box.getWidth() - 28.0f, 22.0f);
                            int activeSubCables = 0;
                            for (const auto& item : sub.items)
                                for (const auto& c : comp.cables)
                                    if (c.sourceNodeId == node.id && c.sourcePinId == item.pinId)
                                        activeSubCables++;

                            const bool subEnabled = sub.isEnabled && handOn;

                            g.setColour(juce::Colour(0xFF14171E));
                            g.fillRoundedRectangle(subHdrBox, 3.0f);
                            g.setColour(activeSubCables > 0 ? MiMOLookAndFeel::crayonCyan : (comp.isDarkMode ? juce::Colours::white.withAlpha(0.18f) : juce::Colours::black.withAlpha(0.15f)));
                            g.drawRoundedRectangle(subHdrBox, 3.0f, 1.0f);

                            // Switch ON/OFF sottogruppo
                            const juce::Rectangle<float> subSwitchBox(subHdrBox.getX() + 4.0f, subHdrBox.getCentreY() - 6.0f, 25.0f, 12.0f);
                            g.setColour(subEnabled ? juce::Colour(0xFF2E8540) : juce::Colour(0xFF2B2E37));
                            g.fillRoundedRectangle(subSwitchBox, 6.0f);
                            g.setColour(subEnabled ? juce::Colour(0xFF55E678).withAlpha(0.6f) : juce::Colours::white.withAlpha(0.12f));
                            g.drawRoundedRectangle(subSwitchBox, 6.0f, 0.8f);

                            const float subKnobRadius = 4.2f;
                            const float subKnobX = subEnabled ? (subSwitchBox.getRight() - subKnobRadius - 1.8f) : (subSwitchBox.getX() + subKnobRadius + 1.8f);
                            g.setColour(subEnabled ? juce::Colours::white : juce::Colour(0xFF888E9B));
                            g.fillEllipse(subKnobX - subKnobRadius, subSwitchBox.getCentreY() - subKnobRadius, subKnobRadius * 2.0f, subKnobRadius * 2.0f);

                            const juce::Rectangle<float> subChevBox(subSwitchBox.getRight() + 3.0f, subHdrBox.getY(), 11.0f, subHdrBox.getHeight());
                            g.setColour(subEnabled ? MiMOLookAndFeel::crayonCyan : MiMOLookAndFeel::inkMuted);
                            g.setFont(juce::Font(9.0f, juce::Font::bold));
                            g.drawText(sub.isExpanded ? juce::String::charToString(0x25BC) : juce::String::charToString(0x25B6),
                                       subChevBox.toNearestInt(), juce::Justification::centred);

                            const float subTitleX = subChevBox.getRight() + 2.0f;
                            g.setColour(subEnabled ? MiMOLookAndFeel::fountainInk : MiMOLookAndFeel::inkMuted);
                            g.setFont(juce::Font(9.5f, juce::Font::bold));
                            juce::String subTitle = sub.name;
                            if (!subEnabled)
                                subTitle += " (OFF)";
                            g.drawText(subTitle, static_cast<int>(subTitleX), static_cast<int>(subHdrBox.getY()),
                                       static_cast<int>(subHdrBox.getWidth() - 85.0f), static_cast<int>(subHdrBox.getHeight()), juce::Justification::centredLeft);

                            g.setColour(MiMOLookAndFeel::inkMuted);
                            g.setFont(juce::Font(8.5f, juce::Font::plain));
                            g.drawText("(" + juce::String(sub.items.size()) + ")",
                                       static_cast<int>(subHdrBox.getRight() - 48), static_cast<int>(subHdrBox.getY()), 20, static_cast<int>(subHdrBox.getHeight()), juce::Justification::centredRight);

                            if (!sub.isExpanded && activeSubCables > 0)
                            {
                                g.setColour(MiMOLookAndFeel::crayonCyan);
                                g.setFont(juce::Font(8.0f, juce::Font::bold));
                                g.drawText(juce::String(activeSubCables) + " cavi",
                                           static_cast<int>(subHdrBox.getRight() - 26), static_cast<int>(subHdrBox.getY()), 24, static_cast<int>(subHdrBox.getHeight()), juce::Justification::centred);
                            }

                            curY += 23.0f;

                            if (sub.isExpanded)
                            {
                                for (const auto& item : sub.items)
                                {
                                    juce::Rectangle<float> row(box.getX() + 20.0f, curY, box.getWidth() - 36.0f, 22.0f);
                                    drawOutputItemRow(item, row, subEnabled);
                                    curY += 24.0f;
                                }
                            }
                        }
                    }
                }
                else
                {
                    if (grp.isExpanded)
                    {
                        for (const auto& item : grp.items)
                        {
                            juce::Rectangle<float> row(box.getX() + 14.0f, curY, box.getWidth() - 28.0f, 22.0f);
                            drawOutputItemRow(item, row, handOn);
                            curY += 24.0f;
                        }
                    }
                }
                curY += 4.0f;
            }
        }
    }
    else if (node.id == "hw-drum")
    {
        // 1. Fase 12.2.1: Selettore Pad Piezo a Fisarmonica [1]..[N] e [+]
        juce::Rectangle<float> selRow(box.getX() + 12.0f, box.getY() + 46.0f, box.getWidth() - 24.0f, 20.0f);
        g.setColour(MiMOLookAndFeel::paperBg);
        g.fillRoundedRectangle(selRow, 3.0f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(8.5f, juce::Font::bold));
        g.drawText("PAD ATTIVI:", static_cast<int>(selRow.getX() + 4), static_cast<int>(selRow.getY()), 65, static_cast<int>(selRow.getHeight()), juce::Justification::centredLeft);

        const float padBtnW = 20.0f;
        float bx = selRow.getX() + 72.0f;
        for (int p = 0; p < comp.activePiezoCount; ++p)
        {
            juce::Rectangle<float> pBtn(bx, selRow.getY() + 1.0f, padBtnW, selRow.getHeight() - 2.0f);
            g.setColour(MiMOLookAndFeel::crayonSage);
            g.fillRoundedRectangle(pBtn, 3.0f);
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.drawRoundedRectangle(pBtn, 3.0f, 1.0f);
            g.drawText(juce::String(p + 1), pBtn.toNearestInt(), juce::Justification::centred);
            bx += padBtnW + 4.0f;
        }

        if (comp.activePiezoCount < 5)
        {
            juce::Rectangle<float> addBtn(bx, selRow.getY() + 1.0f, padBtnW, selRow.getHeight() - 2.0f);
            g.setColour(MiMOLookAndFeel::crayonOchre.withAlpha(0.6f));
            g.fillRoundedRectangle(addBtn, 3.0f);
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.drawRoundedRectangle(addBtn, 3.0f, 1.0f);
            g.drawText("+", addBtn.toNearestInt(), juce::Justification::centred);
        }

        // 2. Righe dei singoli sensori piezo attivi con tendina per Velocità Dinamica e Audio RAW
        static const char* padNames[] = { "Kick", "Snare", "Hi-Hat", "Tom", "Perc" };
        float py = box.getY() + 72.0f;
        for (int i = 0; i < comp.activePiezoCount; ++i)
        {
            juce::Rectangle<float> padRow(box.getX() + 12.0f, py, box.getWidth() - 24.0f, 26.0f);
            const bool isFired = comp.piezoTriggerFired[i];
            const bool isExp = comp.piezoPadExpanded[i];

            g.setColour(isFired ? MiMOLookAndFeel::crayonCherry.withAlpha(0.85f) : juce::Colour(0xFFFF7A18).withAlpha(0.18f));
            g.fillRoundedRectangle(padRow, 4.0f);
            g.setColour(isFired ? MiMOLookAndFeel::crayonCherry : juce::Colour(0xFFFF7A18));
            g.drawRoundedRectangle(padRow, 4.0f, 1.2f);

            // Freccia expand/collapse
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(9.0f, juce::Font::bold));
            g.drawText(isExp ? juce::String::charToString(0x25BC) : juce::String::charToString(0x25B6),
                       static_cast<int>(padRow.getX() + 5), static_cast<int>(padRow.getY()), 12, static_cast<int>(padRow.getHeight()), juce::Justification::centred);

            g.setFont(juce::Font(10.0f, juce::Font::bold));
            g.setColour(isFired ? MiMOLookAndFeel::polaroidWhite : MiMOLookAndFeel::fountainInk);
            const juce::String padTitle = "Pad " + juce::String(i + 1) + " (" + padNames[i] + ")";
            g.drawText(isFired ? "TRIG! " + padTitle : padTitle,
                       static_cast<int>(padRow.getX() + 20), static_cast<int>(padRow.getY()), 120, static_cast<int>(padRow.getHeight()), juce::Justification::centredLeft);

            // Tasto Test per ogni singolo pad
            juce::Rectangle<float> testBtn(padRow.getRight() - 50.0f, padRow.getY() + 3.0f, 44.0f, 20.0f);
            MiMOLookAndFeel::drawSketchBox(g, testBtn, seed + 500 + i, isFired ? MiMOLookAndFeel::crayonSage : MiMOLookAndFeel::crayonOchre, 0.45f);
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(9.0f, juce::Font::bold));
            g.drawText("TEST", testBtn.toNearestInt(), juce::Justification::centred);

            py += 28.0f;

            // Sotto-righe espandibili: Velocità Dinamica e Audio RAW (Fase 12.2.1)
            if (isExp)
            {
                juce::Rectangle<float> velRow(box.getX() + 20.0f, py, box.getWidth() - 32.0f, 22.0f);
                g.setColour(MiMOLookAndFeel::paperBg);
                g.fillRoundedRectangle(velRow, 3.0f);
                g.setColour(MiMOLookAndFeel::crayonCherry.withAlpha(0.6f));
                g.drawRoundedRectangle(velRow, 3.0f, 1.0f);
                g.setColour(MiMOLookAndFeel::fountainInk);
                g.setFont(juce::Font(9.0f, juce::Font::bold));
                g.drawText(juce::String(juce::CharPointer_UTF8("Velocità Dinamica")), static_cast<int>(velRow.getX() + 6), static_cast<int>(velRow.getY()), 110, static_cast<int>(velRow.getHeight()), juce::Justification::centredLeft);
                g.setColour(MiMOLookAndFeel::inkMuted);
                g.setFont(juce::Font(8.0f, juce::Font::italic));
                g.drawText("(verso manopola)", static_cast<int>(velRow.getRight() - 95), static_cast<int>(velRow.getY()), 90, static_cast<int>(velRow.getHeight()), juce::Justification::centredRight);
                py += 24.0f;

                juce::Rectangle<float> rawRow(box.getX() + 20.0f, py, box.getWidth() - 32.0f, 22.0f);
                g.setColour(MiMOLookAndFeel::paperBg);
                g.fillRoundedRectangle(rawRow, 3.0f);
                g.setColour(MiMOLookAndFeel::crayonSage.withAlpha(0.75f));
                g.drawRoundedRectangle(rawRow, 3.0f, 1.0f);
                g.setColour(MiMOLookAndFeel::crayonSage);
                g.fillRoundedRectangle(rawRow.getX() + 4.0f, rawRow.getY() + 4.0f, 22.0f, 14.0f, 2.5f);
                g.setColour(MiMOLookAndFeel::fountainInk);
                g.setFont(juce::Font(8.0f, juce::Font::bold));
                g.drawText("P" + juce::String(i + 1), static_cast<int>(rawRow.getX() + 4.0f), static_cast<int>(rawRow.getY() + 4.0f), 22, 14, juce::Justification::centred);
                g.setFont(juce::Font(9.0f, juce::Font::bold));
                g.drawText("Audio RAW " + juce::String(i + 1), static_cast<int>(rawRow.getX() + 30), static_cast<int>(rawRow.getY()), 95, static_cast<int>(rawRow.getHeight()), juce::Justification::centredLeft);
                g.setColour(MiMOLookAndFeel::inkMuted);
                g.setFont(juce::Font(8.0f, juce::Font::italic));
                g.drawText("(canale isolato piezo)", static_cast<int>(rawRow.getRight() - 102), static_cast<int>(rawRow.getY()), 96, static_cast<int>(rawRow.getHeight()), juce::Justification::centredRight);
                py += 26.0f;
            }
        }
    }
    else if (node.id.startsWithIgnoreCase("track-node"))
    {
        // Fase 7.3: Traccia Canzone / Pattern (Play/Stop, Mute, Rinomina, 8-Step Sequencer + Knobs)
        const float rowY = box.getY() + 44.0f;
        juce::Rectangle<float> playBtn(box.getX() + 12.0f, rowY, 72.0f, 20.0f);
        MiMOLookAndFeel::drawSketchBox(g, playBtn, seed + 401, MiMOLookAndFeel::crayonSage, 0.65f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(9.0f, juce::Font::bold));
        g.drawText("PLAY / STOP", playBtn.toNearestInt(), juce::Justification::centred);

        juce::Rectangle<float> muteBtn(playBtn.getRight() + 6.0f, rowY, 54.0f, 20.0f);
        MiMOLookAndFeel::drawSketchBox(g, muteBtn, seed + 402, node.isBypassed ? MiMOLookAndFeel::crayonCherry : MiMOLookAndFeel::paperBg,
                                       node.isBypassed ? 0.75f : 0.45f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.drawText(node.isBypassed ? "MUTE ON" : "[M] MUTE", muteBtn.toNearestInt(), juce::Justification::centred);

        juce::Rectangle<float> renBtn(muteBtn.getRight() + 6.0f, rowY, box.getRight() - 12.0f - (muteBtn.getRight() + 6.0f), 20.0f);
        MiMOLookAndFeel::drawSketchBox(g, renBtn, seed + 403, MiMOLookAndFeel::crayonOchre, 0.40f);
        g.drawText("RINOMINA", renBtn.toNearestInt(), juce::Justification::centred);

        // 8 barre step melodiche interattive
        const int curStep = comp.audioEngine.getSequencerStepForNode(node.id);
        const float stepsX = box.getX() + 12.0f, stepsY = box.getY() + 70.0f, stepsW = box.getWidth() - 24.0f, stepsH = 44.0f;
        const float barW = (stepsW - 7.0f * 4.0f) / 8.0f;
        for (int s = 0; s < 8; ++s)
        {
            const float val = comp.audioEngine.getSequencerStepValue(node.id, s);
            const float bx = stepsX + static_cast<float>(s) * (barW + 4.0f);
            juce::Rectangle<float> barBg(bx, stepsY, barW, stepsH);
            g.setColour(MiMOLookAndFeel::paperBg);
            g.fillRoundedRectangle(barBg, 3.0f);
            const float fillH = std::max(4.0f, stepsH * val);
            juce::Rectangle<float> barFill(bx, stepsY + stepsH - fillH, barW, fillH);
            g.setColour((s == curStep) ? MiMOLookAndFeel::crayonCherry : MiMOLookAndFeel::crayonOchre.withAlpha(0.75f));
            g.fillRoundedRectangle(barFill, 3.0f);
            g.setColour((s == curStep) ? MiMOLookAndFeel::fountainInk : MiMOLookAndFeel::inkMuted);
            g.drawRoundedRectangle(barBg, 3.0f, (s == curStep) ? 1.8f : 1.0f);
        }

        for (const auto& kh : comp.collectCanvasKnobs())
            if (kh.nodeId == node.id)
                for (const auto& p : node.directParams)
                    if (p.key == kh.paramKey)
                        MiMOLookAndFeel::drawCrayonKnob(g, kh.worldBounds, p.getNormalized(), node.crayonColour,
                                                        p.label, p.getFormattedValue(), (node.id + p.key).hashCode());

        juce::Rectangle<float> sigBar(box.getX() + 14.0f, box.getBottom() - 10.0f, box.getWidth() - 28.0f, 4.5f);
        g.setColour(juce::Colour(0xFF1E222A)); g.fillRoundedRectangle(sigBar, 2.0f);
        const float trkRatio = !node.isBypassed ? juce::jlimit(0.12f, 1.0f, static_cast<float>(curStep + 1) / 8.0f) : 0.04f;
        g.setColour(juce::Colour(0xFF4ADE80));
        g.fillRoundedRectangle(sigBar.withWidth(sigBar.getWidth() * trkRatio), 2.0f);
    }
    else
    {
        float my = box.getY() + 46.0f;
        for (const auto& m : node.modOutputs)
        {
            juce::Rectangle<float> row(box.getX() + 12.0f, my, box.getWidth() - 24.0f, 26.0f);
            g.setColour(m.colour.withAlpha(0.20f)); g.fillRoundedRectangle(row, 4.0f);
            g.setColour(MiMOLookAndFeel::fountainInk); g.drawRoundedRectangle(row, 4.0f, 1.2f);
            g.setFont(juce::Font(11.0f, juce::Font::bold));
            g.drawText(m.label, static_cast<int>(row.getX() + 8), static_cast<int>(row.getY()), 130, static_cast<int>(row.getHeight()), juce::Justification::centredLeft);
            my += 32.0f;
        }
        juce::Rectangle<float> testBtn(box.getX() + 12.0f, my + 4.0f, box.getWidth() - 24.0f, 24.0f);
        MiMOLookAndFeel::drawSketchBox(g, testBtn, seed + 10, MiMOLookAndFeel::crayonOchre, 0.40f);
        g.setColour(MiMOLookAndFeel::fountainInk); g.setFont(juce::Font(10.5f, juce::Font::bold));
        g.drawText("TEST TRIGGER", testBtn.toNearestInt(), juce::Justification::centred);
    }

    // Tendina selettore dispositivo per moduli integrati
    if (node.isIntegratedMic || node.id == "hw-mic" || node.isAnyVisionNode())
    {
        const auto devRow = MainComponent::getIntegratedDeviceRowBounds(box);
        const bool isMicNode = (node.isIntegratedMic || node.id == "hw-mic");
        const bool isOpen = isMicNode ? comp.micDropdownOpen : comp.camDropdownOpen;
        const juce::String devLabel = isMicNode ? ("Mic: " + comp.getMicDeviceLabel())
                                                : ("Cam: " + comp.getCameraDeviceLabel());

        MiMOLookAndFeel::drawSketchBox(g, devRow, seed + 303,
                                       isOpen ? MiMOLookAndFeel::crayonCyan : MiMOLookAndFeel::paperBg,
                                       isOpen ? 0.45f : 0.75f, juce::Colours::transparentBlack, 1.2f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(9.5f, juce::Font::bold));
        g.drawText(devLabel, static_cast<int>(devRow.getX() + 6.0f), static_cast<int>(devRow.getY()),
                   static_cast<int>(devRow.getWidth() - 24.0f), static_cast<int>(devRow.getHeight()),
                   juce::Justification::centredLeft);

        juce::Path arrow;
        const float ax = devRow.getRight() - 11.0f;
        const float ay = devRow.getCentreY();
        if (isOpen)
            arrow.addTriangle(ax - 4.0f, ay + 2.5f, ax + 4.0f, ay + 2.5f, ax, ay - 2.5f);
        else
            arrow.addTriangle(ax - 4.0f, ay - 2.5f, ax + 4.0f, ay - 2.5f, ax, ay + 2.5f);
        g.fillPath(arrow);
    }
}

void CanvasRenderer::paintNestedEffectNode(juce::Graphics& g, MainComponent& comp, const CanvasNode& node,
                                           const juce::Rectangle<float>& box, int seed, bool isNodeSelected, juce::Colour glow)
{
    g.setColour(MiMOLookAndFeel::paperCard);
    g.fillRoundedRectangle(box.reduced(1.0f), 8.0f);

    MiMOLookAndFeel::drawSketchBox(g, box, seed, node.crayonColour, 0.52f, glow, isNodeSelected ? 3.0f : 2.0f, false, MiMOLookAndFeel::paperCard);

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

    // Pallino LED Mute/Bypass (Fase 12.1.2)
    drawMuteLed(g, box.getX() + 16.0f, box.getY() + 18.0f, node.isBypassed, seed);

    // Titolo e sottotitolo
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(14.0f, juce::Font::bold));
    g.drawText(node.label, static_cast<int>(box.getX() + 28), static_cast<int>(box.getY() + 8), static_cast<int>(box.getWidth() - 95), 20, juce::Justification::centredLeft);
    g.setColour(MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font(11.0f, juce::Font::plain));
    g.drawText(node.subtitle, static_cast<int>(box.getX() + 28), static_cast<int>(box.getY() + 26), static_cast<int>(box.getWidth() - 95), 16, juce::Justification::centredLeft);

    // Tasto Elimina Effetto [X]
    juce::Rectangle<float> closeBtn(box.getRight() - 25.0f, box.getY() + 8.0f, 18.0f, 18.0f);
    MiMOLookAndFeel::drawSketchBox(g, closeBtn, seed + 99, MiMOLookAndFeel::crayonCherry, 0.40f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(10.5f, juce::Font::bold));
    g.drawText("X", closeBtn.toNearestInt(), juce::Justification::centred);

    // Tasto Bypass [PWR]
    juce::Rectangle<float> pwrBtn(box.getRight() - 48.0f, box.getY() + 8.0f, 18.0f, 18.0f);
    MiMOLookAndFeel::drawSketchBox(g, pwrBtn, seed + 98, node.isBypassed ? MiMOLookAndFeel::paperBg : MiMOLookAndFeel::crayonSage,
                                   node.isBypassed ? 0.35f : 0.70f);
    g.setColour(node.isBypassed ? MiMOLookAndFeel::inkMuted : MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(9.0f, juce::Font::bold));
    g.drawText(node.isBypassed ? "BYP" : "ON", pwrBtn.toNearestInt(), juce::Justification::centred);

    if (PluginBridgeUi::isVst3Node(node))
        PluginBridgeUi::paintVst3Controls(g, comp, node, box, seed);

    // Manopole dei parametri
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
                bool isModulated = false; juce::Colour modCol = MiMOLookAndFeel::crayonOchre;
                const juce::String targetPin = "param:" + b.id + "." + p.key;
                for (const auto& c : comp.cables)
                    if (c.targetNodeId == node.id && (c.targetPinId == targetPin || c.targetPinId == ("mod:" + p.key))) { isModulated = true; modCol = c.colour; break; }
                if (p.key == "mod_wheel")
                    MiMOLookAndFeel::drawModWheel(g, kh.worldBounds, p.getNormalized(), MiMOLookAndFeel::crayonOchre, p.label, p.getFormattedValue(), isModulated, modCol);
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
                bool isModulated = false; juce::Colour modCol = MiMOLookAndFeel::crayonCyan;
                const juce::String targetPin = "param:direct." + p.key;
                for (const auto& c : comp.cables)
                    if (c.targetNodeId == node.id && (c.targetPinId == targetPin || c.targetPinId == ("mod:" + p.key))) { isModulated = true; modCol = c.colour; break; }
                if (p.key == "mod_wheel")
                    MiMOLookAndFeel::drawModWheel(g, kh.worldBounds, p.getNormalized(), MiMOLookAndFeel::crayonOchre, p.label, p.getFormattedValue(), isModulated, modCol);
                else
                    MiMOLookAndFeel::drawCrayonKnob(g, kh.worldBounds, p.getNormalized(), node.crayonColour, p.label, p.getFormattedValue(), (node.id + p.key).hashCode(), isModulated, modCol);
                break;
            }
        }
    }

    // Fase 10.4: Striscia segnale sotto agli effetti
    juce::Rectangle<float> sigBar(box.getX() + 14.0f, box.getBottom() - 10.0f, box.getWidth() - 28.0f, 4.5f);
    g.setColour(juce::Colour(0xFF1E222A)); g.fillRoundedRectangle(sigBar, 2.0f);
    const float fxRatio = node.isBypassed ? 0.03f : juce::jlimit(0.08f, 1.0f, std::max(0.14f, node.peakLevel));
    g.setColour(fxRatio > 0.78f ? MiMOLookAndFeel::crayonCherry : juce::Colour(0xFF4ADE80));
    g.fillRoundedRectangle(sigBar.withWidth(sigBar.getWidth() * fxRatio), 2.0f);
}

void CanvasRenderer::paintInstrumentNode(juce::Graphics& g, MainComponent& comp, const CanvasNode& node,
                                         const juce::Rectangle<float>& box, int seed, bool isNodeSelected, juce::Colour glow)
{
    const bool isLfo = node.id.containsIgnoreCase("lfo") || node.id.containsIgnoreCase("mod_lfo");
    const bool isCircleSeq = node.id.containsIgnoreCase("circle-sequencer") || node.id.containsIgnoreCase("circle_seq");
    const bool isDrumGrid = node.id.containsIgnoreCase("drum-grid") || node.id.containsIgnoreCase("drum_grid");
    const bool isPianoRoll = node.id.containsIgnoreCase("piano-roll") || node.id.containsIgnoreCase("piano_roll");
    const bool isStepSeq = node.id.containsIgnoreCase("sequencer") && !isCircleSeq && !isDrumGrid && !isPianoRoll;
    const bool isFullDrumKit = node.id.containsIgnoreCase("drum_analog") || node.id.containsIgnoreCase("drum-analog") ||
                               (node.id.containsIgnoreCase("drum") && !node.id.containsIgnoreCase("drum_voice_") && !node.id.containsIgnoreCase("drum-voice-"));
    const bool isUtilityNoMidi = isLfo || node.id.containsIgnoreCase("clock") || node.id.containsIgnoreCase("looper") ||
                                 node.id.containsIgnoreCase("tape_loop") || node.id.containsIgnoreCase("sequencer") ||
                                 node.id.containsIgnoreCase("arpeggiator") || node.id.containsIgnoreCase("chord") ||
                                 ScriptNodeUi::isLuaNode(node);

    if (isLfo)
    {
        // Fase 10.5: Card LFO Multi-Onda stile riferimento (badge LFO CV, LED verde, etichette CV/TRIG, striscia segnale verde)
        g.setColour(juce::Colour(0xFF7B573C));
        g.fillRoundedRectangle(box.reduced(1.0f), 8.0f);
        g.setColour(isNodeSelected ? glow : MiMOLookAndFeel::polaroidWhite);
        g.drawRoundedRectangle(box.reduced(1.0f), 8.0f, isNodeSelected ? 2.8f : 1.8f);

        juce::Rectangle<float> badge(box.getX() + 10.0f, box.getY() + 8.0f, 64.0f, 18.0f);
        g.setColour(juce::Colour(0xFF9C6944)); g.fillRoundedRectangle(badge, 4.0f);
        g.setColour(juce::Colour(0xFFF59E42)); g.setFont(juce::Font(9.0f, juce::Font::bold));
        g.drawText("LFO CV", badge.toNearestInt(), juce::Justification::centred);

        g.setColour(MiMOLookAndFeel::polaroidWhite); g.setFont(juce::Font(13.5f, juce::Font::bold));
        g.drawText(node.label, static_cast<int>(badge.getRight() + 8.0f), static_cast<int>(box.getY() + 8), 135, 18, juce::Justification::centredLeft);
        g.setColour(juce::Colour(0xFFD6C7BA)); g.setFont(juce::Font(10.0f, juce::Font::plain));
        g.drawText(node.subtitle, static_cast<int>(box.getX() + 10), static_cast<int>(box.getY() + 28), 160, 14, juce::Justification::centredLeft);

        juce::Rectangle<float> ledBtn(box.getRight() - 48.0f, box.getY() + 8.0f, 18.0f, 18.0f);
        g.setColour(node.isBypassed ? juce::Colour(0xFF3E352F) : juce::Colour(0xFF34A853));
        g.fillRoundedRectangle(ledBtn, 5.0f);
        g.setColour(MiMOLookAndFeel::polaroidWhite); g.drawRoundedRectangle(ledBtn, 5.0f, 1.4f);
        g.setColour(node.isBypassed ? juce::Colour(0xFF888888) : juce::Colour(0xFF69F0AE));
        g.fillEllipse(ledBtn.getCentreX() - 3.5f, ledBtn.getCentreY() - 3.5f, 7.0f, 7.0f);

        juce::Rectangle<float> closeBtn(box.getRight() - 25.0f, box.getY() + 8.0f, 18.0f, 18.0f);
        g.setColour(juce::Colour(0xFF4A3238)); g.fillEllipse(closeBtn);
        g.setColour(MiMOLookAndFeel::polaroidWhite); g.drawEllipse(closeBtn, 1.4f);
        g.setFont(juce::Font(9.5f, juce::Font::bold));
        g.drawText("X", closeBtn.toNearestInt(), juce::Justification::centred);

        g.setColour(juce::Colour(0xFFF59E42)); g.setFont(juce::Font(8.5f, juce::Font::bold));
        g.drawText("CV", static_cast<int>(box.getRight() - 32), static_cast<int>(box.getY() + 25), 22, 14, juce::Justification::centredRight);
        g.drawText("TRIG", static_cast<int>(box.getRight() - 38), static_cast<int>(box.getY() + 59), 28, 14, juce::Justification::centredRight);
    }
    else
    {
        const bool showTrigMode = CanvasGraphHelper::supportsTriggerModeSelector(node.id);
        const int titleRightPad = showTrigMode ? 122 : 58;
        g.setColour(MiMOLookAndFeel::paperCard);
        g.fillRoundedRectangle(box.reduced(1.0f), 8.0f);
        MiMOLookAndFeel::drawSketchBox(g, box, seed, node.crayonColour, 0.58f, glow, isNodeSelected ? 3.0f : 2.0f, false, MiMOLookAndFeel::paperCard);

        // Pallino LED Mute/Bypass (Fase 12.1.2)
        drawMuteLed(g, box.getX() + 16.0f, box.getY() + 17.0f, node.isBypassed, seed);

        g.setColour(MiMOLookAndFeel::fountainInk); g.setFont(juce::Font(14.0f, juce::Font::bold));
        g.drawText(node.label, static_cast<int>(box.getX() + 28), static_cast<int>(box.getY() + 8), static_cast<int>(box.getWidth() - titleRightPad), 18, juce::Justification::centredLeft);
        g.setColour(MiMOLookAndFeel::inkMuted); g.setFont(juce::Font(10.5f, juce::Font::plain));
        g.drawText(node.subtitle, static_cast<int>(box.getX() + 28), static_cast<int>(box.getY() + 24), static_cast<int>(box.getWidth() - titleRightPad), 14, juce::Justification::centredLeft);

        if (showTrigMode)
        {
            const auto pill = CanvasGraphHelper::getTriggerModePillBounds(box);
            const juce::Colour pCol = node.triggerInResetMode ? juce::Colour(0xFFFF7A18) : MiMOLookAndFeel::crayonOchre;
            MiMOLookAndFeel::drawSketchBox(g, pill, seed + 77, pCol, node.triggerInResetMode ? 0.55f : 0.30f);
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(8.5f, juce::Font::bold));
            g.drawText(node.triggerInResetMode ? "IN: RST" : "IN: STP", pill.toNearestInt(), juce::Justification::centred);
        }

        juce::Rectangle<float> closeBtn(box.getRight() - 25.0f, box.getY() + 8.0f, 18.0f, 18.0f);
        MiMOLookAndFeel::drawSketchBox(g, closeBtn, seed + 99, MiMOLookAndFeel::crayonCherry, 0.40f);
        g.setColour(MiMOLookAndFeel::fountainInk); g.setFont(juce::Font(10.5f, juce::Font::bold));
        g.drawText("X", closeBtn.toNearestInt(), juce::Justification::centred);
    }

    // Etichette Pin Input/Output sincronizzate con CanvasGraph::collectAllPins
    if (isFullDrumKit)
    {
        static const char* drumLbls[5] = { "KICK", "SNARE", "CLAP", "HAT", "TOM" };
        g.setFont(juce::Font(8.0f, juce::Font::bold));
        g.setColour(MiMOLookAndFeel::crayonCherry.darker(0.15f));
        g.drawText("INST", static_cast<int>(box.getX() + 8), static_cast<int>(box.getY() + 11.0f), 32, 14, juce::Justification::centredLeft);
        g.setColour(juce::Colour(0xFFFF7A18));
        for (int d = 0; d < 5; ++d)
            g.drawText(drumLbls[d], static_cast<int>(box.getX() + 8), static_cast<int>(box.getY() + 35.0f + static_cast<float>(d) * 24.0f), 42, 14, juce::Justification::centredLeft);
        g.setColour(MiMOLookAndFeel::crayonLilac.darker(0.25f));
        g.drawText("MIDI", static_cast<int>(box.getX() + 8), static_cast<int>(box.getY() + 159.0f), 36, 14, juce::Justification::centredLeft);
        if (!node.hasHardwareInstLink)
        {
            g.setColour(MiMOLookAndFeel::inkMuted);
            g.drawText("OUT", static_cast<int>(box.getRight() - 32), static_cast<int>(box.getY() + 17.0f), 24, 14, juce::Justification::centredRight);
        }
    }
    else if (!isLfo)
    {
        const bool isGrids = node.id.containsIgnoreCase("grids");
        const bool isMarbles = node.id.containsIgnoreCase("marbles");
        const bool isStochas = node.id.containsIgnoreCase("stochas");
        const bool isParsimonious = node.id.containsIgnoreCase("parsimonious");
        const bool isScale = node.id.containsIgnoreCase("scale") || node.id.containsIgnoreCase("quantiz");
        const bool isFollower = node.id.containsIgnoreCase("follower") || node.id.containsIgnoreCase("env");
        const bool isLooper = node.id.containsIgnoreCase("looper") || node.id.containsIgnoreCase("tape_loop");
        const bool isArp = node.id.containsIgnoreCase("arpeggiat");
        const bool isChordGen = node.id.containsIgnoreCase("chord") && !isParsimonious;
        const bool isClock = node.id.containsIgnoreCase("clock");

        g.setFont(juce::Font(7.8f, juce::Font::bold));
        auto drawLeft = [&](float py, const char* txt, juce::Colour col)
        {
            g.setColour(col);
            g.drawText(txt, static_cast<int>(box.getX() + 8), static_cast<int>(box.getY() + py - 7.0f), 32, 14, juce::Justification::centredLeft);
        };
        auto drawRight = [&](float py, const char* txt, juce::Colour col)
        {
            g.setColour(col);
            g.drawText(txt, static_cast<int>(box.getRight() - 34), static_cast<int>(box.getY() + py - 7.0f), 26, 14, juce::Justification::centredRight);
        };

        if (isGrids)
        {
            drawLeft(28.0f, "TRG", juce::Colour(0xFFFF7A18));
            drawLeft(56.0f, "BPM", MiMOLookAndFeel::crayonOchre.darker(0.20f));
            drawLeft(84.0f, "STP", MiMOLookAndFeel::crayonLilac.darker(0.25f));
            drawLeft(112.0f, "CRD", juce::Colour(0xFF34A853));
            drawRight(24.0f, "AUD", MiMOLookAndFeel::inkMuted);
            drawRight(54.0f, "KCK", juce::Colour(0xFFFF7A18));
            drawRight(84.0f, "SNR", juce::Colour(0xFFFF7A18));
            drawRight(114.0f, "HAT", juce::Colour(0xFFFF7A18));
            drawRight(144.0f, "ACC", MiMOLookAndFeel::crayonCyan.darker(0.25f));
        }
        else if (isMarbles || isStochas)
        {
            drawLeft(28.0f, "TRG", juce::Colour(0xFFFF7A18));
            drawLeft(56.0f, "BPM", MiMOLookAndFeel::crayonOchre.darker(0.20f));
            drawLeft(84.0f, "STP", MiMOLookAndFeel::crayonLilac.darker(0.25f));
            drawLeft(112.0f, "CRD", juce::Colour(0xFF34A853));
            drawRight(24.0f, "AUD", MiMOLookAndFeel::inkMuted);
            drawRight(54.0f, "MIDI", MiMOLookAndFeel::crayonLilac.darker(0.25f));
            drawRight(84.0f, "TRG", juce::Colour(0xFFFF7A18));
            drawRight(114.0f, "CV", MiMOLookAndFeel::crayonCyan.darker(0.25f));
            drawRight(144.0f, "GATE", MiMOLookAndFeel::crayonSage.darker(0.25f));
        }
        else if (isParsimonious)
        {
            drawLeft(28.0f, "TRG", juce::Colour(0xFFFF7A18));
            drawLeft(56.0f, "BPM", MiMOLookAndFeel::crayonOchre.darker(0.20f));
            drawLeft(84.0f, "CRD", juce::Colour(0xFF34A853));
            drawRight(24.0f, "AUD", MiMOLookAndFeel::inkMuted);
            drawRight(54.0f, "MIDI", MiMOLookAndFeel::crayonLilac.darker(0.25f));
            drawRight(84.0f, "TRG", juce::Colour(0xFFFF7A18));
            drawRight(114.0f, "CRD", MiMOLookAndFeel::crayonLilac.darker(0.25f));
        }
        else if (isScale)
        {
            drawLeft(36.0f, "CV", MiMOLookAndFeel::crayonMint.darker(0.30f));
            drawLeft(72.0f, "CRD", juce::Colour(0xFF34A853));
            drawRight(36.0f, "CV", MiMOLookAndFeel::crayonMint.darker(0.30f));
        }
        else if (isFollower)
        {
            drawLeft(28.0f, "IN", MiMOLookAndFeel::inkMuted);
            drawRight(36.0f, "CV", MiMOLookAndFeel::crayonOchre.darker(0.25f));
        }
        else if (isLooper)
        {
            drawLeft(28.0f, "IN", MiMOLookAndFeel::inkMuted);
            drawLeft(58.0f, "TRG", juce::Colour(0xFFFF7A18));
            drawLeft(88.0f, "BPM", MiMOLookAndFeel::crayonOchre.darker(0.20f));
            drawRight(28.0f, "OUT", MiMOLookAndFeel::inkMuted);
        }
        else if (isStepSeq || isArp)
        {
            float ly = 28.0f;
            if (isArp) { drawLeft(ly, "MIDI", MiMOLookAndFeel::crayonLilac.darker(0.25f)); ly += 28.0f; }
            drawLeft(ly, "TRG", juce::Colour(0xFFFF7A18)); ly += 28.0f;
            drawLeft(ly, "BPM", MiMOLookAndFeel::crayonOchre.darker(0.20f)); ly += 28.0f;
            drawLeft(ly, "STP", MiMOLookAndFeel::crayonLilac.darker(0.25f)); ly += 28.0f;
            drawLeft(ly, "CRD", juce::Colour(0xFF34A853));
            drawRight(28.0f, "MIDI", MiMOLookAndFeel::crayonLilac.darker(0.25f));
            drawRight(58.0f, "TRG", juce::Colour(0xFFFF7A18));
            drawRight(88.0f, "CV", MiMOLookAndFeel::inkMuted);
        }
        else if (isChordGen)
        {
            drawLeft(28.0f, "TRG", juce::Colour(0xFFFF7A18));
            drawLeft(56.0f, "BPM", MiMOLookAndFeel::crayonOchre.darker(0.20f));
            drawLeft(84.0f, "CRD", juce::Colour(0xFF34A853));
            drawRight(24.0f, "AUD", MiMOLookAndFeel::inkMuted);
            drawRight(54.0f, "MIDI", MiMOLookAndFeel::crayonLilac.darker(0.25f));
            drawRight(84.0f, "CV", MiMOLookAndFeel::crayonLilac.darker(0.25f));
        }
        else if (isClock)
        {
            drawLeft(28.0f, "TRG", juce::Colour(0xFFFF7A18));
            drawLeft(56.0f, "BPM", MiMOLookAndFeel::crayonOchre.darker(0.20f));
            drawRight(28.0f, "TRG", juce::Colour(0xFFFF7A18));
            drawRight(58.0f, "CV", MiMOLookAndFeel::crayonSage.darker(0.25f));
        }
        else if (ScriptNodeUi::isLuaNode(node))
        {
            drawLeft(32.0f,  "MIDI", MiMOLookAndFeel::crayonLilac.darker(0.25f));
            drawLeft(62.0f,  "TRG",  juce::Colour(0xFFFF7A18));
            drawLeft(92.0f,  "RST",  juce::Colour(0xFFFF7A18));
            drawLeft(122.0f, "BPM",  MiMOLookAndFeel::crayonOchre.darker(0.20f));
            drawRight(32.0f, "MIDI", MiMOLookAndFeel::crayonLilac.darker(0.25f));
            drawRight(62.0f, "TRG",  juce::Colour(0xFFFF7A18));
            drawRight(92.0f, "ACC",  juce::Colour(0xFFFF7A18));
            drawRight(122.0f,"CV",   MiMOLookAndFeel::crayonMint.darker(0.30f));
        }
        else
        {
            drawLeft(24.0f, "INST", MiMOLookAndFeel::crayonCherry.darker(0.15f));
            drawLeft(52.0f, "TRG", juce::Colour(0xFFFF7A18));
            drawLeft(80.0f, "MIDI", MiMOLookAndFeel::crayonLilac.darker(0.25f));
            if (!node.hasHardwareInstLink)
                drawRight(24.0f, "OUT", MiMOLookAndFeel::inkMuted);
        }
    }

    // Fase 8.1: Analog Tape Looper con bobine magnetiche rotanti e trasporto completo
    if (node.id.containsIgnoreCase("looper") || node.id.containsIgnoreCase("tape_loop"))
    {
        const int lpState = comp.audioEngine.getLooperStateForNode(node.id);
        const float playhead = comp.audioEngine.getLooperPlayheadForNode(node.id);
        const bool isRev = comp.audioEngine.getLooperReverseForNode(node.id);
        const bool isHalf = comp.audioEngine.getLooperHalfSpeedForNode(node.id);

        juce::Rectangle<float> deckBox(box.getX() + 12.0f, box.getY() + 42.0f, box.getWidth() - 24.0f, 74.0f);
        MiMOLookAndFeel::drawSketchBox(g, deckBox, seed + 301, MiMOLookAndFeel::paperBg, 0.85f);

        const float angle = playhead * juce::MathConstants<float>::twoPi * 3.0f;
        const juce::Point<float> cL(deckBox.getX() + 58.0f, deckBox.getCentreY() - 2.0f), cR(deckBox.getRight() - 58.0f, deckBox.getCentreY() - 2.0f);
        const float rOuter = 26.0f, rTapeL = 11.0f + (1.0f - playhead) * 11.0f, rTapeR = 11.0f + playhead * 11.0f;

        auto drawReel = [&](juce::Point<float> c, float rTape) {
            g.setColour(juce::Colour(0xFF3E352F)); g.fillEllipse(c.x - rTape, c.y - rTape, rTape * 2.0f, rTape * 2.0f);
            g.setColour(lpState == 1 ? MiMOLookAndFeel::crayonCherry : (lpState == 3 ? MiMOLookAndFeel::crayonOchre : MiMOLookAndFeel::crayonSage));
            g.drawEllipse(c.x - rOuter, c.y - rOuter, rOuter * 2.0f, rOuter * 2.0f, 2.0f);
            g.setColour(MiMOLookAndFeel::fountainInk);
            for (int sp = 0; sp < 3; ++sp)
            {
                const float a = angle + static_cast<float>(sp) * juce::MathConstants<float>::twoPi / 3.0f;
                g.drawLine(c.x + std::cos(a) * 5.0f, c.y + std::sin(a) * 5.0f, c.x + std::cos(a) * (rOuter - 2.0f), c.y + std::sin(a) * (rOuter - 2.0f), 1.8f);
            }
            g.fillEllipse(c.x - 4.0f, c.y - 4.0f, 8.0f, 8.0f);
        };
        drawReel(cL, rTapeL); drawReel(cR, rTapeR);

        g.setColour(MiMOLookAndFeel::fountainInk);
        g.drawLine(cL.x, cL.y + rTapeL, deckBox.getCentreX(), deckBox.getBottom() - 6.0f, 1.6f);
        g.drawLine(deckBox.getCentreX(), deckBox.getBottom() - 6.0f, cR.x, cR.y + rTapeR, 1.6f);
        static const char* stNames[] = { "IDLE", "REC", "PLAY", "DUB", "STOP" };
        g.setFont(juce::Font(9.5f, juce::Font::bold));
        g.drawText(stNames[juce::jlimit(0, 4, lpState)], static_cast<int>(deckBox.getCentreX() - 26), static_cast<int>(deckBox.getY() + 6), 52, 16, juce::Justification::centred);

        const char* btnLabels[6] = { "REC", "PLAY", "DUB", "STOP", "REV", "1/2x" };
        const float btnY = box.getY() + 120.0f, btnW = (box.getWidth() - 24.0f - 5.0f * 4.0f) / 6.0f;
        for (int b = 0; b < 6; ++b)
        {
            juce::Rectangle<float> br(box.getX() + 12.0f + static_cast<float>(b) * (btnW + 4.0f), btnY, btnW, 20.0f);
            const bool active = (b == 0 && lpState == 1) || (b == 1 && lpState == 2) || (b == 2 && lpState == 3) ||
                                (b == 3 && lpState == 4) || (b == 4 && isRev) || (b == 5 && isHalf);
            const juce::Colour bCol = (b == 0) ? MiMOLookAndFeel::crayonCherry : ((b == 1) ? MiMOLookAndFeel::crayonSage : MiMOLookAndFeel::crayonOchre);
            MiMOLookAndFeel::drawSketchBox(g, br, seed + 310 + b, active ? bCol : MiMOLookAndFeel::paperBg, active ? 0.80f : 0.45f);
            g.setColour(MiMOLookAndFeel::fountainInk); g.setFont(juce::Font(8.5f, juce::Font::bold));
            g.drawText(btnLabels[b], br.toNearestInt(), juce::Justification::centred);
        }
    }
    else if (isStepSeq)
    {
        juce::Rectangle<float> playBtn(box.getX() + 12.0f, box.getY() + 42.0f, 84.0f, 20.0f);
        MiMOLookAndFeel::drawSketchBox(g, playBtn, seed + 501, MiMOLookAndFeel::crayonSage, 0.65f);
        g.setColour(MiMOLookAndFeel::fountainInk); g.setFont(juce::Font(9.0f, juce::Font::bold));
        g.drawText("PLAY / STOP", playBtn.toNearestInt(), juce::Justification::centred);

        const int curStep = comp.audioEngine.getSequencerStepForNode(node.id);
        const int numSteps = juce::jlimit(1, 64, comp.audioEngine.getSequencerStepCountForNode(node.id));
        const float stepsX = box.getX() + 12.0f, stepsY = box.getY() + 66.0f, stepsW = box.getWidth() - 24.0f, stepsH = 48.0f;
        const float gap = (numSteps > 8) ? 2.0f : 4.0f;
        const float barW = (stepsW - static_cast<float>(numSteps - 1) * gap) / static_cast<float>(numSteps);
        for (int s = 0; s < numSteps; ++s)
        {
            const float val = comp.audioEngine.getSequencerStepValue(node.id, s), bx = stepsX + static_cast<float>(s) * (barW + gap);
            juce::Rectangle<float> barBg(bx, stepsY, barW, stepsH);
            g.setColour(MiMOLookAndFeel::paperBg); g.fillRoundedRectangle(barBg, 3.0f);
            const float fillH = std::max(4.0f, stepsH * val);
            g.setColour((s == curStep) ? MiMOLookAndFeel::crayonCherry : node.crayonColour.withAlpha(0.75f));
            g.fillRoundedRectangle({ bx, stepsY + stepsH - fillH, barW, fillH }, 3.0f);
            g.setColour((s == curStep) ? MiMOLookAndFeel::fountainInk : MiMOLookAndFeel::inkMuted);
            g.drawRoundedRectangle(barBg, 3.0f, (s == curStep) ? 1.8f : 1.0f);
        }
    }
    else if (ScriptNodeUi::isLuaNode(node))
    {
        ScriptNodeUi::paintLuaControls(g, comp, node, box, seed);
    }
    else if (!isLfo)
    {
        const bool isCtTone = CanvasGraphHelper::supportsCt200ToneSelector(node);
        const bool isVst3Inst = PluginBridgeUi::isVst3Node(node);
        const bool isWideLeft = isCtTone || isVst3Inst;
        const float noteBadgeW = 38.0f;
        const bool showNoteBadge = !isFullDrumKit && !node.id.containsIgnoreCase("clock") && !node.id.containsIgnoreCase("looper");
        const float btnX = isFullDrumKit ? (box.getX() + 52.0f) : (isWideLeft ? (box.getX() + 42.0f) : (box.getX() + 38.0f));
        const float btnW = (isFullDrumKit ? (box.getWidth() - 84.0f) : (isWideLeft ? (box.getWidth() - 74.0f) : (box.getWidth() - 70.0f))) - (showNoteBadge ? (noteBadgeW + 4.0f) : 0.0f);
        juce::Rectangle<float> testBtn(btnX, box.getY() + 36.0f, btnW, 18.0f);
        MiMOLookAndFeel::drawSketchBox(g, testBtn, seed + 106, node.crayonColour, 0.35f);
        g.setColour(MiMOLookAndFeel::fountainInk); g.setFont(juce::Font(9.0f, juce::Font::bold));
        const juce::String btnTxt = node.id.containsIgnoreCase("clock") ? "TAP TEMPO / SYNC CLOCK"
                                  : (node.id.containsIgnoreCase("chord") ? "SUONA ACCORDO POLIFONICO" : "SUONA NOTA / TEST");
        g.drawText(btnTxt, testBtn.toNearestInt(), juce::Justification::centred);

        if (showNoteBadge)
        {
            juce::Rectangle<float> noteBadge(testBtn.getRight() + 4.0f, box.getY() + 36.0f, noteBadgeW, 18.0f);
            MiMOLookAndFeel::drawSketchBox(g, noteBadge, seed + 107, MiMOLookAndFeel::crayonCyan, 0.40f);
            g.setFont(juce::Font(8.5f, juce::Font::bold));
            static const char* noteNames[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
            const int midiNote = node.targetNote > 0 ? node.targetNote : 60;
            const int oct = (midiNote / 12) - 2;
            const juce::String noteNameStr = juce::String(noteNames[midiNote % 12]) + juce::String(oct);
            g.drawText(noteNameStr, noteBadge.toNearestInt(), juce::Justification::centred);
        }

        if (isCtTone)
        {
            auto& bank = mimo::dsp::MiMOSoundBank::instance();
            const int lockedCatId = CanvasGraphHelper::getLockedCategoryId(node);
            const bool hasCustomSf2 = comp.audioEngine.isNodeUsingCustomSoundFont(node.id);
            const bool hasSf2 = comp.audioEngine.isNodeUsingSoundFont(node.id);

            juce::String lcdText;
            if (hasCustomSf2)
            {
                const int idx = juce::jmax(1, node.toneNumber);
                const juce::String customName = comp.audioEngine.getNodeSoundFontName(node.id);
                lcdText = "[EXT #" + juce::String(idx).paddedLeft('0', 2) + "] " + (customName.isNotEmpty() ? customName : node.label);
            }
            else if (bank.isAvailable())
            {
                if (lockedCatId > 0)
                {
                    const auto* cat = bank.findCategory(lockedCatId);
                    const int cnt = (cat != nullptr) ? juce::jmax(1, static_cast<int>(cat->presets.size())) : 1;
                    const int localNum = juce::jlimit(1, cnt, node.toneNumber > 0 ? node.toneNumber : 1);
                    const auto* pr = bank.findCategoryPreset(lockedCatId, localNum - 1);
                    lcdText = "[" + juce::String(localNum).paddedLeft('0', 2) + "/" + juce::String(cnt).paddedLeft('0', 2) + "] "
                            + (pr ? pr->displayName : node.label);
                }
                else
                {
                    const int total = juce::jmax(1, bank.getTotalPresetCount());
                    const int gIdx = juce::jlimit(1, total, node.toneNumber > 0 ? node.toneNumber : 1);
                    const auto* pr = bank.findGlobalPreset(gIdx);
                    const auto* cat = (pr != nullptr) ? bank.findCategory(pr->categoryId) : nullptr;
                    const juce::String shortCat = (cat != nullptr && cat->shortName.isNotEmpty()) ? cat->shortName : "ALL";
                    lcdText = "[" + shortCat + " #" + juce::String(gIdx).paddedLeft('0', 3) + "] "
                            + (pr ? pr->displayName : node.label);
                }
            }
            else
            {
                const int toneNum = juce::jlimit(1, mimo::dsp::ct200::kTotalTones, node.toneNumber > 0 ? node.toneNumber : 1);
                const auto& entry = mimo::dsp::ct200::findTone(toneNum);
                lcdText = "[" + mimo::dsp::ct200::formatToneCode(entry.toneNumber) + "] " + juce::String(entry.name);
            }

            const auto prevB = CanvasGraphHelper::getTonePrevButtonBounds(box);
            const auto lcdB  = CanvasGraphHelper::getToneLcdBounds(box);
            const auto nextB = CanvasGraphHelper::getToneNextButtonBounds(box);
            const auto sf2B  = CanvasGraphHelper::getSf2LoadButtonBounds(box);

            MiMOLookAndFeel::drawSketchBox(g, prevB, seed + 201, MiMOLookAndFeel::paperBg, 0.65f);
            MiMOLookAndFeel::drawSketchBox(g, nextB, seed + 202, MiMOLookAndFeel::paperBg, 0.65f);
            MiMOLookAndFeel::drawSketchBox(g, lcdB, seed + 203, node.crayonColour.withAlpha(0.7f), 0.25f);
            const juce::Colour sf2Col = hasCustomSf2
                ? juce::Colour(0xFF34A853)
                : (hasSf2 ? MiMOLookAndFeel::crayonSage : MiMOLookAndFeel::crayonOchre);
            MiMOLookAndFeel::drawSketchBox(g, sf2B, seed + 204, sf2Col, hasCustomSf2 ? 0.65f : (hasSf2 ? 0.45f : 0.30f));

            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(10.0f, juce::Font::bold));
            g.drawText("<", prevB.toNearestInt(), juce::Justification::centred);
            g.drawText(">", nextB.toNearestInt(), juce::Justification::centred);

            g.setFont(juce::Font(9.0f, juce::Font::bold));
            g.drawText(lcdText, lcdB.reduced(4.0f, 0.0f).toNearestInt(), juce::Justification::centredLeft, true);

            g.setFont(juce::Font(8.0f, juce::Font::bold));
            g.drawText(hasCustomSf2 ? "EXT" : (hasSf2 ? "SF2" : "DSP"), sf2B.toNearestInt(), juce::Justification::centred);
        }
        else if (isVst3Inst)
        {
            PluginBridgeUi::paintVst3Controls(g, comp, node, box, seed);
        }
    }

    // Manopole parametri strumento
    for (const auto& kh : comp.collectCanvasKnobs())
    {
        if (kh.nodeId != node.id) continue;
        for (const auto& p : node.directParams)
        {
            if (p.key != kh.paramKey) continue;
            bool isModulated = false; juce::Colour modCol = MiMOLookAndFeel::crayonCyan;
            for (const auto& c : comp.cables)
                if (c.targetNodeId == node.id && (c.targetPinId == ("mod:" + p.key) || c.targetPinId == ("param:direct." + p.key))) { isModulated = true; modCol = c.colour; break; }
            MiMOLookAndFeel::drawCrayonKnob(g, kh.worldBounds, p.getNormalized(), isLfo ? juce::Colour(0xFFF59E42) : node.crayonColour, p.label, p.getFormattedValue(), (node.id + p.key).hashCode(), isModulated, modCol);
        }
    }

    // Fase 10.4: Striscia segnale orizzontale sotto ai componenti (LFO, Looper, Sequencer, Strumenti)
    juce::Rectangle<float> sigBar(box.getX() + 14.0f, box.getBottom() - 10.0f, box.getWidth() - 28.0f, 4.5f);
    g.setColour(juce::Colour(0xFF1E222A)); g.fillRoundedRectangle(sigBar, 2.0f);
    float sigRatio = juce::jlimit(0.08f, 1.0f, std::max(0.12f, node.peakLevel));
    if (isLfo)
        sigRatio = node.isBypassed ? 0.04f : juce::jlimit(0.08f, 1.0f, comp.audioEngine.getNodeModulationValue(node.id, "mod:out"));
    else if (node.id.containsIgnoreCase("looper") || node.id.containsIgnoreCase("tape_loop"))
        sigRatio = juce::jlimit(0.08f, 1.0f, std::max(0.12f, comp.audioEngine.getLooperPlayheadForNode(node.id)));
    else if (isStepSeq)
        sigRatio = juce::jlimit(0.12f, 1.0f, static_cast<float>(comp.audioEngine.getSequencerStepForNode(node.id) + 1) / 8.0f);
    g.setColour(sigRatio > 0.82f && !isLfo ? MiMOLookAndFeel::crayonCherry : juce::Colour(0xFF4ADE80));
    g.fillRoundedRectangle(sigBar.withWidth(sigBar.getWidth() * sigRatio), 2.0f);
}

void CanvasRenderer::paintMasterOutNode(juce::Graphics& g, MainComponent& comp, const CanvasNode& node,
                                        const juce::Rectangle<float>& box, int seed, bool isNodeSelected, juce::Colour glow)
{
    g.setColour(MiMOLookAndFeel::paperCard);
    g.fillRoundedRectangle(box.reduced(1.0f), 8.0f);

    MiMOLookAndFeel::drawSketchBox(g, box, seed, node.crayonColour, 0.45f, glow, isNodeSelected ? 3.0f : 2.0f, false, MiMOLookAndFeel::paperCard);

    g.setFont(juce::Font(9.5f, juce::Font::bold));
    g.setColour(MiMOLookAndFeel::inkMuted);
    g.drawText("IN", static_cast<int>(box.getX() + 8), static_cast<int>(box.getY() + 26), 24, 14, juce::Justification::centredLeft);

    // Pallino LED Mute/Bypass (Fase 12.1.2)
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
