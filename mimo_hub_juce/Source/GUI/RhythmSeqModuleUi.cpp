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

namespace
{
void drawCardHeader(juce::Graphics& g, const CanvasNode& node, const juce::Rectangle<float>& box,
                    int seed, juce::Colour accent, bool isNodeSelected, juce::Colour glow,
                    const juce::String& subtitleText)
{
    MiMOLookAndFeel::drawNeutralFamilyCard(g, box, seed, ModuleFamily::TempoBuddy, accent,
                                           node.isBypassed, isNodeSelected, glow);
    CanvasRenderer::drawMuteLed(g, box.getX() + 15.0f, box.getY() + 17.0f, node.isBypassed, seed);

    juce::Rectangle<float> closeBtn(box.getRight() - 24.0f, box.getY() + 8.0f, 17.0f, 17.0f);
    MiMOLookAndFeel::drawSketchBox(g, closeBtn, seed + 99, MiMOLookAndFeel::crayonCherry, 0.45f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(10.0f, juce::Font::bold));
    g.drawText("X", closeBtn.toNearestInt(), juce::Justification::centred);

    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(13.5f, juce::Font::bold));
    g.drawText(node.label, static_cast<int>(box.getX() + 26), static_cast<int>(box.getY() + 7),
               static_cast<int>(box.getWidth() - 62), 18, juce::Justification::centredLeft, true);

    g.setColour(MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font(9.5f, juce::Font::plain));
    g.drawText(subtitleText, static_cast<int>(box.getX() + 26), static_cast<int>(box.getY() + 23),
               static_cast<int>(box.getWidth() - 62), 13, juce::Justification::centredLeft, true);
}

juce::String midiNoteToName(int midi)
{
    static const char* kNotes[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const int n = juce::jlimit(0, 127, midi);
    return juce::String(kNotes[n % 12]) + juce::String((n / 12) - 1);
}
} // namespace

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

