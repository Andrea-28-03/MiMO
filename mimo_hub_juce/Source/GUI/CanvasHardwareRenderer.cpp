#include "CanvasRenderer.h"
#include "MainComponent.h"
#include "MiMOLookAndFeel.h"
#include "MiMOEyeDrawer.h"
#include "ThemeManager.h"
#include <algorithm>

namespace mimo
{

void CanvasRenderer::paintHardwareNode(juce::Graphics& g, MainComponent& comp, const CanvasNode& node,
                                       const juce::Rectangle<float>& box, int seed, bool isNodeSelected, juce::Colour glow)
{
    const juce::Colour hwSig = node.crayonColour.isTransparent() ? MiMOLookAndFeel::familyInput : node.crayonColour;
    MiMOLookAndFeel::drawNeutralFamilyCard(g, box, seed, ModuleFamily::InputSensor, hwSig,
                                           node.isBypassed, isNodeSelected, glow);

    // Presa fisica superiore verso MiMO
    juce::Rectangle<float> plug(box.getX() + 18.0f, box.getY() - 4.0f, 22.0f, 8.0f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.fillRoundedRectangle(plug, 2.0f);

    drawMuteLed(g, box.getX() + 18.0f, box.getY() + 18.0f, node.isBypassed, seed);

    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(14.0f, juce::Font::bold));
    g.drawText(node.label, static_cast<int>(box.getX() + 30), static_cast<int>(box.getY() + 8), 165, 20, juce::Justification::centredLeft, true);
    g.setColour(MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font(11.0f, juce::Font::plain));
    g.drawText(node.subtitle, static_cast<int>(box.getX() + 30), static_cast<int>(box.getY() + 25), 168, 16, juce::Justification::centredLeft, true);

    juce::Rectangle<float> closeBtn(box.getRight() - 25.0f, box.getY() + 8.0f, 18.0f, 18.0f);
    MiMOLookAndFeel::drawSketchBox(g, closeBtn, seed + 99, MiMOLookAndFeel::crayonCherry, 0.40f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(10.5f, juce::Font::bold));
    g.drawText("X", closeBtn.toNearestInt(), juce::Justification::centred);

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
        const bool isCrowd = (node.id == "hw-crowd-space");
        const bool isGest = node.isGestureVisionNode();
        const bool hasOverlayData = isHand ? (comp.latestEyeState.hasHand || comp.latestEyeState.hasSecondaryHand)
                                  : isBody ? comp.latestBodyState.detected
                                  : isCrowd ? (comp.isCameraInCanvas() && comp.cameraState.load() == static_cast<int>(HwState::Running))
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
            else if (node.id == "hw-crowd-space")
            {
                const auto& gs = comp.latestGestureState;
                const float zw = (targetArea.getWidth() - 10.0f) * 0.5f;
                const float zh = (targetArea.getHeight() - 16.0f) * 0.5f;
                const juce::Colour zCols[4] = {
                    MiMOLookAndFeel::crayonCyan, MiMOLookAndFeel::crayonMint,
                    MiMOLookAndFeel::crayonPeach, MiMOLookAndFeel::crayonLilac
                };
                for (int zi = 0; zi < 4; ++zi)
                {
                    const float zx = targetArea.getX() + 3.0f + static_cast<float>(zi % 2) * (zw + 4.0f);
                    const float zy = targetArea.getY() + 3.0f + static_cast<float>(zi / 2) * (zh + 4.0f);
                    const float zv = juce::jlimit(0.0f, 1.0f, gs.crZones[static_cast<size_t>(zi)]);
                    const juce::Rectangle<float> zr(zx, zy, zw, zh);
                    g.setColour(zCols[zi].withAlpha(overVid ? (0.14f + zv * 0.52f) : (0.18f + zv * 0.58f)));
                    g.fillRoundedRectangle(zr, 4.0f);
                    g.setColour(zCols[zi].withAlpha(0.75f));
                    g.drawRoundedRectangle(zr, 4.0f, 1.0f);
                    g.setColour(overVid ? juce::Colours::white : MiMOLookAndFeel::fountainInk);
                    g.setFont(juce::Font(8.4f, juce::Font::bold));
                    g.drawText("Z" + juce::String(zi + 1) + " " + juce::String(juce::roundToInt(zv * 100.0f)) + "%",
                               zr.toNearestInt(), juce::Justification::centred);
                }
                const juce::Rectangle<float> barR(targetArea.getX() + 3.0f, targetArea.getBottom() - 9.0f,
                                                  targetArea.getWidth() - 6.0f, 6.0f);
                g.setColour(juce::Colour(0x8816181D));
                g.fillRoundedRectangle(barR, 3.0f);
                g.setColour(MiMOLookAndFeel::crayonOchre);
                g.fillRoundedRectangle(barR.withWidth(barR.getWidth() * juce::jlimit(0.0f, 1.0f, gs.crEnergy)), 3.0f);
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

        const float stripY = box.getY() + 153.0f;
        juce::Rectangle<float> infoStrip(box.getX() + 12.0f, stripY, box.getWidth() - 110.0f, 19.0f);
        const int fpsVal = (comp.eyeServer != nullptr) ? comp.eyeServer->getClientFps() : 0;
        const float infMs = (comp.eyeServer != nullptr) ? comp.eyeServer->getInferenceMs() : 0.0f;
        juce::String infoTxt = camFrame.isValid()
            ? (juce::String(camFrame.getWidth()) + "x" + juce::String(camFrame.getHeight()) + juce::String(juce::CharPointer_UTF8(" · "))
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

                g.setColour(juce::Colour(0xFF1E2129));
                g.fillRoundedRectangle(hdrBox, 4.0f);
                g.setColour(activeCablesInTree > 0 ? MiMOLookAndFeel::crayonOchre : (comp.isDarkMode ? juce::Colours::white.withAlpha(0.24f) : juce::Colours::black.withAlpha(0.20f)));
                g.drawRoundedRectangle(hdrBox, 4.0f, 1.2f);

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

            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(9.0f, juce::Font::bold));
            g.drawText(isExp ? juce::String::charToString(0x25BC) : juce::String::charToString(0x25B6),
                       static_cast<int>(padRow.getX() + 5), static_cast<int>(padRow.getY()), 12, static_cast<int>(padRow.getHeight()), juce::Justification::centred);

            g.setFont(juce::Font(10.0f, juce::Font::bold));
            g.setColour(isFired ? MiMOLookAndFeel::polaroidWhite : MiMOLookAndFeel::fountainInk);
            const juce::String padTitle = "Pad " + juce::String(i + 1) + " (" + padNames[i] + ")";
            g.drawText(isFired ? "TRIG! " + padTitle : padTitle,
                       static_cast<int>(padRow.getX() + 20), static_cast<int>(padRow.getY()), 120, static_cast<int>(padRow.getHeight()), juce::Justification::centredLeft);

            juce::Rectangle<float> testBtn(padRow.getRight() - 50.0f, padRow.getY() + 3.0f, 44.0f, 20.0f);
            MiMOLookAndFeel::drawSketchBox(g, testBtn, seed + 500 + i, isFired ? MiMOLookAndFeel::crayonSage : MiMOLookAndFeel::crayonOchre, 0.45f);
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(9.0f, juce::Font::bold));
            g.drawText("TEST", testBtn.toNearestInt(), juce::Justification::centred);

            py += 28.0f;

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

} // namespace mimo
