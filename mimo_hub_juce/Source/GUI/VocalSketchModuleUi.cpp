#include "VocalSketchModuleUi.h"
#include "MainComponent.h"
#include "MiMOLookAndFeel.h"
#include "../Devices/HardwareManager.h"
#include "../Devices/HardwareWorkers.h"
#include "../Audio/Modules/Utilities/VocalSketchBuddyNode.h"
#include "../Audio/Modules/Utilities/AdvancedSequencerUnits.h"
#include "../Audio/Modules/Utilities/ParsimoniousChordNode.h"
#include "../Audio/Modules/Utilities/BuddyStyleDirectorNode.h"
#include "../Audio/Modules/Utilities/MusicStylePresets.h"
#include <cmath>

namespace mimo
{

namespace
{
struct VocalSketchLayout
{
    juce::Rectangle<float> micChipBtn;
    juce::Rectangle<float> modeMelBtn;
    juce::Rectangle<float> modeBeatBtn;
    juce::Rectangle<float> modeFullBtn;
    juce::Rectangle<float> recBtn;
    juce::Rectangle<float> playRecBtn;
    juce::Rectangle<float> clearBtn;
    juce::Rectangle<float> waveBox;
    juce::Rectangle<float> quantBtn;
    juce::Rectangle<float> rootBtn;
    juce::Rectangle<float> scaleBtn;
    juce::Rectangle<float> bpmBtn;
    juce::Rectangle<float> styleBtn;
    juce::Rectangle<float> statusBox;
    juce::Rectangle<float> explodeBtn;
};

VocalSketchLayout computeLayout(const juce::Rectangle<float>& box) noexcept
{
    VocalSketchLayout L;
    L.micChipBtn = { box.getRight() - 146.0f, box.getY() + 8.0f, 134.0f, 22.0f };
    const float x = box.getX() + 14.0f;
    const float w = box.getWidth() - 28.0f;
    const float modeY = box.getY() + 42.0f;
    const float btnW = (w - 10.0f) / 3.0f;
    L.modeMelBtn  = { x, modeY, btnW, 24.0f };
    L.modeBeatBtn = { L.modeMelBtn.getRight() + 5.0f, modeY, btnW, 24.0f };
    L.modeFullBtn = { L.modeBeatBtn.getRight() + 5.0f, modeY, btnW, 24.0f };

    const float recY = modeY + 30.0f;
    L.recBtn     = { x, recY, w - 134.0f, 44.0f };
    L.playRecBtn = { L.recBtn.getRight() + 5.0f, recY, 72.0f, 44.0f };
    L.clearBtn   = { L.playRecBtn.getRight() + 5.0f, recY, 52.0f, 44.0f };

    L.waveBox = { x, recY + 50.0f, w, 40.0f };

    const float chipY = L.waveBox.getBottom() + 6.0f;
    const float chipW = (w - 15.0f) / 4.0f;
    L.quantBtn = { x, chipY, chipW, 24.0f };
    L.rootBtn  = { L.quantBtn.getRight() + 5.0f, chipY, chipW, 24.0f };
    L.scaleBtn = { L.rootBtn.getRight() + 5.0f, chipY, chipW, 24.0f };
    L.bpmBtn   = { L.scaleBtn.getRight() + 5.0f, chipY, chipW, 24.0f };

    L.styleBtn   = { x, chipY + 28.0f, w, 24.0f };
    L.statusBox  = { x, L.styleBtn.getBottom() + 4.0f, w, 20.0f };
    L.explodeBtn = { x, L.statusBox.getBottom() + 4.0f, w, 44.0f };
    return L;
}
} // namespace

const CatalogItem* VocalSketchModuleUi::findCatalogItem(const MainComponent& comp, const juce::String& idPrefix) noexcept
{
    for (const auto& it : comp.utilityCatalog)
        if (it.id.startsWithIgnoreCase(idPrefix)) return &it;
    for (const auto& it : comp.instrumentCatalog)
        if (it.id.startsWithIgnoreCase(idPrefix)) return &it;
    return nullptr;
}

bool VocalSketchModuleUi::isVocalSketchId(const juce::String& id) noexcept
{
    return id.startsWithIgnoreCase("buddy-vocal-sketch");
}

dsp::VocalSketchBuddyNode* VocalSketchModuleUi::findProc(MainComponent& comp, const juce::String& nodeId) noexcept
{
    for (const auto& gn : comp.audioEngine.getGraphNodesSnapshot())
        if (gn->id == nodeId)
            return dynamic_cast<dsp::VocalSketchBuddyNode*>(gn->processor.get());
    return nullptr;
}

bool VocalSketchModuleUi::paintIfHandled(juce::Graphics& g,
                                         MainComponent& comp,
                                         const CanvasNode& node,
                                         const juce::Rectangle<float>& box,
                                         int seed,
                                         bool isNodeSelected,
                                         juce::Colour glow)
{
    if (!isVocalSketchId(node.id))
        return false;

    const juce::Colour accentCol = MiMOLookAndFeel::crayonOchre;
    const juce::Colour activeCol = isNodeSelected ? MiMOLookAndFeel::fountainInk : accentCol.darker(0.15f);

    MiMOLookAndFeel::drawSketchBox(g, box, seed, MiMOLookAndFeel::paperCard, 0.96f, activeCol, 2.0f);

    const juce::Rectangle<float> headerBar(box.getX() + 4.0f, box.getY() + 4.0f, box.getWidth() - 8.0f, 30.0f);
    g.setColour(accentCol.withAlpha(0.22f));
    g.fillRoundedRectangle(headerBar, 7.0f);

    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(13.0f, juce::Font::bold));
    g.drawText("Vocal Sketch Buddy", static_cast<int>(box.getX() + 14.0f), static_cast<int>(box.getY() + 7.0f),
               static_cast<int>(box.getWidth() - 166.0f), 18, juce::Justification::centredLeft, true);

