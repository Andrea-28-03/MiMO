#include "RhythmSeqModuleUi.h"
#include "MainComponent.h"
#include "CanvasRenderer.h"
#include "MiMOLookAndFeel.h"
#include "../Audio/Modules/Utilities/GridsDrummerNode.h"
#include "../Audio/Modules/Utilities/MarblesMelodyNode.h"
#include "../Audio/Modules/Utilities/StochasSequencerNode.h"
#include "../Audio/Modules/Utilities/ParsimoniousChordNode.h"
#include <algorithm>
#include <cmath>

namespace mimo
{

namespace
{
float findGenParam(const CanvasNode& node, const juce::String& key, float fallback) noexcept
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

void setGenParam(CanvasNode& node, const juce::String& key, float normVal) noexcept
{
    for (auto& p : node.directParams)
        if (p.key == key)
            p.setFromNormalized(normVal);
    for (auto& b : node.innerBlocks)
        for (auto& p : b.params)
            if (p.key == key)
                p.setFromNormalized(normVal);
}
} // namespace

bool RhythmSeqModuleUi::paintGenerativeIfHandled(juce::Graphics& g,
                                                 MainComponent& comp,
                                                 const CanvasNode& node,
                                                 const juce::Rectangle<float>& box,
                                                 int seed,
                                                 bool isNodeSelected,
                                                 juce::Colour glow)
{
    const juce::Colour genCol(0xFFCA8A04);

    if (isGridsId(node.id))
    {
        auto* gr = findProc<dsp::GridsDrummerNode>(comp, node.id);
        const float mx = findGenParam(node, "map_x", 35.0f) / 100.0f;
        const float my = findGenParam(node, "map_y", 40.0f) / 100.0f;
        const int gSteps = gr != nullptr ? gr->getSteps() : 16;
        drawRhythmCardHeader(g, node, box, seed, genCol, "Grids (" + juce::String(gSteps) + " st)", true, true);
        if (isNodeSelected) { g.setColour(glow.withAlpha(0.55f)); g.drawRoundedRectangle(box.expanded(1.5f), 10.0f, 2.0f); }

        const juce::Rectangle<float> padBox(box.getX() + 14.0f, box.getY() + 38.0f, box.getWidth() - 96.0f, 114.0f);
        g.setColour(juce::Colour(0xFF0E1118));
        g.fillRoundedRectangle(padBox, 6.0f);

        for (int gx = 1; gx < 6; ++gx)
        {
            const float x = padBox.getX() + padBox.getWidth() * (static_cast<float>(gx) / 6.0f);
            g.setColour(genCol.withAlpha(0.14f));
            g.drawLine(x, padBox.getY() + 4.0f, x, padBox.getBottom() - 4.0f, 1.0f);
        }
        for (int gy = 1; gy < 4; ++gy)
        {
            const float y = padBox.getY() + padBox.getHeight() * (static_cast<float>(gy) / 4.0f);
            g.setColour(genCol.withAlpha(0.14f));
            g.drawLine(padBox.getX() + 4.0f, y, padBox.getRight() - 4.0f, y, 1.0f);
        }

        const float px = padBox.getX() + 10.0f + juce::jlimit(0.0f, 1.0f, mx) * (padBox.getWidth() - 20.0f);
        const float py = padBox.getY() + 10.0f + juce::jlimit(0.0f, 1.0f, my) * (padBox.getHeight() - 20.0f);
        g.setColour(genCol.withAlpha(0.28f));
        g.drawEllipse(px - 18.0f, py - 18.0f, 36.0f, 36.0f, 1.5f);
        g.setColour(juce::Colour(0xFFFF7A18));
        g.fillEllipse(px - 6.0f, py - 6.0f, 12.0f, 12.0f);
        g.setColour(juce::Colours::white);
        g.fillEllipse(px - 2.5f, py - 2.5f, 5.0f, 5.0f);

        // 3 Live BD/SD/HH Meters on Right
        static const char* kMNames[3] = { "BD", "SD", "HH" };
        const juce::Colour kMCols[3] = { juce::Colour(0xFFFF7A18), MiMOLookAndFeel::crayonCyan, MiMOLookAndFeel::crayonSage };
        const float vals[3] = {
            gr != nullptr ? gr->getModulationValue("bd") : 0.2f,
            gr != nullptr ? gr->getModulationValue("sd") : 0.1f,
            gr != nullptr ? gr->getModulationValue("hh") : 0.3f
        };
        const float mx0 = padBox.getRight() + 8.0f;
        const float mw = (box.getRight() - 14.0f - mx0) / 3.0f;
        for (int i = 0; i < 3; ++i)
        {
            const juce::Rectangle<float> colR(mx0 + static_cast<float>(i) * mw + 2.0f, padBox.getY(), mw - 4.0f, padBox.getHeight());
            g.setColour(juce::Colour(0xFF131720));
            g.fillRoundedRectangle(colR, 4.0f);
            const float bh = (colR.getHeight() - 18.0f) * juce::jlimit(0.08f, 1.0f, vals[i]);
            g.setColour(kMCols[i]);
            g.fillRoundedRectangle(colR.getX() + 2.0f, colR.getBottom() - 16.0f - bh, colR.getWidth() - 4.0f, bh, 2.0f);
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(8.0f, juce::Font::bold));
            g.drawText(kMNames[i], colR.withTop(colR.getBottom() - 14.0f).toNearestInt(), juce::Justification::centred);
        }

        drawNodeKnobs(g, comp, node, genCol);
        return true;
    }

