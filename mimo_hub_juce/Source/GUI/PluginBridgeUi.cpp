#include "PluginBridgeUi.h"
#include "MainComponent.h"
#include "MiMOLookAndFeel.h"
#include "PluginEditorWindow.h"
#include "../Audio/Modules/Plugins/PluginHostManager.h"
#include "../Audio/Modules/Plugins/Vst3BridgeProcessor.h"
#include <unordered_map>

namespace mimo
{

juce::Rectangle<float> PluginBridgeUi::getStripBounds(const CanvasNode& node, const juce::Rectangle<float>& box) noexcept
{
    const float yOff = (node.type == NodeType::NestedEffect) ? 44.0f : 58.0f;
    const float xMarginL = (node.type == NodeType::NestedEffect) ? 14.0f : 42.0f;
    const float xMarginR = 14.0f;
    return { box.getX() + xMarginL, box.getY() + yOff,
             std::max(140.0f, box.getWidth() - xMarginL - xMarginR), 22.0f };
}

juce::Rectangle<float> PluginBridgeUi::getMacroToggleBounds(const CanvasNode& node, const juce::Rectangle<float>& box) noexcept
{
    const auto s = getStripBounds(node, box);
    return { s.getRight() - 34.0f, s.getY(), 34.0f, s.getHeight() };
}

juce::Rectangle<float> PluginBridgeUi::getLearnButtonBounds(const CanvasNode& node, const juce::Rectangle<float>& box) noexcept
{
    const auto m = getMacroToggleBounds(node, box);
    return { m.getX() - 38.0f, m.getY(), 34.0f, m.getHeight() };
}

juce::Rectangle<float> PluginBridgeUi::getGuiButtonBounds(const CanvasNode& node, const juce::Rectangle<float>& box) noexcept
{
    const auto l = getLearnButtonBounds(node, box);
    return { l.getX() - 40.0f, l.getY(), 36.0f, l.getHeight() };
}

juce::Rectangle<float> PluginBridgeUi::getPickerButtonBounds(const CanvasNode& node, const juce::Rectangle<float>& box) noexcept
{
    const auto s = getStripBounds(node, box);
    const auto g = getGuiButtonBounds(node, box);
    return { s.getX(), s.getY(), std::max(60.0f, g.getX() - 4.0f - s.getX()), s.getHeight() };
}

void PluginBridgeUi::paintVst3Controls(juce::Graphics& g,
                                       MainComponent& comp,
                                       const CanvasNode& node,
                                       const juce::Rectangle<float>& box,
                                       int seed)
{
    // Cache Message-Thread per evitare blocchi su graphMutex durante paint() con plugin pesanti (es. Surge XT)
    using SnapshotT = std::decay_t<decltype(comp.audioEngine)>::Vst3BridgeStatusSnapshot;
    static std::unordered_map<juce::String, SnapshotT> sSnapCache;
    SnapshotT snap;
    if (comp.audioEngine.tryGetVst3StatusSnapshot(node.id, snap))
    {
        sSnapCache[node.id] = snap;
    }
    else if (auto it = sSnapCache.find(node.id); it != sSnapCache.end())
    {
        snap = it->second;
    }
    else
    {
        snap.state = node.vst3PluginPath.isNotEmpty() ? dsp::PluginBridgeState::Active : dsp::PluginBridgeState::Empty;
        snap.pluginName = node.label;
        snap.pluginPath = node.vst3PluginPath;
        snap.macroCount = node.vst3MacroCount;
    }
    const auto pickB  = getPickerButtonBounds(node, box);
    const auto guiB   = getGuiButtonBounds(node, box);
    const auto learnB = getLearnButtonBounds(node, box);
    const auto macB   = getMacroToggleBounds(node, box);

    juce::Colour pickCol = MiMOLookAndFeel::crayonCyan;
    float pickAlpha = 0.24f;
    juce::String pickText = "+ Scegli Plugin .vst3";

    if (snap.state == dsp::PluginBridgeState::Empty && node.vst3PluginPath.isEmpty())
    {
        pickCol = MiMOLookAndFeel::crayonOchre;
        pickAlpha = 0.34f;
        pickText = "+ Scegli Plugin .vst3";
    }
    else if (snap.state == dsp::PluginBridgeState::Loading)
    {
        pickCol = MiMOLookAndFeel::crayonCyan;
        pickAlpha = 0.38f;
        pickText = "Caricamento VST3...";
    }
    else if (snap.state == dsp::PluginBridgeState::Error)
    {
        pickCol = MiMOLookAndFeel::crayonCherry;
        pickAlpha = 0.44f;
        pickText = "! Non trovato - Ricollega";
    }
    else
    {
        pickCol = MiMOLookAndFeel::crayonSage;
        pickAlpha = 0.38f;
        const juce::String pName = snap.pluginName.isNotEmpty() ? snap.pluginName : node.label;
        pickText = pName + " v";
    }

    MiMOLookAndFeel::drawSketchBox(g, pickB, seed + 610, pickCol, pickAlpha);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(9.5f, juce::Font::bold));
    g.drawText(pickText, pickB.reduced(5.0f, 0.0f).toNearestInt(), juce::Justification::centredLeft, true);

