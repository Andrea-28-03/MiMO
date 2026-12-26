#include "RhythmSeqModuleUi.h"
#include "MainComponent.h"
#include "CanvasRenderer.h"
#include "MiMOLookAndFeel.h"
#include "../Audio/Modules/Utilities/SequencerUnits.h"
#include "../Audio/Modules/Utilities/AdvancedSequencerUnits.h"
#include "../Audio/Modules/Utilities/RhythmUtilityNodes.h"
#include <algorithm>
#include <cmath>

namespace mimo
{

mimo::audio::NodeAudioProcessor* RhythmSeqModuleUi::findRawProc(MainComponent& comp, const juce::String& nodeId) noexcept
{
    for (const auto& gn : comp.audioEngine.getGraphNodesSnapshot())
        if (gn->id == nodeId)
            return gn->processor.get();
    return nullptr;
}

bool RhythmSeqModuleUi::isDrumGridId(const juce::String& id) noexcept   { return id.startsWithIgnoreCase("util-drum-grid-sequencer"); }
bool RhythmSeqModuleUi::isCircleSeqId(const juce::String& id) noexcept  { return id.startsWithIgnoreCase("util-circle-sequencer"); }
bool RhythmSeqModuleUi::isStepSeqId(const juce::String& id) noexcept    { return id.startsWithIgnoreCase("util-step-sequencer"); }
bool RhythmSeqModuleUi::isPianoRollId(const juce::String& id) noexcept  { return id.startsWithIgnoreCase("util-piano-roll"); }
bool RhythmSeqModuleUi::isArpId(const juce::String& id) noexcept        { return id.startsWithIgnoreCase("util-arpeggiator"); }
bool RhythmSeqModuleUi::isGridsId(const juce::String& id) noexcept      { return id.startsWithIgnoreCase("buddy-grids"); }
bool RhythmSeqModuleUi::isMarblesId(const juce::String& id) noexcept    { return id.startsWithIgnoreCase("buddy-marbles"); }
bool RhythmSeqModuleUi::isStochasId(const juce::String& id) noexcept    { return id.startsWithIgnoreCase("buddy-stochas"); }
bool RhythmSeqModuleUi::isParsimoniousId(const juce::String& id) noexcept { return id.startsWithIgnoreCase("buddy-parsimonious"); }
bool RhythmSeqModuleUi::isEuclideanId(const juce::String& id) noexcept  { return id.startsWithIgnoreCase("buddy-euclidean"); }
bool RhythmSeqModuleUi::isTrigRouterId(const juce::String& id) noexcept { return id.startsWithIgnoreCase("util-trig-router"); }
bool RhythmSeqModuleUi::isTrigButtonId(const juce::String& id) noexcept { return id.startsWithIgnoreCase("util-trig-button"); }

bool RhythmSeqModuleUi::isHandledId(const juce::String& id) noexcept
{
    return isDrumGridId(id) || isCircleSeqId(id) || isStepSeqId(id) || isPianoRollId(id)
        || isArpId(id) || isGridsId(id) || isMarblesId(id) || isStochasId(id)
        || isParsimoniousId(id) || isEuclideanId(id) || isTrigRouterId(id) || isTrigButtonId(id)
        || isBuddyMathId(id) || isBuddyNumberId(id) || isScaleLockId(id)
        || isStyleDirectorId(id);
}

void RhythmSeqModuleUi::drawRhythmCardHeader(juce::Graphics& g,
                                             const CanvasNode& node,
                                             const juce::Rectangle<float>& box,
                                             int seed,
                                             juce::Colour accent,
                                             const juce::String& title,
                                             bool isActive,
                                             bool showTriggerMode)
{
    MiMOLookAndFeel::drawNeutralFamilyCard(g, box, seed, ModuleFamily::TempoBuddy, accent,
                                           node.isBypassed, false, juce::Colours::transparentBlack);
    CanvasRenderer::drawMuteLed(g, box.getX() + 15.0f, box.getY() + 17.0f, node.isBypassed, seed);

    juce::Rectangle<float> closeBtn(box.getRight() - 24.0f, box.getY() + 8.0f, 17.0f, 17.0f);
    MiMOLookAndFeel::drawSketchBox(g, closeBtn, seed + 99, MiMOLookAndFeel::crayonCherry, 0.45f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(10.0f, juce::Font::bold));
    g.drawText("X", closeBtn.toNearestInt(), juce::Justification::centred);

    float rightReserve = 30.0f;
    if (showTriggerMode)
    {
        const juce::Rectangle<float> modePill(box.getRight() - 78.0f, box.getY() + 8.0f, 48.0f, 17.0f);
        const bool isRst = node.triggerInResetMode;
        const juce::Colour pillCol = isRst ? MiMOLookAndFeel::crayonCherry : juce::Colour(0xFFFF7A18);
        g.setColour(pillCol.withAlpha(0.22f));
        g.fillRoundedRectangle(modePill, 4.0f);
        g.setColour(pillCol.withAlpha(0.75f));
        g.drawRoundedRectangle(modePill, 4.0f, 1.0f);
        g.setColour(juce::Colours::white.withAlpha(0.92f));
        g.setFont(juce::Font(8.5f, juce::Font::bold));
        g.drawText(isRst ? "IN:RST" : "IN:STP", modePill.toNearestInt(), juce::Justification::centred);
        rightReserve = 84.0f;
    }

    // Pulse dot
    if (isActive)
    {
        const juce::Rectangle<float> pulseDot(box.getRight() - rightReserve - 8.0f, box.getY() + 12.5f, 7.0f, 7.0f);
        g.setColour(accent.brighter(0.25f));
        g.fillEllipse(pulseDot);
        rightReserve += 12.0f;
    }

    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(13.0f, juce::Font::bold));
    g.drawText(title, static_cast<int>(box.getX() + 26), static_cast<int>(box.getY() + 7),
               static_cast<int>(std::max(40.0f, box.getWidth() - 28.0f - rightReserve)), 18,
               juce::Justification::centredLeft, true);
}

void RhythmSeqModuleUi::drawNodeKnobs(juce::Graphics& g,
                                      MainComponent& comp,
                                      const CanvasNode& node,
                                      juce::Colour accent)
{
    for (const auto& kh : comp.collectCanvasKnobs())
    {
        if (kh.nodeId != node.id) continue;
        bool drawn = false;
        for (const auto& p : node.directParams)
        {
            if (p.key == kh.paramKey)
            {
                MiMOLookAndFeel::drawCrayonKnob(g, kh.worldBounds, p.getNormalized(), accent,
                                                p.label, p.getFormattedValue(), (node.id + p.key).hashCode());
                drawn = true;
                break;
            }
        }
        if (!drawn)
        {
            for (const auto& b : node.innerBlocks)
            {
                for (const auto& p : b.params)
                {
                    if (p.key == kh.paramKey)
                    {
                        MiMOLookAndFeel::drawCrayonKnob(g, kh.worldBounds, p.getNormalized(), accent,
                                                        p.label, p.getFormattedValue(), (node.id + p.key).hashCode());
                        drawn = true;
                        break;
                    }
                }
                if (drawn) break;
            }
        }
    }
}

