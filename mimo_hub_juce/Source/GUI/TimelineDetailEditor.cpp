#include "TimelineView.h"
#include "TimelinePianoRoll.h"
#include "TimelineGestureEditor.h"
#include "MainComponent.h"
#include "MiMOLookAndFeel.h"
#include "StudioUiPrimitives.h"
#include "../Audio/SampleBufferCache.h"
#include <algorithm>
#include <cmath>

namespace mimo
{

namespace
{
bool findClipPtr(mimo::data::TimelineProject& proj, const juce::String& clipId,
                 mimo::data::TimelineTrack** outTrk, mimo::data::TimelineClip** outClip)
{
    for (auto& t : proj.tracks)
    {
        for (auto& c : t.clips)
        {
            if (c.id == clipId)
            {
                if (outTrk) *outTrk = &t;
                if (outClip) *outClip = &c;
                return true;
            }
        }
    }
    return false;
}

bool findGestureLaneTarget(mimo::data::TimelineProject& proj, const TimelineUiState& st,
                           mimo::data::TimelineTrack*& outTrk, int& outTrkIdx, int& outLaneIdx)
{
    outTrk = nullptr;
    outTrkIdx = -1;
    outLaneIdx = -1;
    const juce::String prefId = st.selectedAutoTrackId.isNotEmpty() ? st.selectedAutoTrackId : st.selectedTrackId;
    for (int ti = 0; ti < static_cast<int>(proj.tracks.size()); ++ti)
    {
        auto& t = proj.tracks[static_cast<size_t>(ti)];
        if (t.id == prefId && !t.automationLanes.empty())
        {
            outTrk = &t;
            outTrkIdx = ti;
            outLaneIdx = (st.selectedAutoLaneIdx >= 0 && st.selectedAutoLaneIdx < static_cast<int>(t.automationLanes.size()))
                             ? st.selectedAutoLaneIdx : 0;
            return true;
        }
    }
    for (int ti = 0; ti < static_cast<int>(proj.tracks.size()); ++ti)
    {
        auto& t = proj.tracks[static_cast<size_t>(ti)];
        if (!t.automationLanes.empty())
        {
            outTrk = &t;
            outTrkIdx = ti;
            outLaneIdx = 0;
            return true;
        }
    }
    return false;
}

void drawDetailPill(juce::Graphics& g, const juce::Rectangle<float>& br, const juce::String& lbl,
                    bool on, juce::Colour col, bool hovered)
{
    if (br.isEmpty()) return;
    g.setColour(on ? col.withAlpha(0.30f) : (hovered ? MiMOLookAndFeel::paperCard.brighter(0.08f) : MiMOLookAndFeel::paperCard));
    g.fillRoundedRectangle(br, 5.5f);
    g.setColour(on ? col : (hovered ? MiMOLookAndFeel::fountainInk.withAlpha(0.55f) : MiMOLookAndFeel::borderSubtle));
    g.drawRoundedRectangle(br, 5.5f, on ? 1.3f : 1.0f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(10.1f, on ? juce::Font::bold : juce::Font::plain));
    g.drawText(lbl, br.toNearestInt(), juce::Justification::centred, true);
}

juce::String fadeCurveShortName(mimo::data::TimelineClip::FadeCurveType shape)
{
    switch (shape)
    {
        case mimo::data::TimelineClip::FadeCurveType::Linear:        return "Lin";
        case mimo::data::TimelineClip::FadeCurveType::ConstantPower: return "Pow";
        case mimo::data::TimelineClip::FadeCurveType::FastLog:       return "Log";
        case mimo::data::TimelineClip::FadeCurveType::SlowExp:       return "Exp";
        case mimo::data::TimelineClip::FadeCurveType::SCurve:        return "S-Crv";
    }
    return "Pow";
}

mimo::data::TimelineClip::FadeCurveType nextFadeShape(mimo::data::TimelineClip::FadeCurveType s) noexcept
{
    return static_cast<mimo::data::TimelineClip::FadeCurveType>((static_cast<int>(s) + 1) % 5);
}

struct DetailAudioLayout
{
    juce::Rectangle<float> barGain, barFadeIn, barFadeOut, barPitch;
    juce::Rectangle<float> btnFadeInCurve, btnFadeOutCurve, btnReverse, btnLoop, btnNorm;
    juce::Rectangle<float> waveBox;
    std::vector<std::pair<juce::String, juce::Rectangle<float>>> takeBtns;

