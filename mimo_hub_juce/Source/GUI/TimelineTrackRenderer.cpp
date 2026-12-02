#include "TimelineView.h"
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
void drawClipFadeTriangle(juce::Graphics& g, const juce::Rectangle<float>& cr,
                          double fadeInPx, double fadeOutPx,
                          mimo::data::TimelineClip::FadeCurveType inShape,
                          mimo::data::TimelineClip::FadeCurveType outShape,
                          bool dark, bool showHandles, juce::Colour col)
{
    const juce::Colour shade = (dark ? juce::Colours::black : juce::Colour(0xFF1F1A17)).withAlpha(0.32f);
    if (fadeInPx > 2.0)
    {
        const float w = static_cast<float>(std::min(fadeInPx, static_cast<double>(cr.getWidth() * 0.48f)));
        juce::Path shadePath;
        juce::Path linePath;
        shadePath.startNewSubPath(cr.getX(), cr.getY());
        shadePath.lineTo(cr.getX() + w, cr.getY());
        for (int s = 8; s >= 0; --s)
        {
            const double t = static_cast<double>(s) / 8.0;
            const float px = cr.getX() + static_cast<float>(t) * w;
            const float amp = mimo::data::TimelineClip::evaluateFadeCurve(t, inShape);
            const float py = cr.getBottom() - amp * cr.getHeight();
            shadePath.lineTo(px, py);
            if (s == 8) linePath.startNewSubPath(px, py);
            else        linePath.lineTo(px, py);
        }
        shadePath.closeSubPath();
        g.setColour(shade);
        g.fillPath(shadePath);
        g.setColour(MiMOLookAndFeel::fountainInk.withAlpha(0.72f));
        g.strokePath(linePath, juce::PathStrokeType(1.35f));
    }
    if (fadeOutPx > 2.0)
    {
        const float w = static_cast<float>(std::min(fadeOutPx, static_cast<double>(cr.getWidth() * 0.48f)));
        juce::Path shadePath;
        juce::Path linePath;
        shadePath.startNewSubPath(cr.getRight(), cr.getY());
        shadePath.lineTo(cr.getRight() - w, cr.getY());
        for (int s = 8; s >= 0; --s)
        {
            const double t = static_cast<double>(s) / 8.0;
            const float px = cr.getRight() - static_cast<float>(t) * w;
            const float amp = mimo::data::TimelineClip::evaluateFadeCurve(t, outShape);
            const float py = cr.getBottom() - amp * cr.getHeight();
            shadePath.lineTo(px, py);
            if (s == 8) linePath.startNewSubPath(px, py);
            else        linePath.lineTo(px, py);
        }
        shadePath.closeSubPath();
        g.setColour(shade);
        g.fillPath(shadePath);
        g.setColour(MiMOLookAndFeel::fountainInk.withAlpha(0.72f));
        g.strokePath(linePath, juce::PathStrokeType(1.35f));
    }
    if (showHandles && cr.getWidth() > 26.0f)
    {
        const float hxIn = cr.getX() + static_cast<float>(std::min(fadeInPx, cr.getWidth() * 0.45));
        const float hxOut = cr.getRight() - static_cast<float>(std::min(fadeOutPx, cr.getWidth() * 0.45));
        g.setColour(col.brighter(0.35f));
        g.fillEllipse(hxIn + 2.0f, cr.getY() + 3.0f, 7.0f, 7.0f);
        g.fillEllipse(hxOut - 9.0f, cr.getY() + 3.0f, 7.0f, 7.0f);
    }
}

