#include "TimelinePickerDock.h"
#include "TimelineView.h"
#include "TimelineGestureEditor.h"
#include "MainComponent.h"
#include "MiMOLookAndFeel.h"
#include "StudioUiPrimitives.h"
#include <algorithm>
#include <cmath>

namespace mimo
{

namespace
{
std::vector<mimo::data::SavedGestureClip> getBuiltInGesturePresets()
{
    std::vector<mimo::data::SavedGestureClip> out;
    auto add = [&](const char* id, const char* name, juce::Colour col,
                   std::initializer_list<std::pair<double, float>> pts)
    {
        mimo::data::SavedGestureClip g;
        g.id = id;
        g.name = name;
        g.lengthBeats = 4.0;
        g.colour = col;
        for (const auto& [b, v] : pts)
            g.points.push_back({ b, v, 0.0f, false });
        out.push_back(std::move(g));
    };

    add("preset-crescendo", "Sweep Crescendo 4b", juce::Colour(0xFF00ACC1),
        { {0.0, 0.12f}, {1.0, 0.25f}, {2.0, 0.48f}, {3.0, 0.78f}, {4.0, 0.96f} });
    add("preset-drop", "Drop / Decrescendo", juce::Colour(0xFFE05A47),
        { {0.0, 0.92f}, {0.75, 0.72f}, {2.0, 0.35f}, {4.0, 0.12f} });
    add("preset-wave", "Onda Respiro 4b", juce::Colour(0xFF4CAF50),
        { {0.0, 0.30f}, {1.0, 0.80f}, {2.0, 0.30f}, {3.0, 0.80f}, {4.0, 0.30f} });
    add("preset-arch", "Arco Mano 3D", juce::Colour(0xFFD99B26),
        { {0.0, 0.20f}, {1.0, 0.65f}, {2.0, 0.95f}, {3.0, 0.65f}, {4.0, 0.20f} });
    return out;
}

int findTargetTrackIdx(const mimo::data::TimelineProject& proj, const TimelineUiState& st)
{
    for (int i = 0; i < static_cast<int>(proj.tracks.size()); ++i)
        if (proj.tracks[static_cast<size_t>(i)].id == st.selectedTrackId)
            return i;
    return proj.tracks.empty() ? -1 : 0;
}

struct PickerGeom
{
    juce::Rectangle<float> closeBtn;
    juce::Rectangle<float> tabModules, tabPattern, tabGestures, tabAudio;
    juce::Rectangle<float> filterInst, filterFx;
    juce::Rectangle<float> radarBox, btnSoloHandRec, actionBtn;
    juce::Rectangle<float> listRect;
    float totalListH = 0.0f;

    struct RowItem
    {
        juce::Rectangle<float> rect;
        juce::Rectangle<float> delRect;
        int kind = 0; // 0=midiClip, 1=gesture, 2=audioClip, 3=catalogInst, 4=catalogFx
        int trackIdx = -1;
        int clipIdx = -1;
        int gestureIdx = -1;
        int catalogIdx = -1;
        juce::String label;
        juce::String subLabel;
        juce::Colour colour { 0xFF38BDF8 };
    };
    std::vector<RowItem> rows;