    static DetailAudioLayout build(const juce::Rectangle<float>& r, const juce::Rectangle<float>& head,
                                   const mimo::data::TimelineTrack* trk, const mimo::data::TimelineClip* clip)
    {
        DetailAudioLayout d;
        const juce::Rectangle<float> body = r.withTop(head.getBottom() + 6.0f).reduced(14.0f, 6.0f);
        const float row1Y = body.getY();
        const float w4 = (body.getWidth() - 36.0f) * 0.25f;
        d.barGain    = { body.getX(), row1Y, w4, 26.0f };
        d.barFadeIn  = { d.barGain.getRight() + 12.0f, row1Y, w4, 26.0f };
        d.barFadeOut = { d.barFadeIn.getRight() + 12.0f, row1Y, w4, 26.0f };
        d.barPitch   = { d.barFadeOut.getRight() + 12.0f, row1Y, w4, 26.0f };

        const float row2Y = row1Y + 32.0f;
        d.btnFadeInCurve  = { body.getX(), row2Y, 76.0f, 22.0f };
        d.btnFadeOutCurve = { d.btnFadeInCurve.getRight() + 6.0f, row2Y, 80.0f, 22.0f };
        d.btnReverse      = { d.btnFadeOutCurve.getRight() + 8.0f, row2Y, 68.0f, 22.0f };
        d.btnLoop         = { d.btnReverse.getRight() + 6.0f, row2Y, 56.0f, 22.0f };
        d.btnNorm         = { d.btnLoop.getRight() + 6.0f, row2Y, 80.0f, 22.0f };

        if (trk != nullptr && clip != nullptr && clip->takeGroupId > 0)
        {
            float tx = d.btnNorm.getRight() + 14.0f;
            for (const auto& tc : trk->clips)
            {
                if (tc.takeGroupId == clip->takeGroupId)
                {
                    d.takeBtns.push_back({ tc.id, { tx, row2Y, 34.0f, 22.0f } });
                    tx += 38.0f;
                }
            }
        }
        const float waveTop = row2Y + 28.0f;
        d.waveBox = { body.getX(), waveTop, body.getWidth(), std::max(36.0f, body.getBottom() - waveTop - 2.0f) };
        return d;
    }
};

struct DetailGestureLayout
{
    juce::Rectangle<float> btnSmooth, btnFade, btnScale, btnStep, btnInvert, btnLfo, btnSave, btnClose;
    juce::Rectangle<float> curveBox;