    const bool canGui = (snap.state == dsp::PluginBridgeState::Active && snap.hasEditor);
    const bool isGuiOpen = PluginEditorWindowManager::instance().isEditorOpenForNode(node.id);
    MiMOLookAndFeel::drawSketchBox(g, guiB, seed + 611,
                                   isGuiOpen ? MiMOLookAndFeel::crayonCyan
                                             : (canGui ? node.crayonColour : MiMOLookAndFeel::paperBg),
                                   canGui ? (isGuiOpen ? 0.65f : 0.35f) : 0.25f);
    g.setColour(canGui ? MiMOLookAndFeel::fountainInk : MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font(9.0f, juce::Font::bold));
    g.drawText("GUI", guiB.toNearestInt(), juce::Justification::centred);

    const bool isLearning = (snap.learnSlot >= 0);
    MiMOLookAndFeel::drawSketchBox(g, learnB, seed + 612,
                                   isLearning ? MiMOLookAndFeel::crayonCherry : MiMOLookAndFeel::crayonOchre,
                                   snap.state == dsp::PluginBridgeState::Active ? (isLearning ? 0.65f : 0.34f) : 0.18f);
    g.setColour(snap.state == dsp::PluginBridgeState::Active ? MiMOLookAndFeel::fountainInk : MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font(8.5f, juce::Font::bold));
    g.drawText(isLearning ? ("L:M" + juce::String(snap.learnSlot + 1)) : "+LRN",
               learnB.toNearestInt(), juce::Justification::centred);

    MiMOLookAndFeel::drawSketchBox(g, macB, seed + 613, node.crayonColour, 0.28f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(8.5f, juce::Font::bold));
    g.drawText(juce::String(node.vst3MacroCount) + "C", macB.toNearestInt(), juce::Justification::centred);

    // Evidenziazione visiva immediata dello slot attualmente in ascolto Learn
    if (isLearning)
    {
        const juce::String targetKey = "macro" + juce::String(snap.learnSlot + 1);
        for (const auto& kh : comp.collectCanvasKnobs())
        {
            if (kh.nodeId == node.id && kh.paramKey == targetKey)
            {
                const auto ring = kh.worldBounds.reduced(2.0f, 1.0f);
                g.setColour(MiMOLookAndFeel::crayonCherry.withAlpha(0.16f));
                g.fillRoundedRectangle(ring, 8.0f);
                g.setColour(MiMOLookAndFeel::crayonCherry);
                g.drawRoundedRectangle(ring, 8.0f, 1.8f);
                g.setFont(juce::Font(8.0f, juce::Font::bold));
                g.drawText("LEARN", ring.withHeight(11.0f).toNearestInt(), juce::Justification::centredTop);
                break;
            }
        }
    }
}

