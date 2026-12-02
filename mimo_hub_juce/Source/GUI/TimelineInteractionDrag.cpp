#include "TimelineView.h"
#include "TimelineInspectorDock.h"
#include "TimelineMixerDrawer.h"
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

bool TimelineView::applyProportionalAutoMove(MainComponent& comp, const TimelineLayout& lay,
                                             TimelineUiState& st, const juce::Point<float>& pt, double snapGrid)
{
    if (st.dragTrackIdx < 0 || st.dragTrackIdx >= static_cast<int>(comp.timeline.tracks.size()))
        return false;
    auto& trk = comp.timeline.tracks[static_cast<size_t>(st.dragTrackIdx)];
    if (st.dragLaneIdx < 0 || st.dragLaneIdx >= static_cast<int>(trk.automationLanes.size()))
        return false;
    auto& lane = trk.automationLanes[static_cast<size_t>(st.dragLaneIdx)];

    for (const auto& row : lay.rows)
    {
        if (row.trackIdx != st.dragTrackIdx) continue;
        for (const auto& sub : row.autoLanes)
        {
            if (sub.laneIdx != st.dragLaneIdx) continue;
            const float h = std::max(8.0f, sub.curveRect.getHeight() - 8.0f);
            const float normY = juce::jlimit(0.0f, 1.0f, (sub.curveRect.getBottom() - 4.0f - pt.y) / h);
            double beatAt = mimo::data::TimelineProject::snapBeat(lay.xToBeat(pt.x), snapGrid);
            st.lastMousePos = pt;

            if (st.autoDragOrigPoints.size() == lane.points.size() &&
                st.autoDragPointOrigIdx >= 0 && st.autoDragPointOrigIdx < static_cast<int>(lane.points.size()))
            {
                const float dVal = normY - st.autoDragAnchorVal;
                const size_t nPts = lane.points.size();
                const size_t aIdx = static_cast<size_t>(st.autoDragPointOrigIdx);

                if (st.autoSoftRadiusBeats > 0.05f)
                {
                    const double minB = (aIdx > 0) ? (st.autoDragOrigPoints[aIdx - 1].first + 0.01) : 0.0;
                    const double maxB = (aIdx + 1 < nPts) ? (st.autoDragOrigPoints[aIdx + 1].first - 0.01) : 1.0e6;
                    beatAt = juce::jlimit(minB, maxB, beatAt);

                    for (size_t i = 0; i < nPts; ++i)
                    {
                        const double origB = st.autoDragOrigPoints[i].first;
                        const float origV = st.autoDragOrigPoints[i].second;
                        if (i == aIdx)
                        {
                            lane.points[i].beatPos = beatAt;
                            lane.points[i].value = normY;
                        }
                        else
                        {
                            const double dist = std::abs(origB - st.autoDragAnchorBeat);
                            lane.points[i].beatPos = origB;
                            if (dist <= static_cast<double>(st.autoSoftRadiusBeats))
                            {
                                const float u = static_cast<float>(dist / static_cast<double>(st.autoSoftRadiusBeats));
                                const float w = std::exp(-3.0f * u * u);
                                lane.points[i].value = juce::jlimit(0.0f, 1.0f, origV + dVal * w);
                            }
                            else
                            {
                                lane.points[i].value = origV;
                            }
                        }
                    }
                    st.dragPointIdx = static_cast<int>(aIdx);
                    st.dragValueHudText = juce::String(juce::roundToInt(normY * 100.0f)) + "% | Zona: ±" + juce::String(st.autoSoftRadiusBeats, 1) + "b (Rotella)";
                }
                else
                {
                    for (size_t i = 0; i < nPts; ++i)
                    {
                        lane.points[i].beatPos = st.autoDragOrigPoints[i].first;
                        lane.points[i].value = st.autoDragOrigPoints[i].second;
                    }
                    lane.points[aIdx].beatPos = beatAt;
                    lane.points[aIdx].value = normY;
                    std::sort(lane.points.begin(), lane.points.end(), [](const auto& a, const auto& b) {
                        return a.beatPos < b.beatPos;
                    });
                    for (int k = 0; k < static_cast<int>(lane.points.size()); ++k)
                        if (std::abs(lane.points[static_cast<size_t>(k)].beatPos - beatAt) < 1e-5)
                            { st.dragPointIdx = k; break; }
                    st.dragValueHudText = juce::String(juce::roundToInt(normY * 100.0f)) + "% @ b" + juce::String(beatAt, 1) + " (Singolo)";
                }
            }
            st.dragValueHudPos = pt;
            comp.markProjectDirty();
            comp.repaint();
            return true;
        }
    }
    return false;
}