    const auto L = computeLayout(box);
    const bool micOk = (comp.micStateAtomic.load() == static_cast<int>(HwState::Running));
    const juce::String micTxt = micOk ? ("Mic: " + comp.getMicDeviceLabel()) : "Mic: Off / Scegli";
    MiMOLookAndFeel::drawSketchBox(g, L.micChipBtn, seed + 20,
                                   micOk ? MiMOLookAndFeel::crayonMint : MiMOLookAndFeel::crayonCherry,
                                   micOk ? 0.35f : 0.25f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(9.5f, juce::Font::bold));
    g.drawText(micTxt, L.micChipBtn.reduced(6.0f, 0.0f).toNearestInt(), juce::Justification::centred, true);

    if (glow.getAlpha() > 0)
    {
        g.setColour(glow.withAlpha(0.25f));
        g.drawRoundedRectangle(box.expanded(3.0f), 11.0f, 2.5f);
    }

    auto* proc = findProc(comp, node.id);
    const auto status = proc ? proc->getStatus() : dsp::VocalSketchBuddyNode::Status::Empty;
    const auto mode = proc ? proc->getMode() : dsp::VocalSketchBuddyNode::SketchMode::FullIdea;

    auto drawBtn = [&](const juce::Rectangle<float>& r, const juce::String& txt, juce::Colour bg, float alpha, bool bold, int s)
    {
        MiMOLookAndFeel::drawSketchBox(g, r, s, bg, alpha);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(10.0f, bold ? juce::Font::bold : juce::Font::plain));
        g.drawText(txt, r.toNearestInt(), juce::Justification::centred, true);
    };

    drawBtn(L.modeMelBtn,  "Melodia",      mode == dsp::VocalSketchBuddyNode::SketchMode::Melody ? accentCol : MiMOLookAndFeel::paperBg, mode == dsp::VocalSketchBuddyNode::SketchMode::Melody ? 0.85f : 0.6f, true, seed + 1);
    drawBtn(L.modeBeatBtn, "Beatbox",      mode == dsp::VocalSketchBuddyNode::SketchMode::Beatbox ? accentCol : MiMOLookAndFeel::paperBg, mode == dsp::VocalSketchBuddyNode::SketchMode::Beatbox ? 0.85f : 0.6f, true, seed + 2);
    drawBtn(L.modeFullBtn, "Idea Canzone", mode == dsp::VocalSketchBuddyNode::SketchMode::FullIdea ? accentCol : MiMOLookAndFeel::paperBg, mode == dsp::VocalSketchBuddyNode::SketchMode::FullIdea ? 0.85f : 0.6f, true, seed + 3);

    const bool isRec = (status == dsp::VocalSketchBuddyNode::Status::Recording);
    const juce::Colour recBg = isRec ? juce::Colour(0xFFDC2626) : MiMOLookAndFeel::crayonCherry;
    MiMOLookAndFeel::drawSketchBox(g, L.recBtn, seed + 4, recBg, isRec ? 0.92f : 0.22f);
    g.setColour(isRec ? juce::Colours::white : MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(12.5f, juce::Font::bold));
    const juce::String recLabel = isRec
        ? ("STOP (" + juce::String(proc ? proc->getRecordedSeconds() : 0.0f, 1) + "s)")
        : "Canticchia";
    g.drawText(recLabel, L.recBtn.toNearestInt(), juce::Justification::centred);

    const bool hasRec = (proc != nullptr && proc->hasRecordedAudio());
    const bool isPlayingRec = (proc != nullptr && proc->isPlayingRecording());
    MiMOLookAndFeel::drawSketchBox(g, L.playRecBtn, seed + 15,
                                   isPlayingRec ? MiMOLookAndFeel::crayonSage : MiMOLookAndFeel::paperBg,
                                   hasRec ? (isPlayingRec ? 0.90f : 0.72f) : 0.35f);
    g.setColour(MiMOLookAndFeel::fountainInk.withAlpha(hasRec ? 1.0f : 0.4f));
    g.setFont(juce::Font(10.5f, juce::Font::bold));
    g.drawText(isPlayingRec ? "Stop" : "Ascolta", L.playRecBtn.toNearestInt(), juce::Justification::centred);

    drawBtn(L.clearBtn, "Reset", MiMOLookAndFeel::paperBg, 0.7f, true, seed + 5);

    MiMOLookAndFeel::drawSketchBox(g, L.waveBox, seed + 6, MiMOLookAndFeel::paperBg, 0.75f);
    if (proc != nullptr)
    {
        const int bins = dsp::VocalSketchBuddyNode::kWaveformBins;
        const float bw = (L.waveBox.getWidth() - 12.0f) / static_cast<float>(bins);
        const float midY = L.waveBox.getCentreY();
        const float maxH = (L.waveBox.getHeight() - 8.0f) * 0.5f;
        for (int i = 0; i < bins; ++i)
        {
            const float v = juce::jlimit(0.05f, 1.0f, proc->getWaveformBin(i) * 2.5f);
            const float bx = L.waveBox.getX() + 6.0f + static_cast<float>(i) * bw;
            const float bh = v * maxH;
            g.setColour(isRec ? juce::Colour(0xFFDC2626) : accentCol.darker(0.1f));
            g.fillRoundedRectangle(bx, midY - bh, std::max(2.0f, bw - 2.0f), std::max(2.0f, bh * 2.0f), 1.5f);
        }
    }

    const int qPct = proc ? juce::roundToInt(proc->getQuantizeAmount() * 100.0f) : 85;
    const auto snap = proc ? proc->getResultSnapshot() : dsp::VocalSketchBuddyNode::TranscriptionResult {};
    static const char* kNoteNames[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const bool autoBpm = proc ? proc->isAutoBpmEnabled() : true;
    const int styleIdx = proc ? proc->getSelectedStyleIdx() : -1;

    drawBtn(L.quantBtn, "Q: " + juce::String(qPct) + "%", MiMOLookAndFeel::paperBg, 0.75f, true, seed + 8);
    drawBtn(L.rootBtn,  "Key: " + juce::String(kNoteNames[snap.rootNote % 12]), MiMOLookAndFeel::paperBg, 0.75f, true, seed + 9);
    drawBtn(L.scaleBtn, snap.scaleType == 0 ? "Magg" : "Min", MiMOLookAndFeel::paperBg, 0.75f, true, seed + 10);
    drawBtn(L.bpmBtn,   autoBpm ? "BPM:Auto" : "BPM:Sync", autoBpm ? accentCol.withAlpha(0.35f) : MiMOLookAndFeel::paperBg, 0.75f, true, seed + 11);

    const juce::String styleText = (styleIdx < 0)
        ? "Stile: Accordi Voce (Fedele al canticchio)"
        : ("Stile: " + juce::String(dsp::styles::getStyleDef(styleIdx).name) + " + Buddy Director");
    drawBtn(L.styleBtn, styleText, styleIdx >= 0 ? juce::Colour(0xFFE07A22).withAlpha(0.30f) : MiMOLookAndFeel::paperBg, 0.78f, true, seed + 12);

    juce::String statusStr = "Premi Canticchia e registra 2-8 battute";
    juce::Colour statusCol = MiMOLookAndFeel::fountainInk.withAlpha(0.75f);
    if (status == dsp::VocalSketchBuddyNode::Status::Recording)
    {
        statusStr = "Ascolto dal microfono... canta la tua idea";
        statusCol = juce::Colour(0xFFDC2626);
    }
    else if (status == dsp::VocalSketchBuddyNode::Status::Processing)
    {
        statusStr = "Trascrivo melodia, ritmo e accordi...";
    }
    else if (status == dsp::VocalSketchBuddyNode::Status::Error && proc != nullptr)
    {
        statusStr = proc->getErrorMessage();
        statusCol = juce::Colour(0xFFDC2626);
    }
    else if (status == dsp::VocalSketchBuddyNode::Status::Ready)
    {
        statusStr = snap.summaryText;
        statusCol = MiMOLookAndFeel::crayonSage.darker(0.35f);
    }
    g.setColour(statusCol);
    g.setFont(juce::Font(10.5f, juce::Font::bold));
    g.drawText(statusStr, L.statusBox.toNearestInt(), juce::Justification::centred, true);

    const bool ready = (status == dsp::VocalSketchBuddyNode::Status::Ready);
    const juce::String uidSuffix = "-vs-" + node.id;
    const bool alreadyExploded = std::any_of(comp.nodes.begin(), comp.nodes.end(), [&](const CanvasNode& n) {
        return n.id.endsWith(uidSuffix);
    });
    MiMOLookAndFeel::drawSketchBox(g, L.explodeBtn, seed + 7,
                                   ready ? MiMOLookAndFeel::crayonSage : MiMOLookAndFeel::paperBg,
                                   ready ? 0.85f : 0.45f);
    g.setColour(MiMOLookAndFeel::fountainInk.withAlpha(ready ? 1.0f : 0.45f));
    g.setFont(juce::Font(12.5f, juce::Font::bold));
    g.drawText(alreadyExploded ? "Aggiorna Parte Canzone sul Canvas" : "Esplodi in Parte Canzone sul Canvas",
               L.explodeBtn.toNearestInt(), juce::Justification::centred);

    return true;
}