bool RhythmSeqModuleUi::isHandledId(const juce::String& id) noexcept
{
    return isDrumGridId(id) || isCircleSeqId(id) || isStepSeqId(id) || isPianoRollId(id)
        || isArpId(id) || isGridsId(id) || isMarblesId(id) || isStochasId(id)
        || isParsimoniousId(id) || isEuclideanId(id) || isTrigRouterId(id);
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

    if (paintGenerativeIfHandled(g, comp, node, box, seed, isNodeSelected, glow))
        return true;

    const juce::Colour seqCol(0xFFD97706);

    if (isDrumGridId(node.id))
    {
        auto* ds = findProc<dsp::DrumGridSequencerNode>(comp, node.id);
        const int curGlobal = ds != nullptr ? ds->getCurrentStep() : 0;
        static const char* kModes[3] = { "PAT", "VEL", "PROB" };
        const int mode = juce::jlimit(0, 2, node.seqViewMode);

        drawCardHeader(g, node, box, seed, seqCol, isNodeSelected, glow,
                       "Poliritmia 4 tracce • Modo: " + juce::String(kModes[mode]));

        const juce::Rectangle<float> modeBtn(box.getX() + 14.0f, box.getY() + 42.0f, 68.0f, 19.0f);
        const juce::Rectangle<float> eucBtn(modeBtn.getRight() + 5.0f, box.getY() + 42.0f, 82.0f, 19.0f);
        const juce::Rectangle<float> clrBtn(eucBtn.getRight() + 5.0f, box.getY() + 42.0f, 52.0f, 19.0f);

        MiMOLookAndFeel::drawSketchBox(g, modeBtn, seed + 10, seqCol, 0.35f);
        MiMOLookAndFeel::drawSketchBox(g, eucBtn, seed + 11, MiMOLookAndFeel::crayonLilac, 0.35f);
        MiMOLookAndFeel::drawSketchBox(g, clrBtn, seed + 12, MiMOLookAndFeel::paperBg, 0.72f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(9.0f, juce::Font::bold));
        g.drawText(juce::String("Vista: ") + kModes[mode], modeBtn.toNearestInt(), juce::Justification::centred);
        g.drawText("Euclid +", eucBtn.toNearestInt(), juce::Justification::centred);
        g.drawText("Clear", clrBtn.toNearestInt(), juce::Justification::centred);

        static const char* kTrkNames[4] = { "BD", "SD", "CP", "HH" };
        static const juce::Colour kTrkCols[4] = {
            juce::Colour(0xFFE11D48), juce::Colour(0xFFF59E0B),
            juce::Colour(0xFF8B5CF6), juce::Colour(0xFF06B6D4)
        };

        const float gridTop = box.getY() + 67.0f;
        const float rowH = 34.0f;
        const float ctrlW = 68.0f;
        const float gridX = box.getX() + 14.0f + ctrlW + 4.0f;
        const float gridW = box.getWidth() - 28.0f - ctrlW - 4.0f;

        for (int t = 0; t < 4; ++t)
        {
            const float ry = gridTop + static_cast<float>(t) * rowH;
            const int tSteps = ds != nullptr ? ds->getTrackSteps(t) : 16;
            const int tCur = ds != nullptr ? ds->getTrackCurrentStep(t) : (curGlobal % std::max(1, tSteps));
            const bool isMuted = ds != nullptr && ds->isTrackMuted(t);
            const bool isSolo = ds != nullptr && ds->isTrackSolo(t);

            // Track label + M/S + step count pill
            const juce::Rectangle<float> lblR(box.getX() + 14.0f, ry + 2.0f, 22.0f, 14.0f);
            const juce::Rectangle<float> mBtn(box.getX() + 38.0f, ry + 2.0f, 14.0f, 14.0f);
            const juce::Rectangle<float> sBtn(box.getX() + 54.0f, ry + 2.0f, 14.0f, 14.0f);
            const juce::Rectangle<float> lenBtn(box.getX() + 14.0f, ry + 17.0f, 54.0f, 13.0f);

            g.setColour(kTrkCols[t]);
            g.setFont(juce::Font(9.5f, juce::Font::bold));
            g.drawText(kTrkNames[t], lblR.toNearestInt(), juce::Justification::centredLeft);

            MiMOLookAndFeel::drawSketchBox(g, mBtn, seed + 20 + t, isMuted ? MiMOLookAndFeel::crayonCherry : MiMOLookAndFeel::paperBg, isMuted ? 0.65f : 0.7f);
            MiMOLookAndFeel::drawSketchBox(g, sBtn, seed + 30 + t, isSolo ? MiMOLookAndFeel::crayonOchre : MiMOLookAndFeel::paperBg, isSolo ? 0.65f : 0.7f);
            MiMOLookAndFeel::drawSketchBox(g, lenBtn, seed + 40 + t, MiMOLookAndFeel::paperBg, 0.65f);
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(7.8f, juce::Font::bold));
            g.drawText("M", mBtn.toNearestInt(), juce::Justification::centred);
            g.drawText("S", sBtn.toNearestInt(), juce::Justification::centred);
            g.drawText(juce::String(tSteps) + " st", lenBtn.toNearestInt(), juce::Justification::centred);

            const int visCols = juce::jlimit(1, 32, tSteps);
            const float cellW = gridW / static_cast<float>(visCols);
            for (int s = 0; s < visCols; ++s)
            {
                const juce::Rectangle<float> cell(gridX + static_cast<float>(s) * cellW + 1.0f,
                                                  ry + 2.0f, std::max(3.0f, cellW - 2.0f), rowH - 5.0f);
                const bool active = ds != nullptr && ds->isStepActive(t, s);
                const bool isHead = (s == tCur);
                const float val = (mode == 1 && ds != nullptr) ? ds->getStepVelocity(t, s)
                                : ((mode == 2 && ds != nullptr) ? ds->getStepProbability(t, s) : 1.0f);

                g.setColour(isHead ? juce::Colour(0xFF262A36) : juce::Colour(0xFF141720));
                g.fillRoundedRectangle(cell, 2.5f);
                if (active)
                {
                    const float fillH = cell.getHeight() * juce::jlimit(0.18f, 1.0f, val);
                    const juce::Rectangle<float> fillR(cell.getX(), cell.getBottom() - fillH, cell.getWidth(), fillH);
                    g.setColour(kTrkCols[t].withAlpha(isMuted ? 0.30f : (isHead ? 1.0f : 0.82f)));
                    g.fillRoundedRectangle(fillR, 2.5f);
                }
                if (isHead)
                {
                    g.setColour(juce::Colours::white.withAlpha(0.75f));
                    g.drawRoundedRectangle(cell, 2.5f, 1.1f);
                }
            }
        }
        return true;
    }

    if (isCircleSeqId(node.id))
    {
        auto* cs = findProc<dsp::CircleSequencerNode>(comp, node.id);
        const float angle = cs != nullptr ? cs->getScanAngle() : 0.0f;
        const int dir = cs != nullptr ? cs->getDirectionMode() : 0;
        static const char* kDirNames[3] = { "CW", "CCW", "PEND" };

        drawCardHeader(g, node, box, seed, seqCol, isNodeSelected, glow,
                       "4 Anelli Poliritmici • " + juce::String(kDirNames[dir]));

        const juce::Rectangle<float> dirBtn(box.getX() + 14.0f, box.getY() + 42.0f, 64.0f, 19.0f);
        const juce::Rectangle<float> eucBtn(dirBtn.getRight() + 5.0f, box.getY() + 42.0f, 84.0f, 19.0f);
        const juce::Rectangle<float> ringBtn(eucBtn.getRight() + 5.0f, box.getY() + 42.0f, 70.0f, 19.0f);

        const int selRing = juce::jlimit(0, 3, node.seqSelectedTrack);
        MiMOLookAndFeel::drawSketchBox(g, dirBtn, seed + 10, seqCol, 0.35f);
        MiMOLookAndFeel::drawSketchBox(g, eucBtn, seed + 11, MiMOLookAndFeel::crayonLilac, 0.35f);
        MiMOLookAndFeel::drawSketchBox(g, ringBtn, seed + 12, MiMOLookAndFeel::paperBg, 0.72f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(9.0f, juce::Font::bold));
        g.drawText(kDirNames[dir], dirBtn.toNearestInt(), juce::Justification::centred);
        g.drawText("Euclid R" + juce::String(selRing + 1), eucBtn.toNearestInt(), juce::Justification::centred);
        g.drawText("Anello " + juce::String(selRing + 1) + " >", ringBtn.toNearestInt(), juce::Justification::centred);

        const juce::Rectangle<float> dialBox(box.getX() + 14.0f, box.getY() + 66.0f, box.getWidth() - 28.0f, box.getHeight() - 80.0f);
        g.setColour(juce::Colour(0xFF0E1118));
        g.fillRoundedRectangle(dialBox, 8.0f);

        const float cx = dialBox.getCentreX();
        const float cy = dialBox.getCentreY();
        const float maxR = std::min(dialBox.getWidth(), dialBox.getHeight()) * 0.44f;
        static const juce::Colour kRingCols[4] = {
            juce::Colour(0xFFE11D48), juce::Colour(0xFFF59E0B),
            juce::Colour(0xFF10B981), juce::Colour(0xFF38BDF8)
        };

        const float sweepA = angle * 6.2831853f - 1.5707963f;
        g.setColour(juce::Colours::white.withAlpha(0.35f));
        g.drawLine(cx, cy, cx + std::cos(sweepA) * (maxR + 6.0f), cy + std::sin(sweepA) * (maxR + 6.0f), 1.6f);

        for (int r = 0; r < 4; ++r)
        {
            const float rad = maxR * (0.34f + static_cast<float>(r) * 0.21f);
            g.setColour(kRingCols[r].withAlpha(r == selRing ? 0.65f : 0.25f));
            g.drawEllipse(cx - rad, cy - rad, rad * 2.0f, rad * 2.0f, r == selRing ? 1.8f : 1.0f);

            const int steps = cs != nullptr ? cs->getRingSteps(r) : 8;
            for (int s = 0; s < steps; ++s)
            {
                const float a = (static_cast<float>(s) / static_cast<float>(steps)) * 6.2831853f - 1.5707963f;
                const float px = cx + std::cos(a) * rad;
                const float py = cy + std::sin(a) * rad;
                const bool active = cs != nullptr && cs->isStepActive(r, s);
                const float dotR = active ? 4.4f : 2.3f;
                g.setColour(active ? kRingCols[r] : juce::Colour(0xFF475569));
                g.fillEllipse(px - dotR, py - dotR, dotR * 2.0f, dotR * 2.0f);
            }
        }
        return true;
    }

    if (isStepSeqId(node.id))
    {
        auto* sq = findProc<dsp::StepSequencerNode>(comp, node.id);
        const int curStep = sq != nullptr ? sq->getCurrentStep() : 0;
        const int steps = sq != nullptr ? juce::jlimit(1, 32, sq->getStepCount()) : 8;
        const int dir = sq != nullptr ? sq->getDirectionMode() : 0;
        const int mode = juce::jlimit(0, 2, node.seqViewMode);
        static const char* kDirs[4] = { "FWD", "REV", "PING", "RND" };
        static const char* kModes[3] = { "PITCH", "PROB", "VEL" };

        drawCardHeader(g, node, box, seed, seqCol, isNodeSelected, glow,
                       juce::String(steps) + " Step • " + kDirs[dir] + " • " + kModes[mode]);

        const juce::Rectangle<float> dirBtn(box.getX() + 14.0f, box.getY() + 42.0f, 64.0f, 19.0f);
        const juce::Rectangle<float> modeBtn(dirBtn.getRight() + 5.0f, box.getY() + 42.0f, 82.0f, 19.0f);
        const juce::Rectangle<float> stBtn(modeBtn.getRight() + 5.0f, box.getY() + 42.0f, 64.0f, 19.0f);

        MiMOLookAndFeel::drawSketchBox(g, dirBtn, seed + 10, seqCol, 0.35f);
        MiMOLookAndFeel::drawSketchBox(g, modeBtn, seed + 11, MiMOLookAndFeel::crayonLilac, 0.35f);
        MiMOLookAndFeel::drawSketchBox(g, stBtn, seed + 12, MiMOLookAndFeel::paperBg, 0.72f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(9.0f, juce::Font::bold));
        g.drawText(kDirs[dir], dirBtn.toNearestInt(), juce::Justification::centred);
        g.drawText(juce::String("Modo: ") + kModes[mode], modeBtn.toNearestInt(), juce::Justification::centred);
        g.drawText(juce::String(steps) + " Step", stBtn.toNearestInt(), juce::Justification::centred);

        const juce::Rectangle<float> barArea(box.getX() + 14.0f, box.getY() + 66.0f, box.getWidth() - 28.0f, 80.0f);
        g.setColour(juce::Colour(0xFF0E1118));
        g.fillRoundedRectangle(barArea, 6.0f);

        const float bw = barArea.getWidth() / static_cast<float>(steps);
        for (int s = 0; s < steps; ++s)
        {
            const float val = (mode == 1 && sq != nullptr) ? sq->getStepProbability(s)
                            : ((mode == 2 && sq != nullptr) ? sq->getStepVelocity(s)
                            : (sq != nullptr ? sq->getStepValue(s) : 0.5f));
            const bool active = sq == nullptr || sq->isStepActive(s);
            const bool isHead = (s == curStep);
            const juce::Rectangle<float> colR(barArea.getX() + static_cast<float>(s) * bw + 1.5f,
                                              barArea.getY() + 3.0f, std::max(3.0f, bw - 3.0f), barArea.getHeight() - 6.0f);
            const float bh = colR.getHeight() * juce::jlimit(0.08f, 1.0f, val);
            g.setColour(isHead ? seqCol.withAlpha(0.22f) : juce::Colours::transparentBlack);
            g.fillRect(colR);
            g.setColour(active ? (isHead ? juce::Colours::white : seqCol) : juce::Colour(0xFF334155));
            g.fillRoundedRectangle(colR.getX(), colR.getBottom() - bh, colR.getWidth(), bh, 2.0f);
        }

        for (const auto& kh : comp.collectCanvasKnobs())
        {
            if (kh.nodeId != node.id) continue;
            for (const auto& p : node.directParams)
            {
                if (p.key != kh.paramKey) continue;
                MiMOLookAndFeel::drawCrayonKnob(g, kh.worldBounds, p.getNormalized(), seqCol,
                                                p.label, p.getFormattedValue(), (node.id + p.key).hashCode());
                break;
            }
        }
        return true;
    }

    if (isPianoRollId(node.id))
    {
        auto* pr = findProc<dsp::PianoRollNode>(comp, node.id);
        const int curStep = pr != nullptr ? pr->getCurrentStep() : 0;
        const int steps = pr != nullptr ? juce::jlimit(1, 32, pr->getSteps()) : 16;
        const int chordRoot = pr != nullptr ? pr->getChordRoot() : 0;
        const int chordType = pr != nullptr ? pr->getChordType() : 0;

        drawCardHeader(g, node, box, seed, seqCol, isNodeSelected, glow,
                       "Piano Roll " + juce::String(steps) + " Step • Sync Accordo");

        const juce::Rectangle<float> rollBox(box.getX() + 14.0f, box.getY() + 44.0f, box.getWidth() - 28.0f, box.getHeight() - 58.0f);
        g.setColour(juce::Colour(0xFF0E1118));
        g.fillRoundedRectangle(rollBox, 6.0f);

        static constexpr int kChordMask[8] = {
            (1<<0)|(1<<4)|(1<<7),          // Maj
            (1<<0)|(1<<3)|(1<<7),          // Min
            (1<<0)|(1<<4)|(1<<7)|(1<<10),  // 7
            (1<<0)|(1<<4)|(1<<7)|(1<<11),  // Maj7
            (1<<0)|(1<<3)|(1<<7)|(1<<10),  // Min7
            (1<<0)|(1<<5)|(1<<7),          // Sus4
            (1<<0)|(1<<3)|(1<<6),          // Dim
            (1<<0)|(1<<4)|(1<<8)           // Aug
        };
        const int mask = kChordMask[juce::jlimit(0, 7, chordType)];
        const float rh = rollBox.getHeight() / 12.0f;
        const float cw = rollBox.getWidth() / static_cast<float>(steps);

        for (int row = 0; row < 12; ++row)
        {
            const int noteIdx = 11 - row;
            const int rel = ((noteIdx - chordRoot) % 12 + 12) % 12;
            const bool inChord = ((mask >> rel) & 1) != 0;
            const float ry = rollBox.getY() + static_cast<float>(row) * rh;
            if (inChord)
            {
                g.setColour(juce::Colour(0xFF34A853).withAlpha(0.10f));
                g.fillRect(rollBox.getX(), ry, rollBox.getWidth(), rh);
            }
            for (int s = 0; s < steps; ++s)
            {
                const bool on = pr != nullptr && pr->isNoteActive(noteIdx, s);
                const bool isHead = (s == curStep);
                if (isHead)
                {
                    g.setColour(juce::Colours::white.withAlpha(0.06f));
                    g.fillRect(rollBox.getX() + static_cast<float>(s) * cw, ry, cw, rh);
                }
                if (on)
                {
                    g.setColour(isHead ? juce::Colours::white : seqCol);
                    g.fillRoundedRectangle(rollBox.getX() + static_cast<float>(s) * cw + 1.0f,
                                           ry + 1.0f, std::max(3.0f, cw - 2.0f), std::max(3.0f, rh - 2.0f), 2.0f);
                }
            }
        }
        return true;
    }

    if (isArpId(node.id))
    {
        auto* arp = findProc<dsp::ArpeggiatorNode>(comp, node.id);
        const int curMidi = arp != nullptr ? arp->getCurrentMidiNote() : 60;
        const int modeIdx = juce::jlimit(0, 3, juce::roundToInt(node.directParams.size() > 1 ? node.directParams[1].value : 0.0f));
        static const char* kModes[4] = { "Up", "Down", "Up/Down", "Random" };

        drawCardHeader(g, node, box, seed, seqCol, isNodeSelected, glow,
                       "Arpeggiatore • Nota: " + midiNoteToName(curMidi));

        const juce::Rectangle<float> modeBtn(box.getX() + 14.0f, box.getY() + 44.0f, 130.0f, 22.0f);
        const juce::Rectangle<float> noteBadge(modeBtn.getRight() + 8.0f, box.getY() + 44.0f, box.getWidth() - 166.0f, 22.0f);
        MiMOLookAndFeel::drawSketchBox(g, modeBtn, seed + 15, seqCol, 0.35f);
        MiMOLookAndFeel::drawSketchBox(g, noteBadge, seed + 16, MiMOLookAndFeel::paperBg, 0.72f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(9.5f, juce::Font::bold));
        g.drawText("Modo: " + juce::String(kModes[modeIdx]) + " >", modeBtn.toNearestInt(), juce::Justification::centred);
        g.drawText("OUT: " + midiNoteToName(curMidi), noteBadge.toNearestInt(), juce::Justification::centred);

        for (const auto& kh : comp.collectCanvasKnobs())
        {
            if (kh.nodeId != node.id) continue;
            for (const auto& p : node.directParams)
            {
                if (p.key != kh.paramKey) continue;
                MiMOLookAndFeel::drawCrayonKnob(g, kh.worldBounds, p.getNormalized(), seqCol,
                                                p.label, p.getFormattedValue(), (node.id + p.key).hashCode());
                break;
            }
        }
        return true;
    }

    if (isEuclideanId(node.id))
    {
        auto* euc = findProc<dsp::EuclideanTriggerNode>(comp, node.id);
        const int k = euc != nullptr ? euc->getPulses() : 5;
        const int n = euc != nullptr ? euc->getSteps() : 16;
        const int r = euc != nullptr ? euc->getRotation() : 0;
        const int cur = euc != nullptr ? euc->getCurrentStep() : 0;

        drawCardHeader(g, node, box, seed, seqCol, isNodeSelected, glow,
                       "Euclideo E(" + juce::String(k) + ", " + juce::String(n) + ", rot " + juce::String(r) + ")");

        const juce::Rectangle<float> preBtn(box.getX() + 14.0f, box.getY() + 42.0f, box.getWidth() - 28.0f, 20.0f);
        MiMOLookAndFeel::drawSketchBox(g, preBtn, seed + 15, seqCol, 0.35f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(9.5f, juce::Font::bold));
        g.drawText("Preset Ritmico Euclideo  v", preBtn.toNearestInt(), juce::Justification::centred);

        const juce::Rectangle<float> strip(box.getX() + 14.0f, box.getY() + 67.0f, box.getWidth() - 28.0f, 34.0f);
        g.setColour(juce::Colour(0xFF0E1118));
        g.fillRoundedRectangle(strip, 5.0f);
        const float sw = (strip.getWidth() - 8.0f) / static_cast<float>(std::max(1, n));
        for (int s = 0; s < n; ++s)
        {
            const bool hit = euc == nullptr || euc->isStepHit(s);
            const bool isHead = (s == cur);
            const juce::Rectangle<float> cell(strip.getX() + 4.0f + static_cast<float>(s) * sw + 1.0f,
                                              strip.getY() + 5.0f, std::max(3.0f, sw - 2.0f), strip.getHeight() - 10.0f);
            g.setColour(hit ? (isHead ? juce::Colours::white : juce::Colour(0xFFFF7A18))
                            : (isHead ? juce::Colour(0xFF475569) : juce::Colour(0xFF1E293B)));
            g.fillRoundedRectangle(cell, 2.5f);
        }

        for (const auto& kh : comp.collectCanvasKnobs())
        {
            if (kh.nodeId != node.id) continue;
            for (const auto& p : node.directParams)
            {
                if (p.key != kh.paramKey) continue;
                MiMOLookAndFeel::drawCrayonKnob(g, kh.worldBounds, p.getNormalized(), seqCol,
                                                p.label, p.getFormattedValue(), (node.id + p.key).hashCode());
                break;
            }
        }
        return true;
    }

    if (isTrigRouterId(node.id))
    {
        auto* tr = findProc<dsp::TriggerRouterNode>(comp, node.id);
        const int mode = tr != nullptr ? tr->getMode() : 0;
        const int lastOut = tr != nullptr ? tr->getLastOutput() : 0;
        static const char* kModes[3] = { "Round-Robin", "Random", "Divider" };

        drawCardHeader(g, node, box, seed, seqCol, isNodeSelected, glow,
                       "Smistatore Trigger • " + juce::String(kModes[mode]));

        const juce::Rectangle<float> modeBtn(box.getX() + 14.0f, box.getY() + 44.0f, box.getWidth() - 28.0f, 22.0f);
        MiMOLookAndFeel::drawSketchBox(g, modeBtn, seed + 15, seqCol, 0.35f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(9.5f, juce::Font::bold));
        g.drawText("Modo: " + juce::String(kModes[mode]) + " >", modeBtn.toNearestInt(), juce::Justification::centred);

        const juce::Rectangle<float> ledBox(box.getX() + 14.0f, box.getY() + 72.0f, box.getWidth() - 28.0f, 32.0f);
        g.setColour(juce::Colour(0xFF0E1118));
        g.fillRoundedRectangle(ledBox, 5.0f);
        const float lw = ledBox.getWidth() / 4.0f;
        for (int o = 0; o < 4; ++o)
        {
            const bool active = (o == lastOut);
            const juce::Rectangle<float> r(ledBox.getX() + static_cast<float>(o) * lw + 4.0f, ledBox.getY() + 5.0f, lw - 8.0f, 22.0f);
            g.setColour(active ? juce::Colour(0xFFFF7A18) : juce::Colour(0xFF1E293B));
            g.fillRoundedRectangle(r, 4.0f);
            g.setColour(active ? juce::Colours::black : juce::Colour(0xFF94A3B8));
            g.setFont(juce::Font(9.0f, juce::Font::bold));
            g.drawText("OUT " + juce::String(o + 1), r.toNearestInt(), juce::Justification::centred);
        }

        for (const auto& kh : comp.collectCanvasKnobs())
        {
            if (kh.nodeId != node.id) continue;
            for (const auto& p : node.directParams)
            {
                if (p.key != kh.paramKey) continue;
                MiMOLookAndFeel::drawCrayonKnob(g, kh.worldBounds, p.getNormalized(), seqCol,
                                                p.label, p.getFormattedValue(), (node.id + p.key).hashCode());
                break;
            }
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

    if (handleGenerativeMouseDown(comp, node, worldPt, e))
        return true;

    const juce::Rectangle<float> box(node.pos.x, node.pos.y, node.size.x, node.size.y);

    if (isDrumGridId(node.id))
    {
        auto* ds = findProc<dsp::DrumGridSequencerNode>(comp, node.id);
        const juce::Rectangle<float> modeBtn(box.getX() + 14.0f, box.getY() + 42.0f, 68.0f, 19.0f);
        const juce::Rectangle<float> eucBtn(modeBtn.getRight() + 5.0f, box.getY() + 42.0f, 82.0f, 19.0f);
        const juce::Rectangle<float> clrBtn(eucBtn.getRight() + 5.0f, box.getY() + 42.0f, 52.0f, 19.0f);

        if (modeBtn.contains(worldPt))
        {
            node.seqViewMode = (node.seqViewMode + 1) % 3;
            comp.repaint();
            return true;
        }
        if (clrBtn.contains(worldPt) && ds != nullptr)
        {
            for (int t = 0; t < 4; ++t)
                for (int s = 0; s < 32; ++s)
                    ds->setStepActive(t, s, false);
            comp.repaint();
            return true;
        }
        if (eucBtn.contains(worldPt) && ds != nullptr)
        {
            const juce::String targetId = node.id;
            juce::PopupMenu menu;
            menu.addItem(1, "House 4/4 (BD 4/16, SD 2/8, HH 8/16)");
            menu.addItem(2, "Poliritmia Afro (BD 5/16, SD 3/12, CP 4/9, HH 7/16)");
            menu.addItem(3, "Techno Break (BD 4/16, SD 5/16, HH 11/16)");
            menu.showMenuAsync(juce::PopupMenu::Options(), [&comp, targetId](int c)
            {
                if (c <= 0) return;
                if (auto* d = findProc<dsp::DrumGridSequencerNode>(comp, targetId))
                {
                    if (c == 1) { d->applyEuclideanToTrack(0, 4, 16, 0); d->applyEuclideanToTrack(1, 2, 8, 2); d->applyEuclideanToTrack(2, 1, 16, 12); d->applyEuclideanToTrack(3, 8, 16, 0); }
                    if (c == 2) { d->applyEuclideanToTrack(0, 5, 16, 0); d->applyEuclideanToTrack(1, 3, 12, 2); d->applyEuclideanToTrack(2, 4, 9, 1); d->applyEuclideanToTrack(3, 7, 16, 0); }
                    if (c == 3) { d->applyEuclideanToTrack(0, 4, 16, 0); d->applyEuclideanToTrack(1, 5, 16, 4); d->applyEuclideanToTrack(2, 3, 16, 8); d->applyEuclideanToTrack(3, 11, 16, 0); }
                    comp.repaint();
                }
            });
            return true;
        }

        const float gridTop = box.getY() + 67.0f;
        const float rowH = 34.0f;
        const float ctrlW = 68.0f;
        const float gridX = box.getX() + 14.0f + ctrlW + 4.0f;
        const float gridW = box.getWidth() - 28.0f - ctrlW - 4.0f;

        for (int t = 0; t < 4 && ds != nullptr; ++t)
        {
            const float ry = gridTop + static_cast<float>(t) * rowH;
            const juce::Rectangle<float> mBtn(box.getX() + 38.0f, ry + 2.0f, 14.0f, 14.0f);
            const juce::Rectangle<float> sBtn(box.getX() + 54.0f, ry + 2.0f, 14.0f, 14.0f);
            const juce::Rectangle<float> lenBtn(box.getX() + 14.0f, ry + 17.0f, 54.0f, 13.0f);

            if (mBtn.contains(worldPt)) { ds->setTrackMuted(t, !ds->isTrackMuted(t)); comp.repaint(); return true; }
            if (sBtn.contains(worldPt)) { ds->setTrackSolo(t, !ds->isTrackSolo(t)); comp.repaint(); return true; }
            if (lenBtn.contains(worldPt))
            {
                static constexpr int kLens[7] = { 4, 6, 8, 12, 16, 24, 32 };
                const int cur = ds->getTrackSteps(t);
                int next = 16;
                for (int i = 0; i < 7; ++i)
                    if (kLens[i] > cur) { next = kLens[i]; break; }
                if (cur >= 32) next = 4;
                ds->setTrackSteps(t, next);
                comp.repaint();
                return true;
            }

            const int visCols = juce::jlimit(1, 32, ds->getTrackSteps(t));
            const float cellW = gridW / static_cast<float>(visCols);
            const juce::Rectangle<float> rowArea(gridX, ry, gridW, rowH);
            if (rowArea.contains(worldPt))
            {
                const int s = juce::jlimit(0, visCols - 1, static_cast<int>((worldPt.x - gridX) / cellW));
                if (node.seqViewMode == 0)
                    ds->toggleStep(t, s);
                else if (node.seqViewMode == 1)
                {
                    ds->setStepActive(t, s, true);
                    const float curV = ds->getStepVelocity(t, s);
                    ds->setStepVelocity(t, s, curV > 0.88f ? 0.45f : (curV > 0.65f ? 0.96f : 0.72f));
                }
                else
                {
                    ds->setStepActive(t, s, true);
                    const float curP = ds->getStepProbability(t, s);
                    ds->setStepProbability(t, s, curP > 0.9f ? 0.25f : (curP + 0.25f));
                }
                comp.repaint();
                return true;
            }
        }
        return false;
    }

    if (isCircleSeqId(node.id))
    {
        auto* cs = findProc<dsp::CircleSequencerNode>(comp, node.id);
        const juce::Rectangle<float> dirBtn(box.getX() + 14.0f, box.getY() + 42.0f, 64.0f, 19.0f);
        const juce::Rectangle<float> eucBtn(dirBtn.getRight() + 5.0f, box.getY() + 42.0f, 84.0f, 19.0f);
        const juce::Rectangle<float> ringBtn(eucBtn.getRight() + 5.0f, box.getY() + 42.0f, 70.0f, 19.0f);

        if (dirBtn.contains(worldPt) && cs != nullptr)
        {
            cs->setDirectionMode((cs->getDirectionMode() + 1) % 3);
            comp.repaint();
            return true;
        }
        if (ringBtn.contains(worldPt))
        {
            node.seqSelectedTrack = (node.seqSelectedTrack + 1) % 4;
            comp.repaint();
            return true;
        }
        if (eucBtn.contains(worldPt) && cs != nullptr)
        {
            const int r = juce::jlimit(0, 3, node.seqSelectedTrack);
            static constexpr int kEucK[4] = { 4, 3, 5, 7 };
            static constexpr int kEucN[4] = { 16, 8, 12, 16 };
            cs->applyEuclideanToRing(r, kEucK[r], kEucN[r], r);
            comp.repaint();
            return true;
        }

        const juce::Rectangle<float> dialBox(box.getX() + 14.0f, box.getY() + 66.0f, box.getWidth() - 28.0f, box.getHeight() - 80.0f);
        if (dialBox.contains(worldPt) && cs != nullptr)
        {
            const float cx = dialBox.getCentreX();
            const float cy = dialBox.getCentreY();
            const float maxR = std::min(dialBox.getWidth(), dialBox.getHeight()) * 0.44f;
            const float dist = worldPt.getDistanceFrom({ cx, cy });

            int bestR = 0;
            float bestDiff = 9999.0f;
            for (int r = 0; r < 4; ++r)
            {
                const float rad = maxR * (0.34f + static_cast<float>(r) * 0.21f);
                const float d = std::abs(dist - rad);
                if (d < bestDiff) { bestDiff = d; bestR = r; }
            }
            if (bestDiff < 16.0f)
            {
                const int steps = cs->getRingSteps(bestR);
                float ang = std::atan2(worldPt.y - cy, worldPt.x - cx) + 1.5707963f;
                if (ang < 0.0f) ang += 6.2831853f;
                const int s = juce::jlimit(0, steps - 1, juce::roundToInt((ang / 6.2831853f) * static_cast<float>(steps)) % steps);
                cs->toggleStep(bestR, s);
                node.seqSelectedTrack = bestR;
                comp.repaint();
                return true;
            }
        }
        return false;
    }

    if (isStepSeqId(node.id))
    {
        auto* sq = findProc<dsp::StepSequencerNode>(comp, node.id);
        const juce::Rectangle<float> dirBtn(box.getX() + 14.0f, box.getY() + 42.0f, 64.0f, 19.0f);
        const juce::Rectangle<float> modeBtn(dirBtn.getRight() + 5.0f, box.getY() + 42.0f, 82.0f, 19.0f);
        const juce::Rectangle<float> stBtn(modeBtn.getRight() + 5.0f, box.getY() + 42.0f, 64.0f, 19.0f);
        const juce::Rectangle<float> barArea(box.getX() + 14.0f, box.getY() + 66.0f, box.getWidth() - 28.0f, 80.0f);

        if (dirBtn.contains(worldPt) && sq != nullptr)
        {
            sq->setDirectionMode((sq->getDirectionMode() + 1) % 4);
            comp.repaint();
            return true;
        }
        if (modeBtn.contains(worldPt))
        {
            node.seqViewMode = (node.seqViewMode + 1) % 3;
            comp.repaint();
            return true;
        }
        if (stBtn.contains(worldPt) && sq != nullptr)
        {
            static constexpr int kLens[4] = { 8, 12, 16, 32 };
            const int cur = sq->getStepCount();
            int next = 8;
            for (int i = 0; i < 4; ++i)
                if (kLens[i] > cur) { next = kLens[i]; break; }
            if (cur >= 32) next = 8;
            sq->setSteps(next);
            comp.repaint();
            return true;
        }
        if (barArea.contains(worldPt) && sq != nullptr)
        {
            const int steps = juce::jlimit(1, 32, sq->getStepCount());
            const float bw = barArea.getWidth() / static_cast<float>(steps);
            const int s = juce::jlimit(0, steps - 1, static_cast<int>((worldPt.x - barArea.getX()) / bw));
            const float normY = juce::jlimit(0.05f, 1.0f, (barArea.getBottom() - worldPt.y) / barArea.getHeight());
            if (e.mods.isRightButtonDown())
                sq->setStepValue(s, sq->getStepValue(s), !sq->isStepActive(s));
            else if (node.seqViewMode == 1)
                sq->setStepProbability(s, normY);
            else if (node.seqViewMode == 2)
                sq->setStepVelocity(s, normY);
            else
                sq->setStepValue(s, normY, true);
            comp.repaint();
            return true;
        }
        return false;
    }

    if (isPianoRollId(node.id))
    {
        auto* pr = findProc<dsp::PianoRollNode>(comp, node.id);
        const juce::Rectangle<float> rollBox(box.getX() + 14.0f, box.getY() + 44.0f, box.getWidth() - 28.0f, box.getHeight() - 58.0f);
        if (rollBox.contains(worldPt) && pr != nullptr)
        {
            const int steps = juce::jlimit(1, 32, pr->getSteps());
            const float rh = rollBox.getHeight() / 12.0f;
            const float cw = rollBox.getWidth() / static_cast<float>(steps);
            const int row = juce::jlimit(0, 11, static_cast<int>((worldPt.y - rollBox.getY()) / rh));
            const int s = juce::jlimit(0, steps - 1, static_cast<int>((worldPt.x - rollBox.getX()) / cw));
            pr->toggleNote(11 - row, s);
            comp.repaint();
            return true;
        }
        return false;
    }

    if (isArpId(node.id))
    {
        const juce::Rectangle<float> modeBtn(box.getX() + 14.0f, box.getY() + 44.0f, 130.0f, 22.0f);
        if (modeBtn.contains(worldPt) && node.directParams.size() > 1)
        {
            const int next = (juce::roundToInt(node.directParams[1].value) + 1) % 4;
            node.directParams[1].value = static_cast<float>(next);
            comp.audioEngine.setModulation(node.id, "mode", node.directParams[1].getNormalized());
            comp.repaint();
            return true;
        }
        return false;
    }

    if (isEuclideanId(node.id))
    {
        const juce::Rectangle<float> preBtn(box.getX() + 14.0f, box.getY() + 42.0f, box.getWidth() - 28.0f, 20.0f);
        if (preBtn.contains(worldPt))
        {
            const juce::String targetId = node.id;
            juce::PopupMenu menu;
            menu.addItem(1, "Tresillo E(3, 8)");
            menu.addItem(2, "Cinquillo E(5, 8)");
            menu.addItem(3, "Bossa Nova E(5, 16)");
            menu.addItem(4, "Four on Floor E(4, 16)");
            menu.addItem(5, "Afro-Cuban E(7, 16)");
            menu.showMenuAsync(juce::PopupMenu::Options(), [&comp, targetId](int c)
            {
                if (c <= 0) return;
                static constexpr int kP[5] = { 3, 5, 5, 4, 7 };
                static constexpr int kN[5] = { 8, 8, 16, 16, 16 };
                if (auto* eNode = findProc<dsp::EuclideanTriggerNode>(comp, targetId))
                    eNode->setEuclidean(kP[c - 1], kN[c - 1], 0);
                for (auto& n : comp.nodes)
                {
                    if (n.id == targetId && n.directParams.size() >= 3)
                    {
                        n.directParams[0].value = static_cast<float>(kP[c - 1]);
                        n.directParams[1].value = static_cast<float>(kN[c - 1]);
                        n.directParams[2].value = 0.0f;
                        break;
                    }
                }
                comp.repaint();
            });
            return true;
        }
        return false;
    }

    if (isTrigRouterId(node.id))
    {
        auto* tr = findProc<dsp::TriggerRouterNode>(comp, node.id);
        const juce::Rectangle<float> modeBtn(box.getX() + 14.0f, box.getY() + 44.0f, box.getWidth() - 28.0f, 22.0f);
        if (modeBtn.contains(worldPt) && tr != nullptr)
        {
            tr->setMode((tr->getMode() + 1) % 3);
            comp.repaint();
            return true;
        }
        return false;
    }

    return false;
}

} // namespace mimo
