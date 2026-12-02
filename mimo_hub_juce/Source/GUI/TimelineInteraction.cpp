#include "TimelineView.h"
#include "TimelineInspectorDock.h"
#include "TimelineMixerDrawer.h"
#include "TimelineGestureEditor.h"
#include "TimelinePickerDock.h"
#include "MainComponent.h"
#include "MiMOLookAndFeel.h"
#include "../Audio/SampleBufferCache.h"
#include <algorithm>
#include <cmath>

namespace mimo
{

namespace
{
std::pair<int, int> findClipById(mimo::data::TimelineProject& proj, const juce::String& clipId)
{
    for (int t = 0; t < static_cast<int>(proj.tracks.size()); ++t)
    {
        const auto& clips = proj.tracks[static_cast<size_t>(t)].clips;
        for (int c = 0; c < static_cast<int>(clips.size()); ++c)
            if (clips[static_cast<size_t>(c)].id == clipId)
                return { t, c };
    }
    return { -1, -1 };
}

juce::Rectangle<float> computeClipRect(const TimelineLayout& lay,
                                       const TimelineLayout::VisibleRow& row,
                                       const mimo::data::TimelineClip& clip)
{
    const float x1 = lay.beatToX(clip.startBeat);
    const float x2 = lay.beatToX(clip.startBeat + clip.lengthBeats);
    const bool isInactiveTake = (clip.takeGroupId > 0 && !clip.isActiveCompTake);
    const float topOff = isInactiveTake ? (row.laneRect.getHeight() * 0.56f) : 4.0f;
    const float h = isInactiveTake ? (row.laneRect.getHeight() * 0.38f) : (row.laneRect.getHeight() - 8.0f);
    return { x1, row.laneRect.getY() + topOff, std::max(10.0f, x2 - x1), h };
}

float computeAudioGainLineY(const juce::Rectangle<float>& cr, float gain) noexcept
{
    const float headH = std::min(17.0f, cr.getHeight() * 0.42f);
    const float bodyTop = cr.getY() + headH + 1.0f;
    const float bodyH = std::max(6.0f, cr.getBottom() - bodyTop - 3.0f);
    const float normG = juce::jlimit(0.05f, 1.0f, gain / 2.0f);
    return (bodyTop + bodyH) - normG * (bodyH - 4.0f) - 2.0f;
}

juce::String formatDbHud(float gain)
{
    if (gain <= 0.002f) return "-inf dB";
    const float db = 20.0f * std::log10(gain);
    return (db >= 0.0f ? "+" : "") + juce::String(db, 1) + " dB";
}
} // namespace

bool TimelineView::handleMouseDown(MainComponent& comp, const juce::Point<float>& pt, const juce::MouseEvent& e)
{
    auto& st = uiState();
    st.dragDidMutate = false;
    st.dragValueHudText.clear();
    const auto lay = buildLayout(comp, st);
    auto& tr = comp.audioEngine.getGlobalTransport();
    const double snapGrid = comp.timeline.effectiveSnapGrid(lay.pixelsPerBeat, e.mods.isAltDown());
    const juce::Point<float> screenPt = comp.localPointToGlobal(pt);

    // 1. Toolbar a 5 cluster
    if (TimelineToolbar::handleMouseDown(comp, lay, st, pt, e))
        return true;

    // 2. Minimap Overview
    if (lay.minimapRect.contains(pt))
    {
        const double visBeats = static_cast<double>(lay.gridRect.getWidth()) / std::max(4.0, st.pixelsPerBeat);
        st.dragStartPt = pt;
        st.dragStartBeat = lay.minimapXToBeat(pt.x);
        st.dragOrigStart = st.scrollBeat;
        st.dragOrigViewSpan = visBeats;

        if (std::abs(pt.x - lay.minimapViewportRect.getX()) <= 6.0f)
            st.dragKind = TimelineUiState::DragKind::MinimapZoomLeft;
        else if (std::abs(pt.x - lay.minimapViewportRect.getRight()) <= 6.0f)
            st.dragKind = TimelineUiState::DragKind::MinimapZoomRight;
        else
        {
            if (!lay.minimapViewportRect.contains(pt))
                st.scrollBeat = std::max(0.0, st.dragStartBeat - visBeats * 0.5);
            st.dragOrigStart = st.scrollBeat;
            st.dragKind = TimelineUiState::DragKind::MinimapPan;
        }
        st.followPlayhead = false;
        comp.repaint();
        return true;
    }

    // 3. Left Inspector Dock + Bottom Drawer Splitter & Tabs
    if (st.inspectorOpen && !lay.inspectorSplitterRect.isEmpty() && lay.inspectorSplitterRect.expanded(3.0f, 0.0f).contains(pt))
    {
        st.dragKind = TimelineUiState::DragKind::ResizeInspectorWidth;
        st.dragStartPt = pt;
        st.dragOrigFloat = st.inspectorWidth;
        return true;
    }
    if (st.inspectorOpen && lay.inspectorRect.contains(pt))
        return TimelineInspectorDock::handleMouseDown(comp, lay, st, pt, e);

    if (st.pickerOpen && !lay.pickerSplitterRect.isEmpty() && lay.pickerSplitterRect.expanded(3.0f, 0.0f).contains(pt))
    {
        st.dragKind = TimelineUiState::DragKind::ResizePickerWidth;
        st.dragStartPt = pt;
        st.dragOrigFloat = st.pickerWidth;
        return true;
    }
    if (st.pickerOpen && lay.pickerRect.contains(pt))
        return TimelinePickerDock::handleMouseDown(comp, lay, st, pt, e);

    if (st.detailOpen && !lay.detailSplitterRect.isEmpty() && lay.detailSplitterRect.expanded(0.0f, 3.0f).contains(pt))
    {
        st.dragKind = TimelineUiState::DragKind::ResizeDetailHeight;
        st.dragStartPt = pt;
        st.dragOrigHeight = st.detailHeight;
        return true;
    }
    if (st.detailOpen && !lay.bottomPanelRect.isEmpty() && lay.bottomPanelRect.contains(pt))
    {
        if (lay.bottomTabDetailRect.contains(pt)) { st.bottomTab = TimelineBottomTab::Detail; comp.repaint(); return true; }
        if (lay.bottomTabMixerRect.contains(pt))  { st.bottomTab = TimelineBottomTab::Mixer;  comp.repaint(); return true; }
        if (lay.bottomCloseRect.contains(pt))     { st.detailOpen = false; comp.repaint(); return true; }
        if (st.bottomTab == TimelineBottomTab::Mixer)
            return TimelineMixerDrawer::handleMouseDown(comp, lay, st, pt, e);
        if (lay.detailRect.contains(pt))
            return handleDetailMouseDown(comp, lay, st, pt, e);
        return true;
    }

    // 4. Vertical Scrollbar
    if (lay.vScrollRect.expanded(3.0f, 0.0f).contains(pt) && lay.totalContentHeight > lay.gridRect.getHeight())
    {
        st.dragKind = TimelineUiState::DragKind::DragVScrollbar;
        const float rel = juce::jlimit(0.0f, 1.0f, (pt.y - lay.vScrollRect.getY()) / std::max(1.0f, lay.vScrollRect.getHeight()));
        st.scrollY = rel * std::max(0.0f, lay.totalContentHeight - lay.gridRect.getHeight());
        comp.repaint();
        return true;
    }

    // 5. Top Ruler: Sections Context/Loop + Loop A-B Handles + Scrubbing Playhead
    if (lay.rulerRect.contains(pt))
    {
        const auto trSnap = tr.getSnapshot();
        const int bpb = std::max(1, trSnap.timeSigNum);
        if (trSnap.loopEnabled)
        {
            const float lx1 = lay.beatToX(static_cast<double>(trSnap.loopStartBar - 1) * bpb);
            const float lx2 = lay.beatToX(static_cast<double>(trSnap.loopEndBar - 1) * bpb);
            if (std::abs(pt.x - lx1) <= 8.0f && pt.y <= lay.rulerRect.getY() + 20.0f)
            {
                st.dragKind = TimelineUiState::DragKind::LoopHandleLeft;
                st.dragOrigLoopStartBar = trSnap.loopStartBar;
                st.dragOrigLoopEndBar = trSnap.loopEndBar;
                return true;
            }
            if (std::abs(pt.x - lx2) <= 8.0f && pt.y <= lay.rulerRect.getY() + 20.0f)
            {
                st.dragKind = TimelineUiState::DragKind::LoopHandleRight;
                st.dragOrigLoopStartBar = trSnap.loopStartBar;
                st.dragOrigLoopEndBar = trSnap.loopEndBar;
                return true;
            }
        }

        if (pt.y <= lay.rulerRect.getY() + 18.0f)
        {
            const double bAt = lay.xToBeat(pt.x);
            if (e.mods.isRightButtonDown())
            {
                for (int si = 0; si < static_cast<int>(comp.timeline.sections.size()); ++si)
                {
                    const auto& sec = comp.timeline.sections[static_cast<size_t>(si)];
                    if (bAt >= sec.startBeat && bAt <= sec.startBeat + sec.lengthBeats)
                    {
                        showSectionContextMenu(comp, si, screenPt);
                        return true;
                    }
                }
            }
            else if (e.mods.isShiftDown())
            {
                st.dragKind = TimelineUiState::DragKind::CreateLoopRange;
                st.dragStartBeat = bAt;
                if (!trSnap.loopEnabled) tr.toggleLoop();
                return true;
            }
        }

        const double clickedBeat = mimo::data::TimelineProject::snapBeat(lay.xToBeat(pt.x), snapGrid);
        tr.seekToBeat(clickedBeat);
        st.dragKind = TimelineUiState::DragKind::ScrubPlayhead;
        comp.repaint();
        return true;
    }

    // 6. Left Track Headers
    if (lay.headerColRect.contains(pt))
    {
        for (const auto& row : lay.rows)
        {
            auto& trk = comp.timeline.tracks[static_cast<size_t>(row.trackIdx)];
            if (row.headerRect.contains(pt))
            {
                st.selectedTrackId = trk.id;
                comp.selectedNodeId = trk.nodeId;

                if (e.mods.isRightButtonDown())
                {
                    showTrackContextMenu(comp, row.trackIdx, screenPt);
                    return true;
                }
                if (row.resizeBottomRect.contains(pt))
                {
                    st.dragKind = TimelineUiState::DragKind::ResizeTrackHeight;
                    st.dragTrackIdx = row.trackIdx;
                    st.dragStartPt = pt;
                    st.dragOrigHeight = trk.laneHeightPx;
                    return true;
                }
                if (!row.btnFolder.isEmpty() && row.btnFolder.contains(pt))
                {
                    trk.folderCollapsed = !trk.folderCollapsed;
                    comp.repaint();
                    return true;
                }
                auto jumpToStudioNode = [&](const juce::String& targetNodeId)
                {
                    comp.selectedNodeId = targetNodeId;
                    for (const auto& sn : comp.nodes)
                    {
                        if (sn.id == targetNodeId)
                        {
                            comp.canvasOffset = {
                                static_cast<float>(comp.getWidth()) * 0.45f - (sn.pos.x + sn.size.x * 0.5f) * comp.canvasZoom,
                                static_cast<float>(comp.getHeight()) * 0.45f - (sn.pos.y + sn.size.y * 0.5f) * comp.canvasZoom
                            };
                            break;
                        }
                    }
                    comp.activeTab = ActiveTab::Studio;
                    comp.repaint();
                };

                if (row.btnStudioJump.contains(pt))
                {
                    jumpToStudioNode(trk.nodeId);
                    return true;
                }
                if (!row.disconnectedBadgeRect.isEmpty() && row.disconnectedBadgeRect.contains(pt))
                {
                    juce::PopupMenu discMenu;
                    discMenu.addItem("Vai a STUDIO per ricollegare al Mixer (->)", [&comp, nid = trk.nodeId]
                    {
                        comp.selectedNodeId = nid;
                        comp.activeTab = ActiveTab::Studio;
                        comp.repaint();
                    });
                    discMenu.addSeparator();
                    discMenu.addItem("Elimina traccia e dati registrati", [&comp, tIdx = row.trackIdx]
                    {
                        if (tIdx < 0 || tIdx >= static_cast<int>(comp.timeline.tracks.size())) return;
                        pushUndoState(comp);
                        const juce::String tid = comp.timeline.tracks[static_cast<size_t>(tIdx)].id;
                        comp.timeline.tracks.erase(comp.timeline.tracks.begin() + tIdx);
                        auto& s = uiState();
                        if (s.selectedTrackId == tid) s.selectedTrackId.clear();
                        comp.markProjectDirty();
                        comp.repaint();
                    });
                    discMenu.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(
                        { juce::roundToInt(screenPt.x), juce::roundToInt(screenPt.y), 1, 1 }));
                    return true;
                }
                for (const auto& fp : row.fxPillRects)
                {
                    if (fp.second.contains(pt))
                    {
                        jumpToStudioNode(fp.first);
                        return true;
                    }
                }
                if (row.btnRec.contains(pt))
                {
                    pushUndoState(comp);
                    if (e.mods.isShiftDown())
                    {
                        for (auto& ot : comp.timeline.tracks)
                            ot.recordArmed = (ot.id == trk.id);
                        comp.showProjectToast("REC esclusivo: " + trk.name);
                    }
                    else
                    {
                        trk.recordArmed = !trk.recordArmed;
                    }
                    comp.markProjectDirty(); comp.repaint(); return true;
                }
                if (row.btnMute.contains(pt)) { pushUndoState(comp); trk.mute = !trk.mute; comp.pushTrackMixToSongMixer(trk); comp.markProjectDirty(); comp.repaint(); return true; }
                if (row.btnSolo.contains(pt)) { pushUndoState(comp); trk.solo = !trk.solo; comp.pushTrackMixToSongMixer(trk); comp.markProjectDirty(); comp.repaint(); return true; }
                if (row.btnAuto.contains(pt)) { trk.expandedAutomation = !trk.expandedAutomation; comp.repaint(); return true; }
                if (row.btnAddAuto.contains(pt))
                {
                    showAddAutomationMenu(comp, row.trackIdx, comp.localPointToGlobal(row.btnAddAuto.getBottomLeft()));
                    return true;
                }
                if (row.volSlider.expanded(2.0f, 3.0f).contains(pt))
                {
                    pushUndoState(comp);
                    const float rel = juce::jlimit(0.0f, 1.0f, (pt.x - row.volSlider.getX()) / std::max(1.0f, row.volSlider.getWidth()));
                    trk.volume = rel * 1.5f;
                    comp.pushTrackMixToSongMixer(trk);
                    st.dragKind = TimelineUiState::DragKind::DragVolSlider;
                    st.dragTrackIdx = row.trackIdx;
                    st.dragValueHudText = formatDbHud(trk.volume);
                    st.dragValueHudPos = pt;
                    comp.markProjectDirty();
                    comp.repaint();
                    return true;
                }
                if (!row.panSlider.isEmpty() && row.panSlider.expanded(2.0f, 3.0f).contains(pt))
                {
                    pushUndoState(comp);
                    const float rel = juce::jlimit(0.0f, 1.0f, (pt.x - row.panSlider.getX()) / std::max(1.0f, row.panSlider.getWidth()));
                    trk.pan = rel * 2.0f - 1.0f;
                    if (std::abs(trk.pan) < 0.05f) trk.pan = 0.0f;
                    comp.pushTrackMixToSongMixer(trk);
                    st.dragKind = TimelineUiState::DragKind::DragPanSlider;
                    st.dragTrackIdx = row.trackIdx;
                    st.dragValueHudText = (std::abs(trk.pan) < 0.02f) ? "Pan: C"
                                                                      : ("Pan: " + juce::String(juce::roundToInt(std::abs(trk.pan) * 50.0f)) + (trk.pan < 0.0f ? "L" : "R"));
                    st.dragValueHudPos = pt;
                    comp.markProjectDirty();
                    comp.repaint();
                    return true;
                }
                comp.repaint();
                return true;
            }
            for (const auto& sub : row.autoLanes)
            {
                if (sub.headerRect.contains(pt) && sub.btnSimplify.contains(pt))
                {
                    auto& lane = trk.automationLanes[static_cast<size_t>(sub.laneIdx)];
                    if (lane.points.size() > 3)
                    {
                        pushUndoState(comp);
                        const size_t before = lane.points.size();
                        lane.smartSimplify(0.035f);
                        comp.showProjectToast("Curva semplificata: " + juce::String(static_cast<int>(before)) + " -> " + juce::String(static_cast<int>(lane.points.size())) + " nodi");
                        comp.markProjectDirty();
                        comp.repaint();
                    }
                    return true;
                }
                if (sub.headerRect.contains(pt) && sub.btnBypass.contains(pt))
                {
                    pushUndoState(comp);
                    trk.automationLanes[static_cast<size_t>(sub.laneIdx)].bypassed =
                        !trk.automationLanes[static_cast<size_t>(sub.laneIdx)].bypassed;
                    comp.markProjectDirty();
                    comp.repaint();
                    return true;
                }
                if (sub.headerRect.contains(pt) && e.mods.isRightButtonDown())
                {
                    TimelineGestureEditor::showLaneModifiersMenu(comp, row.trackIdx, sub.laneIdx, screenPt);
                    return true;
                }
                if (sub.headerRect.contains(pt))
                {
                    st.selectedTrackId = trk.id;
                    st.selectedAutoTrackId = trk.id;
                    st.selectedAutoLaneIdx = sub.laneIdx;
                    st.detailClipId.clear();
                    st.bottomTab = TimelineBottomTab::Detail;
                    st.detailOpen = true;
                    comp.repaint();
                    return true;
                }
            }
        }
        return true;
    }