bool RhythmSeqModuleUi::handleRhythmHeaderClick(MainComponent& comp,
                                                CanvasNode& node,
                                                const juce::Rectangle<float>& box,
                                                const juce::Point<float>& worldPt,
                                                bool showTriggerMode)
{
    if (juce::Rectangle<float>(box.getRight() - 25.0f, box.getY() + 7.0f, 19.0f, 19.0f).contains(worldPt))
    {
        comp.deleteNode(node.id);
        return true;
    }
    if (showTriggerMode && juce::Rectangle<float>(box.getRight() - 78.0f, box.getY() + 7.0f, 48.0f, 19.0f).contains(worldPt))
    {
        node.triggerInResetMode = !node.triggerInResetMode;
        comp.audioEngine.setNodeTriggerMode(node.id, node.triggerInResetMode);
        comp.pushUndoSnapshot();
        comp.repaint();
        return true;
    }
    return false;
}

bool RhythmSeqModuleUi::paintIfHandled(juce::Graphics& g,
                                       MainComponent& comp,
                                       const CanvasNode& node,
                                       const juce::Rectangle<float>& box,
                                       int seed,
                                       bool isNodeSelected,
                                       juce::Colour glow)
{
    if (!isHandledId(node.id))
        return false;

    if (paintMathAndUtilityIfHandled(g, comp, node, box, seed, isNodeSelected, glow))
        return true;
    if (paintMelodicIfHandled(g, comp, node, box, seed, isNodeSelected, glow))
        return true;
    if (paintGenerativeIfHandled(g, comp, node, box, seed, isNodeSelected, glow))
        return true;

    const juce::Colour seqCol(0xFFD97706);

    if (isCircleSeqId(node.id))
    {
        auto* cs = findProc<dsp::CircleSequencerNode>(comp, node.id);
        const float angleNorm = cs != nullptr ? cs->getScanAngle() : 0.0f;
        const int dir = cs != nullptr ? cs->getDirectionMode() : 0;
        const int numRings = juce::jlimit(1, dsp::CircleSequencerNode::kMaxRings,
                                          cs != nullptr ? cs->getActiveRings() : node.circleRingCount);

        drawRhythmCardHeader(g, node, box, seed, seqCol, node.label + " Pro (" + juce::String(numRings) + "R)", true, true);
        if (isNodeSelected)
        {
            g.setColour(glow.withAlpha(0.55f));
            g.drawRoundedRectangle(box.expanded(1.5f), 10.0f, 2.0f);
        }

        // Top toolbar (y+34..52): [CW|CCW|PND] [3:4:5] [5:7:9] [CLR] [-R] [+R]
        static const char* kDirs[3] = { "CW", "CCW", "PND" };
        const juce::Rectangle<float> dirBtn(box.getX() + 12.0f, box.getY() + 34.0f, 40.0f, 17.0f);
        const juce::Rectangle<float> p1Btn(dirBtn.getRight() + 4.0f, box.getY() + 34.0f, 40.0f, 17.0f);
        const juce::Rectangle<float> p2Btn(p1Btn.getRight() + 4.0f, box.getY() + 34.0f, 40.0f, 17.0f);
        const juce::Rectangle<float> clrBtn(p2Btn.getRight() + 4.0f, box.getY() + 34.0f, 36.0f, 17.0f);
        const juce::Rectangle<float> subRingBtn(clrBtn.getRight() + 10.0f, box.getY() + 34.0f, 28.0f, 17.0f);
        const juce::Rectangle<float> addRingBtn(subRingBtn.getRight() + 4.0f, box.getY() + 34.0f, 28.0f, 17.0f);

        MiMOLookAndFeel::drawSketchBox(g, dirBtn, seed + 1, seqCol, 0.42f);
        MiMOLookAndFeel::drawSketchBox(g, p1Btn, seed + 2, MiMOLookAndFeel::crayonCyan, 0.35f);
        MiMOLookAndFeel::drawSketchBox(g, p2Btn, seed + 3, MiMOLookAndFeel::crayonLilac, 0.35f);
        MiMOLookAndFeel::drawSketchBox(g, clrBtn, seed + 4, MiMOLookAndFeel::paperBg, 0.65f);
        MiMOLookAndFeel::drawSketchBox(g, subRingBtn, seed + 5, MiMOLookAndFeel::paperBg, 0.60f);
        MiMOLookAndFeel::drawSketchBox(g, addRingBtn, seed + 6, seqCol, 0.65f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(8.5f, juce::Font::bold));
        g.drawText(kDirs[dir], dirBtn.toNearestInt(), juce::Justification::centred);
        g.drawText("3:4:5", p1Btn.toNearestInt(), juce::Justification::centred);
        g.drawText("5:7:9", p2Btn.toNearestInt(), juce::Justification::centred);
        g.drawText("CLR", clrBtn.toNearestInt(), juce::Justification::centred);
        g.drawText("-R", subRingBtn.toNearestInt(), juce::Justification::centred);
        g.drawText("+R", addRingBtn.toNearestInt(), juce::Justification::centred);

        // Radial Polyrhythm Canvas on left (cx=112, cy=168)
        const juce::Point<float> c(box.getX() + 112.0f, box.getY() + 168.0f);
        const juce::Colour rCols[8] = {
            juce::Colour(0xFFFF7A18), MiMOLookAndFeel::crayonCyan,
            MiMOLookAndFeel::crayonLilac, MiMOLookAndFeel::crayonSage,
            MiMOLookAndFeel::crayonOchre, MiMOLookAndFeel::crayonPeach,
            juce::Colour(0xFF34A853), MiMOLookAndFeel::crayonCherry
        };
        auto getRingRadius = [numRings](int r) -> float
        {
            if (numRings <= 1) return 68.0f;
            const float maxR = 84.0f, minR = 20.0f;
            return maxR - (static_cast<float>(r) / static_cast<float>(numRings - 1)) * (maxR - minR);
        };

        g.setColour(juce::Colour(0xFF0E1118));
        g.fillEllipse(c.x - 94.0f, c.y - 94.0f, 188.0f, 188.0f);
        g.setColour(seqCol.withAlpha(0.25f));
        g.drawEllipse(c.x - 94.0f, c.y - 94.0f, 188.0f, 188.0f, 1.2f);

        for (int r = 0; r < numRings; ++r)
        {
            const float rad = getRingRadius(r);
            const bool muted = cs != nullptr ? cs->isRingMuted(r) : false;
            const juce::Colour col = muted ? MiMOLookAndFeel::inkMuted.withAlpha(0.4f) : rCols[r % 8];
            const int n = cs != nullptr ? cs->getRingSteps(r) : (4 + r);

            g.setColour(col.withAlpha(0.26f));
            g.drawEllipse(c.x - rad, c.y - rad, rad * 2.0f, rad * 2.0f, 1.3f);

            juce::Path poly;
            bool firstPt = true;
            const int curIdx = (n > 0) ? (static_cast<int>(angleNorm * static_cast<float>(n)) % n) : 0;

            for (int s = 0; s < n; ++s)
            {
                const float a = (static_cast<float>(s) / static_cast<float>(n)) * juce::MathConstants<float>::twoPi
                              - juce::MathConstants<float>::halfPi;
                const juce::Point<float> dp(c.x + std::cos(a) * rad, c.y + std::sin(a) * rad);
                const bool act = cs != nullptr ? cs->isStepActive(r, s) : (s == 0);
                if (act)
                {
                    if (firstPt) { poly.startNewSubPath(dp); firstPt = false; }
                    else poly.lineTo(dp);
                }
            }
            if (!firstPt)
            {
                poly.closeSubPath();
                g.setColour(col.withAlpha(0.14f));
                g.fillPath(poly);
                g.setColour(col.withAlpha(0.68f));
                g.strokePath(poly, juce::PathStrokeType(1.4f));
            }

            for (int s = 0; s < n; ++s)
            {
                const float a = (static_cast<float>(s) / static_cast<float>(n)) * juce::MathConstants<float>::twoPi
                              - juce::MathConstants<float>::halfPi;
                const float dx = c.x + std::cos(a) * rad;
                const float dy = c.y + std::sin(a) * rad;
                const bool act = cs != nullptr ? cs->isStepActive(r, s) : (s == 0);
                const bool isPlay = (s == curIdx);
                const float dr = isPlay ? 5.0f : (act ? 4.0f : 2.1f);
                g.setColour(act ? (isPlay ? juce::Colours::white : col) : juce::Colour(0xFF39404F));
                g.fillEllipse(dx - dr, dy - dr, dr * 2.0f, dr * 2.0f);
                if (act && isPlay)
                {
                    g.setColour(col.withAlpha(0.45f));
                    g.drawEllipse(dx - 8.0f, dy - 8.0f, 16.0f, 16.0f, 1.5f);
                }
            }
        }

        // Scanning hand
        const float scanA = angleNorm * juce::MathConstants<float>::twoPi - juce::MathConstants<float>::halfPi;
        g.setColour(juce::Colours::white.withAlpha(0.85f));
        g.drawLine(c.x, c.y, c.x + std::cos(scanA) * 88.0f, c.y + std::sin(scanA) * 88.0f, 1.8f);
        g.setColour(seqCol);
        g.fillEllipse(c.x - 4.0f, c.y - 4.0f, 8.0f, 8.0f);

        // Right R1..RN column aligned 1:1 with trigger:ring1..N (y + 54 + r*48)
        const float ctrlX = box.getX() + 216.0f;
        for (int r = 0; r < numRings; ++r)
        {
            const float y0 = box.getY() + 54.0f + static_cast<float>(r) * 48.0f;
            const int n = cs != nullptr ? cs->getRingSteps(r) : 4;
            const bool muted = cs != nullptr ? cs->isRingMuted(r) : false;
            const juce::Colour col = rCols[r % 8];

            const juce::Rectangle<float> card(ctrlX - 4.0f, y0 + 4.0f, box.getRight() - ctrlX - 4.0f, 40.0f);
            g.setColour(juce::Colour(0xFF141822));
            g.fillRoundedRectangle(card, 5.0f);
            g.setColour(col.withAlpha(muted ? 0.25f : 0.65f));
            g.drawRoundedRectangle(card, 5.0f, 1.0f);

            g.setColour(col);
            g.setFont(juce::Font(9.5f, juce::Font::bold));
            g.drawText("R" + juce::String(r + 1), static_cast<int>(ctrlX), static_cast<int>(y0 + 6), 24, 14, juce::Justification::centredLeft);

            const juce::Rectangle<float> muteB(ctrlX + 26.0f, y0 + 6.0f, 20.0f, 13.0f);
            const juce::Rectangle<float> eucB(muteB.getRight() + 3.0f, y0 + 6.0f, 20.0f, 13.0f);
            const juce::Rectangle<float> rotB(eucB.getRight() + 3.0f, y0 + 6.0f, 22.0f, 13.0f);
            g.setColour(muted ? MiMOLookAndFeel::crayonCherry : juce::Colour(0xFF282E3B));
            g.fillRoundedRectangle(muteB, 3.0f);
            g.setColour(MiMOLookAndFeel::crayonLilac.withAlpha(0.28f));
            g.fillRoundedRectangle(eucB, 3.0f);
            g.setColour(col.withAlpha(0.28f));
            g.fillRoundedRectangle(rotB, 3.0f);
            g.setColour(juce::Colours::white);
            g.setFont(juce::Font(8.0f, juce::Font::bold));
            g.drawText("M", muteB.toNearestInt(), juce::Justification::centred);
            g.drawText("E", eucB.toNearestInt(), juce::Justification::centred);
            g.drawText("ROT", rotB.toNearestInt(), juce::Justification::centred);

            const juce::Rectangle<float> minusBtn(ctrlX + 2.0f, y0 + 22.0f, 22.0f, 18.0f);
            const juce::Rectangle<float> badgeBtn(ctrlX + 27.0f, y0 + 22.0f, 44.0f, 18.0f);
            const juce::Rectangle<float> plusBtn(ctrlX + 74.0f, y0 + 22.0f, 22.0f, 18.0f);
            MiMOLookAndFeel::drawSketchBox(g, minusBtn, seed + 20 + r, MiMOLookAndFeel::paperBg, 0.55f);
            MiMOLookAndFeel::drawSketchBox(g, badgeBtn, seed + 30 + r, col, 0.35f);
            MiMOLookAndFeel::drawSketchBox(g, plusBtn,  seed + 40 + r, MiMOLookAndFeel::paperBg, 0.55f);
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(10.0f, juce::Font::bold));
            g.drawText("-", minusBtn.toNearestInt(), juce::Justification::centred);
            g.drawText(juce::String(n) + " st", badgeBtn.toNearestInt(), juce::Justification::centred);
            g.drawText("+", plusBtn.toNearestInt(), juce::Justification::centred);
        }
        return true;
    }

    if (isDrumGridId(node.id))
    {
        auto* ds = findProc<dsp::DrumGridSequencerNode>(comp, node.id);
        const int curGlobal = ds != nullptr ? ds->getCurrentStep() : 0;
        const int globalSteps = juce::jlimit(1, 64, ds != nullptr ? ds->getSteps() : 16);
        int maxTrkSteps = globalSteps;
        if (ds != nullptr)
            for (int t = 0; t < 4; ++t)
                maxTrkSteps = std::max(maxTrkSteps, ds->getTrackSteps(t));
        const int visibleCols = (maxTrkSteps <= 32) ? juce::jlimit(1, 32, maxTrkSteps) : 32;
        const int page = (maxTrkSteps > 32) ? juce::jlimit(0, 1, node.drumPage) : 0;
        const int stepOff = page * 32;
        const int laneMode = juce::jlimit(0, 2, node.seqViewMode); // 0=VEL, 1=PROB, 2=ROLL
        const bool isFill = ds != nullptr ? ds->isFillMode() : node.drumFillHeld;
        const int selT = juce::jlimit(0, 3, node.seqSelectedTrack);
        const int styleIdx = ds != nullptr ? ds->getStyleIdx() : 0;

        drawRhythmCardHeader(g, node, box, seed, seqCol, "Drum Machine Pro (" + juce::String(globalSteps) + " st)", true, true);
        if (isNodeSelected)
        {
            g.setColour(glow.withAlpha(0.55f));
            g.drawRoundedRectangle(box.expanded(1.5f), 10.0f, 2.0f);
        }

        // Toolbar (y+34..52)
        static const char* kLanes[3] = { "VEL", "PROB", "ROLL" };
        const juce::Rectangle<float> pageBtn(box.getX() + 12.0f, box.getY() + 34.0f, 52.0f, 18.0f);
        const juce::Rectangle<float> fillBtn(pageBtn.getRight() + 4.0f, box.getY() + 34.0f, 44.0f, 18.0f);
        const juce::Rectangle<float> laneBtn(fillBtn.getRight() + 4.0f, box.getY() + 34.0f, 64.0f, 18.0f);
        const juce::Rectangle<float> eucBtn(laneBtn.getRight() + 4.0f, box.getY() + 34.0f, 46.0f, 18.0f);
        const juce::Rectangle<float> clrBtn(eucBtn.getRight() + 4.0f, box.getY() + 34.0f, 38.0f, 18.0f);
        const juce::Rectangle<float> styleBtn(box.getRight() - 104.0f, box.getY() + 34.0f, 92.0f, 18.0f);

        MiMOLookAndFeel::drawSketchBox(g, pageBtn, seed + 10, MiMOLookAndFeel::crayonLilac, 0.40f);
        MiMOLookAndFeel::drawSketchBox(g, fillBtn, seed + 11, isFill ? MiMOLookAndFeel::crayonCherry : seqCol, isFill ? 0.90f : 0.35f);
        MiMOLookAndFeel::drawSketchBox(g, laneBtn, seed + 12, seqCol, 0.45f);
        MiMOLookAndFeel::drawSketchBox(g, eucBtn,  seed + 13, MiMOLookAndFeel::crayonCyan, 0.35f);
        MiMOLookAndFeel::drawSketchBox(g, clrBtn,  seed + 14, MiMOLookAndFeel::paperBg, 0.65f);
        MiMOLookAndFeel::drawSketchBox(g, styleBtn, seed + 15, juce::Colour(0xFFE07A22), 0.72f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(8.5f, juce::Font::bold));
        g.drawText((maxTrkSteps > 32) ? (page == 0 ? "1-32" : "33-64") : (juce::String(globalSteps) + " STP"),
                   pageBtn.toNearestInt(), juce::Justification::centred);
        g.drawText("FILL", fillBtn.toNearestInt(), juce::Justification::centred);
        g.drawText("LN:" + juce::String(kLanes[laneMode]), laneBtn.toNearestInt(), juce::Justification::centred);
        g.drawText("EUCL", eucBtn.toNearestInt(), juce::Justification::centred);
        g.drawText("CLR", clrBtn.toNearestInt(), juce::Justification::centred);
        g.drawText("STL: " + juce::String(dsp::styles::getStyleDef(styleIdx).name) + " v", styleBtn.toNearestInt(), juce::Justification::centred);

        // 4 Drum Tracks (y+60 + t*28, h=24)
        static const char* kTrkNames[4] = { "KCK", "SNR", "CLP", "HAT" };
        const juce::Colour kTrkCols[4] = {
            juce::Colour(0xFFFF7A18), MiMOLookAndFeel::crayonCyan,
            MiMOLookAndFeel::crayonLilac, MiMOLookAndFeel::crayonSage
        };
        const float gridX = box.getX() + 122.0f;
        const float gridW = box.getRight() - 42.0f - gridX;
        const float cellW = gridW / static_cast<float>(visibleCols);

        for (int t = 0; t < 4; ++t)
        {
            const float ry = box.getY() + 60.0f + static_cast<float>(t) * 28.0f;
            const int trkSteps = ds != nullptr ? ds->getTrackSteps(t) : globalSteps;
            const int trkCur = ds != nullptr ? ds->getTrackCurrentStep(t) : curGlobal;
            const bool muted = ds != nullptr ? ds->isTrackMuted(t) : false;
            const bool soloed = ds != nullptr ? ds->isTrackSolo(t) : false;

            const bool comic = MiMOLookAndFeel::isComicStyle;
            const juce::Colour padWellBg = comic ? MiMOLookAndFeel::paperBg : juce::Colour(0xFF1A1E28);
            const juce::Colour btnWellBg = comic ? MiMOLookAndFeel::paperCard : juce::Colour(0xFF232834);

            const juce::Rectangle<float> nameBox(box.getX() + 10.0f, ry, 34.0f, 22.0f);
            g.setColour(t == selT ? kTrkCols[t].withAlpha(comic ? 0.36f : 0.28f) : padWellBg);
            g.fillRoundedRectangle(nameBox, 4.0f);
            if (t == selT || comic)
            {
                g.setColour(t == selT ? kTrkCols[t] : MiMOLookAndFeel::comicInkColour());
                g.drawRoundedRectangle(nameBox, 4.0f, t == selT ? 1.5f : 1.2f);
            }
            g.setColour(kTrkCols[t]);
            g.setFont(juce::Font(9.0f, juce::Font::bold));
            g.drawText(kTrkNames[t], nameBox.toNearestInt(), juce::Justification::centred);

            const juce::Rectangle<float> mBtn(nameBox.getRight() + 3.0f, ry + 2.0f, 16.0f, 18.0f);
            const juce::Rectangle<float> sBtn(mBtn.getRight() + 2.0f, ry + 2.0f, 16.0f, 18.0f);
            const juce::Rectangle<float> lenB(sBtn.getRight() + 2.0f, ry + 2.0f, 20.0f, 18.0f);
            const juce::Rectangle<float> shB(lenB.getRight() + 2.0f, ry + 2.0f, 16.0f, 18.0f);

            g.setColour(muted ? MiMOLookAndFeel::crayonCherry : btnWellBg);
            g.fillRoundedRectangle(mBtn, 3.0f);
            g.setColour(soloed ? MiMOLookAndFeel::crayonOchre : btnWellBg);
            g.fillRoundedRectangle(sBtn, 3.0f);
            g.setColour(padWellBg);
            g.fillRoundedRectangle(lenB, 3.0f);
            g.setColour(btnWellBg);
            g.fillRoundedRectangle(shB, 3.0f);
            if (comic)
            {
                g.setColour(MiMOLookAndFeel::comicInkColour());
                g.drawRoundedRectangle(mBtn, 3.0f, 1.2f);
                g.drawRoundedRectangle(sBtn, 3.0f, 1.2f);
                g.drawRoundedRectangle(lenB, 3.0f, 1.2f);
                g.drawRoundedRectangle(shB, 3.0f, 1.2f);
            }
            g.setColour(comic ? MiMOLookAndFeel::fountainInk : juce::Colours::white.withAlpha(0.88f));
            g.setFont(juce::Font(8.0f, juce::Font::bold));
            g.drawText("M", mBtn.toNearestInt(), juce::Justification::centred);
            g.drawText("S", sBtn.toNearestInt(), juce::Justification::centred);
            g.drawText(juce::String(trkSteps), lenB.toNearestInt(), juce::Justification::centred);
            g.drawText(">", shB.toNearestInt(), juce::Justification::centred);

            for (int c = 0; c < visibleCols; ++c)
            {
                const int s = stepOff + c;
                const bool inRange = (s < trkSteps);
                const bool hit = inRange && (ds != nullptr ? ds->isStepActive(t, s) : (c % 4 == 0));
                const float vel = ds != nullptr ? ds->getStepVelocity(t, s) : 0.9f;
                const int ratch = ds != nullptr ? ds->getStepRatchet(t, s) : 1;
                const bool isPlay = inRange && (s == trkCur);
                const bool altGroup = ((c / 4) % 2) == 1;

                const juce::Rectangle<float> pad(gridX + static_cast<float>(c) * cellW + 1.0f, ry, std::max(3.0f, cellW - 2.0f), 22.0f);
                const juce::Colour offPadCol = comic
                    ? (altGroup ? MiMOLookAndFeel::paperCard : MiMOLookAndFeel::paperBg)
                    : (altGroup ? juce::Colour(0xFF252B37) : juce::Colour(0xFF1B202B));
                const juce::Colour outRangeCol = comic ? MiMOLookAndFeel::paperBg.withAlpha(0.45f) : juce::Colour(0xFF101319);
                g.setColour(!inRange ? outRangeCol
                                     : (hit ? kTrkCols[t].withAlpha(muted ? 0.25f : (0.35f + 0.65f * vel))
                                            : offPadCol));
                g.fillRoundedRectangle(pad, comic ? 4.0f : 3.0f);
                if (comic && inRange)
                {
                    g.setColour(MiMOLookAndFeel::comicInkColour().withAlpha(hit ? 0.92f : 0.65f));
                    g.drawRoundedRectangle(pad, 4.0f, 1.35f);
                }
                if (hit && ratch > 1)
                {
                    g.setColour(juce::Colours::black.withAlpha(0.80f));
                    g.setFont(juce::Font(7.5f, juce::Font::bold));
                    g.drawText(juce::String(ratch) + "x", pad.toNearestInt(), juce::Justification::centred);
                }
                if (isPlay)
                {
                    g.setColour(comic ? MiMOLookAndFeel::fountainInk : juce::Colours::white);
                    g.drawRoundedRectangle(pad, comic ? 4.0f : 3.0f, 1.8f);
                }
            }

            // Right aligned pin labels (KCK/SNR/CLP/HAT) matching trigger pins at y+72+t*28
            g.setColour(kTrkCols[t]);
            g.setFont(juce::Font(8.5f, juce::Font::bold));
            g.drawText(kTrkNames[t], static_cast<int>(box.getRight() - 36), static_cast<int>(ry + 4), 30, 14, juce::Justification::centredRight);
        }

        // Bottom Parameter Lane (y+178..258) for selected track
        const juce::Rectangle<float> laneRect(gridX, box.getY() + 178.0f, gridW, 76.0f);
        g.setColour(MiMOLookAndFeel::isComicStyle ? MiMOLookAndFeel::paperBg : juce::Colour(0xFF0E1118));
        g.fillRoundedRectangle(laneRect, 5.0f);
        if (MiMOLookAndFeel::isComicStyle)
        {
            g.setColour(MiMOLookAndFeel::comicInkColour());
            g.drawRoundedRectangle(laneRect, 5.0f, 1.5f);
        }
        g.setColour(kTrkCols[selT].withAlpha(0.85f));
        g.setFont(juce::Font(8.5f, juce::Font::bold));
        g.drawText(juce::String(kTrkNames[selT]) + "\n" + juce::String(kLanes[laneMode]),
                   static_cast<int>(box.getX() + 10), static_cast<int>(laneRect.getY() + 18), 104, 36, juce::Justification::centredRight);

        const int trkStepsSel = ds != nullptr ? ds->getTrackSteps(selT) : globalSteps;
        for (int c = 0; c < visibleCols; ++c)
        {
            const int s = stepOff + c;
            const bool active = (s < trkStepsSel) && (ds != nullptr ? ds->isStepActive(selT, s) : false);
            float frac = 0.8f;
            if (ds != nullptr)
            {
                if (laneMode == 0) frac = ds->getStepVelocity(selT, s);
                else if (laneMode == 1) frac = ds->getStepProbability(selT, s);
                else frac = static_cast<float>(ds->getStepRatchet(selT, s)) / 4.0f;
            }
            const float bh = (laneRect.getHeight() - 10.0f) * juce::jlimit(0.08f, 1.0f, frac);
            const juce::Rectangle<float> bar(gridX + static_cast<float>(c) * cellW + 1.5f,
                                             laneRect.getBottom() - 5.0f - bh, std::max(3.0f, cellW - 3.0f), bh);
            g.setColour(active ? kTrkCols[selT] : kTrkCols[selT].withAlpha(0.28f));
            g.fillRoundedRectangle(bar, 2.0f);
        }
        return true;
    }

    return false;
}

