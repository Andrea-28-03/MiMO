#include "TimelinePianoRoll.h"
#include "TimelineView.h"
#include "MainComponent.h"
#include "MiMOLookAndFeel.h"
#include <algorithm>
#include <cmath>

namespace mimo
{

namespace
{
enum class PrIconKind { None, Pencil, Select, Slice, Mute, Expand, Collapse };

void drawPrClusterWell(juce::Graphics& g, const juce::Rectangle<float>& box)
{
    if (box.isEmpty()) return;
    g.setColour(MiMOLookAndFeel::paperBg.withAlpha(0.62f));
    g.fillRoundedRectangle(box, 6.5f);
    g.setColour(MiMOLookAndFeel::borderSubtle.withAlpha(0.70f));
    g.drawRoundedRectangle(box, 6.5f, 0.9f);
}

void drawPrIcon(juce::Graphics& g, PrIconKind kind, const juce::Rectangle<float>& box, juce::Colour col)
{
    if (kind == PrIconKind::None || box.isEmpty()) return;
    juce::Path p;
    const float x = box.getX(), y = box.getY(), w = box.getWidth(), h = box.getHeight();
    if (kind == PrIconKind::Pencil)
    {
        p.startNewSubPath(x + w * 0.22f, y + h * 0.78f);
        p.lineTo(x + w * 0.72f, y + h * 0.24f);
        p.lineTo(x + w * 0.84f, y + h * 0.36f);
        p.lineTo(x + w * 0.34f, y + h * 0.86f);
        p.closeSubPath();
    }
    else if (kind == PrIconKind::Select)
    {
        p.startNewSubPath(x + w * 0.24f, y + h * 0.16f);
        p.lineTo(x + w * 0.24f, y + h * 0.82f);
        p.lineTo(x + w * 0.44f, y + h * 0.64f);
        p.lineTo(x + w * 0.78f, y + h * 0.64f);
        p.closeSubPath();
    }
    else if (kind == PrIconKind::Slice)
    {
        p.startNewSubPath(x + w * 0.50f, y + h * 0.14f);
        p.lineTo(x + w * 0.50f, y + h * 0.86f);
        p.startNewSubPath(x + w * 0.22f, y + h * 0.36f);
        p.lineTo(x + w * 0.78f, y + h * 0.64f);
    }
    else if (kind == PrIconKind::Mute)
    {
        p.addEllipse(x + w * 0.20f, y + h * 0.20f, w * 0.60f, h * 0.60f);
        p.startNewSubPath(x + w * 0.26f, y + h * 0.74f);
        p.lineTo(x + w * 0.74f, y + h * 0.26f);
    }
    else if (kind == PrIconKind::Expand)
    {
        p.startNewSubPath(x + w * 0.54f, y + h * 0.20f);
        p.lineTo(x + w * 0.82f, y + h * 0.20f);
        p.lineTo(x + w * 0.82f, y + h * 0.48f);
        p.startNewSubPath(x + w * 0.46f, y + h * 0.80f);
        p.lineTo(x + w * 0.18f, y + h * 0.80f);
        p.lineTo(x + w * 0.18f, y + h * 0.52f);
        p.startNewSubPath(x + w * 0.22f, y + h * 0.78f);
        p.lineTo(x + w * 0.78f, y + h * 0.22f);
    }
    else if (kind == PrIconKind::Collapse)
    {
        p.startNewSubPath(x + w * 0.55f, y + h * 0.18f);
        p.lineTo(x + w * 0.55f, y + h * 0.45f);
        p.lineTo(x + w * 0.82f, y + h * 0.45f);
        p.startNewSubPath(x + w * 0.18f, y + h * 0.55f);
        p.lineTo(x + w * 0.45f, y + h * 0.55f);
        p.lineTo(x + w * 0.45f, y + h * 0.82f);
        p.startNewSubPath(x + w * 0.82f, y + h * 0.18f);
        p.lineTo(x + w * 0.56f, y + h * 0.44f);
        p.startNewSubPath(x + w * 0.18f, y + h * 0.82f);
        p.lineTo(x + w * 0.44f, y + h * 0.56f);
    }
    g.setColour(col);
    g.strokePath(p, juce::PathStrokeType(1.45f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
}

void drawPrPill(juce::Graphics& g, const juce::Rectangle<float>& br, const juce::String& lbl,
                bool on, juce::Colour col, bool hovered, PrIconKind icon = PrIconKind::None)
{
    if (br.isEmpty()) return;
    g.setColour(on ? col.withAlpha(0.28f)
                   : (hovered ? MiMOLookAndFeel::paperCard.brighter(0.10f) : MiMOLookAndFeel::paperCard.withAlpha(0.92f)));
    g.fillRoundedRectangle(br, 5.0f);
    g.setColour(on ? col : (hovered ? MiMOLookAndFeel::fountainInk.withAlpha(0.65f) : MiMOLookAndFeel::borderSubtle));
    g.drawRoundedRectangle(br, 5.0f, on ? 1.35f : 0.9f);

    const juce::Colour inkCol = MiMOLookAndFeel::fountainInk;
    if (icon != PrIconKind::None && lbl.isNotEmpty())
    {
        const juce::Rectangle<float> iconBox(br.getX() + 4.5f, br.getCentreY() - 5.5f, 11.0f, 11.0f);
        drawPrIcon(g, icon, iconBox, on ? col.darker(0.15f).interpolatedWith(inkCol, 0.55f) : inkCol.withAlpha(0.85f));
        g.setColour(inkCol);
        g.setFont(juce::Font(9.8f, on ? juce::Font::bold : juce::Font::plain));
        g.drawText(lbl, br.withLeft(iconBox.getRight() + 2.0f).toNearestInt(), juce::Justification::centredLeft, true);
    }
    else if (icon != PrIconKind::None)
    {
        drawPrIcon(g, icon, br.reduced(5.0f, 4.5f), on ? col.interpolatedWith(inkCol, 0.5f) : inkCol.withAlpha(0.88f));
    }
    else
    {
        g.setColour(inkCol);
        g.setFont(juce::Font(9.9f, on ? juce::Font::bold : juce::Font::plain));
        g.drawText(lbl, br.toNearestInt(), juce::Justification::centred, true);
    }
}
} // namespace

PrLayout PrLayout::build(const juce::Rectangle<float>& r, const juce::Rectangle<float>& head)
{
    PrLayout m;
    m.compactToolbar = (head.getWidth() < 980.0f);
    float rx = head.getRight() - 8.0f;
    const float y = head.getY() + 6.0f, h = 22.0f;
    auto pushRight = [&](float w, float gap) -> juce::Rectangle<float>
    {
        juce::Rectangle<float> box(rx - w, y, w, h);
        rx -= (w + gap);
        return box;
    };

    const float viewRight = rx;
    m.btnClose    = pushRight(22.0f, 3.0f);
    m.btnExpand   = pushRight(24.0f, 4.0f);
    m.btnVZoomIn  = pushRight(24.0f, 2.0f);
    m.btnVZoomOut = pushRight(24.0f, 4.0f);
    m.btnZoomIn   = pushRight(22.0f, 2.0f);
    m.btnZoomFit  = pushRight(28.0f, 2.0f);
    m.btnZoomOut  = pushRight(22.0f, 0.0f);
    m.clusterView = { rx - 3.0f, y - 2.0f, (viewRight - rx) + 6.0f, h + 4.0f };

    rx -= 8.0f;
    const float gridRight = rx;
    m.btnTransform = pushRight(m.compactToolbar ? 68.0f : 80.0f, 3.0f);
    m.btnFold      = pushRight(m.compactToolbar ? 44.0f : 56.0f, 3.0f);
    m.btnGhost     = pushRight(m.compactToolbar ? 46.0f : 58.0f, 3.0f);
    m.btnSnap      = pushRight(m.compactToolbar ? 46.0f : 54.0f, 0.0f);
    m.clusterGrid  = { rx - 3.0f, y - 2.0f, (gridRight - rx) + 6.0f, h + 4.0f };

    rx -= 8.0f;
    const float toolsRight = rx;
    const float tw = m.compactToolbar ? 26.0f : 48.0f;
    m.btnMute   = pushRight(tw, 2.0f);
    m.btnSlice  = pushRight(tw, 2.0f);
    m.btnSelect = pushRight(m.compactToolbar ? 26.0f : 52.0f, 2.0f);
    m.btnDraw   = pushRight(tw, 0.0f);
    m.clusterTools = { rx - 3.0f, y - 2.0f, (toolsRight - rx) + 6.0f, h + 4.0f };

    m.titleArea = { head.getX() + 10.0f, head.getY() + 2.0f,
                    std::max(60.0f, m.clusterTools.getX() - (head.getX() + 16.0f)), head.getHeight() - 4.0f };

    const float rulerTop = head.getBottom() + 4.0f;
    const float rulerH = 20.0f;
    const float bodyTop = rulerTop + rulerH + 2.0f;
    const float bodyH = std::max(76.0f, r.getBottom() - bodyTop - 6.0f);
    const float velH = juce::jlimit(34.0f, 88.0f, bodyH * 0.22f);
    const float hScrollH = 10.0f;
    const float vScrollW = 10.0f;
    const float keyW = 62.0f;
    const float keyH = std::max(44.0f, bodyH - velH - hScrollH - 10.0f);
    const float gridW = std::max(80.0f, r.getRight() - (r.getX() + 8.0f + keyW + 2.0f + vScrollW + 10.0f));

    m.rulerCorner = { r.getX() + 8.0f, rulerTop, keyW, rulerH };
    m.keyCol      = { r.getX() + 8.0f, bodyTop, keyW, keyH };
    m.ruler       = { m.keyCol.getRight() + 2.0f, rulerTop, gridW, rulerH };
    m.grid        = { m.ruler.getX(), bodyTop, gridW, keyH };
    m.vScroll     = { m.grid.getRight() + 2.0f, bodyTop, vScrollW, keyH };
    m.hScroll     = { m.grid.getX(), m.grid.getBottom() + 3.0f, gridW, hScrollH };
    m.velHeader   = { m.keyCol.getX(), m.hScroll.getBottom() + 4.0f, keyW, velH };
    m.velLane     = { m.grid.getX(), m.hScroll.getBottom() + 4.0f, gridW, velH };
    return m;
}

bool TimelinePianoRoll::isBlackKey(int midiPitch) noexcept
{
    const int pc = ((midiPitch % 12) + 12) % 12;
    return (pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10);
}

bool TimelinePianoRoll::isPitchInProjectScale(int midiPitch, int rootPc, int scaleIdx) noexcept
{
    static constexpr uint16_t kScaleMasks[6] = {
        0b101010110101, 0b010110101101, 0b011010101101,
        0b001010010101, 0b010011101001, 0b111111111111
    };
    const int pc = (((midiPitch % 12) - rootPc) + 12) % 12;
    return (kScaleMasks[juce::jlimit(0, 5, scaleIdx)] & (1u << pc)) != 0;
}

std::vector<int> TimelinePianoRoll::buildVisiblePitchList(const TimelineUiState& st, int rootPc, int scaleIdx)
{
    std::vector<int> list;
    const int visSemis = juce::jlimit(8, 48, st.pianoRollVisibleSemis);
    const int base = juce::jlimit(12, std::max(12, 108 - visSemis), st.pianoRollLowNote);
    for (int p = base + visSemis - 1; p >= base; --p)
        if (!st.scaleFoldEnabled || isPitchInProjectScale(p, rootPc, scaleIdx))
            list.push_back(p);
    if (list.empty()) list.push_back(60);
    return list;
}

juce::String TimelinePianoRoll::midiNoteName(int pitch)
{
    static constexpr const char* kNames[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const int safeP = juce::jlimit(0, 127, pitch);
    return juce::String(kNames[safeP % 12]) + juce::String(safeP / 12 - 1);
}

juce::String TimelinePianoRoll::formatBarBeat(double relBeat, int beatsPerBar)
{
    const int bpb = std::max(1, beatsPerBar);
    const double clamped = std::max(0.0, relBeat);
    const int bar = static_cast<int>(std::floor(clamped / bpb)) + 1;
    const double beatInBar = std::fmod(clamped, static_cast<double>(bpb)) + 1.0;
    return juce::String(bar) + "." + juce::String(beatInBar, 1);
}

juce::String TimelinePianoRoll::formatPrSnapLabel(double snapBeats)
{
    if (snapBeats < 0.0) return "Auto";
    if (snapBeats == 0.0) return "Off";
    if (snapBeats >= 0.9) return "1/4";
    if (snapBeats >= 0.49) return "1/8";
    if (std::abs(snapBeats - (1.0 / 3.0)) < 0.02) return "1/8T";
    if (snapBeats >= 0.24) return "1/16";
    return "1/32";
}

double TimelinePianoRoll::resolvePrSnapBeats(const MainComponent& comp, const TimelineUiState& st) noexcept
{
    if (st.pianoRollSnapBeats > 0.0) return st.pianoRollSnapBeats;
    if (st.pianoRollSnapBeats == 0.0) return 0.0;
    if (!comp.timeline.snapEnabled) return 0.0;
    return (comp.timeline.snapBeats > 0.0) ? comp.timeline.snapBeats : 0.25;
}

double TimelinePianoRoll::computePrPxPerBeat(const TimelineUiState& st, float gridW, double clipLen) noexcept
{
    const double len = std::max(1.0, clipLen);
    if (st.pianoRollPixelsPerBeat <= 0.0) return static_cast<double>(gridW) / len;
    return juce::jlimit(16.0, 360.0, st.pianoRollPixelsPerBeat);
}

double TimelinePianoRoll::clampPrScrollBeat(double scrollBeat, float gridW, double pxPerBeat, double clipLen) noexcept
{
    const double visBeats = static_cast<double>(gridW) / std::max(4.0, pxPerBeat);
    return juce::jlimit(0.0, std::max(0.0, std::max(1.0, clipLen) - visBeats), scrollBeat);
}

void TimelinePianoRoll::syncPianoRollClipView(TimelineUiState& st, const mimo::data::TimelineClip& clip)
{
    if (st.pianoRollLastClipId == clip.id) return;
    st.pianoRollLastClipId = clip.id;
    st.selectedNoteIds.clear();
    st.selectedNoteId = 0;
    fitPianoRollView(st, clip);
}

void TimelinePianoRoll::fitPianoRollView(TimelineUiState& st, const mimo::data::TimelineClip& clip)
{
    st.pianoRollScrollBeat = 0.0;
    st.pianoRollPixelsPerBeat = 0.0;
    if (clip.midiNotes.empty())
    {
        st.pianoRollVisibleSemis = 28;
        st.pianoRollLowNote = 48;
        return;
    }
    int minP = 127, maxP = 0;
    for (const auto& mn : clip.midiNotes)
    {
        minP = std::min(minP, mn.pitch);
        maxP = std::max(maxP, mn.pitch);
    }
    const int span = std::max(12, (maxP - minP) + 6);
    st.pianoRollVisibleSemis = juce::jlimit(12, 48, span);
    const int mid = (minP + maxP) / 2;
    st.pianoRollLowNote = juce::jlimit(12, std::max(12, 108 - st.pianoRollVisibleSemis), mid - st.pianoRollVisibleSemis / 2);
}

juce::Rectangle<float> TimelinePianoRoll::computeHScrollThumb(const PrLayout& m, const TimelineUiState& st,
                                                              double clipLen, double pxPerBeat) noexcept
{
    const double visFrac = juce::jlimit(0.05, 1.0, (static_cast<double>(m.grid.getWidth()) / std::max(1.0, pxPerBeat)) / std::max(1.0, clipLen));
    const double offFrac = juce::jlimit(0.0, 1.0 - visFrac, st.pianoRollScrollBeat / std::max(1.0, clipLen));
    const float w = std::max(22.0f, static_cast<float>(visFrac) * m.hScroll.getWidth());
    const float x = juce::jlimit(m.hScroll.getX(), m.hScroll.getRight() - w,
                                 m.hScroll.getX() + static_cast<float>(offFrac) * m.hScroll.getWidth());
    return { x, m.hScroll.getY() + 1.5f, w, m.hScroll.getHeight() - 3.0f };
}

juce::Rectangle<float> TimelinePianoRoll::computeVScrollThumb(const PrLayout& m, const TimelineUiState& st) noexcept
{
    constexpr float minPitch = 12.0f, maxPitch = 108.0f, totalSpan = maxPitch - minPitch;
    const float vis = static_cast<float>(juce::jlimit(8, 48, st.pianoRollVisibleSemis));
    const float low = static_cast<float>(juce::jlimit(12, std::max(12, 108 - static_cast<int>(vis)), st.pianoRollLowNote));
    const float highFrac = (maxPitch - (low + vis)) / totalSpan;
    const float visFrac = juce::jlimit(0.10f, 1.0f, vis / totalSpan);
    const float h = std::max(18.0f, visFrac * m.vScroll.getHeight());
    const float y = juce::jlimit(m.vScroll.getY(), m.vScroll.getBottom() - h,
                                 m.vScroll.getY() + highFrac * m.vScroll.getHeight());
    return { m.vScroll.getX() + 1.5f, y, m.vScroll.getWidth() - 3.0f, h };
}

TimelinePianoRoll::HitNoteResult TimelinePianoRoll::findHitNote(const mimo::data::TimelineClip& clip, const TimelineUiState& st,
                                                                const PrLayout& m, const std::vector<int>& pitches,
                                                                double scrollBeat, double pxPerBeat, const juce::Point<float>& pt) noexcept
{
    const float rowH = m.grid.getHeight() / static_cast<float>(std::max<size_t>(1, pitches.size()));
    auto checkPass = [&](bool onlySelected) -> HitNoteResult
    {
        for (int nIdx = static_cast<int>(clip.midiNotes.size()) - 1; nIdx >= 0; --nIdx)
        {
            const auto& mn = clip.midiNotes[static_cast<size_t>(nIdx)];
            if (onlySelected && !st.isNoteSelected(mn.id)) continue;
            for (int i = 0; i < static_cast<int>(pitches.size()); ++i)
            {
                if (pitches[static_cast<size_t>(i)] != mn.pitch) continue;
                const float nx = m.grid.getX() + static_cast<float>((mn.startBeat - scrollBeat) * pxPerBeat);
                const float nw = std::max(8.0f, static_cast<float>(mn.lengthBeats * pxPerBeat));
                const juce::Rectangle<float> nr(nx, m.grid.getY() + static_cast<float>(i) * rowH, nw, rowH);
                if (!nr.contains(pt)) break;

                const float edgeTol = std::min(7.0f, nw * 0.28f);
                int edge = 2;
                if (nw >= 14.0f && pt.x <= nr.getX() + edgeTol) edge = 1;
                else if (pt.x >= nr.getRight() - edgeTol) edge = 3;
                return { nIdx, mn.id, edge, nr };
            }
        }
        return {};
    };

    if (auto res = checkPass(true); res.noteIdx >= 0) return res;
    return checkPass(false);
}

void TimelinePianoRoll::paint(juce::Graphics& g, MainComponent& comp, const TimelineLayout&, const TimelineUiState& st,
                              const juce::Rectangle<float>& r, const juce::Rectangle<float>& head,
                              const mimo::data::TimelineTrack* trk, const mimo::data::TimelineClip* clip, double playRelBeat)
{
    if (clip == nullptr) return;
    auto& mutableSt = TimelineView::uiState();
    syncPianoRollClipView(mutableSt, *clip);

    const auto m = PrLayout::build(r, head);
    const auto trSnap = comp.audioEngine.getGlobalTransport().getSnapshot();
    const int bpb = std::max(1, trSnap.timeSigNum);
    const double clipLen = std::max(1.0, clip->lengthBeats);
    const double pxPerBeat = computePrPxPerBeat(st, m.grid.getWidth(), clipLen);
    const double visBeats = static_cast<double>(m.grid.getWidth()) / std::max(1.0, pxPerBeat);

    if (trSnap.playing && st.followPlayhead && st.pianoRollPixelsPerBeat > 0.0 && playRelBeat >= 0.0 && playRelBeat <= clipLen)
    {
        if (playRelBeat > st.pianoRollScrollBeat + visBeats * 0.90 || playRelBeat < st.pianoRollScrollBeat)
            mutableSt.pianoRollScrollBeat = clampPrScrollBeat(playRelBeat - visBeats * 0.12, m.grid.getWidth(), pxPerBeat, clipLen);
    }
    const double scrollBeat = clampPrScrollBeat(mutableSt.pianoRollScrollBeat, m.grid.getWidth(), pxPerBeat, clipLen);
    auto prBeatToX = [&](double beat) -> float { return m.grid.getX() + static_cast<float>((beat - scrollBeat) * pxPerBeat); };

    // 1. Cluster Toolbar + Title & Tabular Readout
    drawPrClusterWell(g, m.clusterTools);
    drawPrClusterWell(g, m.clusterGrid);
    drawPrClusterWell(g, m.clusterView);

    {
        juce::Graphics::ScopedSaveState gsTitle(g);
        g.reduceClipRegion(m.titleArea.toNearestInt());
        const float dotY = m.titleArea.getCentreY() - 4.0f;
        g.setColour(clip->colour);
        g.fillEllipse(m.titleArea.getX(), dotY, 8.0f, 8.0f);

        juce::String readout;
        if (st.pianoRollHoverPitch >= 0 && st.pianoRollHoverBeat >= 0.0)
            readout = midiNoteName(st.pianoRollHoverPitch) + " · " + formatBarBeat(st.pianoRollHoverBeat, bpb);
        else if (!st.selectedNoteIds.empty())
            readout = juce::String(static_cast<int>(st.selectedNoteIds.size())) + " sel";
        else
            readout = juce::String(static_cast<int>(clip->midiNotes.size())) + " note";

        const float badgeW = juce::jlimit(58.0f, 112.0f, static_cast<float>(readout.length()) * 6.5f + 12.0f);
        const juce::Rectangle<float> badgeBox(std::max(m.titleArea.getX() + 72.0f, m.titleArea.getRight() - badgeW),
                                              m.titleArea.getCentreY() - 9.0f, badgeW, 18.0f);
        g.setColour(MiMOLookAndFeel::paperBg.withAlpha(0.75f));
        g.fillRoundedRectangle(badgeBox, 4.5f);
        g.setColour(MiMOLookAndFeel::borderSubtle);
        g.drawRoundedRectangle(badgeBox, 4.5f, 0.8f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(juce::Font::getDefaultMonospacedFontName(), 10.0f, juce::Font::bold));
        g.drawText(readout, badgeBox.toNearestInt(), juce::Justification::centred, true);

        g.setFont(juce::Font(11.4f, juce::Font::bold));
        g.drawText(clip->name, static_cast<int>(m.titleArea.getX() + 12.0f), static_cast<int>(m.titleArea.getY()),
                   std::max(30, static_cast<int>(badgeBox.getX() - (m.titleArea.getX() + 18.0f))),
                   static_cast<int>(m.titleArea.getHeight()), juce::Justification::centredLeft, true);
    }

    const bool cmp = m.compactToolbar;
    drawPrPill(g, m.btnDraw,   cmp ? "" : "Draw",   st.pianoRollTool == PianoRollTool::Draw,   MiMOLookAndFeel::crayonSage,   m.btnDraw.contains(st.lastMousePos),   PrIconKind::Pencil);
    drawPrPill(g, m.btnSelect, cmp ? "" : "Sel",    st.pianoRollTool == PianoRollTool::Select, MiMOLookAndFeel::crayonCyan,   m.btnSelect.contains(st.lastMousePos), PrIconKind::Select);
    drawPrPill(g, m.btnSlice,  cmp ? "" : "Cut",    st.pianoRollTool == PianoRollTool::Slice,  MiMOLookAndFeel::crayonCherry, m.btnSlice.contains(st.lastMousePos),  PrIconKind::Slice);
    drawPrPill(g, m.btnMute,   cmp ? "" : "Mute",   st.pianoRollTool == PianoRollTool::Mute,   MiMOLookAndFeel::crayonOchre,  m.btnMute.contains(st.lastMousePos),   PrIconKind::Mute);

    drawPrPill(g, m.btnSnap,      formatPrSnapLabel(st.pianoRollSnapBeats), st.pianoRollSnapBeats != 0.0, MiMOLookAndFeel::crayonOchre, m.btnSnap.contains(st.lastMousePos));
    drawPrPill(g, m.btnGhost,     cmp ? "Gh" : "Ghost", st.ghostNotesEnabled, MiMOLookAndFeel::crayonCyan, m.btnGhost.contains(st.lastMousePos));
    drawPrPill(g, m.btnFold,      "Fold", st.scaleFoldEnabled, MiMOLookAndFeel::crayonSage, m.btnFold.contains(st.lastMousePos));
    drawPrPill(g, m.btnTransform, cmp ? "Trasf" : "Trasforma v", false, MiMOLookAndFeel::crayonCyan, m.btnTransform.contains(st.lastMousePos));

    drawPrPill(g, m.btnZoomOut,  "-",   false, MiMOLookAndFeel::inkMuted, m.btnZoomOut.contains(st.lastMousePos));
    drawPrPill(g, m.btnZoomFit,  "Fit", st.pianoRollPixelsPerBeat <= 0.0, MiMOLookAndFeel::crayonCyan, m.btnZoomFit.contains(st.lastMousePos));
    drawPrPill(g, m.btnZoomIn,   "+",   false, MiMOLookAndFeel::inkMuted, m.btnZoomIn.contains(st.lastMousePos));
    drawPrPill(g, m.btnVZoomOut, "V-",  false, MiMOLookAndFeel::inkMuted, m.btnVZoomOut.contains(st.lastMousePos));
    drawPrPill(g, m.btnVZoomIn,  "V+",  false, MiMOLookAndFeel::inkMuted, m.btnVZoomIn.contains(st.lastMousePos));
    drawPrPill(g, m.btnExpand,   "",    st.pianoRollExpanded, MiMOLookAndFeel::crayonLilac, m.btnExpand.contains(st.lastMousePos),
               st.pianoRollExpanded ? PrIconKind::Collapse : PrIconKind::Expand);
    drawPrPill(g, m.btnClose,    "X",   false, MiMOLookAndFeel::crayonCherry, m.btnClose.contains(st.lastMousePos));

    // 2. Ruler Corner + Bar.Beat Ruler
    g.setColour(MiMOLookAndFeel::paperBg.withAlpha(0.70f));
    g.fillRoundedRectangle(m.rulerCorner, 3.0f);
    g.setColour(MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font(juce::Font::getDefaultMonospacedFontName(), 8.8f, juce::Font::bold));
    g.drawText("BAR.BT", m.rulerCorner.toNearestInt(), juce::Justification::centred);

    {
        juce::Graphics::ScopedSaveState gsRuler(g);
        g.reduceClipRegion(m.ruler.toNearestInt());
        g.setColour(MiMOLookAndFeel::paperBg.withAlpha(0.72f));
        g.fillRoundedRectangle(m.ruler, 3.0f);

        if (trSnap.loopEnabled)
        {
            const double loopStartRel = static_cast<double>(trSnap.loopStartBar - 1) * bpb - clip->startBeat;
            const double loopEndRel = static_cast<double>(trSnap.loopEndBar - 1) * bpb - clip->startBeat;
            if (loopEndRel > 0.0 && loopStartRel < clipLen)
            {
                const float lx1 = std::max(m.ruler.getX(), prBeatToX(loopStartRel));
                const float lx2 = std::min(m.ruler.getRight(), prBeatToX(loopEndRel));
                if (lx2 > lx1)
                {
                    g.setColour(MiMOLookAndFeel::crayonSage.withAlpha(0.24f));
                    g.fillRect(lx1, m.ruler.getY() + 1.0f, lx2 - lx1, m.ruler.getHeight() - 2.0f);
                }
            }
        }

        const int maxB = static_cast<int>(std::ceil(clipLen));
        const bool showSubBeats = (pxPerBeat >= 30.0);
        for (int b = 0; b <= maxB; ++b)
        {
            const float rx = prBeatToX(static_cast<double>(b));
            if (rx < m.ruler.getX() - 28.0f || rx > m.ruler.getRight() + 28.0f) continue;
            const bool isBar = (b % bpb) == 0;
            if (!isBar && !showSubBeats) continue;

            g.setColour(MiMOLookAndFeel::borderSubtle.withAlpha(isBar ? 0.90f : 0.45f));
            g.drawLine(rx, m.ruler.getY() + (isBar ? 2.0f : 9.0f), rx, m.ruler.getBottom(), isBar ? 1.25f : 0.8f);
            g.setColour(isBar ? MiMOLookAndFeel::fountainInk : MiMOLookAndFeel::inkMuted);
            g.setFont(juce::Font(juce::Font::getDefaultMonospacedFontName(), isBar ? 9.8f : 8.6f,
                                 isBar ? juce::Font::bold : juce::Font::plain));
            const juce::String lbl = isBar ? juce::String((b / bpb) + 1)
                                           : (juce::String((b / bpb) + 1) + "." + juce::String((b % bpb) + 1));
            g.drawText(lbl, static_cast<int>(rx + 3.0f), static_cast<int>(m.ruler.getY()),
                       34, static_cast<int>(m.ruler.getHeight()), juce::Justification::centredLeft);
        }

        if (playRelBeat >= scrollBeat && playRelBeat <= scrollBeat + visBeats && playRelBeat <= clipLen)
        {
            const float phX = prBeatToX(playRelBeat);
            juce::Path tri;
            tri.addTriangle(phX - 5.0f, m.ruler.getY() + 1.0f, phX + 5.0f, m.ruler.getY() + 1.0f, phX, m.ruler.getY() + 8.0f);
            g.setColour(MiMOLookAndFeel::crayonCherry);
            g.fillPath(tri);
            g.drawLine(phX, m.ruler.getY() + 6.0f, phX, m.ruler.getBottom(), 1.8f);
        }
    }

    // 3. Acoustic Piano Keyboard & Row Bands
    const auto pitches = buildVisiblePitchList(st, trSnap.projectKeyRoot, trSnap.projectScaleIdx);
    const float rowH = m.grid.getHeight() / static_cast<float>(std::max<size_t>(1, pitches.size()));

    for (int i = 0; i < static_cast<int>(pitches.size()); ++i)
    {
        const int p = pitches[static_cast<size_t>(i)];
        const float y = m.grid.getY() + static_cast<float>(i) * rowH;
        const bool black = isBlackKey(p);
        const bool inScale = isPitchInProjectScale(p, trSnap.projectKeyRoot, trSnap.projectScaleIdx);
        const bool isRoot = ((p % 12) == trSnap.projectKeyRoot);
        const bool isHoverRow = (st.pianoRollHoverPitch == p);
        const bool isAudition = (st.auditionPitch == p && st.auditionNodeId.isNotEmpty());

        juce::Colour rowCol = black ? MiMOLookAndFeel::paperBg.darker(0.06f).withAlpha(0.75f)
                                    : MiMOLookAndFeel::paperCard.withAlpha(0.58f);
        if (!st.scaleFoldEnabled && !inScale) rowCol = MiMOLookAndFeel::paperBg.darker(0.08f).withAlpha(0.84f);
        if (isRoot) rowCol = rowCol.interpolatedWith(clip->colour, 0.14f);
        if (isHoverRow) rowCol = rowCol.interpolatedWith(MiMOLookAndFeel::crayonCyan, 0.12f);

        g.setColour(rowCol);
        g.fillRect(m.grid.getX(), y, m.grid.getWidth(), rowH);
        const bool isOctaveEdge = ((p % 12) == 0);
        g.setColour(MiMOLookAndFeel::borderSubtle.withAlpha(isOctaveEdge ? 0.65f : 0.25f));
        g.drawLine(m.grid.getX(), y + rowH, m.grid.getRight(), y + rowH, isOctaveEdge ? 1.1f : 0.6f);

        // Acoustic keyboard key rendering
        const juce::Rectangle<float> kRect(m.keyCol.getX(), y + 0.5f, m.keyCol.getWidth(), std::max(2.0f, rowH - 1.0f));
        if (!st.scaleFoldEnabled && black)
        {
            g.setColour(MiMOLookAndFeel::paperCard.withAlpha(0.85f));
            g.fillRect(kRect);
            const juce::Rectangle<float> bk(kRect.getX(), kRect.getY(), kRect.getWidth() * 0.64f, kRect.getHeight());
            g.setColour(isAudition ? MiMOLookAndFeel::crayonCherry
                                   : (isHoverRow ? juce::Colour(0xFF3E4452) : juce::Colour(0xFF23262E)));
            g.fillRoundedRectangle(bk.withLeft(bk.getX() - 2.0f), 2.5f);
            g.setColour(MiMOLookAndFeel::fountainInk.withAlpha(0.35f));
            g.drawRoundedRectangle(bk.withLeft(bk.getX() - 2.0f), 2.5f, 0.7f);
            if (rowH >= 11.5f)
            {
                g.setColour(juce::Colour(0xFFF1F5F9).withAlpha(isHoverRow || isAudition ? 1.0f : 0.80f));
                g.setFont(juce::Font(juce::jlimit(7.8f, 9.6f, rowH * 0.75f), juce::Font::plain));
                g.drawText(midiNoteName(p), bk.reduced(3.0f, 0.0f).toNearestInt(), juce::Justification::centredLeft);
            }
        }
        else
        {
            juce::Colour wCol = MiMOLookAndFeel::paperCard;
            if (isAudition) wCol = MiMOLookAndFeel::crayonCyan.withAlpha(0.55f);
            else if (isHoverRow) wCol = MiMOLookAndFeel::crayonCyan.withAlpha(0.22f);
            else if (isRoot) wCol = wCol.interpolatedWith(clip->colour, 0.22f);
            g.setColour(wCol);
            g.fillRect(kRect);
            g.setColour(MiMOLookAndFeel::borderSubtle.withAlpha(isOctaveEdge ? 0.75f : 0.35f));
            g.drawLine(kRect.getX(), kRect.getBottom(), kRect.getRight(), kRect.getBottom(), isOctaveEdge ? 1.1f : 0.6f);

            if (isRoot)
            {
                g.setColour(clip->colour);
                g.fillRect(kRect.getX(), kRect.getY() + 1.0f, 3.0f, std::max(2.0f, kRect.getHeight() - 2.0f));
            }
            const bool showLbl = (rowH >= 11.0f) || isOctaveEdge || isRoot || isHoverRow || st.scaleFoldEnabled;
            if (showLbl)
            {
                g.setColour(MiMOLookAndFeel::fountainInk.withAlpha(isOctaveEdge || isRoot || isHoverRow ? 0.96f : 0.72f));
                g.setFont(juce::Font(juce::jlimit(8.2f, 10.2f, std::max(9.0f, rowH * 0.78f)),
                                     (isOctaveEdge || isRoot) ? juce::Font::bold : juce::Font::plain));
                g.drawText(midiNoteName(p), kRect.reduced(5.0f, 0.0f).toNearestInt(), juce::Justification::centredRight);
            }
        }
    }

    // 4. Grid Lines, Ghost Notes, MIDI Notes, Previews & Playhead
    {
        juce::Graphics::ScopedSaveState gsGrid(g);
        g.reduceClipRegion(m.grid.toNearestInt());

        // Alternating zebra bars
        const int firstBar = std::max(0, static_cast<int>(std::floor(scrollBeat / bpb)));
        const int lastBar = static_cast<int>(std::ceil((scrollBeat + visBeats) / bpb));
        for (int bar = firstBar; bar <= lastBar; ++bar)
        {
            if ((bar % 2) == 1)
            {
                const float bx1 = prBeatToX(static_cast<double>(bar * bpb));
                const float bx2 = prBeatToX(static_cast<double>((bar + 1) * bpb));
                g.setColour(MiMOLookAndFeel::fountainInk.withAlpha(0.025f));
                g.fillRect(bx1, m.grid.getY(), bx2 - bx1, m.grid.getHeight());
            }
        }

        const double step = (pxPerBeat >= 140.0) ? 0.125 : (pxPerBeat >= 44.0 ? 0.25 : (pxPerBeat >= 22.0 ? 0.5 : 1.0));
        const double bStart = std::max(0.0, std::floor(scrollBeat / step) * step);
        const double bEnd = std::min(clipLen, scrollBeat + visBeats + step);
        for (double b = bStart; b <= bEnd + 1e-5; b += step)
        {
            const float gx = prBeatToX(b);
            const bool isBeat = (std::abs(b - std::round(b)) < 1e-4);
            const int beatInt = static_cast<int>(std::round(b));
            const bool isBar = isBeat && ((beatInt % bpb) == 0);
            g.setColour(MiMOLookAndFeel::borderSubtle.withAlpha(isBar ? 0.90f : (isBeat ? 0.48f : 0.18f)));
            g.drawLine(gx, m.grid.getY(), gx, m.grid.getBottom(), isBar ? 1.35f : (isBeat ? 0.95f : 0.6f));
        }

        const float clipEndX = prBeatToX(clipLen);
        if (clipEndX < m.grid.getRight())
        {
            g.setColour(MiMOLookAndFeel::paperBg.withAlpha(0.55f));
            g.fillRect(clipEndX, m.grid.getY(), m.grid.getRight() - clipEndX, m.grid.getHeight());
            g.setColour(MiMOLookAndFeel::crayonCherry.withAlpha(0.45f));
            g.drawLine(clipEndX, m.grid.getY(), clipEndX, m.grid.getBottom(), 1.2f);
        }

        if (st.ghostNotesEnabled && trk != nullptr)
        {
            for (const auto& otherTrk : comp.timeline.tracks)
            {
                if (otherTrk.id == trk->id || otherTrk.mute) continue;
                for (const auto& oc : otherTrk.clips)
                {
                    if (oc.type != mimo::data::TimelineClip::Type::Midi || oc.muted) continue;
                    for (const auto& mn : oc.midiNotes)
                    {
                        const double relToEdited = (oc.startBeat + mn.startBeat) - clip->startBeat;
                        if (relToEdited + mn.lengthBeats < scrollBeat || relToEdited > scrollBeat + visBeats) continue;
                        for (int i = 0; i < static_cast<int>(pitches.size()); ++i)
                        {
                            if (pitches[static_cast<size_t>(i)] != mn.pitch) continue;
                            const float gx = prBeatToX(relToEdited);
                            const float gw = std::max(4.0f, static_cast<float>(mn.lengthBeats * pxPerBeat));
                            const float gy = m.grid.getY() + static_cast<float>(i) * rowH + 1.5f;
                            const float gh = std::max(3.0f, rowH - 3.0f);
                            g.setColour(otherTrk.colour.withAlpha(0.14f));
                            g.fillRoundedRectangle(gx, gy, gw, gh, 2.5f);
                            g.setColour(otherTrk.colour.withAlpha(0.32f));
                            g.drawRoundedRectangle(gx, gy, gw, gh, 2.5f, 0.8f);
                            break;
                        }
                    }
                }
            }
        }

        for (const auto& mn : clip->midiNotes)
        {
            const float nx = prBeatToX(mn.startBeat);
            const float nw = std::max(6.0f, static_cast<float>(mn.lengthBeats * pxPerBeat));
            if (nx + nw < m.grid.getX() || nx > m.grid.getRight()) continue;
            const bool isSel = st.isNoteSelected(mn.id);
            const bool isHov = (st.pianoRollHoverNoteId == mn.id);

            for (int i = 0; i < static_cast<int>(pitches.size()); ++i)
            {
                if (pitches[static_cast<size_t>(i)] != mn.pitch) continue;
                const float ny = m.grid.getY() + static_cast<float>(i) * rowH + 1.0f;
                const float nh = std::max(4.0f, rowH - 2.0f);
                const juce::Colour bodyCol = mn.muted ? MiMOLookAndFeel::inkMuted.withAlpha(0.24f)
                                                      : clip->colour.withAlpha(0.50f + mn.velocity * 0.48f);
                g.setColour(bodyCol);
                g.fillRoundedRectangle(nx, ny, nw, nh, 3.2f);

                if (!mn.muted && nh >= 7.0f && nw >= 8.0f)
                {
                    const float velW = std::max(3.0f, (nw - 4.0f) * juce::jlimit(0.05f, 1.0f, mn.velocity));
                    g.setColour(bodyCol.brighter(0.55f).withAlpha(0.9f));
                    g.fillRoundedRectangle(nx + 2.0f, ny + nh - 3.2f, velW, 2.2f, 1.0f);
                }

                if (mn.muted)
                {
                    const float dashes[2] = { 4.0f, 3.0f };
                    juce::Path boxP;
                    boxP.addRoundedRectangle(nx, ny, nw, nh, 3.2f);
                    juce::Path dashed;
                    juce::PathStrokeType(1.1f).createDashedStroke(dashed, boxP, dashes, 2);
                    g.setColour(MiMOLookAndFeel::inkMuted.withAlpha(0.85f));
                    g.fillPath(dashed);
                    g.drawLine(nx + 2.0f, ny + nh * 0.5f, nx + nw - 2.0f, ny + nh * 0.5f, 1.1f);
                }
                else
                {
                    g.setColour(isSel ? MiMOLookAndFeel::fountainInk : (isHov ? MiMOLookAndFeel::crayonCyan : clip->colour.darker(0.38f)));
                    g.drawRoundedRectangle(nx, ny, nw, nh, 3.2f, isSel ? 2.1f : (isHov ? 1.6f : 1.0f));
                    if (isSel)
                    {
                        g.setColour(clip->colour.brighter(0.65f));
                        g.drawRoundedRectangle(nx + 1.5f, ny + 1.5f, std::max(2.0f, nw - 3.0f), std::max(2.0f, nh - 3.0f), 2.2f, 1.0f);
                    }
                }

                if (isHov && (st.pianoRollHoverEdge == 1 || st.pianoRollHoverEdge == 3) && nw >= 10.0f)
                {
                    const float hx = (st.pianoRollHoverEdge == 1) ? (nx + 1.5f) : (nx + nw - 4.5f);
                    g.setColour(MiMOLookAndFeel::fountainInk.withAlpha(0.9f));
                    g.fillRoundedRectangle(hx, ny + 2.0f, 3.0f, std::max(2.0f, nh - 4.0f), 1.5f);
                }

                if (nh >= 11.0f && nw >= 22.0f)
                {
                    const juce::Colour txtCol = mn.muted ? MiMOLookAndFeel::inkMuted
                                                         : (bodyCol.getPerceivedBrightness() > 0.56f ? juce::Colour(0xFF101318) : juce::Colour(0xFFF8FAFC));
                    g.setColour(txtCol);
                    g.setFont(juce::Font(juce::jlimit(8.2f, 10.0f, nh * 0.65f), juce::Font::bold));
                    g.drawText(midiNoteName(mn.pitch), static_cast<int>(nx + 4.0f), static_cast<int>(ny),
                               static_cast<int>(nw - 6.0f), static_cast<int>(nh - 1.5f), juce::Justification::centredLeft, true);
                }
                break;
            }
        }

        // Ghost Preview (Draw Tool) & Slice Cut Line (Slice Tool)
        if (st.dragKind == TimelineUiState::DragKind::None && st.pianoRollHoverPitch >= 0 && st.pianoRollHoverBeat >= 0.0)
        {
            if (st.pianoRollTool == PianoRollTool::Draw && st.pianoRollHoverNoteId == 0)
            {
                for (int i = 0; i < static_cast<int>(pitches.size()); ++i)
                {
                    if (pitches[static_cast<size_t>(i)] != st.pianoRollHoverPitch) continue;
                    const float gx = prBeatToX(st.pianoRollHoverBeat);
                    const float gw = std::max(8.0f, static_cast<float>(st.pianoRollLastNoteLen * pxPerBeat));
                    const float gy = m.grid.getY() + static_cast<float>(i) * rowH + 1.0f;
                    const float gh = std::max(4.0f, rowH - 2.0f);
                    g.setColour(clip->colour.withAlpha(0.24f));
                    g.fillRoundedRectangle(gx, gy, gw, gh, 3.2f);
                    const float dashes[2] = { 4.0f, 3.0f };
                    juce::Path gp, dashed;
                    gp.addRoundedRectangle(gx, gy, gw, gh, 3.2f);
                    juce::PathStrokeType(1.2f).createDashedStroke(dashed, gp, dashes, 2);
                    g.setColour(clip->colour.withAlpha(0.85f));
                    g.fillPath(dashed);
                    break;
                }
            }
            else if (st.pianoRollTool == PianoRollTool::Slice && st.pianoRollHoverNoteId != 0)
            {
                const float cx = prBeatToX(st.pianoRollHoverBeat);
                g.setColour(MiMOLookAndFeel::crayonCherry.withAlpha(0.88f));
                g.drawDashedLine(juce::Line<float>(cx, m.grid.getY(), cx, m.grid.getBottom()),
                                 std::vector<float>{ 4.0f, 3.0f }.data(), 2, 1.6f);
            }
        }

        if (clip->midiNotes.empty())
        {
            g.setColour(MiMOLookAndFeel::inkMuted.withAlpha(0.80f));
            g.setFont(juce::Font(11.5f));
            g.drawText("Click sulla griglia per inserire note · Click destro per menu o cancella",
                       m.grid.reduced(16.0f).toNearestInt(), juce::Justification::centred, true);
        }

        if (st.pianoRollMarqueeActive)
        {
            const auto mq = juce::Rectangle<float>::leftTopRightBottom(
                std::min(st.pianoRollMarqueeStart.x, st.pianoRollMarqueeEnd.x),
                std::min(st.pianoRollMarqueeStart.y, st.pianoRollMarqueeEnd.y),
                std::max(st.pianoRollMarqueeStart.x, st.pianoRollMarqueeEnd.x),
                std::max(st.pianoRollMarqueeStart.y, st.pianoRollMarqueeEnd.y));
            g.setColour(MiMOLookAndFeel::crayonCyan.withAlpha(0.18f));
            g.fillRect(mq);
            g.setColour(MiMOLookAndFeel::crayonCyan);
            g.drawRect(mq, 1.3f);
        }

        if (playRelBeat >= scrollBeat && playRelBeat <= scrollBeat + visBeats && playRelBeat <= clipLen)
        {
            const float phX = prBeatToX(playRelBeat);
            g.setColour(MiMOLookAndFeel::crayonCherry);
            g.drawLine(phX, m.grid.getY(), phX, m.grid.getBottom(), 1.8f);
        }
    }

    // 5. Horizontal & Vertical Scrollbars
    {
        g.setColour(MiMOLookAndFeel::paperBg.withAlpha(0.72f));
        g.fillRoundedRectangle(m.hScroll, 4.0f);
        const auto hThumb = computeHScrollThumb(m, st, clipLen, pxPerBeat);
        const bool zoomedH = (st.pianoRollPixelsPerBeat > 0.0);
        g.setColour(zoomedH ? MiMOLookAndFeel::crayonCyan.withAlpha(0.78f) : MiMOLookAndFeel::borderSubtle.withAlpha(0.55f));
        g.fillRoundedRectangle(hThumb, 3.0f);
        if (hThumb.getWidth() >= 24.0f)
        {
            g.setColour(MiMOLookAndFeel::fountainInk.withAlpha(0.65f));
            g.fillRect(hThumb.getX() + 3.0f, hThumb.getY() + 1.5f, 1.5f, hThumb.getHeight() - 3.0f);
            g.fillRect(hThumb.getRight() - 4.5f, hThumb.getY() + 1.5f, 1.5f, hThumb.getHeight() - 3.0f);
        }

        g.setColour(MiMOLookAndFeel::paperBg.withAlpha(0.72f));
        g.fillRoundedRectangle(m.vScroll, 4.0f);
        for (const auto& mn : clip->midiNotes)
        {
            const float normP = 1.0f - juce::jlimit(0.0f, 1.0f, static_cast<float>(mn.pitch - 12) / 96.0f);
            const float py = m.vScroll.getY() + normP * (m.vScroll.getHeight() - 2.0f);
            g.setColour(clip->colour.withAlpha(0.55f));
            g.fillRect(m.vScroll.getX() + 2.0f, py, m.vScroll.getWidth() - 4.0f, 1.6f);
        }
        const auto vThumb = computeVScrollThumb(m, st);
        g.setColour(MiMOLookAndFeel::crayonCyan.withAlpha(0.72f));
        g.fillRoundedRectangle(vThumb, 3.0f);
    }

    // 6. Velocity Header & Chord-Aware Velocity Lane + Ramp Line
    g.setColour(MiMOLookAndFeel::paperBg.withAlpha(0.62f));
    g.fillRoundedRectangle(m.velHeader, 5.0f);
    g.fillRoundedRectangle(m.velLane, 5.0f);
    g.setColour(MiMOLookAndFeel::borderSubtle.withAlpha(0.70f));
    g.drawRoundedRectangle(m.velLane, 5.0f, 0.9f);
    g.setColour(MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font(9.0f, juce::Font::bold));
    g.drawText("VEL", m.velHeader.withBottom(m.velHeader.getCentreY()).toNearestInt(), juce::Justification::centredBottom);
    g.setFont(juce::Font(8.2f));
    g.drawText("Shift: Rampa", m.velHeader.withTop(m.velHeader.getCentreY()).toNearestInt(), juce::Justification::centredTop);

    {
        juce::Graphics::ScopedSaveState gsVel(g);
        g.reduceClipRegion(m.velLane.toNearestInt());
        for (float frac : { 0.25f, 0.50f, 0.75f })
        {
            const float gy = m.velLane.getBottom() - 3.0f - frac * std::max(6.0f, m.velLane.getHeight() - 8.0f);
            g.setColour(MiMOLookAndFeel::borderSubtle.withAlpha(0.28f));
            g.drawLine(m.velLane.getX() + 2.0f, gy, m.velLane.getRight() - 2.0f, gy, 0.7f);
        }

        auto drawStems = [&](bool selectedPass)
        {
            for (const auto& mn : clip->midiNotes)
            {
                const bool isSel = st.isNoteSelected(mn.id);
                if (isSel != selectedPass) continue;
                const float vx = prBeatToX(mn.startBeat) + 4.0f;
                if (vx < m.velLane.getX() - 4.0f || vx > m.velLane.getRight() + 4.0f) continue;
                const float vyTop = m.velLane.getBottom() - 3.0f - juce::jlimit(0.05f, 1.0f, mn.velocity) * std::max(8.0f, m.velLane.getHeight() - 8.0f);
                const juce::Colour sCol = mn.muted ? MiMOLookAndFeel::inkMuted.withAlpha(0.4f)
                                                   : (isSel ? MiMOLookAndFeel::fountainInk : clip->colour);
                g.setColour(sCol);
                g.drawLine(vx, m.velLane.getBottom() - 2.0f, vx, vyTop, isSel ? 2.4f : 1.7f);
                const float rCap = isSel ? 4.2f : 3.2f;
                g.fillEllipse(vx - rCap, vyTop - rCap, rCap * 2.0f, rCap * 2.0f);
                if (isSel)
                {
                    g.setColour(clip->colour);
                    g.fillEllipse(vx - 2.0f, vyTop - 2.0f, 4.0f, 4.0f);
                }
            }
        };
        drawStems(false);
        drawStems(true);

        if (st.pianoRollVelRampActive)
        {
            g.setColour(MiMOLookAndFeel::crayonCyan);
            g.drawDashedLine(juce::Line<float>(st.pianoRollVelRampStart, st.pianoRollVelRampEnd),
                             std::vector<float>{ 5.0f, 3.0f }.data(), 2, 1.8f);
        }
        if (playRelBeat >= scrollBeat && playRelBeat <= scrollBeat + visBeats && playRelBeat <= clipLen)
        {
            const float phX = prBeatToX(playRelBeat);
            g.setColour(MiMOLookAndFeel::crayonCherry);
            g.drawLine(phX, m.velLane.getY(), phX, m.velLane.getBottom(), 1.8f);
        }
    }
}

} // namespace mimo
