#include "ScriptNodeUi.h"
#include "MainComponent.h"
#include "MiMOLookAndFeel.h"
#include "../Data/CommunityMarketplace.h"
#include <map>

namespace mimo
{

namespace
{

// ============================================================================
// Finestra Flottante Non-Bloccante per Editing Live Script Lua (Moduli C)
// ============================================================================
class LuaEditorContentComponent : public juce::Component
{
public:
    LuaEditorContentComponent(MainComponent& ownerComp, const juce::String& nId)
        : mainComp(ownerComp), nodeId(nId)
    {
        editor.setMultiLine(true, true);
        editor.setReturnKeyStartsNewLine(true);
        editor.setTabKeyUsedAsCharacter(true);
        editor.setFont(juce::Font(juce::Font::getDefaultMonospacedFontName(), 13.0f, juce::Font::plain));
        editor.setColour(juce::TextEditor::backgroundColourId, juce::Colour(0xFF17191E));
        editor.setColour(juce::TextEditor::textColourId, juce::Colour(0xFFF4F4F5));
        editor.setColour(juce::TextEditor::outlineColourId, juce::Colour(0xFF334155));

        juce::String initialText = ScriptNodeUi::fetchSourceForEditor(mainComp, nodeId);
        if (initialText.trim().isEmpty())
        {
            initialText =
                "-- mimo:name Custom Lua Script\n"
                "-- mimo:author MiMO User\n"
                "-- mimo:license MIT\n"
                "-- mimo:mode sequencer\n\n"
                "function on_init()\n"
                "    mimo.param(1, \"Passi\", 0.50, 4, 16)\n"
                "    mimo.param(2, \"Nota\",  0.50, 36, 84)\n"
                "    mimo.param(3, \"Dur.\",  0.40, 60, 400)\n"
                "    mimo.param(4, \"Prob.\", 0.75, 0, 1)\n"
                "end\n\n"
                "function on_tick(stepIndex, beatPos, dt)\n"
                "    if (stepIndex % 2) == 0 then\n"
                "        local baseNote = math.floor(48 + mimo.get_param(2) * 24)\n"
                "        local vel = 0.35 + mimo.get_param(4) * 0.65\n"
                "        mimo.note(baseNote, vel, 180)\n"
                "        mimo.trigger(1, vel)\n"
                "        mimo.cv(1, vel)\n"
                "    end\n"
                "end\n";
        }
        editor.setText(initialText, false);
        addAndMakeVisible(editor);

        statusLabel.setJustificationType(juce::Justification::centredLeft);
        addAndMakeVisible(statusLabel);

        applyBtn.onClick = [this]()
        {
            ScriptNodeUi::applySourceFromEditor(mainComp, nodeId, editor.getText());
            refreshStatus();
        };
        addAndMakeVisible(applyBtn);

        reloadDiskBtn.onClick = [this]()
        {
            juce::String updatedText;
            if (ScriptNodeUi::reloadDiskForEditor(mainComp, nodeId, updatedText))
                editor.setText(updatedText, false);
            refreshStatus();
        };
        addAndMakeVisible(reloadDiskBtn);

        closeBtn.onClick = [this]()
        {
            ScriptNodeUi::closeEditorForNode(nodeId);
        };
        addAndMakeVisible(closeBtn);

        refreshStatus();
    }

    void refreshStatus()
    {
        juce::String msg;
        bool isErr = false;
        ScriptNodeUi::fetchStatusForEditor(mainComp, nodeId, msg, isErr);
        statusLabel.setText(msg, juce::dontSendNotification);
        statusLabel.setColour(juce::Label::textColourId,
                              isErr ? MiMOLookAndFeel::crayonCherry : MiMOLookAndFeel::crayonSage);
    }

