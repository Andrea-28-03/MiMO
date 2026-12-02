#include "SongMapDrawer.h"
#include "MainComponent.h"
#include "MiMOLookAndFeel.h"
#include "CanvasGraph.h"
#include <algorithm>
#include <cmath>

namespace mimo
{

namespace
{
struct SongMapUiState
{
    int chordGenStyle = 0;
    float sectionScrollX = 0.0f;
    float trackScrollY = 0.0f;
    bool paintingCurve = false;
    int draggingLaneIdx = -1;
};

SongMapUiState& getUiState()
{
    static SongMapUiState s;
    return s;
}

bool isTrackMatrixCandidate(const CanvasNode& n) noexcept
{
    if (n.type == NodeType::RockPiCentral || n.type == NodeType::MasterOut || n.type == NodeType::SongMixer)
        return false;
    if (n.type == NodeType::NestedEffect)
        return false;
    if (n.id.startsWithIgnoreCase("util-phrase-director"))
        return false;
    return (n.type == NodeType::InstrumentNode ||
            CanvasGraphHelper::isUtilityNodeId(n.id) ||
            n.id.startsWithIgnoreCase("track-node"));
}

std::vector<const CanvasNode*> collectCandidateNodes(const std::vector<CanvasNode>& nodes)
{
    std::vector<const CanvasNode*> out;
    for (const auto& n : nodes)
        if (isTrackMatrixCandidate(n))
            out.push_back(&n);
    return out;
}

void drawSmallPill(juce::Graphics& g, juce::Rectangle<float> r, const juce::String& text,
                   juce::Colour col, float alpha, int seed, bool bold = true, float fontSize = 9.5f)
{
    MiMOLookAndFeel::drawSketchBox(g, r, seed, col, alpha);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(fontSize, bold ? juce::Font::bold : juce::Font::plain));
    g.drawText(text, r.toNearestInt(), juce::Justification::centred, true);
}

juce::Rectangle<float> getCurveCanvasRect(const juce::Rectangle<float>& box) noexcept
{
    return { box.getX() + 244.0f, box.getY() + 46.0f, box.getWidth() - 260.0f, box.getHeight() - 62.0f };
}
} // namespace

juce::Rectangle<float> SongMapDrawer::getDrawerBounds(const MainComponent& comp) noexcept
{
    const float w = static_cast<float>(comp.getWidth());
    const float h = static_cast<float>(comp.getHeight());
    const float dh = juce::jlimit(330.0f, 440.0f, h * 0.49f);
    return { 24.0f, h - 136.0f - dh - 8.0f, w - 48.0f, dh };
}

