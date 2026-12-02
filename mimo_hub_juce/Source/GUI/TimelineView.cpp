#include "TimelineView.h"
#include "TimelineInspectorDock.h"
#include "TimelineMixerDrawer.h"
#include "TimelinePickerDock.h"
#include "MainComponent.h"
#include "MiMOLookAndFeel.h"
#include "StudioUiPrimitives.h"
#include <algorithm>
#include <cmath>

namespace mimo
{

namespace
{
juce::String formatDb(float linearGain)
{
    if (linearGain <= 0.002f) return "-inf dB";
    const float db = 20.0f * std::log10(linearGain);
    return (db >= 0.0f ? "+" : "") + juce::String(db, 1) + " dB";
}

juce::String formatTimecode(double beat, double bpm)
{
    const double sec = (std::max(0.0, beat) / std::max(20.0, bpm)) * 60.0;
    const int mins = static_cast<int>(sec) / 60;
    const int secs = static_cast<int>(sec) % 60;
    return juce::String(mins) + ":" + juce::String(secs).paddedLeft('0', 2);
}

const char* badgeTextForTrackKind(mimo::data::TimelineTrack::Kind k) noexcept
{
    switch (k)
    {
        case mimo::data::TimelineTrack::Kind::MidiInstrument: return "MIDI";
        case mimo::data::TimelineTrack::Kind::AudioMic:       return "MIC";
        case mimo::data::TimelineTrack::Kind::GroupBus:       return "BUS";
        case mimo::data::TimelineTrack::Kind::Master:         return "MST";
        case mimo::data::TimelineTrack::Kind::Hardware:       return "HW";
    }
    return "TRK";
}

juce::Colour familyAccentForTrackKind(mimo::data::TimelineTrack::Kind k, juce::Colour fallback) noexcept
{
    switch (k)
    {
        case mimo::data::TimelineTrack::Kind::MidiInstrument: return MiMOLookAndFeel::familyInstrument;
        case mimo::data::TimelineTrack::Kind::AudioMic:       return MiMOLookAndFeel::familyInput;
        case mimo::data::TimelineTrack::Kind::GroupBus:       return MiMOLookAndFeel::familyMix;
        case mimo::data::TimelineTrack::Kind::Hardware:       return MiMOLookAndFeel::familyTempo;
        case mimo::data::TimelineTrack::Kind::Master:         return MiMOLookAndFeel::familyMix;
    }
    return fallback;
}
} // namespace

TimelineUiState& TimelineView::uiState() noexcept
{
    static TimelineUiState inst;
    return inst;
}

TimelineLayout TimelineView::buildLayout(const MainComponent& comp, const TimelineUiState& st)
{
    TimelineLayout lay;
    const float w = static_cast<float>(comp.getWidth());
    const float h = static_cast<float>(comp.getHeight());
    const float topPad = 10.0f;
    const float sidePad = 16.0f;
    const float dockReserved = 74.0f;

    lay.fullRect = { sidePad, topPad, std::max(480.0f, w - sidePad * 2.0f), std::max(300.0f, h - topPad - dockReserved) };
    lay.topBarRect = { lay.fullRect.getX(), lay.fullRect.getY(), lay.fullRect.getWidth(), 40.0f };
    lay.hintBarRect = { lay.fullRect.getX(), lay.fullRect.getBottom() - 20.0f, lay.fullRect.getWidth(), 20.0f };

    // Zona 1: Toolbar professionale a 5 cluster con adattamento dinamico Base/Pro
    lay.toolbar = TimelineToolbar::buildLayout(comp, lay.topBarRect);

    // Zona 2 & 3: Pannello Basso (Detail Editor | Mixer Orizzontale) e Left Inspector Dock
    const float miniY = lay.topBarRect.getBottom() + 6.0f;
    float bodyTop = miniY + 26.0f + 6.0f;
    float bodyBottom = lay.hintBarRect.getY() - 4.0f;

    const bool showBottomDrawer = st.detailOpen;
    if (showBottomDrawer)
    {
        const bool expandedDetail = st.pianoRollExpanded && st.bottomTab == TimelineBottomTab::Detail;
        const float availH = std::max(210.0f, bodyBottom - bodyTop);
        const float maxDh = expandedDetail ? std::max(260.0f, availH * 0.84f) : std::max(210.0f, availH * 0.72f);
        const float dh = expandedDetail ? maxDh : juce::jlimit(185.0f, maxDh, st.detailHeight);
        lay.bottomPanelRect = { lay.fullRect.getX(), bodyBottom - dh, lay.fullRect.getWidth(), dh };
        lay.detailSplitterRect = { lay.fullRect.getX(), lay.bottomPanelRect.getY() - 7.0f, lay.fullRect.getWidth(), 7.0f };
        lay.bottomTabsRect = { lay.bottomPanelRect.getX(), lay.bottomPanelRect.getY(), lay.bottomPanelRect.getWidth(), 24.0f };
        lay.bottomTabDetailRect = { lay.bottomTabsRect.getX() + 8.0f, lay.bottomTabsRect.getY() + 2.0f, 138.0f, 20.0f };
        lay.bottomTabMixerRect = { lay.bottomTabDetailRect.getRight() + 6.0f, lay.bottomTabsRect.getY() + 2.0f, 158.0f, 20.0f };
        lay.bottomCloseRect = { lay.bottomTabsRect.getRight() - 30.0f, lay.bottomTabsRect.getY() + 2.0f, 24.0f, 20.0f };
        lay.detailRect = { lay.bottomPanelRect.getX(), lay.bottomTabsRect.getBottom(),
                           lay.bottomPanelRect.getWidth(), std::max(80.0f, lay.bottomPanelRect.getBottom() - lay.bottomTabsRect.getBottom()) };
        bodyBottom = lay.detailSplitterRect.getY();
    }

    float contentX = lay.fullRect.getX();
    if (st.inspectorOpen)
    {
        const float iw = juce::jlimit(195.0f, std::min(340.0f, lay.fullRect.getWidth() * 0.34f), st.inspectorWidth);
        lay.inspectorRect = { lay.fullRect.getX(), miniY, iw, std::max(120.0f, bodyBottom - miniY) };
        lay.inspectorSplitterRect = { lay.inspectorRect.getRight(), lay.inspectorRect.getY(), 6.0f, lay.inspectorRect.getHeight() };
        contentX = lay.inspectorSplitterRect.getRight() + 2.0f;
    }

    float contentRight = lay.fullRect.getRight();
    if (st.pickerOpen)
    {
        const float pw = juce::jlimit(195.0f, std::min(340.0f, lay.fullRect.getWidth() * 0.34f), st.pickerWidth);
        lay.pickerRect = { lay.fullRect.getRight() - pw, miniY, pw, std::max(120.0f, bodyBottom - miniY) };
        lay.pickerSplitterRect = { lay.pickerRect.getX() - 6.0f, lay.pickerRect.getY(), 6.0f, lay.pickerRect.getHeight() };
        contentRight = lay.pickerSplitterRect.getX() - 2.0f;
    }

    const float headerW = 252.0f;
    const float scrollW = 10.0f;
    const float gridX = contentX + headerW;
    const float gridW = std::max(140.0f, contentRight - gridX - scrollW - 4.0f);
    lay.minimapRect = { gridX, miniY, gridW, 26.0f };

    const float rulerH = 40.0f;
    lay.rulerRect = { gridX, bodyTop, gridW, rulerH };
    lay.headerColRect = { contentX, bodyTop + rulerH, headerW, std::max(80.0f, bodyBottom - (bodyTop + rulerH)) };
    lay.gridRect = { gridX, lay.headerColRect.getY(), gridW, lay.headerColRect.getHeight() };
    lay.vScrollRect = { lay.gridRect.getRight() + 2.0f, lay.gridRect.getY() + 2.0f, scrollW - 2.0f, lay.gridRect.getHeight() - 4.0f };

    lay.scrollBeat = st.scrollBeat;
    lay.pixelsPerBeat = st.pixelsPerBeat;
    lay.minimapTotalBeats = std::max({ 64.0, comp.timeline.getMaxBeatLength() + 16.0,
                                       st.scrollBeat + lay.gridRect.getWidth() / std::max(4.0, st.pixelsPerBeat) });

    const float vpX1 = lay.minimapBeatToX(st.scrollBeat);
    const float vpX2 = lay.minimapBeatToX(st.scrollBeat + lay.gridRect.getWidth() / std::max(4.0, st.pixelsPerBeat));
    lay.minimapViewportRect = { vpX1, lay.minimapRect.getY() + 2.0f, std::max(14.0f, vpX2 - vpX1), lay.minimapRect.getHeight() - 4.0f };

    // Build visible track rows with collapsible folders
    std::unordered_map<std::string, bool> collapsedGroups;
    for (const auto& t : comp.timeline.tracks)
    {
        if (t.folderCollapsed && t.parentGroupId.isNotEmpty() && t.folderDepth == 0)
            collapsedGroups[t.parentGroupId.toStdString()] = true;
    }

    float curY = lay.gridRect.getY() - st.scrollY;
    const float yStart = curY;
    for (int i = 0; i < static_cast<int>(comp.timeline.tracks.size()); ++i)
    {
        const auto& trk = comp.timeline.tracks[static_cast<size_t>(i)];
        if (trk.folderDepth > 0 && trk.parentGroupId.isNotEmpty() && collapsedGroups[trk.parentGroupId.toStdString()])
            continue;

        const float rowH = juce::jlimit(54.0f, 140.0f, trk.laneHeightPx);
        TimelineLayout::VisibleRow row;
        row.trackIdx = i;
        row.headerRect = { lay.headerColRect.getX(), curY, headerW, rowH };
        row.laneRect = { lay.gridRect.getX(), curY, lay.gridRect.getWidth(), rowH };
        row.resizeBottomRect = { row.headerRect.getX() + 4.0f, row.headerRect.getBottom() - 5.0f, headerW - 8.0f, 6.0f };

        const float indent = static_cast<float>(trk.folderDepth) * 10.0f;
        row.vuMeterRect = { row.headerRect.getRight() - 12.0f, row.headerRect.getY() + 6.0f, 6.0f, rowH - 12.0f };
        const float hx = row.headerRect.getX() + 10.0f + indent;
        const float topBtnY = row.headerRect.getY() + 6.0f;

        if (trk.parentGroupId.isNotEmpty() && trk.folderDepth == 0)
            row.btnFolder = { row.headerRect.getX() + 6.0f, topBtnY + 1.0f, 15.0f, 16.0f };

        row.btnStudioJump = { row.vuMeterRect.getX() - 24.0f, topBtnY, 20.0f, 17.0f };
        row.familyBadgeRect = { row.btnStudioJump.getX() - 36.0f, topBtnY + 1.0f, 32.0f, 15.0f };

        float midX = hx;
        const float midY = topBtnY + 17.5f;
        const float midRight = row.vuMeterRect.getX() - 6.0f;
        if (trk.disconnectedFromMixer)
        {
            row.disconnectedBadgeRect = { midX, midY, std::min(90.0f, std::max(40.0f, midRight - midX)), 14.0f };
            midX = row.disconnectedBadgeRect.getRight() + 4.0f;
        }
        if (rowH >= 64.0f && !trk.fxNodeIds.empty())
        {
            for (size_t fi = 0; fi < trk.fxNodeIds.size() && fi < 3; ++fi)
            {
                const juce::String fxLbl = (fi < trk.fxNodeLabels.size()) ? trk.fxNodeLabels[fi] : trk.fxNodeIds[fi];
                const float pw = juce::jlimit(34.0f, 58.0f, static_cast<float>(fxLbl.length()) * 5.6f + 10.0f);
                if (midX + pw > midRight) break;
                row.fxPillRects.push_back({ trk.fxNodeIds[fi], { midX, midY, pw, 14.0f } });
                midX += pw + 3.0f;
            }
        }

        const float by = row.headerRect.getBottom() - 27.0f;
        row.btnRec     = { hx, by, 21.0f, 20.0f };
        row.btnMute    = { hx + 23.0f, by, 21.0f, 20.0f };
        row.btnSolo    = { hx + 46.0f, by, 21.0f, 20.0f };
        row.btnAuto    = { hx + 69.0f, by, 21.0f, 20.0f };
        row.btnAddAuto = { hx + 92.0f, by, 20.0f, 20.0f };

        const float sliderX = hx + 116.0f;
        const float sliderW = std::max(36.0f, row.vuMeterRect.getX() - 8.0f - sliderX);
        if (comp.timeline.proMode && rowH >= 64.0f)
        {
            row.volSlider = { sliderX, by, sliderW, 10.0f };
            row.panSlider = { sliderX, by + 12.0f, sliderW, 9.0f };
        }
        else
        {
            row.volSlider = { sliderX, by + 4.0f, sliderW, 12.0f };
        }

        curY += rowH + 2.0f;

        if (comp.timeline.showAllAutomation || trk.expandedAutomation)
        {
            for (int lIdx = 0; lIdx < static_cast<int>(trk.automationLanes.size()); ++lIdx)
            {
                const float subH = 44.0f;
                TimelineLayout::VisibleRow::SubLaneGeom sub;
                sub.laneIdx = lIdx;
                sub.headerRect = { lay.headerColRect.getX() + 12.0f + indent, curY, headerW - 16.0f - indent, subH };
                sub.curveRect = { lay.gridRect.getX(), curY, lay.gridRect.getWidth(), subH };
                sub.btnBypass = { sub.headerRect.getRight() - 26.0f, curY + 11.0f, 22.0f, 20.0f };
                sub.btnSimplify = { sub.btnBypass.getX() - 24.0f, curY + 11.0f, 21.0f, 20.0f };
                row.autoLanes.push_back(sub);
                curY += subH + 2.0f;
            }
        }

        lay.rows.push_back(std::move(row));
    }
    lay.totalContentHeight = std::max(0.0f, curY - yStart);

    // Empty state CTA boxes centered in grid
    const auto gCenter = lay.gridRect.getCentre();
    lay.emptyBtnMidi     = { gCenter.x - 148.0f, gCenter.y + 18.0f, 140.0f, 32.0f };
    lay.emptyBtnImport   = { gCenter.x + 8.0f,   gCenter.y + 18.0f, 140.0f, 32.0f };
    lay.emptyBtnGoStudio = { gCenter.x - 84.0f,  gCenter.y + 18.0f, 168.0f, 34.0f };

    return lay;
}

void TimelineView::paint(juce::Graphics& g, MainComponent& comp)
{
    auto& st = uiState();
    const auto trSnap = comp.audioEngine.getGlobalTransport().getSnapshot();

    // Auto-scroll continuo se "Follow" attivo durante riproduzione
    if (st.followPlayhead && trSnap.playing && st.dragKind == TimelineUiState::DragKind::None)
    {
        const double curBeat = comp.audioEngine.getGlobalTransport().getContinuousBeatPos();
        const float inspOff = st.inspectorOpen ? (st.inspectorWidth + 8.0f) : 0.0f;
        const float gridW = std::max(200.0f, static_cast<float>(comp.getWidth()) - 294.0f - inspOff);
        const double visBeats = static_cast<double>(gridW) / std::max(4.0, st.pixelsPerBeat);
        if (curBeat > st.scrollBeat + visBeats * 0.85 || curBeat < st.scrollBeat)
            st.scrollBeat = std::max(0.0, curBeat - visBeats * 0.15);
    }

    const auto lay = buildLayout(comp, st);
    const bool dark = MiMOLookAndFeel::isDarkMode;

    // 1. Toolbar Professionale a 5 Cluster
    TimelineToolbar::paint(g, comp, lay, st);

    // 2. Overview Minimap Navigabile (Ableton / Bitwig style)
    {
        const juce::Rectangle<float> miniCorner(lay.headerColRect.getX(), lay.minimapRect.getY(),
                                                std::max(80.0f, lay.headerColRect.getWidth() - 6.0f), lay.minimapRect.getHeight());
        ui::drawRecessedRail(g, miniCorner, 8.0f);
        g.setColour(MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font(10.5f, juce::Font::bold));
        g.drawText("PANORAMICA CANZONE", miniCorner.reduced(10.0f, 0.0f).toNearestInt(), juce::Justification::centredLeft, false);

        ui::drawRecessedRail(g, lay.minimapRect, 8.0f);
        juce::Graphics::ScopedSaveState gs(g);
        g.reduceClipRegion(lay.minimapRect.reduced(1.5f).toNearestInt());

        for (const auto& sec : comp.timeline.sections)
        {
            const float x1 = lay.minimapBeatToX(sec.startBeat);
            const float x2 = lay.minimapBeatToX(sec.startBeat + sec.lengthBeats);
            g.setColour(sec.colour.withAlpha(0.18f));
            g.fillRect(x1, lay.minimapRect.getY() + 1.0f, std::max(2.0f, x2 - x1), 4.0f);
        }

        const int numTrks = std::max(1, static_cast<int>(comp.timeline.tracks.size()));
        const float laneH = std::max(2.0f, (lay.minimapRect.getHeight() - 8.0f) / static_cast<float>(numTrks));
        for (int ti = 0; ti < static_cast<int>(comp.timeline.tracks.size()); ++ti)
        {
            const auto& trk = comp.timeline.tracks[static_cast<size_t>(ti)];
            const float ty = lay.minimapRect.getY() + 6.0f + static_cast<float>(ti) * laneH;
            for (const auto& c : trk.clips)
            {
                if (c.takeGroupId > 0 && !c.isActiveCompTake) continue;
                const float x1 = lay.minimapBeatToX(c.startBeat);
                const float x2 = lay.minimapBeatToX(c.startBeat + c.lengthBeats);
                g.setColour(c.colour.withAlpha(c.muted ? 0.25f : 0.85f));
                g.fillRoundedRectangle(x1, ty, std::max(2.5f, x2 - x1), std::max(1.8f, laneH - 1.0f), 1.0f);
            }
        }

        const float phMiniX = lay.minimapBeatToX(comp.audioEngine.getGlobalTransport().getContinuousBeatPos());
        g.setColour(MiMOLookAndFeel::crayonCherry);
        g.drawLine(phMiniX, lay.minimapRect.getY(), phMiniX, lay.minimapRect.getBottom(), 1.6f);

        g.setColour((dark ? juce::Colours::white : MiMOLookAndFeel::fountainInk).withAlpha(0.16f));
        g.fillRoundedRectangle(lay.minimapViewportRect, 4.0f);
        g.setColour(MiMOLookAndFeel::crayonCyan.withAlpha(0.9f));
        g.drawRoundedRectangle(lay.minimapViewportRect, 4.0f, 1.4f);
    }

    // 3. Cornice Arranger principale (solo area header + griglia + scroll, mai dietro al Picker destro)
    const juce::Rectangle<float> arrFrame(lay.headerColRect.getX(), lay.rulerRect.getY(),
                                          std::max(120.0f, lay.vScrollRect.getRight() - lay.headerColRect.getX() + 4.0f),
                                          lay.gridRect.getBottom() - lay.rulerRect.getY());
    ui::drawStudioPanel(g, arrFrame, 12.0f, MiMOLookAndFeel::crayonOchre, 0.02f);

    // Header Corner Box ("TRACCE")
    {
        const juce::Rectangle<float> corner(lay.headerColRect.getX(), lay.rulerRect.getY(),
                                            lay.headerColRect.getWidth(), lay.rulerRect.getHeight());
        g.setColour(MiMOLookAndFeel::paperBg.withAlpha(0.65f));
        g.fillRoundedRectangle(corner, 6.0f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(11.6f, juce::Font::bold));
        g.drawText("TRACCE (" + juce::String(static_cast<int>(comp.timeline.tracks.size())) + ")",
                   corner.reduced(10.0f, 0.0f).withWidth(110.0f).toNearestInt(), juce::Justification::centredLeft, true);
        g.setColour(MiMOLookAndFeel::fountainInk.withAlpha(0.84f));
        g.setFont(juce::Font(10.0f, juce::Font::bold));
        g.drawText(juce::String(trSnap.bpm, 0) + " BPM | " + juce::String(trSnap.timeSigNum) + "/" + juce::String(trSnap.timeSigDen),
                   corner.reduced(10.0f, 0.0f).removeFromRight(115.0f).toNearestInt(), juce::Justification::centredRight, true);
    }

    // 4. Top Ruler: Sections + Loop A-B + Bars + Timecode
    {
        juce::Graphics::ScopedSaveState gs(g);
        g.reduceClipRegion(lay.rulerRect.toNearestInt());

        const int bpb = std::max(1, trSnap.timeSigNum);
        const double startBeatVis = std::max(0.0, lay.scrollBeat);
        const double endBeatVis = lay.xToBeat(lay.rulerRect.getRight()) + bpb;

        if (trSnap.loopEnabled)
        {
            const float lx1 = lay.beatToX(static_cast<double>(trSnap.loopStartBar - 1) * bpb);
            const float lx2 = lay.beatToX(static_cast<double>(trSnap.loopEndBar - 1) * bpb);
            const juce::Rectangle<float> loopBand(lx1, lay.rulerRect.getY() + 2.0f, std::max(8.0f, lx2 - lx1), 16.0f);
            g.setColour(MiMOLookAndFeel::crayonSage.withAlpha(0.32f));
            g.fillRoundedRectangle(loopBand, 4.0f);
            g.setColour(MiMOLookAndFeel::crayonSage);
            g.drawRoundedRectangle(loopBand, 4.0f, 1.3f);
            g.fillRoundedRectangle(lx1 - 2.0f, loopBand.getY(), 5.0f, loopBand.getHeight(), 2.0f);
            g.fillRoundedRectangle(lx2 - 3.0f, loopBand.getY(), 5.0f, loopBand.getHeight(), 2.0f);
        }

        for (const auto& sec : comp.timeline.sections)
        {
            const float sx1 = lay.beatToX(sec.startBeat);
            const float sx2 = lay.beatToX(sec.startBeat + sec.lengthBeats);
            if (sx2 < lay.rulerRect.getX() || sx1 > lay.rulerRect.getRight())
                continue;
            const juce::Rectangle<float> sr(sx1 + 1.0f, lay.rulerRect.getY() + 2.0f, std::max(12.0f, sx2 - sx1 - 2.0f), 15.0f);
            g.setColour(sec.colour.withAlpha(0.28f));
            g.fillRoundedRectangle(sr, 4.0f);
            g.setColour(sec.colour.withAlpha(0.85f));
            g.drawRoundedRectangle(sr, 4.0f, 1.0f);
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(10.0f, juce::Font::bold));
            g.drawText(sec.name, sr.reduced(5.0f, 0.0f).toNearestInt(), juce::Justification::centredLeft, true);
        }

        const int firstBar = std::max(1, static_cast<int>(std::floor(startBeatVis / bpb)) + 1);
        const int lastBar = static_cast<int>(std::ceil(endBeatVis / bpb)) + 1;
        const int labelEvery = (lay.pixelsPerBeat < 14.0) ? 2 : 1;
        for (int bar = firstBar; bar <= lastBar; ++bar)
        {
            const double bStart = static_cast<double>(bar - 1) * bpb;
            const float bx = lay.beatToX(bStart);
            g.setColour(MiMOLookAndFeel::borderSubtle);
            g.drawLine(bx, lay.rulerRect.getY() + 19.0f, bx, lay.rulerRect.getBottom(), 1.1f);

            if ((bar - 1) % labelEvery == 0)
            {
                g.setColour(MiMOLookAndFeel::fountainInk);
                g.setFont(juce::Font(10.5f, juce::Font::bold));
                g.drawText(juce::String(bar), static_cast<int>(bx + 4.0f), static_cast<int>(lay.rulerRect.getY() + 18.0f),
                           28, 12, juce::Justification::centredLeft, false);

                if (lay.pixelsPerBeat >= 22.0)
                {
                    g.setColour(MiMOLookAndFeel::inkMuted);
                    g.setFont(juce::Font(9.4f, juce::Font::plain));
                    g.drawText(formatTimecode(bStart, trSnap.bpm), static_cast<int>(bx + 4.0f),
                               static_cast<int>(lay.rulerRect.getBottom() - 12.0f), 38, 12, juce::Justification::centredLeft, false);
                }
            }
        }

        const float phX = lay.beatToX(comp.audioEngine.getGlobalTransport().getContinuousBeatPos());
        if (phX >= lay.rulerRect.getX() - 8.0f && phX <= lay.rulerRect.getRight() + 8.0f)
        {
            juce::Path tri;
            tri.addTriangle(phX - 6.0f, lay.rulerRect.getY() + 18.0f,
                            phX + 6.0f, lay.rulerRect.getY() + 18.0f,
                            phX, lay.rulerRect.getBottom());
            g.setColour(MiMOLookAndFeel::crayonCherry);
            g.fillPath(tri);
        }
    }