void TimelineView::handleMouseDrag(MainComponent& comp, const juce::Point<float>& pt, const juce::MouseEvent& e)
{
    auto& st = uiState();
    st.lastMousePos = pt;
    const auto lay = buildLayout(comp, st);
    const double snapGrid = comp.timeline.effectiveSnapGrid(lay.pixelsPerBeat, e.mods.isAltDown());

    if (TimelineInspectorDock::handleMouseDrag(comp, lay, st, pt))
        return;
    if (TimelinePickerDock::handleMouseDrag(comp, lay, st, pt))
        return;
    if (TimelineMixerDrawer::handleMouseDrag(comp, lay, st, pt))
        return;

    if (st.dragKind == TimelineUiState::DragKind::ResizeInspectorWidth)
    {
        st.inspectorWidth = juce::jlimit(195.0f, 340.0f, st.dragOrigFloat + (pt.x - st.dragStartPt.x));
        comp.repaint();
        return;
    }
    if (st.dragKind == TimelineUiState::DragKind::ResizePickerWidth)
    {
        st.pickerWidth = juce::jlimit(195.0f, 340.0f, st.dragOrigFloat - (pt.x - st.dragStartPt.x));
        comp.repaint();
        return;
    }

    if (st.dragKind == TimelineUiState::DragKind::DragRangeSelect)
    {
        const double curB = std::max(0.0, mimo::data::TimelineProject::snapBeat(lay.xToBeat(pt.x), snapGrid));
        st.rangeStartBeat = std::min(st.dragStartBeat, curB);
        st.rangeEndBeat = std::max(st.dragStartBeat, curB);
        int trkAtY = st.dragTrackIdx;
        for (const auto& r : lay.rows)
            if (pt.y >= r.laneRect.getY() && pt.y <= r.laneRect.getBottom()) { trkAtY = r.trackIdx; break; }
        st.rangeTrackStart = std::min(st.dragTrackIdx, trkAtY);
        st.rangeTrackEnd = std::max(st.dragTrackIdx, trkAtY);
        st.dragValueHudText = "Range: " + juce::String(st.rangeEndBeat - st.rangeStartBeat, 1) + " b";
        st.dragValueHudPos = pt;
        comp.repaint();
        return;
    }

    if (st.dragKind == TimelineUiState::DragKind::MutePaintClips)
    {
        for (const auto& row : lay.rows)
        {
            if (!row.laneRect.contains(pt)) continue;
            auto& trk = comp.timeline.tracks[static_cast<size_t>(row.trackIdx)];
            for (auto& clip : trk.clips)
            {
                if (computeClipRect(lay, row, clip).contains(pt) && clip.muted != st.mutePaintTargetState)
                {
                    clip.muted = st.mutePaintTargetState;
                    comp.markProjectDirty();
                    comp.repaint();
                }
            }
        }
        return;
    }

    if (st.dragKind == TimelineUiState::DragKind::ScrubAudition)
    {
        const double bAt = std::max(0.0, lay.xToBeat(pt.x));
        comp.audioEngine.getGlobalTransport().seekToBeat(bAt);
        if (st.dragTrackIdx >= 0 && st.dragTrackIdx < static_cast<int>(comp.timeline.tracks.size()))
        {
            const auto& trk = comp.timeline.tracks[static_cast<size_t>(st.dragTrackIdx)];
            int hitPitch = -1;
            float hitVel = 0.75f;
            for (const auto& c : trk.clips)
            {
                if (c.muted || bAt < c.startBeat || bAt > c.startBeat + c.lengthBeats) continue;
                const double rel = bAt - c.startBeat;
                for (const auto& mn : c.midiNotes)
                {
                    if (rel >= mn.startBeat && rel <= mn.startBeat + mn.lengthBeats)
                    {
                        hitPitch = mn.pitch;
                        hitVel = mn.velocity;
                        break;
                    }
                }
                if (hitPitch >= 0) break;
            }
            if (hitPitch != st.auditionPitch)
            {
                if (st.auditionPitch >= 0 && st.auditionNodeId.isNotEmpty())
                    comp.audioEngine.triggerTimelinePreviewNote(st.auditionNodeId, st.auditionPitch, 0.0f, false);
                if (hitPitch >= 0 && trk.nodeId.isNotEmpty())
                {
                    comp.audioEngine.triggerTimelinePreviewNote(trk.nodeId, hitPitch, hitVel, true);
                    st.auditionNodeId = trk.nodeId;
                }
                st.auditionPitch = hitPitch;
            }
        }
        st.dragValueHudText = "Scrub: b" + juce::String(bAt, 2);
        st.dragValueHudPos = pt;
        comp.repaint();
        return;
    }

    if (st.dragKind == TimelineUiState::DragKind::ResizeDetailHeight)
    {
        st.pianoRollExpanded = false;
        const float maxDh = std::max(440.0f, (lay.hintBarRect.getY() - lay.topBarRect.getBottom()) * 0.72f);
        const float dy = st.dragStartPt.y - pt.y;
        st.detailHeight = juce::jlimit(185.0f, maxDh, st.dragOrigHeight + dy);
        comp.repaint();
        return;
    }

    if (st.dragKind == TimelineUiState::DragKind::DragDetailNote ||
        st.dragKind == TimelineUiState::DragKind::ResizeDetailNote ||
        st.dragKind == TimelineUiState::DragKind::ResizeDetailNoteLeft ||
        st.dragKind == TimelineUiState::DragKind::DragDetailVelocity ||
        st.dragKind == TimelineUiState::DragKind::BrushDetailVelocity ||
        st.dragKind == TimelineUiState::DragKind::RampDetailVelocity ||
        st.dragKind == TimelineUiState::DragKind::MarqueeDetailNotes ||
        st.dragKind == TimelineUiState::DragKind::EraseDetailNotes ||
        st.dragKind == TimelineUiState::DragKind::PanDetailPianoRoll ||
        st.dragKind == TimelineUiState::DragKind::DragDetailHScrollbar ||
        st.dragKind == TimelineUiState::DragKind::ZoomDetailHScrollLeft ||
        st.dragKind == TimelineUiState::DragKind::ZoomDetailHScrollRight ||
        st.dragKind == TimelineUiState::DragKind::DragDetailVScrollbar ||
        st.dragKind == TimelineUiState::DragKind::ScrubDetailRuler ||
        st.dragKind == TimelineUiState::DragKind::ZoomDetailRuler ||
        st.dragKind == TimelineUiState::DragKind::AuditionDetailKeyboard ||
        st.dragKind == TimelineUiState::DragKind::DetailAudioGain ||
        st.dragKind == TimelineUiState::DragKind::DetailAudioFadeIn ||
        st.dragKind == TimelineUiState::DragKind::DetailAudioFadeOut ||
        st.dragKind == TimelineUiState::DragKind::DetailAudioPitch)
    {
        handleDetailMouseDrag(comp, lay, st, pt, e);
        return;
    }

    if (st.dragKind == TimelineUiState::DragKind::DragVScrollbar)
    {
        const float rel = juce::jlimit(0.0f, 1.0f, (pt.y - lay.vScrollRect.getY()) / std::max(1.0f, lay.vScrollRect.getHeight()));
        st.scrollY = rel * std::max(0.0f, lay.totalContentHeight - lay.gridRect.getHeight());
        comp.repaint();
        return;
    }

    if (st.dragKind == TimelineUiState::DragKind::ResizeTrackHeight &&
        st.dragTrackIdx >= 0 && st.dragTrackIdx < static_cast<int>(comp.timeline.tracks.size()))
    {
        const float dy = pt.y - st.dragStartPt.y;
        comp.timeline.tracks[static_cast<size_t>(st.dragTrackIdx)].laneHeightPx = juce::jlimit(54.0f, 140.0f, st.dragOrigHeight + dy);
        comp.repaint();
        return;
    }

    if (st.dragKind == TimelineUiState::DragKind::MinimapPan)
    {
        const double curB = lay.minimapXToBeat(pt.x);
        st.scrollBeat = std::max(0.0, st.dragOrigStart + (curB - st.dragStartBeat));
        comp.repaint();
        return;
    }
    if (st.dragKind == TimelineUiState::DragKind::MinimapZoomLeft || st.dragKind == TimelineUiState::DragKind::MinimapZoomRight)
    {
        const double curB = lay.minimapXToBeat(pt.x);
        const double rightEdge = st.dragOrigStart + st.dragOrigViewSpan;
        if (st.dragKind == TimelineUiState::DragKind::MinimapZoomLeft)
        {
            const double newStart = juce::jlimit(0.0, rightEdge - 4.0, curB);
            const double newSpan = std::max(4.0, rightEdge - newStart);
            st.scrollBeat = newStart;
            st.pixelsPerBeat = juce::jlimit(8.0, 180.0, static_cast<double>(lay.gridRect.getWidth()) / newSpan);
        }
        else
        {
            const double newSpan = std::max(4.0, curB - st.dragOrigStart);
            st.pixelsPerBeat = juce::jlimit(8.0, 180.0, static_cast<double>(lay.gridRect.getWidth()) / newSpan);
        }
        comp.repaint();
        return;
    }

    if (st.dragKind == TimelineUiState::DragKind::ScrubPlayhead)
    {
        comp.audioEngine.getGlobalTransport().seekToBeat(
            mimo::data::TimelineProject::snapBeat(lay.xToBeat(pt.x), snapGrid));
        comp.repaint();
        return;
    }

    if (st.dragKind == TimelineUiState::DragKind::CreateLoopRange)
    {
        auto& tr = comp.audioEngine.getGlobalTransport();
        const int bpb = std::max(1, tr.getTimeSigNum());
        const double curB = lay.xToBeat(pt.x);
        const int b1 = std::max(1, static_cast<int>(std::floor(std::min(st.dragStartBeat, curB) / bpb)) + 1);
        const int b2 = std::max(b1 + 1, static_cast<int>(std::ceil(std::max(st.dragStartBeat, curB) / bpb)) + 1);
        tr.setLoopRangeBars(b1, b2);
        comp.repaint();
        return;
    }

    if (st.dragKind == TimelineUiState::DragKind::LoopHandleLeft || st.dragKind == TimelineUiState::DragKind::LoopHandleRight)
    {
        auto& tr = comp.audioEngine.getGlobalTransport();
        const int bpb = std::max(1, tr.getTimeSigNum());
        const int bar = std::max(1, static_cast<int>(std::round(lay.xToBeat(pt.x) / bpb)) + 1);
        if (st.dragKind == TimelineUiState::DragKind::LoopHandleLeft)
            tr.setLoopRangeBars(std::min(bar, st.dragOrigLoopEndBar - 1), st.dragOrigLoopEndBar);
        else
            tr.setLoopRangeBars(st.dragOrigLoopStartBar, std::max(st.dragOrigLoopStartBar + 1, bar));
        comp.repaint();
        return;
    }

    if (st.dragKind == TimelineUiState::DragKind::DragVolSlider &&
        st.dragTrackIdx >= 0 && st.dragTrackIdx < static_cast<int>(comp.timeline.tracks.size()))
    {
        for (const auto& row : lay.rows)
        {
            if (row.trackIdx != st.dragTrackIdx) continue;
            const float rel = juce::jlimit(0.0f, 1.0f, (pt.x - row.volSlider.getX()) / std::max(1.0f, row.volSlider.getWidth()));
            auto& trk = comp.timeline.tracks[static_cast<size_t>(st.dragTrackIdx)];
            trk.volume = rel * 1.5f;
            comp.pushTrackMixToSongMixer(trk);
            st.dragValueHudText = formatDbHud(trk.volume);
            st.dragValueHudPos = pt;
            comp.markProjectDirty();
            comp.repaint();
            break;
        }
        return;
    }

    if (st.dragKind == TimelineUiState::DragKind::DragPanSlider &&
        st.dragTrackIdx >= 0 && st.dragTrackIdx < static_cast<int>(comp.timeline.tracks.size()))
    {
        for (const auto& row : lay.rows)
        {
            if (row.trackIdx != st.dragTrackIdx || row.panSlider.isEmpty()) continue;
            const float rel = juce::jlimit(0.0f, 1.0f, (pt.x - row.panSlider.getX()) / std::max(1.0f, row.panSlider.getWidth()));
            auto& trk = comp.timeline.tracks[static_cast<size_t>(st.dragTrackIdx)];
            trk.pan = rel * 2.0f - 1.0f;
            if (std::abs(trk.pan) < 0.05f) trk.pan = 0.0f;
            comp.pushTrackMixToSongMixer(trk);
            st.dragValueHudText = (std::abs(trk.pan) < 0.02f) ? "Pan: C"
                                                              : ("Pan: " + juce::String(juce::roundToInt(std::abs(trk.pan) * 50.0f)) + (trk.pan < 0.0f ? "L" : "R"));
            st.dragValueHudPos = pt;
            comp.markProjectDirty();
            comp.repaint();
            break;
        }
        return;
    }

    if (st.dragKind == TimelineUiState::DragKind::MarqueeSelect)
    {
        st.marqueeEnd = pt;
        const juce::Rectangle<float> box(std::min(st.marqueeStart.x, st.marqueeEnd.x),
                                         std::min(st.marqueeStart.y, st.marqueeEnd.y),
                                         std::abs(st.marqueeEnd.x - st.marqueeStart.x),
                                         std::abs(st.marqueeEnd.y - st.marqueeStart.y));
        st.selectedClipIds.clear();
        st.selectedClipId.clear();
        for (const auto& row : lay.rows)
        {
            const auto& trk = comp.timeline.tracks[static_cast<size_t>(row.trackIdx)];
            for (const auto& c : trk.clips)
            {
                if (computeClipRect(lay, row, c).intersects(box))
                {
                    st.selectedClipIds.push_back(c.id);
                    if (st.selectedClipId.isEmpty()) st.selectedClipId = c.id;
                }
            }
        }
        comp.repaint();
        return;
    }

    if (st.dragKind == TimelineUiState::DragKind::DragAutoTension &&
        st.dragTrackIdx >= 0 && st.dragTrackIdx < static_cast<int>(comp.timeline.tracks.size()))
    {
        auto& trk = comp.timeline.tracks[static_cast<size_t>(st.dragTrackIdx)];
        if (st.dragLaneIdx >= 0 && st.dragLaneIdx < static_cast<int>(trk.automationLanes.size()))
        {
            auto& lane = trk.automationLanes[static_cast<size_t>(st.dragLaneIdx)];
            if (st.dragPointIdx >= 0 && st.dragPointIdx < static_cast<int>(lane.points.size()))
            {
                const float dy = (st.dragStartPt.y - pt.y) * 0.025f;
                auto& p = lane.points[static_cast<size_t>(st.dragPointIdx)];
                p.tension = juce::jlimit(-1.0f, 1.0f, st.dragOrigFloat + dy);
                st.dragValueHudText = "Curva: " + juce::String(juce::roundToInt(p.tension * 100.0f)) + "%";
                st.dragValueHudPos = pt;
                comp.markProjectDirty();
                comp.repaint();
            }
        }
        return;
    }

    if (st.dragKind == TimelineUiState::DragKind::MoveAutoPoint)
    {
        applyProportionalAutoMove(comp, lay, st, pt, snapGrid);
        return;
    }

    if (st.dragKind == TimelineUiState::DragKind::PaintBrush &&
        st.dragTrackIdx >= 0 && st.dragTrackIdx < static_cast<int>(comp.timeline.tracks.size()))
    {
        const auto [tplT, tplC] = findClipById(comp.timeline, st.paintTemplateClipId);
        if (tplT >= 0 && tplC >= 0)
        {
            const auto tplCopy = comp.timeline.tracks[static_cast<size_t>(tplT)].clips[static_cast<size_t>(tplC)];
            auto& dstTrk = comp.timeline.tracks[static_cast<size_t>(st.dragTrackIdx)];
            const double step = std::max(0.5, st.paintStepBeats);
            const double curBeat = lay.xToBeat(pt.x);
            const double targetBeat = st.dragOrigStart + std::floor((curBeat - st.dragOrigStart) / step) * step;
            int stampedCount = 0;
            for (double slotB = st.paintLastStampedBeat + step; slotB <= targetBeat + 1e-4; slotB += step)
            {
                bool occupied = false;
                for (const auto& ec : dstTrk.clips)
                    if (std::abs(ec.startBeat - slotB) < 0.1) { occupied = true; break; }
                if (!occupied)
                {
                    auto copy = tplCopy;
                    copy.id = "clip-" + juce::String(static_cast<int>(comp.timeline.allocateUid()));
                    copy.startBeat = std::max(0.0, slotB);
                    copy.takeGroupId = 0;
                    copy.colour = dstTrk.colour;
                    for (auto& mn : copy.midiNotes) mn.id = comp.timeline.allocateUid();
                    st.selectSingleClip(copy.id);
                    dstTrk.clips.push_back(std::move(copy));
                    ++stampedCount;
                }
                st.paintLastStampedBeat = slotB;
            }
            if (stampedCount > 0)
            {
                st.dragValueHudText = "Paint @ b" + juce::String(st.paintLastStampedBeat, 1);
                st.dragValueHudPos = pt;
                comp.markProjectDirty();
                comp.repaint();
            }
        }
        return;
    }

    const auto [tIdx, cIdx] = findClipById(comp.timeline, st.selectedClipId);
    if (tIdx < 0 || cIdx < 0) return;

    auto& clip = comp.timeline.tracks[static_cast<size_t>(tIdx)].clips[static_cast<size_t>(cIdx)];
    const double curBeat = lay.xToBeat(pt.x);
    const double delta = curBeat - st.dragStartBeat;

    if (st.dragKind == TimelineUiState::DragKind::DrawNewClip)
    {
        const double snappedEnd = std::max(st.dragOrigStart + 0.5, mimo::data::TimelineProject::snapBeat(curBeat, snapGrid));
        clip.lengthBeats = snappedEnd - st.dragOrigStart;
        st.dragValueHudText = "Len: " + juce::String(clip.lengthBeats, 1) + " b";
        st.dragValueHudPos = pt;
        comp.markProjectDirty();
        comp.repaint();
        return;
    }

    if (st.dragKind == TimelineUiState::DragKind::MoveClip)
    {
        const double newStart = mimo::data::TimelineProject::snapBeat(std::max(0.0, st.dragOrigStart + delta), snapGrid);
        const double stepDelta = newStart - clip.startBeat;
        if (std::abs(stepDelta) > 1e-5)
        {
            if (st.selectedClipIds.size() > 1)
            {
                for (auto& trk : comp.timeline.tracks)
                    for (auto& mc : trk.clips)
                        if (st.isClipSelected(mc.id))
                            mc.startBeat = std::max(0.0, mc.startBeat + stepDelta);
            }
            else
            {
                clip.startBeat = newStart;
            }
        }

        // Trasferimento verticale tra tracce compatibili se singola clip
        if (st.selectedClipIds.size() <= 1)
        {
            for (const auto& row : lay.rows)
            {
                if (row.trackIdx != tIdx && row.laneRect.contains(pt))
                {
                    auto& dstTrk = comp.timeline.tracks[static_cast<size_t>(row.trackIdx)];
                    const bool compat = (clip.type == mimo::data::TimelineClip::Type::Audio) == (dstTrk.kind == mimo::data::TimelineTrack::Kind::AudioMic);
                    if (compat || dstTrk.kind == mimo::data::TimelineTrack::Kind::GroupBus)
                    {
                        auto moved = std::move(clip);
                        comp.timeline.tracks[static_cast<size_t>(tIdx)].clips.erase(
                            comp.timeline.tracks[static_cast<size_t>(tIdx)].clips.begin() + cIdx);
                        moved.colour = dstTrk.colour;
                        dstTrk.clips.push_back(std::move(moved));
                        st.dragTrackIdx = row.trackIdx;
                        break;
                    }
                }
            }
        }

        st.dragValueHudText = "Start: b" + juce::String(newStart, 1);
        st.dragValueHudPos = pt;
        comp.markProjectDirty();
        comp.repaint();
    }
    else if (st.dragKind == TimelineUiState::DragKind::DragClipGain)
    {
        const float dy = (st.dragStartPt.y - pt.y) * 0.015f;
        clip.gain = juce::jlimit(0.05f, 2.0f, st.dragOrigFloat + dy);
        st.dragValueHudText = "Gain: " + formatDbHud(clip.gain);
        st.dragValueHudPos = pt;
        comp.markProjectDirty();
        comp.repaint();
    }
    else if (st.dragKind == TimelineUiState::DragKind::TrimRight)
    {
        const double rawEnd = std::max(clip.startBeat + 0.25, st.dragOrigStart + st.dragOrigLen + delta);
        const double snappedEnd = mimo::data::TimelineProject::snapBeat(rawEnd, snapGrid);
        clip.lengthBeats = std::max(0.25, snappedEnd - clip.startBeat);
        st.dragValueHudText = "Len: " + juce::String(clip.lengthBeats, 2) + " b";
        st.dragValueHudPos = pt;
        comp.markProjectDirty();
        comp.repaint();
    }
    else if (st.dragKind == TimelineUiState::DragKind::TrimLeft)
    {
        const double maxStart = st.dragOrigStart + st.dragOrigLen - 0.25;
        const double newStart = juce::jlimit(0.0, maxStart,
            mimo::data::TimelineProject::snapBeat(st.dragOrigStart + delta, snapGrid));
        const double shift = newStart - st.dragOrigStart;
        clip.startBeat = newStart;
        clip.lengthBeats = std::max(0.25, st.dragOrigLen - shift);
        clip.offsetBeats = std::max(0.0, st.dragOrigOffset + shift);
        st.dragValueHudText = "Start: b" + juce::String(clip.startBeat, 2);
        st.dragValueHudPos = pt;
        comp.markProjectDirty();
        comp.repaint();
    }
    else if (st.dragKind == TimelineUiState::DragKind::SlipClip)
    {
        if (clip.type == mimo::data::TimelineClip::Type::Audio)
        {
            clip.offsetBeats = std::max(0.0, st.dragOrigOffset - delta);
            st.dragValueHudText = "Slip: " + juce::String(clip.offsetBeats, 2) + " b";
        }
        else if (clip.type == mimo::data::TimelineClip::Type::Midi &&
                 st.slipOrigNoteStarts.size() == clip.midiNotes.size())
        {
            const double shift = (snapGrid > 0.0) ? (std::round(delta / snapGrid) * snapGrid) : delta;
            const double len = std::max(0.25, clip.lengthBeats);
            for (size_t i = 0; i < clip.midiNotes.size(); ++i)
            {
                double s = std::fmod(st.slipOrigNoteStarts[i] + shift, len);
                if (s < 0.0) s += len;
                clip.midiNotes[i].startBeat = s;
            }
            comp.timeline.syncLinkedPatternFrom(clip.id);
            st.dragValueHudText = "Slip MIDI: " + juce::String(shift, 2) + " b";
        }
        st.dragValueHudPos = pt;
        comp.markProjectDirty();
        comp.repaint();
    }
    else if (st.dragKind == TimelineUiState::DragKind::FadeIn)
    {
        clip.fadeInBeats = juce::jlimit(0.0, clip.lengthBeats * 0.5, st.dragOrigFade + std::max(0.0, curBeat - clip.startBeat));
        st.dragValueHudText = "Fade In: " + juce::String(clip.fadeInBeats, 2) + " b";
        st.dragValueHudPos = pt;
        comp.markProjectDirty();
        comp.repaint();
    }
    else if (st.dragKind == TimelineUiState::DragKind::FadeOut)
    {
        const double fromEnd = (clip.startBeat + clip.lengthBeats) - curBeat;
        clip.fadeOutBeats = juce::jlimit(0.0, clip.lengthBeats * 0.5, fromEnd);
        st.dragValueHudText = "Fade Out: " + juce::String(clip.fadeOutBeats, 2) + " b";
        st.dragValueHudPos = pt;
        comp.markProjectDirty();
        comp.repaint();
    }
}