    static PickerGeom build(const mimo::data::TimelineProject& proj,
                            const std::vector<CatalogItem>& instCat,
                            const std::vector<CatalogItem>& fxCat,
                            const TimelineLayout& lay,
                            const TimelineUiState& st,
                            int modFilter,
                            float curScrollY)
    {
        PickerGeom pg;
        const auto& r = lay.pickerRect;
        if (r.isEmpty()) return pg;

        const float pad = 9.0f;
        const float innerW = r.getWidth() - pad * 2.0f;
        float y = r.getY() + 8.0f;
        pg.closeBtn = { r.getRight() - 25.0f, y, 17.0f, 17.0f };
        y += 22.0f;

        const float tw = (innerW - 9.0f) / 4.0f;
        pg.tabModules  = { r.getX() + pad, y, tw, 22.0f };
        pg.tabPattern  = { pg.tabModules.getRight() + 3.0f, y, tw, 22.0f };
        pg.tabGestures = { pg.tabPattern.getRight() + 3.0f, y, tw, 22.0f };
        pg.tabAudio    = { pg.tabGestures.getRight() + 3.0f, y, tw, 22.0f };
        y += 27.0f;

        if (st.pickerTab == 0)
        {
            const float fw = (innerW - 4.0f) * 0.5f;
            pg.filterInst = { r.getX() + pad, y, fw, 22.0f };
            pg.filterFx   = { pg.filterInst.getRight() + 4.0f, y, fw, 22.0f };
            y += 27.0f;
        }
        else if (st.pickerTab == 1)
        {
            pg.actionBtn = { r.getX() + pad, y, innerW, 22.0f };
            y += 27.0f;
        }
        else if (st.pickerTab == 3)
        {
            const float radarH = 92.0f;
            pg.radarBox = { r.getX() + pad, y, innerW, radarH };
            y += radarH + 6.0f;
            pg.btnSoloHandRec = { r.getX() + pad, y, innerW, 22.0f };
            y += 26.0f;
            pg.actionBtn = { r.getX() + pad, y, innerW, 22.0f };
            y += 27.0f;
        }

        pg.listRect = { r.getX() + pad, y, innerW, std::max(40.0f, r.getBottom() - y - 8.0f) };
        float ry = pg.listRect.getY() - curScrollY;
        const float startRy = ry;
        const float rowH = 35.0f;

        if (st.pickerTab == 0)
        {
            const auto& cat = (modFilter == 0) ? instCat : fxCat;
            for (int ci = 0; ci < static_cast<int>(cat.size()); ++ci)
            {
                const auto& it = cat[static_cast<size_t>(ci)];
                RowItem item;
                item.kind = (modFilter == 0) ? 3 : 4;
                item.catalogIdx = ci;
                item.label = it.name;
                item.subLabel = (modFilter == 0 ? "Strumento · " : "Effetto · ")
                              + (it.category.isNotEmpty() ? it.category : "MiMO");
                item.colour = it.colour.isTransparent()
                    ? (modFilter == 0 ? MiMOLookAndFeel::familyInstrument : MiMOLookAndFeel::familyEffect)
                    : it.colour;
                item.rect = { pg.listRect.getX(), ry, innerW - 4.0f, rowH };
                pg.rows.push_back(std::move(item));
                ry += rowH + 4.0f;
            }
        }
        else if (st.pickerTab == 1)
        {
            for (int ti = 0; ti < static_cast<int>(proj.tracks.size()); ++ti)
            {
                const auto& trk = proj.tracks[static_cast<size_t>(ti)];
                for (int ci = 0; ci < static_cast<int>(trk.clips.size()); ++ci)
                {
                    const auto& cl = trk.clips[static_cast<size_t>(ci)];
                    if (cl.type != mimo::data::TimelineClip::Type::Midi) continue;
                    RowItem item;
                    item.kind = 0;
                    item.trackIdx = ti;
                    item.clipIdx = ci;
                    item.label = cl.name;
                    item.subLabel = trk.name + " · " + juce::String(cl.lengthBeats, 1) + "b (" + juce::String(static_cast<int>(cl.midiNotes.size())) + "n)";
                    item.colour = cl.colour;
                    item.rect = { pg.listRect.getX(), ry, innerW - 4.0f, rowH };
                    pg.rows.push_back(std::move(item));
                    ry += rowH + 4.0f;
                }
            }
        }
        else if (st.pickerTab == 2)
        {
            const auto presets = getBuiltInGesturePresets();
            for (int pi = 0; pi < static_cast<int>(presets.size()); ++pi)
            {
                RowItem item;
                item.kind = 1;
                item.gestureIdx = -(pi + 1);
                item.label = presets[static_cast<size_t>(pi)].name;
                item.subLabel = "Preset · 4.0 beat";
                item.colour = presets[static_cast<size_t>(pi)].colour;
                item.rect = { pg.listRect.getX(), ry, innerW - 4.0f, rowH };
                pg.rows.push_back(std::move(item));
                ry += rowH + 4.0f;
            }
            for (int gi = 0; gi < static_cast<int>(proj.savedGestures.size()); ++gi)
            {
                const auto& sg = proj.savedGestures[static_cast<size_t>(gi)];
                RowItem item;
                item.kind = 1;
                item.gestureIdx = gi;
                item.label = sg.name;
                item.subLabel = "Gesto 3D · " + juce::String(sg.lengthBeats, 1) + "b";
                item.colour = sg.colour;
                item.rect = { pg.listRect.getX(), ry, innerW - 4.0f, rowH };
                item.delRect = { item.rect.getRight() - 20.0f, ry + 7.0f, 16.0f, 18.0f };
                pg.rows.push_back(std::move(item));
                ry += rowH + 4.0f;
            }
        }
        else
        {
            for (int ti = 0; ti < static_cast<int>(proj.tracks.size()); ++ti)
            {
                const auto& trk = proj.tracks[static_cast<size_t>(ti)];
                for (int ci = 0; ci < static_cast<int>(trk.clips.size()); ++ci)
                {
                    const auto& cl = trk.clips[static_cast<size_t>(ci)];
                    if (cl.type != mimo::data::TimelineClip::Type::Audio) continue;
                    RowItem item;
                    item.kind = 2;
                    item.trackIdx = ti;
                    item.clipIdx = ci;
                    item.label = cl.name;
                    item.subLabel = "Audio · " + juce::String(cl.lengthBeats, 1) + "b";
                    item.colour = cl.colour;
                    item.rect = { pg.listRect.getX(), ry, innerW - 4.0f, rowH };
                    pg.rows.push_back(std::move(item));
                    ry += rowH + 4.0f;
                }
            }
        }
        pg.totalListH = std::max(0.0f, ry - startRy);
        return pg;
    }
};
} // namespace

void TimelinePickerDock::paint(juce::Graphics& g, const MainComponent& comp, const TimelineLayout& lay, const TimelineUiState& st)
{
    const auto& r = lay.pickerRect;
    if (r.isEmpty()) return;

    ui::drawStudioPanel(g, r, 10.0f, MiMOLookAndFeel::familyVisual, 0.04f);
    const auto pg = PickerGeom::build(comp.timeline, comp.instrumentCatalog, comp.effectCatalog,
                                      lay, st, moduleFilter, scrollY);
    const float pad = 9.0f;

    g.setColour(MiMOLookAndFeel::fountainInk.withAlpha(0.86f));
    g.setFont(juce::Font(9.8f, juce::Font::bold));
    g.drawText("PICKER & COMPONENTI (P)", static_cast<int>(r.getX() + pad), static_cast<int>(r.getY() + 8.0f),
               static_cast<int>(r.getWidth() - 36.0f), 16, juce::Justification::centredLeft);

    auto drawPill = [&](const juce::Rectangle<float>& br, const juce::String& txt, bool on, juce::Colour col)
    {
        if (br.isEmpty()) return;
        const bool hov = br.contains(st.lastMousePos);
        g.setColour(on ? col.withAlpha(0.32f) : (hov ? MiMOLookAndFeel::paperCard.brighter(0.09f) : MiMOLookAndFeel::paperBg.withAlpha(0.82f)));
        g.fillRoundedRectangle(br, 5.0f);
        g.setColour(on ? col : MiMOLookAndFeel::borderSubtle);
        g.drawRoundedRectangle(br, 5.0f, on ? 1.25f : 0.95f);
        g.setColour(on ? MiMOLookAndFeel::fountainInk : MiMOLookAndFeel::fountainInk.withAlpha(0.86f));
        g.setFont(juce::Font(9.6f, on ? juce::Font::bold : juce::Font::plain));
        g.drawText(txt, br.toNearestInt(), juce::Justification::centred, true);
    };

    drawPill(pg.closeBtn,    "X",        false, MiMOLookAndFeel::crayonCherry);
    drawPill(pg.tabModules,  "Moduli",   st.pickerTab == 0, MiMOLookAndFeel::familyEffect);
    drawPill(pg.tabPattern,  "Pattern",  st.pickerTab == 1, MiMOLookAndFeel::familyInstrument);
    drawPill(pg.tabGestures, "Gesti",    st.pickerTab == 2, MiMOLookAndFeel::crayonCyan);
    drawPill(pg.tabAudio,    "Mani",     st.pickerTab == 3, MiMOLookAndFeel::crayonSage);

    if (st.pickerTab == 0)
    {
        drawPill(pg.filterInst, "Strumenti (" + juce::String(static_cast<int>(comp.instrumentCatalog.size())) + ")",
                 moduleFilter == 0, MiMOLookAndFeel::familyInstrument);
        drawPill(pg.filterFx,   "Effetti (" + juce::String(static_cast<int>(comp.effectCatalog.size())) + ")",
                 moduleFilter == 1, MiMOLookAndFeel::familyEffect);
    }
    else if (st.pickerTab == 1)
    {
        drawPill(pg.actionBtn, "+ Nuovo Pattern 4b al Playhead", false, MiMOLookAndFeel::familyInstrument);
    }
    else if (st.pickerTab == 3)
    {
        g.setColour(MiMOLookAndFeel::paperBg.withAlpha(0.90f));
        g.fillRoundedRectangle(pg.radarBox, 7.0f);
        g.setColour(MiMOLookAndFeel::borderSubtle);
        g.drawRoundedRectangle(pg.radarBox, 7.0f, 1.0f);
        g.drawHorizontalLine(juce::roundToInt(pg.radarBox.getCentreY()), pg.radarBox.getX() + 4.0f, pg.radarBox.getRight() - 4.0f);
        g.drawVerticalLine(juce::roundToInt(pg.radarBox.getCentreX()), pg.radarBox.getY() + 4.0f, pg.radarBox.getBottom() - 4.0f);

        const auto& eye = comp.latestEyeState;
        auto drawHandDot = [&](bool present, float hx, float hy, float hz, juce::Colour col, const char* lbl)
        {
            if (!present) return;
            const float px = pg.radarBox.getX() + 10.0f + juce::jlimit(0.0f, 1.0f, hx) * (pg.radarBox.getWidth() - 20.0f);
            const float py = pg.radarBox.getBottom() - 10.0f - juce::jlimit(0.0f, 1.0f, hy) * (pg.radarBox.getHeight() - 20.0f);
            const float rad = 5.0f + juce::jlimit(0.0f, 1.0f, hz) * 9.0f;
            g.setColour(col.withAlpha(0.28f));
            g.fillEllipse(px - rad, py - rad, rad * 2.0f, rad * 2.0f);
            g.setColour(col);
            g.drawEllipse(px - rad, py - rad, rad * 2.0f, rad * 2.0f, 1.5f);
            g.fillEllipse(px - 3.0f, py - 3.0f, 6.0f, 6.0f);

            const juce::Rectangle<float> tagRect(px + rad + 2.0f, py - 7.0f, 24.0f, 14.0f);
            g.setColour(MiMOLookAndFeel::paperCard.withAlpha(0.92f));
            g.fillRoundedRectangle(tagRect, 3.0f);
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(9.4f, juce::Font::bold));
            g.drawText(lbl, tagRect.toNearestInt(), juce::Justification::centred);
        };
        drawHandDot(eye.hasHand, eye.palmX, eye.palmY, eye.palmZ, MiMOLookAndFeel::crayonCyan, "DX");
        drawHandDot(eye.hasSecondaryHand, eye.secondaryPalmX, eye.secondaryPalmY, eye.secondaryPalmZ, MiMOLookAndFeel::crayonOchre, "SX");

        const bool handsLive = eye.hasHand || eye.hasSecondaryHand;
        ui::drawStatusDot(g, { pg.radarBox.getX() + 10.0f, pg.radarBox.getY() + 10.0f }, 3.5f,
                          handsLive ? MiMOLookAndFeel::crayonSage : MiMOLookAndFeel::inkMuted);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(9.6f, juce::Font::bold));
        g.drawText(handsLive ? "Webcam Mani LIVE (X/Y/Z)" : "Monitor Mani 3D (In attesa)",
                   static_cast<int>(pg.radarBox.getX() + 18.0f), static_cast<int>(pg.radarBox.getY() + 3.0f),
                   static_cast<int>(pg.radarBox.getWidth() - 24.0f), 14, juce::Justification::centredLeft, true);

