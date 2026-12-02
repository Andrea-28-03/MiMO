#include "TimelinePianoRoll.h"
#include "TimelineView.h"
#include "MainComponent.h"
#include "MiMOLookAndFeel.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace mimo
{

void TimelinePianoRoll::applyTransformQuantize(MainComponent& comp, mimo::data::TimelineClip& clip, const TimelineUiState& st, float strength)
{
    TimelineView::pushUndoState(comp);
    const double step = (resolvePrSnapBeats(comp, st) > 0.0) ? resolvePrSnapBeats(comp, st) : 0.25;
    const bool anySel = !st.selectedNoteIds.empty() || st.selectedNoteId != 0;
    for (auto& mn : clip.midiNotes)
    {
        if (anySel && !st.isNoteSelected(mn.id)) continue;
        const double q = std::round(mn.startBeat / step) * step;
        mn.startBeat = juce::jlimit(0.0, std::max(0.0, clip.lengthBeats - 0.125), mn.startBeat + (q - mn.startBeat) * strength);
    }
    comp.timeline.syncLinkedPatternFrom(clip.id);
    comp.markProjectDirty(); comp.repaint();
}

void TimelinePianoRoll::applyTransformStrum(MainComponent& comp, mimo::data::TimelineClip& clip, const TimelineUiState& st)
{
    if (clip.midiNotes.size() < 2) return;
    TimelineView::pushUndoState(comp);
    const bool anySel = !st.selectedNoteIds.empty() || st.selectedNoteId != 0;
    std::vector<size_t> idxs;
    for (size_t i = 0; i < clip.midiNotes.size(); ++i)
        if (!anySel || st.isNoteSelected(clip.midiNotes[i].id)) idxs.push_back(i);
    std::sort(idxs.begin(), idxs.end(), [&](size_t a, size_t b) {
        if (std::abs(clip.midiNotes[a].startBeat - clip.midiNotes[b].startBeat) > 0.25)
            return clip.midiNotes[a].startBeat < clip.midiNotes[b].startBeat;
        return clip.midiNotes[a].pitch < clip.midiNotes[b].pitch;
    });
    double chordAnchor = -10.0;
    int stepInChord = 0;
    for (size_t idx : idxs)
    {
        auto& mn = clip.midiNotes[idx];
        if (std::abs(mn.startBeat - chordAnchor) <= 0.12) ++stepInChord;
        else { chordAnchor = mn.startBeat; stepInChord = 0; }
        mn.startBeat = juce::jlimit(0.0, std::max(0.0, clip.lengthBeats - 0.125), chordAnchor + stepInChord * 0.04);
    }
    comp.timeline.syncLinkedPatternFrom(clip.id);
    comp.markProjectDirty(); comp.repaint();
}

void TimelinePianoRoll::applyTransformHumanize(MainComponent& comp, mimo::data::TimelineClip& clip, const TimelineUiState& st)
{
    TimelineView::pushUndoState(comp);
    const bool anySel = !st.selectedNoteIds.empty() || st.selectedNoteId != 0;
    for (auto& mn : clip.midiNotes)
    {
        if (anySel && !st.isNoteSelected(mn.id)) continue;
        const float r1 = (static_cast<float>(std::rand() % 200) / 100.0f) - 1.0f;
        const float r2 = (static_cast<float>(std::rand() % 200) / 100.0f) - 1.0f;
        mn.startBeat = juce::jlimit(0.0, std::max(0.0, clip.lengthBeats - 0.0625), mn.startBeat + r1 * 0.03);
        mn.velocity = juce::jlimit(0.15f, 1.0f, mn.velocity + r2 * 0.10f);
    }
    comp.timeline.syncLinkedPatternFrom(clip.id);
    comp.markProjectDirty(); comp.repaint();
}

void TimelinePianoRoll::applyTransformLegato(MainComponent& comp, mimo::data::TimelineClip& clip, const TimelineUiState& st)
{
    if (clip.midiNotes.size() < 2) return;
    TimelineView::pushUndoState(comp);
    const bool anySel = !st.selectedNoteIds.empty() || st.selectedNoteId != 0;
    std::vector<size_t> idxs;
    for (size_t i = 0; i < clip.midiNotes.size(); ++i)
        if (!anySel || st.isNoteSelected(clip.midiNotes[i].id)) idxs.push_back(i);
    std::sort(idxs.begin(), idxs.end(), [&](size_t a, size_t b) {
        return clip.midiNotes[a].startBeat < clip.midiNotes[b].startBeat;
    });
    for (size_t i = 0; i + 1 < idxs.size(); ++i)
    {
        auto& cur = clip.midiNotes[idxs[i]];
        const auto& nxt = clip.midiNotes[idxs[i + 1]];
        if (nxt.startBeat > cur.startBeat + 0.0625)
            cur.lengthBeats = nxt.startBeat - cur.startBeat;
    }
    comp.timeline.syncLinkedPatternFrom(clip.id);
    comp.markProjectDirty(); comp.repaint();
}

void TimelinePianoRoll::applyTransformInvert(MainComponent& comp, mimo::data::TimelineClip& clip, const TimelineUiState& st)
{
    const bool anySel = !st.selectedNoteIds.empty() || st.selectedNoteId != 0;
    int minP = 127, maxP = 0;
    for (const auto& mn : clip.midiNotes)
        if (!anySel || st.isNoteSelected(mn.id)) { minP = std::min(minP, mn.pitch); maxP = std::max(maxP, mn.pitch); }
    if (minP > maxP) return;
    TimelineView::pushUndoState(comp);
    const int pivot = minP + maxP;
    for (auto& mn : clip.midiNotes)
        if (!anySel || st.isNoteSelected(mn.id)) mn.pitch = juce::jlimit(12, 108, pivot - mn.pitch);
    comp.timeline.syncLinkedPatternFrom(clip.id);
    comp.markProjectDirty(); comp.repaint();
}

void TimelinePianoRoll::applyTransformReverse(MainComponent& comp, mimo::data::TimelineClip& clip, const TimelineUiState& st)
{
    const bool anySel = !st.selectedNoteIds.empty() || st.selectedNoteId != 0;
    double minS = 1e9, maxE = 0.0;
    for (const auto& mn : clip.midiNotes)
        if (!anySel || st.isNoteSelected(mn.id)) { minS = std::min(minS, mn.startBeat); maxE = std::max(maxE, mn.startBeat + mn.lengthBeats); }
    if (maxE <= minS) return;
    TimelineView::pushUndoState(comp);
    for (auto& mn : clip.midiNotes)
    {
        if (!anySel || st.isNoteSelected(mn.id))
            mn.startBeat = juce::jlimit(0.0, std::max(0.0, clip.lengthBeats - mn.lengthBeats), minS + maxE - (mn.startBeat + mn.lengthBeats));
    }
    comp.timeline.syncLinkedPatternFrom(clip.id);
    comp.markProjectDirty(); comp.repaint();
}

void TimelinePianoRoll::applyTransformScaleTime(MainComponent& comp, mimo::data::TimelineClip& clip, const TimelineUiState& st, double factor)
{
    const bool anySel = !st.selectedNoteIds.empty() || st.selectedNoteId != 0;
    double anchor = 1e9;
    for (const auto& mn : clip.midiNotes)
        if (!anySel || st.isNoteSelected(mn.id)) anchor = std::min(anchor, mn.startBeat);
    if (anchor > 1e8) return;
    TimelineView::pushUndoState(comp);
    for (auto& mn : clip.midiNotes)
    {
        if (!anySel || st.isNoteSelected(mn.id))
        {
            mn.startBeat = juce::jlimit(0.0, std::max(0.0, clip.lengthBeats - 0.125), anchor + (mn.startBeat - anchor) * factor);
            mn.lengthBeats = std::max(0.0625, mn.lengthBeats * factor);
        }
    }
    comp.timeline.syncLinkedPatternFrom(clip.id);
    comp.markProjectDirty(); comp.repaint();
}

void TimelinePianoRoll::applyTransformTranspose(MainComponent& comp, mimo::data::TimelineClip& clip, const TimelineUiState& st, int semis)
{
    const bool anySel = !st.selectedNoteIds.empty() || st.selectedNoteId != 0;
    TimelineView::pushUndoState(comp);
    for (auto& mn : clip.midiNotes)
        if (!anySel || st.isNoteSelected(mn.id)) mn.pitch = juce::jlimit(12, 108, mn.pitch + semis);
    comp.timeline.syncLinkedPatternFrom(clip.id);
    comp.markProjectDirty(); comp.repaint();
}

void TimelinePianoRoll::insertChordAt(MainComponent& comp, mimo::data::TimelineClip& clip, TimelineUiState& st,
                                      double startBeat, int rootPitch, int chordType)
{
    static constexpr int kIntervals[4][4] = {
        { 0, 4, 7, -1 }, { 0, 3, 7, -1 }, { 0, 4, 7, 10 }, { 0, 5, 7, -1 }
    };
    const int idx = juce::jlimit(0, 3, chordType);
    TimelineView::pushUndoState(comp);
    st.selectedNoteIds.clear();
    const double len = std::max(0.25, st.pianoRollLastNoteLen);
    for (int iv : kIntervals[idx])
    {
        if (iv < 0) continue;
        mimo::data::TimelineMidiNote mn;
        mn.id = comp.timeline.allocateUid();
        mn.pitch = juce::jlimit(12, 108, rootPitch + iv);
        mn.startBeat = juce::jlimit(0.0, std::max(0.0, clip.lengthBeats - 0.125), startBeat);
        mn.lengthBeats = len;
        mn.velocity = 0.85f;
        st.selectedNoteIds.push_back(mn.id);
        st.selectedNoteId = mn.id;
        clip.midiNotes.push_back(mn);
    }
    comp.timeline.syncLinkedPatternFrom(clip.id);
    comp.markProjectDirty(); comp.repaint();
}

void TimelinePianoRoll::showPrSnapPopup(MainComponent& comp, TimelineUiState& st, const juce::Point<float>& screenPt)
{
    juce::PopupMenu m;
    const struct { const char* lbl; double v; } opts[] = {
        { "Auto (Segue Timeline)", -1.0 }, { "1/4 (Beat)", 1.0 }, { "1/8", 0.5 },
        { "1/8 Terzina (1/8T)", 1.0 / 3.0 }, { "1/16", 0.25 }, { "1/32", 0.125 }, { "Off (Libero)", 0.0 }
    };
    for (const auto& o : opts)
    {
        const bool cur = std::abs(st.pianoRollSnapBeats - o.v) < 0.005;
        m.addItem(o.lbl, true, cur, [&comp, &st, val = o.v]
        {
            st.pianoRollSnapBeats = val;
            TimelineView::saveLayoutPreferences(comp);
            comp.repaint();
        });
    }
    m.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea({ juce::roundToInt(screenPt.x), juce::roundToInt(screenPt.y), 1, 1 }));
}

