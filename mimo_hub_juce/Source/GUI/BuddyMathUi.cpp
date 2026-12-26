#include "RhythmSeqModuleUi.h"
#include "MainComponent.h"
#include "CanvasRenderer.h"
#include "MiMOLookAndFeel.h"
#include "../Audio/Modules/Utilities/BuddyMathNode.h"
#include "../Audio/Modules/Utilities/RhythmUtilityNodes.h"
#include "../Audio/Modules/Utilities/ScaleLock.h"
#include "../Audio/Modules/Utilities/BuddyStyleDirectorNode.h"
#include <algorithm>
#include <cmath>

namespace mimo
{

namespace
{
float readNodeParam(const CanvasNode& node, const juce::String& key, float fallback) noexcept
{
    for (const auto& p : node.directParams)
        if (p.key == key)
            return p.value;
    for (const auto& b : node.innerBlocks)
        for (const auto& p : b.params)
            if (p.key == key)
                return p.value;
    return fallback;
}

void writeNodeParam(CanvasNode& node, const juce::String& key, float val) noexcept
{
    bool found = false;
    for (auto& p : node.directParams)
    {
        if (p.key == key) { p.value = val; found = true; }
    }
    for (auto& b : node.innerBlocks)
        for (auto& p : b.params)
            if (p.key == key) { p.value = val; found = true; }
    if (!found)
        node.directParams.push_back({ key, key.toUpperCase(), 0.0f, 1.0f, val, val, "", true });
}

} // namespace

bool RhythmSeqModuleUi::isBuddyMathId(const juce::String& id) noexcept   { return id.startsWithIgnoreCase("buddy-math"); }
bool RhythmSeqModuleUi::isBuddyNumberId(const juce::String& id) noexcept { return id.startsWithIgnoreCase("buddy-number"); }
bool RhythmSeqModuleUi::isScaleLockId(const juce::String& id) noexcept   { return id.startsWithIgnoreCase("ut-scale-lock") || id.containsIgnoreCase("quantiz"); }
bool RhythmSeqModuleUi::isStyleDirectorId(const juce::String& id) noexcept { return id.startsWithIgnoreCase("buddy-style-director"); }

bool RhythmSeqModuleUi::paintMathAndUtilityIfHandled(juce::Graphics& g,
                                                     MainComponent& comp,
                                                     const CanvasNode& node,
                                                     const juce::Rectangle<float>& box,
                                                     int seed,
                                                     bool isNodeSelected,
                                                     juce::Colour glow)
{
    if (isBuddyMathId(node.id))
    {
        auto* math = findProc<dsp::BuddyMathNode>(comp, node.id);
        const int curOp = math != nullptr
            ? math->getOperationIdx()
            : juce::jlimit(0, dsp::BuddyMathNode::kNumOperations - 1, juce::roundToInt(readNodeParam(node, "op", 0.0f)));
        const bool isClamp = math != nullptr ? math->isClamped() : (readNodeParam(node, "clamp", 1.0f) >= 0.5f);
        const int arity = dsp::BuddyMathNode::getInputArity(curOp);
        const juce::Colour accent = node.crayonColour.isTransparent() ? MiMOLookAndFeel::familyTempo : node.crayonColour;

        drawRhythmCardHeader(g, node, box, seed, accent,
                             juce::String(dsp::BuddyMathNode::getOperationName(curOp)),
                             false, false);

        // Badge OUT aligned to mod:out pin (y+50)
        const float outVal = math != nullptr ? math->getResult() : 0.0f;
        const juce::Rectangle<float> outPill(box.getRight() - 62.0f, box.getY() + 39.0f, 52.0f, 20.0f);
        g.setColour(juce::Colour(0xFF101620));
        g.fillRoundedRectangle(outPill, 4.0f);
        g.setColour(MiMOLookAndFeel::crayonCyan.withAlpha(0.75f));
        g.drawRoundedRectangle(outPill, 4.0f, 1.0f);
        g.setFont(juce::Font(9.5f, juce::Font::bold));
        g.drawText(juce::String(outVal, 2), outPill.toNearestInt(), juce::Justification::centred);

        // Operation Selector Dropdown (left of OUT pill)
        const juce::Rectangle<float> opDrop(box.getX() + 14.0f, box.getY() + 38.0f, box.getWidth() - 82.0f, 22.0f);
        MiMOLookAndFeel::drawSketchBox(g, opDrop, seed + 11, juce::Colour(0xFF232730), 0.92f);
        g.setColour(juce::Colours::white.withAlpha(0.92f));
        g.setFont(juce::Font(10.0f, juce::Font::bold));
        g.drawText(juce::String(dsp::BuddyMathNode::getOperationSymbol(curOp)) + "  " + dsp::BuddyMathNode::getOperationName(curOp),
                   opDrop.reduced(6.0f, 0.0f).withTrimmedRight(14.0f).toNearestInt(),
                   juce::Justification::centredLeft, true);
        g.setColour(MiMOLookAndFeel::crayonCyan);
        g.drawText("v", opDrop.withLeft(opDrop.getRight() - 16.0f).toNearestInt(), juce::Justification::centred);

        // Clamp Checkbox (y+65..83)
        const juce::Rectangle<float> clampBox(box.getX() + 14.0f, box.getY() + 66.0f, 15.0f, 15.0f);
        g.setColour(isClamp ? MiMOLookAndFeel::crayonCyan : juce::Colour(0xFF282D37));
        g.fillRoundedRectangle(clampBox, 3.0f);
        g.setColour(juce::Colours::white.withAlpha(0.35f));
        g.drawRoundedRectangle(clampBox, 3.0f, 1.0f);
        if (isClamp)
        {
            g.setColour(juce::Colour(0xFF0E1318));
            g.setFont(juce::Font(11.0f, juce::Font::bold));
            g.drawText("v", clampBox.toNearestInt(), juce::Justification::centred);
        }
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(10.0f, juce::Font::bold));
        g.drawText("Clamp (0..1)", static_cast<int>(clampBox.getRight() + 6.0f), static_cast<int>(clampBox.getY()),
                   110, 15, juce::Justification::centredLeft);

        // Dynamic 1/2/3 Input Rows (Blender style: hide inline slider when pin has cable!)
        static const char* kPinIds[3]  = { "mod:a", "mod:b", "mod:c" };
        static const char* kKeys[3]    = { "a", "b", "c" };
        const juce::Colour kSlotCols[3] = { MiMOLookAndFeel::crayonCyan, MiMOLookAndFeel::crayonSage, MiMOLookAndFeel::crayonPeach };

        for (int i = 0; i < arity; ++i)
        {
            bool isWired = false;
            for (const auto& c : comp.cables)
            {
                if (c.targetNodeId == node.id && (c.targetPinId == kPinIds[i] || (i == 0 && c.targetPinId == "mod:in")))
                {
                    isWired = true;
                    break;
                }
            }

            const float ry = box.getY() + 92.0f + static_cast<float>(i) * 30.0f;
            const juce::Rectangle<float> rowRect(box.getX() + 14.0f, ry, box.getWidth() - 28.0f, 24.0f);
            const float curVal = math != nullptr
                ? math->getModulationValue(kPinIds[i])
                : readNodeParam(node, kKeys[i], (i < 2) ? 0.5f : 0.0f);
            const juce::String label = dsp::BuddyMathNode::getInputLabel(curOp, i);

            if (isWired)
            {
                g.setColour(juce::Colour(0xFF141821));
                g.fillRoundedRectangle(rowRect, 4.0f);
                g.setColour(kSlotCols[i].withAlpha(0.28f));
                g.fillRoundedRectangle(rowRect.withWidth(rowRect.getWidth() * juce::jlimit(0.0f, 1.0f, curVal)), 4.0f);
                g.setColour(kSlotCols[i].withAlpha(0.65f));
                g.drawRoundedRectangle(rowRect, 4.0f, 1.0f);

                g.setColour(kSlotCols[i]);
                g.setFont(juce::Font(9.5f, juce::Font::bold));
                g.drawText(label + " (CV)", rowRect.reduced(8.0f, 0.0f).toNearestInt(), juce::Justification::centredLeft);
                g.setColour(juce::Colours::white);
                g.drawText(juce::String(curVal, 2), rowRect.reduced(8.0f, 0.0f).toNearestInt(), juce::Justification::centredRight);
            }
            else
            {
                g.setColour(juce::Colour(0xFF2D313B));
                g.fillRoundedRectangle(rowRect, 4.0f);
                g.setColour(kSlotCols[i].withAlpha(0.55f));
                g.fillRoundedRectangle(rowRect.withWidth(rowRect.getWidth() * juce::jlimit(0.0f, 1.0f, curVal)), 4.0f);
                g.setColour(juce::Colours::white.withAlpha(0.18f));
                g.drawRoundedRectangle(rowRect, 4.0f, 1.0f);

                g.setColour(juce::Colours::white.withAlpha(0.92f));
                g.setFont(juce::Font(9.5f, juce::Font::bold));
                g.drawText(label, rowRect.reduced(8.0f, 0.0f).toNearestInt(), juce::Justification::centredLeft);
                g.drawText(juce::String(curVal, 3), rowRect.reduced(8.0f, 0.0f).toNearestInt(), juce::Justification::centredRight);
            }
        }
        return true;
    }