void TimelineView::handleMouseUp(MainComponent& comp, const juce::Point<float>& pt)
{
    auto& st = uiState();
    if (TimelinePickerDock::isDraggingModule())
    {
        const auto lay = buildLayout(comp, st);
        TimelinePickerDock::handleMouseUp(comp, lay, st, pt);
    }
    TimelineInspectorDock::handleMouseUp(comp);
    TimelineMixerDrawer::handleMouseUp(comp);
    if (st.auditionPitch >= 0 && st.auditionNodeId.isNotEmpty())
    {
        comp.audioEngine.triggerTimelinePreviewNote(st.auditionNodeId, st.auditionPitch, 0.0f, false);
        st.auditionPitch = -1;
        st.auditionNodeId.clear();
    }
    st.pianoRollMarqueeActive = false;
    st.pianoRollVelRampActive = false;
    st.dragOrigMultiNotes.clear();
    st.dragOrigMultiNoteLens.clear();
    st.dragKind = TimelineUiState::DragKind::None;
    st.marqueeActive = false;
    st.dragValueHudText.clear();
    st.paintTemplateClipId.clear();
    st.slipOrigNoteStarts.clear();
    st.dragTrackIdx = -1;
    st.dragLaneIdx = -1;
    st.dragPointIdx = -1;
    st.dragNoteIdx = -1;
    comp.repaint();
}