        drawPill(pg.btnSoloHandRec, "Solo-REC Traccia Mani", false, MiMOLookAndFeel::crayonCherry);
        drawPill(pg.actionBtn, "+ Importa Audio nella Timeline...", false, MiMOLookAndFeel::familyInput);
    }

    juce::Graphics::ScopedSaveState gs(g);
    g.reduceClipRegion(pg.listRect.toNearestInt());
    if (pg.rows.empty())
    {
        g.setColour(MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font(10.2f));
        const char* emptyTxt = (st.pickerTab == 0) ? "Catalogo vuoto."
                             : ((st.pickerTab == 1) ? "Nessun pattern MIDI.\nClicca + per crearne uno."
                                                    : "Nessuna clip Audio.\nImportane una o registra!");
        g.drawText(emptyTxt, pg.listRect.toNearestInt(), juce::Justification::centred, true);
        return;
    }

    for (const auto& item : pg.rows)
    {
        if (item.rect.getBottom() < pg.listRect.getY() || item.rect.getY() > pg.listRect.getBottom())
            continue;
        const bool hov = item.rect.contains(st.lastMousePos);
        g.setColour(hov ? item.colour.withAlpha(0.20f) : MiMOLookAndFeel::paperCard.withAlpha(0.88f));
        g.fillRoundedRectangle(item.rect, 6.0f);
        g.setColour(hov ? item.colour : MiMOLookAndFeel::borderSubtle.withAlpha(0.80f));
        g.drawRoundedRectangle(item.rect, 6.0f, 1.0f);
        g.setColour(item.colour);
        g.fillRoundedRectangle(item.rect.getX() + 3.0f, item.rect.getY() + 5.0f, 3.5f, item.rect.getHeight() - 10.0f, 1.5f);

        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(10.2f, juce::Font::bold));
        g.drawText(item.label, static_cast<int>(item.rect.getX() + 11.0f), static_cast<int>(item.rect.getY() + 3.0f),
                   static_cast<int>(item.rect.getWidth() - 32.0f), 15, juce::Justification::centredLeft, true);
        g.setColour(MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font(9.4f));
        g.drawText(item.subLabel, static_cast<int>(item.rect.getX() + 11.0f), static_cast<int>(item.rect.getY() + 18.0f),
                   static_cast<int>(item.rect.getWidth() - 32.0f), 14, juce::Justification::centredLeft, true);

        if (!item.delRect.isEmpty())
        {
            g.setColour(MiMOLookAndFeel::crayonCherry.withAlpha(item.delRect.contains(st.lastMousePos) ? 0.95f : 0.72f));
            g.setFont(juce::Font(11.0f, juce::Font::bold));
            g.drawText("x", item.delRect.toNearestInt(), juce::Justification::centred);
        }
    }

    ui::drawScrollbarThumb(g, { r.getRight() - 4.5f, pg.listRect.getY() + 2.0f, 3.0f, pg.listRect.getHeight() - 4.0f },
                           scrollY, pg.totalListH, pg.listRect.getHeight());
}

