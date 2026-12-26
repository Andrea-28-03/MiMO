#include "CanvasNodeRenderer_Advanced.h"
#include "MainComponent.h"
#include "MiMOLookAndFeel.h"
#include "QwertyKeyboardController.h"
#include "../Audio/Modules/Utilities/AdvancedSequencerUnits.h"
#include "../Audio/Modules/Utilities/BuddyBpmNode.h"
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
    MiMOLookAndFeel::drawNeutralFamilyCard(g, box, seed, ModuleFamily::InputSensor, node.crayonColour,
                                           node.isBypassed, isNodeSelected, glow);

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

    // Sezione Stato Connessione MIDI / Tastiera PC
    const bool pcConnected = node.pcKeyboardMode && QwertyKeyboardController::isMidiKeyboardConnectedToMixer(comp, node.id);
    juce::Colour statusCol = MiMOLookAndFeel::inkMuted;
    juce::String statusLabel = "Stato: " + comp.midiStatusText;
    if (node.pcKeyboardMode)
    {
        if (pcConnected)
        {
            statusCol = MiMOLookAndFeel::crayonSage;
            statusLabel = juce::String::fromUTF8("Tastiera PC attiva (A-P \xc2\xb7 Z/X C") + juce::String(comp.qwertyOctave) + ")";
        }
        else
        {
            statusCol = MiMOLookAndFeel::crayonOchre;
            statusLabel = "Collega al Mixer per suonare";
        }
    }
    else
    {
        if (comp.midiConnState == MainComponent::MidiConnState::Connected) statusCol = MiMOLookAndFeel::crayonSage;
        else if (comp.midiConnState == MainComponent::MidiConnState::Connecting) statusCol = MiMOLookAndFeel::crayonOchre;
        else if (comp.midiConnState == MainComponent::MidiConnState::Error) statusCol = MiMOLookAndFeel::crayonCherry;
    }

    juce::Rectangle<float> statusRow(box.getX() + 12.0f, box.getY() + 42.0f, box.getWidth() - 52.0f, 18.0f);
    g.setColour(statusCol.withAlpha(0.14f));
    g.fillRoundedRectangle(statusRow, 4.0f);
    g.setColour(statusCol);
    g.drawRoundedRectangle(statusRow, 4.0f, 1.0f);
    g.fillEllipse(statusRow.getX() + 6.0f, statusRow.getCentreY() - 3.5f, 7.0f, 7.0f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(9.5f, juce::Font::bold));
    g.drawText(statusLabel,
               static_cast<int>(statusRow.getX() + 17.0f), static_cast<int>(statusRow.getY()),
               static_cast<int>(statusRow.getWidth() - 22.0f), static_cast<int>(statusRow.getHeight()),
               juce::Justification::centredLeft, true);

    // Tendina Selezione Modulo / Dispositivo MIDI
    juce::Rectangle<float> dropdownBox(box.getX() + 12.0f, box.getY() + 64.0f, box.getWidth() - 52.0f, 22.0f);
    MiMOLookAndFeel::drawSketchBox(g, dropdownBox, seed + 17, MiMOLookAndFeel::crayonLilac, 0.25f, juce::Colours::transparentBlack, 1.3f, false, MiMOLookAndFeel::paperBg);
    juce::String devLabel;
    if (node.pcKeyboardMode)
    {
        devLabel = comp.selectedMidiDeviceName.isNotEmpty()
            ? ("Tastiera PC + " + comp.selectedMidiDeviceName)
            : "Tastiera PC (QWERTY)";
    }
    else
    {
        devLabel = comp.selectedMidiDeviceName.isNotEmpty()
            ? comp.selectedMidiDeviceName
            : "Seleziona dispositivo MIDI...";
    }
    g.setColour((node.pcKeyboardMode || comp.selectedMidiDeviceName.isNotEmpty()) ? MiMOLookAndFeel::fountainInk : MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font(10.0f, juce::Font::bold));
    g.drawText(devLabel, static_cast<int>(dropdownBox.getX() + 8.0f), static_cast<int>(dropdownBox.getY()),
               static_cast<int>(dropdownBox.getWidth() - 26.0f), static_cast<int>(dropdownBox.getHeight()),
               juce::Justification::centredLeft, true);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.drawText("v", static_cast<int>(dropdownBox.getRight() - 20.0f), static_cast<int>(dropdownBox.getY()),
               16, static_cast<int>(dropdownBox.getHeight()), juce::Justification::centred);

    // Display Ultima Nota Ricevuta
    int midiNote = 48;
    float activePitchCv = 0.25f;
    int activeVelPct = 85;
    if (node.directParams.size() >= 2)
    {
        midiNote = juce::jlimit(0, 127, juce::roundToInt(node.directParams[0].value));
        activePitchCv = juce::jlimit(0.0f, 1.0f, node.directParams[1].value);
        if (node.directParams.size() >= 3)
            activeVelPct = juce::roundToInt(node.directParams[2].value * 100.0f);
    }
    const int activeSemi = midiNote % 12;
    auto isSemitoneHeldOnPc = [&](int semi) -> bool
    {
        if (!pcConnected)
            return false;
        for (int qi = 0; qi < 16; ++qi)
        {
            if (comp.qwertyActiveNotes[qi] >= 0 && (comp.qwertyActiveNotes[qi] % 12) == semi)
                return true;
        }
        return false;
    };
    const int octave = (midiNote / 12) - 1;
    static const char* noteNames[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const juce::String dispTxt = "NOTA: " + juce::String(noteNames[activeSemi]) + juce::String(octave) + " (" + juce::String(midiNote)
                               + ") | VEL: " + juce::String(activeVelPct) + "% | CV: " + juce::String(activePitchCv, 2);

    juce::Rectangle<float> noteBox(box.getX() + 12.0f, box.getY() + 90.0f, box.getWidth() - 52.0f, 20.0f);
    g.setColour(MiMOLookAndFeel::paperBg);
    g.fillRoundedRectangle(noteBox, 3.0f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.drawRoundedRectangle(noteBox, 3.0f, 1.0f);
    g.setFont(juce::Font(9.5f, juce::Font::bold));
    g.drawText(dispTxt, noteBox.toNearestInt(), juce::Justification::centred);

    // Mini-Tastiera Interattiva a 1 Ottava (7 tasti bianchi, 5 neri)
    const float kbdX = box.getX() + 14.0f;
    const float kbdY = box.getY() + 116.0f;
    const float kbdW = box.getWidth() - 54.0f;
    const float kbdH = 56.0f;
    const float whiteW = kbdW / 7.0f;
    static const int whiteSemitones[7] = { 0, 2, 4, 5, 7, 9, 11 };

    // Tasti bianchi
    for (int w = 0; w < 7; ++w)
    {
        const bool isActiveKey = (activeSemi == whiteSemitones[w]) || isSemitoneHeldOnPc(whiteSemitones[w]);
        juce::Rectangle<float> wk(kbdX + static_cast<float>(w) * whiteW, kbdY, whiteW - 1.0f, kbdH);
        g.setColour(isActiveKey ? MiMOLookAndFeel::crayonCyan : MiMOLookAndFeel::polaroidWhite);
        g.fillRoundedRectangle(wk, 2.5f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.drawRoundedRectangle(wk, 2.5f, isActiveKey ? 1.8f : 1.0f);
    }
    // Tasti neri (C#, D#, F#, G#, A#)
    static const int blackIndices[5] = { 0, 1, 3, 4, 5 };
    static const int blackSemitones[5] = { 1, 3, 6, 8, 10 };
    const float blackW = whiteW * 0.65f;
    const float blackH = kbdH * 0.60f;
    for (int bIdx = 0; bIdx < 5; ++bIdx)
    {
        const int bi = blackIndices[bIdx];
        const bool isActiveKey = (activeSemi == blackSemitones[bIdx]) || isSemitoneHeldOnPc(blackSemitones[bIdx]);
        const float bx = kbdX + static_cast<float>(bi + 1) * whiteW - blackW * 0.5f;
        juce::Rectangle<float> bk(bx, kbdY, blackW, blackH);
        g.setColour(isActiveKey ? MiMOLookAndFeel::crayonCherry : juce::Colour(0xFF22252C));
        g.fillRoundedRectangle(bk, 2.0f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.drawRoundedRectangle(bk, 2.0f, isActiveKey ? 1.5f : 0.8f);
    }

    // Etichette compatte dei pin sul lato destro (Audio, MIDI, Trigger, Pitch CV, Gate, Velocity)
    static const char* kbdPinLabels[6] = { "AUD", "MIDI", "TRG", "CV", "GAT", "VEL" };
    static const float kbdPinY[6] = { 38.0f, 64.0f, 90.0f, 116.0f, 142.0f, 168.0f };
    g.setFont(juce::Font(8.0f, juce::Font::bold));
    g.setColour(MiMOLookAndFeel::inkMuted);
    for (int pi = 0; pi < 6; ++pi)
    {
        g.drawText(kbdPinLabels[pi],
                   static_cast<int>(box.getRight() - 36.0f), static_cast<int>(box.getY() + kbdPinY[pi] - 7.0f),
                   28, 14, juce::Justification::centredRight);
    }
}

// ----------------------------------------------------------------------------
// 12.2.4: Controller MIDI Macro (Fader & Knobs)
// ----------------------------------------------------------------------------
void CanvasNodeRenderer_Advanced::paintMidiControllerNode(juce::Graphics& g, MainComponent& comp, const CanvasNode& node,
                                                         const juce::Rectangle<float>& box, int seed, bool isNodeSelected, juce::Colour glow)
{
    juce::ignoreUnused(comp);
    MiMOLookAndFeel::drawNeutralFamilyCard(g, box, seed, ModuleFamily::InputSensor, node.crayonColour,
                                           node.isBypassed, isNodeSelected, glow);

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
    MiMOLookAndFeel::drawNeutralFamilyCard(g, box, seed, ModuleFamily::MixOutput, node.crayonColour,
                                           node.isBypassed, isNodeSelected, glow);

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
    MiMOLookAndFeel::drawNeutralFamilyCard(g, box, seed, ModuleFamily::TempoBuddy, node.crayonColour,
                                           node.isBypassed, isNodeSelected, glow);

    drawMuteLedLocal(g, box.getX() + 18.0f, box.getY() + 19.0f, node.isBypassed);

    g.setFont(juce::Font(13.5f, juce::Font::bold));
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.drawText(node.label, static_cast<int>(box.getX() + 30), static_cast<int>(box.getY() + 8), static_cast<int>(box.getWidth() - 122), 20, juce::Justification::centredLeft);
    g.setColour(MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font(9.5f, juce::Font::plain));
    g.drawText(juce::String(juce::CharPointer_UTF8("4 Anelli Poliritmici • Punti Dinamici")), static_cast<int>(box.getX() + 30), static_cast<int>(box.getY() + 25), 195, 16, juce::Justification::centredLeft);

    // Selettore [IN: STP | IN: RST] su trigger:in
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
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(10.0f, juce::Font::bold));
    g.drawText("X", closeBtn.toNearestInt(), juce::Justification::centred);

    // Cerchio Centrale Radiale
    const juce::Point<float> center(box.getX() + 115.0f, box.getY() + 155.0f);
    static const float radii[] = { 90.0f, 68.0f, 48.0f, 28.0f };
    static const juce::Colour ringCols[] = { MiMOLookAndFeel::crayonSage, MiMOLookAndFeel::crayonOchre, MiMOLookAndFeel::crayonCyan, MiMOLookAndFeel::crayonCherry };

    float scanAngle = 0.0f;
    dsp::CircleSequencerNode* csNode = nullptr;

    for (const auto& gn : comp.audioEngine.getGraphNodesSnapshot())
    {
        if (gn->id == node.id)
        {
            if (auto* cs = dynamic_cast<dsp::CircleSequencerNode*>(gn->processor.get()))
            {
                csNode = cs;
                scanAngle = cs->getScanAngle() * juce::MathConstants<float>::twoPi;
            }
            break;
        }
    }

    const float normPhase = (scanAngle / juce::MathConstants<float>::twoPi);

    // Disegna i 4 cerchi concentrici con traccia cliccabile
    for (int r = 0; r < 4; ++r)
    {
        const float rad = radii[r];
        g.setColour(ringCols[r].withAlpha(0.32f));
        g.drawEllipse(center.x - rad, center.y - rad, rad * 2.0f, rad * 2.0f, 2.0f);

        // Disegna step su ciascun anello
        const int numSteps = csNode != nullptr ? csNode->getRingSteps(r) : (4 - r);
        const int activePlayStep = (numSteps > 0) ? (static_cast<int>(normPhase * static_cast<float>(numSteps)) % numSteps) : -1;

        for (int s = 0; s < numSteps; ++s)
        {
            const float a = (static_cast<float>(s) / static_cast<float>(numSteps)) * juce::MathConstants<float>::twoPi - juce::MathConstants<float>::halfPi;
            const float dotX = center.x + std::cos(a) * rad;
            const float dotY = center.y + std::sin(a) * rad;
            const bool active = csNode != nullptr ? csNode->isStepActive(r, s) : (s == 0);

            // Halo pulsante quando la testina attraversa lo step
            if (active && activePlayStep == s)
            {
                g.setColour(ringCols[r].brighter(0.40f).withAlpha(0.70f));
                g.fillEllipse(dotX - 7.5f, dotY - 7.5f, 15.0f, 15.0f);
            }

            g.setColour(active ? ringCols[r] : MiMOLookAndFeel::paperBg);
            g.fillEllipse(dotX - 5.0f, dotY - 5.0f, 10.0f, 10.0f);
            g.setColour(active ? MiMOLookAndFeel::fountainInk : ringCols[r].withAlpha(0.55f));
            g.drawEllipse(dotX - 5.0f, dotY - 5.0f, 10.0f, 10.0f, active ? 1.4f : 1.0f);
        }
    }

    // Lancetta di scansione rotante
    const float needleX = center.x + std::cos(scanAngle - juce::MathConstants<float>::halfPi) * (radii[0] + 6.0f);
    const float needleY = center.y + std::sin(scanAngle - juce::MathConstants<float>::halfPi) * (radii[0] + 6.0f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.drawLine(center.x, center.y, needleX, needleY, 2.0f);
    g.setColour(MiMOLookAndFeel::crayonCherry);
    g.fillEllipse(center.x - 3.5f, center.y - 3.5f, 7.0f, 7.0f);

    // Colonna di controllo rapida a destra: Selettore Step per ciascun Cerchio [-] [n pt] [+]
    const float ctrlX = std::max(box.getX() + 215.0f, box.getRight() - 102.0f);

    for (int r = 0; r < 4; ++r)
    {
        const float y0 = box.getY() + 54.0f + static_cast<float>(r) * 48.0f;
        const int numSteps = csNode != nullptr ? csNode->getRingSteps(r) : 4;

        // Badge etichetta trigger
        juce::Rectangle<float> trgPill(ctrlX, y0, 56.0f, 15.0f);
        MiMOLookAndFeel::drawSketchBox(g, trgPill, seed + r * 10, ringCols[r], 0.25f);
        g.setColour(juce::Colour(0xFFFF7A18).darker(0.25f));
        g.setFont(juce::Font(9.0f, juce::Font::bold));
        g.drawText("TRIG R" + juce::String(r + 1), trgPill.toNearestInt(), juce::Justification::centred);

        // Pulsanti interattivi - / n pt / +
        juce::Rectangle<float> minusBtn(ctrlX, y0 + 18.0f, 18.0f, 19.0f);
        juce::Rectangle<float> countBadge(ctrlX + 21.0f, y0 + 18.0f, 38.0f, 19.0f);
        juce::Rectangle<float> plusBtn(ctrlX + 62.0f, y0 + 18.0f, 18.0f, 19.0f);

        // Tasto [-]
        MiMOLookAndFeel::drawSketchBox(g, minusBtn, seed + r * 10 + 1, MiMOLookAndFeel::paperBg, 0.40f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(11.0f, juce::Font::bold));
        g.drawText("-", minusBtn.toNearestInt(), juce::Justification::centred);

        // Badge contatore step [n pt]
        MiMOLookAndFeel::drawSketchBox(g, countBadge, seed + r * 10 + 2, ringCols[r].withAlpha(0.20f), 0.40f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(9.5f, juce::Font::bold));
        g.drawText(juce::String(numSteps) + " pt", countBadge.toNearestInt(), juce::Justification::centred);

        // Tasto [+] (accentuato)
        MiMOLookAndFeel::drawSketchBox(g, plusBtn, seed + r * 10 + 3, ringCols[r], 0.45f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(11.0f, juce::Font::bold));
        g.drawText("+", plusBtn.toNearestInt(), juce::Justification::centred);
    }

    // Suggerimento visivo in basso
    g.setColour(MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font(8.5f, juce::Font::italic));
    g.drawText("Clicca [+] o sull'anello per aggiungere punti al cerchio", static_cast<int>(box.getX() + 15), static_cast<int>(box.getBottom() - 20), static_cast<int>(box.getWidth() - 30), 16, juce::Justification::centredLeft);
}

// ----------------------------------------------------------------------------
// 12.3.2: Drum Sequencer a Griglia 16 Step
// ----------------------------------------------------------------------------
void CanvasNodeRenderer_Advanced::paintDrumGridSequencerNode(juce::Graphics& g, MainComponent& comp, const CanvasNode& node,
                                                            const juce::Rectangle<float>& box, int seed, bool isNodeSelected, juce::Colour glow)
{
    MiMOLookAndFeel::drawNeutralFamilyCard(g, box, seed, ModuleFamily::TempoBuddy, node.crayonColour,
                                           node.isBypassed, isNodeSelected, glow);

    drawMuteLedLocal(g, box.getX() + 18.0f, box.getY() + 19.0f, node.isBypassed);

    g.setFont(juce::Font(13.5f, juce::Font::bold));
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.drawText(node.label, static_cast<int>(box.getX() + 30), static_cast<int>(box.getY() + 8), static_cast<int>(box.getWidth() - 122), 20, juce::Justification::centredLeft);
    g.setColour(MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font(9.5f, juce::Font::plain));
    g.drawText("Drum Machine a Griglia", static_cast<int>(box.getX() + 30), static_cast<int>(box.getY() + 25), 140, 16, juce::Justification::centredLeft);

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

    const int activeSteps = (drumSeq != nullptr) ? juce::jlimit(1, 64, drumSeq->getSteps()) : 16;
    const float startX = box.getX() + 52.0f;
    const float startY = box.getY() + 48.0f;
    const float cellW = (box.getWidth() - 95.0f) / static_cast<float>(activeSteps);
    const float cellH = 24.0f;

    for (int t = 0; t < 4; ++t)
    {
        const float cy = startY + static_cast<float>(t) * (cellH + 5.0f);

        // Label Traccia a sinistra
        g.setColour(trkCols[t]);
        g.setFont(juce::Font(9.0f, juce::Font::bold));
        g.drawText(trkNames[t], static_cast<int>(box.getX() + 8), static_cast<int>(cy + 3.0f), 40, 16, juce::Justification::centredLeft);

        for (int s = 0; s < activeSteps; ++s)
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

        // Label Trigger Out a destra (sincronizzate coi 4 Rombi Arancio)
        static const char* outTags[] = { "KCK", "SNR", "CLP", "HAT" };
        g.setColour(juce::Colour(0xFFFF7A18));
        g.setFont(juce::Font(8.0f, juce::Font::bold));
        g.drawText(outTags[t], static_cast<int>(box.getRight() - 36), static_cast<int>(cy + 4.0f), 28, 14, juce::Justification::centredRight);
    }
}

// ----------------------------------------------------------------------------
// 12.3.3: Piano Roll Libero
// ----------------------------------------------------------------------------
void CanvasNodeRenderer_Advanced::paintPianoRollNode(juce::Graphics& g, MainComponent& comp, const CanvasNode& node,
                                                    const juce::Rectangle<float>& box, int seed, bool isNodeSelected, juce::Colour glow)
{
    MiMOLookAndFeel::drawNeutralFamilyCard(g, box, seed, ModuleFamily::TempoBuddy, node.crayonColour,
                                           node.isBypassed, isNodeSelected, glow);

    drawMuteLedLocal(g, box.getX() + 18.0f, box.getY() + 19.0f, node.isBypassed);

    g.setFont(juce::Font(13.5f, juce::Font::bold));
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.drawText(node.label, static_cast<int>(box.getX() + 30), static_cast<int>(box.getY() + 8), static_cast<int>(box.getWidth() - 122), 20, juce::Justification::centredLeft);
    g.setColour(MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font(9.5f, juce::Font::plain));
    g.drawText("Piano Roll Melodico", static_cast<int>(box.getX() + 30), static_cast<int>(box.getY() + 25), 150, 16, juce::Justification::centredLeft);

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

    const int activeSteps = (prNode != nullptr) ? juce::jlimit(1, 64, prNode->getSteps()) : 16;
    const float startX = box.getX() + 34.0f;
    const float startY = box.getY() + 46.0f;
    const float gridW = box.getWidth() - 65.0f;
    const float cellW = gridW / static_cast<float>(activeSteps);
    const float cellH = 11.5f;

    static const char* noteLabels[] = { "B", "A#", "A", "G#", "G", "F#", "F", "E", "D#", "D", "C#", "C" };
    for (int r = 0; r < 12; ++r)
    {
        const int noteIdx = 11 - r;
        const float ny = startY + static_cast<float>(r) * cellH;

        g.setColour(MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font(8.0f, juce::Font::plain));
        g.drawText(noteLabels[r], static_cast<int>(box.getX() + 6), static_cast<int>(ny), 24, static_cast<int>(cellH), juce::Justification::centredRight);

        for (int s = 0; s < activeSteps; ++s)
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

    // Etichette uscite MIDI / TRG / CV / GATE sul bordo destro
    g.setFont(juce::Font(7.5f, juce::Font::bold));
    g.setColour(MiMOLookAndFeel::crayonLilac.darker(0.25f));
    g.drawText("MIDI", static_cast<int>(box.getRight() - 32), static_cast<int>(box.getY() + 27), 24, 14, juce::Justification::centredRight);
    g.setColour(juce::Colour(0xFFFF7A18));
    g.drawText("TRG", static_cast<int>(box.getRight() - 32), static_cast<int>(box.getY() + 61), 24, 14, juce::Justification::centredRight);
    g.setColour(MiMOLookAndFeel::crayonCyan.darker(0.25f));
    g.drawText("CV", static_cast<int>(box.getRight() - 32), static_cast<int>(box.getY() + 95), 24, 14, juce::Justification::centredRight);
    g.setColour(MiMOLookAndFeel::crayonSage.darker(0.25f));
    g.drawText("GATE", static_cast<int>(box.getRight() - 32), static_cast<int>(box.getY() + 129), 24, 14, juce::Justification::centredRight);
}


// ----------------------------------------------------------------------------
// Buddy Master BPM & Clock Sync Node ("buddy-bpm")
// ----------------------------------------------------------------------------
void CanvasNodeRenderer_Advanced::paintBuddyBpmNode(juce::Graphics& g, MainComponent& comp, const CanvasNode& node,
                                                   const juce::Rectangle<float>& box, int seed, bool isNodeSelected, juce::Colour glow)
{
    MiMOLookAndFeel::drawNeutralFamilyCard(g, box, seed, ModuleFamily::TempoBuddy, MiMOLookAndFeel::crayonOchre,
                                           node.isBypassed, isNodeSelected, glow);

    // 1. Header: Badge "BPM" + Beat LED + Titolo + Close [X]
    juce::Rectangle<float> badge(box.getX() + 10.0f, box.getY() + 10.0f, 36.0f, 20.0f);
    MiMOLookAndFeel::drawSketchBox(g, badge, seed + 1, MiMOLookAndFeel::crayonOchre, 0.55f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(10.5f, juce::Font::bold));
    g.drawText("BPM", badge.toNearestInt(), juce::Justification::centred);

    // Calcolo stato fase battito dal processore
    float beatPhase = 0.0f;
    for (const auto& gn : comp.audioEngine.getGraphNodesSnapshot())
    {
        if (gn->id == node.id)
        {
            if (auto* bNode = dynamic_cast<dsp::BuddyBpmNode*>(gn->processor.get()))
                beatPhase = bNode->getBeatPhase();
            break;
        }
    }
    const bool isBeatFlash = (beatPhase < 0.22f);

    // LED Beat indicatore a tempo
    const float ledX = box.getX() + 56.0f;
    const float ledY = box.getY() + 20.0f;
    const juce::Rectangle<float> ledRect(ledX - 5.5f, ledY - 5.5f, 11.0f, 11.0f);
    if (isBeatFlash)
    {
        g.setColour(MiMOLookAndFeel::crayonOchre.withAlpha(0.65f));
        g.fillEllipse(ledRect.expanded(3.5f));
        g.setColour(juce::Colour(0xFFFFF9C4));
        g.fillEllipse(ledRect);
        g.setColour(juce::Colours::white);
        g.fillEllipse(ledX - 2.5f, ledY - 2.5f, 5.0f, 5.0f);
    }
    else
    {
        g.setColour(juce::Colour(0xFF261C08));
        g.fillEllipse(ledRect);
        g.setColour(juce::Colour(0xFF7A6520));
        g.drawEllipse(ledRect, 1.2f);
        g.setColour(juce::Colour(0xFF524010));
        g.fillEllipse(ledRect.reduced(2.0f));
    }

    // Titolo e sottotitolo
    g.setFont(juce::Font(13.0f, juce::Font::bold));
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.drawText("Buddy Master BPM", static_cast<int>(box.getX() + 68), static_cast<int>(box.getY() + 8), 135, 20, juce::Justification::centredLeft);
    g.setFont(juce::Font(9.5f, juce::Font::plain));
    g.setColour(MiMOLookAndFeel::inkMuted);
    g.drawText("Master Tempo & Clock Sync", static_cast<int>(box.getX() + 68), static_cast<int>(box.getY() + 24), 135, 16, juce::Justification::centredLeft);

    // Tasto Chiudi [X]
    juce::Rectangle<float> closeBtn(box.getRight() - 25.0f, box.getY() + 8.0f, 18.0f, 18.0f);
    MiMOLookAndFeel::drawSketchBox(g, closeBtn, seed + 99, MiMOLookAndFeel::crayonCherry, 0.40f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(10.0f, juce::Font::bold));
    g.drawText("X", closeBtn.toNearestInt(), juce::Justification::centred);

    // Estrazione BPM corrente dal nodo
    float curBpm = 120.0f;
    for (const auto& p : node.directParams)
        if (p.key == "bpm") { curBpm = p.value; break; }

    // 2. Sinistra: Manopola Crayon Potenziometro
    const juce::Rectangle<float> knobBox(box.getX() + 12.0f, box.getY() + 44.0f, 78.0f, 102.0f);
    const float normBpm = juce::jlimit(0.0f, 1.0f, (curBpm - 30.0f) / 270.0f);
    MiMOLookAndFeel::drawCrayonKnob(g, knobBox, normBpm, MiMOLookAndFeel::crayonOchre, "TEMPO",
                                  juce::String(juce::roundToInt(curBpm)), seed + 3);

    // 3. Destra: Schermo Digitale LCD con Frecce [<] e [>]
    const juce::Rectangle<float> leftArrow(box.getX() + 98.0f, box.getY() + 50.0f, 26.0f, 40.0f);
    const juce::Rectangle<float> lcdScreen(box.getX() + 128.0f, box.getY() + 50.0f, 82.0f, 40.0f);
    const juce::Rectangle<float> rightArrow(box.getX() + 214.0f, box.getY() + 50.0f, 26.0f, 40.0f);

    // Freccia Sinistra [<] (diminuisce)
    MiMOLookAndFeel::drawSketchBox(g, leftArrow, seed + 10, MiMOLookAndFeel::crayonOchre, 0.35f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(14.0f, juce::Font::bold));
    g.drawText("<", leftArrow.toNearestInt(), juce::Justification::centred);

    // Display LCD Digitale
    const bool isEditing = (comp.editingBpmNodeId == node.id);
    g.setColour(juce::Colour(0xFF11141C));
    g.fillRoundedRectangle(lcdScreen, 4.0f);

    if (isEditing)
    {
        g.setColour(MiMOLookAndFeel::crayonCherry.withAlpha(0.60f));
        g.drawRoundedRectangle(lcdScreen.expanded(2.0f), 4.0f, 2.0f);
    }
    MiMOLookAndFeel::drawSketchBox(g, lcdScreen, seed + 11,
                                  isEditing ? MiMOLookAndFeel::crayonCherry : MiMOLookAndFeel::crayonOchre,
                                  isEditing ? 0.30f : 0.15f,
                                  isEditing ? MiMOLookAndFeel::crayonCherry : juce::Colours::transparentBlack);

    if (isEditing)
    {
        const bool blink = ((juce::Time::getMillisecondCounter() / 450) % 2 == 0);
        g.setColour(MiMOLookAndFeel::crayonOchre);
        g.setFont(juce::Font(15.0f, juce::Font::bold));
        g.drawText(comp.editingBpmText + (blink ? "|" : ""), lcdScreen.toNearestInt(), juce::Justification::centred);
    }
    else
    {
        g.setColour(MiMOLookAndFeel::crayonOchre);
        g.setFont(juce::Font(14.5f, juce::Font::bold));
        g.drawText(juce::String(juce::roundToInt(curBpm)) + " BPM",
                   static_cast<int>(lcdScreen.getX()), static_cast<int>(lcdScreen.getY() + 5),
                   static_cast<int>(lcdScreen.getWidth()), 20, juce::Justification::centred);

        g.setColour(MiMOLookAndFeel::inkMuted.withAlpha(0.65f));
        g.setFont(juce::Font(8.0f, juce::Font::plain));
        g.drawText("(clicca)", static_cast<int>(lcdScreen.getX()), static_cast<int>(lcdScreen.getBottom() - 14),
                   static_cast<int>(lcdScreen.getWidth()), 12, juce::Justification::centred);
    }

    // Freccia Destra [>] (aumenta)
    MiMOLookAndFeel::drawSketchBox(g, rightArrow, seed + 12, MiMOLookAndFeel::crayonOchre, 0.35f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(14.0f, juce::Font::bold));
    g.drawText(">", rightArrow.toNearestInt(), juce::Justification::centred);

    // 4. Barra metronomo ritmico 4/4 + controlli [PLAY] e [TAP]
    const float dotRowY = box.getY() + 104.0f;
    const int activeBeat = static_cast<int>(beatPhase * 4.0f) % 4;
    for (int b = 0; b < 4; ++b)
    {
        const float dotX = box.getX() + 104.0f + static_cast<float>(b) * 14.0f;
        const bool isDotActive = (b == activeBeat);
        if (isDotActive)
        {
            g.setColour(MiMOLookAndFeel::crayonOchre);
            g.fillEllipse(dotX - 4.5f, dotRowY - 4.5f, 9.0f, 9.0f);
            g.setColour(juce::Colours::white.withAlpha(0.85f));
            g.fillEllipse(dotX - 2.0f, dotRowY - 2.0f, 4.0f, 4.0f);
        }
        else
        {
            g.setColour(MiMOLookAndFeel::inkMuted.withAlpha(0.35f));
            g.fillEllipse(dotX - 3.5f, dotRowY - 3.5f, 7.0f, 7.0f);
        }
    }

    bool isRun = true;
    for (const auto& gn : comp.audioEngine.getGraphNodesSnapshot())
    {
        if (gn->id == node.id)
        {
            if (auto* bNode = dynamic_cast<dsp::BuddyBpmNode*>(gn->processor.get()))
                isRun = bNode->isRunning();
            break;
        }
    }
    const juce::Rectangle<float> playBtn(box.getX() + 98.0f, box.getY() + 118.0f, 44.0f, 20.0f);
    const juce::Rectangle<float> tapBtn(playBtn.getRight() + 4.0f, box.getY() + 118.0f, 44.0f, 20.0f);
    const juce::Rectangle<float> rstBtn(tapBtn.getRight() + 4.0f, box.getY() + 118.0f, 44.0f, 20.0f);
    MiMOLookAndFeel::drawSketchBox(g, playBtn, seed + 13, isRun ? MiMOLookAndFeel::crayonMint : MiMOLookAndFeel::paperBg, isRun ? 0.55f : 0.70f);
    MiMOLookAndFeel::drawSketchBox(g, tapBtn, seed + 14, MiMOLookAndFeel::crayonOchre, 0.40f);
    MiMOLookAndFeel::drawSketchBox(g, rstBtn, seed + 15, MiMOLookAndFeel::crayonCherry, 0.42f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(8.5f, juce::Font::bold));
    g.drawText(isRun ? "RUN" : "PAUSE", playBtn.toNearestInt(), juce::Justification::centred);
    g.drawText("TAP", tapBtn.toNearestInt(), juce::Justification::centred);
    g.drawText("RST", rstBtn.toNearestInt(), juce::Justification::centred);

    // 5. Etichette direzionali verso le prese sul bordo destro
    g.setFont(juce::Font(8.5f, juce::Font::bold));
    g.setColour(MiMOLookAndFeel::crayonOchre);
    g.drawText("SYNC >", static_cast<int>(box.getRight() - 66), static_cast<int>(box.getY() + 59), 56, 14, juce::Justification::centredRight);

    g.setColour(juce::Colour(0xFFFF7A18));
    g.drawText("CLK >", static_cast<int>(box.getRight() - 66), static_cast<int>(box.getY() + 103), 56, 14, juce::Justification::centredRight);
    g.drawText("BAR >", static_cast<int>(box.getRight() - 66), static_cast<int>(box.getY() + 141), 56, 14, juce::Justification::centredRight);
}

// ----------------------------------------------------------------------------
// Buddy Master Steps Node ("buddy-steps" - P.5)
// ----------------------------------------------------------------------------
void CanvasNodeRenderer_Advanced::paintBuddyStepsNode(juce::Graphics& g, MainComponent& comp, const CanvasNode& node,
                                                     const juce::Rectangle<float>& box, int seed, bool isNodeSelected, juce::Colour glow)
{
    MiMOLookAndFeel::drawNeutralFamilyCard(g, box, seed, ModuleFamily::TempoBuddy, MiMOLookAndFeel::crayonLilac,
                                           node.isBypassed, isNodeSelected, glow);

    // 1. Header: Badge "STEPS" + Step LED + Titolo + Close [X]
    juce::Rectangle<float> badge(box.getX() + 10.0f, box.getY() + 10.0f, 44.0f, 20.0f);
    MiMOLookAndFeel::drawSketchBox(g, badge, seed + 1, MiMOLookAndFeel::crayonLilac, 0.55f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(10.0f, juce::Font::bold));
    g.drawText("STEPS", badge.toNearestInt(), juce::Justification::centred);

    // Titolo e sottotitolo
    g.setFont(juce::Font(13.0f, juce::Font::bold));
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.drawText("Buddy Master Steps", static_cast<int>(box.getX() + 62), static_cast<int>(box.getY() + 8), 140, 20, juce::Justification::centredLeft);
    g.setFont(juce::Font(9.5f, juce::Font::plain));
    g.setColour(MiMOLookAndFeel::inkMuted);
    g.drawText("Sequencer Step Length Sync", static_cast<int>(box.getX() + 62), static_cast<int>(box.getY() + 24), 140, 16, juce::Justification::centredLeft);

    // Tasto Chiudi [X]
    juce::Rectangle<float> closeBtn(box.getRight() - 25.0f, box.getY() + 8.0f, 18.0f, 18.0f);
    MiMOLookAndFeel::drawSketchBox(g, closeBtn, seed + 99, MiMOLookAndFeel::crayonCherry, 0.40f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(10.0f, juce::Font::bold));
    g.drawText("X", closeBtn.toNearestInt(), juce::Justification::centred);

    // Estrazione numero passi corrente (1..64)
    int curSteps = 16;
    for (const auto& p : node.directParams)
        if (p.key == "steps" || p.key == "step") { curSteps = juce::roundToInt(p.value); break; }

    for (const auto& gn : comp.audioEngine.getGraphNodesSnapshot())
    {
        if (gn->id == node.id && gn->processor != nullptr)
        {
            curSteps = gn->processor->getSteps();
            break;
        }
    }
    curSteps = juce::jlimit(1, 64, curSteps);

    // 2. Sinistra: Manopola Crayon Potenziometro
    const juce::Rectangle<float> knobBox(box.getX() + 12.0f, box.getY() + 44.0f, 78.0f, 102.0f);
    const float normSteps = juce::jlimit(0.0f, 1.0f, static_cast<float>(curSteps - 1) / 63.0f);
    MiMOLookAndFeel::drawCrayonKnob(g, knobBox, normSteps, MiMOLookAndFeel::crayonLilac, "STEPS",
                                  juce::String(curSteps), seed + 3);

    // 3. Destra: Schermo Digitale LCD con Frecce [<] e [>]
    const juce::Rectangle<float> leftArrow(box.getX() + 98.0f, box.getY() + 50.0f, 26.0f, 40.0f);
    const juce::Rectangle<float> lcdScreen(box.getX() + 128.0f, box.getY() + 50.0f, 82.0f, 40.0f);
    const juce::Rectangle<float> rightArrow(box.getX() + 214.0f, box.getY() + 50.0f, 26.0f, 40.0f);

    // Freccia Sinistra [<] (diminuisce)
    MiMOLookAndFeel::drawSketchBox(g, leftArrow, seed + 10, MiMOLookAndFeel::crayonLilac, 0.35f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(14.0f, juce::Font::bold));
    g.drawText("<", leftArrow.toNearestInt(), juce::Justification::centred);

    // Display LCD Digitale
    const bool isEditing = (comp.editingStepsNodeId == node.id);
    g.setColour(juce::Colour(0xFF14111C));
    g.fillRoundedRectangle(lcdScreen, 4.0f);

    if (isEditing)
    {
        g.setColour(MiMOLookAndFeel::crayonCherry.withAlpha(0.60f));
        g.drawRoundedRectangle(lcdScreen.expanded(2.0f), 4.0f, 2.0f);
    }
    MiMOLookAndFeel::drawSketchBox(g, lcdScreen, seed + 11,
                                  isEditing ? MiMOLookAndFeel::crayonCherry : MiMOLookAndFeel::crayonLilac,
                                  isEditing ? 0.30f : 0.15f,
                                  isEditing ? MiMOLookAndFeel::crayonCherry : juce::Colours::transparentBlack);

    if (isEditing)
    {
        const bool blink = ((juce::Time::getMillisecondCounter() / 450) % 2 == 0);
        g.setColour(MiMOLookAndFeel::crayonLilac);
        g.setFont(juce::Font(15.0f, juce::Font::bold));
        g.drawText(comp.editingStepsText + (blink ? "|" : ""), lcdScreen.toNearestInt(), juce::Justification::centred);
    }
    else
    {
        g.setColour(MiMOLookAndFeel::crayonLilac);
        g.setFont(juce::Font(14.0f, juce::Font::bold));
        g.drawText(juce::String(curSteps) + " STEPS",
                   static_cast<int>(lcdScreen.getX()), static_cast<int>(lcdScreen.getY() + 5),
                   static_cast<int>(lcdScreen.getWidth()), 20, juce::Justification::centred);

        g.setColour(MiMOLookAndFeel::inkMuted.withAlpha(0.65f));
        g.setFont(juce::Font(8.0f, juce::Font::plain));
        g.drawText("(clicca)", static_cast<int>(lcdScreen.getX()), static_cast<int>(lcdScreen.getBottom() - 14),
                   static_cast<int>(lcdScreen.getWidth()), 12, juce::Justification::centred);
    }

    // Freccia Destra [>] (aumenta)
    MiMOLookAndFeel::drawSketchBox(g, rightArrow, seed + 12, MiMOLookAndFeel::crayonLilac, 0.35f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(14.0f, juce::Font::bold));
    g.drawText(">", rightArrow.toNearestInt(), juce::Justification::centred);

    // 4. Barra indicatore a micropunti + 5 Preset rapidi (4 | 8 | 12 | 16 | 32)
    const float dotRowY = box.getY() + 102.0f;
    const int dotsToShow = std::min(16, curSteps);
    const float dotSpacing = 8.0f;
    for (int b = 0; b < dotsToShow; ++b)
    {
        const float dotX = box.getX() + 104.0f + static_cast<float>(b) * dotSpacing;
        g.setColour((b % 4 == 0) ? MiMOLookAndFeel::crayonLilac : MiMOLookAndFeel::inkMuted.withAlpha(0.45f));
        g.fillEllipse(dotX - 2.5f, dotRowY - 2.5f, 5.0f, 5.0f);
    }

    static constexpr int kStepPresets[5] = { 4, 8, 12, 16, 32 };
    for (int i = 0; i < 5; ++i)
    {
        const juce::Rectangle<float> pb(box.getX() + 98.0f + static_cast<float>(i) * 29.0f, box.getY() + 118.0f, 26.0f, 20.0f);
        const bool sel = (curSteps == kStepPresets[i]);
        MiMOLookAndFeel::drawSketchBox(g, pb, seed + 30 + i, sel ? MiMOLookAndFeel::crayonLilac : MiMOLookAndFeel::paperBg, sel ? 0.80f : 0.45f);
        g.setColour(sel ? juce::Colours::black : MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(8.5f, juce::Font::bold));
        g.drawText(juce::String(kStepPresets[i]), pb.toNearestInt(), juce::Justification::centred);
    }

    // 5. Etichette direzionali verso le prese sul bordo destro
    g.setFont(juce::Font(9.0f, juce::Font::bold));
    g.setColour(MiMOLookAndFeel::crayonLilac);
    g.drawText("SYNC STEPS >", static_cast<int>(box.getRight() - 94), static_cast<int>(box.getY() + 63), 84, 14, juce::Justification::centredRight);
}

// ----------------------------------------------------------------------------
// Buddy Accordo Node ("buddy-chord")
// ----------------------------------------------------------------------------
void CanvasNodeRenderer_Advanced::paintBuddyChordNode(juce::Graphics& g, MainComponent& comp, const CanvasNode& node,
                                                      const juce::Rectangle<float>& box, int seed, bool isNodeSelected, juce::Colour glow)
{
    const juce::Colour chordGreen(0xFF34A853);
    MiMOLookAndFeel::drawNeutralFamilyCard(g, box, seed, ModuleFamily::TempoBuddy, chordGreen,
                                           node.isBypassed, isNodeSelected, glow);

    // 1. Header: Badge "CHORD" + Titolo + Close [X]
    juce::Rectangle<float> badge(box.getX() + 10.0f, box.getY() + 10.0f, 48.0f, 20.0f);
    MiMOLookAndFeel::drawSketchBox(g, badge, seed + 1, chordGreen, 0.55f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(9.5f, juce::Font::bold));
    g.drawText("ACCORDO", badge.toNearestInt(), juce::Justification::centred);

    g.setFont(juce::Font(13.0f, juce::Font::bold));
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.drawText("Buddy Accordo", static_cast<int>(box.getX() + 64), static_cast<int>(box.getY() + 8), 140, 20, juce::Justification::centredLeft);
    g.setFont(juce::Font(9.5f, juce::Font::plain));
    g.setColour(MiMOLookAndFeel::inkMuted);
    g.drawText("Master Chord & Key Sync", static_cast<int>(box.getX() + 64), static_cast<int>(box.getY() + 24), 140, 16, juce::Justification::centredLeft);

    juce::Rectangle<float> closeBtn(box.getRight() - 25.0f, box.getY() + 8.0f, 18.0f, 18.0f);
    MiMOLookAndFeel::drawSketchBox(g, closeBtn, seed + 99, MiMOLookAndFeel::crayonCherry, 0.40f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(10.0f, juce::Font::bold));
    g.drawText("X", closeBtn.toNearestInt(), juce::Justification::centred);

    int curRoot = 0;
    int curType = 0;
    for (const auto& p : node.directParams)
    {
        if (p.key == "root") curRoot = juce::jlimit(0, 11, juce::roundToInt(p.value));
        else if (p.key == "type") curType = juce::jlimit(0, 7, juce::roundToInt(p.value));
    }

    static const char* kRoots[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    static const char* kTypes[8]  = { "Maj", "Min", "7", "Maj7", "Min7", "Sus4", "Dim", "Aug" };
    const juce::String chordStr = juce::String(kRoots[curRoot]) + " " + kTypes[curType];

    // 2. Sinistra: Manopola Crayon per la Tonica (C..B)
    const juce::Rectangle<float> knobBox(box.getX() + 12.0f, box.getY() + 44.0f, 78.0f, 102.0f);
    const float normRoot = static_cast<float>(curRoot) / 11.0f;
    MiMOLookAndFeel::drawCrayonKnob(g, knobBox, normRoot, chordGreen, "NOTA",
                                  kRoots[curRoot], seed + 4);

    // 3. Destra: Schermo Digitale LCD Accordo con Frecce [<] e [>] per Tipo Accordo
    const juce::Rectangle<float> leftArrow(box.getX() + 98.0f, box.getY() + 50.0f, 26.0f, 40.0f);
    const juce::Rectangle<float> lcdScreen(box.getX() + 128.0f, box.getY() + 50.0f, 82.0f, 40.0f);
    const juce::Rectangle<float> rightArrow(box.getX() + 214.0f, box.getY() + 50.0f, 26.0f, 40.0f);

    MiMOLookAndFeel::drawSketchBox(g, leftArrow, seed + 10, chordGreen, 0.35f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(14.0f, juce::Font::bold));
    g.drawText("<", leftArrow.toNearestInt(), juce::Justification::centred);

    g.setColour(juce::Colour(0xFF0F1A13));
    g.fillRoundedRectangle(lcdScreen, 4.0f);
    MiMOLookAndFeel::drawSketchBox(g, lcdScreen, seed + 11, chordGreen, 0.25f, juce::Colours::transparentBlack);

    g.setColour(chordGreen.brighter(0.25f));
    g.setFont(juce::Font(14.5f, juce::Font::bold));
    g.drawText(chordStr, static_cast<int>(lcdScreen.getX()), static_cast<int>(lcdScreen.getY() + 5),
               static_cast<int>(lcdScreen.getWidth()), 20, juce::Justification::centred);

    g.setColour(MiMOLookAndFeel::inkMuted.withAlpha(0.75f));
    g.setFont(juce::Font(8.0f, juce::Font::plain));
    g.drawText("TIPO (< / >)", static_cast<int>(lcdScreen.getX()), static_cast<int>(lcdScreen.getBottom() - 14),
               static_cast<int>(lcdScreen.getWidth()), 12, juce::Justification::centred);

    MiMOLookAndFeel::drawSketchBox(g, rightArrow, seed + 12, chordGreen, 0.35f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(14.0f, juce::Font::bold));
    g.drawText(">", rightArrow.toNearestInt(), juce::Justification::centred);

    // 4. Tastiera Mini 12 Note evidenzia l'accordo corrente
    static constexpr int cInts[8][4] = {
        { 0, 4, 7, 12 }, { 0, 3, 7, 12 }, { 0, 4, 7, 10 }, { 0, 4, 7, 11 },
        { 0, 3, 7, 10 }, { 0, 5, 7, 12 }, { 0, 3, 6, 9  }, { 0, 4, 8, 12 }
    };
    static constexpr bool kSharp[12] = { false, true, false, true, false, false, true, false, true, false, true, false };
    const float kw = 142.0f / 12.0f;
    for (int pc = 0; pc < 12; ++pc)
    {
        bool active = false;
        for (int iv : cInts[curType]) if (((curRoot + iv) % 12) == pc) active = true;
        const juce::Rectangle<float> kr(box.getX() + 98.0f + static_cast<float>(pc) * kw + 0.5f,
                                        box.getY() + 100.0f, kw - 1.0f, kSharp[pc] ? 26.0f : 38.0f);
        g.setColour(active ? chordGreen : (kSharp[pc] ? juce::Colour(0xFF141821) : juce::Colour(0xFF282E3A)));
        g.fillRoundedRectangle(kr, 2.0f);
    }

    // 5. Etichetta direzionale verso il pin quadrato verde sul bordo destro
    g.setFont(juce::Font(9.0f, juce::Font::bold));
    g.setColour(chordGreen);
    g.drawText("SYNC ACCORDO >", static_cast<int>(box.getRight() - 104), static_cast<int>(box.getY() + 63), 94, 14, juce::Justification::centredRight);
}

// ----------------------------------------------------------------------------
// Buddy Math Node ("buddy-math" - Stile Blender Math Node)
// ----------------------------------------------------------------------------
void CanvasNodeRenderer_Advanced::paintBuddyMathNode(juce::Graphics& g, MainComponent& comp, const CanvasNode& node,
                                                    const juce::Rectangle<float>& box, int seed, bool isNodeSelected, juce::Colour glow)
{
    const juce::Colour mathCyan = node.crayonColour.isTransparent() ? MiMOLookAndFeel::familyTempo : node.crayonColour;
    MiMOLookAndFeel::drawNeutralFamilyCard(g, box, seed, ModuleFamily::TempoBuddy, mathCyan,
                                           node.isBypassed, isNodeSelected, glow);

    // 1. Header: Badge "MATH" + Titolo + Close [X]
    juce::Rectangle<float> badge(box.getX() + 10.0f, box.getY() + 10.0f, 42.0f, 20.0f);
    MiMOLookAndFeel::drawSketchBox(g, badge, seed + 1, mathCyan, 0.55f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(9.5f, juce::Font::bold));
    g.drawText("MATH", badge.toNearestInt(), juce::Justification::centred);

    g.setFont(juce::Font(12.5f, juce::Font::bold));
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.drawText("Buddy Math", static_cast<int>(box.getX() + 58), static_cast<int>(box.getY() + 10), 112, 20, juce::Justification::centredLeft);

    juce::Rectangle<float> closeBtn(box.getRight() - 25.0f, box.getY() + 8.0f, 18.0f, 18.0f);
    MiMOLookAndFeel::drawSketchBox(g, closeBtn, seed + 99, MiMOLookAndFeel::crayonCherry, 0.40f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(10.0f, juce::Font::bold));
    g.drawText("X", closeBtn.toNearestInt(), juce::Justification::centred);

    int curOp = 0;
    float curValB = 1.0f;
    for (const auto& p : node.directParams)
    {
        if (p.key == "op") curOp = juce::jlimit(0, 9, juce::roundToInt(p.value));
        else if (p.key == "b") curValB = p.value;
    }

    const juce::String opName = dsp::BuddyMathNode::getOperationName(curOp);

    // 2. Tendina Operazione centrata in alto (x:28, y:44, w:145, h:28)
    const juce::Rectangle<float> opDropdown(box.getX() + 28.0f, box.getY() + 44.0f, 145.0f, 28.0f);
    MiMOLookAndFeel::drawSketchBox(g, opDropdown, seed + 11, juce::Colour(0xFFF3ECDC), 0.95f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(10.5f, juce::Font::bold));
    g.drawText("OP: " + opName, opDropdown.reduced(8.0f, 0.0f).withTrimmedRight(14.0f).toNearestInt(),
               juce::Justification::centredLeft, true);
    g.drawText("v", opDropdown.withLeft(opDropdown.getRight() - 20.0f).toNearestInt(), juce::Justification::centred);

    // 3. Manopola Operando B centrata in basso (x:62, y:91, w:78, h:102)
    const juce::Rectangle<float> knobBox(box.getX() + 62.0f, box.getY() + 91.0f, 78.0f, 102.0f);
    MiMOLookAndFeel::drawCrayonKnob(g, knobBox, curValB, mathCyan, "VAL B",
                                  juce::String(curValB, 2), seed + 4);

    // Indicatori Pin Ingressi & Uscite allineati alle prese (Y: 60, 124, 88)
    g.setFont(juce::Font(8.5f, juce::Font::bold));
    g.setColour(mathCyan);
    g.drawText("< A", static_cast<int>(box.getX() + 6), static_cast<int>(box.getY() + 54), 22, 12, juce::Justification::centredLeft);
    g.setColour(MiMOLookAndFeel::crayonSage);
    g.drawText("< B", static_cast<int>(box.getX() + 6), static_cast<int>(box.getY() + 118), 22, 12, juce::Justification::centredLeft);
    g.setColour(mathCyan);
    g.drawText("OUT >", static_cast<int>(box.getRight() - 42), static_cast<int>(box.getY() + 82), 36, 12, juce::Justification::centredRight);
}

// ----------------------------------------------------------------------------
// Buddy Invert Node ("buddy-invert" - Modulo Invertitore Rapido)
// ----------------------------------------------------------------------------
void CanvasNodeRenderer_Advanced::paintBuddyInvertNode(juce::Graphics& g, MainComponent& comp, const CanvasNode& node,
                                                      const juce::Rectangle<float>& box, int seed, bool isNodeSelected, juce::Colour glow)
{
    const juce::Colour invPeach = node.crayonColour.isTransparent() ? MiMOLookAndFeel::familyTempo : node.crayonColour;
    MiMOLookAndFeel::drawNeutralFamilyCard(g, box, seed, ModuleFamily::TempoBuddy, invPeach,
                                           node.isBypassed, isNodeSelected, glow);

    // Header
    juce::Rectangle<float> badge(box.getX() + 10.0f, box.getY() + 10.0f, 48.0f, 20.0f);
    MiMOLookAndFeel::drawSketchBox(g, badge, seed + 1, invPeach, 0.55f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(9.5f, juce::Font::bold));
    g.drawText("INVERT", badge.toNearestInt(), juce::Justification::centred);

    g.setFont(juce::Font(13.0f, juce::Font::bold));
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.drawText("Buddy Inverti", static_cast<int>(box.getX() + 66), static_cast<int>(box.getY() + 8), 130, 20, juce::Justification::centredLeft);
    g.setFont(juce::Font(9.5f, juce::Font::plain));
    g.setColour(MiMOLookAndFeel::inkMuted);
    g.drawText("Invertitore Rapido CV", static_cast<int>(box.getX() + 66), static_cast<int>(box.getY() + 24), 130, 16, juce::Justification::centredLeft);

    juce::Rectangle<float> closeBtn(box.getRight() - 25.0f, box.getY() + 8.0f, 18.0f, 18.0f);
    MiMOLookAndFeel::drawSketchBox(g, closeBtn, seed + 99, MiMOLookAndFeel::crayonCherry, 0.40f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(10.0f, juce::Font::bold));
    g.drawText("X", closeBtn.toNearestInt(), juce::Justification::centred);

    int curMode = 0;
    for (const auto& p : node.directParams)
        if (p.key == "mode") curMode = juce::jlimit(0, 1, juce::roundToInt(p.value));

    // Grande Pulsante Switch Switch Unipolare / Bipolare
    const juce::Rectangle<float> switchBox(box.getX() + 24.0f, box.getY() + 54.0f, box.getWidth() - 48.0f, 46.0f);
    g.setColour(juce::Colour(0xFF1E1513));
    g.fillRoundedRectangle(switchBox, 6.0f);
    MiMOLookAndFeel::drawSketchBox(g, switchBox, seed + 15, invPeach, 0.45f);

    const juce::String modeTitle = (curMode == 0) ? "UNIPOLARE (1.0 - x)" : "BIPOLARE (-x Speculare)";
    const juce::String modeDesc = (curMode == 0) ? "Inverte 0% <-> 100% (Crossfade)" : "Inverte la polarita attorno al centro";

    g.setColour(invPeach.brighter(0.40f));
    g.setFont(juce::Font(13.0f, juce::Font::bold));
    g.drawText(modeTitle, static_cast<int>(switchBox.getX()), static_cast<int>(switchBox.getY() + 6),
               static_cast<int>(switchBox.getWidth()), 18, juce::Justification::centred);

    g.setColour(MiMOLookAndFeel::inkMuted.withAlpha(0.85f));
    g.setFont(juce::Font(9.0f, juce::Font::plain));
    g.drawText(modeDesc, static_cast<int>(switchBox.getX()), static_cast<int>(switchBox.getBottom() - 18),
               static_cast<int>(switchBox.getWidth()), 14, juce::Justification::centred);

    // Pin labels
    g.setFont(juce::Font(9.0f, juce::Font::bold));
    g.setColour(invPeach);
    g.drawText("< IN CV", static_cast<int>(box.getX() + 6), static_cast<int>(box.getY() + 114), 55, 14, juce::Justification::centredLeft);
    g.drawText("OUT INVERTITO >", static_cast<int>(box.getRight() - 110), static_cast<int>(box.getY() + 114), 104, 14, juce::Justification::centredRight);
}

// ----------------------------------------------------------------------------
// Song Part Mixer Node (P.8)
// ----------------------------------------------------------------------------
void CanvasNodeRenderer_Advanced::paintSongMixerNode(juce::Graphics& g, MainComponent& comp, const CanvasNode& node,
                                                    const juce::Rectangle<float>& box, int seed, bool isNodeSelected, juce::Colour glow)
{
    MiMOLookAndFeel::drawNeutralFamilyCard(g, box, seed, ModuleFamily::MixOutput, node.crayonColour,
                                           node.isBypassed, isNodeSelected, glow);

    // Header: Badge "MIXER" + Titolo + Pulsanti [+] [-] [X]
    juce::Rectangle<float> badge(box.getX() + 10.0f, box.getY() + 8.0f, 44.0f, 18.0f);
    MiMOLookAndFeel::drawSketchBox(g, badge, seed + 1, MiMOLookAndFeel::crayonSage, 0.55f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(9.5f, juce::Font::bold));
    g.drawText("MIXER", badge.toNearestInt(), juce::Justification::centred);

    const int titleW = juce::jmax(40, static_cast<int>(box.getWidth()) - 220);
    g.setFont(juce::Font(13.0f, juce::Font::bold));
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.drawText("Song Part Mixer", static_cast<int>(box.getX() + 60), static_cast<int>(box.getY() + 7), titleW, 18, juce::Justification::centredLeft, true);
    g.setFont(juce::Font(9.0f, juce::Font::plain));
    g.setColour(MiMOLookAndFeel::inkMuted);
    g.drawText("Arrangiamento & Sommatore", static_cast<int>(box.getX() + 60), static_cast<int>(box.getY() + 22), titleW, 14, juce::Justification::centredLeft, true);

    // Tasti Master Check (V4.11.1): MONO + LIM
    const bool monoOn = comp.audioEngine.isMasterMonoCheck();
    const bool limOn  = comp.audioEngine.isMasterLimiterEnabled();
    const bool limGr  = (comp.audioEngine.getMasterLimiterGrDb() > 0.3f);
    juce::Rectangle<float> monoBtn(box.getRight() - 154.0f, box.getY() + 8.0f, 36.0f, 18.0f);
    MiMOLookAndFeel::drawSketchBox(g, monoBtn, seed + 47, monoOn ? MiMOLookAndFeel::crayonOchre : MiMOLookAndFeel::paperBg, monoOn ? 0.65f : 0.65f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(8.4f, juce::Font::bold));
    g.drawText("MONO", monoBtn.toNearestInt(), juce::Justification::centred);

    juce::Rectangle<float> limBtn(box.getRight() - 114.0f, box.getY() + 8.0f, 32.0f, 18.0f);
    MiMOLookAndFeel::drawSketchBox(g, limBtn, seed + 48, limGr ? MiMOLookAndFeel::crayonCherry : (limOn ? MiMOLookAndFeel::crayonSage : MiMOLookAndFeel::paperBg),
                                   (limOn || limGr) ? 0.60f : 0.65f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.drawText("LIM", limBtn.toNearestInt(), juce::Justification::centred);

    // Pulsante Aggiungi Canale [+]
    juce::Rectangle<float> addBtn(box.getRight() - 76.0f, box.getY() + 8.0f, 22.0f, 18.0f);
    MiMOLookAndFeel::drawSketchBox(g, addBtn, seed + 50, MiMOLookAndFeel::crayonSage, 0.50f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(11.0f, juce::Font::bold));
    g.drawText("+", addBtn.toNearestInt(), juce::Justification::centred);

    // Pulsante Rimuovi Canale [-]
    juce::Rectangle<float> subBtn(box.getRight() - 50.0f, box.getY() + 8.0f, 22.0f, 18.0f);
    MiMOLookAndFeel::drawSketchBox(g, subBtn, seed + 51, MiMOLookAndFeel::crayonOchre, 0.50f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(11.0f, juce::Font::bold));
    g.drawText("-", subBtn.toNearestInt(), juce::Justification::centred);

    // Tasto Chiudi [X]
    juce::Rectangle<float> closeBtn(box.getRight() - 24.0f, box.getY() + 8.0f, 18.0f, 18.0f);
    MiMOLookAndFeel::drawSketchBox(g, closeBtn, seed + 99, MiMOLookAndFeel::crayonCherry, 0.40f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(10.0f, juce::Font::bold));
    g.drawText("X", closeBtn.toNearestInt(), juce::Justification::centred);

    // Canali attivi
    const int numChannels = !node.mixerChannels.empty() ? static_cast<int>(node.mixerChannels.size()) : 1;
    const float chW = 86.0f;

    // Etichetta ingresso MiMO Core sul bordo sinistro
    g.setFont(juce::Font(7.5f, juce::Font::bold));
    g.setColour(MiMOLookAndFeel::inkMuted);
    g.drawText("> MiMO", static_cast<int>(box.getX() + 4), static_cast<int>(box.getY() + 72.0f), 42, 14, juce::Justification::centredLeft);

    dsp::SongPartMixerProcessor* mixerProc = nullptr;
    for (const auto& gn : comp.audioEngine.getGraphNodesSnapshot())
    {
        if (gn->id == node.id)
        {
            mixerProc = dynamic_cast<dsp::SongPartMixerProcessor*>(gn->processor.get());
            break;
        }
    }

    int openChCounter = 1;
    for (int i = 0; i < numChannels; ++i)
    {
        const float cx = box.getX() + 10.0f + static_cast<float>(i) * (chW + 6.0f);
        const auto& ch = (i < static_cast<int>(node.mixerChannels.size())) ? node.mixerChannels[static_cast<size_t>(i)] : MixerChannel();

        // Riquadro Strip Canale Pastello
        juce::Rectangle<float> stripBox(cx, box.getY() + 38.0f, chW, box.getHeight() - 48.0f);
        if (MiMOLookAndFeel::isComicStyle)
        {
            g.setColour(MiMOLookAndFeel::paperBg.withAlpha(0.92f));
            g.fillRoundedRectangle(stripBox, 8.0f);
            g.setColour(MiMOLookAndFeel::comicInkColour());
            g.drawRoundedRectangle(stripBox, 8.0f, 1.8f);
        }
        else
        {
            g.setColour(ch.isAutoMimo ? MiMOLookAndFeel::paperBg.darker(0.03f) : MiMOLookAndFeel::paperBg);
            g.fillRoundedRectangle(stripBox, 4.0f);
            g.setColour((ch.isAutoMimo ? MiMOLookAndFeel::crayonSage : MiMOLookAndFeel::inkMuted).withAlpha(0.65f));
            g.drawRoundedRectangle(stripBox, 4.0f, 1.0f);
        }

        // Etichetta testuale modificabile (Song Part / Modulo MiMO Label)
        juce::Rectangle<float> lblBox(cx + 4.0f, box.getY() + 42.0f, chW - 8.0f, 18.0f);
        const bool isEditingThis = (comp.isEditingMixerChannel() && comp.editingMixerNodeId == node.id && comp.editingMixerChannelIdx == i);
        MiMOLookAndFeel::drawSketchBox(g, lblBox, seed + 100 + i,
                                      isEditingThis ? MiMOLookAndFeel::crayonCherry
                                                    : (ch.isAutoMimo ? MiMOLookAndFeel::crayonSage : MiMOLookAndFeel::crayonOchre),
                                      isEditingThis ? 0.35f : 0.25f);
        g.setFont(juce::Font(9.0f, juce::Font::bold));
        g.setColour(MiMOLookAndFeel::fountainInk);

        if (isEditingThis)
        {
            const bool blink = ((juce::Time::getMillisecondCounter() / 450) % 2 == 0);
            g.drawText(comp.editingMixerText + (blink ? "|" : ""), lblBox.toNearestInt(), juce::Justification::centred);
        }
        else
        {
            const juce::String lStr = ch.label.isNotEmpty() ? ch.label : ("Canale " + juce::String(i + 1));
            g.drawText(lStr, lblBox.toNearestInt(), juce::Justification::centred);
        }

        // Manopole verticali impilate di dimensione standard (74x74 / 74x76): LOW, MID, HIGH, PAN, VOL
        auto fmtDb = [](float db) -> juce::String {
            const int r = juce::roundToInt(db);
            return (r > 0 ? "+" : "") + juce::String(r) + " dB";
        };
        auto fmtPan = [](float p) -> juce::String {
            const int pct = juce::roundToInt(p * 100.0f);
            if (std::abs(pct) < 3) return "C";
            return (pct < 0 ? "L" : "R") + juce::String(std::abs(pct));
        };

        const juce::Rectangle<float> eqLowBox (cx + 6.0f, box.getY() + 64.0f,  74.0f, 74.0f);
        const juce::Rectangle<float> eqMidBox (cx + 6.0f, box.getY() + 140.0f, 74.0f, 74.0f);
        const juce::Rectangle<float> eqHighBox(cx + 6.0f, box.getY() + 216.0f, 74.0f, 74.0f);
        const juce::Rectangle<float> panBox   (cx + 6.0f, box.getY() + 292.0f, 74.0f, 74.0f);

        MiMOLookAndFeel::drawCrayonKnob(g, eqLowBox,  juce::jlimit(0.0f, 1.0f, (ch.eqLow  + 18.0f) / 36.0f), MiMOLookAndFeel::crayonSage, "LOW",  fmtDb(ch.eqLow),  seed + 200 + i);
        MiMOLookAndFeel::drawCrayonKnob(g, eqMidBox,  juce::jlimit(0.0f, 1.0f, (ch.eqMid  + 18.0f) / 36.0f), MiMOLookAndFeel::crayonSage, "MID",  fmtDb(ch.eqMid),  seed + 210 + i);
        MiMOLookAndFeel::drawCrayonKnob(g, eqHighBox, juce::jlimit(0.0f, 1.0f, (ch.eqHigh + 18.0f) / 36.0f), MiMOLookAndFeel::crayonSage, "HIGH", fmtDb(ch.eqHigh), seed + 220 + i);
        MiMOLookAndFeel::drawCrayonKnob(g, panBox,    juce::jlimit(0.0f, 1.0f, (ch.pan    + 1.0f)  * 0.5f),  MiMOLookAndFeel::crayonCyan, "PAN",  fmtPan(ch.pan),   seed + 240 + i);

        // Pulsanti Mute [M] e Solo [S]
        const float btnY = box.getY() + 370.0f;
        juce::Rectangle<float> muteBtn(cx + 8.0f,  btnY, 32.0f, 18.0f);
        juce::Rectangle<float> soloBtn(cx + 46.0f, btnY, 32.0f, 18.0f);

        const bool isMute = ch.mute;
        const bool isSolo = ch.solo;

        MiMOLookAndFeel::drawSketchBox(g, muteBtn, seed + 260 + i,
                                      isMute ? MiMOLookAndFeel::crayonCherry : MiMOLookAndFeel::paperBg,
                                      isMute ? 0.70f : 0.30f);
        g.setColour(isMute ? juce::Colours::white : MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(9.0f, juce::Font::bold));
        g.drawText("M", muteBtn.toNearestInt(), juce::Justification::centred);

        MiMOLookAndFeel::drawSketchBox(g, soloBtn, seed + 280 + i,
                                      isSolo ? MiMOLookAndFeel::crayonOchre : MiMOLookAndFeel::paperBg,
                                      isSolo ? 0.70f : 0.30f);
        g.setColour(isSolo ? MiMOLookAndFeel::fountainInk : MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font(9.0f, juce::Font::bold));
        g.drawText("S", soloBtn.toNearestInt(), juce::Justification::centred);

        // Manopola Volume / Livello
        const juce::Rectangle<float> volBox(cx + 6.0f, box.getY() + 394.0f, 74.0f, 76.0f);
        const float normVol = juce::jlimit(0.0f, 1.0f, ch.volume / 1.5f);
        MiMOLookAndFeel::drawCrayonKnob(g, volBox, normVol, MiMOLookAndFeel::crayonOchre, "VOL",
                                      juce::String(juce::roundToInt(ch.volume * 100.0f)) + "%", seed + 300 + i);

        // Mini VU-Meter laterale sul canale
        const float peakVal = mixerProc != nullptr ? mixerProc->getChannelPeak(i) : 0.0f;
        const float meterH = 140.0f;
        juce::Rectangle<float> meterBar(cx + chW - 5.0f, box.getY() + 68.0f, 3.0f, meterH);
        g.setColour(juce::Colour(0xFF1E2129));
        g.fillRoundedRectangle(meterBar, 1.0f);
        const float activeMeterH = std::min(meterH, meterH * juce::jlimit(0.0f, 1.0f, peakVal * 1.5f));
        g.setColour(peakVal > 0.85f ? MiMOLookAndFeel::crayonCherry : MiMOLookAndFeel::crayonSage);
        g.fillRoundedRectangle({ meterBar.getX(), meterBar.getBottom() - activeMeterH, meterBar.getWidth(), activeMeterH }, 1.0f);

        // Indicazione inferiore: "MiMO" (nessun pin sotto) oppure "IN k v" (pin in basso)
        g.setFont(juce::Font(8.0f, juce::Font::bold));
        g.setColour(ch.isAutoMimo ? MiMOLookAndFeel::crayonSage.darker(0.3f) : MiMOLookAndFeel::inkMuted);
        if (ch.isAutoMimo)
        {
            g.drawText("MiMO", static_cast<int>(cx + 4), static_cast<int>(box.getY() + 471.0f), static_cast<int>(chW - 8), 12, juce::Justification::centred);
        }
        else
        {
            g.drawText("IN " + juce::String(openChCounter) + " v", static_cast<int>(cx + 4), static_cast<int>(box.getY() + 471.0f), static_cast<int>(chW - 8), 12, juce::Justification::centred);
            openChCounter++;
        }
    }

    // Master Bus Strip sulla destra
    const float mx = box.getX() + 10.0f + static_cast<float>(numChannels) * (chW + 6.0f) + 4.0f;
    const float mstW = 86.0f;
    juce::Rectangle<float> mstStrip(mx, box.getY() + 38.0f, mstW, box.getHeight() - 48.0f);
    if (MiMOLookAndFeel::isComicStyle)
    {
        g.setColour(MiMOLookAndFeel::paperBg.withAlpha(0.92f));
        g.fillRoundedRectangle(mstStrip, 8.0f);
        g.setColour(MiMOLookAndFeel::comicInkColour());
        g.drawRoundedRectangle(mstStrip, 8.0f, 1.8f);
    }
    else
    {
        g.setColour(MiMOLookAndFeel::paperBg);
        g.fillRoundedRectangle(mstStrip, 4.0f);
        g.setColour(MiMOLookAndFeel::inkMuted.withAlpha(0.7f));
        g.drawRoundedRectangle(mstStrip, 4.0f, 1.2f);
    }

    juce::Rectangle<float> mstLbl(mx + 4.0f, box.getY() + 42.0f, mstW - 8.0f, 18.0f);
    MiMOLookAndFeel::drawSketchBox(g, mstLbl, seed + 800, MiMOLookAndFeel::crayonSage, 0.40f);
    g.setFont(juce::Font(9.0f, juce::Font::bold));
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.drawText("MASTER", mstLbl.toNearestInt(), juce::Justification::centred);

    // Master Volume Knob (stessa dimensione standard 74x76)
    const juce::Rectangle<float> mstKnobBox(mx + 6.0f, box.getY() + 216.0f, 74.0f, 76.0f);
    float mstGainNorm = 0.67f;
    float mstGainVal = 1.0f;
    for (const auto& p : node.directParams)
        if (p.key == "vol" || p.key == "master") { mstGainNorm = p.getNormalized(); mstGainVal = p.value; break; }
    MiMOLookAndFeel::drawCrayonKnob(g, mstKnobBox, mstGainNorm, MiMOLookAndFeel::crayonSage, "MASTER",
                                  juce::String(juce::roundToInt(mstGainVal * 100.0f)) + "%", seed + 801);

    // Etichetta "OUT >" verso la presa destra
    g.setFont(juce::Font(9.0f, juce::Font::bold));
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.drawText("OUT >", static_cast<int>(box.getRight() - 50), static_cast<int>(box.getY() + box.getHeight() * 0.5f - 8), 44, 16, juce::Justification::centredRight);
}

} // namespace mimo