bool VocalSketchModuleUi::handleMouseDownIfHandled(MainComponent& comp,
                                                   CanvasNode& node,
                                                   const juce::Point<float>& worldPt)
{
    if (!isVocalSketchId(node.id))
        return false;

    auto* proc = findProc(comp, node.id);
    if (proc == nullptr)
        return false;

    const juce::Rectangle<float> box(node.pos.x, node.pos.y, node.size.x, node.size.y);
    const auto L = computeLayout(box);

    if (L.micChipBtn.contains(worldPt))
    {
        juce::StringArray mics;
        {
            const juce::ScopedLock sl(comp.micInfoLock);
            mics = comp.micDeviceList;
        }
        juce::PopupMenu menu;
        const int curIdx = comp.micDeviceIndex.load();
        if (mics.isEmpty())
            menu.addItem(1001, "Attiva / Rileva Microfono Master");
        else
        {
            for (int i = 0; i < mics.size(); ++i)
                menu.addItem(i + 1, "Mic: " + mics[i], true, i == curIdx);
        }
        menu.addSeparator();
        menu.addItem(2000, "Impostazioni Ingressi Master...");
        menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&comp), [&comp, mics](int res)
        {
            if (res == 1001)
            {
                HardwareManager::startRealMicrophone(comp);
                comp.repaint();
            }
            else if (res >= 1 && res <= mics.size())
            {
                const int idx = res - 1;
                comp.micDeviceIndex.store(idx);
                {
                    const juce::ScopedLock sl(comp.micInfoLock);
                    comp.micDeviceName = mics[idx];
                }
                HardwareManager::startRealMicrophone(comp);
                if (comp.micWorker != nullptr)
                    comp.micWorker->requestReopen();
                comp.saveSettings();
                comp.repaint();
            }
            else if (res == 2000)
            {
                comp.settingsModalTab = 0;
                comp.audioStudioModalOpen = true;
                HardwareManager::updateHardwareDeviceStates(comp);
                comp.repaint();
            }
        });
        return true;
    }

    if (L.modeMelBtn.contains(worldPt))  { proc->setMode(dsp::VocalSketchBuddyNode::SketchMode::Melody);   comp.repaint(); return true; }
    if (L.modeBeatBtn.contains(worldPt)) { proc->setMode(dsp::VocalSketchBuddyNode::SketchMode::Beatbox);  comp.repaint(); return true; }
    if (L.modeFullBtn.contains(worldPt)) { proc->setMode(dsp::VocalSketchBuddyNode::SketchMode::FullIdea); comp.repaint(); return true; }

    if (L.recBtn.contains(worldPt))
    {
        if (proc->getStatus() == dsp::VocalSketchBuddyNode::Status::Recording)
        {
            comp.samplerRecordingActive.store(false, std::memory_order_relaxed);
            proc->stopRecordingAndAnalyze();
        }
        else
        {
            comp.samplerRecordingActive.store(true, std::memory_order_relaxed);
            HardwareManager::updateHardwareDeviceStates(comp);
            proc->startRecording();
        }
        comp.repaint();
        return true;
    }

    if (L.playRecBtn.contains(worldPt))
    {
        if (proc->hasRecordedAudio())
            proc->togglePlaybackRecording();
        comp.repaint();
        return true;
    }

    if (L.clearBtn.contains(worldPt))
    {
        proc->clearSketch();
        comp.repaint();
        return true;
    }

    if (L.quantBtn.contains(worldPt))
    {
        const int cur = juce::roundToInt(proc->getQuantizeAmount() * 100.0f);
        float next = 0.85f;
        if (cur < 25)       next = 0.50f;
        else if (cur < 70)  next = 0.85f;
        else if (cur < 95)  next = 1.00f;
        else                next = 0.00f;
        proc->setQuantizeAmount(next);
        comp.repaint();
        return true;
    }

    if (L.rootBtn.contains(worldPt))
    {
        const auto s = proc->getResultSnapshot();
        proc->setResultRootAndScale((s.rootNote + 1) % 12, s.scaleType);
        comp.repaint();
        return true;
    }

    if (L.scaleBtn.contains(worldPt))
    {
        const auto s = proc->getResultSnapshot();
        proc->setResultRootAndScale(s.rootNote, 1 - (s.scaleType % 2));
        comp.repaint();
        return true;
    }

    if (L.bpmBtn.contains(worldPt))
    {
        proc->setAutoBpmEnabled(!proc->isAutoBpmEnabled());
        comp.repaint();
        return true;
    }

    if (L.styleBtn.contains(worldPt))
    {
        const int cur = proc->getSelectedStyleIdx();
        const int next = (cur >= dsp::styles::kNumStyles - 1) ? -1 : (cur + 1);
        proc->setSelectedStyleIdx(next);
        comp.repaint();
        return true;
    }

    if (L.explodeBtn.contains(worldPt)
        && proc->getStatus() == dsp::VocalSketchBuddyNode::Status::Ready)
    {
        explodeToCanvas(comp, node, *proc);
        return true;
    }

    return false;
}

