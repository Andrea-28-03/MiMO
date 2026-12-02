#include "PianoRollDrawer.h"
#include "MainComponent.h"
#include "MiMOLookAndFeel.h"
#include "../Audio/Modules/Utilities/AdvancedSequencerUnits.h"

namespace mimo
{

namespace
{
struct DrawerState
{
    int viewStartPitch = 6;   // base semitone in 0..(kNumPitches - visibleRows)
    int visibleRows = 24;     // vertical zoom (12..36 semitones)
    int viewStartStep = 0;    // horizontal pan offset
    int visibleSteps = 0;     // 0 = fit all pr->getSteps()
    int dragMode = 0;         // 0=none, 1=paint, 2=resizeLen, 3=velLane, 4=humanizeSlider, 5=pan
    int activePitch = -1;
    int activeStep = -1;
    bool paintOn = true;
    juce::Point<float> panStartPt;
    int panOrigStep = 0;
    int panOrigPitch = 6;
};

static DrawerState& getState()
{
    static DrawerState s;
    return s;
}

static juce::Rectangle<float> getDrawerBounds(const MainComponent& comp)
{
    const float w = static_cast<float>(comp.getWidth());
    const float h = static_cast<float>(comp.getHeight());
    const float dh = juce::jlimit(330.0f, 430.0f, h * 0.48f);
    return { 24.0f, h - 136.0f - dh - 8.0f, w - 48.0f, dh };
}
} // namespace

dsp::PianoRollNode* PianoRollDrawer::findPianoRoll(MainComponent& comp)
{
    if (comp.pianoRollDrawerNodeId.isEmpty()) return nullptr;
    for (const auto& gn : comp.audioEngine.getGraphNodesSnapshot())
        if (gn->id == comp.pianoRollDrawerNodeId)
            return dynamic_cast<dsp::PianoRollNode*>(gn->processor.get());
    return nullptr;
}

void PianoRollDrawer::paint(juce::Graphics& g, MainComponent& comp)
{
    auto* pr = findPianoRoll(comp);
    if (pr == nullptr) return;

    const auto box = getDrawerBounds(comp);
    const juce::Colour melCol = MiMOLookAndFeel::crayonOchre;

    // Ombra & Card Sketchbook
    g.setColour(juce::Colours::black.withAlpha(0.35f));
    g.fillRoundedRectangle(box.translated(0.0f, 4.0f), 12.0f);
    MiMOLookAndFeel::drawSketchBox(g, box, 481, melCol, 0.22f, juce::Colours::transparentBlack, 2.0f, false, MiMOLookAndFeel::paperCard);

    // Header bar (y+8..36)
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(13.5f, juce::Font::bold));
    g.drawText("Piano Roll Polifonico — " + comp.pianoRollDrawerNodeId,
               static_cast<int>(box.getX() + 14), static_cast<int>(box.getY() + 8), 260, 22, juce::Justification::centredLeft);

    const bool lockOn = pr->isScaleLock();
    const bool recOn = pr->isRecArmed();
    const int steps = juce::jlimit(1, 64, pr->getSteps());
    const int oct = pr->getOctaveOffset();
    const float hum = pr->getHumanize();