    if (isBuddyNumberId(node.id))
    {
        auto* num = findProc<dsp::BuddyNumberNode>(comp, node.id);
        const float val = num != nullptr ? num->getValue() : readNodeParam(node, "val", 0.5f);
        const juce::Colour accent = MiMOLookAndFeel::crayonOchre;

        drawRhythmCardHeader(g, node, box, seed, accent, "Buddy Macro / Value", false, false);
        drawNodeKnobs(g, comp, node, accent);

        const juce::Rectangle<float> lcd(box.getX() + 108.0f, box.getY() + 50.0f, box.getWidth() - 124.0f, 38.0f);
        g.setColour(juce::Colour(0xFF10131C));
        g.fillRoundedRectangle(lcd, 5.0f);
        g.setColour(accent.withAlpha(0.65f));
        g.drawRoundedRectangle(lcd, 5.0f, 1.2f);
        g.setFont(juce::Font(16.0f, juce::Font::bold));
        g.drawText(juce::String(val, 3), lcd.toNearestInt(), juce::Justification::centred);

        // 4 Quick Macro Preset pills: 0.00, 0.25, 0.50, 1.00
        static constexpr float kPresets[4] = { 0.0f, 0.25f, 0.5f, 1.0f };
        static const char* kPreLbls[4] = { "0", ".25", ".50", "1.0" };
        const float pw = (lcd.getWidth() - 9.0f) / 4.0f;
        for (int i = 0; i < 4; ++i)
        {
            const juce::Rectangle<float> pb(lcd.getX() + static_cast<float>(i) * (pw + 3.0f), box.getY() + 96.0f, pw, 22.0f);
            const bool active = std::abs(val - kPresets[i]) < 0.03f;
            MiMOLookAndFeel::drawSketchBox(g, pb, seed + 20 + i, active ? accent : MiMOLookAndFeel::paperBg, active ? 0.80f : 0.45f);
            g.setColour(active ? juce::Colours::black : MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(8.5f, juce::Font::bold));
            g.drawText(kPreLbls[i], pb.toNearestInt(), juce::Justification::centred);
        }

        g.setColour(accent);
        g.setFont(juce::Font(8.5f, juce::Font::bold));
        g.drawText("MACRO OUT >", static_cast<int>(box.getRight() - 96), static_cast<int>(box.getY() + 128), 86, 14, juce::Justification::centredRight);
        return true;
    }