void SongMapDrawer::paint(juce::Graphics& g, MainComponent& comp)
{
    if (!comp.isSongMapDrawerOpen)
        return;

    const auto box = getDrawerBounds(comp);
    auto& st = getUiState();

    // Ombra & Card Sketchbook
    g.setColour(juce::Colours::black.withAlpha(0.36f));
    g.fillRoundedRectangle(box.translated(0.0f, 4.0f), 12.0f);
    MiMOLookAndFeel::drawSketchBox(g, box, 491, MiMOLookAndFeel::crayonOchre, 0.20f,
                                   juce::Colours::transparentBlack, 2.0f, false, MiMOLookAndFeel::paperCard);

    // Header
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(13.5f, juce::Font::bold));
    g.drawText("Mappa Canzone & Automazioni",
               static_cast<int>(box.getX() + 14.0f), static_cast<int>(box.getY() + 8.0f),
               215, 24, juce::Justification::centredLeft);

    const float by = box.getY() + 9.0f;
    drawSmallPill(g, { box.getX() + 232.0f, by, 126.0f, 22.0f }, "Mappa Canzone",
                  comp.songMapDrawerTab == 0 ? MiMOLookAndFeel::crayonOchre : MiMOLookAndFeel::paperBg,
                  comp.songMapDrawerTab == 0 ? 0.65f : 0.45f, 492);
    drawSmallPill(g, { box.getX() + 364.0f, by, 114.0f, 22.0f }, "Automazioni",
                  comp.songMapDrawerTab == 1 ? MiMOLookAndFeel::crayonCyan : MiMOLookAndFeel::paperBg,
                  comp.songMapDrawerTab == 1 ? 0.65f : 0.45f, 493);

    // Pulsante Chiudi [X]
    drawSmallPill(g, { box.getRight() - 34.0f, by, 24.0f, 22.0f }, "X",
                  MiMOLookAndFeel::crayonCherry, 0.48f, 499);

    if (comp.songMapDrawerTab == 0)
    {
        // Controlli barra superiore Mappa
        float rx = box.getX() + 494.0f;
        drawSmallPill(g, { rx, by, 86.0f, 22.0f },
                      comp.songMap.enabled ? "MAP: ON" : "MAP: OFF",
                      comp.songMap.enabled ? MiMOLookAndFeel::crayonSage : MiMOLookAndFeel::paperBg,
                      comp.songMap.enabled ? 0.72f : 0.45f, 500);
        rx += 92.0f;
        drawSmallPill(g, { rx, by, 68.0f, 22.0f },
                      comp.songMap.loopSong ? "LOOP: ON" : "LOOP: OFF",
                      comp.songMap.loopSong ? MiMOLookAndFeel::crayonOchre : MiMOLookAndFeel::paperBg,
                      comp.songMap.loopSong ? 0.55f : 0.40f, 501);
        rx += 74.0f;
        drawSmallPill(g, { rx, by, 76.0f, 22.0f }, "+ Sezione", MiMOLookAndFeel::crayonSage, 0.55f, 502);
        rx += 82.0f;
        drawSmallPill(g, { rx, by, 44.0f, 22.0f }, "Dup", MiMOLookAndFeel::crayonCyan, 0.48f, 503);
        rx += 50.0f;
        drawSmallPill(g, { rx, by, 24.0f, 22.0f }, "<", MiMOLookAndFeel::paperBg, 0.50f, 504);
        rx += 28.0f;
        drawSmallPill(g, { rx, by, 24.0f, 22.0f }, ">", MiMOLookAndFeel::paperBg, 0.50f, 505);
        rx += 28.0f;
        drawSmallPill(g, { rx, by, 24.0f, 22.0f }, "-", MiMOLookAndFeel::crayonCherry, 0.40f, 506);

        // 1. Timeline Sezioni Illimitate
        const juce::Rectangle<float> tlArea(box.getX() + 14.0f, box.getY() + 40.0f, box.getWidth() - 28.0f, 76.0f);
        g.setColour(MiMOLookAndFeel::paperBg.withAlpha(0.55f));
        g.fillRoundedRectangle(tlArea, 8.0f);

        {
            juce::Graphics::ScopedSaveState clipState(g);
            g.reduceClipRegion(tlArea.toNearestInt());

            float sx = tlArea.getX() + 8.0f - st.sectionScrollX;
            const float sy = tlArea.getY() + 6.0f;
            const float sh = tlArea.getHeight() - 12.0f;

            for (int i = 0; i < static_cast<int>(comp.songMap.sections.size()); ++i)
            {
                const auto& sec = comp.songMap.sections[static_cast<size_t>(i)];
                const float sw = std::max(104.0f, 70.0f + static_cast<float>(sec.bars) * 14.0f);
                const juce::Rectangle<float> sr(sx, sy, sw, sh);

                const bool isPlayingSec = (comp.songMap.enabled && i == comp.songMap.currentSectionIdx);
                const bool isQueuedSec = (i == comp.songMap.queuedSectionIdx);
                const bool isSelSec = (i == comp.songMap.selectedSectionIdx);

                MiMOLookAndFeel::drawSketchBox(g, sr, 520 + i, sec.colour,
                                               isPlayingSec ? 0.52f : (isSelSec ? 0.36f : 0.20f),
                                               isPlayingSec ? MiMOLookAndFeel::focusRing : (isSelSec ? MiMOLookAndFeel::fountainInk : juce::Colours::transparentBlack),
                                               isPlayingSec ? 2.4f : (isSelSec ? 1.8f : 1.0f));

                g.setColour(MiMOLookAndFeel::fountainInk);
                g.setFont(juce::Font(11.5f, juce::Font::bold));
                g.drawText(sec.name, static_cast<int>(sr.getX() + 7.0f), static_cast<int>(sr.getY() + 4.0f),
                           static_cast<int>(sr.getWidth() - 14.0f), 18, juce::Justification::centredLeft, true);

                juce::String subInfo = juce::String(sec.bars) + " bar";
                if (isQueuedSec) subInfo += " [CODA]";
                else if (isPlayingSec) subInfo = "Bar " + juce::String(comp.songMap.currentBarInSection + 1) + "/" + juce::String(sec.bars);

                g.setColour(MiMOLookAndFeel::inkMuted);
                g.setFont(juce::Font(9.5f, juce::Font::bold));
                g.drawText(subInfo, static_cast<int>(sr.getX() + 7.0f), static_cast<int>(sr.getY() + 23.0f),
                           static_cast<int>(sr.getWidth() - 14.0f), 14, juce::Justification::centredLeft, true);

                // Mini-barra progresso sezione attiva
                if (isPlayingSec)
                {
                    const float prog = static_cast<float>(comp.songMap.currentBarInSection + 1) / static_cast<float>(std::max(1, sec.bars));
                    const juce::Rectangle<float> pBar(sr.getX() + 6.0f, sr.getBottom() - 9.0f, (sr.getWidth() - 12.0f) * prog, 4.0f);
                    g.setColour(MiMOLookAndFeel::crayonSage);
                    g.fillRoundedRectangle(pBar, 2.0f);
                }

                sx += sw + 8.0f;
            }
        }

        // 2. Barra Accordi Multi-Battuta della Sezione Selezionata
        const int selIdx = juce::jlimit(0, std::max(0, static_cast<int>(comp.songMap.sections.size()) - 1), comp.songMap.selectedSectionIdx);
        const auto& selSec = comp.songMap.sections[static_cast<size_t>(selIdx)];

        const float chordRowY = box.getY() + 124.0f;
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(10.5f, juce::Font::bold));
        g.drawText("Sezione: " + selSec.name, static_cast<int>(box.getX() + 14.0f), static_cast<int>(chordRowY + 2.0f),
                   130, 20, juce::Justification::centredLeft, true);

        drawSmallPill(g, { box.getX() + 150.0f, chordRowY, 22.0f, 22.0f }, "-", MiMOLookAndFeel::paperBg, 0.55f, 540);
        drawSmallPill(g, { box.getX() + 174.0f, chordRowY, 56.0f, 22.0f }, juce::String(selSec.bars) + " Bar", MiMOLookAndFeel::crayonPeach, 0.35f, 541);
        drawSmallPill(g, { box.getX() + 232.0f, chordRowY, 22.0f, 22.0f }, "+", MiMOLookAndFeel::paperBg, 0.55f, 542);
        drawSmallPill(g, { box.getX() + 262.0f, chordRowY, 108.0f, 22.0f },
                      "Gen: " + juce::String(mimo::data::SongMapManager::getStyleName(st.chordGenStyle)),
                      MiMOLookAndFeel::crayonLilac, 0.45f, 543);

        // Celle accordi per battuta (fino a 16 visibili comodamente)
        const int visBars = std::min(16, std::max(1, selSec.bars));
        const float chAreaX = box.getX() + 380.0f;
        const float chAreaW = box.getRight() - 16.0f - chAreaX;
        const float chW = std::min(72.0f, std::max(42.0f, (chAreaW - static_cast<float>(visBars - 1) * 4.0f) / static_cast<float>(visBars)));
        for (int b = 0; b < visBars; ++b)
        {
            const auto ch = comp.songMap.getChordForBar(selIdx, b);
            const juce::Rectangle<float> cr(chAreaX + static_cast<float>(b) * (chW + 4.0f), chordRowY, chW, 22.0f);
            const bool isActiveBar = (comp.songMap.enabled && selIdx == comp.songMap.currentSectionIdx && b == comp.songMap.currentBarInSection);
            drawSmallPill(g, cr, mimo::data::SongMapManager::formatChordName(ch.root, ch.type),
                          isActiveBar ? MiMOLookAndFeel::crayonSage : MiMOLookAndFeel::crayonLilac,
                          isActiveBar ? 0.65f : 0.28f, 550 + b, true, 9.2f);
        }

        // 3. Matrice Presenza Tracce & Varianti Pattern A / B / C / D
        const juce::Rectangle<float> matArea(box.getX() + 14.0f, box.getY() + 154.0f, box.getWidth() - 28.0f, box.getBottom() - (box.getY() + 166.0f));
        g.setColour(MiMOLookAndFeel::paperBg.withAlpha(0.45f));
        g.fillRoundedRectangle(matArea, 8.0f);

        const auto candidates = collectCandidateNodes(comp.nodes);
        {
            juce::Graphics::ScopedSaveState clipMat(g);
            g.reduceClipRegion(matArea.toNearestInt());

            if (candidates.empty())
            {
                g.setColour(MiMOLookAndFeel::inkMuted);
                g.setFont(juce::Font(11.5f, juce::Font::plain));
                g.drawText("Aggiungi uno Strumento o Sequencer sul Canvas per gestire presenza e varianti A/B/C/D per sezione.",
                           matArea.toNearestInt(), juce::Justification::centred);
            }
            else
            {
                float ry = matArea.getY() + 8.0f - st.trackScrollY;
                const float rowH = 28.0f;
                for (size_t i = 0; i < candidates.size(); ++i)
                {
                    const auto* n = candidates[i];
                    const auto ts = comp.songMap.getTrackState(selIdx, n->id);
                    const juce::Rectangle<float> rowR(matArea.getX() + 8.0f, ry, matArea.getWidth() - 16.0f, 24.0f);

                    g.setColour(MiMOLookAndFeel::paperCard.withAlpha(0.75f));
                    g.fillRoundedRectangle(rowR, 5.0f);

                    g.setColour(MiMOLookAndFeel::fountainInk);
                    g.setFont(juce::Font(11.0f, juce::Font::bold));
                    g.drawText(n->label.isNotEmpty() ? n->label : n->id,
                               static_cast<int>(rowR.getX() + 8.0f), static_cast<int>(rowR.getY()),
                               210, 24, juce::Justification::centredLeft, true);

                    drawSmallPill(g, { rowR.getX() + 226.0f, rowR.getY() + 2.0f, 64.0f, 20.0f },
                                  ts.active ? "ATTIVA" : "MUTE",
                                  ts.active ? MiMOLookAndFeel::crayonSage : MiMOLookAndFeel::crayonCherry,
                                  ts.active ? 0.55f : 0.35f, 600 + static_cast<int>(i));

                    static const char* kVarLetters[4] = { "A", "B", "C", "D" };
                    for (int v = 0; v < 4; ++v)
                    {
                        const bool isCurVar = (ts.patternVariant == v);
                        drawSmallPill(g, { rowR.getX() + 302.0f + static_cast<float>(v) * 32.0f, rowR.getY() + 2.0f, 28.0f, 20.0f },
                                      kVarLetters[v],
                                      isCurVar ? MiMOLookAndFeel::crayonOchre : MiMOLookAndFeel::paperBg,
                                      isCurVar ? 0.72f : 0.40f, 650 + static_cast<int>(i) * 4 + v);
                    }

                    g.setColour(MiMOLookAndFeel::inkMuted);
                    g.setFont(juce::Font(9.5f, juce::Font::plain));
                    g.drawText("Variante attiva: " + juce::String(kVarLetters[juce::jlimit(0, 3, ts.patternVariant)]),
                               static_cast<int>(rowR.getX() + 442.0f), static_cast<int>(rowR.getY()),
                               160, 24, juce::Justification::centredLeft, true);

                    ry += rowH;
                }
            }
        }
    }
    else
    {
        // Tab 1: Automazioni "Dipinte & Gestuali"
        const auto& autoMgr = comp.automationManager;
        drawSmallPill(g, { box.getX() + 494.0f, by, 108.0f, 22.0f },
                      autoMgr.autoRecordEnabled ? "AUTO REC: ON" : "AUTO REC: OFF",
                      autoMgr.autoRecordEnabled ? MiMOLookAndFeel::crayonCherry : MiMOLookAndFeel::paperBg,
                      autoMgr.autoRecordEnabled ? 0.75f : 0.45f, 700);

        drawSmallPill(g, { box.getX() + 608.0f, by, 118.0f, 22.0f }, "+ Nuova Lane",
                      MiMOLookAndFeel::crayonCyan, 0.50f, 701);

        drawSmallPill(g, { box.getX() + 732.0f, by, 96.0f, 22.0f }, "Pulisci Curva",
                      MiMOLookAndFeel::crayonPeach, 0.42f, 702);

        // Lista Lane a sinistra
        const juce::Rectangle<float> listArea(box.getX() + 14.0f, box.getY() + 46.0f, 220.0f, box.getHeight() - 62.0f);
        g.setColour(MiMOLookAndFeel::paperBg.withAlpha(0.55f));
        g.fillRoundedRectangle(listArea, 8.0f);

        if (autoMgr.lanes.empty())
        {
            g.setColour(MiMOLookAndFeel::inkMuted);
            g.setFont(juce::Font(10.5f, juce::Font::plain));
            g.drawFittedText("Attiva AUTO e muovi una manopola o la mano 3D, oppure clicca '+ Nuova Lane'.",
                             listArea.reduced(10.0f).toNearestInt(), juce::Justification::centred, 4);
        }
        else
        {
            float ly = listArea.getY() + 6.0f;
            for (int i = 0; i < static_cast<int>(autoMgr.lanes.size()); ++i)
            {
                if (ly + 26.0f > listArea.getBottom()) break;
                const auto& lane = autoMgr.lanes[static_cast<size_t>(i)];
                const bool isSel = (i == autoMgr.selectedLaneIdx);
                const juce::Rectangle<float> lr(listArea.getX() + 6.0f, ly, listArea.getWidth() - 12.0f, 24.0f);
                MiMOLookAndFeel::drawSketchBox(g, lr, 720 + i, lane.colour, isSel ? 0.45f : 0.16f);

                g.setColour(MiMOLookAndFeel::fountainInk);
                g.setFont(juce::Font(9.8f, juce::Font::bold));
                g.drawText(lane.label, static_cast<int>(lr.getX() + 6.0f), static_cast<int>(lr.getY()),
                           static_cast<int>(lr.getWidth() - 62.0f), 24, juce::Justification::centredLeft, true);

                drawSmallPill(g, { lr.getRight() - 54.0f, lr.getY() + 2.0f, 30.0f, 20.0f },
                              lane.bypassed ? "BYP" : "ON",
                              lane.bypassed ? MiMOLookAndFeel::paperBg : MiMOLookAndFeel::crayonSage,
                              lane.bypassed ? 0.40f : 0.65f, 750 + i, true, 8.2f);
                drawSmallPill(g, { lr.getRight() - 22.0f, lr.getY() + 2.0f, 18.0f, 20.0f },
                              "x", MiMOLookAndFeel::crayonCherry, 0.40f, 770 + i, true, 8.5f);
                ly += 28.0f;
            }
        }

        // Canvas Curva a destra
        const auto curveRect = getCurveCanvasRect(box);
        g.setColour(juce::Colour(0xFF151922));
        g.fillRoundedRectangle(curveRect, 8.0f);
        g.setColour(MiMOLookAndFeel::borderSubtle.withAlpha(0.75f));
        g.drawRoundedRectangle(curveRect, 8.0f, 1.1f);

        const double maxBeats = std::max(16.0, autoMgr.getMaxBeatLength());
        const int numBars = static_cast<int>(std::ceil(maxBeats / 4.0));
        for (int b = 0; b <= numBars * 4; ++b)
        {
            const float gx = curveRect.getX() + static_cast<float>(b / maxBeats) * curveRect.getWidth();
            const bool isBar = (b % 4 == 0);
            g.setColour(juce::Colours::white.withAlpha(isBar ? 0.14f : 0.05f));
            g.drawLine(gx, curveRect.getY() + 4.0f, gx, curveRect.getBottom() - 4.0f, isBar ? 1.2f : 0.8f);
        }

        // Linea Playhead live
        const double curBeatPos = comp.audioEngine.getGlobalTransport().getContinuousBeatPos();
        if (curBeatPos <= maxBeats)
        {
            const float px = curveRect.getX() + static_cast<float>(curBeatPos / maxBeats) * curveRect.getWidth();
            g.setColour(MiMOLookAndFeel::crayonOchre.withAlpha(0.85f));
            g.drawLine(px, curveRect.getY() + 2.0f, px, curveRect.getBottom() - 2.0f, 1.6f);
        }

        if (autoMgr.selectedLaneIdx >= 0 && autoMgr.selectedLaneIdx < static_cast<int>(autoMgr.lanes.size()))
        {
            const auto& lane = autoMgr.lanes[static_cast<size_t>(autoMgr.selectedLaneIdx)];
            if (!lane.points.empty())
            {
                juce::Path strokePath;
                juce::Path fillPath;
                const int samples = 140;
                for (int s = 0; s <= samples; ++s)
                {
                    const double b = (static_cast<double>(s) / static_cast<double>(samples)) * maxBeats;
                    const float val = autoMgr.evaluateLane(lane, b);
                    const float px = curveRect.getX() + static_cast<float>(b / maxBeats) * curveRect.getWidth();
                    const float py = curveRect.getBottom() - 8.0f - val * (curveRect.getHeight() - 16.0f);
                    if (s == 0)
                    {
                        strokePath.startNewSubPath(px, py);
                        fillPath.startNewSubPath(px, curveRect.getBottom() - 4.0f);
                        fillPath.lineTo(px, py);
                    }
                    else
                    {
                        strokePath.lineTo(px, py);
                        fillPath.lineTo(px, py);
                    }
                }
                fillPath.lineTo(curveRect.getRight(), curveRect.getBottom() - 4.0f);
                fillPath.closeSubPath();

                const juce::Colour lc = lane.bypassed ? MiMOLookAndFeel::inkMuted : lane.colour;
                g.setColour(lc.withAlpha(0.22f));
                g.fillPath(fillPath);
                g.setColour(lc);
                g.strokePath(strokePath, juce::PathStrokeType(2.2f));
            }
            else
            {
                g.setColour(juce::Colours::white.withAlpha(0.45f));
                g.setFont(juce::Font(11.0f, juce::Font::plain));
                g.drawText("Disegna con il mouse qui dentro per dipingere l'automazione su \"" + lane.label + "\"",
                           curveRect.toNearestInt(), juce::Justification::centred);
            }
        }
    }
}