    static DetailGestureLayout build(const juce::Rectangle<float>& r, const juce::Rectangle<float>& head)
    {
        DetailGestureLayout g;
        float rx = head.getRight() - 8.0f;
        const float y = head.getY() + 4.0f, h = 22.0f;
        auto pushRight = [&](float w, float gap) -> juce::Rectangle<float>
        {
            juce::Rectangle<float> b(rx - w, y, w, h);
            rx -= (w + gap);
            return b;
        };
        g.btnClose  = pushRight(24.0f, 6.0f);
        g.btnSave   = pushRight(86.0f, 6.0f);
        g.btnLfo    = pushRight(62.0f, 4.0f);
        g.btnInvert = pushRight(56.0f, 4.0f);
        g.btnStep   = pushRight(70.0f, 4.0f);
        g.btnScale  = pushRight(78.0f, 4.0f);
        g.btnFade   = pushRight(72.0f, 4.0f);
        g.btnSmooth = pushRight(78.0f, 4.0f);

        g.curveBox = r.withTop(head.getBottom() + 8.0f).reduced(14.0f, 8.0f);
        return g;
    }
};
} // namespace

void TimelineView::paintDetailEditor(juce::Graphics& g, MainComponent& comp,
                                     const TimelineLayout& lay, const TimelineUiState& st)
{
    const auto& r = lay.detailRect;
    const juce::Rectangle<float> head(r.getX(), r.getY(), r.getWidth(), 34.0f);

    mimo::data::TimelineTrack* trk = nullptr;
    mimo::data::TimelineClip* clip = nullptr;
    if (!findClipPtr(comp.timeline, st.detailClipId, &trk, &clip))
    {
        mimo::data::TimelineTrack* gTrk = nullptr;
        int gTrkIdx = -1, gLaneIdx = -1;
        if (!findGestureLaneTarget(comp.timeline, st, gTrk, gTrkIdx, gLaneIdx))
        {
            g.setColour(MiMOLookAndFeel::inkMuted);
            g.setFont(juce::Font(12.0f));
            g.drawText("Seleziona o fai doppio click su una clip o corsia Gesti 3D per aprirla nel Detail Editor.",
                       r.reduced(16.0f).toNearestInt(), juce::Justification::centred, true);
            return;
        }

        const auto& lane = gTrk->automationLanes[static_cast<size_t>(gLaneIdx)];
        ui::drawStudioPanel(g, r, 12.0f, lane.colour, 0.05f);
        g.setColour(lane.colour.withAlpha(0.18f));
        g.fillRoundedRectangle(head, 10.0f);

        const auto gl = DetailGestureLayout::build(r, head);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(11.8f, juce::Font::bold));
        g.drawText("REFINE GESTI 3D: " + lane.label + " (" + juce::String(static_cast<int>(lane.points.size())) + " nodi)",
                   static_cast<int>(head.getX() + 12.0f), static_cast<int>(head.getY()),
                   std::max(40, static_cast<int>(gl.btnSmooth.getX() - (head.getX() + 18.0f))),
                   static_cast<int>(head.getHeight()), juce::Justification::centredLeft, true);

        drawDetailPill(g, gl.btnSmooth, "Fluidifica", false, MiMOLookAndFeel::crayonCyan,   gl.btnSmooth.contains(st.lastMousePos));
        drawDetailPill(g, gl.btnFade,   "Fade In/Out", false, MiMOLookAndFeel::crayonSage,  gl.btnFade.contains(st.lastMousePos));
        drawDetailPill(g, gl.btnScale,  "Scala 25-75%", false, MiMOLookAndFeel::crayonOchre, gl.btnScale.contains(st.lastMousePos));
        drawDetailPill(g, gl.btnStep,   "Step 1/16",  false, MiMOLookAndFeel::crayonLilac,  gl.btnStep.contains(st.lastMousePos));
        drawDetailPill(g, gl.btnInvert, "Inverti",    false, MiMOLookAndFeel::crayonPeach,  gl.btnInvert.contains(st.lastMousePos));
        drawDetailPill(g, gl.btnLfo,    "+ LFO",      false, MiMOLookAndFeel::crayonCyan,   gl.btnLfo.contains(st.lastMousePos));
        drawDetailPill(g, gl.btnSave,   "Salva Picker", false, MiMOLookAndFeel::crayonSage, gl.btnSave.contains(st.lastMousePos));
        drawDetailPill(g, gl.btnClose,  "X",          false, MiMOLookAndFeel::crayonCherry, gl.btnClose.contains(st.lastMousePos));

        g.setColour(MiMOLookAndFeel::paperBg.withAlpha(0.70f));
        g.fillRoundedRectangle(gl.curveBox, 8.0f);
        g.setColour(MiMOLookAndFeel::borderSubtle);
        g.drawRoundedRectangle(gl.curveBox, 8.0f, 1.0f);

        const double totalB = std::max(16.0, comp.timeline.getMaxBeatLength());
        auto gx = [&](double beat) -> float {
            return gl.curveBox.getX() + static_cast<float>(juce::jlimit(0.0, 1.0, beat / totalB)) * gl.curveBox.getWidth();
        };
        auto gy = [&](float val) -> float {
            return gl.curveBox.getBottom() - 8.0f - juce::jlimit(0.0f, 1.0f, val) * std::max(12.0f, gl.curveBox.getHeight() - 16.0f);
        };

        juce::Path curve;
        const int samples = 140;
        for (int s = 0; s <= samples; ++s)
        {
            const double b = (static_cast<double>(s) / static_cast<double>(samples)) * totalB;
            const float px = gx(b);
            const float py = gy(lane.evaluate(b));
            if (s == 0) curve.startNewSubPath(px, py);
            else curve.lineTo(px, py);
        }
        g.setColour(lane.colour);
        g.strokePath(curve, juce::PathStrokeType(2.2f));
        for (const auto& pt : lane.points)
        {
            const float px = gx(pt.beatPos);
            const float py = gy(pt.value);
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.fillEllipse(px - 3.5f, py - 3.5f, 7.0f, 7.0f);
            g.setColour(lane.colour);
            g.fillEllipse(px - 2.2f, py - 2.2f, 4.4f, 4.4f);
        }
        const float phX = gx(comp.audioEngine.getGlobalTransport().getContinuousBeatPos());
        g.setColour(MiMOLookAndFeel::crayonCherry);
        g.drawLine(phX, gl.curveBox.getY(), phX, gl.curveBox.getBottom(), 1.8f);
        return;
    }