void TimelinePianoRoll::showTransformPopup(MainComponent& comp, TimelineUiState& st, const juce::String& clipId, const juce::Point<float>& screenPt)
{
    juce::PopupMenu m;
    auto withClip = [&](auto&& fn) {
        for (auto& t : comp.timeline.tracks)
            for (auto& c : t.clips)
                if (c.id == clipId) { fn(c); return; }
    };
    m.addItem("Quantizza 100% (Alt+Q)",      [&comp, &st, withClip] { withClip([&](auto& c) { applyTransformQuantize(comp, c, st, 1.0f); }); });
    m.addItem("Quantizza 50% (Groove)",      [&comp, &st, withClip] { withClip([&](auto& c) { applyTransformQuantize(comp, c, st, 0.5f); }); });
    m.addItem("Strum Accordi (Alt+S)",       [&comp, &st, withClip] { withClip([&](auto& c) { applyTransformStrum(comp, c, st); }); });
    m.addItem("Humanize (Timing + Vel)",     [&comp, &st, withClip] { withClip([&](auto& c) { applyTransformHumanize(comp, c, st); }); });
    m.addItem("Legato (Estendi note)",       [&comp, &st, withClip] { withClip([&](auto& c) { applyTransformLegato(comp, c, st); }); });
    m.addSeparator();
    m.addItem("Specchia Altezza (Inverti)",  [&comp, &st, withClip] { withClip([&](auto& c) { applyTransformInvert(comp, c, st); }); });
    m.addItem("Inverti Tempo (Reverse)",     [&comp, &st, withClip] { withClip([&](auto& c) { applyTransformReverse(comp, c, st); }); });
    m.addItem("Double Time (Velocita 2x)",   [&comp, &st, withClip] { withClip([&](auto& c) { applyTransformScaleTime(comp, c, st, 0.5); }); });
    m.addItem("Half Time (Velocita 0.5x)",   [&comp, &st, withClip] { withClip([&](auto& c) { applyTransformScaleTime(comp, c, st, 2.0); }); });
    m.addSeparator();
    m.addItem("Trasponi +1 Semitono (Freccia Su)",  [&comp, &st, withClip] { withClip([&](auto& c) { applyTransformTranspose(comp, c, st, 1); }); });
    m.addItem("Trasponi -1 Semitono (Freccia Giu)", [&comp, &st, withClip] { withClip([&](auto& c) { applyTransformTranspose(comp, c, st, -1); }); });
    m.addItem("Trasponi +1 Ottava (Shift+Su)",      [&comp, &st, withClip] { withClip([&](auto& c) { applyTransformTranspose(comp, c, st, 12); }); });
    m.addItem("Trasponi -1 Ottava (Shift+Giu)",     [&comp, &st, withClip] { withClip([&](auto& c) { applyTransformTranspose(comp, c, st, -12); }); });
    m.addSeparator();
    m.addItem("Seleziona Tutto (Ctrl+A)", [&comp, &st, withClip] {
        withClip([&](auto& c) {
            st.selectedNoteIds.clear();
            for (const auto& mn : c.midiNotes) st.selectedNoteIds.push_back(mn.id);
            st.selectedNoteId = st.selectedNoteIds.empty() ? 0 : st.selectedNoteIds.back();
            comp.repaint();
        });
    });
    m.addItem("Elimina Note Silenziate", [&comp, &st, withClip] {
        withClip([&](auto& c) {
            TimelineView::pushUndoState(comp);
            auto& notes = c.midiNotes;
            notes.erase(std::remove_if(notes.begin(), notes.end(), [](const auto& mn) { return mn.muted; }), notes.end());
            st.selectSingleNote(0);
            comp.timeline.syncLinkedPatternFrom(c.id);
            comp.markProjectDirty(); comp.repaint();
        });
    });
    m.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea({ juce::roundToInt(screenPt.x), juce::roundToInt(screenPt.y), 1, 1 }));
}