    auto drawBtn = [&](juce::Rectangle<float> r, const juce::String& txt, juce::Colour col, float alpha, int seedOff)
    {
        MiMOLookAndFeel::drawSketchBox(g, r, 481 + seedOff, col, alpha);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(9.5f, juce::Font::bold));
        g.drawText(txt, r.toNearestInt(), juce::Justification::centred);
    };

    float bx = box.getX() + 280.0f;
    const float by = box.getY() + 9.0f;
    drawBtn({ bx, by, 24.0f, 22.0f }, "-", MiMOLookAndFeel::paperBg, 0.6f, 1); bx += 26.0f;
    drawBtn({ bx, by, 44.0f, 22.0f }, "C" + juce::String(2 + oct), MiMOLookAndFeel::crayonLilac, 0.35f, 2); bx += 46.0f;
    drawBtn({ bx, by, 24.0f, 22.0f }, "+", MiMOLookAndFeel::paperBg, 0.6f, 3); bx += 34.0f;
    drawBtn({ bx, by, 108.0f, 22.0f }, lockOn ? "Blocca Scala: ON" : "Blocca Scala: OFF",
            lockOn ? juce::Colour(0xFF34A853) : MiMOLookAndFeel::paperBg, lockOn ? 0.78f : 0.45f, 4); bx += 116.0f;
    drawBtn({ bx, by, 72.0f, 22.0f }, recOn ? "REC ARM" : "REC OFF",
            recOn ? MiMOLookAndFeel::crayonCherry : MiMOLookAndFeel::paperBg, recOn ? 0.85f : 0.45f, 5); bx += 80.0f;
    drawBtn({ bx, by, 68.0f, 22.0f }, "Steps: " + juce::String(steps), MiMOLookAndFeel::crayonCyan, 0.35f, 6); bx += 76.0f;

    // Humanize bar
    const juce::Rectangle<float> humRect(bx, by, 96.0f, 22.0f);
    MiMOLookAndFeel::drawSketchBox(g, humRect, 488, MiMOLookAndFeel::paperBg, 0.5f);
    g.setColour(melCol.withAlpha(0.55f));
    g.fillRoundedRectangle(humRect.reduced(2.0f).withWidth((humRect.getWidth() - 4.0f) * hum), 3.0f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(9.0f, juce::Font::bold));
    g.drawText("Hum " + juce::String(juce::roundToInt(hum * 100.0f)) + "%", humRect.toNearestInt(), juce::Justification::centred);
    bx += 104.0f;

    drawBtn({ bx, by, 48.0f, 22.0f }, "CLR", MiMOLookAndFeel::paperBg, 0.6f, 7);

    // Close button
    const juce::Rectangle<float> closeBtn(box.getRight() - 32.0f, box.getY() + 8.0f, 22.0f, 22.0f);
    drawBtn(closeBtn, "X", MiMOLookAndFeel::crayonCherry, 0.7f, 9);

    // Grid & Piano Keys (zoomable rows & steps)
    auto& st = getState();
    const int visibleRows = juce::jlimit(12, dsp::PianoRollNode::kNumPitches, st.visibleRows);
    st.viewStartPitch = juce::jlimit(0, std::max(0, dsp::PianoRollNode::kNumPitches - visibleRows), st.viewStartPitch);
    const int visSteps = (st.visibleSteps > 0) ? juce::jlimit(4, steps, st.visibleSteps) : steps;
    const int startStep = juce::jlimit(0, std::max(0, steps - visSteps), st.viewStartStep);
    st.viewStartStep = startStep;
    const juce::Rectangle<float> kbBox(box.getX() + 14.0f, box.getY() + 40.0f, 44.0f, box.getHeight() - 108.0f);
    const juce::Rectangle<float> gridBox(kbBox.getRight() + 4.0f, kbBox.getY(), box.getRight() - 14.0f - (kbBox.getRight() + 4.0f), kbBox.getHeight());
    const float rh = gridBox.getHeight() / static_cast<float>(visibleRows);
    const float cw = gridBox.getWidth() / static_cast<float>(visSteps);

    static constexpr bool kBlack[12] = { false, true, false, true, false, false, true, false, true, false, true, false };
    static const char* kNoteNames[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    static constexpr int kScaleIntervals[8][7] = {
        { 0, 2, 4, 5, 7, 9, 11 }, { 0, 2, 3, 5, 7, 8, 10 }, { 0, 2, 4, 5, 7, 9, 10 }, { 0, 2, 4, 5, 7, 9, 11 },
        { 0, 2, 3, 5, 7, 9, 10 }, { 0, 2, 5, 7, 9, 10, 0 }, { 0, 3, 6, 9, 0, 3, 6 }, { 0, 4, 8, 0, 4, 8, 0 }
    };
    const int root = pr->getChordRoot();
    const int cType = juce::jlimit(0, 7, pr->getChordType());
    auto isInScale = [&](int pc)
    {
        for (int d : kScaleIntervals[cType])
            if (((root + d) % 12) == ((pc + 12) % 12)) return true;
        return false;
    };

    for (int row = 0; row < visibleRows; ++row)
    {
        const int pitch36 = juce::jlimit(0, dsp::PianoRollNode::kNumPitches - 1, st.viewStartPitch + (visibleRows - 1 - row));
        const int pc = pitch36 % 12;
        const int octNum = 2 + oct + (pitch36 / 12);
        const bool inScale = isInScale(pc);
        const float ry = gridBox.getY() + static_cast<float>(row) * rh;

        g.setColour(inScale ? juce::Colour(0xFF1A232A) : (kBlack[pc] ? juce::Colour(0xFF101318) : juce::Colour(0xFF151920)));
        g.fillRect(gridBox.getX(), ry, gridBox.getWidth(), rh - 0.5f);
        if (inScale)
        {
            g.setColour(juce::Colour(0xFF34A853).withAlpha(0.10f));
            g.fillRect(gridBox.getX(), ry, gridBox.getWidth(), rh - 0.5f);
        }

        const juce::Rectangle<float> keyRect(kbBox.getX(), ry + 0.5f, kbBox.getWidth(), rh - 1.0f);
        g.setColour(kBlack[pc] ? juce::Colour(0xFF1E222D) : juce::Colour(0xFFE6E0D2));
        g.fillRoundedRectangle(keyRect, 2.0f);
        if (inScale)
        {
            g.setColour(juce::Colour(0xFF34A853).withAlpha(0.45f));
            g.fillRoundedRectangle(keyRect.withWidth(6.0f), 1.5f);
        }
        g.setColour(kBlack[pc] ? juce::Colours::white.withAlpha(0.85f) : juce::Colour(0xFF20242E));
        g.setFont(juce::Font(7.5f, juce::Font::bold));
        g.drawText(juce::String(kNoteNames[pc]) + juce::String(octNum), keyRect.reduced(2.0f, 0.0f).toNearestInt(), juce::Justification::centredRight);
    }

    // Playhead & Beat grid
    const int curStep = pr->getCurrentStep() % steps;
    for (int col = 0; col < visSteps; ++col)
    {
        const int s = startStep + col;
        const float sx = gridBox.getX() + static_cast<float>(col) * cw;
        g.setColour((s % 4 == 0) ? juce::Colours::white.withAlpha(0.18f) : juce::Colours::white.withAlpha(0.05f));
        g.drawLine(sx, gridBox.getY(), sx, gridBox.getBottom(), 1.0f);
        if (s == curStep)
        {
            g.setColour(melCol.withAlpha(0.20f));
            g.fillRect(sx, gridBox.getY(), cw, gridBox.getHeight());
        }
    }

    // Active polyphonic note bars (with variable length & velocity opacity)
    {
        juce::Graphics::ScopedSaveState gsNotes(g);
        g.reduceClipRegion(gridBox.toNearestInt());
        for (int row = 0; row < visibleRows; ++row)
        {
            const int pitch36 = juce::jlimit(0, dsp::PianoRollNode::kNumPitches - 1, st.viewStartPitch + (visibleRows - 1 - row));
            const float ry = gridBox.getY() + static_cast<float>(row) * rh + 1.0f;
            for (int s = 0; s < startStep + visSteps; ++s)
            {
                if (pr->isPolyNoteActive(pitch36, s))
                {
                    const int len = juce::jlimit(1, steps - s, pr->getPolyNoteLength(pitch36, s));
                    if (s + len <= startStep) continue;
                    const float vel = pr->getPolyNoteVelocity(pitch36, s);
                    const juce::Rectangle<float> nr(gridBox.getX() + static_cast<float>(s - startStep) * cw + 1.0f, ry,
                                                    cw * static_cast<float>(len) - 2.0f, rh - 2.0f);
                    g.setColour(melCol.withAlpha(0.45f + vel * 0.50f));
                    g.fillRoundedRectangle(nr, 2.5f);
                    g.setColour(juce::Colours::white.withAlpha(0.45f));
                    g.drawRoundedRectangle(nr, 2.5f, 1.0f);
                    // Right-edge resize handle
                    g.setColour(juce::Colours::white.withAlpha(0.65f));
                    g.fillRect(nr.getRight() - 3.0f, nr.getY() + 2.0f, 2.0f, nr.getHeight() - 4.0f);
                }
            }
        }
    }

    // Velocity lane at bottom
    const juce::Rectangle<float> velRect(gridBox.getX(), gridBox.getBottom() + 6.0f, gridBox.getWidth(), 50.0f);
    g.setColour(juce::Colour(0xFF14171E));
    g.fillRoundedRectangle(velRect, 4.0f);
    g.setColour(MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font(8.5f, juce::Font::bold));
    g.drawText("VEL", static_cast<int>(kbBox.getX()), static_cast<int>(velRect.getY()), static_cast<int>(kbBox.getWidth()), static_cast<int>(velRect.getHeight()), juce::Justification::centred);
    for (int col = 0; col < visSteps; ++col)
    {
        const int s = startStep + col;
        const float v = pr->getStepVelocity(s);
        const float vx = velRect.getX() + static_cast<float>(col) * cw + 2.0f;
        const float vh = (velRect.getHeight() - 6.0f) * v;
        g.setColour((s == curStep) ? MiMOLookAndFeel::crayonCyan : melCol.withAlpha(0.80f));
        g.fillRoundedRectangle(vx, velRect.getBottom() - 3.0f - vh, std::max(3.0f, cw - 4.0f), vh, 2.0f);
    }
}