    ui::drawStudioPanel(g, r, 12.0f, clip->colour, 0.05f);
    g.setColour(clip->colour.withAlpha(0.18f));
    g.fillRoundedRectangle(head, 10.0f);

    const double playRelBeat = comp.audioEngine.getGlobalTransport().getContinuousBeatPos() - clip->startBeat;

    if (clip->type == mimo::data::TimelineClip::Type::Audio)
    {
        const juce::Rectangle<float> closeBtn(head.getRight() - 34.0f, head.getY() + 4.0f, 26.0f, 22.0f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(12.0f, juce::Font::bold));
        g.drawText("ISPETTORE AUDIO: " + clip->name,
                   static_cast<int>(head.getX() + 12.0f), static_cast<int>(head.getY()),
                   std::max(40, static_cast<int>(closeBtn.getX() - (head.getX() + 16.0f))),
                   static_cast<int>(head.getHeight()), juce::Justification::centredLeft, true);
        drawDetailPill(g, closeBtn, "X", false, MiMOLookAndFeel::crayonCherry, closeBtn.contains(st.lastMousePos));

        const auto d = DetailAudioLayout::build(r, head, trk, clip);
        auto drawSliderBar = [&](const juce::Rectangle<float>& sb, const juce::String& label, float normVal, juce::Colour col)
        {
            const float fw = sb.getWidth() * juce::jlimit(0.0f, 1.0f, normVal);
            g.setColour(MiMOLookAndFeel::paperBg);
            g.fillRoundedRectangle(sb, 6.0f);
            g.setColour(col.withAlpha(0.30f));
            g.fillRoundedRectangle(sb.withWidth(fw), 6.0f);
            g.setColour(col);
            g.fillRect(sb.getX() + 2.0f, sb.getBottom() - 2.2f, std::max(0.0f, fw - 4.0f), 2.2f);
            g.setColour(col);
            g.drawRoundedRectangle(sb, 6.0f, 1.1f);
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(10.6f, juce::Font::bold));
            g.drawText(label, sb.toNearestInt(), juce::Justification::centred);
        };

        const float gainDb = (clip->gain > 0.002f) ? 20.0f * std::log10(clip->gain) : -60.0f;
        drawSliderBar(d.barGain, juce::String("Gain: ") + (gainDb >= 0.0f ? "+" : "") + juce::String(gainDb, 1) + " dB", clip->gain / 2.0f, clip->colour);
        drawSliderBar(d.barFadeIn, "Fade In: " + juce::String(clip->fadeInBeats, 2) + " b",
                      static_cast<float>(clip->fadeInBeats / std::max(1.0, clip->lengthBeats * 0.5)), MiMOLookAndFeel::crayonCyan);
        drawSliderBar(d.barFadeOut, "Fade Out: " + juce::String(clip->fadeOutBeats, 2) + " b",
                      static_cast<float>(clip->fadeOutBeats / std::max(1.0, clip->lengthBeats * 0.5)), MiMOLookAndFeel::crayonOchre);
        drawSliderBar(d.barPitch, juce::String("Pitch: ") + (clip->pitchSemitones >= 0.0f ? "+" : "") + juce::String(juce::roundToInt(clip->pitchSemitones)) + " st",
                      (clip->pitchSemitones + 24.0f) / 48.0f, MiMOLookAndFeel::crayonLilac);

