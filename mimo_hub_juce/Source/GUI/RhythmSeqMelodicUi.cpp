#include "RhythmSeqModuleUi.h"
#include "MainComponent.h"
#include "MiMOLookAndFeel.h"
#include "../Audio/Modules/Utilities/SequencerUnits.h"
#include "../Audio/Modules/Utilities/AdvancedSequencerUnits.h"
#include <algorithm>
#include <cmath>

namespace mimo
{

namespace
{
void drawPianoGridRow(juce::Graphics& g, const juce::Rectangle<float>& grid, int rowIdx, bool inChord, bool isBlack)
{
    const float rh = grid.getHeight() / 12.0f;
    const float ry = grid.getY() + static_cast<float>(rowIdx) * rh;
    g.setColour(inChord ? juce::Colour(0xFF172C1E)
                        : (isBlack ? juce::Colour(0xFF10131A) : juce::Colour(0xFF161A24)));
    g.fillRect(grid.getX(), ry, grid.getWidth(), rh);
    g.setColour(juce::Colours::white.withAlpha(0.05f));
    g.drawLine(grid.getX(), ry, grid.getRight(), ry, 1.0f);
}
} // namespace

bool RhythmSeqModuleUi::paintMelodicIfHandled(juce::Graphics& g,
                                              MainComponent& comp,
                                              const CanvasNode& node,
                                              const juce::Rectangle<float>& box,
                                              int seed,
                                              bool isNodeSelected,
                                              juce::Colour glow)
{
    const juce::Colour melCol(0xFFD97706);

    if (isPianoRollId(node.id))
    {
        auto* pr = findProc<dsp::PianoRollNode>(comp, node.id);
        const int curStep = pr != nullptr ? pr->getCurrentStep() : 0;
        const int stepCount = juce::jlimit(1, 64, pr != nullptr ? pr->getSteps() : 16);
        const int oct = pr != nullptr ? pr->getOctaveOffset() : node.seqOctaveOffset;
        const int chordRoot = pr != nullptr ? pr->getChordRoot() : 0;
        const int chordType = pr != nullptr ? pr->getChordType() : 0;
        const bool foldOn = node.pianoScaleFold;
        const bool stampOn = (node.pianoChordStamp != 0);

        drawRhythmCardHeader(g, node, box, seed, melCol, "Piano Roll Studio (" + juce::String(stepCount) + " st)", true, true);
        if (isNodeSelected)
        {
            g.setColour(glow.withAlpha(0.55f));
            g.drawRoundedRectangle(box.expanded(1.5f), 10.0f, 2.0f);
        }

        // Toolbar (y+34..52)
        const juce::Rectangle<float> octDec(box.getX() + 12.0f, box.getY() + 34.0f, 22.0f, 18.0f);
        const juce::Rectangle<float> octLbl(octDec.getRight() + 2.0f, box.getY() + 34.0f, 36.0f, 18.0f);
        const juce::Rectangle<float> octInc(octLbl.getRight() + 2.0f, box.getY() + 34.0f, 22.0f, 18.0f);
        const juce::Rectangle<float> foldBtn(octInc.getRight() + 6.0f, box.getY() + 34.0f, 58.0f, 18.0f);
        const juce::Rectangle<float> stampBtn(foldBtn.getRight() + 4.0f, box.getY() + 34.0f, 58.0f, 18.0f);
        const juce::Rectangle<float> clrBtn(stampBtn.getRight() + 4.0f, box.getY() + 34.0f, 38.0f, 18.0f);
        const juce::Rectangle<float> expBtn(box.getRight() - 40.0f, box.getY() + 34.0f, 28.0f, 18.0f);

        MiMOLookAndFeel::drawSketchBox(g, octDec, seed + 1, MiMOLookAndFeel::paperBg, 0.55f);
        MiMOLookAndFeel::drawSketchBox(g, octLbl, seed + 2, MiMOLookAndFeel::crayonLilac, 0.35f);
        MiMOLookAndFeel::drawSketchBox(g, octInc, seed + 3, MiMOLookAndFeel::paperBg, 0.55f);
        MiMOLookAndFeel::drawSketchBox(g, foldBtn, seed + 4, foldOn ? juce::Colour(0xFF34A853) : MiMOLookAndFeel::paperBg, foldOn ? 0.78f : 0.45f);
        MiMOLookAndFeel::drawSketchBox(g, stampBtn, seed + 5, stampOn ? melCol : MiMOLookAndFeel::paperBg, stampOn ? 0.80f : 0.45f);
        MiMOLookAndFeel::drawSketchBox(g, clrBtn, seed + 6, MiMOLookAndFeel::paperBg, 0.60f);
        MiMOLookAndFeel::drawSketchBox(g, expBtn, seed + 7, MiMOLookAndFeel::crayonCyan, 0.68f);

        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(8.5f, juce::Font::bold));
        g.drawText("-", octDec.toNearestInt(), juce::Justification::centred);
        g.drawText("C" + juce::String(2 + oct), octLbl.toNearestInt(), juce::Justification::centred);
        g.drawText("+", octInc.toNearestInt(), juce::Justification::centred);
        g.drawText(foldOn ? "LOCK ON" : "LOCK", foldBtn.toNearestInt(), juce::Justification::centred);
        g.drawText(stampOn ? "CHORD" : "1x NOTE", stampBtn.toNearestInt(), juce::Justification::centred);
        g.drawText("CLR", clrBtn.toNearestInt(), juce::Justification::centred);
        g.drawText("[+]", expBtn.toNearestInt(), juce::Justification::centred);

        static constexpr bool kBlack[12] = { false, true, false, true, false, false, true, false, true, false, true, false };
        static const char* kNoteNames[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        static constexpr int kScaleIntervals[8][7] = {
            { 0, 2, 4, 5, 7, 9, 11 }, { 0, 2, 3, 5, 7, 8, 10 }, { 0, 2, 4, 5, 7, 9, 10 }, { 0, 2, 4, 5, 7, 9, 11 },
            { 0, 2, 3, 5, 7, 9, 10 }, { 0, 2, 5, 7, 9, 10, 0 }, { 0, 3, 6, 9, 0, 3, 6 }, { 0, 4, 8, 0, 4, 8, 0 }
        };
        auto isPitchInScale = [&](int pitchClass)
        {
            for (int deg : kScaleIntervals[juce::jlimit(0, 7, chordType)])
                if (((chordRoot + deg) % 12) == ((pitchClass + 12) % 12))
                    return true;
            return false;
        };

        const juce::Rectangle<float> kbBox(box.getX() + 10.0f, box.getY() + 58.0f, 32.0f, 144.0f);
        const juce::Rectangle<float> gridBox(box.getX() + 44.0f, box.getY() + 58.0f, box.getWidth() - 90.0f, 144.0f);
        const float rh = gridBox.getHeight() / 12.0f;
        const float cw = gridBox.getWidth() / static_cast<float>(stepCount);

        for (int row = 0; row < 12; ++row)
        {
            const int noteIdx = 11 - row;
            const bool inScale = isPitchInScale(noteIdx);
            const float ry = gridBox.getY() + static_cast<float>(row) * rh;

            drawPianoGridRow(g, gridBox, row, inScale, kBlack[noteIdx]);

            // Restored left vertical piano keyboard with audition!
            const juce::Rectangle<float> keyRect(kbBox.getX(), ry + 0.5f, kbBox.getWidth(), rh - 1.0f);
            g.setColour(kBlack[noteIdx] ? juce::Colour(0xFF1E222D) : juce::Colour(0xFFE6E0D2));
            g.fillRoundedRectangle(keyRect, 2.0f);
            if (inScale)
            {
                g.setColour(juce::Colour(0xFF34A853).withAlpha(0.35f));
                g.fillRoundedRectangle(keyRect.withWidth(6.0f), 1.5f);
            }
            g.setColour(kBlack[noteIdx] ? juce::Colours::white.withAlpha(0.85f) : juce::Colour(0xFF20242E));
            g.setFont(juce::Font(7.5f, juce::Font::bold));
            g.drawText(kNoteNames[noteIdx], keyRect.reduced(2.0f, 0.0f).toNearestInt(), juce::Justification::centredRight);
        }

        // Playhead column & vertical beat lines
        for (int s = 0; s < stepCount; ++s)
        {
            const float sx = gridBox.getX() + static_cast<float>(s) * cw;
            g.setColour((s % 4 == 0) ? juce::Colours::white.withAlpha(0.16f) : juce::Colours::white.withAlpha(0.05f));
            g.drawLine(sx, gridBox.getY(), sx, gridBox.getBottom(), 1.0f);
            if (s == curStep)
            {
                g.setColour(melCol.withAlpha(0.18f));
                g.fillRect(sx, gridBox.getY(), cw, gridBox.getHeight());
            }
        }

        // Note blocks with noteLength
        if (pr != nullptr)
        {
            for (int noteIdx = 0; noteIdx < 12; ++noteIdx)
            {
                const int row = 11 - noteIdx;
                const float ry = gridBox.getY() + static_cast<float>(row) * rh + 1.5f;
                for (int s = 0; s < stepCount; ++s)
                {
                    if (!pr->isNoteActive(noteIdx, s)) continue;
                    const int len = juce::jlimit(1, std::max(1, stepCount - s), pr->getNoteLength(noteIdx, s));
                    const juce::Rectangle<float> nb(gridBox.getX() + static_cast<float>(s) * cw + 1.5f, ry,
                                                    static_cast<float>(len) * cw - 3.0f, rh - 3.0f);
                    const bool playingNow = (curStep >= s && curStep < s + len);
                    g.setColour(playingNow ? juce::Colours::white : melCol);
                    g.fillRoundedRectangle(nb, 2.5f);
                }
            }
        }

        // Restored Right Pin Labels aligned with midi:out(62), trigger:out(98), cv:pitch(134), mod:gate(170)
        g.setFont(juce::Font(8.5f, juce::Font::bold));
        g.setColour(MiMOLookAndFeel::crayonLilac);
        g.drawText("MIDI >", static_cast<int>(box.getRight() - 46), static_cast<int>(box.getY() + 55), 38, 14, juce::Justification::centredRight);
        g.setColour(juce::Colour(0xFFFF7A18));
        g.drawText("TRG >", static_cast<int>(box.getRight() - 46), static_cast<int>(box.getY() + 91), 38, 14, juce::Justification::centredRight);
        g.setColour(MiMOLookAndFeel::crayonCyan);
        g.drawText("CV >", static_cast<int>(box.getRight() - 46), static_cast<int>(box.getY() + 127), 38, 14, juce::Justification::centredRight);
        g.setColour(MiMOLookAndFeel::crayonSage);
        g.drawText("GATE >", static_cast<int>(box.getRight() - 46), static_cast<int>(box.getY() + 163), 38, 14, juce::Justification::centredRight);

        // Mini Velocity Lane at bottom (y+208..264)
        const juce::Rectangle<float> velRect(gridBox.getX(), box.getY() + 208.0f, gridBox.getWidth(), 56.0f);
        g.setColour(juce::Colour(0xFF0E1118));
        g.fillRoundedRectangle(velRect, 4.0f);
        g.setColour(MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font(8.0f, juce::Font::bold));
        g.drawText("VEL", static_cast<int>(box.getX() + 10), static_cast<int>(velRect.getY() + 20), 32, 16, juce::Justification::centred);
        for (int s = 0; s < stepCount; ++s)
        {
            const float v = pr != nullptr ? pr->getStepVelocity(s) : 0.88f;
            const float bh = (velRect.getHeight() - 8.0f) * v;
            g.setColour(s == curStep ? juce::Colours::white : MiMOLookAndFeel::crayonLilac.withAlpha(0.80f));
            g.fillRoundedRectangle(velRect.getX() + static_cast<float>(s) * cw + 2.0f,
                                   velRect.getBottom() - 4.0f - bh, std::max(3.0f, cw - 4.0f), bh, 2.0f);
        }
        return true;
    }

    if (isStepSeqId(node.id))
    {
        auto* ss = findProc<dsp::StepSequencerNode>(comp, node.id);
        const int numSteps = juce::jlimit(1, 64, ss != nullptr ? ss->getStepCount() : 8);
        const int curStep = ss != nullptr ? ss->getCurrentStep() : 0;
        const int dir = ss != nullptr ? ss->getDirectionMode() : 0;
        const bool isPlay = ss != nullptr ? ss->isPlaying() : true;
        const bool isQuant = ss != nullptr ? ss->isQuantizeToChord() : true;
        const int editMode = juce::jlimit(0, 2, node.seqViewMode); // 0=PITCH, 1=VEL, 2=PROB

        drawRhythmCardHeader(g, node, box, seed, melCol, "Step Sequencer (" + juce::String(numSteps) + " st)", true, true);
        if (isNodeSelected)
        {
            g.setColour(glow.withAlpha(0.55f));
            g.drawRoundedRectangle(box.expanded(1.5f), 10.0f, 2.0f);
        }

        static const char* kDirs[4] = { "FWD", "REV", "PNG", "RND" };
        static const char* kModes[3] = { "PITCH", "VEL", "PROB" };
        const juce::Rectangle<float> playBtn(box.getX() + 12.0f, box.getY() + 34.0f, 44.0f, 18.0f);
        const juce::Rectangle<float> dirBtn(playBtn.getRight() + 4.0f, box.getY() + 34.0f, 44.0f, 18.0f);
        const juce::Rectangle<float> modeBtn(dirBtn.getRight() + 4.0f, box.getY() + 34.0f, 54.0f, 18.0f);
        const juce::Rectangle<float> quantBtn(modeBtn.getRight() + 4.0f, box.getY() + 34.0f, 56.0f, 18.0f);
        const juce::Rectangle<float> mutBtn(quantBtn.getRight() + 4.0f, box.getY() + 34.0f, 64.0f, 18.0f);
        const juce::Rectangle<float> clrBtn(mutBtn.getRight() + 4.0f, box.getY() + 34.0f, 40.0f, 18.0f);

        MiMOLookAndFeel::drawSketchBox(g, playBtn,  seed + 1, isPlay ? melCol : MiMOLookAndFeel::paperBg, isPlay ? 0.80f : 0.45f);
        MiMOLookAndFeel::drawSketchBox(g, dirBtn,   seed + 2, MiMOLookAndFeel::crayonCyan, 0.40f);
        MiMOLookAndFeel::drawSketchBox(g, modeBtn,  seed + 3, melCol, 0.45f);
        MiMOLookAndFeel::drawSketchBox(g, quantBtn, seed + 4, isQuant ? juce::Colour(0xFF34A853) : MiMOLookAndFeel::paperBg, isQuant ? 0.72f : 0.45f);
        MiMOLookAndFeel::drawSketchBox(g, mutBtn,   seed + 5, MiMOLookAndFeel::crayonLilac, 0.42f);
        MiMOLookAndFeel::drawSketchBox(g, clrBtn,   seed + 6, MiMOLookAndFeel::paperBg, 0.60f);

        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(8.5f, juce::Font::bold));
        g.drawText(isPlay ? "PLAY" : "STOP", playBtn.toNearestInt(), juce::Justification::centred);
        g.drawText(kDirs[dir], dirBtn.toNearestInt(), juce::Justification::centred);
        g.drawText(kModes[editMode], modeBtn.toNearestInt(), juce::Justification::centred);
        g.drawText(isQuant ? "Q:ON" : "Q:OFF", quantBtn.toNearestInt(), juce::Justification::centred);
        g.drawText("MUT 15%", mutBtn.toNearestInt(), juce::Justification::centred);
        g.drawText("CLR", clrBtn.toNearestInt(), juce::Justification::centred);

        const juce::Rectangle<float> barArea(box.getX() + 14.0f, box.getY() + 58.0f, box.getWidth() - 28.0f, 78.0f);
        g.setColour(juce::Colour(0xFF0E1118));
        g.fillRoundedRectangle(barArea, 5.0f);
        const float bw = (barArea.getWidth() - 8.0f) / static_cast<float>(numSteps);
        for (int s = 0; s < numSteps; ++s)
        {
            const bool active = ss == nullptr || ss->isStepActive(s);
            const bool slide = ss != nullptr && ss->isStepSlide(s);
            float val = 0.5f;
            if (ss != nullptr)
            {
                if (editMode == 0) val = ss->getStepValue(s);
                else if (editMode == 1) val = ss->getStepVelocity(s);
                else val = ss->getStepProbability(s);
            }
            const float bh = (barArea.getHeight() - 10.0f) * juce::jlimit(0.08f, 1.0f, val);
            const juce::Rectangle<float> bar(barArea.getX() + 4.0f + static_cast<float>(s) * bw + 1.5f,
                                             barArea.getBottom() - 5.0f - bh, std::max(4.0f, bw - 3.0f), bh);
            const bool isCur = (s == curStep);
            g.setColour(active ? (isCur ? juce::Colours::white : (editMode == 0 ? melCol : (editMode == 1 ? MiMOLookAndFeel::crayonLilac : MiMOLookAndFeel::crayonCyan)))
                               : juce::Colour(0xFF232834));
            g.fillRoundedRectangle(bar, 2.5f);

            // Slide toggle pill directly under bar (y+139..151)
            const juce::Rectangle<float> slidePill(bar.getX(), box.getY() + 140.0f, bar.getWidth(), 11.0f);
            g.setColour(slide ? MiMOLookAndFeel::crayonCyan : juce::Colour(0xFF1D222D));
            g.fillRoundedRectangle(slidePill, 2.5f);
        }

        drawNodeKnobs(g, comp, node, melCol);
        return true;
    }