    // 5. Left Track Headers (Famiglia V4 + VU Live + R/M/S/A/+ + Studio Jump + Vol dB / Pan + Resize)
    {
        juce::Graphics::ScopedSaveState gs(g);
        g.reduceClipRegion(lay.headerColRect.toNearestInt());

        for (const auto& row : lay.rows)
        {
            const auto& trk = comp.timeline.tracks[static_cast<size_t>(row.trackIdx)];
            const bool isSel = (st.selectedTrackId == trk.id || comp.selectedNodeId == trk.nodeId);
            const juce::Colour famCol = familyAccentForTrackKind(trk.kind, trk.colour);

            g.setColour(isSel ? trk.colour.withAlpha(dark ? 0.18f : 0.14f) : MiMOLookAndFeel::paperCard.withAlpha(0.92f));
            g.fillRoundedRectangle(row.headerRect.reduced(3.0f, 1.0f), 8.0f);
            g.setColour(isSel ? trk.colour : MiMOLookAndFeel::borderSubtle.withAlpha(0.75f));
            g.drawRoundedRectangle(row.headerRect.reduced(3.0f, 1.0f), 8.0f, isSel ? 1.4f : 0.9f);

            const float indent = static_cast<float>(trk.folderDepth) * 10.0f;
            g.setColour(trk.colour);
            g.fillRoundedRectangle(row.headerRect.getX() + 4.0f + indent, row.headerRect.getY() + 6.0f,
                                   4.5f, row.headerRect.getHeight() - 12.0f, 2.2f);

            // Live VU Meter per Traccia (legge peakLevel dal nodo Studio corrispondente)
            float livePeak = 0.0f;
            for (const auto& sn : comp.nodes)
                if (sn.id == trk.nodeId) { livePeak = sn.isBypassed || trk.mute ? 0.0f : juce::jlimit(0.0f, 1.0f, sn.peakLevel); break; }
            g.setColour(MiMOLookAndFeel::paperBg.withAlpha(0.85f));
            g.fillRoundedRectangle(row.vuMeterRect, 3.0f);
            if (livePeak > 0.01f)
            {
                const float fillH = row.vuMeterRect.getHeight() * livePeak;
                const juce::Colour vuCol = livePeak > 0.88f ? MiMOLookAndFeel::alarmRed
                                                            : (livePeak > 0.65f ? MiMOLookAndFeel::crayonOchre : MiMOLookAndFeel::crayonSage);
                g.setColour(vuCol);
                g.fillRoundedRectangle(row.vuMeterRect.getX(), row.vuMeterRect.getBottom() - fillH,
                                       row.vuMeterRect.getWidth(), fillH, 2.5f);
            }

            // Badge Canale / Famiglia V4 + Pulsante Salta a Studio (->)
            const juce::String chBadgeTxt = (trk.mixerChannelIndex >= 0)
                                                ? ("CH" + juce::String(trk.mixerChannelIndex + 1))
                                                : badgeTextForTrackKind(trk.kind);
            g.setColour(famCol.withAlpha(dark ? 0.28f : 0.22f));
            g.fillRoundedRectangle(row.familyBadgeRect, 4.0f);
            g.setColour(dark ? famCol.brighter(0.28f) : famCol.darker(0.38f));
            g.setFont(juce::Font(9.2f, juce::Font::bold));
            g.drawText(chBadgeTxt, row.familyBadgeRect.toNearestInt(), juce::Justification::centred);

            g.setColour(row.btnStudioJump.contains(st.lastMousePos) ? MiMOLookAndFeel::crayonCyan.withAlpha(0.28f) : MiMOLookAndFeel::paperBg.withAlpha(0.82f));
            g.fillRoundedRectangle(row.btnStudioJump, 4.0f);
            g.setColour(MiMOLookAndFeel::fountainInk.withAlpha(0.86f));
            g.setFont(juce::Font(9.8f, juce::Font::bold));
            g.drawText("->", row.btnStudioJump.toNearestInt(), juce::Justification::centred);

            // Badge Scollegata dal Mixer + Pillole Catena FX
            if (!row.disconnectedBadgeRect.isEmpty())
            {
                const bool hovDisc = row.disconnectedBadgeRect.contains(st.lastMousePos);
                g.setColour(MiMOLookAndFeel::crayonOchre.withAlpha(hovDisc ? 0.36f : 0.26f));
                g.fillRoundedRectangle(row.disconnectedBadgeRect, 4.0f);
                g.setColour(MiMOLookAndFeel::crayonOchre);
                g.drawRoundedRectangle(row.disconnectedBadgeRect, 4.0f, 0.9f);
                g.setColour(MiMOLookAndFeel::fountainInk);
                g.setFont(juce::Font(9.2f, juce::Font::bold));
                g.drawText("! Scollegata", row.disconnectedBadgeRect.toNearestInt(), juce::Justification::centred, true);
            }
            for (size_t fi = 0; fi < row.fxPillRects.size(); ++fi)
            {
                const auto& pr = row.fxPillRects[fi].second;
                const bool hovFx = pr.contains(st.lastMousePos);
                const juce::String lbl = (fi < trk.fxNodeLabels.size()) ? trk.fxNodeLabels[fi] : row.fxPillRects[fi].first;
                g.setColour(MiMOLookAndFeel::familyEffect.withAlpha(hovFx ? 0.36f : 0.26f));
                g.fillRoundedRectangle(pr, 4.0f);
                g.setColour(MiMOLookAndFeel::familyEffect.withAlpha(0.82f));
                g.drawRoundedRectangle(pr, 4.0f, 0.85f);
                g.setColour(MiMOLookAndFeel::fountainInk);
                g.setFont(juce::Font(9.2f, juce::Font::bold));
                g.drawText(lbl, pr.reduced(3.0f, 0.0f).toNearestInt(), juce::Justification::centred, true);
            }
            if (row.disconnectedBadgeRect.isEmpty() && row.fxPillRects.empty() && !trk.inputSources.empty() && row.headerRect.getHeight() >= 68.0f)
            {
                juce::String srcJoin;
                for (size_t si = 0; si < trk.inputSources.size(); ++si)
                    srcJoin += (si > 0 ? " · " : "") + trk.inputSources[si];
                g.setColour(MiMOLookAndFeel::inkMuted);
                g.setFont(juce::Font(9.3f, juce::Font::plain));
                g.drawText(srcJoin, static_cast<int>(row.headerRect.getX() + 12.0f + indent),
                           static_cast<int>(row.headerRect.getY() + 23.0f), static_cast<int>(row.vuMeterRect.getX() - row.headerRect.getX() - 20.0f),
                           14, juce::Justification::centredLeft, true);
            }

            // Titolo traccia
            g.setColour(trk.mute ? MiMOLookAndFeel::inkMuted : MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(11.8f, juce::Font::bold));
            const float nameX = row.headerRect.getX() + 12.0f + indent + (row.btnFolder.isEmpty() ? 0.0f : 15.0f);
            const float nameW = std::max(24.0f, row.familyBadgeRect.getX() - nameX - 4.0f);
            g.drawText(trk.name, static_cast<int>(nameX), static_cast<int>(row.headerRect.getY() + 5.0f),
                       static_cast<int>(nameW), 19, juce::Justification::centredLeft, true);

            if (!row.btnFolder.isEmpty())
            {
                g.setColour(MiMOLookAndFeel::fountainInk.withAlpha(0.86f));
                g.setFont(juce::Font(10.5f, juce::Font::bold));
                g.drawText(trk.folderCollapsed ? ">" : "v", row.btnFolder.toNearestInt(), juce::Justification::centred);
            }

            auto drawMiniBtn = [&](const juce::Rectangle<float>& r, const char* txt, bool on, juce::Colour col)
            {
                g.setColour(on ? col : MiMOLookAndFeel::paperBg.withAlpha(0.82f));
                g.fillRoundedRectangle(r, 4.5f);
                g.setColour(on ? col.darker(0.2f) : MiMOLookAndFeel::borderSubtle);
                g.drawRoundedRectangle(r, 4.5f, 1.0f);
                g.setColour(on ? ui::contrastTextOn(col) : MiMOLookAndFeel::fountainInk.withAlpha(0.84f));
                g.setFont(juce::Font(9.8f, juce::Font::bold));
                g.drawText(txt, r.toNearestInt(), juce::Justification::centred, false);
            };
            drawMiniBtn(row.btnRec,     "R", trk.recordArmed, MiMOLookAndFeel::crayonCherry);
            drawMiniBtn(row.btnMute,    "M", trk.mute, MiMOLookAndFeel::crayonOchre);
            drawMiniBtn(row.btnSolo,    "S", trk.solo, MiMOLookAndFeel::crayonSage);
            drawMiniBtn(row.btnAuto,    "A", trk.expandedAutomation, MiMOLookAndFeel::crayonCyan);
            drawMiniBtn(row.btnAddAuto, "+", false, MiMOLookAndFeel::crayonCyan);

            // Slider Volume + etichetta dB (fill attenuato + accent bar per contrasto >=4.5:1)
            g.setColour(MiMOLookAndFeel::paperBg.withAlpha(0.90f));
            g.fillRoundedRectangle(row.volSlider, 4.0f);
            const float normVol = juce::jlimit(0.0f, 1.0f, trk.volume / 1.5f);
            const float volFillW = row.volSlider.getWidth() * normVol;
            g.setColour(trk.colour.withAlpha(0.34f));
            g.fillRoundedRectangle(row.volSlider.withWidth(volFillW), 4.0f);
            g.setColour(trk.colour);
            g.fillRect(row.volSlider.getX() + 1.0f, row.volSlider.getBottom() - 2.0f, std::max(0.0f, volFillW - 2.0f), 2.0f);
            g.setColour(MiMOLookAndFeel::borderSubtle);
            g.drawRoundedRectangle(row.volSlider, 4.0f, 0.8f);
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(9.2f, juce::Font::bold));
            g.drawText(formatDb(trk.volume), row.volSlider.toNearestInt(), juce::Justification::centred, false);

            // Slider Pan (L/C/R in Pro Mode)
            if (!row.panSlider.isEmpty())
            {
                g.setColour(MiMOLookAndFeel::paperBg.withAlpha(0.8f));
                g.fillRoundedRectangle(row.panSlider, 3.5f);
                const float cx = row.panSlider.getCentreX();
                const float pxKnob = row.panSlider.getX() + (trk.pan * 0.5f + 0.5f) * row.panSlider.getWidth();
                g.setColour(MiMOLookAndFeel::crayonCyan.withAlpha(0.65f));
                g.fillRect(std::min(cx, pxKnob), row.panSlider.getY() + 1.0f, std::max(2.0f, std::abs(pxKnob - cx)), row.panSlider.getHeight() - 2.0f);
                g.setColour(MiMOLookAndFeel::borderSubtle);
                g.drawRoundedRectangle(row.panSlider, 3.5f, 0.7f);
            }

            // Sottile maniglia di ridimensionamento altezza traccia
            g.setColour(MiMOLookAndFeel::borderSubtle.withAlpha(row.resizeBottomRect.contains(st.lastMousePos) ? 0.9f : 0.3f));
            g.drawLine(row.headerRect.getX() + 18.0f, row.headerRect.getBottom() - 1.5f,
                       row.headerRect.getRight() - 18.0f, row.headerRect.getBottom() - 1.5f, 1.2f);

            // Sub-lane headers Automazione
            for (const auto& sub : row.autoLanes)
            {
                const auto& lane = trk.automationLanes[static_cast<size_t>(sub.laneIdx)];
                g.setColour(lane.colour.withAlpha(0.10f));
                g.fillRoundedRectangle(sub.headerRect, 6.0f);
                g.setColour(lane.colour.withAlpha(0.6f));
                g.drawRoundedRectangle(sub.headerRect, 6.0f, 0.9f);
                g.setColour(lane.bypassed ? MiMOLookAndFeel::inkMuted : MiMOLookAndFeel::fountainInk);
                g.setFont(juce::Font(10.4f, juce::Font::bold));
                g.drawText(lane.label, sub.headerRect.reduced(6.0f, 0.0f).withTrimmedRight(58).toNearestInt(),
                           juce::Justification::centredLeft, true);

                const bool hovSimp = sub.btnSimplify.contains(st.lastMousePos);
                g.setColour(hovSimp ? MiMOLookAndFeel::crayonCyan.withAlpha(0.28f) : MiMOLookAndFeel::paperBg.withAlpha(0.75f));
                g.fillRoundedRectangle(sub.btnSimplify, 4.0f);
                g.setColour(MiMOLookAndFeel::borderSubtle);
                g.drawRoundedRectangle(sub.btnSimplify, 4.0f, 0.9f);
                g.setColour(MiMOLookAndFeel::fountainInk);
                g.setFont(juce::Font(11.0f, juce::Font::bold));
                g.drawText("~", sub.btnSimplify.toNearestInt(), juce::Justification::centred);

                g.setColour(lane.bypassed ? MiMOLookAndFeel::inkMuted.withAlpha(0.25f) : lane.colour);
                g.fillRoundedRectangle(sub.btnBypass, 4.0f);
                g.setColour(ui::contrastTextOn(lane.bypassed ? MiMOLookAndFeel::paperCard : lane.colour));
                g.setFont(juce::Font(9.2f, juce::Font::bold));
                g.drawText(lane.bypassed ? "OFF" : "ON", sub.btnBypass.toNearestInt(), juce::Justification::centred);
            }
        }
    }

    // 6. Grid, Clips, Crossfades, Automation Curves & Scrollbar
    paintTracksAndClips(g, comp, lay, st);
    ui::drawScrollbarThumb(g, lay.vScrollRect, st.scrollY, lay.totalContentHeight, lay.gridRect.getHeight());

    // 7. Left Track Inspector Dock (I) & Right Picker Dock (P)
    if (st.inspectorOpen && !lay.inspectorRect.isEmpty())
    {
        TimelineInspectorDock::paint(g, comp, lay, st);
        g.setColour(MiMOLookAndFeel::borderSubtle.withAlpha(lay.inspectorSplitterRect.contains(st.lastMousePos) ? 0.95f : 0.42f));
        g.fillRoundedRectangle(lay.inspectorSplitterRect.getCentreX() - 1.5f, lay.inspectorSplitterRect.getCentreY() - 24.0f, 3.0f, 48.0f, 1.5f);
    }
    if (st.pickerOpen && !lay.pickerRect.isEmpty())
    {
        TimelinePickerDock::paint(g, comp, lay, st);
        g.setColour(MiMOLookAndFeel::borderSubtle.withAlpha(lay.pickerSplitterRect.contains(st.lastMousePos) ? 0.95f : 0.42f));
        g.fillRoundedRectangle(lay.pickerSplitterRect.getCentreX() - 1.5f, lay.pickerSplitterRect.getCentreY() - 24.0f, 3.0f, 48.0f, 1.5f);
    }

    // 8. Splitter + Collapsible Bottom Drawer (Detail Editor [E] | Mixer Orizzontale [M])
    if (st.detailOpen && !lay.bottomPanelRect.isEmpty())
    {
        g.setColour(MiMOLookAndFeel::borderSubtle.withAlpha(lay.detailSplitterRect.contains(st.lastMousePos) ? 0.95f : 0.45f));
        g.fillRoundedRectangle(lay.detailSplitterRect.getCentreX() - 28.0f, lay.detailSplitterRect.getCentreY() - 1.5f, 56.0f, 3.0f, 1.5f);

        ui::drawStudioPanel(g, lay.bottomPanelRect, 11.0f, MiMOLookAndFeel::familyMix, 0.03f);
        g.setColour(MiMOLookAndFeel::paperCard.withAlpha(0.75f));
        g.fillRect(lay.bottomTabsRect.toNearestInt());
        g.setColour(MiMOLookAndFeel::borderSubtle.withAlpha(0.6f));
        g.drawHorizontalLine(juce::roundToInt(lay.bottomTabsRect.getBottom()), lay.bottomTabsRect.getX(), lay.bottomTabsRect.getRight());

        auto drawBottomTab = [&](const juce::Rectangle<float>& r, const juce::String& lbl, bool active, juce::Colour acc)
        {
            const bool hov = r.contains(st.lastMousePos);
            g.setColour(active ? acc.withAlpha(dark ? 0.28f : 0.20f) : (hov ? MiMOLookAndFeel::paperCard.brighter(0.08f) : MiMOLookAndFeel::paperCard));
            g.fillRoundedRectangle(r, 5.0f);
            g.setColour(active ? acc : MiMOLookAndFeel::borderSubtle);
            g.drawRoundedRectangle(r, 5.0f, active ? 1.4f : 0.9f);
            g.setColour(active ? MiMOLookAndFeel::fountainInk : MiMOLookAndFeel::fountainInk.withAlpha(0.84f));
            g.setFont(juce::Font(10.8f, active ? juce::Font::bold : juce::Font::plain));
            g.drawText(lbl, r.toNearestInt(), juce::Justification::centred, false);
        };
        drawBottomTab(lay.bottomTabDetailRect, "Detail Editor (E)", st.bottomTab == TimelineBottomTab::Detail, MiMOLookAndFeel::crayonCyan);
        drawBottomTab(lay.bottomTabMixerRect,  "Mixer Orizzontale (M)", st.bottomTab == TimelineBottomTab::Mixer, MiMOLookAndFeel::familyMix);
        drawBottomTab(lay.bottomCloseRect, "X", false, MiMOLookAndFeel::crayonCherry);

        if (st.bottomTab == TimelineBottomTab::Mixer)
        {
            TimelineMixerDrawer::paint(g, comp, lay, st);
        }
        else
        {
            paintDetailEditor(g, comp, lay, st);
        }
    }

    // 9. Hint Bar contestuale + Drag-and-Drop Overlay Moduli + Live Drag HUD / Tooltip
    TimelineToolbar::paintHintBar(g, comp, lay, st);
    TimelinePickerDock::paintDragOverlay(g, comp, lay, st);

    if (st.dragKind != TimelineUiState::DragKind::None && st.dragValueHudText.isNotEmpty())
        ui::drawFloatingTooltip(g, { st.dragValueHudPos.x - 10.0f, st.dragValueHudPos.y - 10.0f, 20.0f, 20.0f },
                                st.dragValueHudText, comp.getWidth());
    else if (st.hoveredTip.isNotEmpty() && !st.hoveredTipRect.isEmpty())
        ui::drawFloatingTooltip(g, st.hoveredTipRect, st.hoveredTip, comp.getWidth());
}