    if (isTrigButtonId(node.id))
    {
        auto* tb = findProc<dsp::TriggerButtonNode>(comp, node.id);
        const bool isHeld = (tb != nullptr) && tb->isHeld();
        const juce::Colour trigCol(0xFFFF7A18);

        drawRhythmCardHeader(g, node, box, seed, trigCol, "Tasto Trigger", false, true);
        if (isNodeSelected)
        {
            g.setColour(glow.withAlpha(0.55f));
            g.drawRoundedRectangle(box.expanded(1.5f), 10.0f, 2.0f);
        }

        const juce::Rectangle<float> padRect(box.getX() + 18.0f, box.getY() + 38.0f, box.getWidth() - 52.0f, box.getHeight() - 54.0f);
        MiMOLookAndFeel::drawSketchBox(g, padRect, seed + 5,
                                       isHeld ? MiMOLookAndFeel::crayonCherry : trigCol,
                                       isHeld ? 0.95f : 0.42f);
        if (isHeld)
        {
            g.setColour(juce::Colours::white.withAlpha(0.28f));
            g.fillRoundedRectangle(padRect.reduced(4.0f), 6.0f);
        }
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(14.0f, juce::Font::bold));
        g.drawText(isHeld ? "TRIG!" : "PREMI", padRect.toNearestInt(), juce::Justification::centred);