bool PianoRollDrawer::handleMouseDown(MainComponent& comp, const juce::Point<float>& pt, const juce::MouseEvent& e)
{
    auto* pr = findPianoRoll(comp);
    if (pr == nullptr) return false;
    const auto box = getDrawerBounds(comp);
    if (!box.contains(pt)) return false;

    const juce::Rectangle<float> closeBtn(box.getRight() - 32.0f, box.getY() + 8.0f, 22.0f, 22.0f);
    if (closeBtn.contains(pt))
    {
        comp.pianoRollDrawerNodeId.clear();
        comp.repaint();
        return true;
    }

    float bx = box.getX() + 280.0f;
    const float by = box.getY() + 9.0f;
    const juce::Rectangle<float> octDec(bx, by, 24.0f, 22.0f); bx += 26.0f + 46.0f;
    const juce::Rectangle<float> octInc(bx, by, 24.0f, 22.0f); bx += 34.0f;
    const juce::Rectangle<float> lockBtn(bx, by, 108.0f, 22.0f); bx += 116.0f;
    const juce::Rectangle<float> recBtn(bx, by, 72.0f, 22.0f); bx += 80.0f;
    const juce::Rectangle<float> stepBtn(bx, by, 68.0f, 22.0f); bx += 76.0f;
    const juce::Rectangle<float> humRect(bx, by, 96.0f, 22.0f); bx += 104.0f;
    const juce::Rectangle<float> clrBtn(bx, by, 48.0f, 22.0f);

    if (octDec.contains(pt)) { pr->setOctaveOffset(pr->getOctaveOffset() - 1); comp.repaint(); return true; }
    if (octInc.contains(pt)) { pr->setOctaveOffset(pr->getOctaveOffset() + 1); comp.repaint(); return true; }
    if (lockBtn.contains(pt)) { pr->setScaleLock(!pr->isScaleLock()); comp.repaint(); return true; }
    if (recBtn.contains(pt)) { pr->setRecArmed(!pr->isRecArmed()); comp.repaint(); return true; }
    if (stepBtn.contains(pt))
    {
        const int cur = pr->getSteps();
        pr->setSteps(cur == 16 ? 32 : (cur == 32 ? 8 : 16));
        comp.repaint();
        return true;
    }
    if (humRect.contains(pt))
    {
        getState().dragMode = 4;
        pr->setHumanize((pt.x - humRect.getX()) / humRect.getWidth());
        comp.repaint();
        return true;
    }
    if (clrBtn.contains(pt)) { pr->clearAllNotes(); comp.pushUndoSnapshot(); comp.repaint(); return true; }

    auto& st = getState();
    const int totalSteps = juce::jlimit(1, 64, pr->getSteps());
    const int visibleRows = juce::jlimit(12, dsp::PianoRollNode::kNumPitches, st.visibleRows);
    const int visSteps = (st.visibleSteps > 0) ? juce::jlimit(4, totalSteps, st.visibleSteps) : totalSteps;
    const int startStep = juce::jlimit(0, std::max(0, totalSteps - visSteps), st.viewStartStep);
    const juce::Rectangle<float> kbBox(box.getX() + 14.0f, box.getY() + 40.0f, 44.0f, box.getHeight() - 108.0f);
    const juce::Rectangle<float> gridBox(kbBox.getRight() + 4.0f, kbBox.getY(), box.getRight() - 14.0f - (kbBox.getRight() + 4.0f), kbBox.getHeight());
    const juce::Rectangle<float> velRect(gridBox.getX(), gridBox.getBottom() + 6.0f, gridBox.getWidth(), 50.0f);

    if (kbBox.contains(pt))
    {
        const int row = juce::jlimit(0, visibleRows - 1, static_cast<int>((pt.y - kbBox.getY()) / (kbBox.getHeight() / static_cast<float>(visibleRows))));
        const int pitch36 = juce::jlimit(0, dsp::PianoRollNode::kNumPitches - 1, st.viewStartPitch + (visibleRows - 1 - row));
        pr->auditionPolyPitch(pitch36);
        comp.repaint();
        return true;
    }

    if (velRect.contains(pt))
    {
        st.dragMode = 3;
        const int col = juce::jlimit(0, visSteps - 1, static_cast<int>((pt.x - velRect.getX()) / (velRect.getWidth() / static_cast<float>(visSteps))));
        const int s = startStep + col;
        pr->setStepVelocity(s, juce::jlimit(0.15f, 1.0f, (velRect.getBottom() - pt.y) / velRect.getHeight()));
        comp.repaint();
        return true;
    }

    if (gridBox.contains(pt))
    {
        if (e.mods.isMiddleButtonDown() || (e.mods.isAltDown() && !e.mods.isRightButtonDown()))
        {
            st.dragMode = 5;
            st.panStartPt = pt;
            st.panOrigStep = startStep;
            st.panOrigPitch = st.viewStartPitch;
            return true;
        }
        const float rh = gridBox.getHeight() / static_cast<float>(visibleRows);
        const float cw = gridBox.getWidth() / static_cast<float>(visSteps);
        const int row = juce::jlimit(0, visibleRows - 1, static_cast<int>((pt.y - gridBox.getY()) / rh));
        const int pitch36 = juce::jlimit(0, dsp::PianoRollNode::kNumPitches - 1, st.viewStartPitch + (visibleRows - 1 - row));
        const int col = juce::jlimit(0, visSteps - 1, static_cast<int>((pt.x - gridBox.getX()) / cw));
        const int s = startStep + col;

        if (e.mods.isRightButtonDown())
        {
            pr->setPolyNoteActive(pitch36, s, false);
            st.dragMode = 1;
            st.paintOn = false;
        }
        else
        {
            // Check if clicking near right edge of an existing note to resize length
            int hitStart = -1;
            for (int cs = 0; cs <= s; ++cs)
            {
                if (pr->isPolyNoteActive(pitch36, cs))
                {
                    const int len = pr->getPolyNoteLength(pitch36, cs);
                    if (cs + len - 1 == s && (pt.x - (gridBox.getX() + static_cast<float>(col) * cw)) > cw * 0.65f)
                    {
                        hitStart = cs;
                        break;
                    }
                }
            }
            if (hitStart >= 0)
            {
                st.dragMode = 2;
                st.activePitch = pitch36;
                st.activeStep = hitStart;
            }
            else
            {
                const bool newState = !pr->isPolyNoteActive(pitch36, s);
                pr->setPolyNoteActive(pitch36, s, newState);
                if (newState) pr->auditionPolyPitch(pitch36);
                st.dragMode = 1;
                st.paintOn = newState;
                st.activePitch = pitch36;
                st.activeStep = s;
            }
        }
        comp.repaint();
        return true;
    }

    return true;
}