    // 7. Blankslate Empty CTA checks
    int totalClips = 0;
    for (const auto& t : comp.timeline.tracks) totalClips += static_cast<int>(t.clips.size());
    if (totalClips == 0 && lay.gridRect.contains(pt))
    {
        if (comp.timeline.tracks.empty() && lay.emptyBtnGoStudio.contains(pt))
        {
            comp.activeTab = ActiveTab::Studio;
            comp.repaint();
            return true;
        }
        if (!comp.timeline.tracks.empty() && lay.emptyBtnMidi.contains(pt))
        {
            createEmptyMidiClipAtPlayhead(comp);
            return true;
        }
        if (!comp.timeline.tracks.empty() && lay.emptyBtnImport.contains(pt))
        {
            promptImportAudio(comp, -1, tr.getContinuousBeatPos());
            return true;
        }
    }

    // 8. Center Grid: Automation Sub-lanes, Clips, Cut/Draw/Smart, Marquee
    if (lay.gridRect.contains(pt))
    {
        for (const auto& row : lay.rows)
        {
            auto& trk = comp.timeline.tracks[static_cast<size_t>(row.trackIdx)];

            for (const auto& sub : row.autoLanes)
            {
                if (!sub.curveRect.contains(pt)) continue;
                auto& lane = trk.automationLanes[static_cast<size_t>(sub.laneIdx)];
                const float h = std::max(8.0f, sub.curveRect.getHeight() - 8.0f);
                const float normY = juce::jlimit(0.0f, 1.0f, (sub.curveRect.getBottom() - 4.0f - pt.y) / h);
                const double beatAt = mimo::data::TimelineProject::snapBeat(lay.xToBeat(pt.x), snapGrid);

                // Check breakpoints
                for (int pIdx = 0; pIdx < static_cast<int>(lane.points.size()); ++pIdx)
                {
                    const float px = lay.beatToX(lane.points[static_cast<size_t>(pIdx)].beatPos);
                    const float py = sub.curveRect.getBottom() - 4.0f - lane.points[static_cast<size_t>(pIdx)].value * h;
                    if (std::abs(pt.x - px) <= 7.0f && std::abs(pt.y - py) <= 7.0f)
                    {
                        if (e.mods.isRightButtonDown())
                        {
                            showAutomationPointMenu(comp, row.trackIdx, sub.laneIdx, pIdx, screenPt);
                            return true;
                        }
                        pushUndoState(comp);
                        st.dragKind = TimelineUiState::DragKind::MoveAutoPoint;
                        st.dragTrackIdx = row.trackIdx;
                        st.dragLaneIdx = sub.laneIdx;
                        st.dragPointIdx = pIdx;
                        st.autoDragPointOrigIdx = pIdx;
                        st.autoDragAnchorBeat = lane.points[static_cast<size_t>(pIdx)].beatPos;
                        st.autoDragAnchorVal = lane.points[static_cast<size_t>(pIdx)].value;
                        st.autoDragOrigPoints.clear();
                        st.autoDragOrigPoints.reserve(lane.points.size());
                        for (const auto& lp : lane.points)
                            st.autoDragOrigPoints.push_back({ lp.beatPos, lp.value });
                        st.dragValueHudText = juce::String(juce::roundToInt(st.autoDragAnchorVal * 100.0f)) + "% | Zona: ±" + juce::String(st.autoSoftRadiusBeats, 1) + "b (Rotella)";
                        st.dragValueHudPos = pt;
                        return true;
                    }
                }

                // Check segment midpoint tension diamond
                for (int pIdx = 0; pIdx + 1 < static_cast<int>(lane.points.size()); ++pIdx)
                {
                    const double midB = (lane.points[static_cast<size_t>(pIdx)].beatPos + lane.points[static_cast<size_t>(pIdx + 1)].beatPos) * 0.5;
                    const float mx = lay.beatToX(midB);
                    const float mv = lane.evaluate(midB);
                    const float my = sub.curveRect.getBottom() - 4.0f - mv * h;
                    if (std::abs(pt.x - mx) <= 7.0f && std::abs(pt.y - my) <= 7.0f)
                    {
                        pushUndoState(comp);
                        st.dragKind = TimelineUiState::DragKind::DragAutoTension;
                        st.dragTrackIdx = row.trackIdx;
                        st.dragLaneIdx = sub.laneIdx;
                        st.dragPointIdx = pIdx;
                        st.dragStartPt = pt;
                        st.dragOrigFloat = lane.points[static_cast<size_t>(pIdx)].tension;
                        return true;
                    }
                }

                pushUndoState(comp);
                lane.insertPoint(beatAt, normY, 0.0f, false);
                st.dragKind = TimelineUiState::DragKind::MoveAutoPoint;
                st.dragTrackIdx = row.trackIdx;
                st.dragLaneIdx = sub.laneIdx;
                for (int pIdx = 0; pIdx < static_cast<int>(lane.points.size()); ++pIdx)
                    if (std::abs(lane.points[static_cast<size_t>(pIdx)].beatPos - beatAt) < 1e-4)
                        { st.dragPointIdx = pIdx; break; }
                comp.markProjectDirty();
                comp.repaint();
                return true;
            }

            if (!row.laneRect.contains(pt)) continue;

            st.selectedTrackId = trk.id;
            comp.selectedNodeId = trk.nodeId;

            if (!e.mods.isRightButtonDown())
            {
                if (st.toolMode == TimelineToolMode::Range)
                {
                    const double bAt = mimo::data::TimelineProject::snapBeat(lay.xToBeat(pt.x), snapGrid);
                    st.rangeSelectActive = true;
                    st.rangeStartBeat = bAt;
                    st.rangeEndBeat = bAt;
                    st.rangeTrackStart = row.trackIdx;
                    st.rangeTrackEnd = row.trackIdx;
                    st.dragKind = TimelineUiState::DragKind::DragRangeSelect;
                    st.dragStartBeat = bAt;
                    st.dragTrackIdx = row.trackIdx;
                    comp.repaint();
                    return true;
                }
                if (st.toolMode == TimelineToolMode::Scrub)
                {
                    const double bAt = std::max(0.0, lay.xToBeat(pt.x));
                    tr.seekToBeat(bAt);
                    st.dragKind = TimelineUiState::DragKind::ScrubAudition;
                    st.dragStartBeat = bAt;
                    st.dragTrackIdx = row.trackIdx;
                    comp.repaint();
                    return true;
                }
            }

            for (int cIdx = static_cast<int>(trk.clips.size()) - 1; cIdx >= 0; --cIdx)
            {
                auto& clip = trk.clips[static_cast<size_t>(cIdx)];
                const auto cr = computeClipRect(lay, row, clip);
                if (!cr.contains(pt)) continue;

                if (clip.takeGroupId > 0 && !clip.isActiveCompTake)
                {
                    pushUndoState(comp);
                    comp.timeline.setActiveTakeInGroup(trk, clip.takeGroupId, clip.id);
                    comp.markProjectDirty();
                    comp.repaint();
                    return true;
                }

                if (e.mods.isRightButtonDown())
                {
                    if (st.toolMode == TimelineToolMode::Paint)
                    {
                        pushUndoState(comp);
                        if (st.detailClipId == clip.id) { st.detailOpen = false; st.detailClipId.clear(); }
                        trk.clips.erase(trk.clips.begin() + cIdx);
                        st.selectSingleClip({});
                        comp.markProjectDirty();
                        comp.repaint();
                        return true;
                    }
                    st.selectSingleClip(clip.id);
                    showClipContextMenu(comp, row.trackIdx, cIdx, screenPt);
                    return true;
                }

                // Mute Paint Tool (T / 4)
                if (st.toolMode == TimelineToolMode::Mute)
                {
                    pushUndoState(comp);
                    st.mutePaintTargetState = !clip.muted;
                    clip.muted = st.mutePaintTargetState;
                    st.dragKind = TimelineUiState::DragKind::MutePaintClips;
                    comp.markProjectDirty();
                    comp.repaint();
                    return true;
                }

                // Cut mode (C / 3; Shift+Click in Cut = Split All Tracks) or Shift+Click in Smart splits clip
                if (st.toolMode == TimelineToolMode::Cut ||
                    (e.mods.isShiftDown() && !e.mods.isAltDown() && !e.mods.isCtrlDown()))
                {
                    const double cutBeat = mimo::data::TimelineProject::snapBeat(lay.xToBeat(pt.x), snapGrid);
                    if (st.toolMode == TimelineToolMode::Cut && e.mods.isShiftDown())
                        splitAllTracksAtBeat(comp, cutBeat);
                    else
                        splitClipAtBeat(comp, row.trackIdx, cIdx, cutBeat);
                    return true;
                }

                // Multi-selection toggle con Ctrl, altrimenti singola se non già parte di selezione multipla
                if ((e.mods.isCtrlDown() || e.mods.isCommandDown()) && !e.mods.isAltDown())
                {
                    if (!st.isClipSelected(clip.id)) st.selectedClipIds.push_back(clip.id);
                    st.selectedClipId = clip.id;
                }
                else if (!st.isClipSelected(clip.id))
                {
                    st.selectSingleClip(clip.id);
                }

                // Alt+Shift+Drag = Istanza Collegata (Linked) | Alt+Drag = Copia Indipendente
                if (e.mods.isAltDown() && !e.mods.isCtrlDown() && pt.x > cr.getX() + 10.0f && pt.x < cr.getRight() - 10.0f)
                {
                    pushUndoState(comp);
                    if (e.mods.isShiftDown() && clip.type == mimo::data::TimelineClip::Type::Midi && clip.sharedPatternId.isEmpty())
                        clip.sharedPatternId = "pat-" + juce::String(static_cast<int>(comp.timeline.allocateUid()));

                    auto cloned = clip;
                    cloned.id = "clip-" + juce::String(static_cast<int>(comp.timeline.allocateUid()));
                    cloned.takeGroupId = 0;
                    if (!e.mods.isShiftDown())
                        cloned.sharedPatternId.clear();
                    for (auto& mn : cloned.midiNotes) mn.id = comp.timeline.allocateUid();
                    st.selectSingleClip(cloned.id);
                    trk.clips.push_back(std::move(cloned));
                    st.dragDidMutate = true;
                }

                const auto [activeT, activeC] = findClipById(comp.timeline, st.selectedClipId);
                if (activeT < 0) return true;
                const auto& actClip = comp.timeline.tracks[static_cast<size_t>(activeT)].clips[static_cast<size_t>(activeC)];

                st.dragTrackIdx = activeT;
                st.dragStartPt = pt;
                st.dragStartBeat = lay.xToBeat(pt.x);
                st.dragOrigStart = actClip.startBeat;
                st.dragOrigLen = actClip.lengthBeats;
                st.dragOrigOffset = actClip.offsetBeats;

                const float fadeXIn = cr.getX() + static_cast<float>(std::min(actClip.fadeInBeats * lay.pixelsPerBeat, cr.getWidth() * 0.45));
                const float fadeXOut = cr.getRight() - static_cast<float>(std::min(actClip.fadeOutBeats * lay.pixelsPerBeat, cr.getWidth() * 0.45));

                if (pt.y <= cr.getY() + 15.0f && std::abs(pt.x - fadeXIn) <= 9.0f)
                {
                    pushUndoState(comp);
                    st.dragKind = TimelineUiState::DragKind::FadeIn;
                    st.dragOrigFade = actClip.fadeInBeats;
                }
                else if (pt.y <= cr.getY() + 15.0f && std::abs(pt.x - fadeXOut) <= 9.0f)
                {
                    pushUndoState(comp);
                    st.dragKind = TimelineUiState::DragKind::FadeOut;
                    st.dragOrigFade = actClip.fadeOutBeats;
                }
                else if (actClip.type == mimo::data::TimelineClip::Type::Audio &&
                         std::abs(pt.y - computeAudioGainLineY(cr, actClip.gain)) <= 5.5f &&
                         pt.x > cr.getX() + 12.0f && pt.x < cr.getRight() - 12.0f)
                {
                    pushUndoState(comp);
                    st.dragKind = TimelineUiState::DragKind::DragClipGain;
                    st.dragOrigFloat = actClip.gain;
                    st.dragValueHudText = formatDbHud(actClip.gain);
                    st.dragValueHudPos = pt;
                }
                else if (pt.x <= cr.getX() + 8.0f)
                {
                    pushUndoState(comp);
                    st.dragKind = TimelineUiState::DragKind::TrimLeft;
                }
                else if (pt.x >= cr.getRight() - 8.0f)
                {
                    pushUndoState(comp);
                    st.dragKind = TimelineUiState::DragKind::TrimRight;
                }
                else if (st.toolMode == TimelineToolMode::Slip ||
                         ((e.mods.isCtrlDown() || e.mods.isCommandDown()) && e.mods.isAltDown()))
                {
                    pushUndoState(comp);
                    st.dragKind = TimelineUiState::DragKind::SlipClip;
                    st.slipOrigNoteStarts.clear();
                    for (const auto& mn : actClip.midiNotes)
                        st.slipOrigNoteStarts.push_back(mn.startBeat);
                    st.dragValueHudText = "Slip Content";
                    st.dragValueHudPos = pt;
                }
                else
                {
                    if (!st.dragDidMutate) pushUndoState(comp);
                    st.dragKind = TimelineUiState::DragKind::MoveClip;
                }
                comp.repaint();
                return true;
            }

            // Click su area vuota della traccia
            if (e.mods.isRightButtonDown())
            {
                const double bAt = mimo::data::TimelineProject::snapBeat(lay.xToBeat(pt.x), snapGrid);
                showEmptyGridContextMenu(comp, row.trackIdx, bAt, screenPt);
                return true;
            }

            if (st.toolMode == TimelineToolMode::Paint)
            {
                const double startB = mimo::data::TimelineProject::snapBeat(lay.xToBeat(pt.x), snapGrid);
                const mimo::data::TimelineClip* tplClip = nullptr;
                if (st.selectedClipId.isNotEmpty())
                {
                    for (const auto& srTrk : comp.timeline.tracks)
                    {
                        for (const auto& sc : srTrk.clips)
                        {
                            if (sc.id == st.selectedClipId)
                            {
                                const bool tplCompat = (sc.type == mimo::data::TimelineClip::Type::Audio) == (trk.kind == mimo::data::TimelineTrack::Kind::AudioMic);
                                if (tplCompat) tplClip = &sc;
                                break;
                            }
                        }
                        if (tplClip != nullptr) break;
                    }
                }

                pushUndoState(comp);
                if (tplClip != nullptr)
                {
                    auto stamped = *tplClip;
                    stamped.id = "clip-" + juce::String(static_cast<int>(comp.timeline.allocateUid()));
                    stamped.startBeat = startB;
                    stamped.takeGroupId = 0;
                    stamped.colour = trk.colour;
                    for (auto& mn : stamped.midiNotes) mn.id = comp.timeline.allocateUid();
                    const juce::String stampedId = stamped.id;
                    const double stepLen = std::max(0.5, stamped.lengthBeats);
                    trk.clips.push_back(std::move(stamped));
                    st.selectSingleClip(stampedId);
                    st.dragTrackIdx = row.trackIdx;
                    st.dragStartPt = pt;
                    st.dragOrigStart = startB;
                    st.paintTemplateClipId = stampedId;
                    st.paintStepBeats = stepLen;
                    st.paintLastStampedBeat = startB;
                    st.dragKind = TimelineUiState::DragKind::PaintBrush;
                }
                else
                {
                    mimo::data::TimelineClip c;
                    c.id = "clip-" + juce::String(static_cast<int>(comp.timeline.allocateUid()));
                    c.name = trk.name + " MIDI";
                    c.type = mimo::data::TimelineClip::Type::Midi;
                    c.startBeat = startB;
                    c.lengthBeats = std::max(1.0, snapGrid > 0.0 ? snapGrid : 1.0);
                    c.colour = trk.colour;
                    st.selectSingleClip(c.id);
                    trk.clips.push_back(std::move(c));
                    st.dragKind = TimelineUiState::DragKind::DrawNewClip;
                    st.dragOrigStart = startB;
                }
                comp.markProjectDirty();
                comp.repaint();
                return true;
            }

            // Smart Tool: avvia Marquee Multi-Select su area vuota
            st.selectSingleClip({});
            st.marqueeActive = true;
            st.marqueeStart = pt;
            st.marqueeEnd = pt;
            st.dragKind = TimelineUiState::DragKind::MarqueeSelect;
            comp.repaint();
            return true;
        }
    }

