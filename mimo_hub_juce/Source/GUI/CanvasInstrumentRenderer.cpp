#include "CanvasRenderer.h"
#include "PluginBridgeUi.h"
#include "ScriptNodeUi.h"
#include "MainComponent.h"
#include "MiMOLookAndFeel.h"
#include "ThemeManager.h"
#include "../Audio/Modules/Instruments/MiMOSoundBank.h"
#include <algorithm>
#include <cmath>

namespace mimo
{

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

    if (isLfo)
    {
        const juce::Colour lfoCol = node.crayonColour.isTransparent() ? MiMOLookAndFeel::familyTempo : node.crayonColour;
        MiMOLookAndFeel::drawNeutralFamilyCard(g, box, seed, ModuleFamily::TempoBuddy, lfoCol,
                                               node.isBypassed, isNodeSelected, glow);

        juce::Rectangle<float> badge(box.getX() + 10.0f, box.getY() + 8.0f, 64.0f, 18.0f);
        g.setColour(lfoCol.withAlpha(0.22f)); g.fillRoundedRectangle(badge, 4.0f);
        g.setColour(lfoCol); g.setFont(juce::Font(9.0f, juce::Font::bold));
        g.drawText("LFO CV", badge.toNearestInt(), juce::Justification::centred);

        g.setColour(MiMOLookAndFeel::fountainInk); g.setFont(juce::Font(13.5f, juce::Font::bold));
        g.drawText(node.label, static_cast<int>(badge.getRight() + 8.0f), static_cast<int>(box.getY() + 8), 135, 18, juce::Justification::centredLeft);
        g.setColour(MiMOLookAndFeel::inkMuted); g.setFont(juce::Font(10.0f, juce::Font::plain));
        g.drawText(node.subtitle, static_cast<int>(box.getX() + 10), static_cast<int>(box.getY() + 28), 160, 14, juce::Justification::centredLeft);

        juce::Rectangle<float> ledBtn(box.getRight() - 48.0f, box.getY() + 8.0f, 18.0f, 18.0f);
        g.setColour(node.isBypassed ? juce::Colour(0xFF3E352F) : MiMOLookAndFeel::familyMix.darker(0.35f));
        g.fillRoundedRectangle(ledBtn, 5.0f);
        g.setColour(MiMOLookAndFeel::fountainInk); g.drawRoundedRectangle(ledBtn, 5.0f, 1.4f);
        g.setColour(node.isBypassed ? juce::Colour(0xFF888888) : MiMOLookAndFeel::familyMix);
        g.fillEllipse(ledBtn.getCentreX() - 3.5f, ledBtn.getCentreY() - 3.5f, 7.0f, 7.0f);

        juce::Rectangle<float> closeBtn(box.getRight() - 25.0f, box.getY() + 8.0f, 18.0f, 18.0f);
        MiMOLookAndFeel::drawSketchBox(g, closeBtn, seed + 99, MiMOLookAndFeel::crayonCherry, 0.40f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(9.5f, juce::Font::bold));
        g.drawText("X", closeBtn.toNearestInt(), juce::Justification::centred);

        g.setColour(MiMOLookAndFeel::familyTempo); g.setFont(juce::Font(8.5f, juce::Font::bold));
        g.drawText("CV", static_cast<int>(box.getRight() - 32), static_cast<int>(box.getY() + 25), 22, 14, juce::Justification::centredRight);
        g.drawText("TRIG", static_cast<int>(box.getRight() - 38), static_cast<int>(box.getY() + 59), 28, 14, juce::Justification::centredRight);
    }
    else
    {
        const bool showTrigMode = CanvasGraphHelper::supportsTriggerModeSelector(node.id);
        const int titleRightPad = showTrigMode ? 122 : 58;
        const auto fam = ThemeManager::classifyNodeFamily(node);
        MiMOLookAndFeel::drawNeutralFamilyCard(g, box, seed, fam, node.crayonColour,
                                               node.isBypassed, isNodeSelected, glow);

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

    for (const auto& kh : comp.collectCanvasKnobs())
    {
        if (kh.nodeId != node.id) continue;
        for (const auto& p : node.directParams)
        {
            if (p.key != kh.paramKey) continue;
            bool isModulated = false; juce::Colour modCol = MiMOLookAndFeel::crayonCyan;
            for (const auto& c : comp.cables)
                if (c.targetNodeId == node.id && (c.targetPinId == ("mod:" + p.key) || c.targetPinId == ("param:direct." + p.key))) { isModulated = true; modCol = c.colour; break; }
            if (p.controlStyle == KnobParam::ControlStyle::ToggleButton)
                MiMOLookAndFeel::drawCrayonToggleButton(g, kh.worldBounds, p.getNormalized() >= 0.5f, isLfo ? juce::Colour(0xFFF59E42) : node.crayonColour, p.label, (node.id + p.key).hashCode(), isModulated, modCol);
            else if (p.controlStyle == KnobParam::ControlStyle::Fader)
                MiMOLookAndFeel::drawCrayonFader(g, kh.worldBounds, p.getNormalized(), isLfo ? juce::Colour(0xFFF59E42) : node.crayonColour, p.label, p.getFormattedValue(), (node.id + p.key).hashCode(), isModulated, modCol);
            else
                MiMOLookAndFeel::drawCrayonKnob(g, kh.worldBounds, p.getNormalized(), isLfo ? juce::Colour(0xFFF59E42) : node.crayonColour, p.label, p.getFormattedValue(), (node.id + p.key).hashCode(), isModulated, modCol);
        }
    }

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

} // namespace mimo