void TimelinePickerDock::paintDragOverlay(juce::Graphics& g, const MainComponent& comp,
                                          const TimelineLayout& lay, const TimelineUiState&)
{
    if (!draggingCatalog)
        return;

    const juce::Colour accent = dragIsEffect ? MiMOLookAndFeel::familyEffect : MiMOLookAndFeel::familyInstrument;
    juce::String targetDesc = dragIsEffect ? "Seleziona una traccia" : "Nuova traccia strumento";

    if (dropValid)
    {
        if (dropTrackIdx >= 0 && dropTrackIdx < static_cast<int>(comp.timeline.tracks.size()))
        {
            const auto& trk = comp.timeline.tracks[static_cast<size_t>(dropTrackIdx)];
            targetDesc = (dragIsEffect ? "+ FX su: " : "Sostituisci/Collega: ") + trk.name;
            for (const auto& row : lay.rows)
            {
                if (row.trackIdx == dropTrackIdx)
                {
                    const auto fullRow = row.headerRect.getUnion(row.laneRect);
                    g.setColour(accent.withAlpha(0.18f));
                    g.fillRoundedRectangle(fullRow, 6.0f);
                    g.setColour(accent);
                    g.drawRoundedRectangle(fullRow, 6.0f, 2.0f);
                    break;
                }
            }
        }
        else if (!dragIsEffect)
        {
            g.setColour(accent.withAlpha(0.10f));
            g.fillRoundedRectangle(lay.gridRect, 8.0f);
            g.setColour(accent);
            g.drawRoundedRectangle(lay.gridRect, 8.0f, 1.8f);
        }
    }

    const juce::Rectangle<float> ghost(dragCurPt.x - 86.0f, dragCurPt.y - 24.0f, 172.0f, 44.0f);
    g.setColour(MiMOLookAndFeel::paperCard.withAlpha(0.95f));
    g.fillRoundedRectangle(ghost, 8.0f);
    g.setColour(accent);
    g.drawRoundedRectangle(ghost, 8.0f, 1.8f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(11.0f, juce::Font::bold));
    g.drawText(dragItem.name, ghost.withHeight(24.0f).reduced(8.0f, 2.0f).toNearestInt(), juce::Justification::centredLeft, true);
    g.setColour(MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font(9.5f, juce::Font::bold));
    g.drawText(targetDesc, ghost.withTop(ghost.getY() + 21.0f).reduced(8.0f, 2.0f).toNearestInt(), juce::Justification::centredLeft, true);
}