bool PluginBridgeUi::handleMouseDown(MainComponent& comp,
                                     CanvasNode& node,
                                     const juce::Rectangle<float>& box,
                                     const juce::Point<float>& worldPt,
                                     const juce::MouseEvent& e)
{
    const auto pickB  = getPickerButtonBounds(node, box);
    const auto guiB   = getGuiButtonBounds(node, box);
    const auto learnB = getLearnButtonBounds(node, box);
    const auto macB   = getMacroToggleBounds(node, box);
    const juce::String nodeId = node.id;

    if (pickB.contains(worldPt))
    {
        auto& host = dsp::PluginHostManager::instance();
        const auto all = host.getKnownPlugins();
        const bool preferInst = (node.type == NodeType::InstrumentNode);

        juce::PopupMenu menu;
        menu.addItem(1, "Sfoglia file .vst3 manualmente...");
        menu.addItem(2, host.isScanning() ? "Scansione cartelle VST3 in corso..." : "Scansiona cartelle VST3 sul PC", !host.isScanning());
        menu.addSeparator();

        int addedPreferred = 0;
        menu.addSectionHeader(preferInst ? "Strumenti VST3 (Synth / Sampler)" : "Effetti VST3");
        for (size_t i = 0; i < all.size(); ++i)
        {
            if (all[i].isInstrument != preferInst)
                continue;
            const bool isActive = (node.vst3PluginId == all[i].identifier);
            menu.addItem(1000 + static_cast<int>(i),
                         all[i].name + "  [" + all[i].vendor + "]",
                         true, isActive);
            ++addedPreferred;
        }
        if (addedPreferred == 0)
            menu.addItem(901, "(Nessun VST3 compatibile ancora in lista)", false);

        if (!all.empty())
        {
            juce::PopupMenu otherSub;
            for (size_t i = 0; i < all.size(); ++i)
            {
                if (all[i].isInstrument == preferInst)
                    continue;
                const bool isActive = (node.vst3PluginId == all[i].identifier);
                otherSub.addItem(1000 + static_cast<int>(i),
                                 all[i].name + (all[i].isInstrument ? " [Synth]" : " [FX]"),
                                 true, isActive);
            }
            if (otherSub.getNumItems() > 0)
                menu.addSubMenu(preferInst ? "Altri Effetti VST3" : "Altri Strumenti VST3", otherSub);
        }

        if (node.vst3PluginPath.isNotEmpty() || node.vst3PluginId.isNotEmpty())
        {
            menu.addSeparator();
            menu.addItem(3, "Scollega plugin VST3 da questa card");
        }

        menu.showMenuAsync(juce::PopupMenu::Options(),
                           [safeThis = juce::Component::SafePointer<MainComponent>(&comp), nodeId](int res)
                           {
                               auto* c = safeThis.getComponent();
                               if (c == nullptr || res == 0)
                                   return;
                               if (res == 1)
                               {
                                   c->openVst3PickerForNode(nodeId);
                               }
                               else if (res == 2)
                               {
                                   dsp::PluginHostManager::instance().startBackgroundScan(false);
                                   c->repaint();
                               }
                               else if (res == 3)
                               {
                                   c->clearVst3PluginFromNode(nodeId);
                               }
                               else if (res >= 1000)
                               {
                                   const auto list = dsp::PluginHostManager::instance().getKnownPlugins();
                                   const size_t idx = static_cast<size_t>(res - 1000);
                                   if (idx < list.size())
                                       c->assignVst3PluginToNode(nodeId, list[idx], true);
                               }
                           });
        return true;
    }

    if (guiB.contains(worldPt))
    {
        comp.openVst3EditorWindowForNode(nodeId);
        return true;
    }

    if (learnB.contains(worldPt))
    {
        const auto snap = comp.audioEngine.getVst3StatusSnapshot(nodeId);
        if (snap.state != dsp::PluginBridgeState::Active)
            return true;

        if (snap.learnSlot >= 0)
        {
            comp.toggleVst3NodeLearnSlot(nodeId, -1);
            return true;
        }

        auto styleTag = [](KnobParam::ControlStyle st) -> juce::String
        {
            if (st == KnobParam::ControlStyle::ToggleButton) return "[Tasto]";
            if (st == KnobParam::ControlStyle::Fader)        return "[Fader]";
            return "[Knob]";
        };

        juce::PopupMenu menu;
        menu.addSectionHeader("Aggiungi Controllo su MiMO Hub & Learn");
        const bool canAddMore = (node.vst3MacroCount < dsp::Vst3BridgeProcessor::kMaxMacros);
        menu.addItem(10, "+ Nuova Manopola (Knob) & Learn", canAddMore);
        menu.addItem(11, "+ Nuovo Tasto (On/Off) & Learn", canAddMore);
        menu.addItem(12, "+ Nuovo Fader Verticale & Learn", canAddMore);
        menu.addSeparator();

        menu.addSectionHeader("Learn al tocco GUI su controllo esistente");
        const int maxM = juce::jlimit(1, dsp::Vst3BridgeProcessor::kMaxMacros, node.vst3MacroCount);
        for (int s = 0; s < maxM; ++s)
        {
            const juce::String key = "macro" + juce::String(s + 1);
            juce::String lbl = "Macro " + juce::String(s + 1);
            KnobParam::ControlStyle st = KnobParam::ControlStyle::Knob;
            for (const auto& dp : node.directParams)
                if (dp.key == key) { lbl = dp.label; st = dp.controlStyle; break; }
            menu.addItem(100 + s, "M" + juce::String(s + 1) + ": " + lbl + "  " + styleTag(st));
        }

        const auto params = comp.audioEngine.getVst3AvailableParameters(nodeId);
        if (!params.empty())
        {
            menu.addSeparator();
            juce::PopupMenu assignMenu;
            for (int s = 0; s < maxM; ++s)
            {
                juce::PopupMenu pSub;
                const int limit = juce::jmin(64, static_cast<int>(params.size()));
                for (int pi = 0; pi < limit; ++pi)
                    pSub.addItem(2000 + s * 256 + pi, params[static_cast<size_t>(pi)].name);
                assignMenu.addSubMenu("Macro " + juce::String(s + 1), pSub);
            }
            menu.addSubMenu("Assegna parametro VST3 da lista", assignMenu);
        }

        menu.showMenuAsync(juce::PopupMenu::Options(),
                           [safeThis = juce::Component::SafePointer<MainComponent>(&comp), nodeId](int res)
                           {
                               auto* c = safeThis.getComponent();
                               if (c == nullptr || res == 0)
                                   return;
                               if (res == 10)
                                   c->addVst3MacroControlAndLearn(nodeId, KnobParam::ControlStyle::Knob, true);
                               else if (res == 11)
                                   c->addVst3MacroControlAndLearn(nodeId, KnobParam::ControlStyle::ToggleButton, true);
                               else if (res == 12)
                                   c->addVst3MacroControlAndLearn(nodeId, KnobParam::ControlStyle::Fader, true);
                               else if (res >= 100 && res < 100 + dsp::Vst3BridgeProcessor::kMaxMacros)
                                   c->toggleVst3NodeLearnSlot(nodeId, res - 100);
                               else if (res >= 2000)
                               {
                                   const int rel = res - 2000;
                                   const int slot = rel / 256;
                                   const int listIdx = rel % 256;
                                   const auto paramsList = c->audioEngine.getVst3AvailableParameters(nodeId);
                                   if (listIdx >= 0 && listIdx < static_cast<int>(paramsList.size()))
                                       c->assignVst3NodeMacroParam(nodeId, slot, paramsList[static_cast<size_t>(listIdx)].paramIndex);
                               }
                           });
        return true;
    }

    if (macB.contains(worldPt))
    {
        const int curCount = juce::jlimit(1, dsp::Vst3BridgeProcessor::kMaxMacros, node.vst3MacroCount);
        juce::PopupMenu mMenu;
        mMenu.addSectionHeader("Controlli MiMO sulla Card (" + juce::String(curCount) + "/8)");
        mMenu.addItem(10, "+ Aggiungi Manopola (Knob)", curCount < dsp::Vst3BridgeProcessor::kMaxMacros);
        mMenu.addItem(11, "+ Aggiungi Tasto (On/Off)", curCount < dsp::Vst3BridgeProcessor::kMaxMacros);
        mMenu.addItem(12, "+ Aggiungi Fader Verticale", curCount < dsp::Vst3BridgeProcessor::kMaxMacros);
        mMenu.addItem(13, "- Rimuovi ultimo controllo", curCount > 1);
        mMenu.addSeparator();
        mMenu.addItem(24, "Mostra 4 controlli", true, curCount == 4);
        mMenu.addItem(26, "Mostra 6 controlli", true, curCount == 6);
        mMenu.addItem(28, "Mostra 8 controlli", true, curCount == 8);

        mMenu.showMenuAsync(juce::PopupMenu::Options(),
                            [safeThis = juce::Component::SafePointer<MainComponent>(&comp), nodeId, curCount](int res)
                            {
                                auto* c = safeThis.getComponent();
                                if (c == nullptr || res == 0)
                                    return;
                                if (res == 10)      c->addVst3MacroControlAndLearn(nodeId, KnobParam::ControlStyle::Knob, false);
                                else if (res == 11) c->addVst3MacroControlAndLearn(nodeId, KnobParam::ControlStyle::ToggleButton, false);
                                else if (res == 12) c->addVst3MacroControlAndLearn(nodeId, KnobParam::ControlStyle::Fader, false);
                                else if (res == 13) c->setVst3NodeMacroCount(nodeId, curCount - 1);
                                else if (res == 24) c->setVst3NodeMacroCount(nodeId, 4);
                                else if (res == 26) c->setVst3NodeMacroCount(nodeId, 6);
                                else if (res == 28) c->setVst3NodeMacroCount(nodeId, 8);
                            });
        return true;
    }

    // Click destro su un controllo macro per Learn, cambio stile (Knob/Tasto/Fader) o assegnazione diretta
    if (e.mods.isRightButtonDown())
    {
        for (const auto& kh : comp.collectCanvasKnobs())
        {
            if (kh.nodeId == nodeId && kh.paramKey.startsWithIgnoreCase("macro") && kh.worldBounds.contains(worldPt))
            {
                const int slot = kh.paramKey.substring(5).getIntValue() - 1;
                KnobParam::ControlStyle curStyle = KnobParam::ControlStyle::Knob;
                for (const auto& dp : node.directParams)
                    if (dp.key == kh.paramKey) { curStyle = dp.controlStyle; break; }

                const auto params = comp.audioEngine.getVst3AvailableParameters(nodeId);
                juce::PopupMenu pMenu;
                pMenu.addItem(100 + slot, "Attiva Learn al tocco GUI per M" + juce::String(slot + 1));
                pMenu.addSeparator();
                pMenu.addSectionHeader("Aspetto Controllo in MiMO Hub");
                pMenu.addItem(201, "Manopola (Knob)", true, curStyle == KnobParam::ControlStyle::Knob);
                pMenu.addItem(202, "Tasto (On/Off)", true, curStyle == KnobParam::ControlStyle::ToggleButton);
                pMenu.addItem(203, "Fader Verticale", true, curStyle == KnobParam::ControlStyle::Fader);
                pMenu.addSeparator();
                juce::PopupMenu directSub;
                const int limit = juce::jmin(48, static_cast<int>(params.size()));
                for (int i = 0; i < limit; ++i)
                    directSub.addItem(500 + i, params[static_cast<size_t>(i)].name);
                if (limit > 0)
                    pMenu.addSubMenu("Assegna parametro VST3...", directSub);

                const juce::String pKey = kh.paramKey;
                pMenu.showMenuAsync(juce::PopupMenu::Options(),
                                    [safeThis = juce::Component::SafePointer<MainComponent>(&comp), nodeId, slot, pKey](int res)
                                    {
                                        auto* c = safeThis.getComponent();
                                        if (c == nullptr || res == 0)
                                            return;
                                        if (res == 100 + slot)
                                            c->toggleVst3NodeLearnSlot(nodeId, slot);
                                        else if (res == 201)
                                            c->setVst3MacroControlStyle(nodeId, pKey, KnobParam::ControlStyle::Knob);
                                        else if (res == 202)
                                            c->setVst3MacroControlStyle(nodeId, pKey, KnobParam::ControlStyle::ToggleButton);
                                        else if (res == 203)
                                            c->setVst3MacroControlStyle(nodeId, pKey, KnobParam::ControlStyle::Fader);
                                        else if (res >= 500)
                                        {
                                            const auto ps = c->audioEngine.getVst3AvailableParameters(nodeId);
                                            const int idx = res - 500;
                                            if (idx >= 0 && idx < static_cast<int>(ps.size()))
                                                c->assignVst3NodeMacroParam(nodeId, slot, ps[static_cast<size_t>(idx)].paramIndex);
                                        }
                                    });
                return true;
            }
        }
    }

    return false;
}