void VocalSketchModuleUi::explodeToCanvas(MainComponent& comp, CanvasNode& sourceNode, dsp::VocalSketchBuddyNode& proc)
{
    const auto res = proc.getResultSnapshot();
    if (!res.valid)
        return;

    comp.pushUndoSnapshot();

    const int baseSeed = static_cast<int>(juce::Time::getMillisecondCounter() & 0xFFFF);
    const juce::String uid = "vs-" + sourceNode.id;
    const juce::Point<float> origin(sourceNode.pos.x + sourceNode.size.x + 70.0f, sourceNode.pos.y);

    auto findNodeById = [&](const juce::String& id) -> bool
    {
        return std::any_of(comp.nodes.begin(), comp.nodes.end(), [&](const CanvasNode& n) { return n.id == id; });
    };

    juce::String mixerId;
    juce::String masterBpmId;
    juce::String styleDirId;
    for (const auto& n : comp.nodes)
    {
        if (mixerId.isEmpty() && (n.type == NodeType::SongMixer || n.id.startsWithIgnoreCase("node-song-mixer")))
            mixerId = n.id;
        if (masterBpmId.isEmpty() && n.id.startsWithIgnoreCase("buddy-bpm"))
            masterBpmId = n.id;
        if (styleDirId.isEmpty() && n.id.startsWithIgnoreCase("buddy-style-director"))
            styleDirId = n.id;
    }

    auto findFreeMixerPin = [&]() -> juce::String
    {
        for (int ch = 1; ch <= 8; ++ch)
        {
            const juce::String pin = "audio:ch" + juce::String(ch);
            const bool used = std::any_of(comp.cables.begin(), comp.cables.end(), [&](const CanvasCable& c) {
                return c.targetNodeId == mixerId && c.targetPinId == pin;
            });
            if (!used)
                return pin;
        }
        return "audio:ch1";
    };

    auto addCableIfMissing = [&](const juce::String& srcId, const juce::String& srcPin,
                                 const juce::String& dstId, const juce::String& dstPin,
                                 juce::Colour col, bool isTrig, bool isSync)
    {
        if (srcId.isEmpty() || dstId.isEmpty()) return;
        const bool exists = std::any_of(comp.cables.begin(), comp.cables.end(), [&](const CanvasCable& c) {
            return c.sourceNodeId == srcId && c.sourcePinId == srcPin
                && c.targetNodeId == dstId && c.targetPinId == dstPin;
        });
        if (exists) return;

        CanvasCable c;
        c.id = "cab-" + uid + "-" + juce::String(comp.cables.size() + 1);
        c.sourceNodeId = srcId;
        c.sourcePinId = srcPin;
        c.targetNodeId = dstId;
        c.targetPinId = dstPin;
        c.colour = col;
        c.isTrigger = isTrig;
        c.isSync = isSync;
        comp.cables.push_back(std::move(c));
    };

    std::vector<juce::String> createdIds;
    const int styleIdx = proc.getSelectedStyleIdx();
    const juce::String pianoRollId = "util-piano-roll-" + uid;
    const juce::String melInstId   = "ins-melody-" + uid;
    const juce::String parsiId     = "buddy-parsimonious-" + uid;
    const juce::String padInstId   = "ins-pad-" + uid;
    const juce::String drumGridId  = "util-drum-grid-sequencer-" + uid;
    const juce::String drumKitId   = "ins-drum-analog-" + uid;
    const juce::String ownedStyleId = "buddy-style-director-" + uid;

    // 0. Buddy Style & Hand Director (se selezionato uno Stile 0..5 e non esiste gia sul Canvas)
    if (styleIdx >= 0 && styleDirId.isEmpty())
    {
        if (const auto* sdItem = findCatalogItem(comp, "buddy-style-director"))
        {
            auto sdNode = CanvasGraphHelper::createInstrumentNodeFromCatalog(*sdItem, { origin.x - 10.0f, origin.y - 230.0f }, baseSeed + 5);
            sdNode.id = ownedStyleId;
            styleDirId = ownedStyleId;
            comp.nodes.push_back(std::move(sdNode));
        }
    }
    if (styleDirId.isNotEmpty() && findNodeById(styleDirId))
        createdIds.push_back(styleDirId);

    // 1. Melodia -> Piano Roll Libero + Strumento SF2 Avanzato (Piano Gran Coda o Electric Keys)
    if (res.noteCount > 0)
    {
        if (!findNodeById(pianoRollId))
        {
            if (const auto* prItem = findCatalogItem(comp, "util-piano-roll"))
            {
                auto prNode = CanvasGraphHelper::createInstrumentNodeFromCatalog(*prItem, origin, baseSeed + 10);
                prNode.id = pianoRollId;
                comp.nodes.push_back(std::move(prNode));
            }
        }
        createdIds.push_back(pianoRollId);
        addCableIfMissing(masterBpmId, "sync:bpm", pianoRollId, "sync:bpm", MiMOLookAndFeel::crayonOchre, false, true);
        if (styleDirId.isNotEmpty())
            addCableIfMissing(styleDirId, "sync:bpm", pianoRollId, "sync:bpm", MiMOLookAndFeel::crayonOchre, false, true);

        if (!findNodeById(melInstId))
        {
            const bool useEp = (styleIdx == 0 || styleIdx == 2 || styleIdx == 5); // House / Hip-Hop / Afro
            const CatalogItem* instItem = findCatalogItem(comp, useEp ? "ins-cat-02" : "ins-cat-01");
            if (instItem == nullptr) instItem = findCatalogItem(comp, "ins-felt-piano");
            if (instItem != nullptr)
            {
                auto instNode = CanvasGraphHelper::createInstrumentNodeFromCatalog(*instItem, { origin.x + 410.0f, origin.y }, baseSeed + 20);
                instNode.id = melInstId;
                comp.nodes.push_back(std::move(instNode));
                if (mixerId.isNotEmpty())
                    addCableIfMissing(melInstId, "audio:out", mixerId, findFreeMixerPin(), MiMOLookAndFeel::fountainInk, false, false);
            }
        }
        createdIds.push_back(melInstId);
        addCableIfMissing(pianoRollId, "midi:out", melInstId, "midi:in", MiMOLookAndFeel::crayonLilac, false, false);

        // 2. Armonia -> Parsimonious Chord Machine -> Pad / Electric Keys SF2 via MIDI (zero drone interno)
        if (proc.getMode() == dsp::VocalSketchBuddyNode::SketchMode::FullIdea)
        {
            if (!findNodeById(parsiId))
            {
                if (const auto* parsiItem = findCatalogItem(comp, "buddy-parsimonious"))
                {
                    auto parsiNode = CanvasGraphHelper::createInstrumentNodeFromCatalog(*parsiItem, { origin.x, origin.y + 250.0f }, baseSeed + 30);
                    parsiNode.id = parsiId;
                    comp.nodes.push_back(std::move(parsiNode));
                }
            }
            createdIds.push_back(parsiId);
            addCableIfMissing(masterBpmId, "sync:bpm", parsiId, "sync:bpm", MiMOLookAndFeel::crayonOchre, false, true);
            if (styleDirId.isNotEmpty())
            {
                addCableIfMissing(styleDirId, "sync:bpm", parsiId, "sync:bpm", MiMOLookAndFeel::crayonOchre, false, true);
                addCableIfMissing(styleDirId, "sync:chord", parsiId, "sync:chord", juce::Colour(0xFF34A853), false, true);
            }
            else
            {
                addCableIfMissing(sourceNode.id, "sync:chord", parsiId, "sync:chord", juce::Colour(0xFF34A853), false, true);
            }

            if (!findNodeById(padInstId))
            {
                const CatalogItem* padItem = findCatalogItem(comp, "ins-cat-11"); // Synth Pad & Atmosfere SF2
                if (padItem == nullptr) padItem = findCatalogItem(comp, "ins-cat-02");
                if (padItem == nullptr) padItem = findCatalogItem(comp, "ins-synth-va");
                if (padItem != nullptr)
                {
                    auto padNode = CanvasGraphHelper::createInstrumentNodeFromCatalog(*padItem, { origin.x + 410.0f, origin.y + 250.0f }, baseSeed + 35);
                    padNode.id = padInstId;
                    comp.nodes.push_back(std::move(padNode));
                    if (mixerId.isNotEmpty())
                        addCableIfMissing(padInstId, "audio:out", mixerId, findFreeMixerPin(), MiMOLookAndFeel::fountainInk, false, false);
                }
            }
            if (findNodeById(padInstId))
            {
                createdIds.push_back(padInstId);
                addCableIfMissing(parsiId, "midi:out", padInstId, "midi:in", MiMOLookAndFeel::crayonLilac, false, false);
            }
            else if (mixerId.isNotEmpty())
            {
                addCableIfMissing(parsiId, "audio:out", mixerId, findFreeMixerPin(), MiMOLookAndFeel::fountainInk, false, false);
            }
        }
    }

    // 3. Ritmo (Beatbox o groove da MusicStylePresets) -> Drum Sequencer + Kit Percussioni
    const bool wantDrums = (res.drumHitCount > 0) || (proc.getMode() == dsp::VocalSketchBuddyNode::SketchMode::FullIdea);
    if (wantDrums)
    {
        if (!findNodeById(drumGridId))
        {
            if (const auto* dgItem = findCatalogItem(comp, "util-drum-grid-sequencer"))
            {
                auto dgNode = CanvasGraphHelper::createInstrumentNodeFromCatalog(*dgItem, { origin.x, origin.y + 470.0f }, baseSeed + 40);
                dgNode.id = drumGridId;
                comp.nodes.push_back(std::move(dgNode));
            }
        }
        createdIds.push_back(drumGridId);
        addCableIfMissing(masterBpmId, "sync:bpm", drumGridId, "sync:bpm", MiMOLookAndFeel::crayonOchre, false, true);
        if (styleDirId.isNotEmpty())
            addCableIfMissing(styleDirId, "sync:bpm", drumGridId, "sync:bpm", MiMOLookAndFeel::crayonOchre, false, true);

        if (!findNodeById(drumKitId))
        {
            const CatalogItem* drumItem = findCatalogItem(comp, "ins-drum-analog");
            if (drumItem != nullptr)
            {
                auto drmNode = CanvasGraphHelper::createInstrumentNodeFromCatalog(*drumItem, { origin.x + 410.0f, origin.y + 470.0f }, baseSeed + 50);
                drmNode.id = drumKitId;
                comp.nodes.push_back(std::move(drmNode));
                if (mixerId.isNotEmpty())
                    addCableIfMissing(drumKitId, "audio:out", mixerId, findFreeMixerPin(), MiMOLookAndFeel::fountainInk, false, false);
            }
        }
        createdIds.push_back(drumKitId);
        addCableIfMissing(drumGridId, "trigger:kick",  drumKitId, "trigger:kick",  juce::Colour(0xFFFF7A18), true, false);
        addCableIfMissing(drumGridId, "trigger:snare", drumKitId, "trigger:snare", juce::Colour(0xFFFF7A18), true, false);
        addCableIfMissing(drumGridId, "trigger:clap",  drumKitId, "trigger:clap",  juce::Colour(0xFFFF7A18), true, false);
        addCableIfMissing(drumGridId, "trigger:hat",   drumKitId, "trigger:hat",   juce::Colour(0xFFFF7A18), true, false);
    }

    // 4. Gruppo visivo aggiornato in-place
    if (!createdIds.empty())
    {
        const juce::String grpId = "grp-vocal-sketch-" + uid;
        const juce::String styleTag = (styleIdx >= 0) ? (" • " + juce::String(dsp::styles::getStyleDef(styleIdx).name)) : "";
        const juce::String grpTitle = "Idea Vocale" + styleTag + " (" + juce::String(juce::roundToInt(res.estimatedBpm)) + " BPM)";
        auto it = std::find_if(comp.groups.begin(), comp.groups.end(), [&](const CanvasGroup& g) { return g.id == grpId; });
        if (it != comp.groups.end())
        {
            it->name = grpTitle;
            it->nodeIds = createdIds;
            it->memberNodeIds = createdIds;
        }
        else
        {
            CanvasGroup grp;
            grp.id = grpId;
            grp.name = grpTitle;
            grp.colour = MiMOLookAndFeel::crayonOchre;
            grp.crayonColour = MiMOLookAndFeel::crayonOchre;
            grp.nodeIds = createdIds;
            grp.memberNodeIds = createdIds;
            comp.groups.push_back(std::move(grp));
        }
    }

    comp.syncAudioRoutes();

    const bool hasPadDest = findNodeById(padInstId);
    for (const auto& gn : comp.audioEngine.getGraphNodesSnapshot())
    {
        if (gn->id == pianoRollId)
        {
            if (auto* pr = dynamic_cast<dsp::PianoRollNode*>(gn->processor.get()))
            {
                pr->clearAllNotes();
                pr->setStepCount(res.stepCount);
                pr->setOctaveOffset(res.octaveOffset);
                pr->setBpm(res.estimatedBpm);
                for (int pc = 0; pc < 12; ++pc)
                    for (int s = 0; s < res.stepCount; ++s)
                        pr->setNoteActive(pc, s, res.melodyGrid[static_cast<size_t>(pc)][static_cast<size_t>(s)]);
            }
        }
        else if (gn->id == drumGridId)
        {
            if (auto* dg = dynamic_cast<dsp::DrumGridSequencerNode*>(gn->processor.get()))
            {
                dg->setBpm(res.estimatedBpm);
                const int presetStyle = (styleIdx >= 0) ? styleIdx : 4; // Lo-Fi groove di default se solo melodia
                const auto& dLayer = dsp::styles::getStyleDef(presetStyle).drumLevels[1];
                for (int t = 0; t < 4; ++t)
                {
                    for (int s = 0; s < 16; ++s)
                    {
                        bool on = res.drumGrid[static_cast<size_t>(t)][static_cast<size_t>(s)];
                        if (res.drumHitCount == 0)
                        {
                            const uint16_t mask = (t == 0) ? dLayer.kickMask
                                                : (t == 1 ? dLayer.snareMask
                                                : (t == 2 ? dLayer.clapMask : dLayer.hatMask));
                            on = ((mask >> s) & 1u) != 0u;
                        }
                        dg->setStepActive(t, s, on);
                    }
                }
            }
        }
        else if (gn->id == parsiId)
        {
            if (auto* parsi = dynamic_cast<dsp::ParsimoniousChordNode*>(gn->processor.get()))
            {
                parsi->setBpm(res.estimatedBpm);
                parsi->setParameter("vol", hasPadDest ? 0.0f : (0.38f / 1.5f));
                parsi->setRhythmMode(styleIdx == 0 ? 2 : 1); // Stab su House, Piano ritmico sugli altri
                if (styleIdx >= 0)
                {
                    parsi->setStyleIdx(4 + styleIdx);
                    parsi->setChord(res.rootNote, res.scaleType);
                }
                else
                {
                    parsi->setCustomProgression(res.barChordRoots, res.barChordTypes);
                }
            }
        }
        else if (styleDirId.isNotEmpty() && gn->id == styleDirId && styleIdx >= 0)
        {
            if (auto* sd = dynamic_cast<dsp::BuddyStyleDirectorNode*>(gn->processor.get()))
            {
                sd->setStyleIdx(styleIdx, false);
                sd->setBaseRoot(res.rootNote);
            }
        }
    }

    comp.repaint();
}

} // namespace mimo