bool SongMapDrawer::handleMouseDown(MainComponent& comp, const juce::Point<float>& pt, const juce::MouseEvent& e)
{
    if (!comp.isSongMapDrawerOpen)
        return false;

    const auto box = getDrawerBounds(comp);
    if (!box.contains(pt))
    {
        comp.isSongMapDrawerOpen = false;
        comp.repaint();
        return false;
    }

    auto& st = getUiState();
    const float by = box.getY() + 9.0f;

    // Tab switches & Close
    if (juce::Rectangle<float>(box.getX() + 232.0f, by, 126.0f, 22.0f).contains(pt))
    {
        comp.songMapDrawerTab = 0; comp.repaint(); return true;
    }
    if (juce::Rectangle<float>(box.getX() + 364.0f, by, 114.0f, 22.0f).contains(pt))
    {
        comp.songMapDrawerTab = 1; comp.repaint(); return true;
    }
    if (juce::Rectangle<float>(box.getRight() - 34.0f, by, 24.0f, 22.0f).contains(pt))
    {
        comp.isSongMapDrawerOpen = false; comp.repaint(); return true;
    }

    if (comp.songMapDrawerTab == 0)
    {
        float rx = box.getX() + 494.0f;
        if (juce::Rectangle<float>(rx, by, 86.0f, 22.0f).contains(pt))
        {
            comp.songMap.enabled = !comp.songMap.enabled;
            if (comp.songMap.enabled)
                comp.applySongMapSectionState(comp.songMap.currentSectionIdx, comp.songMap.currentBarInSection);
            comp.markProjectDirty(); comp.repaint(); return true;
        }
        rx += 92.0f;
        if (juce::Rectangle<float>(rx, by, 68.0f, 22.0f).contains(pt))
        {
            comp.songMap.loopSong = !comp.songMap.loopSong; comp.markProjectDirty(); comp.repaint(); return true;
        }
        rx += 74.0f;
        if (juce::Rectangle<float>(rx, by, 76.0f, 22.0f).contains(pt))
        {
            comp.songMap.addSection(); comp.markProjectDirty(); comp.repaint(); return true;
        }
        rx += 82.0f;
        if (juce::Rectangle<float>(rx, by, 44.0f, 22.0f).contains(pt))
        {
            comp.songMap.duplicateSection(comp.songMap.selectedSectionIdx); comp.markProjectDirty(); comp.repaint(); return true;
        }
        rx += 50.0f;
        if (juce::Rectangle<float>(rx, by, 24.0f, 22.0f).contains(pt))
        {
            comp.songMap.moveSection(comp.songMap.selectedSectionIdx, -1); comp.markProjectDirty(); comp.repaint(); return true;
        }
        rx += 28.0f;
        if (juce::Rectangle<float>(rx, by, 24.0f, 22.0f).contains(pt))
        {
            comp.songMap.moveSection(comp.songMap.selectedSectionIdx, 1); comp.markProjectDirty(); comp.repaint(); return true;
        }
        rx += 28.0f;
        if (juce::Rectangle<float>(rx, by, 24.0f, 22.0f).contains(pt))
        {
            comp.songMap.removeSection(comp.songMap.selectedSectionIdx); comp.markProjectDirty(); comp.repaint(); return true;
        }

        // Timeline click
        const juce::Rectangle<float> tlArea(box.getX() + 14.0f, box.getY() + 40.0f, box.getWidth() - 28.0f, 76.0f);
        if (tlArea.contains(pt))
        {
            float sx = tlArea.getX() + 8.0f - st.sectionScrollX;
            const float sy = tlArea.getY() + 6.0f;
            const float sh = tlArea.getHeight() - 12.0f;
            for (int i = 0; i < static_cast<int>(comp.songMap.sections.size()); ++i)
            {
                const auto& sec = comp.songMap.sections[static_cast<size_t>(i)];
                const float sw = std::max(104.0f, 70.0f + static_cast<float>(sec.bars) * 14.0f);
                if (juce::Rectangle<float>(sx, sy, sw, sh).contains(pt))
                {
                    comp.songMap.selectedSectionIdx = i;
                    if (comp.songMap.enabled && comp.audioEngine.getGlobalTransport().isPlaying())
                        comp.songMap.queueSection(i);
                    else if (comp.songMap.enabled)
                    {
                        comp.songMap.jumpImmediately(i);
                        comp.applySongMapSectionState(i, 0);
                    }
                    comp.repaint();
                    return true;
                }
                sx += sw + 8.0f;
            }
            return true;
        }

        // Chord & bar controls
        const int selIdx = juce::jlimit(0, std::max(0, static_cast<int>(comp.songMap.sections.size()) - 1), comp.songMap.selectedSectionIdx);
        auto& selSec = comp.songMap.sections[static_cast<size_t>(selIdx)];
        const float chordRowY = box.getY() + 124.0f;

        if (juce::Rectangle<float>(box.getX() + 150.0f, chordRowY, 22.0f, 22.0f).contains(pt))
        {
            selSec.bars = std::max(1, selSec.bars - 1); comp.markProjectDirty(); comp.repaint(); return true;
        }
        if (juce::Rectangle<float>(box.getX() + 232.0f, chordRowY, 22.0f, 22.0f).contains(pt))
        {
            selSec.bars = std::min(32, selSec.bars + 1); comp.markProjectDirty(); comp.repaint(); return true;
        }
        if (juce::Rectangle<float>(box.getX() + 262.0f, chordRowY, 108.0f, 22.0f).contains(pt))
        {
            st.chordGenStyle = (st.chordGenStyle + 1) % 4;
            comp.songMap.generateChordProgression(selIdx, st.chordGenStyle);
            comp.markProjectDirty(); comp.repaint(); return true;
        }

        const int visBars = std::min(16, std::max(1, selSec.bars));
        const float chAreaX = box.getX() + 380.0f;
        const float chAreaW = box.getRight() - 16.0f - chAreaX;
        const float chW = std::min(72.0f, std::max(42.0f, (chAreaW - static_cast<float>(visBars - 1) * 4.0f) / static_cast<float>(visBars)));
        for (int b = 0; b < visBars; ++b)
        {
            const juce::Rectangle<float> cr(chAreaX + static_cast<float>(b) * (chW + 4.0f), chordRowY, chW, 22.0f);
            if (cr.contains(pt))
            {
                auto ch = comp.songMap.getChordForBar(selIdx, b);
                if (e.mods.isRightButtonDown()) ch.type = (ch.type + 1) % 8;
                else ch.root = (ch.root + 1) % 12;
                comp.songMap.setChordForBar(selIdx, b, ch.root, ch.type);
                comp.markProjectDirty(); comp.repaint(); return true;
            }
        }

        // Matrix Presence & Pattern Variants A-D
        const juce::Rectangle<float> matArea(box.getX() + 14.0f, box.getY() + 154.0f, box.getWidth() - 28.0f, box.getBottom() - (box.getY() + 166.0f));
        if (matArea.contains(pt))
        {
            const auto candidates = collectCandidateNodes(comp.nodes);
            float ry = matArea.getY() + 8.0f - st.trackScrollY;
            for (const auto* n : candidates)
            {
                const juce::Rectangle<float> rowR(matArea.getX() + 8.0f, ry, matArea.getWidth() - 16.0f, 24.0f);
                if (rowR.contains(pt))
                {
                    const auto ts = comp.songMap.getTrackState(selIdx, n->id);
                    if (juce::Rectangle<float>(rowR.getX() + 226.0f, rowR.getY() + 2.0f, 64.0f, 20.0f).contains(pt))
                    {
                        comp.songMap.setTrackActive(selIdx, n->id, !ts.active);
                        if (comp.songMap.enabled && selIdx == comp.songMap.currentSectionIdx)
                            comp.applySongMapSectionState(selIdx, comp.songMap.currentBarInSection);
                        comp.markProjectDirty(); comp.repaint(); return true;
                    }
                    for (int v = 0; v < 4; ++v)
                    {
                        if (juce::Rectangle<float>(rowR.getX() + 302.0f + static_cast<float>(v) * 32.0f, rowR.getY() + 2.0f, 28.0f, 20.0f).contains(pt))
                        {
                            comp.songMap.setTrackVariant(selIdx, n->id, v);
                            if (selIdx == comp.songMap.currentSectionIdx || !comp.songMap.enabled)
                                comp.switchNodePatternVariant(n->id, v);
                            comp.markProjectDirty(); comp.repaint(); return true;
                        }
                    }
                }
                ry += 28.0f;
            }
            return true;
        }
        return true;
    }
    else
    {
        auto& autoMgr = comp.automationManager;
        if (juce::Rectangle<float>(box.getX() + 494.0f, by, 108.0f, 22.0f).contains(pt))
        {
            autoMgr.autoRecordEnabled = !autoMgr.autoRecordEnabled;
            comp.repaint(); return true;
        }
        if (juce::Rectangle<float>(box.getX() + 608.0f, by, 118.0f, 22.0f).contains(pt))
        {
            juce::PopupMenu menu;
            struct TargetParam { juce::String nodeId, paramKey, label; juce::Colour col; float curNorm; };
            std::vector<TargetParam> targets;
            int itemId = 1;
            for (const auto& n : comp.nodes)
            {
                if (n.type == NodeType::RockPiCentral) continue;
                for (const auto& dp : n.directParams)
                {
                    targets.push_back({ n.id, dp.key, (n.label.isNotEmpty() ? n.label : n.id) + " : " + dp.label,
                                        n.crayonColour.isTransparent() ? MiMOLookAndFeel::crayonCyan : n.crayonColour,
                                        dp.getNormalized() });
                    menu.addItem(itemId++, targets.back().label);
                }
            }
            menu.showMenuAsync(juce::PopupMenu::Options(), [&comp, targets](int res)
            {
                if (res > 0 && res <= static_cast<int>(targets.size()))
                {
                    const auto& t = targets[static_cast<size_t>(res - 1)];
                    comp.automationManager.recordPoint(t.nodeId, t.paramKey, t.label, t.col, 0.0, t.curNorm);
                    comp.automationManager.selectedLaneIdx = comp.automationManager.findLaneIndex(t.nodeId, t.paramKey);
                    comp.markProjectDirty();
                    comp.repaint();
                }
            });
            return true;
        }
        if (juce::Rectangle<float>(box.getX() + 732.0f, by, 96.0f, 22.0f).contains(pt))
        {
            autoMgr.clearLane(autoMgr.selectedLaneIdx);
            comp.markProjectDirty(); comp.repaint(); return true;
        }

        const juce::Rectangle<float> listArea(box.getX() + 14.0f, box.getY() + 46.0f, 220.0f, box.getHeight() - 62.0f);
        if (listArea.contains(pt))
        {
            float ly = listArea.getY() + 6.0f;
            for (int i = 0; i < static_cast<int>(autoMgr.lanes.size()); ++i)
            {
                const juce::Rectangle<float> lr(listArea.getX() + 6.0f, ly, listArea.getWidth() - 12.0f, 24.0f);
                if (lr.contains(pt))
                {
                    if (juce::Rectangle<float>(lr.getRight() - 22.0f, lr.getY() + 2.0f, 18.0f, 20.0f).contains(pt))
                        autoMgr.removeLane(i);
                    else if (juce::Rectangle<float>(lr.getRight() - 54.0f, lr.getY() + 2.0f, 30.0f, 20.0f).contains(pt))
                        autoMgr.toggleBypass(i);
                    else
                        autoMgr.selectedLaneIdx = i;
                    comp.markProjectDirty(); comp.repaint(); return true;
                }
                ly += 28.0f;
            }
            return true;
        }

        const auto curveRect = getCurveCanvasRect(box);
        if (curveRect.contains(pt) && autoMgr.selectedLaneIdx >= 0 && autoMgr.selectedLaneIdx < static_cast<int>(autoMgr.lanes.size()))
        {
            st.paintingCurve = true;
            st.draggingLaneIdx = autoMgr.selectedLaneIdx;
            const double maxBeats = std::max(16.0, autoMgr.getMaxBeatLength());
            const double b = juce::jlimit(0.0, maxBeats, static_cast<double>((pt.x - curveRect.getX()) / curveRect.getWidth()) * maxBeats);
            const float v = juce::jlimit(0.0f, 1.0f, 1.0f - (pt.y - (curveRect.getY() + 8.0f)) / std::max(10.0f, curveRect.getHeight() - 16.0f));
            autoMgr.paintFreehand(st.draggingLaneIdx, b, v);
            comp.markProjectDirty(); comp.repaint(); return true;
        }
    }
    return true;
}