    if (isMarblesId(node.id))
    {
        auto* mb = findProc<dsp::MarblesMelodyNode>(comp, node.id);
        const float dejavu = findGenParam(node, "dejavu", 85.0f);
        const int curMidi = mb != nullptr ? mb->getCurrentMidiNote() : 60;
        const int len = juce::jlimit(1, 64, mb != nullptr ? mb->getSteps() : juce::roundToInt(findGenParam(node, "length", 8.0f)));
        drawRhythmCardHeader(g, node, box, seed, genCol, "Marbles (" + juce::String(len) + " st) | MIDI " + juce::String(curMidi), true, true);
        if (isNodeSelected) { g.setColour(glow.withAlpha(0.55f)); g.drawRoundedRectangle(box.expanded(1.5f), 10.0f, 2.0f); }

        const juce::Rectangle<float> tapeBox(box.getX() + 14.0f, box.getY() + 38.0f, box.getWidth() - 28.0f, 84.0f);
        g.setColour(juce::Colour(0xFF0E1118));
        g.fillRoundedRectangle(tapeBox, 6.0f);

        const int curStep = mb != nullptr ? (mb->getCurrentStep() % len) : 0;
        const float pitchNorm = mb != nullptr ? mb->getPitchCV() : 0.5f;
        const float cw = (tapeBox.getWidth() - 12.0f) / static_cast<float>(len);
        for (int i = 0; i < len; ++i)
        {
            const float hFrac = 0.25f + 0.65f * std::abs(std::sin(static_cast<float>(i) * 1.15f + pitchNorm * 3.14f));
            const float bh = (tapeBox.getHeight() - 16.0f) * hFrac;
            g.setColour(i == curStep ? juce::Colours::white : genCol.withAlpha(0.78f));
            g.fillRoundedRectangle(tapeBox.getX() + 6.0f + static_cast<float>(i) * cw + 1.0f,
                                   tapeBox.getBottom() - 8.0f - bh, std::max(3.0f, cw - 2.0f), bh, 2.0f);
        }

        // 3-zone Deja Vu quick bar (y+128..150): Fresh(0%), Lock Loop(50%), Chaos Loop(100%)
        const float zw = (box.getWidth() - 36.0f) / 3.0f;
        const juce::Rectangle<float> z0(box.getX() + 14.0f, box.getY() + 128.0f, zw, 22.0f);
        const juce::Rectangle<float> z1(z0.getRight() + 4.0f, box.getY() + 128.0f, zw, 22.0f);
        const juce::Rectangle<float> z2(z1.getRight() + 4.0f, box.getY() + 128.0f, zw, 22.0f);
        MiMOLookAndFeel::drawSketchBox(g, z0, seed + 1, (dejavu < 20.0f) ? MiMOLookAndFeel::crayonCyan : MiMOLookAndFeel::paperBg, (dejavu < 20.0f) ? 0.80f : 0.45f);
        MiMOLookAndFeel::drawSketchBox(g, z1, seed + 2, (dejavu >= 40.0f && dejavu <= 65.0f) ? genCol : MiMOLookAndFeel::paperBg, (dejavu >= 40.0f && dejavu <= 65.0f) ? 0.80f : 0.45f);
        MiMOLookAndFeel::drawSketchBox(g, z2, seed + 3, (dejavu > 80.0f) ? juce::Colour(0xFF34A853) : MiMOLookAndFeel::paperBg, (dejavu > 80.0f) ? 0.80f : 0.45f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(8.5f, juce::Font::bold));
        g.drawText("FRESH 0%", z0.toNearestInt(), juce::Justification::centred);
        g.drawText("LOCK 50%", z1.toNearestInt(), juce::Justification::centred);
        g.drawText("LOOP 100%", z2.toNearestInt(), juce::Justification::centred);

        drawNodeKnobs(g, comp, node, genCol);
        return true;
    }

