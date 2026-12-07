#include "VocalSketchModuleUi.h"
#include "MainComponent.h"
#include "MiMOLookAndFeel.h"
#include "../Devices/HardwareManager.h"
#include "../Devices/HardwareWorkers.h"
#include "../Audio/Modules/Utilities/VocalSketchBuddyNode.h"
#include "../Audio/Modules/Utilities/VocalBuddyMatcher.h"
#include "../Audio/Modules/Utilities/AdvancedSequencerUnits.h"
#include "../Audio/Modules/Utilities/BuddyStyleDirectorNode.h"
#include "../Audio/Modules/Utilities/BuddyDrummerNode.h"
#include "../Audio/Modules/Utilities/BuddyBassistNode.h"
#include "../Audio/Modules/Utilities/BuddyPianoNode.h"
#include "../Audio/Modules/Utilities/BuddyGuitaristNode.h"
#include "../Audio/Modules/Utilities/BuddyMelodistNode.h"
#include "../Audio/Modules/Utilities/MusicStylePresets.h"
#include "../Audio/Modules/Instruments/SamplerSuiteVoices.h"
#include <cmath>

namespace mimo
{

namespace
{
struct VocalSketchLayout
{
    juce::Rectangle<float> micChipBtn;
    // Step 1: Cattura
    juce::Rectangle<float> modeAutoBtn;
    juce::Rectangle<float> modeMelBtn;
    juce::Rectangle<float> modeBassBtn;
    juce::Rectangle<float> modeBeatBtn;
    juce::Rectangle<float> recBtn;
    juce::Rectangle<float> playVoiceBtn;
    juce::Rectangle<float> playMidiBtn;
    juce::Rectangle<float> clearBtn;
    juce::Rectangle<float> waveBox;
    // Step 2: Strategia & Match
    juce::Rectangle<float> tabBuddyBtn;
    juce::Rectangle<float> tabCustomBtn;
    juce::Rectangle<float> stylePillBtn;
    juce::Rectangle<float> saveStyleBtn;
    std::array<juce::Rectangle<float>, 5> memberBtns {};
    juce::Rectangle<float> statusBox;
    juce::Rectangle<float> optsToggleBtn;
    // Progressive Disclosure Drawer (solo se showExpertParams)
    juce::Rectangle<float> quantBtn;
    juce::Rectangle<float> rootBtn;
    juce::Rectangle<float> scaleBtn;
    juce::Rectangle<float> octBtn;
    juce::Rectangle<float> bpmBtn;
    juce::Rectangle<float> countInBtn;
    juce::Rectangle<float> autoDimBtn;
    juce::Rectangle<float> calibBtn;
    // Step 3: CTA
    juce::Rectangle<float> explodeBtn;
};

VocalSketchLayout computeLayout(const juce::Rectangle<float>& box, bool showAdv) noexcept
{
    VocalSketchLayout L;
    L.micChipBtn = { box.getRight() - 154.0f, box.getY() + 7.0f, 142.0f, 24.0f };

    const float x = box.getX() + 12.0f;
    const float w = box.getWidth() - 24.0f;

    // Step 1
    const float intentY = box.getY() + 40.0f;
    const float intentW = (w - 12.0f) / 4.0f;
    L.modeAutoBtn = { x, intentY, intentW, 24.0f };
    L.modeMelBtn  = { L.modeAutoBtn.getRight() + 4.0f, intentY, intentW, 24.0f };
    L.modeBassBtn = { L.modeMelBtn.getRight()  + 4.0f, intentY, intentW, 24.0f };
    L.modeBeatBtn = { L.modeBassBtn.getRight() + 4.0f, intentY, intentW, 24.0f };

    const float recY = intentY + 28.0f;
    const float abW = 54.0f;
    const float rstW = 42.0f;
    const float recW = w - (abW * 2.0f + rstW + 12.0f);
    L.recBtn       = { x, recY, recW, 44.0f };
    L.playVoiceBtn = { L.recBtn.getRight() + 4.0f, recY, abW, 44.0f };
    L.playMidiBtn  = { L.playVoiceBtn.getRight() + 4.0f, recY, abW, 44.0f };
    L.clearBtn     = { L.playMidiBtn.getRight() + 4.0f, recY, rstW, 44.0f };

    L.waveBox = { x, recY + 49.0f, w, 58.0f };

    // Step 2
    const float tabY = L.waveBox.getBottom() + 7.0f;
    const float halfW = (w - 6.0f) * 0.5f;
    L.tabBuddyBtn  = { x, tabY, halfW, 26.0f };
    L.tabCustomBtn = { L.tabBuddyBtn.getRight() + 6.0f, tabY, halfW, 26.0f };

    const float pillY = tabY + 30.0f;
    L.stylePillBtn = { x, pillY, w - 88.0f, 24.0f };
    L.saveStyleBtn = { L.stylePillBtn.getRight() + 4.0f, pillY, 84.0f, 24.0f };

    const float memY = pillY + 28.0f;
    const float memW = (w - 16.0f) / 5.0f;
    for (int i = 0; i < 5; ++i)
        L.memberBtns[static_cast<size_t>(i)] = { x + static_cast<float>(i) * (memW + 4.0f), memY, memW, 26.0f };

    const float statY = memY + 30.0f;
    L.statusBox     = { x, statY, w - 76.0f, 22.0f };
    L.optsToggleBtn = { L.statusBox.getRight() + 4.0f, statY, 72.0f, 22.0f };

    if (showAdv)
    {
        const float advY1 = statY + 26.0f;
        const float qW = (w - 12.0f) / 4.0f;
        L.quantBtn = { x, advY1, qW, 24.0f };
        L.rootBtn  = { L.quantBtn.getRight() + 4.0f, advY1, qW, 24.0f };
        L.scaleBtn = { L.rootBtn.getRight()  + 4.0f, advY1, qW, 24.0f };
        L.octBtn   = { L.scaleBtn.getRight() + 4.0f, advY1, qW, 24.0f };

        const float advY2 = advY1 + 28.0f;
        const float bW = (w - 12.0f) / 4.0f;
        L.bpmBtn     = { x, advY2, bW, 24.0f };
        L.countInBtn = { L.bpmBtn.getRight()     + 4.0f, advY2, bW, 24.0f };
        L.autoDimBtn = { L.countInBtn.getRight() + 4.0f, advY2, bW, 24.0f };
        L.calibBtn   = { L.autoDimBtn.getRight() + 4.0f, advY2, bW, 24.0f };
    }

    L.explodeBtn = { x, box.getBottom() - 52.0f, w, 44.0f };
    return L;
}

void setDirectParam(CanvasNode& n, const juce::String& key, float realValue, float maxOverride = -1.0f)
{
    for (auto& p : n.directParams)
    {
        if (p.key == key)
        {
            if (maxOverride > 0.0f)
                p.maxVal = std::max(p.maxVal, maxOverride);
            p.value = juce::jlimit(p.minVal, p.maxVal, realValue);
            return;
        }
    }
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
                                         const juce::Rectangle<float>& rawBox,
                                         int seed,
                                         bool isNodeSelected,
                                         juce::Colour glow)
{
    if (!isVocalSketchId(node.id))
        return false;

    const float minH = node.showExpertParams ? 468.0f : 392.0f;
    const juce::Rectangle<float> box(rawBox.getX(), rawBox.getY(),
                                     std::max(368.0f, rawBox.getWidth()),
                                     std::max(minH, rawBox.getHeight()));

    const juce::Colour accentCol = MiMOLookAndFeel::crayonOchre;
    const juce::Colour activeCol = isNodeSelected ? MiMOLookAndFeel::fountainInk : accentCol.darker(0.15f);

    MiMOLookAndFeel::drawSketchBox(g, box, seed, MiMOLookAndFeel::paperCard, 0.97f, activeCol, 2.0f);

    const juce::Rectangle<float> headerBar(box.getX() + 4.0f, box.getY() + 4.0f, box.getWidth() - 8.0f, 30.0f);
    g.setColour(accentCol.withAlpha(0.22f));
    g.fillRoundedRectangle(headerBar, 7.0f);

    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(13.0f, juce::Font::bold));
    g.drawText("Vocal Sketch 2.0", static_cast<int>(box.getX() + 12.0f), static_cast<int>(box.getY() + 7.0f),
               static_cast<int>(box.getWidth() - 172.0f), 18, juce::Justification::centredLeft, true);