        drawDetailPill(g, d.btnFadeInCurve,  "In: "  + fadeCurveShortName(clip->fadeInShape),  clip->fadeInBeats > 0.01,  MiMOLookAndFeel::crayonCyan,   d.btnFadeInCurve.contains(st.lastMousePos));
        drawDetailPill(g, d.btnFadeOutCurve, "Out: " + fadeCurveShortName(clip->fadeOutShape), clip->fadeOutBeats > 0.01, MiMOLookAndFeel::crayonOchre,  d.btnFadeOutCurve.contains(st.lastMousePos));
        drawDetailPill(g, d.btnReverse, "Reverse",    clip->reverse, MiMOLookAndFeel::crayonCherry, d.btnReverse.contains(st.lastMousePos));
        drawDetailPill(g, d.btnLoop,    "Loop",       clip->looped,  MiMOLookAndFeel::crayonSage,   d.btnLoop.contains(st.lastMousePos));
        drawDetailPill(g, d.btnNorm,    "Normalizza", false,         MiMOLookAndFeel::crayonCyan,   d.btnNorm.contains(st.lastMousePos));

        for (size_t ti = 0; ti < d.takeBtns.size(); ++ti)
        {
            const auto& tb = d.takeBtns[ti];
            bool activeTake = false;
            for (const auto& tc : trk->clips)
                if (tc.id == tb.first) { activeTake = tc.isActiveCompTake; break; }
            drawDetailPill(g, tb.second, "T" + juce::String(static_cast<int>(ti) + 1), activeTake,
                           MiMOLookAndFeel::crayonOchre, tb.second.contains(st.lastMousePos));
        }

        g.setColour(MiMOLookAndFeel::paperBg.withAlpha(0.65f));
        g.fillRoundedRectangle(d.waveBox, 8.0f);
        if (const auto* dec = mimo::audio::SampleBufferCache::instance().findCached(clip->audioFilePath))
        {
            const auto& peaks = dec->waveformPeaks;
            const int n = static_cast<int>(peaks.size());
            if (n > 1)
            {
                const float midY = d.waveBox.getCentreY();
                const float amp = d.waveBox.getHeight() * 0.42f;
                for (int i = 0; i < n; ++i)
                {
                    const int srcIdx = clip->reverse ? (n - 1 - i) : i;
                    const float x = d.waveBox.getX() + (static_cast<float>(i) / static_cast<float>(n - 1)) * d.waveBox.getWidth();
                    const float y = peaks[static_cast<size_t>(srcIdx)] * amp * juce::jlimit(0.1f, 1.5f, clip->gain);
                    g.setColour(clip->colour.withAlpha(0.86f));
                    g.drawLine(x, midY - y, x, midY + y, 1.8f);
                }
            }
        }
        if (playRelBeat >= 0.0 && playRelBeat <= clip->lengthBeats)
        {
            const float phX = d.waveBox.getX() + static_cast<float>(playRelBeat / std::max(0.25, clip->lengthBeats)) * d.waveBox.getWidth();
            g.setColour(MiMOLookAndFeel::crayonCherry);
            g.drawLine(phX, d.waveBox.getY(), phX, d.waveBox.getBottom(), 1.8f);
        }
        return;
    }

    TimelinePianoRoll::paint(g, comp, lay, st, r, head, trk, clip, playRelBeat);
}