    void resized() override
    {
        auto b = getLocalBounds().reduced(10);
        auto topBar = b.removeFromTop(34);
        applyBtn.setBounds(topBar.removeFromLeft(152));
        topBar.removeFromLeft(8);
        reloadDiskBtn.setBounds(topBar.removeFromLeft(140));
        closeBtn.setBounds(topBar.removeFromRight(84));

        b.removeFromTop(6);
        auto statusBar = b.removeFromBottom(26);
        statusLabel.setBounds(statusBar);
        b.removeFromBottom(6);
        editor.setBounds(b);
    }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(juce::Colour(0xFF111318));
    }

private:
    MainComponent& mainComp;
    juce::String nodeId;
    juce::TextEditor editor;
    juce::Label statusLabel;
    juce::TextButton applyBtn { "Applica & Compila" };
    juce::TextButton reloadDiskBtn { "Ricarica da Disco" };
    juce::TextButton closeBtn { "Chiudi" };
};

class LuaScriptEditorWindow : public juce::DocumentWindow
{
public:
    LuaScriptEditorWindow(MainComponent& ownerComp, const juce::String& nId)
        : juce::DocumentWindow("MiMO Lua 5.4 Editor — " + nId,
                               juce::Colour(0xFF181A20),
                               juce::DocumentWindow::closeButton | juce::DocumentWindow::minimiseButton),
          nodeId(nId)
    {
        setUsingNativeTitleBar(true);
        setResizable(true, true);
        setContentOwned(new LuaEditorContentComponent(ownerComp, nId), false);
        setSize(640, 480);
        centreWithSize(640, 480);
        setVisible(true);
    }

    void closeButtonPressed() override
    {
        ScriptNodeUi::closeEditorForNode(nodeId);
    }

private:
    juce::String nodeId;
};

std::map<juce::String, std::unique_ptr<LuaScriptEditorWindow>> gLuaEditors;

struct ScriptChoiceEntry
{
    juce::String name;
    juce::File file;
    bool fromUserPacks = false;
};

std::vector<ScriptChoiceEntry> collectAvailableLuaScripts()
{
    std::vector<ScriptChoiceEntry> list;
    const auto resDir = mimo::data::CommunityMarketplace::findResourcesDirectory().getChildFile("community_scripts");
    if (resDir.isDirectory())
    {
        for (const auto& f : resDir.findChildFiles(juce::File::findFiles, false, "*.lua"))
            list.push_back({ f.getFileNameWithoutExtension(), f, false });
    }
    const auto userDir = mimo::data::CommunityMarketplace::getCommunityPacksDirectory().getChildFile("scripts");
    if (userDir.isDirectory())
    {
        for (const auto& f : userDir.findChildFiles(juce::File::findFiles, false, "*.lua"))
            list.push_back({ f.getFileNameWithoutExtension() + " [Pack]", f, true });
    }
    return list;
}

} // namespace

juce::Rectangle<float> ScriptNodeUi::getStripBounds(const juce::Rectangle<float>& box) noexcept
{
    return { box.getX() + 42.0f, box.getY() + 36.0f, box.getWidth() - 58.0f, 26.0f };
}

juce::Rectangle<float> ScriptNodeUi::getPickerButtonBounds(const juce::Rectangle<float>& box) noexcept
{
    const auto s = getStripBounds(box);
    return { s.getX(), s.getY(), juce::jmax(118.0f, s.getWidth() - 148.0f), s.getHeight() };
}

juce::Rectangle<float> ScriptNodeUi::getPlayButtonBounds(const juce::Rectangle<float>& box) noexcept
{
    const auto p = getPickerButtonBounds(box);
    return { p.getRight() + 5.0f, p.getY(), 36.0f, p.getHeight() };
}

juce::Rectangle<float> ScriptNodeUi::getEditButtonBounds(const juce::Rectangle<float>& box) noexcept
{
    const auto pl = getPlayButtonBounds(box);
    return { pl.getRight() + 5.0f, pl.getY(), 52.0f, pl.getHeight() };
}

juce::Rectangle<float> ScriptNodeUi::getReloadButtonBounds(const juce::Rectangle<float>& box) noexcept
{
    const auto ed = getEditButtonBounds(box);
    const auto s = getStripBounds(box);
    return { ed.getRight() + 5.0f, ed.getY(), juce::jmax(42.0f, s.getRight() - ed.getRight() - 5.0f), ed.getHeight() };
}