void TimelinePianoRoll::showGridContextMenu(MainComponent& comp, TimelineUiState& st, const juce::String& clipId,
                                            double beatAt, int pitchAt, const juce::Point<float>& screenPt)
{
    auto withClip = [&](auto&& fn) {
        for (auto& t : comp.timeline.tracks)
            for (auto& c : t.clips)
                if (c.id == clipId) { fn(c); return; }
    };
    juce::PopupMenu m;
    if (!st.pianoRollClipboard.empty())
    {
        m.addItem("Incolla Note qui (Ctrl+V)", [&comp, &st, beatAt, withClip] {
            withClip([&](auto& c) {
                TimelineView::pushUndoState(comp);
                st.selectedNoteIds.clear();
                for (auto mn : st.pianoRollClipboard)
                {
                    mn.id = comp.timeline.allocateUid();
                    mn.startBeat = juce::jlimit(0.0, std::max(0.0, c.lengthBeats - 0.125), beatAt + mn.startBeat);
                    st.selectedNoteIds.push_back(mn.id);
                    st.selectedNoteId = mn.id;
                    c.midiNotes.push_back(mn);
                }
                comp.timeline.syncLinkedPatternFrom(c.id);
                comp.markProjectDirty(); comp.repaint();
            });
        });
    }
    juce::PopupMenu chordMenu;
    chordMenu.addItem("Accordo Maggiore su " + midiNoteName(pitchAt), [&comp, &st, beatAt, pitchAt, withClip] { withClip([&](auto& c) { insertChordAt(comp, c, st, beatAt, pitchAt, 0); }); });
    chordMenu.addItem("Accordo Minore su " + midiNoteName(pitchAt),   [&comp, &st, beatAt, pitchAt, withClip] { withClip([&](auto& c) { insertChordAt(comp, c, st, beatAt, pitchAt, 1); }); });
    chordMenu.addItem("Accordo 7a Dom su " + midiNoteName(pitchAt),   [&comp, &st, beatAt, pitchAt, withClip] { withClip([&](auto& c) { insertChordAt(comp, c, st, beatAt, pitchAt, 2); }); });
    chordMenu.addItem("Accordo Sus4 su " + midiNoteName(pitchAt),     [&comp, &st, beatAt, pitchAt, withClip] { withClip([&](auto& c) { insertChordAt(comp, c, st, beatAt, pitchAt, 3); }); });
    m.addSubMenu("Inserisci Accordo", chordMenu);
    m.addSeparator();
    m.addItem("Seleziona Tutto (Ctrl+A)", [&comp, &st, withClip] {
        withClip([&](auto& c) {
            st.selectedNoteIds.clear();
            for (const auto& mn : c.midiNotes) st.selectedNoteIds.push_back(mn.id);
            st.selectedNoteId = st.selectedNoteIds.empty() ? 0 : st.selectedNoteIds.back();
            comp.repaint();
        });
    });
    m.addItem("Adatta Vista Clip (F)", [&comp, &st, withClip] { withClip([&](auto& c) { fitPianoRollView(st, c); comp.repaint(); }); });
    m.addSeparator();
    m.addItem("Quantizza (Alt+Q)", [&comp, &st, withClip] { withClip([&](auto& c) { applyTransformQuantize(comp, c, st, 1.0f); }); });
    m.addItem("Humanize",          [&comp, &st, withClip] { withClip([&](auto& c) { applyTransformHumanize(comp, c, st); }); });
    m.addItem("Legato",            [&comp, &st, withClip] { withClip([&](auto& c) { applyTransformLegato(comp, c, st); }); });
    m.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea({ juce::roundToInt(screenPt.x), juce::roundToInt(screenPt.y), 1, 1 }));
}