bool RhythmSeqModuleUi::handleMouseDownIfHandled(MainComponent& comp,
                                                 CanvasNode& node,
                                                 const juce::Point<float>& worldPt,
                                                 const juce::MouseEvent& e)
{
    if (!isHandledId(node.id))
        return false;

    if (handleMathAndUtilityMouseDown(comp, node, worldPt, e))
        return true;
    if (handleMelodicMouseDown(comp, node, worldPt, e))
        return true;
    if (handleGenerativeMouseDown(comp, node, worldPt, e))
        return true;

    const juce::Rectangle<float> box(node.pos.x, node.pos.y, node.size.x, node.size.y);

    if (isCircleSeqId(node.id))
    {
        if (handleRhythmHeaderClick(comp, node, box, worldPt, true))
            return true;

        auto* cs = findProc<dsp::CircleSequencerNode>(comp, node.id);
        const int numRings = juce::jlimit(1, dsp::CircleSequencerNode::kMaxRings,
                                          cs != nullptr ? cs->getActiveRings() : node.circleRingCount);

        const juce::Rectangle<float> dirBtn(box.getX() + 12.0f, box.getY() + 34.0f, 40.0f, 17.0f);
        const juce::Rectangle<float> p1Btn(dirBtn.getRight() + 4.0f, box.getY() + 34.0f, 40.0f, 17.0f);
        const juce::Rectangle<float> p2Btn(p1Btn.getRight() + 4.0f, box.getY() + 34.0f, 40.0f, 17.0f);
        const juce::Rectangle<float> clrBtn(p2Btn.getRight() + 4.0f, box.getY() + 34.0f, 36.0f, 17.0f);
        const juce::Rectangle<float> subRingBtn(clrBtn.getRight() + 10.0f, box.getY() + 34.0f, 28.0f, 17.0f);
        const juce::Rectangle<float> addRingBtn(subRingBtn.getRight() + 4.0f, box.getY() + 34.0f, 28.0f, 17.0f);

        if (dirBtn.contains(worldPt) && cs != nullptr)
        {
            cs->setDirectionMode((cs->getDirectionMode() + 1) % 3);
            comp.repaint(); return true;
        }
        if (p1Btn.contains(worldPt) && cs != nullptr)
        {
            cs->applyEuclideanToRing(0, 3, 8, 0);
            cs->applyEuclideanToRing(1, 3, 4, 0);
            cs->applyEuclideanToRing(2, 3, 5, 0);
            cs->applyEuclideanToRing(3, 5, 12, 0);
            comp.pushUndoSnapshot(); comp.repaint(); return true;
        }
        if (p2Btn.contains(worldPt) && cs != nullptr)
        {
            cs->applyEuclideanToRing(0, 4, 16, 0);
            cs->applyEuclideanToRing(1, 3, 5, 0);
            cs->applyEuclideanToRing(2, 4, 7, 1);
            cs->applyEuclideanToRing(3, 5, 9, 0);
            comp.pushUndoSnapshot(); comp.repaint(); return true;
        }
        if (clrBtn.contains(worldPt) && cs != nullptr)
        {
            for (int r = 0; r < numRings; ++r) cs->clearRing(r);
            comp.pushUndoSnapshot(); comp.repaint(); return true;
        }
        if (subRingBtn.contains(worldPt) && cs != nullptr)
        {
            cs->removeRing();
            node.circleRingCount = cs->getActiveRings();
            node.size.y = std::max(294.0f, 62.0f + static_cast<float>(node.circleRingCount) * 48.0f + 10.0f);
            comp.syncAudioRoutes(); comp.pushUndoSnapshot(); comp.repaint(); return true;
        }
        if (addRingBtn.contains(worldPt) && cs != nullptr)
        {
            cs->addRing();
            node.circleRingCount = cs->getActiveRings();
            node.size.y = std::max(294.0f, 62.0f + static_cast<float>(node.circleRingCount) * 48.0f + 10.0f);
            comp.syncAudioRoutes(); comp.pushUndoSnapshot(); comp.repaint(); return true;
        }

        const float ctrlX = box.getX() + 216.0f;
        for (int r = 0; r < numRings; ++r)
        {
            const float y0 = box.getY() + 54.0f + static_cast<float>(r) * 48.0f;
            const juce::Rectangle<float> muteB(ctrlX + 26.0f, y0 + 6.0f, 20.0f, 13.0f);
            const juce::Rectangle<float> eucB(muteB.getRight() + 3.0f, y0 + 6.0f, 20.0f, 13.0f);
            const juce::Rectangle<float> rotB(eucB.getRight() + 3.0f, y0 + 6.0f, 22.0f, 13.0f);
            const juce::Rectangle<float> minusBtn(ctrlX + 2.0f, y0 + 22.0f, 22.0f, 18.0f);
            const juce::Rectangle<float> badgeBtn(ctrlX + 27.0f, y0 + 22.0f, 44.0f, 18.0f);
            const juce::Rectangle<float> plusBtn(ctrlX + 74.0f, y0 + 22.0f, 22.0f, 18.0f);

            if (cs == nullptr) continue;
            if (muteB.contains(worldPt)) { cs->setRingMuted(r, !cs->isRingMuted(r)); comp.repaint(); return true; }
            if (eucB.contains(worldPt))
            {
                const int st = cs->getRingSteps(r);
                cs->applyEuclideanToRing(r, std::max(1, (st * 3) / 7), st, 0);
                comp.pushUndoSnapshot(); comp.repaint(); return true;
            }
            if (rotB.contains(worldPt)) { cs->rotateRing(r, 1); comp.pushUndoSnapshot(); comp.repaint(); return true; }
            if (minusBtn.contains(worldPt)) { cs->removeStep(r); comp.repaint(); return true; }
            if (plusBtn.contains(worldPt)) { cs->addStep(r); comp.repaint(); return true; }
            if (badgeBtn.contains(worldPt))
            {
                static constexpr int presets[] = { 2, 3, 4, 5, 6, 7, 8, 12, 16, 24, 32 };
                const int cur = cs->getRingSteps(r);
                int next = 3;
                for (int p : presets) if (p > cur) { next = p; break; }
                cs->setRingSteps(r, next);
                comp.repaint(); return true;
            }
        }

        // Click dots or circumference to add/toggle steps
        const juce::Point<float> c(box.getX() + 112.0f, box.getY() + 168.0f);
        auto getRingRadius = [numRings](int r) -> float
        {
            if (numRings <= 1) return 68.0f;
            const float maxR = 84.0f, minR = 20.0f;
            return maxR - (static_cast<float>(r) / static_cast<float>(numRings - 1)) * (maxR - minR);
        };
        if (cs != nullptr)
        {
            for (int r = 0; r < numRings; ++r)
            {
                const float rad = getRingRadius(r);
                const int n = cs->getRingSteps(r);
                for (int s = 0; s < n; ++s)
                {
                    const float a = (static_cast<float>(s) / static_cast<float>(n)) * juce::MathConstants<float>::twoPi
                                  - juce::MathConstants<float>::halfPi;
                    if (std::hypot(worldPt.x - (c.x + std::cos(a) * rad),
                                   worldPt.y - (c.y + std::sin(a) * rad)) <= 9.0f)
                    {
                        cs->toggleStep(r, s);
                        comp.pushUndoSnapshot(); comp.repaint(); return true;
                    }
                }
            }
            const float dist = std::hypot(worldPt.x - c.x, worldPt.y - c.y);
            for (int r = 0; r < numRings; ++r)
            {
                if (std::abs(dist - getRingRadius(r)) <= 10.0f)
                {
                    const float rawA = std::atan2(worldPt.y - c.y, worldPt.x - c.x) + juce::MathConstants<float>::halfPi;
                    const float normA = std::fmod(rawA / juce::MathConstants<float>::twoPi + 1.0f, 1.0f);
                    const int preferred = juce::roundToInt(normA * static_cast<float>(cs->getRingSteps(r) + 1));
                    cs->addStep(r, preferred);
                    comp.pushUndoSnapshot(); comp.repaint(); return true;
                }
            }
        }
        return false;
    }

    if (isDrumGridId(node.id))
    {
        if (handleRhythmHeaderClick(comp, node, box, worldPt, true))
            return true;

        auto* ds = findProc<dsp::DrumGridSequencerNode>(comp, node.id);
        const juce::Rectangle<float> pageBtn(box.getX() + 12.0f, box.getY() + 34.0f, 52.0f, 18.0f);
        const juce::Rectangle<float> fillBtn(pageBtn.getRight() + 4.0f, box.getY() + 34.0f, 44.0f, 18.0f);
        const juce::Rectangle<float> laneBtn(fillBtn.getRight() + 4.0f, box.getY() + 34.0f, 64.0f, 18.0f);
        const juce::Rectangle<float> eucBtn(laneBtn.getRight() + 4.0f, box.getY() + 34.0f, 46.0f, 18.0f);
        const juce::Rectangle<float> clrBtn(eucBtn.getRight() + 4.0f, box.getY() + 34.0f, 38.0f, 18.0f);
        const juce::Rectangle<float> styleBtn(box.getRight() - 104.0f, box.getY() + 34.0f, 92.0f, 18.0f);

        if (styleBtn.contains(worldPt))
        {
            const int curSt = ds != nullptr ? ds->getStyleIdx() : 0;
            juce::PopupMenu menu;
            for (int s = 0; s < dsp::styles::kNumStyles; ++s)
                menu.addItem(s + 1, juce::String(dsp::styles::getStyleDef(s).name) + " (" + juce::String(juce::roundToInt(dsp::styles::getStyleDef(s).defaultBpm)) + " BPM)", true, s == curSt);
            juce::Component::SafePointer<MainComponent> safeComp(&comp);
            const juce::String targetId = node.id;
            menu.showMenuAsync(juce::PopupMenu::Options(), [safeComp, targetId](int choice)
            {
                if (choice <= 0 || safeComp == nullptr) return;
                const int nextSt = choice - 1;
                for (const auto& gn : safeComp->audioEngine.getGraphNodesSnapshot())
                    if (gn->id == targetId)
                        if (auto* d = dynamic_cast<dsp::DrumGridSequencerNode*>(gn->processor.get()))
                            d->applyStylePattern(nextSt, d->getVariation(), true);
                safeComp->pushUndoSnapshot();
                safeComp->repaint();
            });
            return true;
        }
        const int gStepsM = juce::jlimit(1, 64, ds != nullptr ? ds->getSteps() : 16);
        int maxTrkM = gStepsM;
        if (ds != nullptr) for (int t = 0; t < 4; ++t) maxTrkM = std::max(maxTrkM, ds->getTrackSteps(t));
        const int visColsM = (maxTrkM <= 32) ? juce::jlimit(1, 32, maxTrkM) : 32;

        if (pageBtn.contains(worldPt) && ds != nullptr)
        {
            if (maxTrkM > 32)
                node.drumPage = 1 - juce::jlimit(0, 1, node.drumPage);
            else
            {
                static constexpr int kGlobalLens[6] = { 8, 16, 24, 32, 48, 64 };
                int nextS = 8;
                for (int gl : kGlobalLens) if (gl > gStepsM) { nextS = gl; break; }
                node.drumPage = 0;
                ds->setSteps(nextS);
                for (auto& p : node.directParams) if (p.key == "steps" || p.key == "length") p.value = static_cast<float>(nextS);
                CanvasGraphHelper::syncSequencerNodeWidthForSteps(node, nextS);
                comp.pushUndoSnapshot();
            }
            comp.repaint(); return true;
        }
        if (fillBtn.contains(worldPt))
        {
            node.drumFillHeld = true;
            if (ds != nullptr) ds->setFillMode(true);
            comp.dragMode = DragMode::InteractModule;
            comp.draggedNodeId = node.id;
            comp.repaint(); return true;
        }
        if (laneBtn.contains(worldPt)) { node.seqViewMode = (node.seqViewMode + 1) % 3; comp.repaint(); return true; }
        if (eucBtn.contains(worldPt) && ds != nullptr)
        {
            const int t = juce::jlimit(0, 3, node.seqSelectedTrack);
            static constexpr int kEucK[4] = { 4, 3, 2, 7 };
            ds->applyEuclideanToTrack(t, kEucK[t], ds->getTrackSteps(t), 0);
            comp.pushUndoSnapshot(); comp.repaint(); return true;
        }
        if (clrBtn.contains(worldPt) && ds != nullptr)
        {
            const int t = juce::jlimit(0, 3, node.seqSelectedTrack);
            for (int s = 0; s < 64; ++s) ds->setStepActive(t, s, false);
            comp.pushUndoSnapshot(); comp.repaint(); return true;
        }

        const int stepOff = (maxTrkM > 32 ? juce::jlimit(0, 1, node.drumPage) : 0) * 32;
        const float gridX = box.getX() + 122.0f;
        const float gridW = box.getRight() - 42.0f - gridX;
        const float cellW = gridW / static_cast<float>(visColsM);

        for (int t = 0; t < 4; ++t)
        {
            const float ry = box.getY() + 60.0f + static_cast<float>(t) * 28.0f;
            const juce::Rectangle<float> nameBox(box.getX() + 10.0f, ry, 34.0f, 22.0f);
            const juce::Rectangle<float> mBtn(nameBox.getRight() + 3.0f, ry + 2.0f, 16.0f, 18.0f);
            const juce::Rectangle<float> sBtn(mBtn.getRight() + 2.0f, ry + 2.0f, 16.0f, 18.0f);
            const juce::Rectangle<float> lenB(sBtn.getRight() + 2.0f, ry + 2.0f, 20.0f, 18.0f);
            const juce::Rectangle<float> shB(lenB.getRight() + 2.0f, ry + 2.0f, 16.0f, 18.0f);

            if (ds == nullptr) continue;
            if (nameBox.contains(worldPt)) { node.seqSelectedTrack = t; ds->auditionTrack(t); comp.repaint(); return true; }
            if (mBtn.contains(worldPt)) { ds->setTrackMuted(t, !ds->isTrackMuted(t)); comp.repaint(); return true; }
            if (sBtn.contains(worldPt)) { ds->setTrackSolo(t, !ds->isTrackSolo(t)); comp.repaint(); return true; }
            if (lenB.contains(worldPt))
            {
                static constexpr int kLens[8] = { 4, 8, 12, 16, 24, 32, 48, 64 };
                const int curL = ds->getTrackSteps(t);
                int nextL = 4;
                for (int l : kLens) if (l > curL) { nextL = l; break; }
                ds->setTrackSteps(t, nextL);
                comp.pushUndoSnapshot(); comp.repaint(); return true;
            }
            if (shB.contains(worldPt)) { ds->shiftTrack(t, 1); comp.pushUndoSnapshot(); comp.repaint(); return true; }

            if (worldPt.x >= gridX && worldPt.x <= gridX + gridW && worldPt.y >= ry && worldPt.y <= ry + 24.0f)
            {
                const int c = juce::jlimit(0, visColsM - 1, static_cast<int>((worldPt.x - gridX) / cellW));
                const int s = stepOff + c;
                node.seqSelectedTrack = t;
                ds->setStepActive(t, s, e.mods.isRightButtonDown() ? false : !ds->isStepActive(t, s));
                comp.dragMode = DragMode::InteractModule;
                comp.draggedNodeId = node.id;
                comp.repaint(); return true;
            }
        }

        const juce::Rectangle<float> laneRect(gridX, box.getY() + 178.0f, gridW, 76.0f);
        if (laneRect.contains(worldPt) && ds != nullptr)
        {
            const int c = juce::jlimit(0, visColsM - 1, static_cast<int>((worldPt.x - gridX) / cellW));
            const int s = stepOff + c;
            const int selT = juce::jlimit(0, 3, node.seqSelectedTrack);
            const float norm = juce::jlimit(0.05f, 1.0f, (laneRect.getBottom() - worldPt.y) / laneRect.getHeight());
            const int lm = juce::jlimit(0, 2, node.seqViewMode);
            if (lm == 0) ds->setStepVelocity(selT, s, norm);
            else if (lm == 1) ds->setStepProbability(selT, s, norm);
            else ds->setStepRatchet(selT, s, juce::jlimit(1, 4, 1 + static_cast<int>(norm * 3.9f)));
            comp.dragMode = DragMode::InteractModule;
            comp.draggedNodeId = node.id;
            comp.repaint(); return true;
        }
    }

    return false;
}

