#include "QwertyKeyboardController.h"
#include "MainComponent.h"
#include "MiMOLookAndFeel.h"

namespace mimo
{

namespace
{

const CanvasNode* findNodeById(const std::vector<CanvasNode>& nodes, const juce::String& id) noexcept
{
    for (const auto& n : nodes)
        if (n.id == id)
            return &n;
    return nullptr;
}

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

bool QwertyKeyboardController::isMidiKeyboardConnectedToMixer(const MainComponent& comp, const juce::String& kbdNodeId) noexcept
{
    const auto* startNode = findNodeById(comp.nodes, kbdNodeId);
    if (startNode == nullptr || startNode->isBypassed)
        return false;

    std::vector<juce::String> queue;
    std::vector<juce::String> visited;
    queue.push_back(kbdNodeId);
    visited.push_back(kbdNodeId);

    auto enqueue = [&](const juce::String& id)
    {
        if (id.isEmpty())
            return;
        for (const auto& v : visited)
            if (v == id)
                return;
        visited.push_back(id);
        queue.push_back(id);
    };

    for (size_t qi = 0; qi < queue.size(); ++qi)
    {
        const juce::String cur = queue[qi];
        const auto* curNode = findNodeById(comp.nodes, cur);
        if (curNode == nullptr || curNode->isBypassed)
            continue;

        if (curNode->type == NodeType::SongMixer || curNode->type == NodeType::MasterOut)
            return true;

        for (const auto& c : comp.cables)
        {
            if (c.sourceNodeId == cur && !c.isModulation)
                enqueue(c.targetNodeId);
            else if (c.targetNodeId == cur && c.sourcePinId == "inst:out")
                enqueue(c.sourceNodeId);
        }
    }
    return false;
}

std::vector<juce::String> QwertyKeyboardController::findActivePcKeyboardNodes(const MainComponent& comp)
{
    std::vector<juce::String> result;
    for (const auto& n : comp.nodes)
    {
        if (n.id.startsWith("hw-midi-keyboard") && n.pcKeyboardMode && !n.isBypassed &&
            isMidiKeyboardConnectedToMixer(comp, n.id))
        {
            result.push_back(n.id);
        }
    }
    return result;
}

void QwertyKeyboardController::releaseAllActiveNotes(MainComponent& comp)
{
    for (int i = 0; i < 16; ++i)
    {
        const int note = comp.qwertyActiveNotes[i];
        if (note >= 0)
        {
            for (const auto& n : comp.nodes)
                if (n.id.startsWith("hw-midi-keyboard"))
                    comp.audioEngine.triggerMidiFromSource(n.id, note, 0.0f, false);
            if (comp.qwertyTargetNodeId.isNotEmpty())
                comp.audioEngine.triggerMidiFromSource(comp.qwertyTargetNodeId, note, 0.0f, false);
            comp.qwertyActiveNotes[i] = -1;
        }
    }
}

bool QwertyKeyboardController::handleKeyPressed(MainComponent& comp, const juce::KeyPress& key)
{
    if (key.getModifiers().isCtrlDown() || key.getModifiers().isCommandDown())
    {
        const auto ch = juce::CharacterFunctions::toLowerCase(key.getTextCharacter());
        if (ch == 'k' || static_cast<int>(ch) == 0x0b || key.isKeyCode('K') || key.isKeyCode('k'))
        {
            CanvasNode* targetKbd = nullptr;
            for (auto& n : comp.nodes)
            {
                if (n.id.startsWith("hw-midi-keyboard") && (comp.selectedNodeId.isEmpty() || n.id == comp.selectedNodeId))
                {
                    targetKbd = &n;
                    break;
                }
            }
            if (targetKbd == nullptr)
            {
                for (auto& n : comp.nodes)
                {
                    if (n.id.startsWith("hw-midi-keyboard"))
                    {
                        targetKbd = &n;
                        break;
                    }
                }
            }

            if (targetKbd != nullptr)
            {
                targetKbd->pcKeyboardMode = !targetKbd->pcKeyboardMode;
                if (!targetKbd->pcKeyboardMode)
                    releaseAllActiveNotes(comp);
                comp.markProjectDirty();
                comp.repaint();
                return true;
            }

            comp.qwertyKeyboardEnabled = !comp.qwertyKeyboardEnabled;
            if (!comp.qwertyKeyboardEnabled)
                releaseAllActiveNotes(comp);
            comp.repaint();
            return true;
        }
    }

    if ((comp.activeTab != ActiveTab::Studio && comp.activeTab != ActiveTab::Timeline) ||
        comp.isEditingAnyText() || comp.sidebarSearchFocused)
        return false;

    const auto activeKbds = findActivePcKeyboardNodes(comp);
    const bool useModuleMode = !activeKbds.empty();
    if (!useModuleMode && !comp.qwertyKeyboardEnabled)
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
    const float pitchCv = juce::jlimit(0.0f, 1.0f, static_cast<float>(midiNote - 36) / 48.0f);

    if (useModuleMode)
    {
        if (comp.qwertyActiveNotes[semi] != midiNote)
        {
            comp.qwertyActiveNotes[semi] = midiNote;
            for (const auto& kbdId : activeKbds)
            {
                comp.audioEngine.triggerMidiFromSource(kbdId, midiNote, 0.85f, true);
                for (auto& n : comp.nodes)
                {
                    if (n.id == kbdId && n.directParams.size() >= 3)
                    {
                        n.directParams[0].value = static_cast<float>(midiNote);
                        n.directParams[1].value = pitchCv;
                        n.directParams[2].value = 0.85f;
                        break;
                    }
                }
            }
            comp.triggerPulseAlpha.store(1.0f);
            comp.lastTriggerSourceCode.store(4);
            comp.pendingOnboardingNoteEvents += 1;
            comp.repaint();
        }
        return true;
    }

    const auto targetId = resolveTargetInstrumentNodeId(comp.selectedNodeId, comp.nodes);
    if (targetId.isEmpty())
        return false;

    if (comp.qwertyActiveNotes[semi] != midiNote)
    {
        comp.qwertyTargetNodeId = targetId;
        comp.qwertyActiveNotes[semi] = midiNote;
        comp.audioEngine.triggerMidiFromSource(targetId, midiNote, 0.85f, true);
        comp.pendingOnboardingNoteEvents += 1;
        comp.repaint();
    }
    return true;
}

void QwertyKeyboardController::pollKeyReleases(MainComponent& comp)
{
    bool anyHeld = false;
    for (int i = 0; i < 16; ++i)
        if (comp.qwertyActiveNotes[i] >= 0) { anyHeld = true; break; }
    if (!anyHeld)
        return;

    const auto activeKbds = findActivePcKeyboardNodes(comp);
    if (activeKbds.empty() && !comp.qwertyKeyboardEnabled)
    {
        releaseAllActiveNotes(comp);
        comp.repaint();
        return;
    }

    static const int kKeys[16] = { 'A', 'W', 'S', 'E', 'D', 'F', 'T', 'G', 'Y', 'H', 'U', 'J', 'K', 'O', 'L', 'P' };
    bool anyChanged = false;
    for (int i = 0; i < 16; ++i)
    {
        const int note = comp.qwertyActiveNotes[i];
        if (note >= 0 && !juce::KeyPress::isKeyCurrentlyDown(kKeys[i]))
        {
            for (const auto& n : comp.nodes)
                if (n.id.startsWith("hw-midi-keyboard"))
                    comp.audioEngine.triggerMidiFromSource(n.id, note, 0.0f, false);
            if (comp.qwertyTargetNodeId.isNotEmpty())
                comp.audioEngine.triggerMidiFromSource(comp.qwertyTargetNodeId, note, 0.0f, false);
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
    if (!findActivePcKeyboardNodes(comp).empty())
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