void ScriptNodeUi::paintLuaControls(juce::Graphics& g,
                                    MainComponent& comp,
                                    const CanvasNode& node,
                                    const juce::Rectangle<float>& box,
                                    int seed)
{
    const auto snap = comp.audioEngine.getLuaUiSnapshot(node.id);
    const auto pickRect = getPickerButtonBounds(box);
    const auto playRect = getPlayButtonBounds(box);
    const auto editRect = getEditButtonBounds(box);
    const auto rldRect  = getReloadButtonBounds(box);

    // Picker button with semantic status background
    juce::Colour pickCol = MiMOLookAndFeel::crayonOchre;
    if (snap.state == dsp::LuaScriptState::SyntaxError || snap.state == dsp::LuaScriptState::RuntimeError)
        pickCol = MiMOLookAndFeel::crayonCherry;
    else if (snap.state == dsp::LuaScriptState::Active)
        pickCol = snap.hasReloadWarning ? MiMOLookAndFeel::crayonPeach : MiMOLookAndFeel::crayonMint;

    MiMOLookAndFeel::drawSketchBox(g, pickRect, seed + 501, pickCol, 0.42f, juce::Colours::transparentBlack, 1.3f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font("Segoe UI", 10.5f, juce::Font::bold));
    const juce::String pickText = (snap.state == dsp::LuaScriptState::Empty)
                                      ? "+ Scegli Script .lua v"
                                      : (snap.scriptName + " v");
    g.drawText(pickText, pickRect.reduced(6, 0).toNearestInt(), juce::Justification::centredLeft, true);

    // Play/Pause
    MiMOLookAndFeel::drawSketchBox(g, playRect, seed + 502,
                                   snap.isPlaying ? MiMOLookAndFeel::crayonSage : MiMOLookAndFeel::paperBg,
                                   0.45f, juce::Colours::transparentBlack, 1.2f);
    g.drawText(snap.isPlaying ? "||" : ">", playRect.toNearestInt(), juce::Justification::centred);

    // Inline code editor window
    MiMOLookAndFeel::drawSketchBox(g, editRect, seed + 503, MiMOLookAndFeel::crayonCyan, 0.42f,
                                   juce::Colours::transparentBlack, 1.2f);
    g.setFont(juce::Font("Segoe UI", 10.0f, juce::Font::bold));
    g.drawText("Codice", editRect.toNearestInt(), juce::Justification::centred);

    // Reload from disk
    MiMOLookAndFeel::drawSketchBox(g, rldRect, seed + 504, MiMOLookAndFeel::paperCard, 0.78f,
                                   juce::Colours::transparentBlack, 1.2f);
    g.drawText("Ricar.", rldRect.toNearestInt(), juce::Justification::centred);

    // Footer status / syntax error diagnostic strip
    juce::Rectangle<float> footRect(box.getX() + 42.0f, box.getBottom() - 32.0f, box.getWidth() - 58.0f, 22.0f);
    const bool hasErr = snap.errorMessage.isNotEmpty();
    MiMOLookAndFeel::drawSketchBox(g, footRect, seed + 505,
                                   hasErr ? MiMOLookAndFeel::crayonCherry : MiMOLookAndFeel::paperBg,
                                   hasErr ? 0.34f : 0.70f, juce::Colours::transparentBlack, 1.1f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font("Segoe UI", 9.8f, hasErr ? juce::Font::bold : juce::Font::plain));
    const juce::String footText = hasErr
                                      ? snap.errorMessage
                                      : (snap.state == dsp::LuaScriptState::Active
                                             ? ("Lua 5.4 MIT [" + snap.scriptMode + "] • Step " + juce::String(snap.currentStep + 1))
                                             : "Seleziona uno script .lua o scrivi nel pulsante Codice");
    g.drawText(footText, footRect.reduced(6, 0).toNearestInt(), juce::Justification::centredLeft, true);
}