void PluginBridgeUi::openFilePickerForNode(MainComponent& comp, const juce::String& nodeId)
{
    juce::File initDir("C:\\Program Files\\Common Files\\VST3");
    if (!initDir.isDirectory())
        initDir = juce::File::getSpecialLocation(juce::File::userHomeDirectory);

    comp.activeFileChooser = std::make_unique<juce::FileChooser>("Seleziona Plugin VST3 (.vst3)", initDir, "*.vst3");
    const auto flags = juce::FileBrowserComponent::openMode
                     | juce::FileBrowserComponent::canSelectFiles
                     | juce::FileBrowserComponent::canSelectDirectories;

    comp.activeFileChooser->launchAsync(flags,
        [safeThis = juce::Component::SafePointer<MainComponent>(&comp), nodeId](const juce::FileChooser& chooser)
        {
            auto* self = safeThis.getComponent();
            if (self == nullptr)
                return;

            const juce::File chosen = chooser.getResult();
            if (!chosen.exists() || !chosen.getFileName().endsWithIgnoreCase(".vst3"))
                return;

            dsp::ExternalPluginDescriptor desc;
            juce::String err;
            if (dsp::PluginHostManager::instance().scanSingleFile(chosen, desc, err))
            {
                self->assignVst3PluginToNode(nodeId, desc, true);
                self->initCatalogs();
            }
            else
            {
                for (auto& n : self->nodes)
                {
                    if (n.id == nodeId)
                    {
                        n.vst3PluginPath = chosen.getFullPathName();
                        n.vst3PluginId.clear();
                        n.subtitle = err.isNotEmpty() ? err : "File VST3 non valido";
                        break;
                    }
                }
                self->syncAudioRoutes();
            }
            self->repaint();
        });
}