    if (isStochasId(node.id))
    {
        auto* st = findProc<dsp::StochasSequencerNode>(comp, node.id);
        const float prob = findGenParam(node, "prob", 85.0f);
        const int steps = juce::jlimit(1, 16, st != nullptr ? st->getSteps() : juce::roundToInt(findGenParam(node, "steps", 16.0f)));
        const int curStep = st != nullptr ? (st->getCurrentStep() % steps) : 0;

        drawRhythmCardHeader(g, node, box, seed, genCol, "Stochas (" + juce::String(steps) + " st) | P " + juce::String(juce::roundToInt(prob)) + "%", true, true);
        if (isNodeSelected) { g.setColour(glow.withAlpha(0.55f)); g.drawRoundedRectangle(box.expanded(1.5f), 10.0f, 2.0f); }

        const juce::Rectangle<float> matBox(box.getX() + 14.0f, box.getY() + 38.0f, box.getWidth() - 28.0f, 114.0f);
        g.setColour(juce::Colour(0xFF0E1118));
        g.fillRoundedRectangle(matBox, 6.0f);

        const float cw = (matBox.getWidth() - 12.0f) / static_cast<float>(steps);
        const float curCv = st != nullptr ? st->getPitchCV() : 0.5f;
        for (int s = 0; s < steps; ++s)
        {
            const float pBar = (prob / 100.0f) * (0.45f + 0.55f * std::abs(std::cos(static_cast<float>(s) * 0.85f + curCv * 2.0f)));
            const float bh = (matBox.getHeight() - 16.0f) * juce::jlimit(0.1f, 1.0f, pBar);
            g.setColour(s == curStep ? juce::Colours::white : juce::Colour(0xFFD99B26).withAlpha(0.85f));
            g.fillRoundedRectangle(matBox.getX() + 6.0f + static_cast<float>(s) * cw + 1.0f,
                                   matBox.getBottom() - 8.0f - bh, std::max(3.0f, cw - 2.0f), bh, 2.0f);
        }

        drawNodeKnobs(g, comp, node, genCol);
        return true;
    }