bool RhythmSeqModuleUi::handleMouseDragIfHandled(MainComponent& comp,
                                                 CanvasNode& node,
                                                 const juce::Point<float>& worldPt,
                                                 const juce::MouseEvent& e)
{
    if (handleMathAndUtilityMouseDrag(comp, node, worldPt, e))
        return true;
    if (handleMelodicMouseDrag(comp, node, worldPt, e))
        return true;
    if (isGridsId(node.id) || isStochasId(node.id))
        return handleGenerativeMouseDown(comp, node, worldPt, e);

    const juce::Rectangle<float> box(node.pos.x, node.pos.y, node.size.x, node.size.y);
    if (isDrumGridId(node.id))
    {
        auto* ds = findProc<dsp::DrumGridSequencerNode>(comp, node.id);
        if (ds == nullptr) return false;
        int maxTrkD = juce::jlimit(1, 64, ds->getSteps());
        for (int t = 0; t < 4; ++t) maxTrkD = std::max(maxTrkD, ds->getTrackSteps(t));
        const int visColsD = (maxTrkD <= 32) ? juce::jlimit(1, 32, maxTrkD) : 32;
        const int stepOff = (maxTrkD > 32 ? juce::jlimit(0, 1, node.drumPage) : 0) * 32;
        const float gridX = box.getX() + 122.0f;
        const float gridW = box.getRight() - 42.0f - gridX;
        const float cellW = gridW / static_cast<float>(visColsD);
        const int c = juce::jlimit(0, visColsD - 1, static_cast<int>((worldPt.x - gridX) / cellW));
        const int s = stepOff + c;

        const juce::Rectangle<float> laneRect(gridX, box.getY() + 178.0f, gridW, 76.0f);
        if (worldPt.y >= laneRect.getY() - 6.0f)
        {
            const int selT = juce::jlimit(0, 3, node.seqSelectedTrack);
            const float norm = juce::jlimit(0.05f, 1.0f, (laneRect.getBottom() - worldPt.y) / laneRect.getHeight());
            const int lm = juce::jlimit(0, 2, node.seqViewMode);
            if (lm == 0) ds->setStepVelocity(selT, s, norm);
            else if (lm == 1) ds->setStepProbability(selT, s, norm);
            else ds->setStepRatchet(selT, s, juce::jlimit(1, 4, 1 + static_cast<int>(norm * 3.9f)));
            return true;
        }
        for (int t = 0; t < 4; ++t)
        {
            const float ry = box.getY() + 60.0f + static_cast<float>(t) * 28.0f;
            if (worldPt.y >= ry && worldPt.y <= ry + 24.0f && worldPt.x >= gridX)
            {
                ds->setStepActive(t, s, !e.mods.isRightButtonDown());
                return true;
            }
        }
    }
    return false;
}

bool RhythmSeqModuleUi::handleMouseUpIfHandled(MainComponent& comp,
                                               CanvasNode& node,
                                               const juce::Point<float>& /*worldPt*/,
                                               const juce::MouseEvent& /*e*/)
{
    if (isDrumGridId(node.id) && node.drumFillHeld)
    {
        node.drumFillHeld = false;
        if (auto* ds = findProc<dsp::DrumGridSequencerNode>(comp, node.id))
            ds->setFillMode(false);
    }
    if (isTrigButtonId(node.id))
    {
        if (auto* tb = findProc<dsp::TriggerButtonNode>(comp, node.id))
            tb->setHeld(false);
        comp.repaint();
    }
    comp.pushUndoSnapshot();
    return true;
}

} // namespace mimo