void PluginBridgeUi::captureAllVst3NodeStates(MainComponent& comp)
{
    for (auto& n : comp.nodes)
    {
        if (!CanvasGraphHelper::isVst3NodeId(n.id))
            continue;
        const juce::String state = comp.audioEngine.captureVst3NodeStateBase64(n.id);
        if (state.isNotEmpty())
            n.vst3StateBase64 = state;
    }
}

void PluginBridgeUi::pollVst3NodesUiSync(MainComponent& comp, bool& needsRepaint)
{
    bool anyWindowBannerDirty = false;
    for (auto& n : comp.nodes)
    {
        if (!CanvasGraphHelper::isVst3NodeId(n.id))
            continue;

        mimo::audio::AudioEngine::Vst3BridgeStatusSnapshot snap;
        std::array<dsp::Vst3MacroUiState, dsp::Vst3BridgeProcessor::kMaxMacros> macros;
        std::array<int, dsp::Vst3BridgeProcessor::kMaxMacros> indices {};
        if (!comp.audioEngine.pollVst3UiSync(n.id, snap, macros, indices))
            continue;

        needsRepaint = true;
        anyWindowBannerDirty = true;

        if (snap.state == dsp::PluginBridgeState::Active && snap.pluginName.isNotEmpty())
        {
            n.label = snap.pluginName;
            n.subtitle = snap.statusMsg;
            n.vst3PluginId = snap.pluginId;
            n.vst3PluginPath = snap.pluginPath;
            n.vst3MacroParamIndices = indices;

            const int syncedCount = juce::jlimit(1, dsp::Vst3BridgeProcessor::kMaxMacros, snap.macroCount);
            if (syncedCount > n.vst3MacroCount)
            {
                for (int i = n.vst3MacroCount; i < syncedCount; ++i)
                {
                    const juce::String key = "macro" + juce::String(i + 1);
                    n.directParams.push_back({ key, "Macro " + juce::String(i + 1), 0.0f, 1.0f, 0.5f, 0.5f, "", true });
                }
                n.vst3MacroCount = syncedCount;
                n.size.x = (syncedCount <= 4) ? 420.0f : std::min(620.0f, 420.0f + static_cast<float>(syncedCount - 4) * 44.0f);
            }

            for (int i = 0; i < dsp::Vst3BridgeProcessor::kMaxMacros; ++i)
            {
                const juce::String key = "macro" + juce::String(i + 1);
                for (auto& dp : n.directParams)
                {
                    if (dp.key == key)
                    {
                        dp.label = macros[static_cast<size_t>(i)].paramName;
                        dp.value = juce::jlimit(dp.minVal, dp.maxVal,
                                                dp.minVal + macros[static_cast<size_t>(i)].valueNorm * (dp.maxVal - dp.minVal));
                        break;
                    }
                }
            }
        }
        else if (snap.state == dsp::PluginBridgeState::Loading)
        {
            n.subtitle = "Caricamento VST3...";
        }
        else if (snap.state == dsp::PluginBridgeState::Error)
        {
            n.subtitle = snap.statusMsg;
        }
        else if (snap.state == dsp::PluginBridgeState::Empty)
        {
            n.subtitle = "Plugin Bridge VST3 (vuoto)";
        }
    }

    if (anyWindowBannerDirty)
        PluginEditorWindowManager::instance().refreshAllBanners();
}

} // namespace mimo