    const auto L = computeLayout(box, node.showExpertParams);

    // Mic Health Pill con VU dot e warning diagnostici
    const int micSt = comp.micStateAtomic.load(std::memory_order_relaxed);
    const bool micOk = (micSt == static_cast<int>(HwState::Running));
    const bool lowBw = comp.micLowQualityWarning.load(std::memory_order_relaxed);
    const bool silentWarn = comp.micSilentWarning.load(std::memory_order_relaxed);
    const float vu = comp.realMicLevel.load(std::memory_order_relaxed);

    juce::Colour micPillBg = MiMOLookAndFeel::crayonCherry;
    juce::String micTxt = (micSt == static_cast<int>(HwState::Starting)) ? "Mic: Avvio..." : "Mic: Off / Scegli";
    if (micOk)
    {
        if (lowBw)
        {
            micPillBg = MiMOLookAndFeel::crayonOchre;
            micTxt = "Mic: 16kHz (BT)";
        }
        else if (silentWarn)
        {
            micPillBg = MiMOLookAndFeel::crayonOchre;
            micTxt = "Mic: Silenzio?";
        }
        else
        {
            micPillBg = MiMOLookAndFeel::crayonMint;
            micTxt = "Mic: " + comp.getMicDeviceLabel();
        }
    }
    else if (micSt == static_cast<int>(HwState::Error))
    {
        micTxt = "Mic: Errore";
    }
    MiMOLookAndFeel::drawSketchBox(g, L.micChipBtn, seed + 20, micPillBg, micOk ? 0.38f : 0.25f);
    if (micOk)
    {
        const float dotSize = 6.0f + vu * 3.0f;
        g.setColour(vu > 0.08f ? juce::Colour(0xFF16A34A) : MiMOLookAndFeel::fountainInk.withAlpha(0.35f));
        g.fillEllipse(L.micChipBtn.getX() + 6.0f, L.micChipBtn.getCentreY() - dotSize * 0.5f, dotSize, dotSize);
    }
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(9.5f, juce::Font::bold));
    g.drawText(micTxt, L.micChipBtn.withTrimmedLeft(micOk ? 15.0f : 5.0f).withTrimmedRight(4.0f).toNearestInt(),
               juce::Justification::centred, true);

    if (glow.getAlpha() > 0)
    {
        g.setColour(glow.withAlpha(0.25f));
        g.drawRoundedRectangle(box.expanded(3.0f), 11.0f, 2.5f);
    }

    auto* proc = findProc(comp, node.id);
    if (proc != nullptr)
    {
        dsp::VocalSketchBuddyNode::BeatboxCalibProfile doneCalib;
        if (proc->pullCalibrationCompleted(doneCalib))
        {
            comp.beatboxCalibCentroids = { doneCalib.kickMaxCentroidHz, doneCalib.snareMaxCentroidHz, doneCalib.hatMinCentroidHz };
            comp.saveSettings();
        }
    }
    const auto status = proc ? proc->getStatus() : dsp::VocalSketchBuddyNode::Status::Empty;
    const auto mode   = proc ? proc->getMode() : dsp::VocalSketchBuddyNode::SketchMode::FullIdea;
    const auto bMode  = proc ? proc->getBuildMode() : dsp::VocalSketchBuddyNode::BuildMode::BuddyBand;

    auto drawBtn = [&](const juce::Rectangle<float>& r, const juce::String& txt, juce::Colour bg, float alpha, bool bold, int s, bool enabled = true)
    {
        MiMOLookAndFeel::drawSketchBox(g, r, s, bg, alpha);
        g.setColour(MiMOLookAndFeel::fountainInk.withAlpha(enabled ? 1.0f : 0.42f));
        g.setFont(juce::Font(10.0f, bold ? juce::Font::bold : juce::Font::plain));
        g.drawText(txt, r.toNearestInt(), juce::Justification::centred, true);
    };

    // Step 1: Intent pills
    drawBtn(L.modeAutoBtn, "Auto",    mode == dsp::VocalSketchBuddyNode::SketchMode::FullIdea ? accentCol : MiMOLookAndFeel::paperBg, mode == dsp::VocalSketchBuddyNode::SketchMode::FullIdea ? 0.85f : 0.6f, true, seed + 1);
    drawBtn(L.modeMelBtn,  "Melodia", mode == dsp::VocalSketchBuddyNode::SketchMode::Melody   ? accentCol : MiMOLookAndFeel::paperBg, mode == dsp::VocalSketchBuddyNode::SketchMode::Melody   ? 0.85f : 0.6f, true, seed + 2);
    drawBtn(L.modeBassBtn, "Basso",   mode == dsp::VocalSketchBuddyNode::SketchMode::Bass     ? accentCol : MiMOLookAndFeel::paperBg, mode == dsp::VocalSketchBuddyNode::SketchMode::Bass     ? 0.85f : 0.6f, true, seed + 3);
    drawBtn(L.modeBeatBtn, "Beatbox", mode == dsp::VocalSketchBuddyNode::SketchMode::Beatbox  ? accentCol : MiMOLookAndFeel::paperBg, mode == dsp::VocalSketchBuddyNode::SketchMode::Beatbox  ? 0.85f : 0.6f, true, seed + 4);

    // Step 1: REC + A/B Audition + Reset
    const bool isRec    = (status == dsp::VocalSketchBuddyNode::Status::Recording);
    const bool isArming = (status == dsp::VocalSketchBuddyNode::Status::Arming);
    const bool countIn  = (proc != nullptr && proc->isCountInActive());
    const juce::Colour recBg = (isRec || isArming) ? juce::Colour(0xFFDC2626) : MiMOLookAndFeel::crayonCherry;
    MiMOLookAndFeel::drawSketchBox(g, L.recBtn, seed + 5, recBg, isRec ? 0.92f : (isArming ? 0.65f : 0.24f));
    g.setColour((isRec || isArming) ? juce::Colours::white : MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(12.0f, juce::Font::bold));
    juce::String recLabel = "Registra";
    if (countIn)       recLabel = "Count-In...";
    else if (isArming) recLabel = "Avvio Mic...";
    else if (isRec)    recLabel = "STOP (" + juce::String(proc ? proc->getRecordedSeconds() : 0.0f, 1) + "s)";
    g.drawText(recLabel, L.recBtn.toNearestInt(), juce::Justification::centred, true);

    const bool hasRec = (proc != nullptr && proc->hasRecordedAudio());
    const bool playingVoice = (proc != nullptr && proc->isPlayingRecording());
    const bool playingMidi  = (proc != nullptr && proc->isPlayingMidiPreview());
    const auto snap = proc ? proc->getResultSnapshot() : dsp::VocalSketchBuddyNode::TranscriptionResult {};
    const bool ready = (status == dsp::VocalSketchBuddyNode::Status::Ready && snap.valid);