bool ScriptNodeUi::handleMouseDown(MainComponent& comp,
                                   CanvasNode& node,
                                   const juce::Rectangle<float>& box,
                                   const juce::Point<float>& worldPt,
                                   const juce::MouseEvent& /*e*/)
{
    if (getPickerButtonBounds(box).contains(worldPt))
    {
        const auto scripts = collectAvailableLuaScripts();
        const juce::String nodeId = node.id;
        juce::PopupMenu menu;
        menu.addSectionHeader("Script Lua 5.4 (Sandbox MIT)");
        for (int i = 0; i < static_cast<int>(scripts.size()); ++i)
        {
            const bool active = (juce::File(node.luaScriptPath).getFullPathName()
                                 == scripts[static_cast<size_t>(i)].file.getFullPathName());
            menu.addItem(100 + i, scripts[static_cast<size_t>(i)].name, true, active);
        }
        menu.addSeparator();
        menu.addItem(2, "Sfoglia file .lua su disco...");
        menu.addItem(3, "Apri Editor Codice Live");
        menu.addItem(4, "Svuota script");

        menu.showMenuAsync(juce::PopupMenu::Options(), [&comp, nodeId, scripts](int choice)
        {
            if (choice >= 100 && choice < 100 + static_cast<int>(scripts.size()))
            {
                const auto& sel = scripts[static_cast<size_t>(choice - 100)];
                comp.pushUndoSnapshot();
                for (auto& n : comp.nodes)
                {
                    if (n.id == nodeId)
                    {
                        n.luaScriptPath = sel.file.getFullPathName();
                        n.luaScriptInline.clear();
                        break;
                    }
                }
                comp.audioEngine.loadLuaScriptOnNode(nodeId, sel.file);
                bool dummy = false;
                pollLuaNodesUiSync(comp, dummy);
                comp.repaint();
            }
            else if (choice == 2)
            {
                openScriptFilePickerForNode(comp, nodeId);
            }
            else if (choice == 3)
            {
                openCodeEditorWindowForNode(comp, nodeId);
            }
            else if (choice == 4)
            {
                comp.pushUndoSnapshot();
                for (auto& n : comp.nodes)
                {
                    if (n.id == nodeId)
                    {
                        n.luaScriptPath.clear();
                        n.luaScriptInline.clear();
                        break;
                    }
                }
                comp.audioEngine.clearLuaNode(nodeId);
                comp.repaint();
            }
        });
        return true;
    }

    if (getPlayButtonBounds(box).contains(worldPt))
    {
        comp.audioEngine.toggleLuaPlay(node.id);
        comp.repaint();
        return true;
    }

    if (getEditButtonBounds(box).contains(worldPt))
    {
        openCodeEditorWindowForNode(comp, node.id);
        return true;
    }

    if (getReloadButtonBounds(box).contains(worldPt))
    {
        if (node.luaScriptPath.isNotEmpty())
            comp.audioEngine.loadLuaScriptOnNode(node.id, juce::File(node.luaScriptPath));
        else
            comp.audioEngine.reloadLuaNode(node.id);
        bool dummy = false;
        pollLuaNodesUiSync(comp, dummy);
        comp.repaint();
        return true;
    }

    return false;
}

void ScriptNodeUi::openScriptFilePickerForNode(MainComponent& comp, const juce::String& nodeId)
{
    comp.luaScriptChooser = std::make_unique<juce::FileChooser>(
        "Scegli uno script Lua 5.4 (.lua)",
        mimo::data::CommunityMarketplace::getCommunityPacksDirectory().getChildFile("scripts"),
        "*.lua");
    comp.luaScriptChooser->launchAsync(
        juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [&comp, nodeId](const juce::FileChooser& chooser)
        {
            const auto f = chooser.getResult();
            comp.luaScriptChooser.reset();
            if (!f.existsAsFile()) return;
            comp.pushUndoSnapshot();
            for (auto& n : comp.nodes)
            {
                if (n.id == nodeId)
                {
                    n.luaScriptPath = f.getFullPathName();
                    n.luaScriptInline.clear();
                    break;
                }
            }
            comp.audioEngine.loadLuaScriptOnNode(nodeId, f);
            bool dummy = false;
            pollLuaNodesUiSync(comp, dummy);
            comp.repaint();
        });
}

void ScriptNodeUi::openCodeEditorWindowForNode(MainComponent& comp, const juce::String& nodeId)
{
    auto it = gLuaEditors.find(nodeId);
    if (it != gLuaEditors.end() && it->second != nullptr)
    {
        it->second->toFront(true);
        return;
    }
    gLuaEditors[nodeId] = std::make_unique<LuaScriptEditorWindow>(comp, nodeId);
}