bool TimelinePickerDock::handleMouseDown(MainComponent& comp, const TimelineLayout& lay, TimelineUiState& st,
                                         const juce::Point<float>& pt, const juce::MouseEvent& e)
{
    if (!st.pickerOpen || !lay.pickerRect.contains(pt))
        return false;

    const auto pg = PickerGeom::build(comp.timeline, comp.instrumentCatalog, comp.effectCatalog,
                                      lay, st, moduleFilter, scrollY);
    if (pg.closeBtn.contains(pt))    { st.pickerOpen = false; comp.repaint(); return true; }
    if (pg.tabModules.contains(pt))  { st.pickerTab = 0; scrollY = 0.0f; comp.repaint(); return true; }
    if (pg.tabPattern.contains(pt))  { st.pickerTab = 1; scrollY = 0.0f; comp.repaint(); return true; }
    if (pg.tabGestures.contains(pt)) { st.pickerTab = 2; scrollY = 0.0f; comp.repaint(); return true; }
    if (pg.tabAudio.contains(pt))    { st.pickerTab = 3; scrollY = 0.0f; comp.repaint(); return true; }

    if (st.pickerTab == 0)
    {
        if (pg.filterInst.contains(pt)) { moduleFilter = 0; scrollY = 0.0f; comp.repaint(); return true; }
        if (pg.filterFx.contains(pt))   { moduleFilter = 1; scrollY = 0.0f; comp.repaint(); return true; }
    }
    if (st.pickerTab == 1 && pg.actionBtn.contains(pt))
    {
        TimelineView::createEmptyMidiClipAtPlayhead(comp);
        return true;
    }
    if (st.pickerTab == 3)
    {
        if (pg.btnSoloHandRec.contains(pt))
        {
            int handTrk = -1;
            for (int i = 0; i < static_cast<int>(comp.timeline.tracks.size()); ++i)
            {
                const auto& nid = comp.timeline.tracks[static_cast<size_t>(i)].nodeId;
                if (nid == "hw-eye" || nid == "hw-webcam" || nid == "hw-gest-hands" || nid.containsIgnoreCase("theremin"))
                    { handTrk = i; break; }
            }
            if (handTrk >= 0)
            {
                TimelineView::pushUndoState(comp);
                const juce::String tid = comp.timeline.tracks[static_cast<size_t>(handTrk)].id;
                for (auto& ot : comp.timeline.tracks) ot.recordArmed = (ot.id == tid);
                st.selectedTrackId = tid;
                comp.showProjectToast("Solo-REC attivo su " + comp.timeline.tracks[static_cast<size_t>(handTrk)].name);
                comp.markProjectDirty(); comp.repaint();
            }
            else
            {
                comp.showProjectToast("Collega prima Occhio/Mani o Theremin al SongMixer in STUDIO");
            }
            return true;
        }
        if (pg.actionBtn.contains(pt))
        {
            TimelineView::promptImportAudio(comp, findTargetTrackIdx(comp.timeline, st),
                                            comp.audioEngine.getGlobalTransport().getContinuousBeatPos());
            return true;
        }
    }

    if (!pg.listRect.contains(pt))
        return true;

    const double playB = comp.audioEngine.getGlobalTransport().getContinuousBeatPos();
    const double snap = comp.timeline.effectiveSnapGrid(lay.pixelsPerBeat, e.mods.isAltDown());
    const double atBeat = std::max(0.0, snap > 0.0 ? std::round(playB / snap) * snap : playB);
    const int targetIdx = findTargetTrackIdx(comp.timeline, st);

    for (const auto& item : pg.rows)
    {
        if (!item.rect.contains(pt)) continue;
        if (item.kind == 3 || item.kind == 4)
        {
            const auto& cat = (item.kind == 3) ? comp.instrumentCatalog : comp.effectCatalog;
            if (item.catalogIdx >= 0 && item.catalogIdx < static_cast<int>(cat.size()))
            {
                pendingDrag = true;
                draggingCatalog = false;
                dragIsEffect = (item.kind == 4);
                dragItem = cat[static_cast<size_t>(item.catalogIdx)];
                dragStartPt = pt;
                dragCurPt = pt;
                dropTrackIdx = targetIdx;
                dropValid = false;
            }
            return true;
        }
        if (item.kind == 1 && !item.delRect.isEmpty() && item.delRect.contains(pt) && item.gestureIdx >= 0)
        {
            TimelineView::pushUndoState(comp);
            comp.timeline.savedGestures.erase(comp.timeline.savedGestures.begin() + item.gestureIdx);
            comp.markProjectDirty(); comp.repaint(); return true;
        }
        if (targetIdx < 0) return true;

        if (item.kind == 0 || item.kind == 2)
        {
            auto& srcClip = comp.timeline.tracks[static_cast<size_t>(item.trackIdx)].clips[static_cast<size_t>(item.clipIdx)];
            TimelineView::pushUndoState(comp);
            if (e.mods.isShiftDown() && srcClip.type == mimo::data::TimelineClip::Type::Midi && srcClip.sharedPatternId.isEmpty())
                srcClip.sharedPatternId = "pat-" + juce::String(static_cast<int>(comp.timeline.allocateUid()));
            auto cp = srcClip;
            cp.id = "clip-" + juce::String(static_cast<int>(comp.timeline.allocateUid()));
            cp.startBeat = atBeat;
            cp.takeGroupId = 0;
            if (!e.mods.isShiftDown()) cp.sharedPatternId.clear();
            for (auto& mn : cp.midiNotes) mn.id = comp.timeline.allocateUid();
            auto& dst = comp.timeline.tracks[static_cast<size_t>(targetIdx)];
            cp.colour = dst.colour;
            st.selectSingleClip(cp.id);
            dst.clips.push_back(std::move(cp));
            comp.markProjectDirty(); comp.repaint();
            comp.showProjectToast("Inserito '" + item.label + "' a b" + juce::String(atBeat + 1.0, 1));
            return true;
        }
        if (item.kind == 1)
        {
            const auto presets = getBuiltInGesturePresets();
            const mimo::data::SavedGestureClip* gest = nullptr;
            if (item.gestureIdx < 0)
            {
                const int pIdx = -item.gestureIdx - 1;
                if (pIdx >= 0 && pIdx < static_cast<int>(presets.size())) gest = &presets[static_cast<size_t>(pIdx)];
            }
            else if (item.gestureIdx < static_cast<int>(comp.timeline.savedGestures.size()))
            {
                gest = &comp.timeline.savedGestures[static_cast<size_t>(item.gestureIdx)];
            }
            if (gest != nullptr)
                TimelineGestureEditor::applyGestureClipToTrack(comp, targetIdx, *gest, atBeat);
            return true;
        }
    }
    return true;
}

