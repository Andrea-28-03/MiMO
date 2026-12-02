#include "QwertyKeyboardController.h"
#include "MainComponent.h"
#include "MiMOLookAndFeel.h"

namespace mimo
{

namespace
{

juce::String resolveTargetInstrumentNodeId(const juce::String& selectedNodeId, const std::vector<CanvasNode>& nodes)
{
    if (selectedNodeId.isNotEmpty())
    {
        for (const auto& n : nodes)
        {
            if (n.id == selectedNodeId && (n.type == NodeType::InstrumentNode || n.hasInstrument))
                return n.id;
        }
    }
    for (const auto& n : nodes)
    {
        if (n.type == NodeType::InstrumentNode || n.hasInstrument)
            return n.id;
    }
    return {};
}

} // namespace

bool QwertyKeyboardController::handleKeyPressed(MainComponent& comp, const juce::KeyPress& key)
{
    if (key.getModifiers().isCtrlDown() || key.getModifiers().isCommandDown())
    {
        const auto ch = juce::CharacterFunctions::toLowerCase(key.getTextCharacter());
        if (ch == 'k' || key.getKeyCode() == 'K' || key.getKeyCode() == 'k')
        {
            comp.qwertyKeyboardEnabled = !comp.qwertyKeyboardEnabled;
            if (!comp.qwertyKeyboardEnabled)
            {
                for (int i = 0; i < 16; ++i)
                {
                    if (comp.qwertyActiveNotes[i] >= 0 && comp.qwertyTargetNodeId.isNotEmpty())
                        comp.audioEngine.triggerMidiFromSource(comp.qwertyTargetNodeId, comp.qwertyActiveNotes[i], 0.0f, false);
                    comp.qwertyActiveNotes[i] = -1;
                }
            }
            comp.repaint();
            return true;
        }
    }

    if (!comp.qwertyKeyboardEnabled || (comp.activeTab != ActiveTab::Studio && comp.activeTab != ActiveTab::Timeline) ||
        comp.isEditingAnyText() || comp.sidebarSearchFocused)
        return false;

    const auto ch = juce::CharacterFunctions::toLowerCase(key.getTextCharacter());
    if (ch == 'z')
    {
        comp.qwertyOctave = juce::jmax(1, comp.qwertyOctave - 1);
        comp.repaint();
        return true;
    }
    if (ch == 'x')
    {
        comp.qwertyOctave = juce::jmin(6, comp.qwertyOctave + 1);
        comp.repaint();
        return true;
    }

    const int semi = semitoneOffsetForChar(ch);
    if (semi < 0)
        return false;

    const int midiNote = juce::jlimit(24, 108, (comp.qwertyOctave + 1) * 12 + semi);
    const auto targetId = resolveTargetInstrumentNodeId(comp.selectedNodeId, comp.nodes);
    if (targetId.isEmpty())
        return false;

    if (comp.qwertyActiveNotes[semi] != midiNote)
    {
        comp.qwertyTargetNodeId = targetId;
        comp.qwertyActiveNotes[semi] = midiNote;
        comp.audioEngine.triggerMidiFromSource(targetId, midiNote, 0.85f, true);
        comp.repaint();
    }
    return true;
}

void QwertyKeyboardController::pollKeyReleases(MainComponent& comp)
{
    if (!comp.qwertyKeyboardEnabled || comp.qwertyTargetNodeId.isEmpty())
        return;

    static const int kKeys[16] = { 'A', 'W', 'S', 'E', 'D', 'F', 'T', 'G', 'Y', 'H', 'U', 'J', 'K', 'O', 'L', 'P' };
    bool anyChanged = false;
    for (int i = 0; i < 16; ++i)
    {
        if (comp.qwertyActiveNotes[i] >= 0 && !juce::KeyPress::isKeyCurrentlyDown(kKeys[i]))
        {
            comp.audioEngine.triggerMidiFromSource(comp.qwertyTargetNodeId, comp.qwertyActiveNotes[i], 0.0f, false);
            comp.qwertyActiveNotes[i] = -1;
            anyChanged = true;
        }
    }
    if (anyChanged)
        comp.repaint();
}

void QwertyKeyboardController::paintFloatingHud(juce::Graphics& g, MainComponent& comp)
{
    if (!comp.qwertyKeyboardEnabled || (comp.activeTab != ActiveTab::Studio && comp.activeTab != ActiveTab::Timeline))
        return;

    const float rightReserved = comp.sidebarOpen ? 316.0f : 16.0f;
    const float availW = static_cast<float>(comp.getWidth()) - 16.0f - rightReserved;
    const float hudW = juce::jmin(450.0f, availW);
    const float hudH = 44.0f;
    const float hudX = 16.0f + std::max(0.0f, (availW - hudW) * 0.5f);
    const float hudY = static_cast<float>(comp.getHeight()) - 114.0f;
    const juce::Rectangle<float> hud(hudX, hudY, hudW, hudH);

    ui::drawStudioPanel(g, hud, 11.0f, MiMOLookAndFeel::familyInstrument, 0.10f,
                        MiMOLookAndFeel::familyInstrument.withAlpha(0.75f), 1.25f, 1.0f);

    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font("Segoe UI", 10.5f, juce::Font::bold));
    g.drawText("QWERTY C" + juce::String(comp.qwertyOctave) + "  (Z/X Ottava, Ctrl+K Chiudi)",
               static_cast<int>(hud.getX() + 12.0f), static_cast<int>(hud.getY() + 3.0f), 220, 15, juce::Justification::centredLeft);

    static const char* kKeyChars[16] = { "A", "W", "S", "E", "D", "F", "T", "G", "Y", "H", "U", "J", "K", "O", "L", "P" };
    static const bool kIsSharp[16]   = { false, true, false, true, false, false, true, false, true, false, true, false, false, true, false, true };
    const float keyW = (hud.getWidth() - 24.0f) / 16.0f;
    for (int i = 0; i < 16; ++i)
    {
        const juce::Rectangle<float> kr(hud.getX() + 12.0f + static_cast<float>(i) * keyW, hud.getY() + 20.0f, keyW - 2.0f, 19.0f);
        const bool down = (comp.qwertyActiveNotes[i] >= 0);
        const juce::Colour bg = down ? MiMOLookAndFeel::familyInstrument
                                     : (kIsSharp[i] ? juce::Colour(0xff1E222E) : MiMOLookAndFeel::paperCard);
        g.setColour(bg);
        g.fillRoundedRectangle(kr, 3.5f);
        g.setColour(MiMOLookAndFeel::borderSubtle);
        g.drawRoundedRectangle(kr, 3.5f, 0.9f);
        g.setColour(down ? ui::contrastTextOn(bg) : (kIsSharp[i] ? juce::Colours::white.withAlpha(0.8f) : MiMOLookAndFeel::fountainInk));
        g.setFont(juce::Font("Segoe UI", 9.0f, juce::Font::bold));
        g.drawText(kKeyChars[i], kr.toNearestInt(), juce::Justification::centred);
    }
}

} // namespace mimo