void TimelineView::handleMouseDoubleClick(MainComponent& comp, const juce::Point<float>& pt, const juce::MouseEvent&)
{
    auto& st = uiState();
    const auto lay = buildLayout(comp, st);

    if (lay.minimapRect.contains(pt))
    {
        zoomToFitSong(comp);
        return;
    }

    if (lay.rulerRect.contains(pt) && pt.y <= lay.rulerRect.getY() + 18.0f)
    {
        const double bAt = lay.xToBeat(pt.x);
        for (const auto& sec : comp.timeline.sections)
        {
            if (bAt >= sec.startBeat && bAt <= sec.startBeat + sec.lengthBeats)
            {
                auto& tr = comp.audioEngine.getGlobalTransport();
                const int bpb = std::max(1, tr.getTimeSigNum());
                const int sBar = std::max(1, static_cast<int>(std::round(sec.startBeat / bpb)) + 1);
                const int eBar = std::max(sBar + 1, sBar + static_cast<int>(std::round(sec.lengthBeats / bpb)));
                tr.setLoopRangeBars(sBar, eBar);
                if (!tr.getSnapshot().loopEnabled) tr.toggleLoop();
                tr.seekToBeat(sec.startBeat);
                comp.repaint();
                return;
            }
        }
    }

    // Double-click reset su Volume & Pan negli Header (UX_SYSTEM Profilo B)
    if (lay.headerColRect.contains(pt))
    {
        for (const auto& row : lay.rows)
        {
            auto& trk = comp.timeline.tracks[static_cast<size_t>(row.trackIdx)];
            if (row.volSlider.expanded(2.0f, 3.0f).contains(pt))
            {
                pushUndoState(comp);
                trk.volume = 1.0f;
                comp.pushTrackMixToSongMixer(trk);
                comp.markProjectDirty(); comp.repaint(); return;
            }
            if (!row.panSlider.isEmpty() && row.panSlider.expanded(2.0f, 3.0f).contains(pt))
            {
                pushUndoState(comp);
                trk.pan = 0.0f;
                comp.pushTrackMixToSongMixer(trk);
                comp.markProjectDirty(); comp.repaint(); return;
            }
        }
    }

    if (st.detailOpen && lay.detailRect.contains(pt))
    {
        handleDetailMouseDoubleClick(comp, lay, st, pt);
        return;
    }

    if (lay.gridRect.contains(pt))
    {
        for (const auto& row : lay.rows)
        {
            const auto& trk = comp.timeline.tracks[static_cast<size_t>(row.trackIdx)];
            if (!row.laneRect.contains(pt)) continue;
            for (const auto& clip : trk.clips)
            {
                if (computeClipRect(lay, row, clip).contains(pt))
                {
                    st.selectSingleClip(clip.id);
                    st.detailClipId = clip.id;
                    st.bottomTab = TimelineBottomTab::Detail;
                    st.detailOpen = true;
                    comp.repaint();
                    return;
                }
            }
        }
    }
}