void drawAudioWaveform(juce::Graphics& g, const juce::Rectangle<float>& body,
                       const mimo::data::TimelineClip& clip, juce::Colour col, bool showGainLine)
{
    const std::vector<float>* peaksPtr = &clip.waveformPeaks;
    if (peaksPtr->empty() && clip.audioFilePath.isNotEmpty())
    {
        if (const auto* dec = mimo::audio::SampleBufferCache::instance().findCached(clip.audioFilePath))
            peaksPtr = &dec->waveformPeaks;
    }

    const auto& peaks = *peaksPtr;
    if (peaks.empty())
    {
        g.setColour(col.withAlpha(0.45f));
        g.drawLine(body.getX() + 4.0f, body.getCentreY(), body.getRight() - 4.0f, body.getCentreY(), 1.3f);
    }
    else
    {
        const int n = static_cast<int>(peaks.size());
        const float w = body.getWidth();
        const float midY = body.getCentreY();
        const float maxAmp = std::max(4.0f, body.getHeight() * 0.44f);
        const float gainScale = juce::jlimit(0.15f, 1.45f, clip.gain);

        auto peakAt = [&](int idx) -> float
        {
            const int mapped = clip.reverse ? (n - 1 - idx) : idx;
            return juce::jlimit(0.04f, 1.0f, peaks[static_cast<size_t>(mapped)] * gainScale);
        };

        juce::Path poly;
        for (int i = 0; i < n; ++i)
        {
            const float px = body.getX() + (static_cast<float>(i) / std::max(1, n - 1)) * w;
            const float py = midY - peakAt(i) * maxAmp;
            if (i == 0) poly.startNewSubPath(px, py);
            else poly.lineTo(px, py);
        }
        for (int i = n - 1; i >= 0; --i)
        {
            const float px = body.getX() + (static_cast<float>(i) / std::max(1, n - 1)) * w;
            const float py = midY + peakAt(i) * maxAmp;
            poly.lineTo(px, py);
        }
        poly.closeSubPath();

        g.setColour(col.withAlpha(0.36f));
        g.fillPath(poly);
        g.setColour(col.brighter(0.25f).withAlpha(0.85f));
        g.strokePath(poly, juce::PathStrokeType(1.0f));
    }

    if (showGainLine && body.getHeight() >= 18.0f)
    {
        const float normG = juce::jlimit(0.05f, 1.0f, clip.gain / 2.0f);
        const float gy = body.getBottom() - normG * (body.getHeight() - 4.0f) - 2.0f;
        g.setColour(MiMOLookAndFeel::fountainInk.withAlpha(0.75f));
        g.drawLine(body.getX() + 3.0f, gy, body.getRight() - 3.0f, gy, 1.5f);
        g.setColour(MiMOLookAndFeel::crayonCyan);
        g.fillEllipse(body.getCentreX() - 3.5f, gy - 3.5f, 7.0f, 7.0f);
    }
}

void drawMidiMiniPreview(juce::Graphics& g, const juce::Rectangle<float>& body,
                         const mimo::data::TimelineClip& clip, double pixelsPerBeat, juce::Colour col)
{
    if (clip.midiNotes.empty())
        return;

    int minP = 127, maxP = 0;
    for (const auto& mn : clip.midiNotes)
    {
        minP = std::min(minP, mn.pitch);
        maxP = std::max(maxP, mn.pitch);
    }
    const int span = std::max(12, maxP - minP + 4);
    const float topY = body.getY() + 3.0f;
    const float h = std::max(8.0f, body.getHeight() - 6.0f);

    const double cycLen = (clip.looped && clip.loopCycleBeats >= 0.25) ? clip.loopCycleBeats : clip.lengthBeats;
    const int cycles = clip.looped ? juce::jlimit(1, 64, static_cast<int>(std::ceil(clip.lengthBeats / cycLen))) : 1;

    for (int c = 0; c < cycles; ++c)
    {
        const double cycOff = static_cast<double>(c) * cycLen;
        for (const auto& mn : clip.midiNotes)
        {
            if (mn.muted) continue;
            if (clip.looped && mn.startBeat >= cycLen) continue;
            const float nx = body.getX() + static_cast<float>((cycOff + mn.startBeat) * pixelsPerBeat);
            const float nw = std::max(3.0f, static_cast<float>(mn.lengthBeats * pixelsPerBeat));
            if (nx > body.getRight()) continue;
            const float relY = 1.0f - static_cast<float>(mn.pitch - minP + 2) / static_cast<float>(span);
            const float ny = topY + juce::jlimit(0.0f, 0.92f, relY) * h;
            const float nh = juce::jlimit(2.5f, 6.0f, h / static_cast<float>(span) * 1.4f);
            g.setColour(col.brighter(0.35f).withAlpha(c == 0 ? 0.92f : 0.62f));
            g.fillRoundedRectangle(nx, ny, std::min(nw, body.getRight() - nx), nh, 1.2f);
        }
    }
}
} // namespace