void TimelineView::syncGroupFolders(MainComponent& comp)
{
    comp.syncTimelineTracksWithStudio();
    for (auto& t : comp.timeline.tracks)
    {
        if (t.parentGroupId.isNotEmpty())
        {
            for (const auto& grp : comp.groups)
            {
                if (grp.id == t.parentGroupId)
                {
                    t.folderCollapsed = grp.isCollapsed;
                    break;
                }
            }
        }
    }
    comp.repaint();
}

void TimelineView::loadLayoutPreferences(MainComponent& comp)
{
    const auto f = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                       .getChildFile("MiMOHub").getChildFile("timeline_layout.json");
    if (!f.existsAsFile())
        return;

    const auto parsed = juce::JSON::parse(f);
    if (!parsed.isObject())
        return;

    auto* obj = parsed.getDynamicObject();
    auto& st = uiState();
    auto getBool = [&](const char* k, bool& dst) { if (obj->hasProperty(k)) dst = static_cast<bool>(obj->getProperty(k)); };
    auto getFloat = [&](const char* k, float& dst, float lo, float hi) {
        if (obj->hasProperty(k)) dst = juce::jlimit(lo, hi, static_cast<float>(static_cast<double>(obj->getProperty(k))));
    };
    auto getDouble = [&](const char* k, double& dst) {
        if (obj->hasProperty(k)) dst = static_cast<double>(obj->getProperty(k));
    };

    getBool("inspectorOpen", st.inspectorOpen);
    getFloat("inspectorWidth", st.inspectorWidth, 195.0f, 340.0f);
    getBool("pickerOpen", st.pickerOpen);
    getFloat("pickerWidth", st.pickerWidth, 190.0f, 340.0f);
    if (obj->hasProperty("pickerTab")) st.pickerTab = juce::jlimit(0, 3, static_cast<int>(obj->getProperty("pickerTab")));
    getBool("detailOpen", st.detailOpen);
    getFloat("detailHeight", st.detailHeight, 185.0f, 680.0f);
    getBool("pianoRollExpanded", st.pianoRollExpanded);
    if (obj->hasProperty("pianoRollVisibleSemis"))
        st.pianoRollVisibleSemis = juce::jlimit(10, 48, static_cast<int>(obj->getProperty("pianoRollVisibleSemis")));
    if (obj->hasProperty("bottomTab"))
        st.bottomTab = (static_cast<int>(obj->getProperty("bottomTab")) == 1) ? TimelineBottomTab::Mixer : TimelineBottomTab::Detail;
    getBool("followPlayhead", st.followPlayhead);
    getBool("ghostNotesEnabled", st.ghostNotesEnabled);
    getBool("scaleFoldEnabled", st.scaleFoldEnabled);
    getDouble("pianoRollSnapBeats", st.pianoRollSnapBeats);
    getBool("proMode", comp.timeline.proMode);
    getBool("snapEnabled", comp.timeline.snapEnabled);
    getDouble("snapBeats", comp.timeline.snapBeats);
    getBool("ghostHandsEnabled", comp.timeline.ghostHandsEnabled);
}