bool TimelineView::handleDetailMouseMove(MainComponent& comp, const TimelineLayout& lay, TimelineUiState& st,
                                         const juce::Point<float>& pt)
{
    mimo::data::TimelineTrack* trk = nullptr;
    mimo::data::TimelineClip* clip = nullptr;
    if (!findClipPtr(comp.timeline, st.detailClipId, &trk, &clip))
        return false;

    const auto& r = lay.detailRect;
    const juce::Rectangle<float> head(r.getX(), r.getY(), r.getWidth(), 34.0f);
    if (clip->type == mimo::data::TimelineClip::Type::Audio)
        return false;

    return TimelinePianoRoll::handleMouseMove(comp, lay, st, r, head, trk, clip, pt);
}

bool TimelineView::handleDetailMouseDown(MainComponent& comp, const TimelineLayout& lay, TimelineUiState& st,
                                         const juce::Point<float>& pt, const juce::MouseEvent& e)
{
    const auto& r = lay.detailRect;
    const juce::Rectangle<float> head(r.getX(), r.getY(), r.getWidth(), 34.0f);

    mimo::data::TimelineTrack* trk = nullptr;
    mimo::data::TimelineClip* clip = nullptr;
    if (!findClipPtr(comp.timeline, st.detailClipId, &trk, &clip))
    {
        mimo::data::TimelineTrack* gTrk = nullptr;
        int gTrkIdx = -1, gLaneIdx = -1;
        if (!findGestureLaneTarget(comp.timeline, st, gTrk, gTrkIdx, gLaneIdx))
            return true;

        const auto gl = DetailGestureLayout::build(r, head);
        auto& lane = gTrk->automationLanes[static_cast<size_t>(gLaneIdx)];
        if (gl.btnClose.contains(pt))  { st.detailOpen = false; saveLayoutPreferences(comp); comp.repaint(); return true; }
        if (gl.btnSmooth.contains(pt)) { pushUndoState(comp); TimelineGestureEditor::applySmooth(lane); comp.markProjectDirty(); comp.repaint(); return true; }
        if (gl.btnFade.contains(pt))   { pushUndoState(comp); TimelineGestureEditor::applyFadeEdges(lane, 0.5, 0.5, 0.5f); comp.markProjectDirty(); comp.repaint(); return true; }
        if (gl.btnScale.contains(pt))  { pushUndoState(comp); TimelineGestureEditor::applyScaleRange(lane, 0.25f, 0.75f); comp.markProjectDirty(); comp.repaint(); return true; }
        if (gl.btnStep.contains(pt))   { pushUndoState(comp); TimelineGestureEditor::applyQuantizeSteps(lane, 0.25); comp.markProjectDirty(); comp.repaint(); return true; }
        if (gl.btnInvert.contains(pt)) { pushUndoState(comp); TimelineGestureEditor::applyInvert(lane); comp.markProjectDirty(); comp.repaint(); return true; }
        if (gl.btnLfo.contains(pt))    { pushUndoState(comp); TimelineGestureEditor::applyOverlayLfo(lane, 1.0, 0.14f); comp.markProjectDirty(); comp.repaint(); return true; }
        if (gl.btnSave.contains(pt))   { TimelineGestureEditor::saveLaneToGesturePicker(comp, gTrkIdx, gLaneIdx); return true; }
        if (gl.curveBox.contains(pt))
        {
            pushUndoState(comp);
            const double totalB = std::max(16.0, comp.timeline.getMaxBeatLength());
            const double bAt = juce::jlimit(0.0, totalB, (static_cast<double>(pt.x - gl.curveBox.getX()) / std::max(1.0f, gl.curveBox.getWidth())) * totalB);
            const float val = juce::jlimit(0.0f, 1.0f, (gl.curveBox.getBottom() - 8.0f - pt.y) / std::max(12.0f, gl.curveBox.getHeight() - 16.0f));
            lane.insertPoint(bAt, val);
            comp.markProjectDirty(); comp.repaint();
        }
        return true;
    }

    if (clip->type == mimo::data::TimelineClip::Type::Audio)
    {
        const juce::Rectangle<float> closeBtn(head.getRight() - 34.0f, head.getY() + 4.0f, 26.0f, 22.0f);
        if (closeBtn.contains(pt)) { st.detailOpen = false; saveLayoutPreferences(comp); comp.repaint(); return true; }

        const auto d = DetailAudioLayout::build(r, head, trk, clip);
        if (d.barGain.contains(pt))
        {
            pushUndoState(comp);
            st.dragKind = TimelineUiState::DragKind::DetailAudioGain;
            clip->gain = juce::jlimit(0.05f, 2.0f, ((pt.x - d.barGain.getX()) / d.barGain.getWidth()) * 2.0f);
            comp.markProjectDirty(); comp.repaint(); return true;
        }
        if (d.barFadeIn.contains(pt))
        {
            pushUndoState(comp);
            st.dragKind = TimelineUiState::DragKind::DetailAudioFadeIn;
            clip->fadeInBeats = juce::jlimit(0.0, clip->lengthBeats * 0.5, ((pt.x - d.barFadeIn.getX()) / d.barFadeIn.getWidth()) * clip->lengthBeats * 0.5);
            comp.markProjectDirty(); comp.repaint(); return true;
        }
        if (d.barFadeOut.contains(pt))
        {
            pushUndoState(comp);
            st.dragKind = TimelineUiState::DragKind::DetailAudioFadeOut;
            clip->fadeOutBeats = juce::jlimit(0.0, clip->lengthBeats * 0.5, ((pt.x - d.barFadeOut.getX()) / d.barFadeOut.getWidth()) * clip->lengthBeats * 0.5);
            comp.markProjectDirty(); comp.repaint(); return true;
        }
        if (d.barPitch.contains(pt))
        {
            pushUndoState(comp);
            st.dragKind = TimelineUiState::DragKind::DetailAudioPitch;
            clip->pitchSemitones = std::round(juce::jlimit(0.0f, 1.0f, (pt.x - d.barPitch.getX()) / d.barPitch.getWidth()) * 48.0f - 24.0f);
            comp.markProjectDirty(); comp.repaint(); return true;
        }
        if (d.btnFadeInCurve.contains(pt))  { pushUndoState(comp); clip->fadeInShape  = nextFadeShape(clip->fadeInShape);  comp.markProjectDirty(); comp.repaint(); return true; }
        if (d.btnFadeOutCurve.contains(pt)) { pushUndoState(comp); clip->fadeOutShape = nextFadeShape(clip->fadeOutShape); comp.markProjectDirty(); comp.repaint(); return true; }
        if (d.btnReverse.contains(pt))      { pushUndoState(comp); clip->reverse = !clip->reverse; comp.markProjectDirty(); comp.repaint(); return true; }
        if (d.btnLoop.contains(pt))         { pushUndoState(comp); clip->looped = !clip->looped; if (clip->loopCycleBeats < 0.25) clip->loopCycleBeats = clip->lengthBeats; comp.markProjectDirty(); comp.repaint(); return true; }
        if (d.btnNorm.contains(pt))
        {
            if (const auto* dec = mimo::audio::SampleBufferCache::instance().findCached(clip->audioFilePath))
            {
                float maxPk = 0.0f;
                for (float p : dec->waveformPeaks) maxPk = std::max(maxPk, p);
                if (maxPk > 0.02f)
                {
                    pushUndoState(comp);
                    clip->gain = juce::jlimit(0.1f, 2.0f, 0.95f / maxPk);
                    comp.markProjectDirty(); comp.repaint();
                }
            }
            return true;
        }
        for (const auto& tb : d.takeBtns)
        {
            if (tb.second.contains(pt) && trk != nullptr)
            {
                pushUndoState(comp);
                comp.timeline.setActiveTakeInGroup(*trk, clip->takeGroupId, tb.first);
                st.detailClipId = tb.first;
                st.selectSingleClip(tb.first);
                comp.markProjectDirty(); comp.repaint(); return true;
            }
        }
        return true;
    }

    return TimelinePianoRoll::handleMouseDown(comp, lay, st, r, head, trk, clip, pt, e);
}