    if (isParsimoniousId(node.id))
    {
        auto* pa = findProc<dsp::ParsimoniousChordNode>(comp, node.id);
        int notes[4] { 48, 55, 60, 64 };
        if (pa != nullptr) pa->getChordMidiNotes(notes);
        const int root = pa != nullptr ? pa->getActiveChordRoot() : 0;
        const int type = pa != nullptr ? pa->getActiveChordType() : 0;
        const int activeIdx = pa != nullptr ? pa->getChordIndex() : 0;
        const juce::String styleLbl = pa != nullptr ? pa->getStyleName() : "Neo-Soul";
        const juce::String grooveLbl = pa != nullptr ? pa->getRhythmName() : "Pad";
        static const char* kRoots[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        static const char* kTypes[8]  = { "Maj", "Min", "7", "Maj7", "Min7", "Sus4", "Dim", "Aug" };
        const juce::String cName = juce::String(kRoots[juce::jlimit(0, 11, root)]) + " " + kTypes[juce::jlimit(0, 7, type)];

        drawRhythmCardHeader(g, node, box, seed, genCol, "Parsimonious • " + styleLbl + " (" + cName + ")", true, true);
        if (isNodeSelected) { g.setColour(glow.withAlpha(0.55f)); g.drawRoundedRectangle(box.expanded(1.5f), 10.0f, 2.0f); }

        const juce::Rectangle<float> chordBox(box.getX() + 14.0f, box.getY() + 38.0f, box.getWidth() - 28.0f, 114.0f);
        g.setColour(juce::Colour(0xFF0E1118));
        g.fillRoundedRectangle(chordBox, 6.0f);

        std::array<juce::String, 4> progLabels { "C", "G", "Am", "F" };
        if (pa != nullptr) pa->getProgressionLabels(progLabels);
        const float stepBarW = (chordBox.getWidth() - 216.0f) / 4.0f;
        for (int b = 0; b < 4; ++b)
        {
            const juce::Rectangle<float> pr(chordBox.getX() + 8.0f + static_cast<float>(b) * (stepBarW + 3.0f),
                                            chordBox.getY() + 8.0f, std::max(28.0f, stepBarW), 22.0f);
            const bool cur = (b == activeIdx);
            g.setColour(cur ? juce::Colour(0xFF34A853) : juce::Colour(0xFF232A38));
            g.fillRoundedRectangle(pr, 4.0f);
            g.setColour(cur ? juce::Colours::black : juce::Colours::white.withAlpha(0.82f));
            g.setFont(juce::Font(9.2f, juce::Font::bold));
            g.drawText(progLabels[static_cast<size_t>(b)], pr.toNearestInt(), juce::Justification::centred, true);
        }

        const juce::Rectangle<float> styleBtn(chordBox.getRight() - 196.0f, chordBox.getY() + 8.0f, 62.0f, 22.0f);
        const juce::Rectangle<float> grooveBtn(chordBox.getRight() - 130.0f, chordBox.getY() + 8.0f, 54.0f, 22.0f);
        const juce::Rectangle<float> stepBtn(chordBox.getRight() - 72.0f, chordBox.getY() + 8.0f, 64.0f, 22.0f);
        MiMOLookAndFeel::drawSketchBox(g, styleBtn, seed + 3, MiMOLookAndFeel::crayonOchre, 0.72f);
        MiMOLookAndFeel::drawSketchBox(g, grooveBtn, seed + 4, MiMOLookAndFeel::crayonLilac, 0.72f);
        MiMOLookAndFeel::drawSketchBox(g, stepBtn, seed + 5, juce::Colour(0xFF34A853), 0.72f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(8.5f, juce::Font::bold));
        g.drawText(styleLbl, styleBtn.toNearestInt(), juce::Justification::centred, true);
        g.drawText(grooveLbl, grooveBtn.toNearestInt(), juce::Justification::centred, true);
        g.drawText("NEXT", stepBtn.toNearestInt(), juce::Justification::centred);

        // 2-octave mini keyboard (24 semitones) showing active voice-leading notes
        const float kw = (chordBox.getWidth() - 16.0f) / 24.0f;
        static constexpr bool kSharp[12] = { false, true, false, true, false, false, true, false, true, false, true, false };
        for (int s = 0; s < 24; ++s)
        {
            const int pc = s % 12;
            const int midiTarget = 48 + s;
            bool voiced = false;
            for (int v : notes) if (v == midiTarget || (v % 12 == pc && std::abs(v - midiTarget) <= 12)) { if (v == midiTarget) voiced = true; }
            const juce::Rectangle<float> kr(chordBox.getX() + 8.0f + static_cast<float>(s) * kw + 0.5f,
                                            chordBox.getY() + 42.0f, kw - 1.0f, kSharp[pc] ? 44.0f : 62.0f);
            g.setColour(voiced ? juce::Colour(0xFF34A853) : (kSharp[pc] ? juce::Colour(0xFF1A1F2A) : juce::Colour(0xFF2D3443)));
            g.fillRoundedRectangle(kr, 2.0f);
        }

        drawNodeKnobs(g, comp, node, genCol);
        return true;
    }

    return false;
}

bool RhythmSeqModuleUi::handleGenerativeMouseDown(MainComponent& comp,
                                                  CanvasNode& node,
                                                  const juce::Point<float>& worldPt,
                                                  const juce::MouseEvent& /*e*/)
{
    const juce::Rectangle<float> box(node.pos.x, node.pos.y, node.size.x, node.size.y);

    if (isGridsId(node.id) || isMarblesId(node.id) || isStochasId(node.id) || isParsimoniousId(node.id))
    {
        if (handleRhythmHeaderClick(comp, node, box, worldPt, true))
            return true;
    }

    if (isGridsId(node.id))
    {
        const juce::Rectangle<float> padBox(box.getX() + 14.0f, box.getY() + 38.0f, box.getWidth() - 96.0f, 114.0f);
        if (padBox.contains(worldPt))
        {
            const float nx = juce::jlimit(0.0f, 1.0f, (worldPt.x - padBox.getX()) / padBox.getWidth());
            const float ny = juce::jlimit(0.0f, 1.0f, (worldPt.y - padBox.getY()) / padBox.getHeight());
            setGenParam(node, "map_x", nx);
            setGenParam(node, "map_y", ny);
            comp.audioEngine.setModulation(node.id, "map_x", nx);
            comp.audioEngine.setModulation(node.id, "map_y", ny);
            comp.dragMode = DragMode::InteractModule;
            comp.draggedNodeId = node.id;
            comp.repaint();
            return true;
        }
    }

    if (isMarblesId(node.id))
    {
        const float zw = (box.getWidth() - 36.0f) / 3.0f;
        const juce::Rectangle<float> z0(box.getX() + 14.0f, box.getY() + 128.0f, zw, 22.0f);
        const juce::Rectangle<float> z1(z0.getRight() + 4.0f, box.getY() + 128.0f, zw, 22.0f);
        const juce::Rectangle<float> z2(z1.getRight() + 4.0f, box.getY() + 128.0f, zw, 22.0f);
        float nextDv = -1.0f;
        if (z0.contains(worldPt)) nextDv = 0.0f;
        else if (z1.contains(worldPt)) nextDv = 0.50f;
        else if (z2.contains(worldPt)) nextDv = 1.0f;
        if (nextDv >= 0.0f)
        {
            setGenParam(node, "dejavu", nextDv);
            comp.audioEngine.setModulation(node.id, "dejavu", nextDv);
            comp.pushUndoSnapshot(); comp.repaint(); return true;
        }
    }

    if (isStochasId(node.id))
    {
        const juce::Rectangle<float> matBox(box.getX() + 14.0f, box.getY() + 38.0f, box.getWidth() - 28.0f, 114.0f);
        if (matBox.contains(worldPt))
        {
            const float p = juce::jlimit(0.05f, 1.0f, (matBox.getBottom() - worldPt.y) / matBox.getHeight());
            setGenParam(node, "prob", p);
            comp.audioEngine.setModulation(node.id, "prob", p);
            comp.dragMode = DragMode::InteractModule;
            comp.draggedNodeId = node.id;
            comp.repaint(); return true;
        }
    }

    if (isParsimoniousId(node.id))
    {
        const juce::Rectangle<float> chordBox(box.getX() + 14.0f, box.getY() + 38.0f, box.getWidth() - 28.0f, 114.0f);
        const juce::Rectangle<float> styleBtn(chordBox.getRight() - 196.0f, chordBox.getY() + 8.0f, 62.0f, 22.0f);
        const juce::Rectangle<float> grooveBtn(chordBox.getRight() - 130.0f, chordBox.getY() + 8.0f, 54.0f, 22.0f);
        const juce::Rectangle<float> stepBtn(chordBox.getRight() - 72.0f, chordBox.getY() + 8.0f, 64.0f, 22.0f);
        auto* pa = findProc<dsp::ParsimoniousChordNode>(comp, node.id);
        if (pa != nullptr && styleBtn.contains(worldPt))
        {
            pa->cycleStyle();
            comp.repaint();
            return true;
        }
        if (pa != nullptr && grooveBtn.contains(worldPt))
        {
            pa->cycleRhythmMode();
            comp.repaint();
            return true;
        }
        if (pa != nullptr && stepBtn.contains(worldPt))
        {
            pa->triggerNextChord();
            comp.repaint();
            return true;
        }
    }

    return false;
}

} // namespace mimo