void TimelineView::saveLayoutPreferences(const MainComponent& comp)
{
    const auto dir = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("MiMOHub");
    if (!dir.exists())
        dir.createDirectory();

    const auto& st = uiState();
    auto* obj = new juce::DynamicObject();
    obj->setProperty("inspectorOpen", st.inspectorOpen);
    obj->setProperty("inspectorWidth", st.inspectorWidth);
    obj->setProperty("pickerOpen", st.pickerOpen);
    obj->setProperty("pickerWidth", st.pickerWidth);
    obj->setProperty("pickerTab", st.pickerTab);
    obj->setProperty("detailOpen", st.detailOpen);
    obj->setProperty("detailHeight", st.detailHeight);
    obj->setProperty("pianoRollExpanded", st.pianoRollExpanded);
    obj->setProperty("pianoRollVisibleSemis", st.pianoRollVisibleSemis);
    obj->setProperty("bottomTab", static_cast<int>(st.bottomTab));
    obj->setProperty("followPlayhead", st.followPlayhead);
    obj->setProperty("ghostNotesEnabled", st.ghostNotesEnabled);
    obj->setProperty("scaleFoldEnabled", st.scaleFoldEnabled);
    obj->setProperty("pianoRollSnapBeats", st.pianoRollSnapBeats);
    obj->setProperty("proMode", comp.timeline.proMode);
    obj->setProperty("snapEnabled", comp.timeline.snapEnabled);
    obj->setProperty("snapBeats", comp.timeline.snapBeats);
    obj->setProperty("ghostHandsEnabled", comp.timeline.ghostHandsEnabled);

    dir.getChildFile("timeline_layout.json").replaceWithText(juce::JSON::toString(juce::var(obj), true));
}

} // namespace mimo