void ScriptNodeUi::closeEditorForNode(const juce::String& nodeId)
{
    gLuaEditors.erase(nodeId);
}

void ScriptNodeUi::closeAllEditors()
{
    gLuaEditors.clear();
}

void ScriptNodeUi::pollLuaNodesUiSync(MainComponent& comp, bool& needsRepaint)
{
    for (auto& n : comp.nodes)
    {
        if (!isLuaNode(n))
            continue;

        const auto snap = comp.audioEngine.getLuaUiSnapshot(n.id);
        const int prevVer = n.luaSyncVersion;
        if (snap.errorMessage != n.luaLastError || prevVer != comp.audioEngine.getLuaUiVersion(n.id))
        {
            n.luaLastError = snap.errorMessage;
            n.luaSyncVersion = comp.audioEngine.getLuaUiVersion(n.id);
            if (snap.state == dsp::LuaScriptState::Active && snap.scriptName.isNotEmpty())
                n.subtitle = "Lua 5.4 (" + snap.scriptMode + ")";

            for (int k = 0; k < 4; ++k)
            {
                if (static_cast<size_t>(k) >= n.directParams.size())
                    break;
                const auto& pm = snap.params[static_cast<size_t>(k)];
                if (pm.registered && pm.label.isNotEmpty())
                    n.directParams[static_cast<size_t>(k)].label = pm.label;
                if (!(comp.dragMode == DragMode::TurnKnob && comp.draggedNodeId == n.id
                      && comp.draggedParamKey == n.directParams[static_cast<size_t>(k)].key))
                {
                    n.directParams[static_cast<size_t>(k)].value = pm.normValue;
                }
            }
            needsRepaint = true;
        }
        else if (snap.state == dsp::LuaScriptState::Active && snap.currentStep != n.luaLastStep)
        {
            n.luaLastStep = snap.currentStep;
            needsRepaint = true;
        }
    }
}

juce::String ScriptNodeUi::fetchSourceForEditor(MainComponent& comp, const juce::String& nodeId)
{
    return comp.audioEngine.getLuaSourceText(nodeId);
}

bool ScriptNodeUi::applySourceFromEditor(MainComponent& comp, const juce::String& nodeId, const juce::String& code)
{
    const juce::String path = comp.audioEngine.getLuaScriptPath(nodeId);
    const bool ok = comp.audioEngine.loadLuaTextOnNode(nodeId, code, path);
    if (ok)
    {
        for (auto& n : comp.nodes)
        {
            if (n.id == nodeId)
            {
                n.luaScriptInline = code;
                break;
            }
        }
    }
    if (path.isNotEmpty() && juce::File(path).isAChildOf(mimo::data::CommunityMarketplace::getCommunityPacksDirectory()))
        juce::File(path).replaceWithText(code);

    bool dummy = false;
    pollLuaNodesUiSync(comp, dummy);
    comp.repaint();
    return ok;
}

bool ScriptNodeUi::reloadDiskForEditor(MainComponent& comp, const juce::String& nodeId, juce::String& outNewSource)
{
    const bool ok = comp.audioEngine.reloadLuaNode(nodeId);
    if (ok)
        outNewSource = comp.audioEngine.getLuaSourceText(nodeId);
    bool dummy = false;
    pollLuaNodesUiSync(comp, dummy);
    comp.repaint();
    return ok;
}

void ScriptNodeUi::fetchStatusForEditor(MainComponent& comp, const juce::String& nodeId,
                                        juce::String& outMsg, bool& outIsError)
{
    const auto snap = comp.audioEngine.getLuaUiSnapshot(nodeId);
    if (snap.errorMessage.isNotEmpty())
    {
        outIsError = true;
        outMsg = "ERRORE: " + snap.errorMessage
               + (snap.hasFallbackActive ? " (mantenuto ultimo script valido)" : "");
    }
    else if (snap.state == dsp::LuaScriptState::Active)
    {
        outIsError = false;
        outMsg = "OK: '" + snap.scriptName + "' attivo (" + snap.scriptMode + ")";
    }
    else
    {
        outIsError = false;
        outMsg = "Pronto: premi Applica & Compila";
    }
}

} // namespace mimo