void TimelineView::paintTracksAndClips(juce::Graphics& g, MainComponent& comp,
                                         const TimelineLayout& lay, const TimelineUiState& st)
{
    juce::Graphics::ScopedSaveState gs(g);
    g.reduceClipRegion(lay.gridRect.toNearestInt());

    const bool dark = MiMOLookAndFeel::isDarkMode;
    const auto trSnap = comp.audioEngine.getGlobalTransport().getSnapshot();
    const int bpb = std::max(1, trSnap.timeSigNum);
    const double startBeatVis = std::max(0.0, lay.scrollBeat);
    const double endBeatVis = lay.xToBeat(lay.gridRect.getRight()) + 1.0;

    // 1. Griglia verticale adattiva (Battute, Beat & 1/16 ad alto zoom)
    const int firstBar = std::max(1, static_cast<int>(std::floor(startBeatVis / bpb)) + 1);
    const int lastBar = static_cast<int>(std::ceil(endBeatVis / bpb)) + 1;
    for (int bar = firstBar; bar <= lastBar; ++bar)
    {
        const double b0 = static_cast<double>(bar - 1) * bpb;
        const float bx0 = lay.beatToX(b0);
        const float bx1 = lay.beatToX(b0 + bpb);
        if (bar % 2 == 0)
        {
            g.setColour((dark ? juce::Colours::white : juce::Colours::black).withAlpha(dark ? 0.025f : 0.020f));
            g.fillRect(bx0, lay.gridRect.getY(), bx1 - bx0, lay.gridRect.getHeight());
        }
        g.setColour(MiMOLookAndFeel::borderSubtle.withAlpha(0.65f));
        g.drawLine(bx0, lay.gridRect.getY(), bx0, lay.gridRect.getBottom(), 1.15f);

        if (lay.pixelsPerBeat >= 18.0)
        {
            for (int beat = 0; beat < bpb; ++beat)
            {
                if (beat > 0)
                {
                    const float xBeat = lay.beatToX(b0 + beat);
                    g.setColour(MiMOLookAndFeel::borderSubtle.withAlpha(0.28f));
                    g.drawLine(xBeat, lay.gridRect.getY(), xBeat, lay.gridRect.getBottom(), 0.75f);
                }
                if (lay.pixelsPerBeat >= 64.0)
                {
                    g.setColour(MiMOLookAndFeel::borderSubtle.withAlpha(0.12f));
                    for (int sub = 1; sub < 4; ++sub)
                    {
                        const float sx = lay.beatToX(b0 + beat + static_cast<double>(sub) * 0.25);
                        g.drawLine(sx, lay.gridRect.getY(), sx, lay.gridRect.getBottom(), 0.5f);
                    }
                }
            }
        }
    }

    // 2. Bandiera Loop A-B & Punch I/O
    if (trSnap.loopEnabled)
    {
        const float lx1 = lay.beatToX(static_cast<double>(trSnap.loopStartBar - 1) * bpb);
        const float lx2 = lay.beatToX(static_cast<double>(trSnap.loopEndBar - 1) * bpb);
        g.setColour(MiMOLookAndFeel::crayonSage.withAlpha(0.055f));
        g.fillRect(lx1, lay.gridRect.getY(), std::max(2.0f, lx2 - lx1), lay.gridRect.getHeight());
        g.setColour(MiMOLookAndFeel::crayonSage.withAlpha(0.45f));
        g.drawLine(lx1, lay.gridRect.getY(), lx1, lay.gridRect.getBottom(), 1.2f);
        g.drawLine(lx2, lay.gridRect.getY(), lx2, lay.gridRect.getBottom(), 1.2f);
    }

    if (comp.timeline.proMode && comp.timeline.punchInOutEnabled)
    {
        const float px1 = lay.beatToX(comp.timeline.punchInBeat);
        const float px2 = lay.beatToX(comp.timeline.punchOutBeat);
        g.setColour(MiMOLookAndFeel::crayonCherry.withAlpha(0.08f));
        g.fillRect(px1, lay.gridRect.getY(), std::max(4.0f, px2 - px1), lay.gridRect.getHeight());
        g.setColour(MiMOLookAndFeel::crayonCherry.withAlpha(0.75f));
        g.drawLine(px1, lay.gridRect.getY(), px1, lay.gridRect.getBottom(), 1.5f);
        g.drawLine(px2, lay.gridRect.getY(), px2, lay.gridRect.getBottom(), 1.5f);
    }

    // 3. Corsie tracce, Clip, Auto-Crossfades & Curve Automazione
    int totalClips = 0;
    const auto& timelineRecorder = comp.audioEngine.getTimelineRecorder();
    for (const auto& row : lay.rows)
    {
        const auto& trk = comp.timeline.tracks[static_cast<size_t>(row.trackIdx)];
        totalClips += static_cast<int>(trk.clips.size());

        g.setColour(MiMOLookAndFeel::borderSubtle.withAlpha(0.32f));
        g.drawLine(row.laneRect.getX(), row.laneRect.getBottom(), row.laneRect.getRight(), row.laneRect.getBottom(), 0.9f);

        if (trk.recordArmed)
        {
            g.setColour(MiMOLookAndFeel::crayonCherry.withAlpha(0.055f));
            g.fillRect(row.laneRect);
        }

        // Clip rendering
        for (const auto& clip : trk.clips)
        {
            const float cx1 = lay.beatToX(clip.startBeat);
            const float cx2 = lay.beatToX(clip.startBeat + clip.lengthBeats);
            if (cx2 < lay.gridRect.getX() || cx1 > lay.gridRect.getRight())
                continue;

            const bool isInactiveTake = (clip.takeGroupId > 0 && !clip.isActiveCompTake);
            const float topOff = isInactiveTake ? (row.laneRect.getHeight() * 0.56f) : 4.0f;
            const float clipH  = isInactiveTake ? (row.laneRect.getHeight() * 0.38f) : (row.laneRect.getHeight() - 8.0f);
            const juce::Rectangle<float> cr(cx1, row.laneRect.getY() + topOff, std::max(10.0f, cx2 - cx1), clipH);

            const bool isSelected = st.isClipSelected(clip.id);
            const bool isHovered = (st.hoveredClipId == clip.id || cr.contains(st.lastMousePos));
            const bool isLiveRec = timelineRecorder.isClipActivelyRecording(clip.id);
            const juce::Colour baseCol = isLiveRec ? MiMOLookAndFeel::crayonCherry : clip.colour;
            const float alphaMult = (clip.muted || isInactiveTake) ? 0.36f : 1.0f;

            g.setColour(baseCol.withAlpha((dark ? 0.25f : 0.21f) * alphaMult));
            g.fillRoundedRectangle(cr, 7.0f);

            const juce::Rectangle<float> clipHead(cr.getX(), cr.getY(), cr.getWidth(), std::min(17.0f, cr.getHeight() * 0.42f));
            g.setColour(baseCol.withAlpha(0.86f * alphaMult));
            g.fillRoundedRectangle(clipHead, 6.0f);

            const juce::Rectangle<float> bodyRect(cr.getX() + 2.0f, clipHead.getBottom() + 1.0f,
                                                  std::max(4.0f, cr.getWidth() - 4.0f),
                                                  std::max(6.0f, cr.getBottom() - clipHead.getBottom() - 3.0f));
            if (clip.type == mimo::data::TimelineClip::Type::Audio)
                drawAudioWaveform(g, bodyRect, clip, baseCol.withMultipliedAlpha(alphaMult), isHovered || isSelected);
            else
                drawMidiMiniPreview(g, bodyRect, clip, lay.pixelsPerBeat, baseCol.withMultipliedAlpha(alphaMult));

            // Loop cycle notches
            if (clip.looped && clip.loopCycleBeats >= 0.25)
            {
                g.setColour(MiMOLookAndFeel::fountainInk.withAlpha(0.32f));
                for (double lb = clip.loopCycleBeats; lb < clip.lengthBeats - 0.05; lb += clip.loopCycleBeats)
                {
                    const float lx = lay.beatToX(clip.startBeat + lb);
                    g.drawLine(lx, clipHead.getBottom(), lx, cr.getBottom() - 2.0f, 1.0f);
                }
            }

            drawClipFadeTriangle(g, cr, clip.fadeInBeats * lay.pixelsPerBeat, clip.fadeOutBeats * lay.pixelsPerBeat,
                                 clip.fadeInShape, clip.fadeOutShape, dark, isHovered || isSelected, baseCol);

            const bool isLinked = comp.timeline.isClipLinked(clip.id);
            if (isLinked)
            {
                g.setColour(MiMOLookAndFeel::crayonCyan.withAlpha(0.85f * alphaMult));
                g.fillRect(clipHead.getX() + 3.0f, clipHead.getBottom() - 2.0f, std::max(4.0f, clipHead.getWidth() - 6.0f), 1.8f);
            }

            g.setColour(isLiveRec ? MiMOLookAndFeel::crayonCherry
                                  : (isSelected ? MiMOLookAndFeel::fountainInk : baseCol.withAlpha(0.92f * alphaMult)));
            g.drawRoundedRectangle(cr, 7.0f, (isLiveRec || isSelected) ? 2.1f : 1.15f);

            juce::String titleText = (isLiveRec ? "● REC " : "") + clip.name;
            if (isLinked) titleText += " [LINK]";
            if (clip.looped) titleText += " [LOOP]";
            if (clip.reverse) titleText += " [REV]";
            if (clip.takeGroupId > 0)
                titleText += " [T" + juce::String(clip.takeIndex) + (clip.isActiveCompTake ? "*" : "") + "]";
            g.setColour(ui::contrastTextOn(baseCol).withAlpha(alphaMult));
            g.setFont(juce::Font(10.3f, juce::Font::bold));
            g.drawText(titleText, clipHead.reduced(5.0f, 0.0f).toNearestInt(), juce::Justification::centredLeft, true);
        }

        // Visualizzazione zone di Auto-Crossfade su clip audio sovrapposte
        for (size_t i = 0; i < trk.clips.size(); ++i)
        {
            const auto& c1 = trk.clips[i];
            if (c1.type != mimo::data::TimelineClip::Type::Audio || c1.muted) continue;
            for (size_t j = i + 1; j < trk.clips.size(); ++j)
            {
                const auto& c2 = trk.clips[j];
                if (c2.type != mimo::data::TimelineClip::Type::Audio || c2.muted) continue;
                const double ovStart = std::max(c1.startBeat, c2.startBeat);
                const double ovEnd = std::min(c1.startBeat + c1.lengthBeats, c2.startBeat + c2.lengthBeats);
                if (ovEnd - ovStart > 0.05)
                {
                    const float ox1 = lay.beatToX(ovStart);
                    const float ox2 = lay.beatToX(ovEnd);
                    const juce::Rectangle<float> xr(ox1, row.laneRect.getY() + 6.0f, std::max(4.0f, ox2 - ox1), row.laneRect.getHeight() - 12.0f);
                    g.setColour(MiMOLookAndFeel::crayonCyan.withAlpha(0.16f));
                    g.fillRect(xr);
                    g.setColour(MiMOLookAndFeel::crayonCyan.withAlpha(0.75f));
                    g.drawLine(xr.getX(), xr.getBottom(), xr.getRight(), xr.getY(), 1.3f);
                    g.drawLine(xr.getX(), xr.getY(), xr.getRight(), xr.getBottom(), 1.3f);
                }
            }
        }

        // Sub-corsie Automazione [A] con curve + tension diamonds
        for (const auto& sub : row.autoLanes)
        {
            const auto& lane = trk.automationLanes[static_cast<size_t>(sub.laneIdx)];
            g.setColour(lane.colour.withAlpha(dark ? 0.07f : 0.05f));
            g.fillRect(sub.curveRect);
            g.setColour(MiMOLookAndFeel::borderSubtle.withAlpha(0.3f));
            g.drawLine(sub.curveRect.getX(), sub.curveRect.getBottom(), sub.curveRect.getRight(), sub.curveRect.getBottom(), 0.8f);

            const float alpha = lane.bypassed ? 0.35f : 0.94f;
            if (!lane.points.empty())
            {
                const float usableH = std::max(8.0f, sub.curveRect.getHeight() - 8.0f);
                if (st.dragKind == TimelineUiState::DragKind::MoveAutoPoint &&
                    st.dragTrackIdx == row.trackIdx && st.dragLaneIdx == sub.laneIdx &&
                    st.autoSoftRadiusBeats > 0.05f &&
                    st.dragPointIdx >= 0 && st.dragPointIdx < static_cast<int>(lane.points.size()))
                {
                    const double centerB = lane.points[static_cast<size_t>(st.dragPointIdx)].beatPos;
                    const float zx1 = std::max(sub.curveRect.getX(), lay.beatToX(centerB - st.autoSoftRadiusBeats));
                    const float zx2 = std::min(sub.curveRect.getRight(), lay.beatToX(centerB + st.autoSoftRadiusBeats));
                    if (zx2 > zx1)
                    {
                        g.setColour(lane.colour.withAlpha(0.14f));
                        g.fillRect(zx1, sub.curveRect.getY() + 1.0f, zx2 - zx1, sub.curveRect.getHeight() - 2.0f);
                        g.setColour(lane.colour.withAlpha(0.50f));
                        g.drawLine(zx1, sub.curveRect.getY(), zx1, sub.curveRect.getBottom(), 1.0f);
                        g.drawLine(zx2, sub.curveRect.getY(), zx2, sub.curveRect.getBottom(), 1.0f);
                    }
                }
                juce::Path curve;
                const int steps = std::max(24, static_cast<int>(sub.curveRect.getWidth() / 5.0f));
                for (int s = 0; s <= steps; ++s)
                {
                    const float rx = sub.curveRect.getX() + (static_cast<float>(s) / static_cast<float>(steps)) * sub.curveRect.getWidth();
                    const double b = lay.xToBeat(rx);
                    const float val = lane.evaluate(b);
                    const float ry = sub.curveRect.getBottom() - 4.0f - val * usableH;
                    if (s == 0) curve.startNewSubPath(rx, ry);
                    else curve.lineTo(rx, ry);
                }
                g.setColour(lane.colour.withAlpha(alpha));
                g.strokePath(curve, juce::PathStrokeType(2.0f));

                // Breakpoints & Maniglie Tension a metà segmento
                for (size_t pi = 0; pi < lane.points.size(); ++pi)
                {
                    const auto& pt = lane.points[pi];
                    const float px = lay.beatToX(pt.beatPos);
                    const float py = sub.curveRect.getBottom() - 4.0f - pt.value * usableH;
                    if (px >= sub.curveRect.getX() - 8.0f && px <= sub.curveRect.getRight() + 8.0f)
                    {
                        g.setColour(MiMOLookAndFeel::paperCard);
                        g.fillEllipse(px - 4.5f, py - 4.5f, 9.0f, 9.0f);
                        g.setColour(lane.colour.withAlpha(alpha));
                        g.drawEllipse(px - 4.5f, py - 4.5f, 9.0f, 9.0f, 1.8f);
                    }
                    if (pi + 1 < lane.points.size() && !pt.stepHold)
                    {
                        const double midB = (pt.beatPos + lane.points[pi + 1].beatPos) * 0.5;
                        const float mx = lay.beatToX(midB);
                        const float mv = lane.evaluate(midB);
                        const float my = sub.curveRect.getBottom() - 4.0f - mv * usableH;
                        if (mx >= sub.curveRect.getX() && mx <= sub.curveRect.getRight())
                        {
                            g.setColour(lane.colour.withAlpha(0.75f * alpha));
                            g.drawRect(mx - 3.0f, my - 3.0f, 6.0f, 6.0f, 1.3f);
                        }
                    }
                }
            }
        }
    }

    // 4. Guided Empty State (Blankslate) quando la Timeline è ancora vuota
    if (totalClips == 0)
    {
        auto drawCta = [&](const juce::Rectangle<float>& br, const juce::String& lbl, juce::Colour col)
        {
            const bool hov = br.contains(st.lastMousePos);
            g.setColour(col.withAlpha(hov ? 0.34f : 0.22f));
            g.fillRoundedRectangle(br, 7.5f);
            g.setColour(col);
            g.drawRoundedRectangle(br, 7.5f, 1.3f);
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(11.2f, juce::Font::bold));
            g.drawText(lbl, br.toNearestInt(), juce::Justification::centred);
        };

        if (comp.timeline.tracks.empty())
        {
            const juce::Rectangle<float> emptyCard(lay.gridRect.getCentreX() - 210.0f, lay.gridRect.getCentreY() - 58.0f, 420.0f, 122.0f);
            ui::drawStudioPanel(g, emptyCard, 12.0f, MiMOLookAndFeel::crayonOchre, 0.06f);
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(13.2f, juce::Font::bold));
            g.drawText("Nessun modulo collegato al SongMixer",
                       emptyCard.getX() + 14.0f, emptyCard.getY() + 12.0f, emptyCard.getWidth() - 28.0f, 20.0f,
                       juce::Justification::centred);
            g.setColour(MiMOLookAndFeel::inkMuted);
            g.setFont(juce::Font(10.6f, juce::Font::plain));
            g.drawText("Collega uno strumento, microfono o effetto al SongMixer in STUDIO per popolare la Timeline.",
                       emptyCard.getX() + 14.0f, emptyCard.getY() + 34.0f, emptyCard.getWidth() - 28.0f, 22.0f,
                       juce::Justification::centred, true);
            drawCta(lay.emptyBtnGoStudio, "Vai a STUDIO ->", MiMOLookAndFeel::crayonCyan);
        }
        else
        {
            const juce::Rectangle<float> emptyCard(lay.gridRect.getCentreX() - 180.0f, lay.gridRect.getCentreY() - 56.0f, 360.0f, 118.0f);
            ui::drawStudioPanel(g, emptyCard, 12.0f, MiMOLookAndFeel::crayonCyan, 0.06f);
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(13.2f, juce::Font::bold));
            g.drawText("La Timeline e pronta per il tuo arrangiamento",
                       emptyCard.getX() + 14.0f, emptyCard.getY() + 12.0f, emptyCard.getWidth() - 28.0f, 20.0f,
                       juce::Justification::centred);
            g.setColour(MiMOLookAndFeel::inkMuted);
            g.setFont(juce::Font(10.8f, juce::Font::plain));
            g.drawText("Premi REC, trascina un file audio qui o inizia con un'azione rapida:",
                       emptyCard.getX() + 14.0f, emptyCard.getY() + 34.0f, emptyCard.getWidth() - 28.0f, 20.0f,
                       juce::Justification::centred);

            drawCta(lay.emptyBtnMidi, "+ Nuova Clip MIDI", MiMOLookAndFeel::familyInstrument);
            drawCta(lay.emptyBtnImport, "+ Importa Audio", MiMOLookAndFeel::familyInput);
        }
    }

    // 5. Selezione Multipla Marquee & Range Time Selection (Tool Range)
    if (st.rangeSelectActive && st.rangeEndBeat > st.rangeStartBeat + 1e-4)
    {
        const float rx1 = lay.beatToX(st.rangeStartBeat);
        const float rx2 = lay.beatToX(st.rangeEndBeat);
        float ry1 = lay.gridRect.getY();
        float ry2 = lay.gridRect.getBottom();
        if (st.rangeTrackStart >= 0 && st.rangeTrackEnd >= st.rangeTrackStart)
        {
            float minY = 1e9f, maxY = -1e9f;
            for (const auto& r : lay.rows)
            {
                if (r.trackIdx >= st.rangeTrackStart && r.trackIdx <= st.rangeTrackEnd)
                {
                    minY = std::min(minY, r.laneRect.getY());
                    maxY = std::max(maxY, r.laneRect.getBottom());
                }
            }
            if (maxY > minY) { ry1 = minY; ry2 = maxY; }
        }
        g.setColour(MiMOLookAndFeel::crayonCyan.withAlpha(0.18f));
        g.fillRect(rx1, ry1, std::max(2.0f, rx2 - rx1), ry2 - ry1);
        g.setColour(MiMOLookAndFeel::crayonCyan.withAlpha(0.85f));
        g.drawRect(rx1, ry1, std::max(2.0f, rx2 - rx1), ry2 - ry1, 1.3f);
    }

    if (st.marqueeActive)
    {
        const float mx = std::min(st.marqueeStart.x, st.marqueeEnd.x);
        const float my = std::min(st.marqueeStart.y, st.marqueeEnd.y);
        const float mw = std::abs(st.marqueeEnd.x - st.marqueeStart.x);
        const float mh = std::abs(st.marqueeEnd.y - st.marqueeStart.y);
        g.setColour(MiMOLookAndFeel::crayonCyan.withAlpha(0.14f));
        g.fillRect(mx, my, mw, mh);
        g.setColour(MiMOLookAndFeel::crayonCyan.withAlpha(0.85f));
        g.drawRect(mx, my, mw, mh, 1.3f);
    }

    // Linea guida live del Tool Cut (Forbice)
    if (st.toolMode == TimelineToolMode::Cut && lay.gridRect.contains(st.lastMousePos))
    {
        g.setColour(MiMOLookAndFeel::crayonCherry.withAlpha(0.72f));
        g.drawLine(st.lastMousePos.x, lay.gridRect.getY(), st.lastMousePos.x, lay.gridRect.getBottom(), 1.2f);
    }

    // 6. Playhead verticale sopra tutta la griglia + pillola Count-In / REC
    const auto trSnapOverlay = comp.audioEngine.getGlobalTransport().getSnapshot();
    const float phX = lay.beatToX(comp.audioEngine.getGlobalTransport().getContinuousBeatPos());
    if (phX >= lay.gridRect.getX() - 2.0f && phX <= lay.gridRect.getRight() + 2.0f)
    {
        g.setColour(MiMOLookAndFeel::crayonCherry.withAlpha(0.24f));
        g.drawLine(phX, lay.gridRect.getY(), phX, lay.gridRect.getBottom(), 5.0f);
        g.setColour(MiMOLookAndFeel::crayonCherry);
        g.drawLine(phX, lay.gridRect.getY(), phX, lay.gridRect.getBottom(), 1.8f);
    }

    if (trSnapOverlay.countInBeatsRemaining > 0)
    {
        const juce::String ciMsg = "COUNT-IN: " + juce::String(trSnapOverlay.countInBeatsRemaining);
        const juce::Rectangle<float> ciPill(lay.gridRect.getCentreX() - 68.0f, lay.gridRect.getY() + 10.0f, 136.0f, 26.0f);
        g.setColour(MiMOLookAndFeel::crayonCherry.withAlpha(0.92f));
        g.fillRoundedRectangle(ciPill, 13.0f);
        g.setColour(juce::Colours::white);
        g.setFont(juce::Font(11.5f, juce::Font::bold));
        g.drawText(ciMsg, ciPill.toNearestInt(), juce::Justification::centred);
    }
}

} // namespace mimo