bool TimelinePianoRoll::handleWheel(MainComponent& comp, const TimelineLayout&, TimelineUiState& st,
                                    const juce::Rectangle<float>& r, const juce::Rectangle<float>& head,
                                    const mimo::data::TimelineClip* clip, const juce::Point<float>& pt,
                                    const juce::MouseWheelDetails& wheel, bool ctrlDown, bool shiftDown, bool altDown)
{
    if (clip == nullptr) return false;
    const auto m = PrLayout::build(r, head);
    const double clipLen = std::max(1.0, clip->lengthBeats);
    const double curPx = computePrPxPerBeat(st, m.grid.getWidth(), clipLen);

    if (ctrlDown)
    {
        const float relX = juce::jlimit(0.0f, m.grid.getWidth(), pt.x - m.grid.getX());
        const double beatUnderMouse = st.pianoRollScrollBeat + static_cast<double>(relX) / curPx;
        const double nextPx = curPx * ((wheel.deltaY >= 0.0f) ? 1.22 : (1.0 / 1.22));
        const double fitPx = static_cast<double>(m.grid.getWidth()) / clipLen;
        if (nextPx <= fitPx * 1.03) { st.pianoRollPixelsPerBeat = 0.0; st.pianoRollScrollBeat = 0.0; }
        else
        {
            st.pianoRollPixelsPerBeat = juce::jlimit(16.0, 360.0, nextPx);
            st.pianoRollScrollBeat = clampPrScrollBeat(beatUnderMouse - static_cast<double>(relX) / st.pianoRollPixelsPerBeat,
                                                       m.grid.getWidth(), st.pianoRollPixelsPerBeat, clipLen);
        }
        comp.repaint(); return true;
    }

    if (altDown || m.keyCol.contains(pt))
    {
        const int oldVis = juce::jlimit(8, 48, st.pianoRollVisibleSemis);
        const float normY = m.grid.contains(pt) || m.keyCol.contains(pt)
                                ? juce::jlimit(0.0f, 1.0f, (pt.y - m.grid.getY()) / std::max(1.0f, m.grid.getHeight())) : 0.5f;
        const int anchorPitch = st.pianoRollLowNote + juce::roundToInt((1.0f - normY) * static_cast<float>(oldVis));
        const int nextVis = juce::jlimit(8, 48, oldVis + ((wheel.deltaY >= 0.0f) ? -2 : 2));
        st.pianoRollVisibleSemis = nextVis;
        st.pianoRollLowNote = juce::jlimit(12, std::max(12, 108 - nextVis), anchorPitch - juce::roundToInt((1.0f - normY) * static_cast<float>(nextVis)));
        comp.repaint(); return true;
    }

    if (m.velLane.contains(pt))
    {
        for (auto& t : comp.timeline.tracks)
        {
            for (auto& c : t.clips)
            {
                if (c.id != clip->id) continue;
                TimelineView::pushUndoState(comp);
                const float dv = (wheel.deltaY >= 0.0f) ? 0.05f : -0.05f;
                const bool anySel = !st.selectedNoteIds.empty() || st.selectedNoteId != 0;
                for (auto& mn : c.midiNotes)
                    if (!anySel || st.isNoteSelected(mn.id))
                        mn.velocity = juce::jlimit(0.05f, 1.0f, mn.velocity + dv);
                comp.timeline.syncLinkedPatternFrom(c.id);
                comp.markProjectDirty(); comp.repaint(); return true;
            }
        }
        return true;
    }

    if (shiftDown || std::abs(wheel.deltaX) > std::abs(wheel.deltaY))
    {
        const float raw = (std::abs(wheel.deltaX) > 0.001f) ? -wheel.deltaX : -wheel.deltaY;
        const double visBeats = static_cast<double>(m.grid.getWidth()) / curPx;
        st.pianoRollScrollBeat = clampPrScrollBeat(st.pianoRollScrollBeat + static_cast<double>(raw) * std::max(0.5, visBeats * 0.22),
                                                   m.grid.getWidth(), curPx, clipLen);
        comp.repaint(); return true;
    }

    const int vis = juce::jlimit(8, 48, st.pianoRollVisibleSemis);
    st.pianoRollLowNote = juce::jlimit(12, std::max(12, 108 - vis), st.pianoRollLowNote + ((wheel.deltaY >= 0.0f) ? 2 : -2));
    comp.repaint(); return true;
}

