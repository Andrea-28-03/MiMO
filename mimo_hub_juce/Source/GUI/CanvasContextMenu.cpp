#include "CanvasContextMenu.h"
#include "TrackCardGroupUi.h"
#include "MainComponent.h"
#include "PresetCatalog.h"
#include "MiMOLookAndFeel.h"
#include <algorithm>

namespace mimo
{

namespace
{
    void addAction(juce::PopupMenu& menu, const juce::String& text, bool isEnabled, std::function<void()> action)
    {
        static int nextMenuActionId = 1000;
        if (nextMenuActionId > 900000)
            nextMenuActionId = 1000;

        juce::PopupMenu::Item item;
        item.itemID = ++nextMenuActionId;
        item.text = text;
        item.isEnabled = isEnabled;
        item.action = std::move(action);
        menu.addItem(item);
    }
}

juce::PopupMenu CanvasContextMenu::buildInstrumentsSubMenu(MainComponent& comp, juce::Point<float> worldPos)
{
    juce::PopupMenu m;
    std::vector<juce::String> cats;
    for (const auto& item : comp.instrumentCatalog)
    {
        const juce::String cat = item.category.isNotEmpty() ? item.category : "Altro";
        if (std::find(cats.begin(), cats.end(), cat) == cats.end())
            cats.push_back(cat);
    }

    for (const auto& cat : cats)
    {
        juce::PopupMenu catMenu;
        for (const auto& item : comp.instrumentCatalog)
        {
            if ((item.category.isNotEmpty() ? item.category : "Altro") != cat)
                continue;

            addAction(catMenu, item.name + " (" + item.engine + ")", true, [safeComp = juce::Component::SafePointer<MainComponent>(&comp), item, worldPos]()
            {
                if (auto* c = safeComp.getComponent())
                {
                    c->pushUndoSnapshot();
                    auto node = c->createInstrumentNodeFromCatalog(item, worldPos - juce::Point<float>{ 140.0f, 90.0f }, c->fxCounter++);
                    c->nodes.push_back(node);
                    c->selectSingleNode(node.id);
                    c->syncAudioRoutes();
                    c->repaint();
                }
            });

            if (item.id == "ins-drum-analog")
            {
                juce::PopupMenu voicesMenu;
                for (const auto& sv : PresetCatalog::getDrumSingleVoices())
                {
                    addAction(voicesMenu, sv.name + " (" + sv.engine + ")", true, [safeComp = juce::Component::SafePointer<MainComponent>(&comp), sv, worldPos]()
                    {
                        if (auto* c = safeComp.getComponent())
                        {
                            c->pushUndoSnapshot();
                            auto node = c->createInstrumentNodeFromCatalog(sv, worldPos - juce::Point<float>{ 115.0f, 65.0f }, c->fxCounter++);
                            c->nodes.push_back(node);
                            c->selectSingleNode(node.id);
                            c->syncAudioRoutes();
                            c->repaint();
                        }
                    });
                }
                catMenu.addSubMenu("Voci Singole Percussioni (8)", voicesMenu);
            }
        }
        m.addSubMenu(cat, catMenu);
    }

    return m;
}

juce::PopupMenu CanvasContextMenu::buildEffectsSubMenu(MainComponent& comp, juce::Point<float> worldPos)
{
    juce::PopupMenu m;

    for (const auto& item : comp.effectCatalog)
    {
        addAction(m, item.name + "  [" + item.category + "]", true, [safeComp = juce::Component::SafePointer<MainComponent>(&comp), item, worldPos]()
        {
            if (auto* c = safeComp.getComponent())
            {
                c->pushUndoSnapshot();
                auto node = c->createFxNodeFromCatalog(item, worldPos - juce::Point<float>{ 130.0f, 85.0f }, c->fxCounter++, false);
                c->nodes.push_back(node);
                c->selectSingleNode(node.id);
                c->syncAudioRoutes();
                c->repaint();
            }
        });
    }

    return m;
}

juce::PopupMenu CanvasContextMenu::buildHardwareSubMenu(MainComponent& comp, juce::Point<float> worldPos)
{
    juce::PopupMenu m;

    addAction(m, "Modulo Batteria Piezo (P1)", true, [safeComp = juce::Component::SafePointer<MainComponent>(&comp), worldPos]()
    {
        if (auto* c = safeComp.getComponent())
        {
            c->pushUndoSnapshot();
            if (!c->isDrumInCanvas())
                c->toggleDrumInCanvas();

            for (auto& n : c->nodes)
            {
                if (n.id == "hw-drum")
                {
                    n.pos = worldPos - n.size * 0.5f;
                    n.targetPos = n.pos;
                    n.isAnimatingPos = false;
                    break;
                }
            }
            c->repaint();
        }
    });

    auto addVisionMenuEntry = [&](const juce::String& label, const juce::String& modId)
    {
        addAction(m, label, true, [safeComp = juce::Component::SafePointer<MainComponent>(&comp), worldPos, modId]()
        {
            if (auto* c = safeComp.getComponent())
            {
                c->pushUndoSnapshot();
                const bool exists = std::any_of(c->nodes.begin(), c->nodes.end(), [&](const CanvasNode& n) {
                    return (modId == "hw-eye") ? n.isHandVisionNode() : (n.id == modId);
                });
                if (!exists)
                    c->toggleVisionModuleInCanvas(modId);

                for (auto& n : c->nodes)
                {
                    const bool match = (modId == "hw-eye") ? n.isHandVisionNode() : (n.id == modId);
                    if (match)
                    {
                        n.pos = worldPos - n.size * 0.5f;
                        n.targetPos = n.pos;
                        n.isAnimatingPos = false;
                        break;
                    }
                }
                c->repaint();
            }
        });
    };

    addVisionMenuEntry("Modulo Mani AI (Destra / Sinistra P2)", "hw-eye");
    addVisionMenuEntry("Modulo Sopracciglia AI (DX / SX)", "hw-brows");
    addVisionMenuEntry("Modulo Occhi & Sguardo AI (DX / SX)", "hw-eyes");
    addVisionMenuEntry("Modulo Sorriso AI (Intensita' & Bocca)", "hw-smile");
    addVisionMenuEntry("Modulo Baffi AI (Arriccio & Guizzi)", "hw-mustache");
    addVisionMenuEntry("Modulo Corpo Intero AI (Arti DX / SX, Busto)", "hw-body");
    addVisionMenuEntry("Gesture Mani AI (Categorie Pose DX/SX ON/OFF)", "hw-gest-hands");
    addVisionMenuEntry("Gesture Volto & Testa AI (Occhi, Cenni ON/OFF)", "hw-gest-face");
    addVisionMenuEntry("Gesture Corpo & Sport AI (Pose, Salto ON/OFF)", "hw-gest-body");
    addVisionMenuEntry("Gesture Social Multi-Persona (Tocco 2+ Persone)", "hw-gest-social");
    addVisionMenuEntry("Crowd / Spazio & Pubblico (Concerti & Mostre)", "hw-crowd-space");

    addAction(m, "Modulo Microfono Dinamico", true, [safeComp = juce::Component::SafePointer<MainComponent>(&comp), worldPos]()
    {
        if (auto* c = safeComp.getComponent())
        {
            c->pushUndoSnapshot();
            if (!c->isMicInCanvas())
                c->toggleMicInCanvas();

            for (auto& n : c->nodes)
            {
                if (n.id == "hw-mic" || n.isIntegratedMic)
                {
                    n.pos = worldPos - n.size * 0.5f;
                    n.targetPos = n.pos;
                    n.isAnimatingPos = false;
                    break;
                }
            }
            c->repaint();
        }
    });

    addAction(m, "Tastiera MIDI USB (1 Ottava & Pitch CV)", true, [safeComp = juce::Component::SafePointer<MainComponent>(&comp), worldPos]()
    {
        if (auto* c = safeComp.getComponent())
        {
            c->pushUndoSnapshot();
            CatalogItem item { "hw-midi-keyboard", "Moduli", "Tastiera MIDI USB", "MIDI / CV", "Mini-Tastiera 1 Ottava & Pitch CV", MiMOLookAndFeel::crayonLilac, false, true, {} };
            auto node = c->createInstrumentNodeFromCatalog(item, worldPos - juce::Point<float>{ 120.0f, 54.0f }, c->fxCounter++);
            c->nodes.push_back(node);
            c->selectSingleNode(node.id);
            c->syncAudioRoutes();
            c->repaint();
        }
    });

    addAction(m, "Controller MIDI Macro (4 Fader CC)", true, [safeComp = juce::Component::SafePointer<MainComponent>(&comp), worldPos]()
    {
        if (auto* c = safeComp.getComponent())
        {
            c->pushUndoSnapshot();
            CatalogItem item { "hw-midi-controller", "Moduli", "Controller MIDI Macro", "MIDI CC", "4 Fader Macro CC per Modulazione CV", MiMOLookAndFeel::crayonPeach, false, true, {} };
            auto node = c->createInstrumentNodeFromCatalog(item, worldPos - juce::Point<float>{ 105.0f, 62.0f }, c->fxCounter++);
            c->nodes.push_back(node);
            c->selectSingleNode(node.id);
            c->syncAudioRoutes();
            c->repaint();
        }
    });

    return m;
}

juce::PopupMenu CanvasContextMenu::buildUtilitySubMenu(MainComponent& comp, juce::Point<float> worldPos)
{
    juce::PopupMenu m;

    for (const auto& item : comp.utilityCatalog)
    {
        addAction(m, item.name + " (" + item.category + ")", true, [safeComp = juce::Component::SafePointer<MainComponent>(&comp), item, worldPos]()
        {
            if (auto* c = safeComp.getComponent())
            {
                c->pushUndoSnapshot();
                auto node = c->createInstrumentNodeFromCatalog(item, worldPos - juce::Point<float>{ 130.0f, 85.0f }, c->fxCounter++);
                c->nodes.push_back(node);
                c->selectSingleNode(node.id);
                c->syncAudioRoutes();
                c->repaint();
            }
        });
    }

    return m;
}

void CanvasContextMenu::showQuickAddMenu(MainComponent& comp, juce::Point<float> screenPos)
{
    const auto worldPos = comp.screenToWorld(screenPos);

    juce::PopupMenu m;
    m.addSubMenu("Moduli (Hardware)", buildHardwareSubMenu(comp, worldPos));
    m.addSubMenu("Strumenti", buildInstrumentsSubMenu(comp, worldPos));
    m.addSubMenu("Effetti", buildEffectsSubMenu(comp, worldPos));
    m.addSubMenu("Buddy (Automi & Sequencer)", buildUtilitySubMenu(comp, worldPos));

    juce::PopupMenu::Options opt;
    opt = opt.withTargetScreenArea(juce::Rectangle<int>(static_cast<int>(screenPos.x), static_cast<int>(screenPos.y), 1, 1));
    m.showMenuAsync(opt);
}

void CanvasContextMenu::showContextMenu(MainComponent& comp, juce::Point<float> screenPos)
{
    const auto worldPos = comp.screenToWorld(screenPos);

    // 1. Cerca se il click destro e' avvenuto sopra un Nodo
    for (auto it = comp.nodes.rbegin(); it != comp.nodes.rend(); ++it)
    {
        const auto box = juce::Rectangle<float>(it->pos.x, it->pos.y, it->size.x, it->size.y);
        if (box.contains(worldPos))
        {
            const juce::String clickedNodeId = it->id;
            const auto nodeType = it->type;
            const bool isBypassed = it->isBypassed;
            const juce::String nodeLabel = it->label;
            const bool hasInnerBlocks = !it->innerBlocks.empty();

            juce::PopupMenu m;
            m.addItem(1, "Nodo: " + nodeLabel, false); // Header disabilitato
            m.addSeparator();

            if (nodeType == NodeType::RockPiCentral)
            {
                juce::PopupMenu volMenu;
                addAction(volMenu, "50% (-6 dB)", true, [safeComp = juce::Component::SafePointer<MainComponent>(&comp)]() {
                    if (auto* c = safeComp.getComponent()) { c->appMasterVolume.store(0.50f); c->repaint(); }
                });
                addAction(volMenu, "75% (-2.5 dB)", true, [safeComp = juce::Component::SafePointer<MainComponent>(&comp)]() {
                    if (auto* c = safeComp.getComponent()) { c->appMasterVolume.store(0.75f); c->repaint(); }
                });
                addAction(volMenu, "100% (0 dB Nominale)", true, [safeComp = juce::Component::SafePointer<MainComponent>(&comp)]() {
                    if (auto* c = safeComp.getComponent()) { c->appMasterVolume.store(1.00f); c->repaint(); }
                });
                addAction(volMenu, "125% (+1.9 dB Boost)", true, [safeComp = juce::Component::SafePointer<MainComponent>(&comp)]() {
                    if (auto* c = safeComp.getComponent()) { c->appMasterVolume.store(1.25f); c->repaint(); }
                });
                addAction(volMenu, "150% (+3.5 dB Boost)", true, [safeComp = juce::Component::SafePointer<MainComponent>(&comp)]() {
                    if (auto* c = safeComp.getComponent()) { c->appMasterVolume.store(1.50f); c->repaint(); }
                });

                m.addSubMenu("Livello Master", volMenu);

                addAction(m, "Centra MiMO Core nel Canvas", true, [safeComp = juce::Component::SafePointer<MainComponent>(&comp)]() {
                    if (auto* c = safeComp.getComponent())
                    {
                        const float midW = static_cast<float>(c->getWidth()) * 0.5f;
                        const float midH = static_cast<float>(c->getHeight()) * 0.5f;
                        c->canvasOffset.x = (midW / c->canvasZoom);
                        c->canvasOffset.y = (midH / c->canvasZoom);
                        c->repaint();
                    }
                });

                addAction(m, "Pulisci Cavi Scollegati", true, [safeComp = juce::Component::SafePointer<MainComponent>(&comp)]() {
                    if (auto* c = safeComp.getComponent())
                    {
                        c->pushUndoSnapshot();
                        auto isNodePresent = [&](const juce::String& nId) {
                            for (const auto& n : c->nodes) if (n.id == nId) return true;
                            return false;
                        };
                        c->cables.erase(std::remove_if(c->cables.begin(), c->cables.end(),
                            [&](const CanvasCable& cable) {
                                return !isNodePresent(cable.sourceNodeId) || !isNodePresent(cable.targetNodeId);
                            }), c->cables.end());
                        c->syncAudioRoutes();
                        c->repaint();
                    }
                });
            }
            else if (nodeType == NodeType::HardwareModule)
            {
                juce::PopupMenu assignMenu;
                for (const auto& item : comp.instrumentCatalog)
                {
                    addAction(assignMenu, item.name, true, [safeComp = juce::Component::SafePointer<MainComponent>(&comp), clickedNodeId, item]() {
                        if (auto* c = safeComp.getComponent())
                        {
                            c->assignInstrumentToHardware(clickedNodeId, item);
                        }
                    });
                }
                m.addSubMenu("Assegna Strumento Sonoro", assignMenu);

                addAction(m, "Rimuovi Modulo dal Canvas", true, [safeComp = juce::Component::SafePointer<MainComponent>(&comp), clickedNodeId]() {
                    if (auto* c = safeComp.getComponent())
                    {
                        c->pushUndoSnapshot();
                        c->deleteNode(clickedNodeId);
                    }
                });
            }
            else
            {
                // Strumento, Effetto o Utility
                addAction(m, "Duplica Elemento (Ctrl+C / Ctrl+V)", true, [safeComp = juce::Component::SafePointer<MainComponent>(&comp), clickedNodeId]() {
                    if (auto* c = safeComp.getComponent())
                    {
                        c->selectSingleNode(clickedNodeId);
                        c->copySelectedNodes();
                        c->pasteNodes();
                    }
                });

                addAction(m, isBypassed ? "Attiva Audio (PWR)" : "Bypassa Audio (BYP)", true, [safeComp = juce::Component::SafePointer<MainComponent>(&comp), clickedNodeId]() {
                    if (auto* c = safeComp.getComponent())
                    {
                        c->pushUndoSnapshot();
                        for (auto& n : c->nodes)
                        {
                            if (n.id == clickedNodeId)
                            {
                                n.isBypassed = !n.isBypassed;
                                break;
                            }
                        }
                        c->syncAudioRoutes();
                        c->repaint();
                    }
                });

                addAction(m, "Elimina Nodo (CANC)", true, [safeComp = juce::Component::SafePointer<MainComponent>(&comp), clickedNodeId]() {
                    if (auto* c = safeComp.getComponent())
                    {
                        c->pushUndoSnapshot();
                        c->deleteNode(clickedNodeId);
                    }
                });
            }

            if (auto* parentGrp = TrackCardGroupUi::findGroupForNode(comp, clickedNodeId))
            {
                const juce::String grpName = parentGrp->name;
                m.addSeparator();
                addAction(m, "Rimuovi dal Gruppo (" + grpName + ")", true,
                    [safeComp = juce::Component::SafePointer<MainComponent>(&comp), clickedNodeId]()
                    {
                        if (auto* c = safeComp.getComponent())
                        {
                            c->pushUndoSnapshot();
                            TrackCardGroupUi::removeNodeFromAllGroups(*c, clickedNodeId);
                            for (auto& g : c->groups)
                                TrackCardGroupUi::fitGroupToMembers(*c, g);
                            c->repaint();
                        }
                    });
            }

            if (comp.timeline.findTrackOwningNode(clickedNodeId) != nullptr)
            {
                m.addSeparator();
                addAction(m, "Registra SOLO questo strumento in Timeline (Solo-REC)", true,
                    [safeComp = juce::Component::SafePointer<MainComponent>(&comp), clickedNodeId]()
                    {
                        if (auto* c = safeComp.getComponent())
                        {
                            if (auto* targetTrk = c->timeline.findTrackOwningNode(clickedNodeId))
                            {
                                const juce::String tid = targetTrk->id;
                                const juce::String tName = targetTrk->name;
                                for (auto& ot : c->timeline.tracks)
                                    ot.recordArmed = (ot.id == tid);
                                c->showProjectToast("REC esclusivo armato: " + tName);
                                c->markProjectDirty();
                                c->repaint();
                            }
                        }
                    });
            }

            juce::PopupMenu::Options opt;
            opt = opt.withTargetScreenArea(juce::Rectangle<int>(static_cast<int>(screenPos.x), static_cast<int>(screenPos.y), 1, 1));
            m.showMenuAsync(opt);
            return;
        }
    }

    // 2. Click destro su Canvas Libero
    juce::PopupMenu m;
    m.addSubMenu("Aggiungi Nodo... (Shift+A)", [&comp, worldPos]()
    {
        juce::PopupMenu addMenu;
        addMenu.addSubMenu("Moduli (Hardware)", buildHardwareSubMenu(comp, worldPos));
        addMenu.addSubMenu("Strumenti", buildInstrumentsSubMenu(comp, worldPos));
        addMenu.addSubMenu("Effetti", buildEffectsSubMenu(comp, worldPos));
        addMenu.addSubMenu("Buddy (Automi & Sequencer)", buildUtilitySubMenu(comp, worldPos));
        return addMenu;
    }());

    addAction(m, "Incolla (Ctrl+V)", comp.undoManager.hasClipboard(), [safeComp = juce::Component::SafePointer<MainComponent>(&comp)]() {
        if (auto* c = safeComp.getComponent())
            c->pasteNodes();
    });

    addAction(m, "Seleziona Tutti (Ctrl+A)", true, [safeComp = juce::Component::SafePointer<MainComponent>(&comp)]() {
        if (auto* c = safeComp.getComponent())
        {
            c->selectedNodeIds.clear();
            for (const auto& n : c->nodes)
                if (n.type != NodeType::RockPiCentral)
                    c->selectedNodeIds.push_back(n.id);
            if (!c->selectedNodeIds.empty())
                c->selectedNodeId = c->selectedNodeIds.back();
            c->repaint();
        }
    });

    m.addSeparator();

    addAction(m, "Resetta Vista (100% Zoom)", true, [safeComp = juce::Component::SafePointer<MainComponent>(&comp)]() {
        if (auto* c = safeComp.getComponent())
        {
            c->canvasZoom = 1.0f;
            c->canvasOffset = { 0.0f, 0.0f };
            c->repaint();
        }
    });

    addAction(m, "Centra MiMO Core", true, [safeComp = juce::Component::SafePointer<MainComponent>(&comp)]() {
        if (auto* c = safeComp.getComponent())
        {
            const float midW = static_cast<float>(c->getWidth()) * 0.5f;
            const float midH = static_cast<float>(c->getHeight()) * 0.5f;
            c->canvasOffset.x = (midW / c->canvasZoom);
            c->canvasOffset.y = (midH / c->canvasZoom);
            c->repaint();
        }
    });

    addAction(m, "Pulisci Cavi Scollegati", true, [safeComp = juce::Component::SafePointer<MainComponent>(&comp)]() {
        if (auto* c = safeComp.getComponent())
        {
            c->pushUndoSnapshot();
            auto isNodePresent = [&](const juce::String& nId) {
                for (const auto& n : c->nodes) if (n.id == nId) return true;
                return false;
            };
            c->cables.erase(std::remove_if(c->cables.begin(), c->cables.end(),
                [&](const CanvasCable& cable) {
                    return !isNodePresent(cable.sourceNodeId) || !isNodePresent(cable.targetNodeId);
                }), c->cables.end());
            c->syncAudioRoutes();
            c->repaint();
        }
    });

    m.addSeparator();

    addAction(m, "Scorciatoie da Tastiera...", true, [safeComp = juce::Component::SafePointer<MainComponent>(&comp)]() {
        if (auto* c = safeComp.getComponent())
        {
            c->shortcutsModalOpen = true;
            c->repaint();
        }
    });

    juce::PopupMenu::Options opt;
    opt = opt.withTargetScreenArea(juce::Rectangle<int>(static_cast<int>(screenPos.x), static_cast<int>(screenPos.y), 1, 1));
    m.showMenuAsync(opt);
}

void CanvasContextMenu::showCableContextMenu(MainComponent& comp, juce::Point<float> screenPos, const juce::String& cableId)
{
    const CanvasCable* found = nullptr;
    for (const auto& c : comp.cables)
        if (c.id == cableId) { found = &c; break; }
    if (found == nullptr)
        return;

    const bool currentlyWireless = found->isWirelessBus;
    const juce::String defaultBus = found->isSync ? "Bus Sync"
                                  : (found->isModulation ? "Bus CV"
                                  : (found->isTrigger ? "Bus Trig" : "Bus Spazio"));

    juce::PopupMenu m;
    m.addItem(1, "Connessione Cavo", false);
    m.addSeparator();

    addAction(m, currentlyWireless ? "Ripristina Cavo Fisico" : ("Converti in Bus Wireless (" + defaultBus + ")"), true,
        [safeComp = juce::Component::SafePointer<MainComponent>(&comp), cableId, currentlyWireless, defaultBus]()
        {
            if (auto* c = safeComp.getComponent())
            {
                c->pushUndoSnapshot();
                for (auto& cb : c->cables)
                {
                    if (cb.id == cableId)
                    {
                        cb.isWirelessBus = !currentlyWireless;
                        if (cb.isWirelessBus && cb.busName.isEmpty())
                            cb.busName = defaultBus;
                        break;
                    }
                }
                c->repaint();
            }
        });

    if (!currentlyWireless)
    {
        juce::PopupMenu busNames;
        for (const char* bName : { "Bus Spazio", "Bus Delay", "Bus Sync", "Bus Master", "Bus CV" })
        {
            const juce::String chosen(bName);
            addAction(busNames, chosen, true, [safeComp = juce::Component::SafePointer<MainComponent>(&comp), cableId, chosen]()
            {
                if (auto* c = safeComp.getComponent())
                {
                    c->pushUndoSnapshot();
                    for (auto& cb : c->cables)
                    {
                        if (cb.id == cableId)
                        {
                            cb.isWirelessBus = true;
                            cb.busName = chosen;
                            break;
                        }
                    }
                    c->repaint();
                }
            });
        }
        m.addSubMenu("Scegli Nome Bus Wireless...", busNames);
    }

    m.addSeparator();
    addAction(m, "Elimina Cavo", true, [safeComp = juce::Component::SafePointer<MainComponent>(&comp), cableId]()
    {
        if (auto* c = safeComp.getComponent())
        {
            c->pushUndoSnapshot();
            c->cables.erase(std::remove_if(c->cables.begin(), c->cables.end(),
                [&](const CanvasCable& cb) { return cb.id == cableId; }), c->cables.end());
            if (c->selectedCableId == cableId) c->selectedCableId.clear();
            c->syncAudioRoutes();
            c->repaint();
        }
    });

    juce::PopupMenu::Options opt;
    opt = opt.withTargetScreenArea(juce::Rectangle<int>(static_cast<int>(screenPos.x), static_cast<int>(screenPos.y), 1, 1));
    m.showMenuAsync(opt);
}

void CanvasContextMenu::showGroupContextMenu(MainComponent& comp, juce::Point<float> screenPos, const juce::String& groupId)
{
    const CanvasGroup* found = nullptr;
    for (const auto& g : comp.groups)
        if (g.id == groupId) { found = &g; break; }
    if (found == nullptr)
        return;

    const bool isCollapsed = found->isCollapsed;
    const juce::String gName = found->name;

    juce::PopupMenu m;
    m.addItem(1, "Gruppo: " + gName, false);
    m.addSeparator();

    addAction(m, "Rinomina Gruppo (F2)", true, [safeComp = juce::Component::SafePointer<MainComponent>(&comp), groupId]() {
        if (auto* c = safeComp.getComponent())
        {
            for (const auto& g : c->groups)
                if (g.id == groupId) { c->editingGroupId = g.id; c->editingGroupText = g.name; c->selectedGroupId = g.id; break; }
            c->repaint();
        }
    });

    addAction(m, "Adatta ai Nodi (Fit to Content)", !isCollapsed, [safeComp = juce::Component::SafePointer<MainComponent>(&comp), groupId]() {
        if (auto* c = safeComp.getComponent())
        {
            c->pushUndoSnapshot();
            for (auto& g : c->groups)
                if (g.id == groupId) { TrackCardGroupUi::fitGroupToMembers(*c, g); break; }
            c->repaint();
        }
    });

    addAction(m, isCollapsed ? "Espandi Gruppo" : "Collassa in Track Card", true, [safeComp = juce::Component::SafePointer<MainComponent>(&comp), groupId]() {
        if (auto* c = safeComp.getComponent())
        {
            for (auto& g : c->groups)
                if (g.id == groupId) { TrackCardGroupUi::toggleGroupCollapse(*c, g); break; }
        }
    });

    addAction(m, "Seleziona Tutti i Membri", true, [safeComp = juce::Component::SafePointer<MainComponent>(&comp), groupId]() {
        if (auto* c = safeComp.getComponent())
            TrackCardGroupUi::selectGroupMembers(*c, groupId);
    });

    juce::PopupMenu colMenu;
    struct ColOpt { const char* name; juce::Colour col; };
    const ColOpt opts[6] = {
        { "Ocra Tempo", MiMOLookAndFeel::crayonOchre },
        { "Salvia Mix", MiMOLookAndFeel::crayonSage },
        { "Ciano Input", MiMOLookAndFeel::crayonCyan },
        { "Lilla Effetti", MiMOLookAndFeel::crayonLilac },
        { "Terracotta Strumenti", MiMOLookAndFeel::familyInstrument },
        { "Magenta Visual", MiMOLookAndFeel::familyVisual }
    };
    for (const auto& o : opts)
    {
        addAction(colMenu, o.name, true, [safeComp = juce::Component::SafePointer<MainComponent>(&comp), groupId, col = o.col]() {
            if (auto* c = safeComp.getComponent())
            {
                c->pushUndoSnapshot();
                for (auto& g : c->groups)
                    if (g.id == groupId) { g.colour = col; g.crayonColour = col; break; }
                c->repaint();
            }
        });
    }
    m.addSubMenu("Cambia Colore...", colMenu);

    m.addSeparator();
    addAction(m, "Duplica Gruppo e Nodi", true, [safeComp = juce::Component::SafePointer<MainComponent>(&comp), groupId]() {
        if (auto* c = safeComp.getComponent())
            TrackCardGroupUi::duplicateGroupWithNodes(*c, groupId);
    });
    addAction(m, "Sciogli Gruppo (Ctrl+Shift+G)", true, [safeComp = juce::Component::SafePointer<MainComponent>(&comp), groupId]() {
        if (auto* c = safeComp.getComponent())
            TrackCardGroupUi::ungroup(*c, groupId);
    });
    addAction(m, "Elimina Gruppo e Nodi", true, [safeComp = juce::Component::SafePointer<MainComponent>(&comp), groupId]() {
        if (auto* c = safeComp.getComponent())
            TrackCardGroupUi::deleteGroupWithNodes(*c, groupId);
    });

    juce::PopupMenu::Options opt;
    opt = opt.withTargetScreenArea(juce::Rectangle<int>(static_cast<int>(screenPos.x), static_cast<int>(screenPos.y), 1, 1));
    m.showMenuAsync(opt);
}

} // namespace mimo