void TimelineView::handleMouseWheel(MainComponent& comp, const juce::Point<float>& pt,
                                    const juce::MouseWheelDetails& wheel, bool ctrlDown, bool shiftDown, bool altDown)
{
    auto& st = uiState();
    const auto lay = buildLayout(comp, st);

    if (st.dragKind == TimelineUiState::DragKind::MoveAutoPoint)
    {
        const float step = (wheel.deltaY >= 0.0f) ? 0.5f : -0.5f;
        st.autoSoftRadiusBeats = juce::jlimit(0.0f, 8.0f, st.autoSoftRadiusBeats + step);
        const double snapGrid = comp.timeline.effectiveSnapGrid(lay.pixelsPerBeat, altDown);
        applyProportionalAutoMove(comp, lay, st, st.lastMousePos, snapGrid);
        return;
    }

    if (st.detailOpen && st.bottomTab == TimelineBottomTab::Mixer && lay.detailRect.contains(pt))
    {
        if (TimelineMixerDrawer::handleMouseWheel(comp, lay, st, pt, wheel))
            return;
    }

    if (altDown && lay.gridRect.contains(pt))
    {
        for (const auto& row : lay.rows)
        {
            for (const auto& sub : row.autoLanes)
            {
                if (sub.curveRect.contains(pt))
                {
                    const float step = (wheel.deltaY >= 0.0f) ? 0.5f : -0.5f;
                    st.autoSoftRadiusBeats = juce::jlimit(0.0f, 8.0f, st.autoSoftRadiusBeats + step);
                    comp.showProjectToast("Zona morbida automazione: ±" + juce::String(st.autoSoftRadiusBeats, 1) + " beat");
                    comp.repaint();
                    return;
                }
            }
        }
    }

    if (TimelineInspectorDock::handleMouseWheel(comp, lay, st, pt, wheel))
        return;
    if (TimelinePickerDock::handleMouseWheel(comp, lay, st, pt, wheel))
        return;

    if (st.detailOpen && st.bottomTab == TimelineBottomTab::Detail && lay.detailRect.contains(pt))
    {
        if (handleDetailWheel(comp, lay, st, pt, wheel, ctrlDown, shiftDown, altDown))
            return;
    }

    if (ctrlDown)
    {
        const double beatUnderMouse = lay.xToBeat(pt.x);
        const double factor = (wheel.deltaY >= 0.0f) ? 1.18 : (1.0 / 1.18);
        st.pixelsPerBeat = juce::jlimit(8.0, 180.0, st.pixelsPerBeat * factor);
        const float relX = std::max(0.0f, pt.x - lay.gridRect.getX());
        st.scrollBeat = std::max(0.0, beatUnderMouse - static_cast<double>(relX) / st.pixelsPerBeat);
        comp.repaint();
        return;
    }

    if (shiftDown || std::abs(wheel.deltaX) > std::abs(wheel.deltaY))
    {
        const double delta = (std::abs(wheel.deltaX) > 0.001f ? -wheel.deltaX : -wheel.deltaY) * 8.0;
        st.scrollBeat = std::max(0.0, st.scrollBeat + delta);
        comp.repaint();
        return;
    }

    const float maxScrollY = std::max(0.0f, lay.totalContentHeight - lay.gridRect.getHeight());
    st.scrollY = juce::jlimit(0.0f, maxScrollY, st.scrollY - wheel.deltaY * 42.0f);
    comp.repaint();
}

} // namespace mimo