        g.setFont(juce::Font(7.5f, juce::Font::bold));
        g.setColour(trigCol);
        g.drawText("TRG", static_cast<int>(box.getRight() - 32), static_cast<int>(box.getY() + 39), 26, 14, juce::Justification::centredRight);
        g.setColour(MiMOLookAndFeel::crayonCyan);
        g.drawText("GATE", static_cast<int>(box.getRight() - 32), static_cast<int>(box.getY() + 77), 26, 14, juce::Justification::centredRight);
        return true;
    }

    if (isEuclideanId(node.id))
    {
        auto* euc = findProc<dsp::EuclideanTriggerNode>(comp, node.id);
        const int n = euc != nullptr ? euc->getSteps() : juce::jlimit(1, 32, juce::roundToInt(readNodeParam(node, "steps", 16.0f)));
        const int k = euc != nullptr ? euc->getPulses() : juce::jlimit(0, n, juce::roundToInt(readNodeParam(node, "pulses", 5.0f)));
        const int rot = euc != nullptr ? euc->getRotation() : juce::roundToInt(readNodeParam(node, "rot", 0.0f));
        const int curStep = euc != nullptr ? euc->getCurrentStep() : 0;
        const juce::Colour eucCol(0xFFD97706);

        drawRhythmCardHeader(g, node, box, seed, eucCol,
                             "Euclidean E(" + juce::String(k) + "," + juce::String(n) + ") R" + juce::String(rot),
                             true, true);

        // Mini Circular Polygon on left
        const juce::Point<float> c(box.getX() + 62.0f, box.getY() + 88.0f);
        const float rad = 36.0f;
        g.setColour(juce::Colour(0xFF0E1118));
        g.fillEllipse(c.x - rad - 6.0f, c.y - rad - 6.0f, (rad + 6.0f) * 2.0f, (rad + 6.0f) * 2.0f);
        g.setColour(eucCol.withAlpha(0.32f));
        g.drawEllipse(c.x - rad, c.y - rad, rad * 2.0f, rad * 2.0f, 1.2f);

        juce::Path poly;
        bool hasPoly = false;
        for (int i = 0; i < n; ++i)
        {
            const float a = (static_cast<float>(i) / static_cast<float>(n)) * juce::MathConstants<float>::twoPi - juce::MathConstants<float>::halfPi;
            const juce::Point<float> pt(c.x + std::cos(a) * rad, c.y + std::sin(a) * rad);
            const bool hit = (euc != nullptr) ? euc->isStepHit(i) : ((k > 0) && ((((i - rot + n) % n) * k) % n < k));
            if (hit)
            {
                if (!hasPoly) { poly.startNewSubPath(pt); hasPoly = true; }
                else poly.lineTo(pt);
            }
            const bool isCur = (i == curStep);
            g.setColour(isCur ? juce::Colours::white : (hit ? eucCol : juce::Colour(0xFF393E4A)));
            const float dr = isCur ? 4.2f : (hit ? 3.2f : 2.0f);
            g.fillEllipse(pt.x - dr, pt.y - dr, dr * 2.0f, dr * 2.0f);
        }
        if (hasPoly)
        {
            poly.closeSubPath();
            g.setColour(eucCol.withAlpha(0.22f));
            g.fillPath(poly);
            g.setColour(eucCol.withAlpha(0.75f));
            g.strokePath(poly, juce::PathStrokeType(1.4f));
        }

        // Linear step strip on right
        const juce::Rectangle<float> strip(box.getX() + 114.0f, box.getY() + 50.0f, box.getWidth() - 128.0f, 76.0f);
        g.setColour(juce::Colour(0xFF0E1118));
        g.fillRoundedRectangle(strip, 5.0f);
        const int cols = (n <= 8) ? n : ((n <= 16) ? 8 : 16);
        const int rows = (n + cols - 1) / std::max(1, cols);
        const float cw = (strip.getWidth() - 12.0f) / static_cast<float>(std::max(1, cols));
        const float ch = (strip.getHeight() - 12.0f) / static_cast<float>(std::max(1, rows));
        for (int i = 0; i < std::min(32, n); ++i)
        {
            const int r = i / cols, col = i % cols;
            const juce::Rectangle<float> pad(strip.getX() + 6.0f + col * cw + 1.5f, strip.getY() + 6.0f + r * ch + 2.0f, cw - 3.0f, ch - 4.0f);
            const bool hit = (euc != nullptr) ? euc->isStepHit(i) : false;
            const bool isCur = (i == curStep);
            g.setColour(hit ? (isCur ? juce::Colours::white : eucCol) : juce::Colour(0xFF1F242E));
            g.fillRoundedRectangle(pad, 3.0f);
            if (isCur)
            {
                g.setColour(juce::Colours::white);
                g.drawRoundedRectangle(pad, 3.0f, 1.5f);
            }
        }

        drawNodeKnobs(g, comp, node, eucCol);
        return true;
    }

    if (isTrigRouterId(node.id))
    {
        auto* tr = findProc<dsp::TriggerRouterNode>(comp, node.id);
        const int mode = tr != nullptr ? tr->getMode() : 0;
        const int lastOut = tr != nullptr ? tr->getLastOutput() : 0;
        const float prob = tr != nullptr ? tr->getProbability() : readNodeParam(node, "prob", 1.0f);
        const juce::Colour trCol(0xFFFF7A18);

        drawRhythmCardHeader(g, node, box, seed, trCol, "Trigger Router & Bernoulli", true, false);

        static const char* kModeNames[4] = { "RR", "RND", "DIV", "BERN" };
        const float mw = (box.getWidth() - 37.0f) / 4.0f;
        for (int m = 0; m < 4; ++m)
        {
            const juce::Rectangle<float> mb(box.getX() + 14.0f + static_cast<float>(m) * (mw + 3.0f), box.getY() + 38.0f, mw, 22.0f);
            const bool sel = (mode == m);
            MiMOLookAndFeel::drawSketchBox(g, mb, seed + 40 + m, sel ? trCol : MiMOLookAndFeel::paperBg, sel ? 0.85f : 0.48f);
            g.setColour(sel ? juce::Colours::black : MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(9.5f, juce::Font::bold));
            g.drawText(kModeNames[m], mb.toNearestInt(), juce::Justification::centred);
        }

        // Info panel + [TEST] & [50%] + 4 output LEDs
        const juce::Rectangle<float> panel(box.getX() + 14.0f, box.getY() + 68.0f, box.getWidth() - 96.0f, 24.0f);
        g.setColour(juce::Colour(0xFF0E1118));
        g.fillRoundedRectangle(panel, 4.0f);
        g.setColour(trCol.withAlpha(0.85f));
        g.setFont(juce::Font(9.5f, juce::Font::bold));
        const juce::String desc = (mode == 3)
            ? ("A " + juce::String(juce::roundToInt(prob * 100.0f)) + "% / B " + juce::String(juce::roundToInt((1.0f - prob) * 100.0f)) + "%")
            : ("Prob: " + juce::String(juce::roundToInt(prob * 100.0f)) + "% | Out #" + juce::String(lastOut + 1));
        g.drawText(desc, panel.toNearestInt(), juce::Justification::centred);

        const juce::Rectangle<float> testBtn(box.getX() + 14.0f, box.getY() + 96.0f, (box.getWidth() - 102.0f) * 0.55f, 20.0f);
        const juce::Rectangle<float> halfBtn(testBtn.getRight() + 4.0f, box.getY() + 96.0f, (box.getWidth() - 102.0f) * 0.45f, 20.0f);
        MiMOLookAndFeel::drawSketchBox(g, testBtn, seed + 51, trCol, 0.48f);
        MiMOLookAndFeel::drawSketchBox(g, halfBtn, seed + 52, MiMOLookAndFeel::paperBg, 0.55f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(8.5f, juce::Font::bold));
        g.drawText("TEST TRIG", testBtn.toNearestInt(), juce::Justification::centred);
        g.drawText("50/50", halfBtn.toNearestInt(), juce::Justification::centred);

        for (int o = 0; o < 4; ++o)
        {
            const float ly = box.getY() + 36.0f + static_cast<float>(o) * 28.0f;
            const juce::Rectangle<float> led(box.getRight() - 72.0f, ly, 58.0f, 16.0f);
            const bool active = (o == lastOut);
            g.setColour(active ? trCol.withAlpha(0.28f) : juce::Colour(0xFF151922));
            g.fillRoundedRectangle(led, 3.0f);
            g.setColour(active ? trCol : MiMOLookAndFeel::inkMuted);
            g.setFont(juce::Font(8.5f, juce::Font::bold));
            g.drawText("OUT " + juce::String(o + 1) + " >", led.toNearestInt(), juce::Justification::centredRight);
        }

        drawNodeKnobs(g, comp, node, trCol);
        return true;
    }

    if (isStyleDirectorId(node.id))
    {
        auto* sd = findProc<dsp::BuddyStyleDirectorNode>(comp, node.id);
        const int styleIdx = sd != nullptr ? sd->getStyleIdx() : juce::jlimit(0, dsp::styles::kNumStyles - 1, juce::roundToInt(readNodeParam(node, "style", 0.0f)));
        const auto& def = dsp::styles::getStyleDef(styleIdx);
        const float minLim = sd != nullptr ? sd->getMinLimit() : readNodeParam(node, "min_lim", 0.15f);
        const float maxLim = sd != nullptr ? sd->getMaxLimit() : readNodeParam(node, "max_lim", 0.85f);
        const float h1 = sd != nullptr ? sd->getHand1Raw() : 0.35f;
        const float h2 = sd != nullptr ? sd->getHand2Raw() : 0.50f;
        const float outVar = sd != nullptr ? sd->getVarCv() : 0.40f;
        const float outEng = sd != nullptr ? sd->getEnergyCv() : 0.50f;
        const int progIdx = sd != nullptr ? sd->getActiveProgStep() : 0;
        const int outRoot = sd != nullptr ? sd->getOutChordRoot() : 0;
        const int outType = sd != nullptr ? sd->getOutChordType() : 4;
        const juce::Colour stCol(0xFFE07A22);

        drawRhythmCardHeader(g, node, box, seed, stCol, "Style & Hand Director", true, false);

        // Style selector dropdown + SYNC BPM/STEPS pill
        const juce::Rectangle<float> styleDrop(box.getX() + 14.0f, box.getY() + 36.0f, 150.0f, 22.0f);
        const juce::Rectangle<float> syncBtn(styleDrop.getRight() + 6.0f, box.getY() + 36.0f, box.getRight() - styleDrop.getRight() - 20.0f, 22.0f);
        MiMOLookAndFeel::drawSketchBox(g, styleDrop, seed + 11, juce::Colour(0xFF202531), 0.92f);
        MiMOLookAndFeel::drawSketchBox(g, syncBtn, seed + 12, stCol, 0.65f);
        g.setColour(juce::Colours::white);
        g.setFont(juce::Font(9.5f, juce::Font::bold));
        g.drawText(juce::String(def.name) + " (" + juce::String(juce::roundToInt(def.defaultBpm)) + " BPM) v",
                   styleDrop.reduced(5.0f, 0.0f).toNearestInt(), juce::Justification::centredLeft, true);
        g.setColour(juce::Colours::black);
        g.drawText("SYNC BPM", syncBtn.toNearestInt(), juce::Justification::centred);

        // Hand 1 & Hand 2 Clamped Bars (y+64..116)
        auto drawHandBar = [&](float ry, const juce::String& lbl, float rawV, float clampedV, juce::Colour col)
        {
            const juce::Rectangle<float> r(box.getX() + 14.0f, ry, box.getWidth() - 102.0f, 20.0f);
            g.setColour(juce::Colour(0xFF0E1118));
            g.fillRoundedRectangle(r, 4.0f);
            // Safe Limit window [minLim..maxLim]
            const float xLo = r.getX() + minLim * r.getWidth();
            const float xHi = r.getX() + maxLim * r.getWidth();
            g.setColour(col.withAlpha(0.18f));
            g.fillRect(xLo, r.getY() + 2.0f, std::max(2.0f, xHi - xLo), r.getHeight() - 4.0f);
            g.setColour(col.withAlpha(0.75f));
            g.drawVerticalLine(juce::roundToInt(xLo), r.getY() + 2.0f, r.getBottom() - 2.0f);
            g.drawVerticalLine(juce::roundToInt(xHi), r.getY() + 2.0f, r.getBottom() - 2.0f);
            // Clamped active cursor
            const float cx = r.getX() + clampedV * r.getWidth();
            g.setColour(col);
            g.fillEllipse(cx - 4.0f, r.getCentreY() - 4.0f, 8.0f, 8.0f);
            g.setColour(juce::Colours::white.withAlpha(0.85f));
            g.setFont(juce::Font(8.5f, juce::Font::bold));
            g.drawText(lbl + ": " + juce::String(juce::roundToInt(clampedV * 100.0f)) + "% (raw " + juce::String(juce::roundToInt(rawV * 100.0f)) + ")",
                       r.reduced(6.0f, 0.0f).toNearestInt(), juce::Justification::centredLeft);
        };
        drawHandBar(box.getY() + 64.0f, "H1 PAT", h1, outVar, MiMOLookAndFeel::crayonCyan);
        drawHandBar(box.getY() + 88.0f, "H2 ENG", h2, outEng, MiMOLookAndFeel::crayonSage);

        // Progression Chords Display (y+116..148)
        static const char* kRoots[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        static const char* kTypes[8]  = { "Maj", "Min", "7", "Maj7", "Min7", "Sus4", "Dim", "Aug" };
        const int baseR = sd != nullptr ? sd->getBaseRoot() : 0;
        const float cw = (box.getWidth() - 110.0f) / 4.0f;
        for (int i = 0; i < 4; ++i)
        {
            const int cr = (baseR + def.progression[static_cast<size_t>(i)].semitoneOffset) % 12;
            const int ct = def.progression[static_cast<size_t>(i)].chordType;
            const juce::Rectangle<float> cb(box.getX() + 14.0f + static_cast<float>(i) * (cw + 2.0f), box.getY() + 116.0f, cw - 1.0f, 26.0f);
            const bool cur = (i == progIdx);
            g.setColour(cur ? juce::Colour(0xFF34A853) : juce::Colour(0xFF161B26));
            g.fillRoundedRectangle(cb, 4.0f);
            g.setColour(cur ? juce::Colours::black : MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(8.5f, juce::Font::bold));
            g.drawText(juce::String(kRoots[cr]) + kTypes[ct], cb.toNearestInt(), juce::Justification::centred);
        }
        juce::ignoreUnused(outRoot, outType);

        // Right pin labels aligned to sync:bpm(42), sync:steps(68), sync:chord(94), mod:var(120), mod:energy(146)
        g.setFont(juce::Font(8.0f, juce::Font::bold));
        g.setColour(MiMOLookAndFeel::crayonOchre);  g.drawText("BPM >",  static_cast<int>(box.getRight() - 62), static_cast<int>(box.getY() + 35), 54, 12, juce::Justification::centredRight);
        g.setColour(MiMOLookAndFeel::crayonLilac);  g.drawText("STP >",  static_cast<int>(box.getRight() - 62), static_cast<int>(box.getY() + 61), 54, 12, juce::Justification::centredRight);
        g.setColour(juce::Colour(0xFF34A853));      g.drawText("CHD >",  static_cast<int>(box.getRight() - 62), static_cast<int>(box.getY() + 87), 54, 12, juce::Justification::centredRight);
        g.setColour(MiMOLookAndFeel::crayonCyan);   g.drawText("VAR >",  static_cast<int>(box.getRight() - 62), static_cast<int>(box.getY() + 113), 54, 12, juce::Justification::centredRight);
        g.setColour(MiMOLookAndFeel::crayonSage);   g.drawText("ENG >",  static_cast<int>(box.getRight() - 62), static_cast<int>(box.getY() + 139), 54, 12, juce::Justification::centredRight);

        drawNodeKnobs(g, comp, node, stCol);
        return true;
    }

    if (isScaleLockId(node.id))
    {
        auto* sl = findProc<dsp::ScaleLock>(comp, node.id);
        const bool isCustom = sl != nullptr ? sl->isCustomMode() : false;
        const juce::Colour scCol(0xFF34A853);

        drawRhythmCardHeader(g, node, box, seed, scCol,
                             isCustom ? "Custom Pitch-Class Map" : "Modal Scale Quantizer",
                             false, false);

        // Mode indicator pill [Preset | Custom]
        const juce::Rectangle<float> modePill(box.getX() + 14.0f, box.getY() + 38.0f, box.getWidth() - 28.0f, 18.0f);
        g.setColour(juce::Colour(0xFF121820));
        g.fillRoundedRectangle(modePill, 4.0f);
        g.setColour(isCustom ? scCol : MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font(9.0f, juce::Font::bold));
        g.drawText(isCustom ? "MODO CUSTOM (clicca i tasti sotto o reset con Scala)" : "Clicca i 12 tasti per attivare/disattivare note della scala",
                   modePill.toNearestInt(), juce::Justification::centred);

        // 12-Key Clickable Mini Keyboard (C..B)
        static const char* kNotes[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        static constexpr bool kSharp[12] = { false, true, false, true, false, false, true, false, true, false, true, false };
        const float kw = (box.getWidth() - 28.0f) / 12.0f;
        for (int n = 0; n < 12; ++n)
        {
            const juce::Rectangle<float> kr(box.getX() + 14.0f + static_cast<float>(n) * kw + 1.0f,
                                            box.getY() + 64.0f, kw - 2.0f, kSharp[n] ? 52.0f : 68.0f);
            const bool inScale = sl != nullptr ? sl->isPitchClassAllowed(n) : true;
            g.setColour(inScale ? scCol.withAlpha(kSharp[n] ? 0.72f : 0.88f)
                                : (kSharp[n] ? juce::Colour(0xFF141821) : juce::Colour(0xFF282E3B)));
            g.fillRoundedRectangle(kr, 3.0f);
            g.setColour(juce::Colours::black.withAlpha(0.45f));
            g.drawRoundedRectangle(kr, 3.0f, 1.0f);
            g.setColour(inScale ? juce::Colours::black : MiMOLookAndFeel::inkMuted);
            g.setFont(juce::Font(8.5f, juce::Font::bold));
            g.drawText(kNotes[n], kr.withTop(kr.getBottom() - 16.0f).toNearestInt(), juce::Justification::centred);
        }

        drawNodeKnobs(g, comp, node, scCol);
        return true;
    }

    return false;
}

bool RhythmSeqModuleUi::handleMathAndUtilityMouseDown(MainComponent& comp,
                                                      CanvasNode& node,
                                                      const juce::Point<float>& worldPt,
                                                      const juce::MouseEvent& e)
{
    const juce::Rectangle<float> box(node.pos.x, node.pos.y, node.size.x, node.size.y);

    if (isBuddyMathId(node.id))
    {
        if (handleRhythmHeaderClick(comp, node, box, worldPt, false))
            return true;

        auto* math = findProc<dsp::BuddyMathNode>(comp, node.id);
        const int curOp = math != nullptr
            ? math->getOperationIdx()
            : juce::jlimit(0, dsp::BuddyMathNode::kNumOperations - 1, juce::roundToInt(readNodeParam(node, "op", 0.0f)));
        const int arity = dsp::BuddyMathNode::getInputArity(curOp);

        const juce::Rectangle<float> opDrop(box.getX() + 14.0f, box.getY() + 38.0f, box.getWidth() - 82.0f, 22.0f);
        if (opDrop.contains(worldPt))
        {
            juce::PopupMenu menu;
            menu.addSectionHeader("Aritmetica");
            for (int op : { 0, 1, 2, 3, 4 })
                menu.addItem(op + 1, dsp::BuddyMathNode::getOperationName(op), true, curOp == op);
            menu.addSeparator();
            menu.addSectionHeader("Curve & Funzioni");
            for (int op : { 5, 6, 7, 8, 9 })
                menu.addItem(op + 1, dsp::BuddyMathNode::getOperationName(op), true, curOp == op);
            menu.addSeparator();
            menu.addSectionHeader("Confronto & Range");
            for (int op : { 10, 11, 12, 13, 14, 15 })
                menu.addItem(op + 1, dsp::BuddyMathNode::getOperationName(op), true, curOp == op);

            juce::Component::SafePointer<MainComponent> safeComp(&comp);
            const juce::String targetId = node.id;
            menu.showMenuAsync(juce::PopupMenu::Options(), [safeComp, targetId](int choice)
            {
                if (choice <= 0 || safeComp == nullptr)
                    return;
                const int newOp = juce::jlimit(0, dsp::BuddyMathNode::kNumOperations - 1, choice - 1);
                const int newArity = dsp::BuddyMathNode::getInputArity(newOp);
                for (auto& n : safeComp->nodes)
                {
                    if (n.id == targetId)
                    {
                        writeNodeParam(n, "op", static_cast<float>(newOp));
                        n.size.y = (newArity == 1) ? 136.0f : ((newArity == 2) ? 168.0f : 198.0f);
                        break;
                    }
                }
                safeComp->audioEngine.setModulation(targetId, "op", static_cast<float>(newOp));
                safeComp->pushUndoSnapshot();
                safeComp->repaint();
            });
            return true;
        }

        const juce::Rectangle<float> clampHit(box.getX() + 14.0f, box.getY() + 64.0f, 120.0f, 20.0f);
        if (clampHit.contains(worldPt))
        {
            const bool nextClamp = !(math != nullptr ? math->isClamped() : (readNodeParam(node, "clamp", 1.0f) >= 0.5f));
            writeNodeParam(node, "clamp", nextClamp ? 1.0f : 0.0f);
            comp.audioEngine.setModulation(node.id, "clamp", nextClamp ? 1.0f : 0.0f);
            comp.pushUndoSnapshot();
            comp.repaint();
            return true;
        }

        static const char* kPinIds[3] = { "mod:a", "mod:b", "mod:c" };
        static const char* kKeys[3]   = { "a", "b", "c" };
        for (int i = 0; i < arity; ++i)
        {
            bool isWired = false;
            for (const auto& c : comp.cables)
            {
                if (c.targetNodeId == node.id && (c.targetPinId == kPinIds[i] || (i == 0 && c.targetPinId == "mod:in")))
                {
                    isWired = true;
                    break;
                }
            }
            if (isWired)
                continue;

            const float ry = box.getY() + 92.0f + static_cast<float>(i) * 30.0f;
            const juce::Rectangle<float> rowRect(box.getX() + 14.0f, ry, box.getWidth() - 28.0f, 24.0f);
            if (rowRect.contains(worldPt))
            {
                const float val = (e.getNumberOfClicks() >= 2)
                    ? ((i < 2) ? 0.5f : 0.0f)
                    : juce::jlimit(0.0f, 1.0f, (worldPt.x - rowRect.getX()) / rowRect.getWidth());
                writeNodeParam(node, kKeys[i], val);
                comp.audioEngine.setModulation(node.id, kKeys[i], val);
                comp.dragMode = DragMode::InteractModule;
                comp.draggedNodeId = node.id;
                comp.repaint();
                return true;
            }
        }
        return false;
    }

    if (isBuddyNumberId(node.id))
    {
        if (handleRhythmHeaderClick(comp, node, box, worldPt, false))
            return true;

        const juce::Rectangle<float> lcd(box.getX() + 108.0f, box.getY() + 50.0f, box.getWidth() - 124.0f, 38.0f);
        static constexpr float kPresets[4] = { 0.0f, 0.25f, 0.5f, 1.0f };
        const float pw = (lcd.getWidth() - 9.0f) / 4.0f;
        for (int i = 0; i < 4; ++i)
        {
            const juce::Rectangle<float> pb(lcd.getX() + static_cast<float>(i) * (pw + 3.0f), box.getY() + 96.0f, pw, 22.0f);
            if (pb.contains(worldPt))
            {
                writeNodeParam(node, "val", kPresets[i]);
                comp.audioEngine.setModulation(node.id, "val", kPresets[i]);
                comp.pushUndoSnapshot();
                comp.repaint();
                return true;
            }
        }
        return false;
    }

    if (isTrigButtonId(node.id))
    {
        if (handleRhythmHeaderClick(comp, node, box, worldPt, false))
            return true;
        const juce::Rectangle<float> padRect(box.getX() + 18.0f, box.getY() + 38.0f, box.getWidth() - 52.0f, box.getHeight() - 54.0f);
        if (padRect.contains(worldPt))
        {
            if (auto* tb = findProc<dsp::TriggerButtonNode>(comp, node.id))
            {
                tb->fireManualTrigger(1.0f);
                tb->setHeld(true);
            }
            comp.dragMode = DragMode::InteractModule;
            comp.draggedNodeId = node.id;
            comp.repaint();
            return true;
        }
        return false;
    }

    if (isEuclideanId(node.id))
    {
        if (handleRhythmHeaderClick(comp, node, box, worldPt, true))
            return true;
        return false;
    }

    if (isTrigRouterId(node.id))
    {
        if (handleRhythmHeaderClick(comp, node, box, worldPt, false))
            return true;
        auto* tr = findProc<dsp::TriggerRouterNode>(comp, node.id);
        const float mw = (box.getWidth() - 37.0f) / 4.0f;
        for (int m = 0; m < 4; ++m)
        {
            const juce::Rectangle<float> mb(box.getX() + 14.0f + static_cast<float>(m) * (mw + 3.0f), box.getY() + 38.0f, mw, 22.0f);
            if (mb.contains(worldPt))
            {
                if (tr != nullptr) tr->setMode(m);
                writeNodeParam(node, "mode", static_cast<float>(m));
                comp.audioEngine.setModulation(node.id, "mode", static_cast<float>(m) / 3.0f);
                comp.pushUndoSnapshot();
                comp.repaint();
                return true;
            }
        }
        const juce::Rectangle<float> testBtn(box.getX() + 14.0f, box.getY() + 96.0f, (box.getWidth() - 102.0f) * 0.55f, 20.0f);
        const juce::Rectangle<float> halfBtn(testBtn.getRight() + 4.0f, box.getY() + 96.0f, (box.getWidth() - 102.0f) * 0.45f, 20.0f);
        if (testBtn.contains(worldPt))
        {
            if (tr != nullptr) tr->trigger(0, 0.90f);
            comp.repaint();
            return true;
        }
        if (halfBtn.contains(worldPt))
        {
            writeNodeParam(node, "prob", 0.50f);
            comp.audioEngine.setModulation(node.id, "prob", 0.50f);
            comp.pushUndoSnapshot();
            comp.repaint();
            return true;
        }
        return false;
    }

    if (isStyleDirectorId(node.id))
    {
        if (handleRhythmHeaderClick(comp, node, box, worldPt, false))
            return true;
        auto* sd = findProc<dsp::BuddyStyleDirectorNode>(comp, node.id);
        const int curStyle = sd != nullptr ? sd->getStyleIdx() : juce::jlimit(0, dsp::styles::kNumStyles - 1, juce::roundToInt(readNodeParam(node, "style", 0.0f)));
        const juce::Rectangle<float> styleDrop(box.getX() + 14.0f, box.getY() + 36.0f, 150.0f, 22.0f);
        const juce::Rectangle<float> syncBtn(styleDrop.getRight() + 6.0f, box.getY() + 36.0f, box.getRight() - styleDrop.getRight() - 20.0f, 22.0f);

        if (styleDrop.contains(worldPt))
        {
            juce::PopupMenu menu;
            for (int s = 0; s < dsp::styles::kNumStyles; ++s)
                menu.addItem(s + 1, juce::String(dsp::styles::getStyleDef(s).name) + " (" + juce::String(juce::roundToInt(dsp::styles::getStyleDef(s).defaultBpm)) + " BPM)", true, s == curStyle);
            juce::Component::SafePointer<MainComponent> safeComp(&comp);
            const juce::String targetId = node.id;
            menu.showMenuAsync(juce::PopupMenu::Options(), [safeComp, targetId](int choice)
            {
                if (choice <= 0 || safeComp == nullptr) return;
                const int nextStyle = choice - 1;
                for (auto& n : safeComp->nodes)
                    if (n.id == targetId) { writeNodeParam(n, "style", static_cast<float>(nextStyle)); break; }
                for (const auto& gn : safeComp->audioEngine.getGraphNodesSnapshot())
                    if (gn->id == targetId)
                        if (auto* d = dynamic_cast<dsp::BuddyStyleDirectorNode*>(gn->processor.get()))
                            d->setStyleIdx(nextStyle, true);
                safeComp->pushUndoSnapshot();
                safeComp->repaint();
            });
            return true;
        }
        if (syncBtn.contains(worldPt))
        {
            if (sd != nullptr) sd->triggerStyleTempoSync();
            comp.repaint();
            return true;
        }
        const juce::Rectangle<float> h1Bar(box.getX() + 14.0f, box.getY() + 64.0f, box.getWidth() - 102.0f, 20.0f);
        const juce::Rectangle<float> h2Bar(box.getX() + 14.0f, box.getY() + 88.0f, box.getWidth() - 102.0f, 20.0f);
        if (h1Bar.contains(worldPt))
        {
            const float v = juce::jlimit(0.0f, 1.0f, (worldPt.x - h1Bar.getX()) / h1Bar.getWidth());
            comp.audioEngine.setModulation(node.id, "hand1", v);
            comp.dragMode = DragMode::InteractModule; comp.draggedNodeId = node.id;
            comp.repaint(); return true;
        }
        if (h2Bar.contains(worldPt))
        {
            const float v = juce::jlimit(0.0f, 1.0f, (worldPt.x - h2Bar.getX()) / h2Bar.getWidth());
            comp.audioEngine.setModulation(node.id, "hand2", v);
            comp.dragMode = DragMode::InteractModule; comp.draggedNodeId = node.id;
            comp.repaint(); return true;
        }
        return false;
    }

    if (isScaleLockId(node.id))
    {
        if (handleRhythmHeaderClick(comp, node, box, worldPt, false))
            return true;
        auto* sl = findProc<dsp::ScaleLock>(comp, node.id);
        static constexpr bool kSharp[12] = { false, true, false, true, false, false, true, false, true, false, true, false };
        const float kw = (box.getWidth() - 28.0f) / 12.0f;
        for (int n = 0; n < 12; ++n)
        {
            const juce::Rectangle<float> kr(box.getX() + 14.0f + static_cast<float>(n) * kw + 1.0f,
                                            box.getY() + 64.0f, kw - 2.0f, kSharp[n] ? 52.0f : 68.0f);
            if (kr.contains(worldPt))
            {
                if (sl != nullptr) sl->togglePitchClass(n);
                comp.pushUndoSnapshot();
                comp.repaint();
                return true;
            }
        }
        return false;
    }

    return false;
}

bool RhythmSeqModuleUi::handleMathAndUtilityMouseDrag(MainComponent& comp,
                                                      CanvasNode& node,
                                                      const juce::Point<float>& worldPt,
                                                      const juce::MouseEvent& /*e*/)
{
    if (isStyleDirectorId(node.id))
    {
        const juce::Rectangle<float> box(node.pos.x, node.pos.y, node.size.x, node.size.y);
        const juce::Rectangle<float> h1Bar(box.getX() + 14.0f, box.getY() + 64.0f, box.getWidth() - 102.0f, 20.0f);
        const juce::Rectangle<float> h2Bar(box.getX() + 14.0f, box.getY() + 88.0f, box.getWidth() - 102.0f, 20.0f);
        if (worldPt.y <= h1Bar.getBottom() + 2.0f)
        {
            const float v = juce::jlimit(0.0f, 1.0f, (worldPt.x - h1Bar.getX()) / h1Bar.getWidth());
            comp.audioEngine.setModulation(node.id, "hand1", v);
            return true;
        }
        if (worldPt.y >= h2Bar.getY() - 2.0f && worldPt.y <= h2Bar.getBottom() + 6.0f)
        {
            const float v = juce::jlimit(0.0f, 1.0f, (worldPt.x - h2Bar.getX()) / h2Bar.getWidth());
            comp.audioEngine.setModulation(node.id, "hand2", v);
            return true;
        }
        return false;
    }

    if (!isBuddyMathId(node.id))
        return false;

    const juce::Rectangle<float> box(node.pos.x, node.pos.y, node.size.x, node.size.y);
    auto* math = findProc<dsp::BuddyMathNode>(comp, node.id);
    const int curOp = math != nullptr ? math->getOperationIdx() : juce::jlimit(0, 15, juce::roundToInt(readNodeParam(node, "op", 0.0f)));
    const int arity = dsp::BuddyMathNode::getInputArity(curOp);

    static const char* kPinIds[3] = { "mod:a", "mod:b", "mod:c" };
    static const char* kKeys[3]   = { "a", "b", "c" };
    for (int i = 0; i < arity; ++i)
    {
        bool isWired = false;
        for (const auto& c : comp.cables)
        {
            if (c.targetNodeId == node.id && (c.targetPinId == kPinIds[i] || (i == 0 && c.targetPinId == "mod:in")))
            {
                isWired = true;
                break;
            }
        }
        if (isWired) continue;

        const float ry = box.getY() + 92.0f + static_cast<float>(i) * 30.0f;
        const juce::Rectangle<float> rowRect(box.getX() + 14.0f, ry, box.getWidth() - 28.0f, 24.0f);
        if (worldPt.y >= rowRect.getY() - 6.0f && worldPt.y <= rowRect.getBottom() + 6.0f)
        {
            const float val = juce::jlimit(0.0f, 1.0f, (worldPt.x - rowRect.getX()) / rowRect.getWidth());
            writeNodeParam(node, kKeys[i], val);
            comp.audioEngine.setModulation(node.id, kKeys[i], val);
            return true;
        }
    }
    return false;
}

} // namespace mimo