    drawBtn(L.playVoiceBtn, playingVoice ? "Stop" : "> Voce",
            playingVoice ? MiMOLookAndFeel::crayonSage : MiMOLookAndFeel::paperBg,
            hasRec ? (playingVoice ? 0.90f : 0.72f) : 0.35f, true, seed + 6, hasRec);
    drawBtn(L.playMidiBtn, playingMidi ? "Stop" : "> MIDI",
            playingMidi ? MiMOLookAndFeel::crayonCyan : MiMOLookAndFeel::paperBg,
            ready ? (playingMidi ? 0.88f : 0.72f) : 0.35f, true, seed + 7, ready);
    drawBtn(L.clearBtn, "Reset", MiMOLookAndFeel::paperBg, 0.7f, true, seed + 8);

    // Step 1: Waveform + Overlay Trascrizione
    MiMOLookAndFeel::drawSketchBox(g, L.waveBox, seed + 9, MiMOLookAndFeel::paperBg, 0.80f);
    if (proc != nullptr)
    {
        const int bins = dsp::VocalSketchBuddyNode::kWaveformBins;
        const float innerX = L.waveBox.getX() + 5.0f;
        const float innerW = L.waveBox.getWidth() - 10.0f;
        const float bw = innerW / static_cast<float>(bins);
        const float midY = L.waveBox.getCentreY();
        const float maxH = (L.waveBox.getHeight() - 10.0f) * 0.48f;

        for (int i = 0; i < bins; ++i)
        {
            const float v = juce::jlimit(0.04f, 1.0f, proc->getWaveformBin(i) * 2.4f);
            const float bx = innerX + static_cast<float>(i) * bw;
            const float bh = v * maxH;
            g.setColour((isRec ? juce::Colour(0xFFDC2626) : accentCol).withAlpha(ready ? 0.34f : 0.85f));
            g.fillRoundedRectangle(bx, midY - bh, std::max(1.5f, bw - 1.2f), std::max(2.0f, bh * 2.0f), 1.0f);
        }

        // Overlay trascrizione MIDI + Beatbox su Waveform quando Ready
        if (ready)
        {
            const float topY = L.waveBox.getY() + 6.0f;
            const float spanY = L.waveBox.getHeight() - 18.0f;
            for (const auto& on : snap.overlayNotes)
            {
                const float nx = innerX + on.startNorm * innerW;
                const float nw = std::max(4.0f, (on.endNorm - on.startNorm) * innerW);
                const float ny = topY + (1.0f - on.pitchNorm) * spanY;
                g.setColour(snap.whistleDetected ? MiMOLookAndFeel::crayonCyan.darker(0.25f) : MiMOLookAndFeel::crayonLilac.darker(0.35f));
                g.fillRoundedRectangle(nx, ny, nw, 4.5f, 2.0f);
            }

            static const juce::Colour kLaneCols[5] = {
                MiMOLookAndFeel::crayonCherry, MiMOLookAndFeel::crayonOchre,
                MiMOLookAndFeel::crayonPeach, MiMOLookAndFeel::crayonCyan, MiMOLookAndFeel::crayonSage
            };
            const float hitY = L.waveBox.getBottom() - 8.0f;
            for (const auto& oh : snap.overlayHits)
            {
                const float hx = innerX + oh.posNorm * innerW;
                g.setColour(kLaneCols[juce::jlimit(0, 4, oh.lane)]);
                g.fillEllipse(hx - 2.5f, hitY - 2.5f, 5.0f, 5.0f);
            }
        }

        // Playhead di audizione A/B
        if (playingVoice || playingMidi)
        {
            const float px = innerX + proc->getAuditionProgressNorm() * innerW;
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.drawLine(px, L.waveBox.getY() + 3.0f, px, L.waveBox.getBottom() - 3.0f, 1.8f);
        }

        // Pillola telemetria live durante la registrazione
        if (isRec)
        {
            juce::String liveBadge;
            if (proc->getLiveBeatboxLane() >= 0)
            {
                static const char* kLanes[5] = { "Kick", "Snare", "Clap", "Hat", "Perc" };
                liveBadge = kLanes[juce::jlimit(0, 4, proc->getLiveBeatboxLane())];
            }
            else if (proc->getLiveIsVoiced() && proc->getLiveMidiNote() > 0)
            {
                const int m = proc->getLiveMidiNote();
                liveBadge = juce::String(dsp::theory::getNoteName(m % 12)) + juce::String((m / 12) - 1)
                          + (proc->getLiveIsWhistle() ? " • Fischio" : " • Voce");
            }
            if (liveBadge.isNotEmpty())
            {
                const juce::Rectangle<float> badgeR(L.waveBox.getRight() - 108.0f, L.waveBox.getY() + 4.0f, 102.0f, 18.0f);
                g.setColour(MiMOLookAndFeel::fountainInk.withAlpha(0.84f));
                g.fillRoundedRectangle(badgeR, 5.0f);
                g.setColour(juce::Colours::white);
                g.setFont(juce::Font(9.5f, juce::Font::bold));
                g.drawText(liveBadge, badgeR.toNearestInt(), juce::Justification::centred);
            }
        }
    }

    // Step 2: Strategia (Band Buddy vs Da Zero) + Match + Toggles
    const bool isBuddyMode = (bMode == dsp::VocalSketchBuddyNode::BuildMode::BuddyBand);
    drawBtn(L.tabBuddyBtn,  "Band Buddy 2.0",   isBuddyMode ? accentCol : MiMOLookAndFeel::paperBg, isBuddyMode ? 0.85f : 0.55f, true, seed + 10);
    drawBtn(L.tabCustomBtn, "Da Zero / Fedele", !isBuddyMode ? MiMOLookAndFeel::crayonLilac : MiMOLookAndFeel::paperBg, !isBuddyMode ? 0.85f : 0.55f, true, seed + 11);

    const auto match = dsp::VocalBuddyMatcher::analyze(snap);
    const int selStyle = proc ? proc->getSelectedStyleIdx() : -1;

    if (isBuddyMode)
    {
        juce::String styleLabel = "Scegli Stile Band";
        if (ready)
        {
            if (selStyle >= 0)
                styleLabel = "Stile: " + juce::String(dsp::styles::getStyleDescriptor(selStyle).name) + " (Manuale)";
            else if (match.numTopStyles > 0)
                styleLabel = (match.isOriginalIdea ? "Originale • Simile: " : "Match: ")
                           + match.topStyles[0].name + " (" + juce::String(match.topStyles[0].score0to100) + "%)";
        }
        else if (selStyle >= 0)
        {
            styleLabel = "Stile: " + juce::String(dsp::styles::getStyleDescriptor(selStyle).name);
        }
        drawBtn(L.stylePillBtn, styleLabel, accentCol.withAlpha(0.28f), 0.85f, true, seed + 12);
        drawBtn(L.saveStyleBtn, "+ Stile", MiMOLookAndFeel::paperBg, ready ? 0.80f : 0.40f, true, seed + 13, ready);
    }
    else
    {
        const bool useSamp = (proc != nullptr && proc->isUseVocalSampler());
        const juce::String customBadge = (snap.drumHitCount > 0)
            ? (useSamp ? "Voce -> Sampler: ON" : "Voce -> Sampler: OFF")
            : "Trascrizione 3 Ottave 1:1";
        drawBtn(L.stylePillBtn, customBadge,
                (snap.drumHitCount > 0 && useSamp) ? MiMOLookAndFeel::crayonCherry.withAlpha(0.35f) : MiMOLookAndFeel::crayonLilac.withAlpha(0.25f),
                0.85f, true, seed + 12);
        drawBtn(L.saveStyleBtn, "+ Stile", MiMOLookAndFeel::paperBg, ready ? 0.80f : 0.40f, true, seed + 13, ready);
    }