bool TimelineView::handleDetailMouseDrag(MainComponent& comp, const TimelineLayout& lay, TimelineUiState& st,
                                         const juce::Point<float>& pt, const juce::MouseEvent& e)
{
    mimo::data::TimelineTrack* trk = nullptr;
    mimo::data::TimelineClip* clip = nullptr;
    if (!findClipPtr(comp.timeline, st.detailClipId, &trk, &clip))
        return true;

    const auto& r = lay.detailRect;
    const juce::Rectangle<float> head(r.getX(), r.getY(), r.getWidth(), 34.0f);

    if (clip->type == mimo::data::TimelineClip::Type::Audio)
    {
        const auto d = DetailAudioLayout::build(r, head, trk, clip);
        if (st.dragKind == TimelineUiState::DragKind::DetailAudioGain)
            clip->gain = juce::jlimit(0.05f, 2.0f, ((pt.x - d.barGain.getX()) / d.barGain.getWidth()) * 2.0f);
        else if (st.dragKind == TimelineUiState::DragKind::DetailAudioFadeIn)
            clip->fadeInBeats = juce::jlimit(0.0, clip->lengthBeats * 0.5, ((pt.x - d.barFadeIn.getX()) / d.barFadeIn.getWidth()) * clip->lengthBeats * 0.5);
        else if (st.dragKind == TimelineUiState::DragKind::DetailAudioFadeOut)
            clip->fadeOutBeats = juce::jlimit(0.0, clip->lengthBeats * 0.5, ((pt.x - d.barFadeOut.getX()) / d.barFadeOut.getWidth()) * clip->lengthBeats * 0.5);
        else if (st.dragKind == TimelineUiState::DragKind::DetailAudioPitch)
            clip->pitchSemitones = std::round(juce::jlimit(0.0f, 1.0f, (pt.x - d.barPitch.getX()) / d.barPitch.getWidth()) * 48.0f - 24.0f);
        comp.markProjectDirty(); comp.repaint(); return true;
    }

    return TimelinePianoRoll::handleMouseDrag(comp, lay, st, r, head, trk, clip, pt, e);
}