bool TimelinePickerDock::handleMouseDrag(MainComponent& comp, const TimelineLayout& lay, TimelineUiState&,
                                         const juce::Point<float>& pt)
{
    if (!pendingDrag && !draggingCatalog)
        return false;

    dragCurPt = pt;
    if (!draggingCatalog && pt.getDistanceFrom(dragStartPt) >= 5.0f)
        draggingCatalog = true;

    if (draggingCatalog)
    {
        dropTrackIdx = -1;
        for (const auto& row : lay.rows)
        {
            if (row.headerRect.contains(pt) || row.laneRect.contains(pt))
            {
                dropTrackIdx = row.trackIdx;
                break;
            }
        }
        const bool overArranger = lay.gridRect.contains(pt) || lay.headerColRect.contains(pt);
        dropValid = dragIsEffect ? (dropTrackIdx >= 0) : overArranger;
        comp.repaint();
    }
    return true;
}

bool TimelinePickerDock::handleMouseUp(MainComponent& comp, const TimelineLayout&, TimelineUiState& st,
                                       const juce::Point<float>&)
{
    if (!pendingDrag && !draggingCatalog)
        return false;

    if (draggingCatalog)
    {
        if (dropValid)
            comp.applyCatalogModuleToTimelineTrack(dropTrackIdx, dragItem, dragIsEffect);
    }
    else if (pendingDrag)
    {
        const int targetIdx = findTargetTrackIdx(comp.timeline, st);
        comp.applyCatalogModuleToTimelineTrack(targetIdx, dragItem, dragIsEffect);
    }

    pendingDrag = false;
    draggingCatalog = false;
    dropTrackIdx = -1;
    dropValid = false;
    comp.repaint();
    return true;
}