    static const char* kMemberNames[5] = { "Drum", "Bass", "Piano", "Guitar", "Lead" };
    for (int i = 0; i < 5; ++i)
    {
        const bool on = (proc != nullptr && proc->isMemberEnabled(i));
        drawBtn(L.memberBtns[static_cast<size_t>(i)], kMemberNames[i],
                on ? MiMOLookAndFeel::crayonSage : MiMOLookAndFeel::paperBg,
                on ? 0.78f : 0.45f, on, seed + 25 + i);
    }

    // Riga stato / calibrazione + Opzioni
    juce::String statusStr = "Premi Registra e canta, fischia o fai beatbox";
    juce::Colour statusCol = MiMOLookAndFeel::fountainInk.withAlpha(0.75f);
    if (proc != nullptr && proc->isCalibratingBeatbox())
    {
        static const char* kStageNames[3] = { "Kick (Bum)", "Snare (Pff)", "Hi-Hat (Tss)" };
        const int st = juce::jlimit(0, 2, proc->getCalibrationStage());
        const int hit = proc->getCalibrationHitsInStage();
        statusStr = "Calibra " + juce::String(kStageNames[st]) + ": colpo " + juce::String(hit + 1) + "/3";
        statusCol = juce::Colour(0xFFE07A22);
    }
    else if (countIn)
    {
        statusStr = "Count-In 1 battuta... preparati!";
        statusCol = juce::Colour(0xFFE07A22);
    }
    else if (isArming)
    {
        statusStr = "Attendo segnale dal microfono...";
        statusCol = juce::Colour(0xFFE07A22);
    }
    else if (isRec)
    {
        statusStr = "Registrazione in corso... premi STOP quando hai finito";
        statusCol = juce::Colour(0xFFDC2626);
    }
    else if (status == dsp::VocalSketchBuddyNode::Status::Processing)
    {
        statusStr = "Analizzo melodia, fischio, ritmo e stile...";
    }
    else if (status == dsp::VocalSketchBuddyNode::Status::Error && proc != nullptr)
    {
        statusStr = proc->getErrorMessage();
        statusCol = juce::Colour(0xFFDC2626);
    }
    else if (ready)
    {
        statusStr = snap.summaryText;
        statusCol = MiMOLookAndFeel::crayonSage.darker(0.38f);
    }

    g.setColour(statusCol);
    g.setFont(juce::Font(10.0f, juce::Font::bold));
    g.drawText(statusStr, L.statusBox.toNearestInt(), juce::Justification::centredLeft, true);

    drawBtn(L.optsToggleBtn, node.showExpertParams ? "Opzioni -" : "Opzioni +",
            node.showExpertParams ? accentCol.withAlpha(0.35f) : MiMOLookAndFeel::paperBg, 0.78f, true, seed + 14);

    // Progressive Disclosure Drawer
    if (node.showExpertParams)
    {
        const int qPct = proc ? juce::roundToInt(proc->getQuantizeAmount() * 100.0f) : 85;
        const bool autoBpm = proc ? proc->isAutoBpmEnabled() : true;
        const int octShift = proc ? proc->getUserOctaveShift() : 0;
        const bool ci = proc ? proc->isCountInEnabled() : false;
        const bool ad = proc ? proc->isAutoDimEnabled() : true;
        const bool cal = proc ? proc->isCalibratingBeatbox() : false;

        drawBtn(L.quantBtn,   "Q: " + juce::String(qPct) + "%", MiMOLookAndFeel::paperBg, 0.78f, true, seed + 31);
        drawBtn(L.rootBtn,    "Key: " + juce::String(dsp::theory::getNoteName(snap.rootNote)), MiMOLookAndFeel::paperBg, 0.78f, true, seed + 32);
        drawBtn(L.scaleBtn,   dsp::theory::getScaleName(snap.scaleType), MiMOLookAndFeel::paperBg, 0.78f, true, seed + 33);
        drawBtn(L.octBtn,     "Oct: " + juce::String(octShift >= 0 ? "+" : "") + juce::String(octShift), MiMOLookAndFeel::paperBg, 0.78f, true, seed + 34);
        drawBtn(L.bpmBtn,     autoBpm ? "BPM:Auto" : "BPM:Sync", autoBpm ? accentCol.withAlpha(0.35f) : MiMOLookAndFeel::paperBg, 0.78f, true, seed + 35);
        drawBtn(L.countInBtn, ci ? "Count:1B" : "Count:Off", ci ? accentCol.withAlpha(0.35f) : MiMOLookAndFeel::paperBg, 0.78f, true, seed + 36);
        drawBtn(L.autoDimBtn, ad ? "Dim:On" : "Dim:Off", ad ? MiMOLookAndFeel::crayonSage.withAlpha(0.45f) : MiMOLookAndFeel::paperBg, 0.78f, true, seed + 37);
        drawBtn(L.calibBtn,   cal ? "Annulla" : "Calibra", cal ? MiMOLookAndFeel::crayonCherry.withAlpha(0.55f) : MiMOLookAndFeel::paperBg, 0.78f, true, seed + 38);
    }

    // Step 3: CTA primaria
    const juce::String uidSuffix = "-vs-" + node.id;
    const bool alreadyExploded = std::any_of(comp.nodes.begin(), comp.nodes.end(), [&](const CanvasNode& n) {
        return n.id.endsWith(uidSuffix);
    });
    MiMOLookAndFeel::drawSketchBox(g, L.explodeBtn, seed + 19,
                                   ready ? MiMOLookAndFeel::crayonSage : MiMOLookAndFeel::paperBg,
                                   ready ? 0.88f : 0.42f);
    g.setColour(MiMOLookAndFeel::fountainInk.withAlpha(ready ? 1.0f : 0.45f));
    g.setFont(juce::Font(12.5f, juce::Font::bold));
    g.drawText(alreadyExploded ? "Aggiorna sul Canvas" : "Crea sul Canvas",
               L.explodeBtn.toNearestInt(), juce::Justification::centred);

    return true;
}