bool TimelineView::handleDetailMouseDoubleClick(MainComponent& comp, const TimelineLayout& lay, TimelineUiState& st,
                                                const juce::Point<float>& pt)
{
    mimo::data::TimelineClip* clip = nullptr;
    if (!findClipPtr(comp.timeline, st.detailClipId, nullptr, &clip))
        return false;

    const auto& r = lay.detailRect;
    const juce::Rectangle<float> head(r.getX(), r.getY(), r.getWidth(), 34.0f);

    if (clip->type == mimo::data::TimelineClip::Type::Audio)
    {
        const auto d = DetailAudioLayout::build(r, head, nullptr, clip);
        if (d.barGain.contains(pt))  { pushUndoState(comp); clip->gain = 1.0f; comp.markProjectDirty(); comp.repaint(); return true; }
        if (d.barPitch.contains(pt)) { pushUndoState(comp); clip->pitchSemitones = 0.0f; comp.markProjectDirty(); comp.repaint(); return true; }
        return false;
    }

    return TimelinePianoRoll::handleMouseDoubleClick(comp, lay, st, r, head, clip, pt);
}

bool TimelineView::handleDetailWheel(MainComponent& comp, const TimelineLayout& lay, TimelineUiState& st,
                                     const juce::Point<float>& pt, const juce::MouseWheelDetails& wheel,
                                     bool ctrlDown, bool shiftDown, bool altDown)
{
    mimo::data::TimelineClip* clip = nullptr;
    if (!findClipPtr(comp.timeline, st.detailClipId, nullptr, &clip) || clip->type == mimo::data::TimelineClip::Type::Audio)
        return false;

    const auto& r = lay.detailRect;
    const juce::Rectangle<float> head(r.getX(), r.getY(), r.getWidth(), 34.0f);
    return TimelinePianoRoll::handleWheel(comp, lay, st, r, head, clip, pt, wheel, ctrlDown, shiftDown, altDown);
}

} // namespace mimo