    if (isArpId(node.id))
    {
        auto* arp = findProc<dsp::ArpeggiatorNode>(comp, node.id);
        const int modeIdx = arp != nullptr ? arp->getModeIdx() : 0;
        const int divIdx = arp != nullptr ? arp->getDivisionIdx() : 3;
        const bool latch = arp != nullptr && arp->isLatchEnabled();
        const int curR = arp != nullptr ? arp->getCurrentRhythmStep() : 0;

        drawRhythmCardHeader(g, node, box, seed, melCol, "Arpeggiatore 2.0", true, true);
        if (isNodeSelected)
        {
            g.setColour(glow.withAlpha(0.55f));
            g.drawRoundedRectangle(box.expanded(1.5f), 10.0f, 2.0f);
        }

        // Row 1: [LATCH] + 6 modes (Up/Dn/UD/Cnv/Rnd/Chd)
        const juce::Rectangle<float> latchBtn(box.getX() + 12.0f, box.getY() + 34.0f, 54.0f, 18.0f);
        MiMOLookAndFeel::drawSketchBox(g, latchBtn, seed + 1, latch ? juce::Colour(0xFF34A853) : MiMOLookAndFeel::paperBg, latch ? 0.85f : 0.45f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(8.5f, juce::Font::bold));
        g.drawText("LATCH", latchBtn.toNearestInt(), juce::Justification::centred);

        static const char* kModes[6] = { "Up", "Dn", "UD", "Cnv", "Rnd", "Chd" };
        const float mw = (box.getRight() - latchBtn.getRight() - 18.0f) / 6.0f;
        for (int m = 0; m < 6; ++m)
        {
            const juce::Rectangle<float> mb(latchBtn.getRight() + 4.0f + static_cast<float>(m) * mw, box.getY() + 34.0f, mw - 2.0f, 18.0f);
            const bool sel = (m == modeIdx);
            MiMOLookAndFeel::drawSketchBox(g, mb, seed + 10 + m, sel ? melCol : MiMOLookAndFeel::paperBg, sel ? 0.82f : 0.42f);
            g.setColour(sel ? juce::Colours::black : MiMOLookAndFeel::fountainInk);
            g.drawText(kModes[m], mb.toNearestInt(), juce::Justification::centred);
        }

        // Row 2: 5 musical clock divisions + CLR
        static const char* kDivs[5] = { "1/4", "1/8", "8T", "1/16", "1/32" };
        const float dw = (box.getWidth() - 78.0f) / 5.0f;
        for (int d = 0; d < 5; ++d)
        {
            const juce::Rectangle<float> db(box.getX() + 12.0f + static_cast<float>(d) * dw, box.getY() + 56.0f, dw - 2.0f, 17.0f);
            const bool sel = (d == divIdx);
            MiMOLookAndFeel::drawSketchBox(g, db, seed + 20 + d, sel ? MiMOLookAndFeel::crayonLilac : MiMOLookAndFeel::paperBg, sel ? 0.80f : 0.42f);
            g.setColour(sel ? juce::Colours::black : MiMOLookAndFeel::fountainInk);
            g.drawText(kDivs[d], db.toNearestInt(), juce::Justification::centred);
        }
        const juce::Rectangle<float> clrBtn(box.getRight() - 60.0f, box.getY() + 56.0f, 48.0f, 17.0f);
        MiMOLookAndFeel::drawSketchBox(g, clrBtn, seed + 30, MiMOLookAndFeel::paperBg, 0.58f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.drawText("CLR", clrBtn.toNearestInt(), juce::Justification::centred);

        // Interactive 16-step Rhythm / Tie / Rest / Accent Lane (y+80..138)
        const juce::Rectangle<float> rLane(box.getX() + 12.0f, box.getY() + 80.0f, box.getWidth() - 24.0f, 58.0f);
        g.setColour(juce::Colour(0xFF0E1118));
        g.fillRoundedRectangle(rLane, 5.0f);
        const float rw = (rLane.getWidth() - 8.0f) / 16.0f;
        static const char* kRCode[4] = { "-", "o", "~", "!" };
        for (int s = 0; s < 16; ++s)
        {
            const int rType = arp != nullptr ? arp->getRhythmStep(s) : 1; // 0=Rest,1=Hit,2=Tie,3=Accent
            const juce::Rectangle<float> pad(rLane.getX() + 4.0f + static_cast<float>(s) * rw + 1.0f,
                                             rLane.getY() + 8.0f, rw - 2.0f, rLane.getHeight() - 16.0f);
            const juce::Colour col = (rType == 3) ? juce::Colour(0xFFFF7A18)
                                   : ((rType == 1) ? melCol
                                   : ((rType == 2) ? MiMOLookAndFeel::crayonCyan : juce::Colour(0xFF212632)));
            g.setColour(s == curR ? juce::Colours::white : col);
            g.fillRoundedRectangle(pad, 3.0f);
            g.setColour((rType == 0 && s != curR) ? MiMOLookAndFeel::inkMuted : juce::Colours::black);
            g.setFont(juce::Font(9.5f, juce::Font::bold));
            g.drawText(kRCode[rType], pad.toNearestInt(), juce::Justification::centred);
        }

        drawNodeKnobs(g, comp, node, melCol);
        return true;
    }

    return false;
}

bool RhythmSeqModuleUi::handleMelodicMouseDown(MainComponent& comp,
                                               CanvasNode& node,
                                               const juce::Point<float>& worldPt,
                                               const juce::MouseEvent& e)
{
    const juce::Rectangle<float> box(node.pos.x, node.pos.y, node.size.x, node.size.y);

    if (isPianoRollId(node.id))
    {
        if (handleRhythmHeaderClick(comp, node, box, worldPt, true))
            return true;

        auto* pr = findProc<dsp::PianoRollNode>(comp, node.id);
        const juce::Rectangle<float> octDec(box.getX() + 12.0f, box.getY() + 34.0f, 22.0f, 18.0f);
        const juce::Rectangle<float> octLbl(octDec.getRight() + 2.0f, box.getY() + 34.0f, 36.0f, 18.0f);
        const juce::Rectangle<float> octInc(octLbl.getRight() + 2.0f, box.getY() + 34.0f, 22.0f, 18.0f);
        const juce::Rectangle<float> foldBtn(octInc.getRight() + 6.0f, box.getY() + 34.0f, 58.0f, 18.0f);
        const juce::Rectangle<float> stampBtn(foldBtn.getRight() + 4.0f, box.getY() + 34.0f, 58.0f, 18.0f);
        const juce::Rectangle<float> clrBtn(stampBtn.getRight() + 4.0f, box.getY() + 34.0f, 38.0f, 18.0f);
        const juce::Rectangle<float> expBtn(box.getRight() - 40.0f, box.getY() + 34.0f, 28.0f, 18.0f);

        if (expBtn.contains(worldPt)) { comp.pianoRollDrawerNodeId = (comp.pianoRollDrawerNodeId == node.id) ? juce::String() : node.id; comp.repaint(); return true; }
        if (octDec.contains(worldPt) && pr != nullptr) { pr->setOctaveOffset(pr->getOctaveOffset() - 1); node.seqOctaveOffset = pr->getOctaveOffset(); comp.repaint(); return true; }
        if (octInc.contains(worldPt) && pr != nullptr) { pr->setOctaveOffset(pr->getOctaveOffset() + 1); node.seqOctaveOffset = pr->getOctaveOffset(); comp.repaint(); return true; }
        if (foldBtn.contains(worldPt)) { node.pianoScaleFold = !node.pianoScaleFold; if (pr != nullptr) pr->setScaleLock(node.pianoScaleFold); comp.repaint(); return true; }
        if (stampBtn.contains(worldPt)) { node.pianoChordStamp = (node.pianoChordStamp == 0) ? 1 : 0; comp.repaint(); return true; }
        if (clrBtn.contains(worldPt) && pr != nullptr) { pr->clearAllNotes(); comp.pushUndoSnapshot(); comp.repaint(); return true; }

        const juce::Rectangle<float> kbBox(box.getX() + 10.0f, box.getY() + 58.0f, 32.0f, 144.0f);
        if (kbBox.contains(worldPt) && pr != nullptr)
        {
            const int row = juce::jlimit(0, 11, static_cast<int>((worldPt.y - kbBox.getY()) / (kbBox.getHeight() / 12.0f)));
            pr->auditionNote(11 - row);
            comp.repaint();
            return true;
        }

        const int stepCount = juce::jlimit(1, 64, pr != nullptr ? pr->getSteps() : 16);
        const juce::Rectangle<float> gridBox(box.getX() + 44.0f, box.getY() + 58.0f, box.getWidth() - 90.0f, 144.0f);
        if (gridBox.contains(worldPt) && pr != nullptr)
        {
            const int row = juce::jlimit(0, 11, static_cast<int>((worldPt.y - gridBox.getY()) / (gridBox.getHeight() / 12.0f)));
            const int noteIdx = 11 - row;
            const int s = juce::jlimit(0, stepCount - 1, static_cast<int>((worldPt.x - gridBox.getX()) / (gridBox.getWidth() / static_cast<float>(stepCount))));
            if (e.mods.isRightButtonDown())
            {
                pr->setNoteActive(noteIdx, s, false);
            }
            else if (node.pianoChordStamp != 0)
            {
                const bool on = !pr->isNoteActive(noteIdx, s);
                pr->setNoteActive(noteIdx, s, on);
                pr->setNoteActive((noteIdx + 4) % 12, s, on);
                pr->setNoteActive((noteIdx + 7) % 12, s, on);
            }
            else
            {
                pr->toggleNote(noteIdx, s);
                node.seqSelectedTrack = noteIdx; // remembers row while dragging length
            }
            comp.dragMode = DragMode::InteractModule;
            comp.draggedNodeId = node.id;
            comp.repaint(); return true;
        }

        const juce::Rectangle<float> velRect(gridBox.getX(), box.getY() + 208.0f, gridBox.getWidth(), 56.0f);
        if (velRect.contains(worldPt) && pr != nullptr)
        {
            const int s = juce::jlimit(0, stepCount - 1, static_cast<int>((worldPt.x - velRect.getX()) / (velRect.getWidth() / static_cast<float>(stepCount))));
            pr->setStepVelocity(s, juce::jlimit(0.15f, 1.0f, (velRect.getBottom() - worldPt.y) / velRect.getHeight()));
            comp.dragMode = DragMode::InteractModule;
            comp.draggedNodeId = node.id;
            comp.repaint(); return true;
        }
        return false;
    }

    if (isStepSeqId(node.id))
    {
        if (handleRhythmHeaderClick(comp, node, box, worldPt, true))
            return true;

        auto* ss = findProc<dsp::StepSequencerNode>(comp, node.id);
        const juce::Rectangle<float> playBtn(box.getX() + 12.0f, box.getY() + 34.0f, 44.0f, 18.0f);
        const juce::Rectangle<float> dirBtn(playBtn.getRight() + 4.0f, box.getY() + 34.0f, 44.0f, 18.0f);
        const juce::Rectangle<float> modeBtn(dirBtn.getRight() + 4.0f, box.getY() + 34.0f, 54.0f, 18.0f);
        const juce::Rectangle<float> quantBtn(modeBtn.getRight() + 4.0f, box.getY() + 34.0f, 56.0f, 18.0f);
        const juce::Rectangle<float> mutBtn(quantBtn.getRight() + 4.0f, box.getY() + 34.0f, 64.0f, 18.0f);
        const juce::Rectangle<float> clrBtn(mutBtn.getRight() + 4.0f, box.getY() + 34.0f, 40.0f, 18.0f);

        if (playBtn.contains(worldPt) && ss != nullptr) { ss->setPlaying(!ss->isPlaying()); comp.repaint(); return true; }
        if (dirBtn.contains(worldPt) && ss != nullptr)  { ss->setDirectionMode((ss->getDirectionMode() + 1) % 4); comp.repaint(); return true; }
        if (modeBtn.contains(worldPt)) { node.seqViewMode = (node.seqViewMode + 1) % 3; comp.repaint(); return true; }
        if (quantBtn.contains(worldPt) && ss != nullptr) { ss->setQuantizeToChord(!ss->isQuantizeToChord()); comp.repaint(); return true; }
        if (mutBtn.contains(worldPt) && ss != nullptr)   { ss->mutatePattern(0.15f); comp.pushUndoSnapshot(); comp.repaint(); return true; }
        if (clrBtn.contains(worldPt) && ss != nullptr)
        {
            for (int s = 0; s < 64; ++s) ss->setStepValue(s, 0.5f, false);
            comp.pushUndoSnapshot(); comp.repaint(); return true;
        }

        const int numSteps = juce::jlimit(1, 64, ss != nullptr ? ss->getStepCount() : 8);
        const juce::Rectangle<float> barArea(box.getX() + 14.0f, box.getY() + 58.0f, box.getWidth() - 28.0f, 78.0f);
        const float bw = (barArea.getWidth() - 8.0f) / static_cast<float>(numSteps);
        if (barArea.contains(worldPt) && ss != nullptr)
        {
            const int s = juce::jlimit(0, numSteps - 1, static_cast<int>((worldPt.x - (barArea.getX() + 4.0f)) / bw));
            const float norm = juce::jlimit(0.05f, 1.0f, (barArea.getBottom() - worldPt.y) / barArea.getHeight());
            const int em = juce::jlimit(0, 2, node.seqViewMode);
            if (e.mods.isRightButtonDown())
                ss->setStepValue(s, ss->getStepValue(s), !ss->isStepActive(s));
            else if (em == 0) ss->setStepValue(s, norm, true);
            else if (em == 1) ss->setStepVelocity(s, norm);
            else ss->setStepProbability(s, norm);
            comp.dragMode = DragMode::InteractModule;
            comp.draggedNodeId = node.id;
            comp.repaint(); return true;
        }

        if (worldPt.y >= box.getY() + 139.0f && worldPt.y <= box.getY() + 153.0f && ss != nullptr
            && worldPt.x >= barArea.getX() && worldPt.x <= barArea.getRight())
        {
            const int s = juce::jlimit(0, numSteps - 1, static_cast<int>((worldPt.x - (barArea.getX() + 4.0f)) / bw));
            ss->setStepSlide(s, !ss->isStepSlide(s));
            comp.pushUndoSnapshot(); comp.repaint(); return true;
        }
        return false;
    }

    if (isArpId(node.id))
    {
        if (handleRhythmHeaderClick(comp, node, box, worldPt, true))
            return true;

        auto* arp = findProc<dsp::ArpeggiatorNode>(comp, node.id);
        if (arp == nullptr) return false;

        const juce::Rectangle<float> latchBtn(box.getX() + 12.0f, box.getY() + 34.0f, 54.0f, 18.0f);
        if (latchBtn.contains(worldPt)) { arp->setLatchEnabled(!arp->isLatchEnabled()); comp.repaint(); return true; }

        const float mw = (box.getRight() - latchBtn.getRight() - 18.0f) / 6.0f;
        for (int m = 0; m < 6; ++m)
        {
            const juce::Rectangle<float> mb(latchBtn.getRight() + 4.0f + static_cast<float>(m) * mw, box.getY() + 34.0f, mw - 2.0f, 18.0f);
            if (mb.contains(worldPt))
            {
                arp->setModeIdx(m);
                for (auto& p : node.directParams) if (p.key == "mode") p.value = static_cast<float>(m);
                comp.pushUndoSnapshot(); comp.repaint(); return true;
            }
        }

        const float dw = (box.getWidth() - 78.0f) / 5.0f;
        for (int d = 0; d < 5; ++d)
        {
            const juce::Rectangle<float> db(box.getX() + 12.0f + static_cast<float>(d) * dw, box.getY() + 56.0f, dw - 2.0f, 17.0f);
            if (db.contains(worldPt)) { arp->setDivisionIdx(d); comp.pushUndoSnapshot(); comp.repaint(); return true; }
        }

        const juce::Rectangle<float> clrBtn(box.getRight() - 60.0f, box.getY() + 56.0f, 48.0f, 17.0f);
        if (clrBtn.contains(worldPt)) { arp->clearLatch(); comp.repaint(); return true; }

        const juce::Rectangle<float> rLane(box.getX() + 12.0f, box.getY() + 80.0f, box.getWidth() - 24.0f, 58.0f);
        if (rLane.contains(worldPt))
        {
            const int s = juce::jlimit(0, 15, static_cast<int>((worldPt.x - (rLane.getX() + 4.0f)) / ((rLane.getWidth() - 8.0f) / 16.0f)));
            static constexpr int kCycle[4] = { 1, 3, 2, 0 }; // Rest(0)->Hit(1)->Accent(3)->Tie(2)->Rest(0)
            const int cur = arp->getRhythmStep(s);
            arp->setRhythmStep(s, kCycle[juce::jlimit(0, 3, cur)]);
            comp.pushUndoSnapshot(); comp.repaint(); return true;
        }
    }

    return false;
}

bool RhythmSeqModuleUi::handleMelodicMouseDrag(MainComponent& comp,
                                               CanvasNode& node,
                                               const juce::Point<float>& worldPt,
                                               const juce::MouseEvent& e)
{
    const juce::Rectangle<float> box(node.pos.x, node.pos.y, node.size.x, node.size.y);

    if (isPianoRollId(node.id))
    {
        auto* pr = findProc<dsp::PianoRollNode>(comp, node.id);
        if (pr == nullptr) return false;
        const int stepCount = juce::jlimit(1, 64, pr->getSteps());
        const juce::Rectangle<float> gridBox(box.getX() + 44.0f, box.getY() + 58.0f, box.getWidth() - 90.0f, 144.0f);
        const juce::Rectangle<float> velRect(gridBox.getX(), box.getY() + 208.0f, gridBox.getWidth(), 56.0f);

        if (worldPt.y >= velRect.getY() - 4.0f)
        {
            const int s = juce::jlimit(0, stepCount - 1, static_cast<int>((worldPt.x - velRect.getX()) / (velRect.getWidth() / static_cast<float>(stepCount))));
            pr->setStepVelocity(s, juce::jlimit(0.15f, 1.0f, (velRect.getBottom() - worldPt.y) / velRect.getHeight()));
            return true;
        }
        if (gridBox.contains(worldPt))
        {
            const int row = juce::jlimit(0, 11, static_cast<int>((worldPt.y - gridBox.getY()) / (gridBox.getHeight() / 12.0f)));
            const int s = juce::jlimit(0, stepCount - 1, static_cast<int>((worldPt.x - gridBox.getX()) / (gridBox.getWidth() / static_cast<float>(stepCount))));
            pr->setNoteActive(11 - row, s, !e.mods.isRightButtonDown());
            return true;
        }
    }

    if (isStepSeqId(node.id))
    {
        auto* ss = findProc<dsp::StepSequencerNode>(comp, node.id);
        if (ss == nullptr) return false;
        const int numSteps = juce::jlimit(1, 64, ss->getStepCount());
        const juce::Rectangle<float> barArea(box.getX() + 14.0f, box.getY() + 58.0f, box.getWidth() - 28.0f, 78.0f);
        const float bw = (barArea.getWidth() - 8.0f) / static_cast<float>(numSteps);
        const int s = juce::jlimit(0, numSteps - 1, static_cast<int>((worldPt.x - (barArea.getX() + 4.0f)) / bw));
        const float norm = juce::jlimit(0.05f, 1.0f, (barArea.getBottom() - worldPt.y) / barArea.getHeight());
        const int em = juce::jlimit(0, 2, node.seqViewMode);
        if (em == 0) ss->setStepValue(s, norm, true);
        else if (em == 1) ss->setStepVelocity(s, norm);
        else ss->setStepProbability(s, norm);
        return true;
    }

    return false;
}

} // namespace mimo