bool PianoRollDrawer::handleMouseDrag(MainComponent& comp, const juce::Point<float>& pt, const juce::MouseEvent& e)
{
    auto* pr = findPianoRoll(comp);
    if (pr == nullptr) return false;
    auto& st = getState();
    if (st.dragMode == 0) return false;

    const auto box = getDrawerBounds(comp);
    const int totalSteps = juce::jlimit(1, 64, pr->getSteps());
    const int visibleRows = juce::jlimit(12, dsp::PianoRollNode::kNumPitches, st.visibleRows);
    const int visSteps = (st.visibleSteps > 0) ? juce::jlimit(4, totalSteps, st.visibleSteps) : totalSteps;
    const int startStep = juce::jlimit(0, std::max(0, totalSteps - visSteps), st.viewStartStep);
    const juce::Rectangle<float> kbBox(box.getX() + 14.0f, box.getY() + 40.0f, 44.0f, box.getHeight() - 108.0f);
    const juce::Rectangle<float> gridBox(kbBox.getRight() + 4.0f, kbBox.getY(), box.getRight() - 14.0f - (kbBox.getRight() + 4.0f), kbBox.getHeight());
    const juce::Rectangle<float> velRect(gridBox.getX(), gridBox.getBottom() + 6.0f, gridBox.getWidth(), 50.0f);
    const float cw = gridBox.getWidth() / static_cast<float>(visSteps);

    if (st.dragMode == 5)
    {
        const float rh = std::max(4.0f, gridBox.getHeight() / static_cast<float>(visibleRows));
        const int dSteps = juce::roundToInt(-(pt.x - st.panStartPt.x) / std::max(4.0f, cw));
        const int dRows = juce::roundToInt((pt.y - st.panStartPt.y) / rh);
        st.viewStartStep = juce::jlimit(0, std::max(0, totalSteps - visSteps), st.panOrigStep + dSteps);
        st.viewStartPitch = juce::jlimit(0, std::max(0, dsp::PianoRollNode::kNumPitches - visibleRows), st.panOrigPitch + dRows);
        comp.repaint();
        return true;
    }
    if (st.dragMode == 4)
    {
        const float humX = box.getX() + 280.0f + 26.0f + 46.0f + 34.0f + 116.0f + 80.0f + 76.0f;
        pr->setHumanize((pt.x - humX) / 96.0f);
        comp.repaint();
        return true;
    }
    if (st.dragMode == 3)
    {
        const int s = juce::jlimit(0, totalSteps - 1, startStep + juce::jlimit(0, visSteps - 1, static_cast<int>((pt.x - velRect.getX()) / cw)));
        pr->setStepVelocity(s, juce::jlimit(0.15f, 1.0f, (velRect.getBottom() - pt.y) / velRect.getHeight()));
        comp.repaint();
        return true;
    }
    if (st.dragMode == 2 && st.activePitch >= 0 && st.activeStep >= 0)
    {
        const int s = juce::jlimit(st.activeStep, totalSteps - 1, startStep + juce::jlimit(0, visSteps - 1, static_cast<int>((pt.x - gridBox.getX()) / cw)));
        pr->setPolyNoteLength(st.activePitch, st.activeStep, (s - st.activeStep) + 1);
        comp.repaint();
        return true;
    }
    if (st.dragMode == 1 && gridBox.contains(pt))
    {
        const float rh = gridBox.getHeight() / static_cast<float>(visibleRows);
        const int row = juce::jlimit(0, visibleRows - 1, static_cast<int>((pt.y - gridBox.getY()) / rh));
        const int pitch36 = juce::jlimit(0, dsp::PianoRollNode::kNumPitches - 1, st.viewStartPitch + (visibleRows - 1 - row));
        const int s = juce::jlimit(0, totalSteps - 1, startStep + juce::jlimit(0, visSteps - 1, static_cast<int>((pt.x - gridBox.getX()) / cw)));
        pr->setPolyNoteActive(pitch36, s, e.mods.isRightButtonDown() ? false : st.paintOn);
        comp.repaint();
        return true;
    }
    return false;
}