bool TimelinePickerDock::handleMouseMove(MainComponent& comp, const TimelineLayout& lay, TimelineUiState& st,
                                         const juce::Point<float>& pt)
{
    if (!st.pickerOpen || !lay.pickerRect.contains(pt))
        return false;
    const auto pg = PickerGeom::build(comp.timeline, comp.instrumentCatalog, comp.effectCatalog,
                                      lay, st, moduleFilter, scrollY);
    for (const auto& item : pg.rows)
    {
        if (item.rect.contains(pt))
        {
            if (item.kind == 3 || item.kind == 4)
                st.hoveredTip = "Trascina su una traccia Timeline (o click = applica alla selezione)";
            else if (item.kind == 1)
                st.hoveredTip = "Click: applica gesto 3D al Playhead sulla traccia selezionata";
            else
                st.hoveredTip = "Click: inserisci copia al Playhead (Shift+Click = Pattern Linked)";
            st.hoveredTipRect = item.rect;
            comp.setMouseCursor(juce::MouseCursor::PointingHandCursor);
            comp.repaint();
            return true;
        }
    }
    comp.setMouseCursor(juce::MouseCursor::NormalCursor);
    return true;
}

bool TimelinePickerDock::handleMouseWheel(MainComponent& comp, const TimelineLayout& lay, TimelineUiState& st,
                                          const juce::Point<float>& pt, const juce::MouseWheelDetails& wheel)
{
    if (!st.pickerOpen || !lay.pickerRect.contains(pt))
        return false;
    const auto pg = PickerGeom::build(comp.timeline, comp.instrumentCatalog, comp.effectCatalog,
                                      lay, st, moduleFilter, scrollY);
    const float maxScroll = std::max(0.0f, pg.totalListH - pg.listRect.getHeight());
    scrollY = juce::jlimit(0.0f, maxScroll, scrollY - wheel.deltaY * 36.0f);
    comp.repaint();
    return true;
}

} // namespace mimo