bool TimelinePianoRoll::handleKeyPressed(MainComponent& comp, TimelineUiState& st, const juce::KeyPress& key)
{
    if (!st.detailOpen || st.bottomTab != TimelineBottomTab::Detail || st.detailClipId.isEmpty())
        return false;

    mimo::data::TimelineTrack* trk = nullptr;
    mimo::data::TimelineClip* clip = nullptr;
    for (auto& t : comp.timeline.tracks)
        for (auto& c : t.clips)
            if (c.id == st.detailClipId && (c.type == mimo::data::TimelineClip::Type::Midi || c.type == mimo::data::TimelineClip::Type::Pattern))
                { trk = &t; clip = &c; }
    if (clip == nullptr) return false;

    const bool ctrl = key.getModifiers().isCommandDown() || key.getModifiers().isCtrlDown();
    const bool shift = key.getModifiers().isShiftDown();
    const bool alt = key.getModifiers().isAltDown();
    const auto ch = juce::CharacterFunctions::toLowerCase(key.getTextCharacter());
    const bool hasSel = !st.selectedNoteIds.empty() || st.selectedNoteId != 0;

    if (key == juce::KeyPress::escapeKey && hasSel)
    {
        st.selectSingleNote(0);
        comp.repaint(); return true;
    }

    if (ctrl && ch == 'a')
    {
        st.selectedNoteIds.clear();
        for (const auto& mn : clip->midiNotes) st.selectedNoteIds.push_back(mn.id);
        st.selectedNoteId = st.selectedNoteIds.empty() ? 0 : st.selectedNoteIds.back();
        comp.repaint(); return true;
    }

    if (ctrl && ch == 'c' && hasSel)
    {
        st.pianoRollClipboard.clear();
        double minStart = 1e9;
        for (const auto& mn : clip->midiNotes)
            if (st.isNoteSelected(mn.id)) minStart = std::min(minStart, mn.startBeat);
        for (auto mn : clip->midiNotes)
            if (st.isNoteSelected(mn.id)) { mn.startBeat -= minStart; st.pianoRollClipboard.push_back(mn); }
        comp.showProjectToast("Copiate " + juce::String(static_cast<int>(st.pianoRollClipboard.size())) + " note");
        return true;
    }

    if (ctrl && ch == 'v' && !st.pianoRollClipboard.empty())
    {
        TimelineView::pushUndoState(comp);
        const double playRel = comp.audioEngine.getGlobalTransport().getContinuousBeatPos() - clip->startBeat;
        double baseBeat = (playRel >= 0.0 && playRel < clip->lengthBeats) ? playRel : 0.0;
        if (baseBeat == 0.0 && hasSel)
        {
            for (const auto& mn : clip->midiNotes)
                if (st.isNoteSelected(mn.id)) baseBeat = std::max(baseBeat, mn.startBeat + mn.lengthBeats);
        }
        st.selectedNoteIds.clear();
        for (auto mn : st.pianoRollClipboard)
        {
            mn.id = comp.timeline.allocateUid();
            mn.startBeat = juce::jlimit(0.0, std::max(0.0, clip->lengthBeats - 0.125), baseBeat + mn.startBeat);
            st.selectedNoteIds.push_back(mn.id);
            st.selectedNoteId = mn.id;
            clip->midiNotes.push_back(mn);
        }
        comp.timeline.syncLinkedPatternFrom(clip->id);
        comp.markProjectDirty(); comp.repaint(); return true;
    }

    if ((alt && ch == 'q') || (!ctrl && ch == 'q')) { applyTransformQuantize(comp, *clip, st, 1.0f); return true; }
    if (alt && ch == 's') { applyTransformStrum(comp, *clip, st); return true; }
    if (!ctrl && ch == '0' && hasSel)
    {
        TimelineView::pushUndoState(comp);
        bool anyUnmuted = false;
        for (const auto& mn : clip->midiNotes)
            if (st.isNoteSelected(mn.id) && !mn.muted) { anyUnmuted = true; break; }
        for (auto& mn : clip->midiNotes)
            if (st.isNoteSelected(mn.id)) mn.muted = anyUnmuted;
        comp.timeline.syncLinkedPatternFrom(clip->id);
        comp.markProjectDirty(); comp.repaint(); return true;
    }

    if (!ctrl && ch == 'f')
    {
        const auto lay = TimelineView::buildLayout(comp, st);
        if (lay.detailRect.contains(st.lastMousePos))
        {
            fitPianoRollView(st, *clip);
            comp.repaint(); return true;
        }
    }

    if (hasSel && (key == juce::KeyPress::upKey || key == juce::KeyPress::downKey))
    {
        TimelineView::pushUndoState(comp);
        const int semis = (key == juce::KeyPress::upKey ? 1 : -1) * (shift ? 12 : 1);
        int topPitch = -1;
        for (auto& mn : clip->midiNotes)
        {
            if (st.isNoteSelected(mn.id))
            {
                mn.pitch = juce::jlimit(12, 108, mn.pitch + semis);
                topPitch = std::max(topPitch, mn.pitch);
            }
        }
        if (topPitch >= 0 && trk != nullptr)
        {
            comp.audioEngine.triggerTimelinePreviewNote(trk->nodeId, topPitch, 0.85f, true);
            st.auditionNodeId = trk->nodeId;
            st.auditionPitch = topPitch;
        }
        comp.timeline.syncLinkedPatternFrom(clip->id);
        comp.markProjectDirty(); comp.repaint(); return true;
    }

    if (hasSel && (key == juce::KeyPress::leftKey || key == juce::KeyPress::rightKey))
    {
        TimelineView::pushUndoState(comp);
        const double dir = (key == juce::KeyPress::rightKey) ? 1.0 : -1.0;
        const double snap = resolvePrSnapBeats(comp, st);
        const double step = shift ? 0.0625 : ((snap > 0.0) ? snap : 0.125);
        for (auto& mn : clip->midiNotes)
        {
            if (!st.isNoteSelected(mn.id)) continue;
            if (alt)
            {
                mn.lengthBeats = juce::jlimit(0.0625, std::max(0.125, clip->lengthBeats - mn.startBeat), mn.lengthBeats + dir * step);
                st.pianoRollLastNoteLen = mn.lengthBeats;
            }
            else
                mn.startBeat = juce::jlimit(0.0, std::max(0.0, clip->lengthBeats - mn.lengthBeats), mn.startBeat + dir * step);
        }
        comp.timeline.syncLinkedPatternFrom(clip->id);
        comp.markProjectDirty(); comp.repaint(); return true;
    }

    if (ctrl && ch == 'd' && hasSel)
    {
        TimelineView::pushUndoState(comp);
        double minS = 1e9, maxE = 0.0;
        std::vector<mimo::data::TimelineMidiNote> dup;
        for (const auto& mn : clip->midiNotes)
        {
            if (st.isNoteSelected(mn.id))
            {
                minS = std::min(minS, mn.startBeat);
                maxE = std::max(maxE, mn.startBeat + mn.lengthBeats);
                dup.push_back(mn);
            }
        }
        const double shiftB = std::max(0.25, maxE - minS);
        st.selectedNoteIds.clear();
        for (auto& dn : dup)
        {
            dn.id = comp.timeline.allocateUid();
            dn.startBeat = std::min(std::max(0.0, clip->lengthBeats - dn.lengthBeats), dn.startBeat + shiftB);
            st.selectedNoteIds.push_back(dn.id);
            st.selectedNoteId = dn.id;
            clip->midiNotes.push_back(dn);
        }
        comp.timeline.syncLinkedPatternFrom(clip->id);
        comp.markProjectDirty(); comp.repaint(); return true;
    }

    if ((key == juce::KeyPress::deleteKey || key == juce::KeyPress::backspaceKey) && hasSel)
    {
        TimelineView::pushUndoState(comp);
        auto& notes = clip->midiNotes;
        notes.erase(std::remove_if(notes.begin(), notes.end(), [&](const auto& mn) { return st.isNoteSelected(mn.id); }), notes.end());
        st.selectSingleNote(0);
        comp.timeline.syncLinkedPatternFrom(clip->id);
        comp.markProjectDirty(); comp.repaint(); return true;
    }
    return false;
}

} // namespace mimo
