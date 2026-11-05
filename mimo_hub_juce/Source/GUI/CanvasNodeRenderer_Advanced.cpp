#include "CanvasNodeRenderer_Advanced.h"
#include "MainComponent.h"
#include "MiMOLookAndFeel.h"
#include "../Audio/Modules/Utilities/AdvancedSequencerUnits.h"
#include <cmath>

namespace mimo
{

static void drawMuteLedLocal(juce::Graphics& g, float cx, float cy, bool isBypassed)
{
    const juce::Rectangle<float> led(cx - 5.5f, cy - 5.5f, 11.0f, 11.0f);
    g.setColour(isBypassed ? juce::Colour(0xFF4A443F) : juce::Colour(0xFF1E3A24));
    g.fillEllipse(led);
    g.setColour(isBypassed ? juce::Colour(0xFF888888) : juce::Colour(0xFF43A047));
    g.drawEllipse(led, 1.2f);
    g.setColour(isBypassed ? juce::Colour(0xFF666666) : juce::Colour(0xFF69F0AE));
    g.fillEllipse(led.reduced(2.0f));
    if (!isBypassed)
    {
        g.setColour(juce::Colours::white.withAlpha(0.85f));
        g.fillEllipse(cx - 2.5f, cy - 2.5f, 2.5f, 2.5f);
    }
}

// ----------------------------------------------------------------------------
// 12.2.3: Tastiera MIDI Esterna
// ----------------------------------------------------------------------------
void CanvasNodeRenderer_Advanced::paintMidiKeyboardNode(juce::Graphics& g, MainComponent& comp, const CanvasNode& node,
                                                       const juce::Rectangle<float>& box, int seed, bool isNodeSelected, juce::Colour glow)
{
    g.setColour(MiMOLookAndFeel::paperCard);
    g.fillRoundedRectangle(box.reduced(1.0f), 8.0f);
    MiMOLookAndFeel::drawSketchBox(g, box, seed, node.crayonColour, 0.45f, glow, isNodeSelected ? 3.0f : 2.0f, false, MiMOLookAndFeel::paperCard);

    // Header: Badge + LED + Titolo + Close [X]
    juce::Rectangle<float> badge(box.getX() + 10.0f, box.getY() + 10.0f, 36.0f, 20.0f);
    MiMOLookAndFeel::drawSketchBox(g, badge, seed + 1, MiMOLookAndFeel::crayonLilac, 0.50f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(10.0f, juce::Font::bold));
    g.drawText("MIDI", badge.toNearestInt(), juce::Justification::centred);

    drawMuteLedLocal(g, box.getX() + 56.0f, box.getY() + 19.0f, node.isBypassed);

    g.setFont(juce::Font(13.5f, juce::Font::bold));
    g.drawText(node.label, static_cast<int>(box.getX() + 68), static_cast<int>(box.getY() + 8), 140, 20, juce::Justification::centredLeft);
    g.setColour(MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font(10.0f, juce::Font::plain));
    g.drawText("Interfaccia USB / DIN Live", static_cast<int>(box.getX() + 68), static_cast<int>(box.getY() + 25), 140, 16, juce::Justification::centredLeft);

    juce::Rectangle<float> closeBtn(box.getRight() - 25.0f, box.getY() + 8.0f, 18.0f, 18.0f);
    MiMOLookAndFeel::drawSketchBox(g, closeBtn, seed + 99, MiMOLookAndFeel::crayonCherry, 0.40f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(10.0f, juce::Font::bold));
    g.drawText("X", closeBtn.toNearestInt(), juce::Justification::centred);

    // Display Ultima Nota Ricevuta
    juce::Rectangle<float> noteBox(box.getX() + 12.0f, box.getY() + 46.0f, box.getWidth() - 24.0f, 22.0f);
    g.setColour(MiMOLookAndFeel::paperBg);
    g.fillRoundedRectangle(noteBox, 3.0f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.drawRoundedRectangle(noteBox, 3.0f, 1.0f);
    g.setFont(juce::Font(9.5f, juce::Font::bold));
    g.drawText("NOTA: C3 (48) | VEL: 80% | PITCH CV: 0.50", noteBox.toNearestInt(), juce::Justification::centred);

    // Mini-Tastiera Interattiva a 1 Ottava (7 tasti bianchi, 5 neri)
    const float kbdX = box.getX() + 14.0f;
    const float kbdY = box.getY() + 74.0f;
    const float kbdW = box.getWidth() - 28.0f;
    const float kbdH = 50.0f;
    const float whiteW = kbdW / 7.0f;

    // Tasti bianchi
    for (int w = 0; w < 7; ++w)
    {
        juce::Rectangle<float> wk(kbdX + static_cast<float>(w) * whiteW, kbdY, whiteW - 1.0f, kbdH);
        g.setColour(MiMOLookAndFeel::polaroidWhite);
        g.fillRoundedRectangle(wk, 2.5f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.drawRoundedRectangle(wk, 2.5f, 1.0f);
    }
    // Tasti neri (C#, D#, F#, G#, A#)
    static const int blackIndices[] = { 0, 1, 3, 4, 5 };
    const float blackW = whiteW * 0.65f;
    const float blackH = kbdH * 0.60f;
    for (int bi : blackIndices)
    {
        const float bx = kbdX + static_cast<float>(bi + 1) * whiteW - blackW * 0.5f;
        juce::Rectangle<float> bk(bx, kbdY, blackW, blackH);
        g.setColour(juce::Colour(0xFF22252C));
        g.fillRoundedRectangle(bk, 2.0f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.drawRoundedRectangle(bk, 2.0f, 0.8f);
    }
}

// ----------------------------------------------------------------------------
// 12.2.4: Controller MIDI Macro (Fader & Knobs)
// ----------------------------------------------------------------------------
void CanvasNodeRenderer_Advanced::paintMidiControllerNode(juce::Graphics& g, MainComponent& comp, const CanvasNode& node,
                                                         const juce::Rectangle<float>& box, int seed, bool isNodeSelected, juce::Colour glow)
{
    juce::ignoreUnused(comp);
    g.setColour(MiMOLookAndFeel::paperCard);
    g.fillRoundedRectangle(box.reduced(1.0f), 8.0f);
    MiMOLookAndFeel::drawSketchBox(g, box, seed, node.crayonColour, 0.45f, glow, isNodeSelected ? 3.0f : 2.0f, false, MiMOLookAndFeel::paperCard);

    juce::Rectangle<float> badge(box.getX() + 10.0f, box.getY() + 10.0f, 32.0f, 20.0f);
    MiMOLookAndFeel::drawSketchBox(g, badge, seed + 1, MiMOLookAndFeel::crayonPeach, 0.55f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(10.0f, juce::Font::bold));
    g.drawText("CC", badge.toNearestInt(), juce::Justification::centred);

    drawMuteLedLocal(g, box.getX() + 52.0f, box.getY() + 19.0f, node.isBypassed);

    g.setFont(juce::Font(13.5f, juce::Font::bold));
    g.drawText(node.label, static_cast<int>(box.getX() + 64), static_cast<int>(box.getY() + 8), 150, 20, juce::Justification::centredLeft);
    g.setColour(MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font(10.0f, juce::Font::plain));
    g.drawText("4 Macro Fader per CV", static_cast<int>(box.getX() + 64), static_cast<int>(box.getY() + 25), 140, 16, juce::Justification::centredLeft);

    juce::Rectangle<float> closeBtn(box.getRight() - 25.0f, box.getY() + 8.0f, 18.0f, 18.0f);
    MiMOLookAndFeel::drawSketchBox(g, closeBtn, seed + 99, MiMOLookAndFeel::crayonCherry, 0.40f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(10.0f, juce::Font::bold));
    g.drawText("X", closeBtn.toNearestInt(), juce::Justification::centred);

    // 4 Fader Orizzontali Pastello
    float fy = box.getY() + 48.0f;
    static const char* ccNames[] = { "Macro CC 1", "Macro CC 2", "Macro CC 3", "Macro CC 4" };
    static const juce::Colour ccCols[] = { MiMOLookAndFeel::crayonCherry, MiMOLookAndFeel::crayonOchre, MiMOLookAndFeel::crayonSage, MiMOLookAndFeel::crayonCyan };

    for (int i = 0; i < 4; ++i)
    {
        const float valNorm = (i < static_cast<int>(node.directParams.size())) ? node.directParams[static_cast<size_t>(i)].getNormalized() : 0.5f;

        juce::Rectangle<float> fRow(box.getX() + 12.0f, fy, box.getWidth() - 24.0f, 22.0f);
        g.setColour(MiMOLookAndFeel::paperBg);
        g.fillRoundedRectangle(fRow, 3.0f);

        // Fill barra
        const float fillW = (fRow.getWidth() - 4.0f) * valNorm;
        if (fillW > 2.0f)
        {
            g.setColour(ccCols[i].withAlpha(0.65f));
            g.fillRoundedRectangle(fRow.getX() + 2.0f, fRow.getY() + 2.0f, fillW, fRow.getHeight() - 4.0f, 2.5f);
        }
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.drawRoundedRectangle(fRow, 3.0f, 1.0f);

        g.setFont(juce::Font(9.5f, juce::Font::bold));
        g.drawText(ccNames[i], static_cast<int>(fRow.getX() + 6), static_cast<int>(fRow.getY()), 90, static_cast<int>(fRow.getHeight()), juce::Justification::centredLeft);
        g.drawText(juce::String(static_cast<int>(valNorm * 100.0f)) + "%", static_cast<int>(fRow.getRight() - 45), static_cast<int>(fRow.getY()), 40, static_cast<int>(fRow.getHeight()), juce::Justification::centredRight);

        fy += 26.0f;
    }
}

// ----------------------------------------------------------------------------
// 12.2.5: Sub-Master Canzone (Sezione Mixer)
// ----------------------------------------------------------------------------
void CanvasNodeRenderer_Advanced::paintSubMasterNode(juce::Graphics& g, MainComponent& comp, const CanvasNode& node,
                                                    const juce::Rectangle<float>& box, int seed, bool isNodeSelected, juce::Colour glow)
{
    g.setColour(MiMOLookAndFeel::paperCard);
    g.fillRoundedRectangle(box.reduced(1.0f), 8.0f);
    MiMOLookAndFeel::drawSketchBox(g, box, seed, node.crayonColour, 0.48f, glow, isNodeSelected ? 3.0f : 2.0f, false, MiMOLookAndFeel::paperCard);

    drawMuteLedLocal(g, box.getX() + 18.0f, box.getY() + 19.0f, node.isBypassed);

    g.setFont(juce::Font(13.5f, juce::Font::bold));
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.drawText(node.label, static_cast<int>(box.getX() + 30), static_cast<int>(box.getY() + 8), 140, 20, juce::Justification::centredLeft);
    g.setColour(MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font(9.5f, juce::Font::plain));
    g.drawText("Sub-Mix Stereo -> Master", static_cast<int>(box.getX() + 30), static_cast<int>(box.getY() + 25), 140, 16, juce::Justification::centredLeft);

    juce::Rectangle<float> closeBtn(box.getRight() - 25.0f, box.getY() + 8.0f, 18.0f, 18.0f);
    MiMOLookAndFeel::drawSketchBox(g, closeBtn, seed + 99, MiMOLookAndFeel::crayonCherry, 0.40f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(10.0f, juce::Font::bold));
    g.drawText("X", closeBtn.toNearestInt(), juce::Justification::centred);

    // IN a sinistra, OUT a destra
    g.setFont(juce::Font(9.0f, juce::Font::bold));
    g.setColour(MiMOLookAndFeel::inkMuted);
    g.drawText("IN", static_cast<int>(box.getX() + 6), static_cast<int>(box.getY() + box.getHeight() * 0.5f - 8.0f), 20, 16, juce::Justification::centredLeft);
    g.drawText("OUT", static_cast<int>(box.getRight() - 26), static_cast<int>(box.getY() + box.getHeight() * 0.5f - 8.0f), 22, 16, juce::Justification::centredRight);

    // Manopole Volume e Pan
    const float slotW = (box.getWidth() - 36.0f) * 0.5f;
    for (const auto& kh : comp.collectCanvasKnobs())
    {
        if (kh.nodeId == node.id)
        {
            for (const auto& p : node.directParams)
            {
                if (p.key == kh.paramKey)
                {
                    MiMOLookAndFeel::drawCrayonKnob(g, kh.worldBounds, p.getNormalized(), node.crayonColour,
                                                    p.label, p.getFormattedValue(), (node.id + p.key).hashCode());
                }
            }
        }
    }

    // VU Meter in basso
    juce::Rectangle<float> vuBar(box.getX() + 14.0f, box.getBottom() - 14.0f, box.getWidth() - 28.0f, 6.0f);
    g.setColour(juce::Colour(0xFF1E222A));
    g.fillRoundedRectangle(vuBar, 3.0f);
    const float lvl = !node.isBypassed ? juce::jlimit(0.08f, 1.0f, std::max(0.12f, node.peakLevel)) : 0.04f;
    g.setColour(lvl > 0.85f ? MiMOLookAndFeel::crayonCherry : MiMOLookAndFeel::crayonSage);
    g.fillRoundedRectangle(vuBar.withWidth(vuBar.getWidth() * lvl), 3.0f);
}

// ----------------------------------------------------------------------------
// 12.3.1: Sequencer Circolare Poliritmico (Stile Bespoke)
// ----------------------------------------------------------------------------
void CanvasNodeRenderer_Advanced::paintCircleSequencerNode(juce::Graphics& g, MainComponent& comp, const CanvasNode& node,
                                                          const juce::Rectangle<float>& box, int seed, bool isNodeSelected, juce::Colour glow)
{
    g.setColour(MiMOLookAndFeel::paperCard);
    g.fillRoundedRectangle(box.reduced(1.0f), 8.0f);
    MiMOLookAndFeel::drawSketchBox(g, box, seed, node.crayonColour, 0.45f, glow, isNodeSelected ? 3.0f : 2.0f, false, MiMOLookAndFeel::paperCard);

    drawMuteLedLocal(g, box.getX() + 18.0f, box.getY() + 19.0f, node.isBypassed);

    g.setFont(juce::Font(13.5f, juce::Font::bold));
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.drawText(node.label, static_cast<int>(box.getX() + 30), static_cast<int>(box.getY() + 8), 160, 20, juce::Justification::centredLeft);
    g.setColour(MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font(9.5f, juce::Font::plain));
    g.drawText("4 Anelli Poliritmici Radiali", static_cast<int>(box.getX() + 30), static_cast<int>(box.getY() + 25), 140, 16, juce::Justification::centredLeft);

    juce::Rectangle<float> closeBtn(box.getRight() - 25.0f, box.getY() + 8.0f, 18.0f, 18.0f);
    MiMOLookAndFeel::drawSketchBox(g, closeBtn, seed + 99, MiMOLookAndFeel::crayonCherry, 0.40f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(10.0f, juce::Font::bold));
    g.drawText("X", closeBtn.toNearestInt(), juce::Justification::centred);

    // Cerchio Centrale Radiale
    const juce::Point<float> center(box.getCentreX() - 16.0f, box.getY() + 160.0f);
    static const float radii[] = { 90.0f, 68.0f, 48.0f, 28.0f };
    static const juce::Colour ringCols[] = { MiMOLookAndFeel::crayonSage, MiMOLookAndFeel::crayonOchre, MiMOLookAndFeel::crayonCyan, MiMOLookAndFeel::crayonCherry };

    float scanAngle = 0.0f;
    for (const auto& gn : comp.audioEngine.getGraphNodesSnapshot())
    {
        if (gn->id == node.id)
        {
            if (auto* cs = dynamic_cast<dsp::CircleSequencerNode*>(gn->processor.get()))
                scanAngle = cs->getScanAngle() * juce::MathConstants<float>::twoPi;
            break;
        }
    }

    // Disegna i 4 cerchi concentrici
    for (int r = 0; r < 4; ++r)
    {
        const float rad = radii[r];
        g.setColour(ringCols[r].withAlpha(0.35f));
        g.drawEllipse(center.x - rad, center.y - rad, rad * 2.0f, rad * 2.0f, 1.8f);

        // Disegna step su ciascun anello
        int numSteps = 4;
        for (const auto& gn : comp.audioEngine.getGraphNodesSnapshot())
        {
            if (gn->id == node.id)
            {
                if (auto* cs = dynamic_cast<dsp::CircleSequencerNode*>(gn->processor.get()))
                {
                    numSteps = cs->getRingSteps(r);
                    for (int s = 0; s < numSteps; ++s)
                    {
                        const float a = (static_cast<float>(s) / static_cast<float>(numSteps)) * juce::MathConstants<float>::twoPi - juce::MathConstants<float>::halfPi;
                        const float dotX = center.x + std::cos(a) * rad;
                        const float dotY = center.y + std::sin(a) * rad;
                        const bool active = cs->isStepActive(r, s);

                        g.setColour(active ? ringCols[r] : MiMOLookAndFeel::paperBg);
                        g.fillEllipse(dotX - 4.5f, dotY - 4.5f, 9.0f, 9.0f);
                        g.setColour(active ? MiMOLookAndFeel::fountainInk : MiMOLookAndFeel::inkMuted);
                        g.drawEllipse(dotX - 4.5f, dotY - 4.5f, 9.0f, 9.0f, 1.2f);
                    }
                }
                break;
            }
        }
    }

    // Lancetta di scansione rotante
    const float needleX = center.x + std::cos(scanAngle - juce::MathConstants<float>::halfPi) * (radii[0] + 6.0f);
    const float needleY = center.y + std::sin(scanAngle - juce::MathConstants<float>::halfPi) * (radii[0] + 6.0f);
    g.setColour(MiMOLookAndFeel::crayonCherry);
    g.drawLine(center.x, center.y, needleX, needleY, 2.2f);
    g.fillEllipse(center.x - 3.5f, center.y - 3.5f, 7.0f, 7.0f);

    // Etichette dei 4 Trigger Out a destra
    float ty = box.getY() + 70.0f;
    for (int r = 0; r < 4; ++r)
    {
        g.setColour(ringCols[r]);
        g.setFont(juce::Font(8.5f, juce::Font::bold));
        g.drawText("TRIG " + juce::String(r + 1), static_cast<int>(box.getRight() - 52), static_cast<int>(ty - 6.0f), 45, 12, juce::Justification::centredRight);
        ty += 42.0f;
    }
}

// ----------------------------------------------------------------------------
// 12.3.2: Drum Sequencer a Griglia 16 Step
// ----------------------------------------------------------------------------
void CanvasNodeRenderer_Advanced::paintDrumGridSequencerNode(juce::Graphics& g, MainComponent& comp, const CanvasNode& node,
                                                            const juce::Rectangle<float>& box, int seed, bool isNodeSelected, juce::Colour glow)
{
    g.setColour(MiMOLookAndFeel::paperCard);
    g.fillRoundedRectangle(box.reduced(1.0f), 8.0f);
    MiMOLookAndFeel::drawSketchBox(g, box, seed, node.crayonColour, 0.45f, glow, isNodeSelected ? 3.0f : 2.0f, false, MiMOLookAndFeel::paperCard);

    drawMuteLedLocal(g, box.getX() + 18.0f, box.getY() + 19.0f, node.isBypassed);

    g.setFont(juce::Font(13.5f, juce::Font::bold));
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.drawText(node.label, static_cast<int>(box.getX() + 30), static_cast<int>(box.getY() + 8), 160, 20, juce::Justification::centredLeft);
    g.setColour(MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font(9.5f, juce::Font::plain));
    g.drawText("16 Step Drum Machine", static_cast<int>(box.getX() + 30), static_cast<int>(box.getY() + 25), 140, 16, juce::Justification::centredLeft);

    juce::Rectangle<float> closeBtn(box.getRight() - 25.0f, box.getY() + 8.0f, 18.0f, 18.0f);
    MiMOLookAndFeel::drawSketchBox(g, closeBtn, seed + 99, MiMOLookAndFeel::crayonCherry, 0.40f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(10.0f, juce::Font::bold));
    g.drawText("X", closeBtn.toNearestInt(), juce::Justification::centred);

    static const char* trkNames[] = { "KICK", "SNARE", "CLAP", "HAT" };
    static const juce::Colour trkCols[] = { MiMOLookAndFeel::crayonCherry, MiMOLookAndFeel::crayonOchre, MiMOLookAndFeel::crayonSage, MiMOLookAndFeel::crayonCyan };

    int curStep = 0;
    dsp::DrumGridSequencerNode* drumSeq = nullptr;
    for (const auto& gn : comp.audioEngine.getGraphNodesSnapshot())
    {
        if (gn->id == node.id)
        {
            drumSeq = dynamic_cast<dsp::DrumGridSequencerNode*>(gn->processor.get());
            if (drumSeq != nullptr)
                curStep = drumSeq->getCurrentStep();
            break;
        }
    }

    const float startX = box.getX() + 52.0f;
    const float startY = box.getY() + 48.0f;
    const float cellW = (box.getWidth() - 95.0f) / 16.0f;
    const float cellH = 24.0f;

    for (int t = 0; t < 4; ++t)
    {
        const float cy = startY + static_cast<float>(t) * (cellH + 5.0f);

        // Label Traccia a sinistra
        g.setColour(trkCols[t]);
        g.setFont(juce::Font(9.0f, juce::Font::bold));
        g.drawText(trkNames[t], static_cast<int>(box.getX() + 8), static_cast<int>(cy + 3.0f), 40, 16, juce::Justification::centredLeft);

        for (int s = 0; s < 16; ++s)
        {
            const float cx = startX + static_cast<float>(s) * cellW;
            juce::Rectangle<float> pad(cx + 1.0f, cy, cellW - 2.0f, cellH);

            const bool active = drumSeq != nullptr ? drumSeq->isStepActive(t, s) : false;
            const bool isPlayhead = (s == curStep);

            if (active)
                g.setColour(trkCols[t].withAlpha(isPlayhead ? 1.0f : 0.75f));
            else
                g.setColour(isPlayhead ? MiMOLookAndFeel::paperBg.withAlpha(0.9f) : ((s % 4 == 0) ? juce::Colour(0xFF2A2E38) : juce::Colour(0xFF1E2129)));

            g.fillRoundedRectangle(pad, 2.5f);
            g.setColour(isPlayhead ? MiMOLookAndFeel::polaroidWhite : MiMOLookAndFeel::fountainInk);
            g.drawRoundedRectangle(pad, 2.5f, isPlayhead ? 1.8f : 0.8f);
        }

        // Label Trigger Out a destra
        g.setColour(trkCols[t]);
        g.setFont(juce::Font(8.0f, juce::Font::bold));
        g.drawText("TRIG", static_cast<int>(box.getRight() - 36), static_cast<int>(cy + 4.0f), 30, 14, juce::Justification::centredRight);
    }
}

// ----------------------------------------------------------------------------
// 12.3.3: Piano Roll Libero
// ----------------------------------------------------------------------------
void CanvasNodeRenderer_Advanced::paintPianoRollNode(juce::Graphics& g, MainComponent& comp, const CanvasNode& node,
                                                    const juce::Rectangle<float>& box, int seed, bool isNodeSelected, juce::Colour glow)
{
    g.setColour(MiMOLookAndFeel::paperCard);
    g.fillRoundedRectangle(box.reduced(1.0f), 8.0f);
    MiMOLookAndFeel::drawSketchBox(g, box, seed, node.crayonColour, 0.45f, glow, isNodeSelected ? 3.0f : 2.0f, false, MiMOLookAndFeel::paperCard);

    drawMuteLedLocal(g, box.getX() + 18.0f, box.getY() + 19.0f, node.isBypassed);

    g.setFont(juce::Font(13.5f, juce::Font::bold));
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.drawText(node.label, static_cast<int>(box.getX() + 30), static_cast<int>(box.getY() + 8), 160, 20, juce::Justification::centredLeft);
    g.setColour(MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font(9.5f, juce::Font::plain));
    g.drawText("Piano Roll Melodico 16 Step", static_cast<int>(box.getX() + 30), static_cast<int>(box.getY() + 25), 150, 16, juce::Justification::centredLeft);

    juce::Rectangle<float> closeBtn(box.getRight() - 25.0f, box.getY() + 8.0f, 18.0f, 18.0f);
    MiMOLookAndFeel::drawSketchBox(g, closeBtn, seed + 99, MiMOLookAndFeel::crayonCherry, 0.40f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(10.0f, juce::Font::bold));
    g.drawText("X", closeBtn.toNearestInt(), juce::Justification::centred);

    int curStep = 0;
    dsp::PianoRollNode* prNode = nullptr;
    for (const auto& gn : comp.audioEngine.getGraphNodesSnapshot())
    {
        if (gn->id == node.id)
        {
            prNode = dynamic_cast<dsp::PianoRollNode*>(gn->processor.get());
            if (prNode != nullptr)
                curStep = prNode->getCurrentStep();
            break;
        }
    }

    const float startX = box.getX() + 34.0f;
    const float startY = box.getY() + 46.0f;
    const float gridW = box.getWidth() - 65.0f;
    const float cellW = gridW / 16.0f;
    const float cellH = 11.5f;

    static const char* noteLabels[] = { "B", "A#", "A", "G#", "G", "F#", "F", "E", "D#", "D", "C#", "C" };
    for (int r = 0; r < 12; ++r)
    {
        const int noteIdx = 11 - r;
        const float ny = startY + static_cast<float>(r) * cellH;

        g.setColour(MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font(8.0f, juce::Font::plain));
        g.drawText(noteLabels[r], static_cast<int>(box.getX() + 6), static_cast<int>(ny), 24, static_cast<int>(cellH), juce::Justification::centredRight);

        for (int s = 0; s < 16; ++s)
        {
            const float nx = startX + static_cast<float>(s) * cellW;
            juce::Rectangle<float> cell(nx + 0.5f, ny + 0.5f, cellW - 1.0f, cellH - 1.0f);

            const bool active = prNode != nullptr ? prNode->isNoteActive(noteIdx, s) : false;
            const bool isPlayhead = (s == curStep);

            if (active)
                g.setColour(MiMOLookAndFeel::crayonCyan.withAlpha(isPlayhead ? 1.0f : 0.85f));
            else
                g.setColour(isPlayhead ? MiMOLookAndFeel::crayonCyan.withAlpha(0.20f) : ((s % 4 == 0) ? juce::Colour(0xFF262B34) : juce::Colour(0xFF1D2026)));

            g.fillRect(cell);
        }
    }

    // Playhead linea verticale
    const float phX = startX + static_cast<float>(curStep) * cellW + cellW * 0.5f;
    g.setColour(MiMOLookAndFeel::crayonCherry);
    g.drawLine(phX, startY, phX, startY + 12.0f * cellH, 1.5f);
}

} // namespace mimo