bool SongMapDrawer::handleMouseDrag(MainComponent& comp, const juce::Point<float>& pt, const juce::MouseEvent&)
{
    auto& st = getUiState();
    if (!comp.isSongMapDrawerOpen || !st.paintingCurve || st.draggingLaneIdx < 0)
        return false;

    const auto curveRect = getCurveCanvasRect(getDrawerBounds(comp));
    const double maxBeats = std::max(16.0, comp.automationManager.getMaxBeatLength());
    const double b = juce::jlimit(0.0, maxBeats, static_cast<double>((pt.x - curveRect.getX()) / curveRect.getWidth()) * maxBeats);
    const float v = juce::jlimit(0.0f, 1.0f, 1.0f - (pt.y - (curveRect.getY() + 8.0f)) / std::max(10.0f, curveRect.getHeight() - 16.0f));
    comp.automationManager.paintFreehand(st.draggingLaneIdx, b, v);
    comp.markProjectDirty();
    comp.repaint();
    return true;
}

bool SongMapDrawer::handleMouseUp(MainComponent&)
{
    auto& st = getUiState();
    if (!st.paintingCurve)
        return false;
    st.paintingCurve = false;
    st.draggingLaneIdx = -1;
    return true;
}

bool SongMapDrawer::handleMouseWheel(MainComponent& comp, const juce::MouseWheelDetails& wheel)
{
    if (!comp.isSongMapDrawerOpen)
        return false;
    auto& st = getUiState();
    if (comp.songMapDrawerTab == 0)
        st.trackScrollY = std::max(0.0f, st.trackScrollY - wheel.deltaY * 32.0f);
    comp.repaint();
    return true;
}

} // namespace mimo
