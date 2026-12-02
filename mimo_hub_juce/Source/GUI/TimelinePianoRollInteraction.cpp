#include "TimelinePianoRoll.h"
#include "TimelineView.h"
#include "MainComponent.h"
#include "MiMOLookAndFeel.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace mimo
{

void TimelinePianoRoll::stopAudition(MainComponent& comp, TimelineUiState& st)
{
    if (st.auditionPitch >= 0 && st.auditionNodeId.isNotEmpty())
        comp.audioEngine.triggerTimelinePreviewNote(st.auditionNodeId, st.auditionPitch, 0.0f, false);
    st.auditionPitch = -1;
    st.auditionNodeId.clear();
}

void TimelinePianoRoll::auditionPitch(MainComponent& comp, TimelineUiState& st, const mimo::data::TimelineTrack* trk,
                                      int pitch, float velocity)
{
    if (trk == nullptr || trk->nodeId.isEmpty()) return;
    if (st.auditionPitch == pitch && st.auditionNodeId == trk->nodeId) return;
    stopAudition(comp, st);
    st.auditionNodeId = trk->nodeId;
    st.auditionPitch = pitch;
    comp.audioEngine.triggerTimelinePreviewNote(trk->nodeId, pitch, velocity, true);
}

bool TimelinePianoRoll::handleMouseMove(MainComponent& comp, const TimelineLayout&, TimelineUiState& st,
                                        const juce::Rectangle<float>& r, const juce::Rectangle<float>& head,
                                        const mimo::data::TimelineTrack*, const mimo::data::TimelineClip* clip,
                                        const juce::Point<float>& pt)
{
    if (clip == nullptr) return false;
    const auto m = PrLayout::build(r, head);
    juce::MouseCursor cur = juce::MouseCursor::NormalCursor;
    auto tipPill = [&](const juce::Rectangle<float>& box, const char* txt) -> bool {
        if (!box.isEmpty() && box.contains(pt)) { st.hoveredTip = txt; st.hoveredTipRect = box; cur = juce::MouseCursor::PointingHandCursor; return true; }
        return false;
    };

    if (tipPill(m.btnDraw,   "Disegna Note (Click griglia, trascina durata, Click dx cancella)")) {}
    else if (tipPill(m.btnSelect, "Seleziona & Sposta Note (Trascina rettangolo Marquee)")) {}
    else if (tipPill(m.btnSlice,  "Taglia Note alla griglia Snap")) {}
    else if (tipPill(m.btnMute,   "Silenzia / Riattiva Note")) {}
    else if (tipPill(m.btnSnap,   "Griglia Snap Piano Roll (Shift+Drag disattiva temporaneamente)")) {}
    else if (tipPill(m.btnGhost,  "Mostra note fantasma delle altre tracce MIDI")) {}
    else if (tipPill(m.btnFold,   "Fold: mostra solo le note della scala del progetto")) {}
    else if (tipPill(m.btnTransform, "Menu Trasformazioni (Quantize, Strum, Humanize, Invert, Reverse...)")) {}
    else if (tipPill(m.btnZoomOut,  "Zoom Orizzontale Out (Ctrl+Rotella)")) {}
    else if (tipPill(m.btnZoomFit,  "Adatta tutta la clip in larghezza e altezza [F]")) {}
    else if (tipPill(m.btnZoomIn,   "Zoom Orizzontale In (Ctrl+Rotella)")) {}
    else if (tipPill(m.btnVZoomOut, "Riduci Zoom Verticale (Alt+Rotella)")) {}
    else if (tipPill(m.btnVZoomIn,  "Aumenta Zoom Verticale (Alt+Rotella)")) {}
    else if (tipPill(m.btnExpand,   "Espandi / Riduci altezza Piano Roll")) {}
    else if (tipPill(m.btnClose,    "Chiudi Editor Dettaglio [Esc]")) {}
    else if (m.ruler.contains(pt))
    {
        cur = juce::MouseCursor::IBeamCursor;
        st.hoveredTip = "Click/Drag Oriz: sposta Playhead | Drag Vert: Zoom Orizzontale | Doppio Click: Fit";
        st.hoveredTipRect = m.ruler;
    }
    else if (m.keyCol.contains(pt))
    {
        const auto trSnap = comp.audioEngine.getGlobalTransport().getSnapshot();
        const auto pitches = buildVisiblePitchList(st, trSnap.projectKeyRoot, trSnap.projectScaleIdx);
        const float rowH = m.grid.getHeight() / static_cast<float>(std::max<size_t>(1, pitches.size()));
        const int rowIdx = juce::jlimit(0, static_cast<int>(pitches.size()) - 1, static_cast<int>((pt.y - m.grid.getY()) / rowH));
        st.pianoRollHoverPitch = pitches[static_cast<size_t>(rowIdx)];
        cur = juce::MouseCursor::PointingHandCursor;
        st.hoveredTip = "Click/Trascina: ascolta note | Doppio Click: seleziona tutte le note di questa altezza | Rotella: Zoom V";
        st.hoveredTipRect = m.keyCol;
    }
    else if (m.hScroll.expanded(0.0f, 3.0f).contains(pt))
    {
        const double clipLen = std::max(1.0, clip->lengthBeats);
        const double pxPerBeat = computePrPxPerBeat(st, m.grid.getWidth(), clipLen);
        const auto thumb = computeHScrollThumb(m, st, clipLen, pxPerBeat);
        cur = (std::abs(pt.x - thumb.getX()) <= 6.0f || std::abs(pt.x - thumb.getRight()) <= 6.0f)
                  ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::DraggingHandCursor;
        st.hoveredTip = "Barra Orizzontale: trascina per scorrere o afferra i bordi per fare Zoom";
        st.hoveredTipRect = m.hScroll;
    }
    else if (m.vScroll.expanded(3.0f, 0.0f).contains(pt))
    {
        cur = juce::MouseCursor::UpDownResizeCursor;
        st.hoveredTip = "Scorri ottave verticalmente (le tacche mostrano dove si trovano le note)";
        st.hoveredTipRect = m.vScroll;
    }
    else if (m.velLane.contains(pt))
    {
        cur = juce::MouseCursor::UpDownResizeCursor;
        st.hoveredTip = "Trascina: modifica Velocity | Shift+Drag: Rampa lineare | Rotella: ±5%";
        st.hoveredTipRect = m.velLane;
    }
    else if (m.grid.contains(pt))
    {
        const auto trSnap = comp.audioEngine.getGlobalTransport().getSnapshot();
        const auto pitches = buildVisiblePitchList(st, trSnap.projectKeyRoot, trSnap.projectScaleIdx);
        const float rowH = m.grid.getHeight() / static_cast<float>(std::max<size_t>(1, pitches.size()));
        const int rowIdx = juce::jlimit(0, static_cast<int>(pitches.size()) - 1, static_cast<int>((pt.y - m.grid.getY()) / rowH));
        st.pianoRollHoverPitch = pitches[static_cast<size_t>(rowIdx)];

        const double clipLen = std::max(1.0, clip->lengthBeats);
        const double pxPerBeat = computePrPxPerBeat(st, m.grid.getWidth(), clipLen);
        const double scrollBeat = clampPrScrollBeat(st.pianoRollScrollBeat, m.grid.getWidth(), pxPerBeat, clipLen);
        const double rawBeat = scrollBeat + static_cast<double>(pt.x - m.grid.getX()) / pxPerBeat;
        const double snapStep = resolvePrSnapBeats(comp, st);
        st.pianoRollHoverBeat = (snapStep > 0.0) ? std::max(0.0, std::floor(rawBeat / snapStep) * snapStep) : std::max(0.0, rawBeat);

        const auto hit = findHitNote(*clip, st, m, pitches, scrollBeat, pxPerBeat, pt);
        st.pianoRollHoverNoteId = hit.noteId;
        st.pianoRollHoverEdge = hit.edge;

        if (hit.noteIdx >= 0)
        {
            if (st.pianoRollTool == PianoRollTool::Slice)
                cur = juce::MouseCursor::CrosshairCursor;
            else if (st.pianoRollTool == PianoRollTool::Mute)
                cur = juce::MouseCursor::PointingHandCursor;
            else
                cur = (hit.edge == 1 || hit.edge == 3) ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::DraggingHandCursor;
            st.hoveredTip = "Trascina nota | Bordi: ridimensiona | Alt+Drag: duplica | Shift: snap off | Click dx: cancella";
        }
        else
        {
            cur = (st.pianoRollTool == PianoRollTool::Select) ? juce::MouseCursor::NormalCursor : juce::MouseCursor::CrosshairCursor;
            st.hoveredTip = "Click: crea nota | Ctrl/Shift+Drag: selezione area | Rotella/Ctrl/Alt: scorri & zoom";
        }
        st.hoveredTipRect = m.grid;
    }

    comp.setMouseCursor(cur);
    comp.repaint();
    return true;
}

bool TimelinePianoRoll::handleMouseDown(MainComponent& comp, const TimelineLayout&, TimelineUiState& st,
                                        const juce::Rectangle<float>& r, const juce::Rectangle<float>& head,
                                        mimo::data::TimelineTrack* trk, mimo::data::TimelineClip* clip,
                                        const juce::Point<float>& pt, const juce::MouseEvent& e)
{
    if (clip == nullptr) return true;
    const auto m = PrLayout::build(r, head);
    syncPianoRollClipView(st, *clip);
    const double clipLen = std::max(1.0, clip->lengthBeats);
    const double pxPerBeat = computePrPxPerBeat(st, m.grid.getWidth(), clipLen);
    st.pianoRollScrollBeat = clampPrScrollBeat(st.pianoRollScrollBeat, m.grid.getWidth(), pxPerBeat, clipLen);
    auto prBeatToX = [&](double beat) -> float { return m.grid.getX() + static_cast<float>((beat - st.pianoRollScrollBeat) * pxPerBeat); };
    auto prXToBeat = [&](float x) -> double { return st.pianoRollScrollBeat + static_cast<double>(x - m.grid.getX()) / pxPerBeat; };

    if (m.btnClose.contains(pt))     { st.detailOpen = false; TimelineView::saveLayoutPreferences(comp); comp.repaint(); return true; }
    if (m.btnExpand.contains(pt))    { st.pianoRollExpanded = !st.pianoRollExpanded; TimelineView::saveLayoutPreferences(comp); comp.repaint(); return true; }
    if (m.btnDraw.contains(pt))      { st.pianoRollTool = PianoRollTool::Draw; comp.repaint(); return true; }
    if (m.btnSelect.contains(pt))    { st.pianoRollTool = PianoRollTool::Select; comp.repaint(); return true; }
    if (m.btnSlice.contains(pt))     { st.pianoRollTool = PianoRollTool::Slice; comp.repaint(); return true; }
    if (m.btnMute.contains(pt))      { st.pianoRollTool = PianoRollTool::Mute; comp.repaint(); return true; }
    if (m.btnSnap.contains(pt))      { showPrSnapPopup(comp, st, comp.localPointToGlobal(m.btnSnap.getBottomLeft())); return true; }
    if (m.btnTransform.contains(pt)) { showTransformPopup(comp, st, clip->id, comp.localPointToGlobal(m.btnTransform.getBottomLeft())); return true; }
    if (m.btnGhost.contains(pt))     { st.ghostNotesEnabled = !st.ghostNotesEnabled; TimelineView::saveLayoutPreferences(comp); comp.repaint(); return true; }
    if (m.btnFold.contains(pt))      { st.scaleFoldEnabled = !st.scaleFoldEnabled; TimelineView::saveLayoutPreferences(comp); comp.repaint(); return true; }
    if (m.btnZoomFit.contains(pt))   { fitPianoRollView(st, *clip); comp.repaint(); return true; }
    if (m.btnVZoomOut.contains(pt) || m.btnVZoomIn.contains(pt))
    {
        const int delta = m.btnVZoomIn.contains(pt) ? -4 : 4;
        const int mid = st.pianoRollLowNote + st.pianoRollVisibleSemis / 2;
        st.pianoRollVisibleSemis = juce::jlimit(8, 48, st.pianoRollVisibleSemis + delta);
        st.pianoRollLowNote = juce::jlimit(12, std::max(12, 108 - st.pianoRollVisibleSemis), mid - st.pianoRollVisibleSemis / 2);
        TimelineView::saveLayoutPreferences(comp); comp.repaint(); return true;
    }
    if (m.btnZoomOut.contains(pt) || m.btnZoomIn.contains(pt))
    {
        const double nextPx = m.btnZoomIn.contains(pt) ? std::max(pxPerBeat, 20.0) * 1.32 : (pxPerBeat / 1.32);
        const double fitPx = static_cast<double>(m.grid.getWidth()) / clipLen;
        st.pianoRollPixelsPerBeat = (nextPx <= fitPx * 1.04) ? 0.0 : juce::jlimit(16.0, 360.0, nextPx);
        st.pianoRollScrollBeat = clampPrScrollBeat(st.pianoRollScrollBeat, m.grid.getWidth(),
                                                   computePrPxPerBeat(st, m.grid.getWidth(), clipLen), clipLen);
        comp.repaint(); return true;
    }

    if (m.ruler.contains(pt))
    {
        const double relBeat = juce::jlimit(0.0, clipLen, prXToBeat(pt.x));
        comp.audioEngine.getGlobalTransport().seekToBeat(clip->startBeat + relBeat);
        st.dragKind = TimelineUiState::DragKind::ScrubDetailRuler;
        st.dragStartPt = pt;
        st.dragStartBeat = relBeat;
        st.dragOrigPxPerBeat = pxPerBeat;
        st.dragOrigStart = st.pianoRollScrollBeat;
        comp.repaint(); return true;
    }

    const auto trSnap = comp.audioEngine.getGlobalTransport().getSnapshot();
    const auto pitches = buildVisiblePitchList(st, trSnap.projectKeyRoot, trSnap.projectScaleIdx);
    const float rowH = m.grid.getHeight() / static_cast<float>(std::max<size_t>(1, pitches.size()));

    if (m.vScroll.expanded(3.0f, 0.0f).contains(pt))
    {
        const float rel = 1.0f - juce::jlimit(0.0f, 1.0f, (pt.y - m.vScroll.getY()) / std::max(1.0f, m.vScroll.getHeight()));
        const int vis = juce::jlimit(8, 48, st.pianoRollVisibleSemis);
        st.pianoRollLowNote = juce::jlimit(12, std::max(12, 108 - vis), juce::roundToInt(12.0f + rel * (96.0f - vis)));
        st.dragKind = TimelineUiState::DragKind::DragDetailVScrollbar;
        st.dragStartPt = pt;
        st.dragOrigLowNote = st.pianoRollLowNote;
        comp.repaint(); return true;
    }

    if (m.hScroll.expanded(0.0f, 3.0f).contains(pt))
    {
        const auto thumb = computeHScrollThumb(m, st, clipLen, pxPerBeat);
        st.dragStartPt = pt;
        st.dragOrigStart = st.pianoRollScrollBeat;
        st.dragOrigPxPerBeat = pxPerBeat;
        st.dragOrigViewSpan = static_cast<double>(m.grid.getWidth()) / std::max(1.0, pxPerBeat);
        if (std::abs(pt.x - thumb.getX()) <= 6.0f)
            st.dragKind = TimelineUiState::DragKind::ZoomDetailHScrollLeft;
        else if (std::abs(pt.x - thumb.getRight()) <= 6.0f)
            st.dragKind = TimelineUiState::DragKind::ZoomDetailHScrollRight;
        else
        {
            if (!thumb.contains(pt))
            {
                const double rel = juce::jlimit(0.0, 1.0, static_cast<double>(pt.x - m.hScroll.getX()) / std::max(1.0f, m.hScroll.getWidth()));
                st.pianoRollScrollBeat = clampPrScrollBeat(rel * clipLen - st.dragOrigViewSpan * 0.5, m.grid.getWidth(), pxPerBeat, clipLen);
                st.dragOrigStart = st.pianoRollScrollBeat;
            }
            st.dragKind = TimelineUiState::DragKind::DragDetailHScrollbar;
        }
        comp.repaint(); return true;
    }

    if (m.keyCol.contains(pt))
    {
        const int pRow = juce::jlimit(0, static_cast<int>(pitches.size()) - 1, static_cast<int>((pt.y - m.grid.getY()) / rowH));
        auditionPitch(comp, st, trk, pitches[static_cast<size_t>(pRow)], 0.88f);
        st.dragKind = TimelineUiState::DragKind::AuditionDetailKeyboard;
        comp.repaint(); return true;
    }

    if (m.velLane.contains(pt))
    {
        TimelineView::pushUndoState(comp);
        const float v = juce::jlimit(0.05f, 1.0f, (m.velLane.getBottom() - 3.0f - pt.y) / std::max(8.0f, m.velLane.getHeight() - 8.0f));
        if (e.mods.isShiftDown())
        {
            st.pianoRollVelRampActive = true;
            st.pianoRollVelRampStart = pt;
            st.pianoRollVelRampEnd = pt;
            st.dragKind = TimelineUiState::DragKind::RampDetailVelocity;
            comp.repaint(); return true;
        }

        auto hitStem = [&](bool selectedOnly) -> int {
            for (int nIdx = static_cast<int>(clip->midiNotes.size()) - 1; nIdx >= 0; --nIdx)
            {
                const auto& mn = clip->midiNotes[static_cast<size_t>(nIdx)];
                if (selectedOnly && !st.isNoteSelected(mn.id)) continue;
                if (std::abs(pt.x - (prBeatToX(mn.startBeat) + 4.0f)) <= 8.0f) return nIdx;
            }
            return -1;
        };
        int hitIdx = hitStem(true);
        if (hitIdx < 0) hitIdx = hitStem(false);
        if (hitIdx >= 0)
        {
            auto& mn = clip->midiNotes[static_cast<size_t>(hitIdx)];
            if (!st.isNoteSelected(mn.id)) st.selectSingleNote(mn.id);
            st.dragNoteIdx = hitIdx;
            st.dragKind = TimelineUiState::DragKind::DragDetailVelocity;
            mn.velocity = v;
            st.dragValueHudText = "Vel: " + juce::String(juce::roundToInt(v * 127.0f)) + " (" + juce::String(juce::roundToInt(v * 100.0f)) + "%)";
            st.dragValueHudPos = pt;
            comp.timeline.syncLinkedPatternFrom(clip->id);
            comp.markProjectDirty(); comp.repaint(); return true;
        }
        st.dragKind = TimelineUiState::DragKind::BrushDetailVelocity;
        st.dragStartPt = pt;
        return true;
    }

    if (!m.grid.contains(pt)) return true;

    const double snapStep = resolvePrSnapBeats(comp, st);
    const double rawBeat = prXToBeat(pt.x);
    auto snapFn = [&](double b) -> double { return (!e.mods.isShiftDown() && snapStep > 0.0) ? (std::round(b / snapStep) * snapStep) : b; };
    const auto hit = findHitNote(*clip, st, m, pitches, st.pianoRollScrollBeat, pxPerBeat, pt);

    if (e.mods.isMiddleButtonDown() || (e.mods.isAltDown() && hit.noteIdx < 0 && !e.mods.isRightButtonDown()))
    {
        st.dragKind = TimelineUiState::DragKind::PanDetailPianoRoll;
        st.dragStartPt = pt;
        st.dragOrigStart = st.pianoRollScrollBeat;
        st.pianoRollPanStartLowNote = static_cast<float>(st.pianoRollLowNote);
        return true;
    }

    if (e.mods.isRightButtonDown())
    {
        if (hit.noteIdx >= 0)
        {
            TimelineView::pushUndoState(comp);
            clip->midiNotes.erase(clip->midiNotes.begin() + hit.noteIdx);
            st.selectedNoteIds.erase(std::remove(st.selectedNoteIds.begin(), st.selectedNoteIds.end(), hit.noteId), st.selectedNoteIds.end());
            if (st.selectedNoteId == hit.noteId) st.selectedNoteId = 0;
            st.dragKind = TimelineUiState::DragKind::EraseDetailNotes;
            comp.timeline.syncLinkedPatternFrom(clip->id);
            comp.markProjectDirty(); comp.repaint(); return true;
        }
        const int pRow = juce::jlimit(0, static_cast<int>(pitches.size()) - 1, static_cast<int>((pt.y - m.grid.getY()) / rowH));
        showGridContextMenu(comp, st, clip->id, std::max(0.0, snapFn(rawBeat)), pitches[static_cast<size_t>(pRow)], comp.localPointToGlobal(pt));
        return true;
    }

    if (hit.noteIdx >= 0)
    {
        auto& mn = clip->midiNotes[static_cast<size_t>(hit.noteIdx)];
        if (st.pianoRollTool == PianoRollTool::Mute)
        {
            TimelineView::pushUndoState(comp);
            const bool targetMute = !mn.muted;
            if (st.isNoteSelected(mn.id))
            {
                for (auto& s : clip->midiNotes)
                    if (st.isNoteSelected(s.id)) s.muted = targetMute;
            }
            else mn.muted = targetMute;
            comp.timeline.syncLinkedPatternFrom(clip->id);
            comp.markProjectDirty(); comp.repaint(); return true;
        }
        if (st.pianoRollTool == PianoRollTool::Slice)
        {
            const double splitAt = snapFn(rawBeat);
            if (splitAt > mn.startBeat + 0.0625 && splitAt < mn.startBeat + mn.lengthBeats - 0.0625)
            {
                TimelineView::pushUndoState(comp);
                const double origEnd = mn.startBeat + mn.lengthBeats;
                mn.lengthBeats = splitAt - mn.startBeat;
                auto rightN = mn;
                rightN.id = comp.timeline.allocateUid();
                rightN.startBeat = splitAt;
                rightN.lengthBeats = origEnd - splitAt;
                clip->midiNotes.push_back(rightN);
                st.selectSingleNote(rightN.id);
                comp.timeline.syncLinkedPatternFrom(clip->id);
                comp.markProjectDirty(); comp.repaint();
            }
            return true;
        }
        if (e.mods.isShiftDown() && hit.edge == 2)
        {
            auto it = std::find(st.selectedNoteIds.begin(), st.selectedNoteIds.end(), mn.id);
            if (it != st.selectedNoteIds.end())
            {
                st.selectedNoteIds.erase(it);
                if (st.selectedNoteId == mn.id) st.selectedNoteId = st.selectedNoteIds.empty() ? 0 : st.selectedNoteIds.back();
            }
            else { st.selectedNoteIds.push_back(mn.id); st.selectedNoteId = mn.id; }
            comp.repaint(); return true;
        }

        TimelineView::pushUndoState(comp);
        if (!st.isNoteSelected(mn.id)) st.selectSingleNote(mn.id);
        else st.selectedNoteId = mn.id;
        st.pianoRollLastNoteLen = mn.lengthBeats;

        if (e.mods.isAltDown() && hit.edge == 2)
        {
            std::vector<mimo::data::TimelineMidiNote> clones;
            uint64_t newAnchorId = 0;
            for (const auto& sn : clip->midiNotes)
            {
                if (!st.isNoteSelected(sn.id)) continue;
                auto cp = sn;
                cp.id = comp.timeline.allocateUid();
                if (sn.id == mn.id) newAnchorId = cp.id;
                clones.push_back(cp);
            }
            st.selectedNoteIds.clear();
            for (const auto& cp : clones)
            {
                st.selectedNoteIds.push_back(cp.id);
                clip->midiNotes.push_back(cp);
                if (cp.id == newAnchorId) st.dragNoteIdx = static_cast<int>(clip->midiNotes.size()) - 1;
            }
            st.selectedNoteId = newAnchorId;
        }
        else st.dragNoteIdx = hit.noteIdx;

        auto& anchorN = clip->midiNotes[static_cast<size_t>(st.dragNoteIdx)];
        st.dragStartBeat = rawBeat;
        st.dragOrigStart = anchorN.startBeat;
        st.dragOrigLen = anchorN.lengthBeats;
        st.dragOrigNotePitch = anchorN.pitch;
        st.dragOrigMultiNotes.clear();
        st.dragOrigMultiNoteLens.clear();
        for (const auto& sn : clip->midiNotes)
        {
            if (st.isNoteSelected(sn.id))
            {
                st.dragOrigMultiNotes.push_back({ sn.id, sn.startBeat, sn.pitch });
                st.dragOrigMultiNoteLens.push_back({ sn.id, sn.startBeat, sn.lengthBeats });
            }
        }
        st.dragKind = (hit.edge == 1) ? TimelineUiState::DragKind::ResizeDetailNoteLeft
                                      : ((hit.edge == 3) ? TimelineUiState::DragKind::ResizeDetailNote
                                                         : TimelineUiState::DragKind::DragDetailNote);
        auditionPitch(comp, st, trk, anchorN.pitch, anchorN.velocity);
        comp.repaint(); return true;
    }

    if (st.pianoRollTool == PianoRollTool::Select || e.mods.isCtrlDown() || e.mods.isShiftDown())
    {
        if (!e.mods.isShiftDown()) { st.selectedNoteId = 0; st.selectedNoteIds.clear(); }
        st.pianoRollMarqueeActive = true;
        st.pianoRollMarqueeStart = st.pianoRollMarqueeEnd = pt;
        st.dragKind = TimelineUiState::DragKind::MarqueeDetailNotes;
        comp.repaint(); return true;
    }
    if (st.pianoRollTool != PianoRollTool::Draw) return true;

    TimelineView::pushUndoState(comp);
    const int pRow = juce::jlimit(0, static_cast<int>(pitches.size()) - 1, static_cast<int>((pt.y - m.grid.getY()) / rowH));
    const double floorSnap = (snapStep > 0.0) ? (std::floor(rawBeat / snapStep) * snapStep) : rawBeat;
    mimo::data::TimelineMidiNote newNote;
    newNote.id = comp.timeline.allocateUid();
    newNote.pitch = pitches[static_cast<size_t>(pRow)];
    newNote.startBeat = juce::jlimit(0.0, std::max(0.0, clipLen - 0.125), floorSnap);
    newNote.lengthBeats = std::max(0.125, st.pianoRollLastNoteLen);
    newNote.velocity = 0.86f;
    st.selectSingleNote(newNote.id);
    clip->midiNotes.push_back(newNote);
    st.dragNoteIdx = static_cast<int>(clip->midiNotes.size()) - 1;
    st.dragKind = TimelineUiState::DragKind::ResizeDetailNote;
    st.dragStartBeat = rawBeat;
    st.dragOrigLen = newNote.lengthBeats;
    st.dragOrigNotePitch = newNote.pitch;
    st.dragOrigMultiNoteLens = { { newNote.id, newNote.startBeat, newNote.lengthBeats } };
    auditionPitch(comp, st, trk, newNote.pitch, newNote.velocity);
    comp.timeline.syncLinkedPatternFrom(clip->id);
    comp.markProjectDirty(); comp.repaint(); return true;
}

bool TimelinePianoRoll::handleMouseDrag(MainComponent& comp, const TimelineLayout&, TimelineUiState& st,
                                        const juce::Rectangle<float>& r, const juce::Rectangle<float>& head,
                                        mimo::data::TimelineTrack* trk, mimo::data::TimelineClip* clip,
                                        const juce::Point<float>& pt, const juce::MouseEvent& e)
{
    if (clip == nullptr) return true;
    const auto m = PrLayout::build(r, head);
    const double clipLen = std::max(1.0, clip->lengthBeats);
    const double pxPerBeat = computePrPxPerBeat(st, m.grid.getWidth(), clipLen);
    const auto trSnap = comp.audioEngine.getGlobalTransport().getSnapshot();
    const auto pitches = buildVisiblePitchList(st, trSnap.projectKeyRoot, trSnap.projectScaleIdx);
    const float rowH = m.grid.getHeight() / static_cast<float>(std::max<size_t>(1, pitches.size()));
    const bool freeSnap = e.mods.isShiftDown();
    const double snapStep = freeSnap ? 0.0 : resolvePrSnapBeats(comp, st);
    const double curBeat = st.pianoRollScrollBeat + static_cast<double>(pt.x - m.grid.getX()) / pxPerBeat;

    if (st.dragKind == TimelineUiState::DragKind::ScrubDetailRuler || st.dragKind == TimelineUiState::DragKind::ZoomDetailRuler)
    {
        const float dx = std::abs(pt.x - st.dragStartPt.x), dy = pt.y - st.dragStartPt.y;
        if (st.dragKind == TimelineUiState::DragKind::ScrubDetailRuler && std::abs(dy) > 6.0f && std::abs(dy) > dx * 1.25f)
            st.dragKind = TimelineUiState::DragKind::ZoomDetailRuler;
        if (st.dragKind == TimelineUiState::DragKind::ZoomDetailRuler)
        {
            const double factor = std::pow(1.012, static_cast<double>(dy));
            const double fitPx = static_cast<double>(m.grid.getWidth()) / clipLen;
            const double nextPx = st.dragOrigPxPerBeat * factor;
            st.pianoRollPixelsPerBeat = (nextPx <= fitPx * 1.03) ? 0.0 : juce::jlimit(16.0, 360.0, nextPx);
            const float relX = juce::jlimit(0.0f, m.grid.getWidth(), st.dragStartPt.x - m.grid.getX());
            st.pianoRollScrollBeat = (st.pianoRollPixelsPerBeat <= 0.0) ? 0.0
                : clampPrScrollBeat(st.dragStartBeat - static_cast<double>(relX) / st.pianoRollPixelsPerBeat, m.grid.getWidth(), st.pianoRollPixelsPerBeat, clipLen);
            st.dragValueHudText = "Zoom H: " + juce::String(juce::roundToInt(computePrPxPerBeat(st, m.grid.getWidth(), clipLen))) + " px/b";
        }
        else
        {
            const double relB = juce::jlimit(0.0, clipLen, curBeat);
            comp.audioEngine.getGlobalTransport().seekToBeat(clip->startBeat + relB);
            st.dragValueHudText = "Playhead: " + formatBarBeat(relB, trSnap.timeSigNum);
        }
        st.dragValueHudPos = pt;
        comp.repaint(); return true;
    }

    if (st.dragKind == TimelineUiState::DragKind::AuditionDetailKeyboard)
    {
        const int pRow = juce::jlimit(0, static_cast<int>(pitches.size()) - 1, static_cast<int>((pt.y - m.grid.getY()) / rowH));
        auditionPitch(comp, st, trk, pitches[static_cast<size_t>(pRow)], 0.88f);
        comp.repaint(); return true;
    }

    if (st.dragKind == TimelineUiState::DragKind::DragDetailVScrollbar)
    {
        const float rel = 1.0f - juce::jlimit(0.0f, 1.0f, (pt.y - m.vScroll.getY()) / std::max(1.0f, m.vScroll.getHeight()));
        const int vis = juce::jlimit(8, 48, st.pianoRollVisibleSemis);
        st.pianoRollLowNote = juce::jlimit(12, std::max(12, 108 - vis), juce::roundToInt(12.0f + rel * (96.0f - vis)));
        comp.repaint(); return true;
    }

    if (st.dragKind == TimelineUiState::DragKind::DragDetailHScrollbar ||
        st.dragKind == TimelineUiState::DragKind::ZoomDetailHScrollLeft ||
        st.dragKind == TimelineUiState::DragKind::ZoomDetailHScrollRight)
    {
        const double bAt = juce::jlimit(0.0, clipLen, (static_cast<double>(pt.x - m.hScroll.getX()) / std::max(1.0f, m.hScroll.getWidth())) * clipLen);
        if (st.dragKind == TimelineUiState::DragKind::DragDetailHScrollbar)
        {
            const double visB = static_cast<double>(m.grid.getWidth()) / std::max(1.0, pxPerBeat);
            const double dBeat = static_cast<double>(pt.x - st.dragStartPt.x) / std::max(1.0f, m.hScroll.getWidth()) * clipLen;
            st.pianoRollScrollBeat = clampPrScrollBeat(st.dragOrigStart + dBeat, m.grid.getWidth(), pxPerBeat, clipLen);
            st.dragValueHudText = formatBarBeat(st.pianoRollScrollBeat, trSnap.timeSigNum) + " (" + juce::String(visB, 1) + "b)";
        }
        else if (st.dragKind == TimelineUiState::DragKind::ZoomDetailHScrollLeft)
        {
            const double rightEdge = std::min(clipLen, st.dragOrigStart + st.dragOrigViewSpan);
            const double newStart = juce::jlimit(0.0, std::max(0.0, rightEdge - 1.0), bAt);
            const double newSpan = std::max(1.0, rightEdge - newStart);
            const double fitPx = static_cast<double>(m.grid.getWidth()) / clipLen;
            const double nextPx = static_cast<double>(m.grid.getWidth()) / newSpan;
            st.pianoRollPixelsPerBeat = (nextPx <= fitPx * 1.03) ? 0.0 : juce::jlimit(16.0, 360.0, nextPx);
            st.pianoRollScrollBeat = (st.pianoRollPixelsPerBeat <= 0.0) ? 0.0 : newStart;
        }
        else
        {
            const double newSpan = juce::jlimit(1.0, clipLen, bAt - st.dragOrigStart);
            const double fitPx = static_cast<double>(m.grid.getWidth()) / clipLen;
            const double nextPx = static_cast<double>(m.grid.getWidth()) / newSpan;
            st.pianoRollPixelsPerBeat = (nextPx <= fitPx * 1.03) ? 0.0 : juce::jlimit(16.0, 360.0, nextPx);
            st.pianoRollScrollBeat = clampPrScrollBeat(st.dragOrigStart, m.grid.getWidth(), computePrPxPerBeat(st, m.grid.getWidth(), clipLen), clipLen);
        }
        st.dragValueHudPos = pt;
        comp.repaint(); return true;
    }

    if (st.dragKind == TimelineUiState::DragKind::PanDetailPianoRoll)
    {
        st.pianoRollScrollBeat = clampPrScrollBeat(st.dragOrigStart - static_cast<double>(pt.x - st.dragStartPt.x) / std::max(4.0, pxPerBeat),
                                                   m.grid.getWidth(), pxPerBeat, clipLen);
        const int vis = juce::jlimit(8, 48, st.pianoRollVisibleSemis);
        st.pianoRollLowNote = juce::jlimit(12, std::max(12, 108 - vis), juce::roundToInt(st.pianoRollPanStartLowNote) + juce::roundToInt((pt.y - st.dragStartPt.y) / rowH));
        st.dragValueHudText = "Vista: " + formatBarBeat(st.pianoRollScrollBeat, trSnap.timeSigNum) + " · " + midiNoteName(st.pianoRollLowNote);
        st.dragValueHudPos = pt;
        comp.repaint(); return true;
    }

    if (st.dragKind == TimelineUiState::DragKind::EraseDetailNotes)
    {
        const auto hit = findHitNote(*clip, st, m, pitches, st.pianoRollScrollBeat, pxPerBeat, pt);
        if (hit.noteIdx >= 0)
        {
            clip->midiNotes.erase(clip->midiNotes.begin() + hit.noteIdx);
            st.selectedNoteIds.erase(std::remove(st.selectedNoteIds.begin(), st.selectedNoteIds.end(), hit.noteId), st.selectedNoteIds.end());
            comp.timeline.syncLinkedPatternFrom(clip->id);
            comp.markProjectDirty(); comp.repaint();
        }
        return true;
    }

    if (st.dragKind == TimelineUiState::DragKind::MarqueeDetailNotes)
    {
        st.pianoRollMarqueeEnd = pt;
        const auto mq = juce::Rectangle<float>::leftTopRightBottom(
            std::min(st.pianoRollMarqueeStart.x, st.pianoRollMarqueeEnd.x), std::min(st.pianoRollMarqueeStart.y, st.pianoRollMarqueeEnd.y),
            std::max(st.pianoRollMarqueeStart.x, st.pianoRollMarqueeEnd.x), std::max(st.pianoRollMarqueeStart.y, st.pianoRollMarqueeEnd.y));
        st.selectedNoteIds.clear();
        st.selectedNoteId = 0;
        for (const auto& mn : clip->midiNotes)
        {
            for (int i = 0; i < static_cast<int>(pitches.size()); ++i)
            {
                if (pitches[static_cast<size_t>(i)] != mn.pitch) continue;
                const juce::Rectangle<float> nr(m.grid.getX() + static_cast<float>((mn.startBeat - st.pianoRollScrollBeat) * pxPerBeat),
                                                m.grid.getY() + static_cast<float>(i) * rowH,
                                                std::max(6.0f, static_cast<float>(mn.lengthBeats * pxPerBeat)), rowH);
                if (mq.intersects(nr)) { st.selectedNoteIds.push_back(mn.id); st.selectedNoteId = mn.id; }
                break;
            }
        }
        comp.repaint(); return true;
    }

    if (st.dragKind == TimelineUiState::DragKind::RampDetailVelocity)
    {
        st.pianoRollVelRampEnd = pt;
        const float x1 = st.pianoRollVelRampStart.x, y1 = st.pianoRollVelRampStart.y;
        const float x2 = st.pianoRollVelRampEnd.x, y2 = st.pianoRollVelRampEnd.y;
        const float loX = std::min(x1, x2), hiX = std::max(x1, x2);
        const bool onlySel = !st.selectedNoteIds.empty();
        for (auto& mn : clip->midiNotes)
        {
            if (onlySel && !st.isNoteSelected(mn.id)) continue;
            const float vx = m.grid.getX() + static_cast<float>((mn.startBeat - st.pianoRollScrollBeat) * pxPerBeat) + 4.0f;
            if (vx >= loX - 6.0f && vx <= hiX + 6.0f)
            {
                const float t = (std::abs(x2 - x1) > 2.0f) ? juce::jlimit(0.0f, 1.0f, (vx - x1) / (x2 - x1)) : 1.0f;
                const float ry = y1 + (y2 - y1) * t;
                mn.velocity = juce::jlimit(0.05f, 1.0f, (m.velLane.getBottom() - 3.0f - ry) / std::max(8.0f, m.velLane.getHeight() - 8.0f));
            }
        }
        st.dragValueHudText = "Rampa Velocity";
        st.dragValueHudPos = pt;
        comp.timeline.syncLinkedPatternFrom(clip->id);
        comp.markProjectDirty(); comp.repaint(); return true;
    }

    if (st.dragKind == TimelineUiState::DragKind::BrushDetailVelocity)
    {
        const float minX = std::min(st.dragStartPt.x, pt.x) - 6.0f, maxX = std::max(st.dragStartPt.x, pt.x) + 6.0f;
        const float v = juce::jlimit(0.05f, 1.0f, (m.velLane.getBottom() - 3.0f - pt.y) / std::max(8.0f, m.velLane.getHeight() - 8.0f));
        const bool onlySel = !st.selectedNoteIds.empty();
        for (auto& mn : clip->midiNotes)
        {
            if (onlySel && !st.isNoteSelected(mn.id)) continue;
            const float vx = m.grid.getX() + static_cast<float>((mn.startBeat - st.pianoRollScrollBeat) * pxPerBeat) + 4.0f;
            if (vx >= minX && vx <= maxX) mn.velocity = v;
        }
        st.dragStartPt = pt;
        st.dragValueHudText = "Brush Vel: " + juce::String(juce::roundToInt(v * 127.0f)) + " (" + juce::String(juce::roundToInt(v * 100.0f)) + "%)";
        st.dragValueHudPos = pt;
        comp.timeline.syncLinkedPatternFrom(clip->id);
        comp.markProjectDirty(); comp.repaint(); return true;
    }

    if (st.dragNoteIdx < 0 || st.dragNoteIdx >= static_cast<int>(clip->midiNotes.size())) return true;
    auto& mn = clip->midiNotes[static_cast<size_t>(st.dragNoteIdx)];

    if (st.dragKind == TimelineUiState::DragKind::DragDetailVelocity)
    {
        mn.velocity = juce::jlimit(0.05f, 1.0f, (m.velLane.getBottom() - 3.0f - pt.y) / std::max(8.0f, m.velLane.getHeight() - 8.0f));
        st.dragValueHudText = "Vel: " + juce::String(juce::roundToInt(mn.velocity * 127.0f)) + " (" + juce::String(juce::roundToInt(mn.velocity * 100.0f)) + "%)";
        st.dragValueHudPos = pt;
        comp.timeline.syncLinkedPatternFrom(clip->id);
        comp.markProjectDirty(); comp.repaint(); return true;
    }

    const double rawDelta = curBeat - st.dragStartBeat;
    const double snappedDelta = (snapStep > 0.0) ? (std::round(rawDelta / snapStep) * snapStep) : rawDelta;

    if (st.dragKind == TimelineUiState::DragKind::DragDetailNote)
    {
        const int pRow = juce::jlimit(0, static_cast<int>(pitches.size()) - 1, static_cast<int>((pt.y - m.grid.getY()) / rowH));
        const int pitchDelta = pitches[static_cast<size_t>(pRow)] - st.dragOrigNotePitch;
        for (const auto& orig : st.dragOrigMultiNotes)
        {
            for (auto& targetN : clip->midiNotes)
            {
                if (targetN.id == std::get<0>(orig))
                {
                    targetN.startBeat = juce::jlimit(0.0, std::max(0.0, clipLen - targetN.lengthBeats), std::get<1>(orig) + snappedDelta);
                    targetN.pitch = juce::jlimit(12, 108, std::get<2>(orig) + pitchDelta);
                    break;
                }
            }
        }
        auditionPitch(comp, st, trk, mn.pitch, mn.velocity);
        st.dragValueHudText = midiNoteName(mn.pitch) + " · " + formatBarBeat(mn.startBeat, trSnap.timeSigNum);
        st.dragValueHudPos = pt;
    }
    else if (st.dragKind == TimelineUiState::DragKind::ResizeDetailNote)
    {
        const double nextLen = std::max(0.0625, (snapStep > 0.0) ? (std::round((st.dragOrigLen + rawDelta) / snapStep) * snapStep) : (st.dragOrigLen + rawDelta));
        const double dLen = nextLen - st.dragOrigLen;
        for (const auto& orig : st.dragOrigMultiNoteLens)
        {
            for (auto& targetN : clip->midiNotes)
            {
                if (targetN.id == std::get<0>(orig))
                {
                    targetN.lengthBeats = juce::jlimit(0.0625, std::max(0.125, clipLen - targetN.startBeat), std::get<2>(orig) + dLen);
                    break;
                }
            }
        }
        st.pianoRollLastNoteLen = mn.lengthBeats;
        st.dragValueHudText = midiNoteName(mn.pitch) + " · Len " + juce::String(mn.lengthBeats, 2) + " b";
        st.dragValueHudPos = pt;
    }
    else if (st.dragKind == TimelineUiState::DragKind::ResizeDetailNoteLeft)
    {
        for (const auto& orig : st.dragOrigMultiNoteLens)
        {
            const double origEnd = std::get<1>(orig) + std::get<2>(orig);
            const double nextStart = juce::jlimit(0.0, origEnd - 0.0625, std::get<1>(orig) + snappedDelta);
            for (auto& targetN : clip->midiNotes)
            {
                if (targetN.id == std::get<0>(orig))
                {
                    targetN.startBeat = nextStart;
                    targetN.lengthBeats = std::max(0.0625, origEnd - nextStart);
                    break;
                }
            }
        }
        st.pianoRollLastNoteLen = mn.lengthBeats;
        st.dragValueHudText = "Start " + formatBarBeat(mn.startBeat, trSnap.timeSigNum) + " · Len " + juce::String(mn.lengthBeats, 2) + " b";
        st.dragValueHudPos = pt;
    }

    comp.timeline.syncLinkedPatternFrom(clip->id);
    comp.markProjectDirty(); comp.repaint(); return true;
}

bool TimelinePianoRoll::handleMouseDoubleClick(MainComponent& comp, const TimelineLayout&, TimelineUiState& st,
                                               const juce::Rectangle<float>& r, const juce::Rectangle<float>& head,
                                               mimo::data::TimelineClip* clip, const juce::Point<float>& pt)
{
    if (clip == nullptr) return false;
    const auto m = PrLayout::build(r, head);
    if (m.ruler.contains(pt)) { fitPianoRollView(st, *clip); comp.repaint(); return true; }

    const auto trSnap = comp.audioEngine.getGlobalTransport().getSnapshot();
    const auto pitches = buildVisiblePitchList(st, trSnap.projectKeyRoot, trSnap.projectScaleIdx);
    const float rowH = m.grid.getHeight() / static_cast<float>(std::max<size_t>(1, pitches.size()));

    if (m.keyCol.contains(pt))
    {
        const int pRow = juce::jlimit(0, static_cast<int>(pitches.size()) - 1, static_cast<int>((pt.y - m.grid.getY()) / rowH));
        const int targetPitch = pitches[static_cast<size_t>(pRow)];
        st.selectedNoteIds.clear();
        st.selectedNoteId = 0;
        for (const auto& mn : clip->midiNotes)
            if (mn.pitch == targetPitch) { st.selectedNoteIds.push_back(mn.id); st.selectedNoteId = mn.id; }
        comp.repaint(); return true;
    }
    if (!m.grid.contains(pt)) return false;

    const double clipLen = std::max(1.0, clip->lengthBeats);
    const double pxPerBeat = computePrPxPerBeat(st, m.grid.getWidth(), clipLen);
    const double scrollBeat = clampPrScrollBeat(st.pianoRollScrollBeat, m.grid.getWidth(), pxPerBeat, clipLen);
    const auto hit = findHitNote(*clip, st, m, pitches, scrollBeat, pxPerBeat, pt);
    if (hit.noteIdx >= 0)
    {
        TimelineView::pushUndoState(comp);
        clip->midiNotes.erase(clip->midiNotes.begin() + hit.noteIdx);
        st.selectSingleNote(0);
        comp.timeline.syncLinkedPatternFrom(clip->id);
        comp.markProjectDirty(); comp.repaint(); return true;
    }

    TimelineView::pushUndoState(comp);
    const int pRow = juce::jlimit(0, static_cast<int>(pitches.size()) - 1, static_cast<int>((pt.y - m.grid.getY()) / rowH));
    const double rawBeat = scrollBeat + static_cast<double>(pt.x - m.grid.getX()) / pxPerBeat;
    const double snapStep = resolvePrSnapBeats(comp, st);
    const double floorSnap = (snapStep > 0.0) ? (std::floor(rawBeat / snapStep) * snapStep) : rawBeat;
    mimo::data::TimelineMidiNote newNote;
    newNote.id = comp.timeline.allocateUid();
    newNote.pitch = pitches[static_cast<size_t>(pRow)];
    newNote.startBeat = juce::jlimit(0.0, std::max(0.0, clipLen - 0.125), floorSnap);
    newNote.lengthBeats = std::max(0.125, st.pianoRollLastNoteLen);
    newNote.velocity = 0.86f;
    st.selectSingleNote(newNote.id);
    clip->midiNotes.push_back(newNote);
    comp.timeline.syncLinkedPatternFrom(clip->id);
    comp.markProjectDirty(); comp.repaint(); return true;
}

} // namespace mimo
