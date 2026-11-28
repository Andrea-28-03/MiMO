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
float findParam(const CanvasNode& node, const juce::String& key, float fallback) noexcept
{
    for (const auto& b : node.innerBlocks)
        for (const auto& p : b.params)
            if (p.key == key)
                return p.value;
    for (const auto& p : node.directParams)
        if (p.key == key)
            return p.value;
    return fallback;
}

void drawGenCardBase(juce::Graphics& g, const CanvasNode& node, const juce::Rectangle<float>& box,
                     int seed, juce::Colour accent, bool isNodeSelected, juce::Colour glow,
                     const juce::String& sub)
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
    g.drawText(sub, static_cast<int>(box.getX() + 26), static_cast<int>(box.getY() + 23),
               static_cast<int>(box.getWidth() - 62), 13, juce::Justification::centredLeft, true);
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
        const float mx = findParam(node, "map_x", 35.0f) / 100.0f;
        const float my = findParam(node, "map_y", 40.0f) / 100.0f;
        const float dens = findParam(node, "density", 65.0f);
        drawGenCardBase(g, node, box, seed, genCol, isNodeSelected, glow,
                        "Mappa Topografica 2D • Densita " + juce::String(juce::roundToInt(dens)) + "%");

        const juce::Rectangle<float> padBox(box.getX() + 14.0f, box.getY() + 44.0f, box.getWidth() - 28.0f, 84.0f);
        g.setColour(juce::Colour(0xFF0E1118));
        g.fillRoundedRectangle(padBox, 6.0f);

        // Topographic grid contours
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

        for (const auto& kh : comp.collectCanvasKnobs())
        {
            if (kh.nodeId != node.id) continue;
            for (const auto& b : node.innerBlocks)
                for (const auto& p : b.params)
                    if (p.key == kh.paramKey)
                        MiMOLookAndFeel::drawCrayonKnob(g, kh.worldBounds, p.getNormalized(), genCol,
                                                        p.label, p.getFormattedValue(), (node.id + p.key).hashCode());
        }
        return true;
    }

    if (isMarblesId(node.id))
    {
        auto* mb = findProc<dsp::MarblesMelodyNode>(comp, node.id);
        const float dejavu = findParam(node, "dejavu", 85.0f);
        const int curMidi = mb != nullptr ? mb->getCurrentMidiNote() : 60;
        drawGenCardBase(g, node, box, seed, genCol, isNodeSelected, glow,
                        "Deja Vu " + juce::String(juce::roundToInt(dejavu)) + "% • Nota MIDI " + juce::String(curMidi));

        const juce::Rectangle<float> tapeBox(box.getX() + 14.0f, box.getY() + 44.0f, box.getWidth() - 28.0f, 76.0f);
        g.setColour(juce::Colour(0xFF0E1118));
        g.fillRoundedRectangle(tapeBox, 6.0f);

        const int len = juce::jlimit(1, 16, juce::roundToInt(findParam(node, "length", 8.0f)));
        const float pitchNorm = mb != nullptr ? mb->getPitchCV() : 0.5f;
        const float cw = (tapeBox.getWidth() - 12.0f) / static_cast<float>(len);
        for (int i = 0; i < len; ++i)
        {
            const float hFrac = 0.25f + 0.65f * std::abs(std::sin(static_cast<float>(i) * 1.15f + pitchNorm * 3.14f));
            const float bh = (tapeBox.getHeight() - 16.0f) * hFrac;
            g.setColour(i == (len - 1) ? juce::Colours::white : genCol.withAlpha(0.78f));
            g.fillRoundedRectangle(tapeBox.getX() + 6.0f + static_cast<float>(i) * cw + 1.0f,
                                   tapeBox.getBottom() - 8.0f - bh, std::max(3.0f, cw - 2.0f), bh, 2.0f);
        }

        for (const auto& kh : comp.collectCanvasKnobs())
        {
            if (kh.nodeId != node.id) continue;
            for (const auto& b : node.innerBlocks)
                for (const auto& p : b.params)
                    if (p.key == kh.paramKey)
                        MiMOLookAndFeel::drawCrayonKnob(g, kh.worldBounds, p.getNormalized(), genCol,
                                                        p.label, p.getFormattedValue(), (node.id + p.key).hashCode());
        }
        return true;
    }

    if (isStochasId(node.id))
    {
        auto* st = findProc<dsp::StochasSequencerNode>(comp, node.id);
        const float prob = findParam(node, "prob", 85.0f);
        const float swing = findParam(node, "swing", 15.0f);
        drawGenCardBase(g, node, box, seed, genCol, isNodeSelected, glow,
                        "Probabilita " + juce::String(juce::roundToInt(prob)) + "% • Swing " + juce::String(juce::roundToInt(swing)) + "%");

        const juce::Rectangle<float> matBox(box.getX() + 14.0f, box.getY() + 44.0f, box.getWidth() - 28.0f, 76.0f);
        g.setColour(juce::Colour(0xFF0E1118));
        g.fillRoundedRectangle(matBox, 6.0f);

        const int steps = juce::jlimit(1, 16, juce::roundToInt(findParam(node, "steps", 16.0f)));
        const float cw = (matBox.getWidth() - 12.0f) / static_cast<float>(steps);
        const float curCv = st != nullptr ? st->getPitchCV() : 0.5f;
        for (int s = 0; s < steps; ++s)
        {
            const float pBar = (prob / 100.0f) * (0.45f + 0.55f * std::abs(std::cos(static_cast<float>(s) * 0.85f + curCv * 2.0f)));
            const float bh = (matBox.getHeight() - 14.0f) * juce::jlimit(0.1f, 1.0f, pBar);
            g.setColour(juce::Colour(0xFFD99B26).withAlpha(0.85f));
            g.fillRoundedRectangle(matBox.getX() + 6.0f + static_cast<float>(s) * cw + 1.0f,
                                   matBox.getBottom() - 7.0f - bh, std::max(3.0f, cw - 2.0f), bh, 2.0f);
        }

        for (const auto& kh : comp.collectCanvasKnobs())
        {
            if (kh.nodeId != node.id) continue;
            for (const auto& b : node.innerBlocks)
                for (const auto& p : b.params)
                    if (p.key == kh.paramKey)
                        MiMOLookAndFeel::drawCrayonKnob(g, kh.worldBounds, p.getNormalized(), genCol,
                                                        p.label, p.getFormattedValue(), (node.id + p.key).hashCode());
        }
        return true;
    }

    if (isParsimoniousId(node.id))
    {
        auto* pa = findProc<dsp::ParsimoniousChordNode>(comp, node.id);
        const int root = pa != nullptr ? pa->getChordRoot() : 0;
        const int type = pa != nullptr ? pa->getChordType() : 0;
        static const char* kRoots[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        static const char* kTypes[8]  = { "Maj", "Min", "7", "Maj7", "Min7", "Sus4", "Dim", "Aug" };
        const juce::String cName = juce::String(kRoots[juce::jlimit(0, 11, root)]) + " " + kTypes[juce::jlimit(0, 7, type)];

        drawGenCardBase(g, node, box, seed, genCol, isNodeSelected, glow,
                        "Voice Leading • Accordo: " + cName);

        const juce::Rectangle<float> chordBox(box.getX() + 14.0f, box.getY() + 44.0f, box.getWidth() - 28.0f, 76.0f);
        g.setColour(juce::Colour(0xFF0E1118));
        g.fillRoundedRectangle(chordBox, 6.0f);

        g.setColour(juce::Colour(0xFF34A853));
        g.setFont(juce::Font(22.0f, juce::Font::bold));
        g.drawText(cName, chordBox.toNearestInt(), juce::Justification::centred);

        for (const auto& kh : comp.collectCanvasKnobs())
        {
            if (kh.nodeId != node.id) continue;
            for (const auto& b : node.innerBlocks)
                for (const auto& p : b.params)
                    if (p.key == kh.paramKey)
                        MiMOLookAndFeel::drawCrayonKnob(g, kh.worldBounds, p.getNormalized(), genCol,
                                                        p.label, p.getFormattedValue(), (node.id + p.key).hashCode());
        }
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
    if (isGridsId(node.id))
    {
        const juce::Rectangle<float> padBox(box.getX() + 14.0f, box.getY() + 44.0f, box.getWidth() - 28.0f, 84.0f);
        if (padBox.contains(worldPt))
        {
            const float nx = juce::jlimit(0.0f, 1.0f, (worldPt.x - padBox.getX()) / padBox.getWidth());
            const float ny = juce::jlimit(0.0f, 1.0f, (worldPt.y - padBox.getY()) / padBox.getHeight());
            for (auto& b : node.innerBlocks)
            {
                for (auto& p : b.params)
                {
                    if (p.key == "map_x") p.setFromNormalized(nx);
                    if (p.key == "map_y") p.setFromNormalized(ny);
                }
            }
            comp.audioEngine.setModulation(node.id, "map_x", nx);
            comp.audioEngine.setModulation(node.id, "map_y", ny);
            comp.repaint();
            return true;
        }
    }
    return false;
}

} // namespace mimo