bool PianoRollDrawer::handleMouseUp(MainComponent& comp)
{
    auto& st = getState();
    if (st.dragMode != 0)
    {
        const bool wasPan = (st.dragMode == 5);
        st.dragMode = 0;
        st.activePitch = -1;
        st.activeStep = -1;
        if (!wasPan)
            comp.pushUndoSnapshot();
        return true;
    }
    return false;
}

bool PianoRollDrawer::handleMouseWheel(MainComponent& comp, const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (comp.pianoRollDrawerNodeId.isEmpty()) return false;
    auto* pr = findPianoRoll(comp);
    if (pr == nullptr) return false;
    auto& st = getState();
    const int totalSteps = juce::jlimit(1, 64, pr->getSteps());
    const int curVisSteps = (st.visibleSteps > 0) ? juce::jlimit(4, totalSteps, st.visibleSteps) : totalSteps;

    if (e.mods.isCtrlDown() || e.mods.isCommandDown())
    {
        const int stepDelta = (wheel.deltaY >= 0.0f) ? -2 : 2;
        const int nextVis = juce::jlimit(4, totalSteps, curVisSteps + stepDelta);
        st.visibleSteps = (nextVis >= totalSteps) ? 0 : nextVis;
        st.viewStartStep = juce::jlimit(0, std::max(0, totalSteps - (st.visibleSteps > 0 ? st.visibleSteps : totalSteps)), st.viewStartStep);
        comp.repaint();
        return true;
    }
    if (e.mods.isAltDown())
    {
        st.visibleRows = juce::jlimit(12, dsp::PianoRollNode::kNumPitches, st.visibleRows + (wheel.deltaY >= 0.0f ? -2 : 2));
        st.viewStartPitch = juce::jlimit(0, std::max(0, dsp::PianoRollNode::kNumPitches - st.visibleRows), st.viewStartPitch);
        comp.repaint();
        return true;
    }
    if (e.mods.isShiftDown() || std::abs(wheel.deltaX) > std::abs(wheel.deltaY))
    {
        const float raw = (std::abs(wheel.deltaX) > 0.001f) ? -wheel.deltaX : -wheel.deltaY;
        const int d = (raw >= 0.0f) ? 2 : -2;
        st.viewStartStep = juce::jlimit(0, std::max(0, totalSteps - curVisSteps), st.viewStartStep + d);
        comp.repaint();
        return true;
    }
    st.viewStartPitch = juce::jlimit(0, std::max(0, dsp::PianoRollNode::kNumPitches - st.visibleRows),
                                     st.viewStartPitch + (wheel.deltaY > 0 ? 2 : -2));
    comp.repaint();
    return true;
}

} // namespace mimo