    return true;
}

void TimelineView::handleMouseMove(MainComponent& comp, const juce::Point<float>& pt)
{
    auto& st = uiState();
    st.lastMousePos = pt;
    st.hoveredClipId.clear();
    st.hoveredTip.clear();
    st.hoveredTipRect = {};
    st.pianoRollHoverPitch = -1;
    st.pianoRollHoverBeat = -1.0;
    st.pianoRollHoverNoteId = 0;
    st.pianoRollHoverEdge = 0;
    const auto lay = buildLayout(comp, st);

    auto setTip = [&](const juce::Rectangle<float>& r, const char* tip) -> bool
    {
        if (!r.isEmpty() && r.contains(pt))
        {
            st.hoveredTip = tip;
            st.hoveredTipRect = r;
            return true;
        }
        return false;
    };

    if (TimelineToolbar::handleMouseMove(comp, lay, st, pt))
        return;

    juce::MouseCursor cur = juce::MouseCursor::NormalCursor;
    if (st.inspectorOpen && !lay.inspectorSplitterRect.isEmpty() && lay.inspectorSplitterRect.expanded(3.0f, 0.0f).contains(pt))
    {
        cur = juce::MouseCursor::LeftRightResizeCursor;
    }
    else if (st.inspectorOpen && lay.inspectorRect.contains(pt))
    {
        TimelineInspectorDock::handleMouseMove(comp, lay, st, pt);
        return;
    }
    else if (st.pickerOpen && !lay.pickerSplitterRect.isEmpty() && lay.pickerSplitterRect.expanded(3.0f, 0.0f).contains(pt))
    {
        cur = juce::MouseCursor::LeftRightResizeCursor;
    }
    else if (st.pickerOpen && lay.pickerRect.contains(pt))
    {
        TimelinePickerDock::handleMouseMove(comp, lay, st, pt);
        return;
    }
    else if (lay.detailSplitterRect.expanded(0.0f, 3.0f).contains(pt))
    {
        cur = juce::MouseCursor::UpDownResizeCursor;
    }
    else if (st.detailOpen && !lay.bottomPanelRect.isEmpty() && lay.bottomPanelRect.contains(pt))
    {
        if (lay.bottomTabDetailRect.contains(pt) || lay.bottomTabMixerRect.contains(pt) || lay.bottomCloseRect.contains(pt))
        {
            cur = juce::MouseCursor::PointingHandCursor;
            setTip(lay.bottomTabDetailRect, "Editor Dettaglio (Piano Roll / Audio / Gesti) [E]");
            setTip(lay.bottomTabMixerRect, "Mixer Orizzontale Tracce [M]");
            setTip(lay.bottomCloseRect, "Chiudi Pannello Inferiore [Esc]");
        }
        else if (st.bottomTab == TimelineBottomTab::Detail && lay.detailRect.contains(pt))
        {
            if (handleDetailMouseMove(comp, lay, st, pt))
                return;
        }
    }
    else if (lay.minimapRect.contains(pt))
    {
        if (std::abs(pt.x - lay.minimapViewportRect.getX()) <= 6.0f || std::abs(pt.x - lay.minimapViewportRect.getRight()) <= 6.0f)
            cur = juce::MouseCursor::LeftRightResizeCursor;
        else
            cur = juce::MouseCursor::DraggingHandCursor;
        st.hoveredTip = "Panoramica: trascina per navigare, doppio click per Adatta (Fit)";
        st.hoveredTipRect = lay.minimapRect;
    }
    else if (lay.rulerRect.contains(pt))
    {
        cur = juce::MouseCursor::IBeamCursor;
        st.hoveredTip = "Click: sposta Playhead | Shift+Drag: imposta Loop A-B | Click dx Sezione";
        st.hoveredTipRect = lay.rulerRect;
    }
    else if (lay.headerColRect.contains(pt))
    {
        for (const auto& row : lay.rows)
        {
            if (row.resizeBottomRect.contains(pt)) { cur = juce::MouseCursor::UpDownResizeCursor; break; }
            setTip(row.btnRec, "Arma Registrazione (Shift+Click: Solo-REC)");
            setTip(row.btnMute, "Silenzia Traccia (M)");
            setTip(row.btnSolo, "Solo Traccia (S)");
            setTip(row.btnAuto, "Espandi/Chiudi Automazioni traccia");
            setTip(row.btnAddAuto, "Aggiungi parametro da automatizzare");
            setTip(row.btnStudioJump, "Apri e centra questo modulo in STUDIO");
            setTip(row.disconnectedBadgeRect, "Traccia scollegata dal SongMixer: clicca per ricollegare o eliminare");
            for (const auto& fp : row.fxPillRects)
                if (setTip(fp.second, "Effetto nella catena: clicca per aprire in STUDIO")) break;
            for (const auto& sub : row.autoLanes)
            {
                if (setTip(sub.btnSimplify, "Semplifica / riduci i nodi della curva (~)")) break;
                if (setTip(sub.btnBypass, "Attiva / Bypassa questa corsia automazione")) break;
            }
            if (st.hoveredTip.isNotEmpty()) { cur = juce::MouseCursor::PointingHandCursor; break; }
        }
    }
    else if (lay.gridRect.contains(pt))
    {
        if (st.toolMode == TimelineToolMode::Cut || st.toolMode == TimelineToolMode::Paint)
            cur = juce::MouseCursor::CrosshairCursor;
        else if (st.toolMode == TimelineToolMode::Range)
            cur = juce::MouseCursor::IBeamCursor;
        else if (st.toolMode == TimelineToolMode::Scrub)
            cur = juce::MouseCursor::PointingHandCursor;

        for (const auto& row : lay.rows)
        {
            const auto& trk = comp.timeline.tracks[static_cast<size_t>(row.trackIdx)];
            if (!row.laneRect.contains(pt)) continue;
            for (const auto& clip : trk.clips)
            {
                const auto cr = computeClipRect(lay, row, clip);
                if (cr.contains(pt))
                {
                    st.hoveredClipId = clip.id;
                    if (st.toolMode == TimelineToolMode::Slip)
                    {
                        cur = juce::MouseCursor::LeftRightResizeCursor;
                    }
                    else if (st.toolMode != TimelineToolMode::Cut && st.toolMode != TimelineToolMode::Range &&
                             st.toolMode != TimelineToolMode::Mute && st.toolMode != TimelineToolMode::Scrub)
                    {
                        if (pt.x <= cr.getX() + 8.0f || pt.x >= cr.getRight() - 8.0f)
                            cur = juce::MouseCursor::LeftRightResizeCursor;
                        else if (clip.type == mimo::data::TimelineClip::Type::Audio &&
                                 std::abs(pt.y - computeAudioGainLineY(cr, clip.gain)) <= 5.5f)
                            cur = juce::MouseCursor::UpDownResizeCursor;
                        else
                            cur = juce::MouseCursor::DraggingHandCursor;
                    }
                    break;
                }
            }
        }
    }
    comp.setMouseCursor(cur);
    comp.repaint();
}

} // namespace mimo