bool VocalSketchModuleUi::handleMouseDownIfHandled(MainComponent& comp,
                                                   CanvasNode& node,
                                                   const juce::Point<float>& worldPt)
{
    if (!isVocalSketchId(node.id))
        return false;

    // Migra dimensioni di eventuali vecchie patch salvate al layout 2.0
    if (node.size.x < 368.0f)
        node.size.x = 368.0f;
    const float expectedH = node.showExpertParams ? 468.0f : 392.0f;
    if (std::abs(node.size.y - expectedH) > 2.0f)
        node.size.y = expectedH;

    auto* proc = findProc(comp, node.id);
    if (proc == nullptr)
        return false;

    const juce::Rectangle<float> box(node.pos.x, node.pos.y, node.size.x, node.size.y);
    const auto L = computeLayout(box, node.showExpertParams);

    // Menu salute & config Microfono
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
            menu.addItem(1001, "Attiva / Rileva Microfono");
        else
            for (int i = 0; i < mics.size(); ++i)
                menu.addItem(i + 1, "Mic: " + mics[i], true, i == curIdx);

        menu.addSeparator();
        juce::PopupMenu chMenu;
        const int curChMode = comp.micInputChannelMode.load();
        chMenu.addItem(3000, "Auto (Canale attivo)", true, curChMode == 0);
        chMenu.addItem(3001, "Canale 1 (In 1)",       true, curChMode == 1);
        chMenu.addItem(3002, "Canale 2 (In 2)",       true, curChMode == 2);
        chMenu.addItem(3003, "Mono Mix (In 1+2)",     true, curChMode == 3);
        menu.addSubMenu("Canale Ingresso", chMenu);

        juce::PopupMenu gainMenu;
        const float curGainDb = comp.micInputGainDb.load();
        gainMenu.addItem(3100, "0 dB (Standard)", true, std::abs(curGainDb - 0.0f) < 1.0f);
        gainMenu.addItem(3106, "+6 dB",           true, std::abs(curGainDb - 6.0f) < 1.0f);
        gainMenu.addItem(3112, "+12 dB",          true, std::abs(curGainDb - 12.0f) < 1.0f);
        gainMenu.addItem(3118, "+18 dB",          true, std::abs(curGainDb - 18.0f) < 1.0f);
        menu.addSubMenu("Guadagno Microfono", gainMenu);

        menu.addSeparator();
        if (comp.micLowQualityWarning.load())
            menu.addItem(9999, "Suggerimento: disattiva Bluetooth Hands-Free o Audio Enhancements Windows", false, false);
        menu.addItem(1002, "Riconnetti Microfono");
        menu.addItem(2000, "Impostazioni Audio Studio...");

        menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&comp), [&comp, mics](int res)
        {
            if (res == 1001 || res == 1002)
            {
                HardwareManager::startRealMicrophone(comp);
                if (comp.micWorker != nullptr)
                    comp.micWorker->requestReopen();
                comp.repaint();
            }
            else if (res >= 1 && res <= mics.size())
            {
                const int idx = res - 1;
                comp.micDeviceIndex.store(idx);
                comp.preferredMicName = mics[idx];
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
            else if (res >= 3000 && res <= 3003)
            {
                const int m = res - 3000;
                comp.micInputChannelMode.store(m);
                comp.audioEngine.getMicBus().setChannelMode(m);
                comp.saveSettings();
                comp.repaint();
            }
            else if (res >= 3100 && res <= 3118)
            {
                const float gDb = static_cast<float>(res - 3100);
                comp.micInputGainDb.store(gDb);
                comp.audioEngine.getMicBus().setInputGainDb(gDb);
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

    // Step 1: Intent pills
    if (L.modeAutoBtn.contains(worldPt)) { proc->setMode(dsp::VocalSketchBuddyNode::SketchMode::FullIdea); comp.repaint(); return true; }
    if (L.modeMelBtn.contains(worldPt))  { proc->setMode(dsp::VocalSketchBuddyNode::SketchMode::Melody);   comp.repaint(); return true; }
    if (L.modeBassBtn.contains(worldPt)) { proc->setMode(dsp::VocalSketchBuddyNode::SketchMode::Bass);     comp.repaint(); return true; }
    if (L.modeBeatBtn.contains(worldPt)) { proc->setMode(dsp::VocalSketchBuddyNode::SketchMode::Beatbox);  comp.repaint(); return true; }

    // Step 1: REC / Stop
    if (L.recBtn.contains(worldPt))
    {
        const auto st = proc->getStatus();
        if (st == dsp::VocalSketchBuddyNode::Status::Recording
            || st == dsp::VocalSketchBuddyNode::Status::Arming)
        {
            comp.samplerRecordingActive.store(false, std::memory_order_relaxed);
            proc->stopRecordingAndAnalyze();
        }
        else
        {
            comp.samplerRecordingActive.store(true, std::memory_order_relaxed);
            HardwareManager::updateHardwareDeviceStates(comp);
            const bool micRunning = (comp.micStateAtomic.load() == static_cast<int>(HwState::Running))
                                 || comp.audioEngine.getMicBus().isPhysicalEngineInputActive();
            proc->startRecording(micRunning);
        }
        comp.repaint();
        return true;
    }

    // Step 1: A/B Audition + Reset
    if (L.playVoiceBtn.contains(worldPt))
    {
        if (proc->hasRecordedAudio())
            proc->togglePlaybackRecording();
        comp.repaint();
        return true;
    }
    if (L.playMidiBtn.contains(worldPt))
    {
        if (proc->getStatus() == dsp::VocalSketchBuddyNode::Status::Ready)
            proc->togglePlaybackMidiPreview();
        comp.repaint();
        return true;
    }
    if (L.clearBtn.contains(worldPt))
    {
        proc->clearSketch();
        comp.repaint();
        return true;
    }

    // Step 2: BuildMode tabs
    if (L.tabBuddyBtn.contains(worldPt))
    {
        proc->setBuildMode(dsp::VocalSketchBuddyNode::BuildMode::BuddyBand);
        comp.repaint();
        return true;
    }
    if (L.tabCustomBtn.contains(worldPt))
    {
        proc->setBuildMode(dsp::VocalSketchBuddyNode::BuildMode::FaithfulCustom);
        comp.repaint();
        return true;
    }

    // Step 2: Style pill / Sampler toggle + Save Custom Style
    if (L.stylePillBtn.contains(worldPt))
    {
        if (proc->getBuildMode() == dsp::VocalSketchBuddyNode::BuildMode::BuddyBand)
        {
            const auto snap = proc->getResultSnapshot();
            const auto match = dsp::VocalBuddyMatcher::analyze(snap);
            juce::PopupMenu menu;
            const int curStyle = proc->getSelectedStyleIdx();
            if (snap.valid && match.numTopStyles > 0)
            {
                menu.addItem(1000, "Auto Match (" + match.topStyles[0].name + " " + juce::String(match.topStyles[0].score0to100) + "%)",
                             true, curStyle < 0);
                menu.addSeparator();
                for (int i = 0; i < match.numTopStyles; ++i)
                {
                    menu.addItem(2000 + match.topStyles[i].styleIdx,
                                 "Top " + juce::String(i + 1) + ": " + match.topStyles[i].name
                                     + " (" + juce::String(match.topStyles[i].score0to100) + "%)",
                                 true, curStyle == match.topStyles[i].styleIdx);
                }
                menu.addSeparator();
            }
            const int totalStyles = dsp::styles::getStyleCount();
            for (int s = 0; s < totalStyles; ++s)
                menu.addItem(2000 + s, dsp::styles::getStyleDescriptor(s).name, true, curStyle == s);

            menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&comp), [&comp, proc](int res)
            {
                if (res == 1000)
                {
                    proc->setSelectedStyleIdx(-1);
                    comp.repaint();
                }
                else if (res >= 2000)
                {
                    proc->setSelectedStyleIdx(res - 2000);
                    comp.repaint();
                }
            });
        }
        else
        {
            const auto snap = proc->getResultSnapshot();
            if (snap.drumHitCount > 0)
                proc->setUseVocalSampler(!proc->isUseVocalSampler());
            comp.repaint();
        }
        return true;
    }

    if (L.saveStyleBtn.contains(worldPt)
        && proc->getStatus() == dsp::VocalSketchBuddyNode::Status::Ready)
    {
        const auto snap = proc->getResultSnapshot();
        if (snap.valid)
        {
            const auto customDesc = dsp::VocalBuddyMatcher::buildCustomStyleFromResult(snap);
            const int newIdx = dsp::styles::StyleRegistry::instance().addOrUpdateCustomStyle(customDesc);
            proc->setSelectedStyleIdx(newIdx);
            proc->setBuildMode(dsp::VocalSketchBuddyNode::BuildMode::BuddyBand);
            comp.repaint();
        }
        return true;
    }

    // Step 2: 5 Musician toggles
    for (int i = 0; i < 5; ++i)
    {
        if (L.memberBtns[static_cast<size_t>(i)].contains(worldPt))
        {
            proc->setMemberEnabled(i, !proc->isMemberEnabled(i));
            comp.repaint();
            return true;
        }
    }

    // Progressive disclosure toggle
    if (L.optsToggleBtn.contains(worldPt))
    {
        node.showExpertParams = !node.showExpertParams;
        node.size.y = node.showExpertParams ? 468.0f : 392.0f;
        comp.repaint();
        return true;
    }

    // Options drawer controls
    if (node.showExpertParams)
    {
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
            proc->setResultRootAndScale(s.rootNote, (s.scaleType + 1) % dsp::theory::kNumScales);
            comp.repaint();
            return true;
        }
        if (L.octBtn.contains(worldPt))
        {
            const int cur = proc->getUserOctaveShift();
            const int next = (cur >= 2) ? -2 : (cur + 1);
            proc->setUserOctaveShift(next);
            comp.repaint();
            return true;
        }
        if (L.bpmBtn.contains(worldPt))
        {
            proc->setAutoBpmEnabled(!proc->isAutoBpmEnabled());
            comp.repaint();
            return true;
        }
        if (L.countInBtn.contains(worldPt))
        {
            proc->setCountInEnabled(!proc->isCountInEnabled());
            comp.repaint();
            return true;
        }
        if (L.autoDimBtn.contains(worldPt))
        {
            proc->setAutoDimEnabled(!proc->isAutoDimEnabled());
            comp.repaint();
            return true;
        }
        if (L.calibBtn.contains(worldPt))
        {
            if (proc->isCalibratingBeatbox())
            {
                proc->cancelBeatboxCalibration();
            }
            else
            {
                HardwareManager::updateHardwareDeviceStates(comp);
                proc->startBeatboxCalibration();
            }
            comp.repaint();
            return true;
        }
    }

    // Step 3: Explode to Canvas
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

    auto findNodeMut = [&](const juce::String& id) -> CanvasNode*
    {
        for (auto& n : comp.nodes)
            if (n.id == id) return &n;
        return nullptr;
    };

    juce::String mixerId;
    juce::String masterBpmId;
    for (const auto& n : comp.nodes)
    {
        if (mixerId.isEmpty() && (n.type == NodeType::SongMixer || n.id.startsWithIgnoreCase("node-song-mixer")))
            mixerId = n.id;
        if (masterBpmId.isEmpty() && n.id.startsWithIgnoreCase("buddy-bpm"))
            masterBpmId = n.id;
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

    auto ensureNode = [&](const juce::String& targetId, const juce::String& catPrefix,
                          const juce::String& fallbackPrefix, juce::Point<float> pos, int seedOff) -> CanvasNode*
    {
        if (auto* existing = findNodeMut(targetId))
            return existing;
        const CatalogItem* item = findCatalogItem(comp, catPrefix);
        if (item == nullptr && fallbackPrefix.isNotEmpty())
            item = findCatalogItem(comp, fallbackPrefix);
        if (item == nullptr)
            return nullptr;
        auto node = CanvasGraphHelper::createInstrumentNodeFromCatalog(*item, pos, baseSeed + seedOff);
        node.id = targetId;
        comp.nodes.push_back(std::move(node));
        return &comp.nodes.back();
    };

    const auto match = dsp::VocalBuddyMatcher::analyze(res);
    const int effStyleIdx = (proc.getSelectedStyleIdx() >= 0)
        ? proc.getSelectedStyleIdx()
        : (match.numTopStyles > 0 ? match.topStyles[0].styleIdx : 0);

    const bool isBuddyMode = (proc.getBuildMode() == dsp::VocalSketchBuddyNode::BuildMode::BuddyBand);
    const bool wantDrums  = proc.isMemberEnabled(0);
    const bool wantBass   = proc.isMemberEnabled(1);
    const bool wantPiano  = proc.isMemberEnabled(2);
    const bool wantGuitar = proc.isMemberEnabled(3);
    const bool wantMelody = proc.isMemberEnabled(4);
    const bool useSampler = proc.isUseVocalSampler() && res.drumHitCount > 0;

    const juce::String styleDirId = "buddy-style-director-" + uid;
    const juce::String drummerId  = "buddy-drummer-" + uid;
    const juce::String drumKitId  = "ins-drum-" + uid;
    const juce::String bassBuddyId= "buddy-bass-" + uid;
    const juce::String bassInstId = "ins-bass-" + uid;
    const juce::String pianoBudId = "buddy-piano-" + uid;
    const juce::String pianoInstId= "ins-piano-" + uid;
    const juce::String guitBudId  = "buddy-guitar-" + uid;
    const juce::String guitInstId = "ins-guitar-" + uid;
    const juce::String melBudId   = "buddy-melody-" + uid;
    const juce::String pianoRollId= "util-piano-roll-" + uid;
    const juce::String melInstId  = "ins-melody-" + uid;

    std::vector<juce::String> createdIds;

    // 0. Buddy Style & Band Director 2.0 (cabla e dirige tutta la Band!)
    const bool needDirector = isBuddyMode || wantDrums || wantBass || wantPiano || wantGuitar;
    if (needDirector)
    {
        if (auto* sdNode = ensureNode(styleDirId, "buddy-style-director", "", { origin.x, origin.y - 310.0f }, 5))
        {
            const float maxS = static_cast<float>(std::max(9, dsp::styles::getStyleCount() - 1));
            setDirectParam(*sdNode, "style", static_cast<float>(effStyleIdx), maxS);
            setDirectParam(*sdNode, "root",  static_cast<float>(res.rootNote));
            createdIds.push_back(styleDirId);
            if (masterBpmId.isNotEmpty())
                addCableIfMissing(masterBpmId, "sync:bpm", styleDirId, "sync:bpm", MiMOLookAndFeel::crayonOchre, false, true);
        }
    }

    float rowY = origin.y;
    const float colInstX = origin.x + 410.0f;

    // 1. Melodia / Basso principale cantato o fischiato
    const bool hasNotes = (res.noteCount > 0);
    if (hasNotes && (!isBuddyMode || res.detectedRole == dsp::VocalSketchBuddyNode::DetectedRole::Bass || wantMelody))
    {
        const bool useExactPianoRoll = !isBuddyMode || (res.stepCount > 16);
        if (useExactPianoRoll)
        {
            if (ensureNode(pianoRollId, "util-piano-roll", "", { origin.x, rowY }, 10) != nullptr)
            {
                createdIds.push_back(pianoRollId);
                addCableIfMissing(masterBpmId, "sync:bpm", pianoRollId, "sync:bpm", MiMOLookAndFeel::crayonOchre, false, true);
                addCableIfMissing(styleDirId,  "sync:bpm", pianoRollId, "sync:bpm", MiMOLookAndFeel::crayonOchre, false, true);

                if (ensureNode(melInstId, match.melodyInstId, "ins-felt-piano", { colInstX, rowY }, 15) != nullptr)
                {
                    createdIds.push_back(melInstId);
                    addCableIfMissing(pianoRollId, "midi:out", melInstId, "midi:in", MiMOLookAndFeel::crayonLilac, false, false);
                    if (mixerId.isNotEmpty())
                        addCableIfMissing(melInstId, "audio:out", mixerId, findFreeMixerPin(), MiMOLookAndFeel::fountainInk, false, false);
                }
                rowY += 250.0f;
            }
        }
        else if (wantMelody)
        {
            if (auto* mbNode = ensureNode(melBudId, "buddy-melody", "", { origin.x, rowY }, 10))
            {
                setDirectParam(*mbNode, "contour", static_cast<float>(match.melodyContour));
                setDirectParam(*mbNode, "density", match.melodyDensity * 100.0f);
                setDirectParam(*mbNode, "space",   match.melodySpace * 100.0f);
                createdIds.push_back(melBudId);
                addCableIfMissing(styleDirId, "sync:style", melBudId, "sync:style", juce::Colour(0xFFE07A22), false, true);
                addCableIfMissing(styleDirId, "sync:chord", melBudId, "sync:chord", juce::Colour(0xFF34A853), false, true);
                addCableIfMissing(styleDirId, "sync:bpm",   melBudId, "sync:bpm",   MiMOLookAndFeel::crayonOchre, false, true);

                if (ensureNode(melInstId, match.melodyInstId, "ins-felt-piano", { colInstX, rowY }, 15) != nullptr)
                {
                    createdIds.push_back(melInstId);
                    addCableIfMissing(melBudId, "midi:out", melInstId, "midi:in", MiMOLookAndFeel::crayonLilac, false, false);
                    if (mixerId.isNotEmpty())
                        addCableIfMissing(melInstId, "audio:out", mixerId, findFreeMixerPin(), MiMOLookAndFeel::fountainInk, false, false);
                }
                rowY += 320.0f;
            }
        }
    }
    else if (isBuddyMode && wantMelody)
    {
        if (auto* mbNode = ensureNode(melBudId, "buddy-melody", "", { origin.x, rowY }, 10))
        {
            setDirectParam(*mbNode, "contour", static_cast<float>(match.melodyContour));
            setDirectParam(*mbNode, "density", match.melodyDensity * 100.0f);
            setDirectParam(*mbNode, "space",   match.melodySpace * 100.0f);
            createdIds.push_back(melBudId);
            addCableIfMissing(styleDirId, "sync:style", melBudId, "sync:style", juce::Colour(0xFFE07A22), false, true);
            addCableIfMissing(styleDirId, "sync:chord", melBudId, "sync:chord", juce::Colour(0xFF34A853), false, true);
            addCableIfMissing(styleDirId, "sync:bpm",   melBudId, "sync:bpm",   MiMOLookAndFeel::crayonOchre, false, true);

            if (ensureNode(melInstId, match.melodyInstId, "ins-felt-piano", { colInstX, rowY }, 15) != nullptr)
            {
                createdIds.push_back(melInstId);
                addCableIfMissing(melBudId, "midi:out", melInstId, "midi:in", MiMOLookAndFeel::crayonLilac, false, false);
                if (mixerId.isNotEmpty())
                    addCableIfMissing(melInstId, "audio:out", mixerId, findFreeMixerPin(), MiMOLookAndFeel::fountainInk, false, false);
            }
            rowY += 320.0f;
        }
    }

    // 2. Batteria (BuddyDrummer + SF2 Kit / Analog Drum / SamplePadRack con slice vocali!)
    if (wantDrums || res.drumHitCount > 0)
    {
        if (auto* drNode = ensureNode(drummerId, "buddy-drummer", "", { origin.x, rowY }, 20))
        {
            setDirectParam(*drNode, "complexity", match.drummerComplexity * 100.0f);
            setDirectParam(*drNode, "energy",     match.drummerEnergy * 100.0f);
            setDirectParam(*drNode, "swing",      res.estimatedSwing * 100.0f);
            createdIds.push_back(drummerId);
            addCableIfMissing(styleDirId, "sync:style", drummerId, "sync:style", juce::Colour(0xFFE07A22), false, true);
            addCableIfMissing(styleDirId, "sync:bpm",   drummerId, "sync:bpm",   MiMOLookAndFeel::crayonOchre, false, true);

            if (useSampler)
            {
                if (auto* rackNode = ensureNode(drumKitId, "ins-pad-rack", "ins-drum-analog", { colInstX, rowY }, 25))
                {
                    std::array<juce::String, dsp::VocalSketchBuddyNode::kNumDrumLanes> sliceKeys {};
                    const int nSlices = proc.exportBeatboxSlicesToCache("vs-slice-" + sourceNode.id, sliceKeys);
                    rackNode->samplerSliceCount = std::max(4, nSlices);
                    for (int l = 0; l < dsp::VocalSketchBuddyNode::kNumDrumLanes; ++l)
                        if (sliceKeys[static_cast<size_t>(l)].isNotEmpty())
                            rackNode->padSamplePaths[static_cast<size_t>(l)] = sliceKeys[static_cast<size_t>(l)];

                    createdIds.push_back(drumKitId);
                    addCableIfMissing(drummerId, "trigger:kick",  drumKitId, "trigger:kick",  juce::Colour(0xFFFF7A18), true, false);
                    addCableIfMissing(drummerId, "trigger:snare", drumKitId, "trigger:snare", juce::Colour(0xFFFF7A18), true, false);
                    addCableIfMissing(drummerId, "trigger:clap",  drumKitId, "trigger:clap",  juce::Colour(0xFFFF7A18), true, false);
                    addCableIfMissing(drummerId, "trigger:hat",   drumKitId, "trigger:hat",   juce::Colour(0xFFFF7A18), true, false);
                    addCableIfMissing(drummerId, "trigger:perc",  drumKitId, "trigger:perc",  juce::Colour(0xFFFF7A18), true, false);
                    if (mixerId.isNotEmpty())
                        addCableIfMissing(drumKitId, "audio:out", mixerId, findFreeMixerPin(), MiMOLookAndFeel::fountainInk, false, false);
                }
            }
            else if (ensureNode(drumKitId, match.drumInstId, "ins-drum-analog", { colInstX, rowY }, 25) != nullptr)
            {
                createdIds.push_back(drumKitId);
                addCableIfMissing(drummerId, "midi:out",      drumKitId, "midi:in",       MiMOLookAndFeel::crayonLilac, false, false);
                addCableIfMissing(drummerId, "trigger:kick",  drumKitId, "trigger:kick",  juce::Colour(0xFFFF7A18), true, false);
                addCableIfMissing(drummerId, "trigger:snare", drumKitId, "trigger:snare", juce::Colour(0xFFFF7A18), true, false);
                addCableIfMissing(drummerId, "trigger:clap",  drumKitId, "trigger:clap",  juce::Colour(0xFFFF7A18), true, false);
                addCableIfMissing(drummerId, "trigger:hat",   drumKitId, "trigger:hat",   juce::Colour(0xFFFF7A18), true, false);
                if (mixerId.isNotEmpty())
                    addCableIfMissing(drumKitId, "audio:out", mixerId, findFreeMixerPin(), MiMOLookAndFeel::fountainInk, false, false);
            }
            rowY += 320.0f;
        }
    }

    // 3. Basso (BuddyBassist con Kick-Lock reale dal BuddyDrummer)
    if (wantBass && !(res.detectedRole == dsp::VocalSketchBuddyNode::DetectedRole::Bass && !isBuddyMode))
    {
        if (auto* bsNode = ensureNode(bassBuddyId, "buddy-bass", "", { origin.x, rowY }, 30))
        {
            setDirectParam(*bsNode, "line_style", static_cast<float>(match.bassLineStyle));
            setDirectParam(*bsNode, "kick_lock",  match.bassKickLock * 100.0f);
            createdIds.push_back(bassBuddyId);
            addCableIfMissing(styleDirId, "sync:style", bassBuddyId, "sync:style", juce::Colour(0xFFE07A22), false, true);
            addCableIfMissing(styleDirId, "sync:chord", bassBuddyId, "sync:chord", juce::Colour(0xFF34A853), false, true);
            addCableIfMissing(styleDirId, "sync:bpm",   bassBuddyId, "sync:bpm",   MiMOLookAndFeel::crayonOchre, false, true);
            if (std::find(createdIds.begin(), createdIds.end(), drummerId) != createdIds.end())
                addCableIfMissing(drummerId, "trigger:kick", bassBuddyId, "trigger:kick", juce::Colour(0xFFFF7A18), true, false);

            if (ensureNode(bassInstId, match.bassInstId, "ins-synth-va", { colInstX, rowY }, 35) != nullptr)
            {
                createdIds.push_back(bassInstId);
                addCableIfMissing(bassBuddyId, "midi:out", bassInstId, "midi:in", MiMOLookAndFeel::crayonLilac, false, false);
                if (mixerId.isNotEmpty())
                    addCableIfMissing(bassInstId, "audio:out", mixerId, findFreeMixerPin(), MiMOLookAndFeel::fountainInk, false, false);
            }
            rowY += 320.0f;
        }
    }

    // 4. Piano / Armonia (BuddyPiano)
    if (wantPiano)
    {
        if (auto* pnNode = ensureNode(pianoBudId, "buddy-piano", "", { origin.x, rowY }, 40))
        {
            setDirectParam(*pnNode, "comping", static_cast<float>(match.pianoComping));
            setDirectParam(*pnNode, "voicing", static_cast<float>(match.pianoVoicing));
            createdIds.push_back(pianoBudId);
            addCableIfMissing(styleDirId, "sync:style", pianoBudId, "sync:style", juce::Colour(0xFFE07A22), false, true);
            addCableIfMissing(styleDirId, "sync:chord", pianoBudId, "sync:chord", juce::Colour(0xFF34A853), false, true);
            addCableIfMissing(styleDirId, "sync:bpm",   pianoBudId, "sync:bpm",   MiMOLookAndFeel::crayonOchre, false, true);

            if (ensureNode(pianoInstId, match.pianoInstId, "ins-felt-piano", { colInstX, rowY }, 45) != nullptr)
            {
                createdIds.push_back(pianoInstId);
                addCableIfMissing(pianoBudId, "midi:out", pianoInstId, "midi:in", MiMOLookAndFeel::crayonLilac, false, false);
                if (mixerId.isNotEmpty())
                    addCableIfMissing(pianoInstId, "audio:out", mixerId, findFreeMixerPin(), MiMOLookAndFeel::fountainInk, false, false);
            }
            rowY += 320.0f;
        }
    }

    // 5. Chitarra (BuddyGuitarist)
    if (wantGuitar)
    {
        if (auto* gtNode = ensureNode(guitBudId, "buddy-guitar", "", { origin.x, rowY }, 50))
        {
            setDirectParam(*gtNode, "technique", static_cast<float>(match.guitarTech));
            createdIds.push_back(guitBudId);
            addCableIfMissing(styleDirId, "sync:style", guitBudId, "sync:style", juce::Colour(0xFFE07A22), false, true);
            addCableIfMissing(styleDirId, "sync:chord", guitBudId, "sync:chord", juce::Colour(0xFF34A853), false, true);
            addCableIfMissing(styleDirId, "sync:bpm",   guitBudId, "sync:bpm",   MiMOLookAndFeel::crayonOchre, false, true);

            if (ensureNode(guitInstId, match.guitarInstId, "ins-karplus-pluck", { colInstX, rowY }, 55) != nullptr)
            {
                createdIds.push_back(guitInstId);
                addCableIfMissing(guitBudId, "midi:out", guitInstId, "midi:in", MiMOLookAndFeel::crayonLilac, false, false);
                if (mixerId.isNotEmpty())
                    addCableIfMissing(guitInstId, "audio:out", mixerId, findFreeMixerPin(), MiMOLookAndFeel::fountainInk, false, false);
            }
        }
    }

    // 6. Gruppo visivo unico aggiornato in-place
    if (!createdIds.empty())
    {
        const juce::String grpId = "grp-vocal-sketch-" + uid;
        const juce::String styleTag = isBuddyMode
            ? (" • " + juce::String(dsp::styles::getStyleDescriptor(effStyleIdx).name))
            : " • Da Zero 1:1";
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

    // 7. Popolamento fine-grained dei processori DSP dopo syncAudioRoutes
    for (const auto& gn : comp.audioEngine.getGraphNodesSnapshot())
    {
        if (gn->id == styleDirId)
        {
            if (auto* sd = dynamic_cast<dsp::BuddyStyleDirectorNode*>(gn->processor.get()))
            {
                sd->setStyleIdx(effStyleIdx, false);
                sd->setBaseRoot(res.rootNote);
                sd->setScaleIdx(res.scaleType);
                sd->setBpm(res.estimatedBpm);
                sd->setSwing(res.estimatedSwing);
                sd->setModeIdx(0);
                for (int b = 0; b < 4; ++b)
                {
                    const int off = ((res.barChordRoots[static_cast<size_t>(b)] - res.rootNote) % 12 + 12) % 12;
                    sd->setProgSlot(b, off, res.barChordTypes[static_cast<size_t>(b)]);
                }
            }
        }
        else if (gn->id == pianoRollId)
        {
            if (auto* pr = dynamic_cast<dsp::PianoRollNode*>(gn->processor.get()))
            {
                pr->clearAllNotes();
                pr->setStepCount(res.stepCount);
                pr->setOctaveOffset(res.octaveOffset);
                pr->setBpm(res.estimatedBpm);
                const int baseLo = 24 + res.octaveOffset * 12;
                int minRel = 35, maxRel = 0;
                for (const auto& ev : res.notes)
                {
                    const int p36 = juce::jlimit(0, dsp::PianoRollNode::kNumPitches - 1, ev.midiNote - baseLo);
                    const int step = juce::jlimit(0, res.stepCount - 1, ev.step);
                    pr->setPolyNoteActive(p36, step, true);
                    pr->setPolyNoteLength(p36, step, ev.lengthSteps);
                    pr->setPolyNoteVelocity(p36, step, ev.velocity);
                    pr->setPolyNoteMicro(p36, step, ev.microOffset);
                    minRel = std::min(minRel, p36);
                    maxRel = std::max(maxRel, p36);
                }
                if (minRel <= maxRel)
                    pr->setScrollPitch(juce::jlimit(0, dsp::PianoRollNode::kNumPitches - 12, (minRel + maxRel) / 2 - 6));
            }
        }
        else if (gn->id == drummerId)
        {
            if (auto* dr = dynamic_cast<dsp::BuddyDrummerNode*>(gn->processor.get()))
            {
                dr->setBpm(res.estimatedBpm);
                if (res.drumHitCount > 0)
                {
                    dr->setPatternLocked(!isBuddyMode);
                    for (int t = 0; t < dsp::BuddyDrummerNode::kNumTracks; ++t)
                    {
                        uint16_t gMask = 0u;
                        for (int s = 0; s < 16; ++s)
                            if (res.drumGrid[static_cast<size_t>(t)][static_cast<size_t>(s)])
                                gMask |= static_cast<uint16_t>(1u << s);
                        const uint16_t lockMask = !isBuddyMode ? 0xFFFFu : gMask;
                        dr->restoreUserStepsAndLocks(t, gMask, lockMask);
                    }
                }
                else
                {
                    dr->setPatternLocked(false);
                    dr->clearUserOverrides();
                }
            }
        }
        else if (gn->id == melBudId)
        {
            if (auto* mb = dynamic_cast<dsp::BuddyMelodistNode*>(gn->processor.get()))
            {
                mb->setBpm(res.estimatedBpm);
                if (hasNotes && isBuddyMode)
                {
                    std::array<int, dsp::BuddyMelodistNode::kNumSteps> notes16 {};
                    notes16.fill(-1);
                    uint16_t lockMask = 0u;
                    for (const auto& ev : res.notes)
                    {
                        if (ev.step >= 0 && ev.step < 16)
                        {
                            notes16[static_cast<size_t>(ev.step)] = ev.midiNote;
                            lockMask |= static_cast<uint16_t>(1u << ev.step);
                        }
                    }
                    mb->restoreUserStepsAndLocks(notes16, lockMask);
                }
                else
                {
                    mb->clearUserOverrides();
                }
            }
        }
    }

    comp.repaint();
}

} // namespace mimo
