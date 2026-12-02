#include "TimelineToolbar.h"
#include "TimelineView.h"
#include "TimelinePianoRoll.h"
#include "TimelineGestureEditor.h"
#include "MainComponent.h"
#include "MiMOLookAndFeel.h"
#include "StudioUiPrimitives.h"
#include "../Data/SongExporter.h"
#include <algorithm>
#include <cmath>

namespace mimo
{

namespace
{
juce::String formatSnapShort(double snapBeats, bool enabled)
{
    if (!enabled) return "Off";
    if (snapBeats <= 0.0)   return "Auto";
    if (snapBeats >= 3.9)   return "1 Bar";
    if (snapBeats >= 1.9)   return "1/2";
    if (snapBeats >= 0.9)   return "1/4";
    if (snapBeats >= 0.49)  return "1/8";
    if (std::abs(snapBeats - (1.0 / 3.0)) < 0.02)  return "1/8T";
    if (snapBeats >= 0.24)  return "1/16";
    if (std::abs(snapBeats - (1.0 / 6.0)) < 0.02)  return "1/16T";
    if (snapBeats >= 0.12)  return "1/32";
    return "Free";
}

void drawClusterWell(juce::Graphics& g, const juce::Rectangle<float>& r)
{
    if (r.isEmpty()) return;
    const bool dark = MiMOLookAndFeel::isDarkMode;
    g.setColour(MiMOLookAndFeel::paperBg.withAlpha(dark ? 0.48f : 0.56f));
    g.fillRoundedRectangle(r, 8.5f);
    g.setColour(MiMOLookAndFeel::borderSubtle.withAlpha(0.55f));
    g.drawRoundedRectangle(r, 8.5f, 0.9f);
}

void drawPillBg(juce::Graphics& g, const juce::Rectangle<float>& r, juce::Colour accent,
                bool active, bool hovered, bool enabled = true)
{
    if (r.isEmpty()) return;
    const bool dark = MiMOLookAndFeel::isDarkMode;
    const float a = enabled ? 1.0f : 0.40f;
    const juce::Colour bg = active ? accent.withAlpha((dark ? 0.34f : 0.28f) * a)
                                   : (hovered && enabled ? MiMOLookAndFeel::paperCard.brighter(0.09f)
                                                         : MiMOLookAndFeel::paperCard.withAlpha(0.85f));
    g.setColour(bg.withMultipliedAlpha(a));
    g.fillRoundedRectangle(r, 6.5f);
    g.setColour((active ? accent : (hovered && enabled ? MiMOLookAndFeel::fountainInk.withAlpha(0.55f)
                                                       : MiMOLookAndFeel::borderSubtle)).withMultipliedAlpha(a));
    g.drawRoundedRectangle(r, 6.5f, active ? 1.4f : 0.95f);
}

void drawToolVectorIcon(juce::Graphics& g, const juce::Rectangle<float>& b, int kind, juce::Colour col)
{
    g.setColour(col);
    const float cx = b.getCentreX();
    const float cy = b.getCentreY();
    const float s = std::min(b.getWidth(), b.getHeight()) * 0.30f;

    if (kind == 0) // Smart pointer
    {
        juce::Path p;
        p.startNewSubPath(cx - s * 0.55f, cy - s * 0.9f);
        p.lineTo(cx - s * 0.55f, cy + s * 0.75f);
        p.lineTo(cx - s * 0.08f, cy + s * 0.32f);
        p.lineTo(cx + s * 0.32f, cy + s * 0.92f);
        p.lineTo(cx + s * 0.62f, cy + s * 0.76f);
        p.lineTo(cx + s * 0.22f, cy + s * 0.16f);
        p.lineTo(cx + s * 0.78f, cy + s * 0.12f);
        p.closeSubPath();
        g.fillPath(p);
    }
    else if (kind == 1) // Paint brush
    {
        g.drawLine(cx - s * 0.6f, cy + s * 0.65f, cx + s * 0.7f, cy - s * 0.7f, 2.2f);
        g.fillEllipse(cx - s * 0.9f, cy + s * 0.3f, s * 0.65f, s * 0.65f);
    }
    else if (kind == 2) // Cut / Blade
    {
        g.drawLine(cx, cy - s * 0.95f, cx, cy + s * 0.95f, 1.5f);
        g.drawLine(cx - s * 0.65f, cy - s * 0.45f, cx + s * 0.65f, cy + s * 0.45f, 1.6f);
        g.drawEllipse(cx - s * 0.95f, cy - s * 0.85f, s * 0.55f, s * 0.55f, 1.3f);
        g.drawEllipse(cx + s * 0.40f, cy + s * 0.30f, s * 0.55f, s * 0.55f, 1.3f);
    }
    else if (kind == 3) // Mute speaker slash
    {
        juce::Path spk;
        spk.startNewSubPath(cx - s * 0.75f, cy - s * 0.32f);
        spk.lineTo(cx - s * 0.3f, cy - s * 0.32f);
        spk.lineTo(cx + s * 0.25f, cy - s * 0.75f);
        spk.lineTo(cx + s * 0.25f, cy + s * 0.75f);
        spk.lineTo(cx - s * 0.3f, cy + s * 0.32f);
        spk.lineTo(cx - s * 0.75f, cy + s * 0.32f);
        spk.closeSubPath();
        g.fillPath(spk);
        g.drawLine(cx - s * 0.8f, cy + s * 0.8f, cx + s * 0.85f, cy - s * 0.8f, 1.8f);
    }
    else if (kind == 4) // Range [ ]
    {
        g.drawLine(cx - s * 0.65f, cy - s * 0.75f, cx - s * 0.65f, cy + s * 0.75f, 1.7f);
        g.drawLine(cx + s * 0.65f, cy - s * 0.75f, cx + s * 0.65f, cy + s * 0.75f, 1.7f);
        g.drawLine(cx - s * 0.65f, cy - s * 0.75f, cx - s * 0.25f, cy - s * 0.75f, 1.7f);
        g.drawLine(cx - s * 0.65f, cy + s * 0.75f, cx - s * 0.25f, cy + s * 0.75f, 1.7f);
        g.drawLine(cx + s * 0.25f, cy - s * 0.75f, cx + s * 0.65f, cy - s * 0.75f, 1.7f);
        g.drawLine(cx + s * 0.25f, cy + s * 0.75f, cx + s * 0.65f, cy + s * 0.75f, 1.7f);
    }
    else if (kind == 5) // Slip <->
    {
        g.drawLine(cx - s * 0.85f, cy, cx + s * 0.85f, cy, 1.7f);
        g.drawLine(cx - s * 0.85f, cy, cx - s * 0.35f, cy - s * 0.45f, 1.6f);
        g.drawLine(cx - s * 0.85f, cy, cx - s * 0.35f, cy + s * 0.45f, 1.6f);
        g.drawLine(cx + s * 0.85f, cy, cx + s * 0.35f, cy - s * 0.45f, 1.6f);
        g.drawLine(cx + s * 0.85f, cy, cx + s * 0.35f, cy + s * 0.45f, 1.6f);
    }
    else if (kind == 6) // Scrub wave
    {
        g.drawLine(cx - s * 0.65f, cy - s * 0.4f, cx - s * 0.65f, cy + s * 0.4f, 1.7f);
        g.drawLine(cx - s * 0.20f, cy - s * 0.8f, cx - s * 0.20f, cy + s * 0.8f, 1.7f);
        g.drawLine(cx + s * 0.25f, cy - s * 0.55f, cx + s * 0.25f, cy + s * 0.55f, 1.7f);
        g.drawLine(cx + s * 0.70f, cy - s * 0.3f, cx + s * 0.70f, cy + s * 0.3f, 1.7f);
    }
    else if (kind == 7) // Magnet U
    {
        juce::Path m;
        m.addArc(cx - s * 0.55f, cy - s * 0.5f, s * 1.1f, s * 1.1f, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, true);
        g.strokePath(m, juce::PathStrokeType(2.0f));
        g.drawLine(cx - s * 0.55f, cy + s * 0.05f, cx - s * 0.55f, cy + s * 0.75f, 2.0f);
        g.drawLine(cx + s * 0.55f, cy + s * 0.05f, cx + s * 0.55f, cy + s * 0.75f, 2.0f);
    }
    else if (kind == 8) // Vertical zoom double arrow
    {
        g.drawLine(cx, cy - s * 0.85f, cx, cy + s * 0.85f, 1.8f);
        g.drawLine(cx, cy - s * 0.85f, cx - s * 0.45f, cy - s * 0.38f, 1.6f);
        g.drawLine(cx, cy - s * 0.85f, cx + s * 0.45f, cy - s * 0.38f, 1.6f);
        g.drawLine(cx, cy + s * 0.85f, cx - s * 0.45f, cy + s * 0.38f, 1.6f);
        g.drawLine(cx, cy + s * 0.85f, cx + s * 0.45f, cy + s * 0.38f, 1.6f);
    }
}

std::pair<int, int> findClipByIdToolbar(mimo::data::TimelineProject& proj, const juce::String& clipId)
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
} // namespace

TimelineToolbarLayout TimelineToolbar::buildLayout(const MainComponent& comp, const juce::Rectangle<float>& barRect)
{
    TimelineToolbarLayout l;
    l.barRect = barRect;
    const bool pro = comp.timeline.proMode;
    const float py = barRect.getY() + 6.0f;
    const float ph = 28.0f;

    // Cluster 5 (Navigazione & Vista) allineato a destra
    float rx = barRect.getRight() - 8.0f;
    l.btnOverflow = { rx - 24.0f, py, 24.0f, ph };
    rx -= 28.0f;
    l.btnBasePro = { rx - 58.0f, py, 58.0f, ph }; rx -= 61.0f;
    l.btnGhost   = { rx - 52.0f, py, 52.0f, ph }; rx -= 55.0f;
    l.btnZoomSel = { rx - 26.0f, py, 26.0f, ph }; rx -= 28.0f;
    l.btnZoomVert= { rx - 26.0f, py, 26.0f, ph }; rx -= 28.0f;
    l.btnZoomIn  = { rx - 24.0f, py, 24.0f, ph }; rx -= 26.0f;
    l.btnZoomFit = { rx - 32.0f, py, 32.0f, ph }; rx -= 34.0f;
    l.btnZoomOut = { rx - 24.0f, py, 24.0f, ph }; rx -= 28.0f;
    l.btnFollow  = { rx - 52.0f, py, 52.0f, ph }; rx -= 56.0f;
    l.btnRedo    = { rx - 26.0f, py, 26.0f, ph }; rx -= 28.0f;
    l.btnUndo    = { rx - 26.0f, py, 26.0f, ph };
    l.wellNav    = { l.btnUndo.getX() - 3.0f, py - 2.0f, (l.btnBasePro.getRight() - l.btnUndo.getX()) + 6.0f, ph + 4.0f };
    l.leftOverflowLimitX = l.wellNav.getX() - 8.0f;

    float px = barRect.getX() + 8.0f;
    auto fitCheck = [&](float width) -> bool
    {
        if (px + width > l.leftOverflowLimitX)
        {
            l.hasOverflow = true;
            return false;
        }
        return true;
    };

    // Cluster 1: Export (Top-Left) + Docks [I] [P] [E] [M]
    const float c1Start = px;
    if (fitCheck(62.0f)) { l.btnExportMenu    = { px, py, 62.0f, ph }; px += 65.0f; }
    if (fitCheck(28.0f)) { l.btnDockInspector = { px, py, 28.0f, ph }; px += 30.0f; }
    if (fitCheck(28.0f)) { l.btnDockPicker    = { px, py, 28.0f, ph }; px += 30.0f; }
    if (fitCheck(28.0f)) { l.btnDockEditor    = { px, py, 28.0f, ph }; px += 30.0f; }
    if (fitCheck(28.0f)) { l.btnDockMixer     = { px, py, 28.0f, ph }; px += 30.0f; }
    if (px > c1Start)
        l.wellDocks = { c1Start - 3.0f, py - 2.0f, (px - c1Start) + 4.0f, ph + 4.0f };
    px += 8.0f;

    // Cluster 2: Tool Rack (4 Base + 3 Pro)
    const float c2Start = px;
    const float tw = 28.0f;
    if (fitCheck(tw)) { l.btnToolSmart = { px, py, tw, ph }; px += tw + 2.0f; }
    if (fitCheck(tw)) { l.btnToolPaint = { px, py, tw, ph }; px += tw + 2.0f; }
    if (fitCheck(tw)) { l.btnToolCut   = { px, py, tw, ph }; px += tw + 2.0f; }
    if (fitCheck(tw)) { l.btnToolMute  = { px, py, tw, ph }; px += tw + 2.0f; }
    if (pro)
    {
        if (fitCheck(tw)) { l.btnToolRange = { px, py, tw, ph }; px += tw + 2.0f; }
        if (fitCheck(tw)) { l.btnToolSlip  = { px, py, tw, ph }; px += tw + 2.0f; }
        if (fitCheck(tw)) { l.btnToolScrub = { px, py, tw, ph }; px += tw + 2.0f; }
    }
    if (px > c2Start)
        l.wellTools = { c2Start - 3.0f, py - 2.0f, (px - c2Start) + 4.0f, ph + 4.0f };
    px += 8.0f;

    // Cluster 3: Snap Split-Button & Edit Menu (+ Pro RecMode / Punch / Xfade)
    const float c3Start = px;
    if (fitCheck(80.0f))
    {
        l.btnSnapMagnet = { px, py, 26.0f, ph };
        l.btnSnapDrop   = { px + 26.0f, py, 54.0f, ph };
        px += 83.0f;
    }
    if (fitCheck(58.0f)) { l.btnEditMenu = { px, py, 58.0f, ph }; px += 61.0f; }
    if (pro)
    {
        if (fitCheck(58.0f)) { l.btnRecMode = { px, py, 58.0f, ph }; px += 60.0f; }
        if (fitCheck(52.0f)) { l.btnPunch   = { px, py, 52.0f, ph }; px += 54.0f; }
        if (fitCheck(48.0f)) { l.btnXfade   = { px, py, 48.0f, ph }; px += 50.0f; }
    }
    if (px > c3Start)
        l.wellSnapEdit = { c3Start - 3.0f, py - 2.0f, (px - c3Start) + 4.0f, ph + 4.0f };
    px += 8.0f;

    // Cluster 4: Crea & Layer
    const float c4Start = px;
    if (fitCheck(64.0f)) { l.btnCreateMenu   = { px, py, 64.0f, ph }; px += 67.0f; }
    if (fitCheck(62.0f)) { l.btnAutoToggle   = { px, py, 62.0f, ph }; px += 65.0f; }
    if (fitCheck(72.0f)) { l.btnGlobalTracks = { px, py, 72.0f, ph }; px += 74.0f; }
    if (px > c4Start)
        l.wellCreate = { c4Start - 3.0f, py - 2.0f, (px - c4Start) + 4.0f, ph + 4.0f };

    return l;
}

void TimelineToolbar::paint(juce::Graphics& g, const MainComponent& comp, const TimelineLayout& lay, const TimelineUiState& st)
{
    const auto& l = lay.toolbar;
    ui::drawStudioPanel(g, l.barRect, 11.0f, MiMOLookAndFeel::crayonSage, 0.05f);

    drawClusterWell(g, l.wellDocks);
    drawClusterWell(g, l.wellTools);
    drawClusterWell(g, l.wellSnapEdit);
    drawClusterWell(g, l.wellCreate);
    drawClusterWell(g, l.wellNav);

    auto drawTextPill = [&](const juce::Rectangle<float>& r, const juce::String& txt, juce::Colour acc, bool on, bool enabled = true)
    {
        if (r.isEmpty()) return;
        drawPillBg(g, r, acc, on, r.contains(st.lastMousePos), enabled);
        const float a = enabled ? 1.0f : 0.42f;
        g.setColour((on ? MiMOLookAndFeel::fountainInk : MiMOLookAndFeel::fountainInk.withAlpha(0.86f)).withMultipliedAlpha(a));
        g.setFont(juce::Font(10.6f, on ? juce::Font::bold : juce::Font::plain));
        g.drawText(txt, r.toNearestInt(), juce::Justification::centred, false);
    };

    auto drawToolBtn = [&](const juce::Rectangle<float>& r, int iconKind, TimelineToolMode m, juce::Colour acc)
    {
        if (r.isEmpty()) return;
        const bool on = (st.toolMode == m);
        drawPillBg(g, r, acc, on, r.contains(st.lastMousePos));
        drawToolVectorIcon(g, r, iconKind, on ? MiMOLookAndFeel::fountainInk : MiMOLookAndFeel::fountainInk.withAlpha(0.84f));
    };

    // Cluster 1: Export + Docks
    drawTextPill(l.btnExportMenu,    "Esporta v", MiMOLookAndFeel::familyMix, false);
    drawTextPill(l.btnDockInspector, "I", MiMOLookAndFeel::crayonCyan, st.inspectorOpen);
    drawTextPill(l.btnDockPicker,    "P", MiMOLookAndFeel::familyVisual, st.pickerOpen);
    drawTextPill(l.btnDockEditor,    "E", MiMOLookAndFeel::familyInstrument, st.detailOpen && st.bottomTab == TimelineBottomTab::Detail);
    drawTextPill(l.btnDockMixer,     "M", MiMOLookAndFeel::familyMix, st.detailOpen && st.bottomTab == TimelineBottomTab::Mixer);

    // Cluster 2: Tools
    drawToolBtn(l.btnToolSmart, 0, TimelineToolMode::Smart, MiMOLookAndFeel::crayonCyan);
    drawToolBtn(l.btnToolPaint, 1, TimelineToolMode::Paint, MiMOLookAndFeel::crayonSage);
    drawToolBtn(l.btnToolCut,   2, TimelineToolMode::Cut,   MiMOLookAndFeel::crayonCherry);
    drawToolBtn(l.btnToolMute,  3, TimelineToolMode::Mute,  MiMOLookAndFeel::crayonOchre);
    drawToolBtn(l.btnToolRange, 4, TimelineToolMode::Range, MiMOLookAndFeel::crayonCyan);
    drawToolBtn(l.btnToolSlip,  5, TimelineToolMode::Slip,  MiMOLookAndFeel::familyVisual);
    drawToolBtn(l.btnToolScrub, 6, TimelineToolMode::Scrub, MiMOLookAndFeel::familyTempo);

    // Cluster 3: Snap Split-Button & Edit
    if (!l.btnSnapMagnet.isEmpty())
    {
        drawPillBg(g, l.btnSnapMagnet, MiMOLookAndFeel::crayonOchre, comp.timeline.snapEnabled, l.btnSnapMagnet.contains(st.lastMousePos));
        drawToolVectorIcon(g, l.btnSnapMagnet, 7, comp.timeline.snapEnabled ? MiMOLookAndFeel::fountainInk : MiMOLookAndFeel::fountainInk.withAlpha(0.84f));
    }
    drawTextPill(l.btnSnapDrop, formatSnapShort(comp.timeline.snapBeats, comp.timeline.snapEnabled) + " v",
                 MiMOLookAndFeel::crayonOchre, comp.timeline.snapEnabled);
    drawTextPill(l.btnEditMenu, "Edit v", MiMOLookAndFeel::crayonCyan, false);
    drawTextPill(l.btnRecMode, comp.timeline.recMode == 1 ? "Take" : "Overdub", MiMOLookAndFeel::crayonCherry, comp.timeline.recMode == 1);
    drawTextPill(l.btnPunch,   "Punch", MiMOLookAndFeel::crayonCherry, comp.timeline.punchInOutEnabled);
    drawTextPill(l.btnXfade,   "Xfade", MiMOLookAndFeel::crayonSage,   comp.timeline.autoCrossfade);

    // Cluster 4: Crea & Layer
    drawTextPill(l.btnCreateMenu,   "+ Crea v", MiMOLookAndFeel::familyInstrument, false);
    drawTextPill(l.btnAutoToggle,   comp.timeline.showAllAutomation ? "[A] Auto" : "Auto", MiMOLookAndFeel::crayonCyan, comp.timeline.showAllAutomation);
    drawTextPill(l.btnGlobalTracks, "Globali v", MiMOLookAndFeel::familyTempo, comp.timeline.showChordsTrack || comp.timeline.showTempoTrack || comp.timeline.showMarkersTrack);

    // Cluster 5: Nav & Vista
    drawTextPill(l.btnUndo,     "<", MiMOLookAndFeel::crayonOchre, false, !st.undoStack.empty());
    drawTextPill(l.btnRedo,     ">", MiMOLookAndFeel::crayonOchre, false, !st.redoStack.empty());
    drawTextPill(l.btnFollow,   "Follow", MiMOLookAndFeel::crayonCyan, st.followPlayhead);
    drawTextPill(l.btnZoomOut,  "-", MiMOLookAndFeel::inkMuted, false);
    drawTextPill(l.btnZoomFit,  "Fit", MiMOLookAndFeel::inkMuted, false);
    drawTextPill(l.btnZoomIn,   "+", MiMOLookAndFeel::inkMuted, false);
    if (!l.btnZoomVert.isEmpty())
    {
        drawPillBg(g, l.btnZoomVert, MiMOLookAndFeel::inkMuted, false, l.btnZoomVert.contains(st.lastMousePos));
        drawToolVectorIcon(g, l.btnZoomVert, 8, MiMOLookAndFeel::fountainInk.withAlpha(0.86f));
    }
    drawTextPill(l.btnZoomSel,  "Z", MiMOLookAndFeel::inkMuted, false);
    drawTextPill(l.btnGhost,    "Ghost", MiMOLookAndFeel::crayonCyan, comp.timeline.ghostHandsEnabled);
    drawTextPill(l.btnBasePro,  comp.timeline.proMode ? "PRO" : "BASE", MiMOLookAndFeel::familyVisual, comp.timeline.proMode);
    drawTextPill(l.btnOverflow, "...", MiMOLookAndFeel::crayonOchre, l.hasOverflow, true);
}

void TimelineToolbar::paintHintBar(juce::Graphics& g, const MainComponent& comp, const TimelineLayout& lay, const TimelineUiState& st)
{
    if (lay.hintBarRect.isEmpty()) return;
    g.setColour(MiMOLookAndFeel::paperBg.withAlpha(0.78f));
    g.fillRoundedRectangle(lay.hintBarRect, 6.0f);
    g.setColour(MiMOLookAndFeel::borderSubtle.withAlpha(0.55f));
    g.drawRoundedRectangle(lay.hintBarRect, 6.0f, 0.8f);

    juce::String hint;
    switch (st.toolMode)
    {
        case TimelineToolMode::Smart: hint = "TOOL SMART (V/1): Sposta clip · Bordi=Trim · Angoli=Fade · Centro Audio=Gain · Vuoto=Marquee"; break;
        case TimelineToolMode::Paint: hint = "TOOL PAINT (B/2): Click/Drag crea o ripete clip · Click Dx=Elimina · Alt=Snap libero"; break;
        case TimelineToolMode::Cut:   hint = "TOOL SLICE (C/3): Click taglia clip al cursore · Shift+Click taglia tutte le tracce"; break;
        case TimelineToolMode::Mute:  hint = "TOOL MUTE (T/4): Click o striscia sulle clip per silenziare/riattivare"; break;
        case TimelineToolMode::Range: hint = "TOOL RANGE (W/5): Trascina per selezionare fascia temporale · L=Loop A-B · Canc=Taglia Range"; break;
        case TimelineToolMode::Slip:  hint = "TOOL SLIP (U/6): Trascina su clip per scorrere il contenuto interno tenendo fermi i bordi"; break;
        case TimelineToolMode::Scrub: hint = "TOOL SCRUB (Y/7): Click/Drag sulla griglia per ascoltare e posizionare il Playhead"; break;
    }
    if (st.hoveredTip.isNotEmpty())
        hint = st.hoveredTip;

    const juce::String rightMods = comp.timeline.snapEnabled
        ? ("Shift: No Snap · Zona ±" + juce::String(st.autoSoftRadiusBeats, 1) + "b")
        : "Snap OFF (G riattiva) · Zona Morbida";
    auto leftR = lay.hintBarRect.reduced(10.0f, 0.0f).withTrimmedRight(280.0f).toNearestInt();
    auto rightR = lay.hintBarRect.reduced(10.0f, 0.0f).removeFromRight(270.0f).toNearestInt();
    g.setColour(MiMOLookAndFeel::fountainInk.withAlpha(0.86f));
    g.setFont(juce::Font(10.2f, juce::Font::plain));
    g.drawText(hint, leftR, juce::Justification::centredLeft, true);
    g.setFont(juce::Font(9.8f, juce::Font::bold));
    g.drawText(rightMods, rightR, juce::Justification::centredRight, true);
}

bool TimelineToolbar::handleMouseDown(MainComponent& comp, const TimelineLayout& lay, TimelineUiState& st,
                                      const juce::Point<float>& pt, const juce::MouseEvent&)
{
    const auto& l = lay.toolbar;
    if (!l.barRect.contains(pt))
        return false;
    const auto screenPt = comp.localPointToGlobal(pt);

    if (l.btnExportMenu.contains(pt))    { showExportMenu(comp, comp.localPointToGlobal(l.btnExportMenu.getBottomLeft())); return true; }
    if (l.btnDockInspector.contains(pt)) { st.inspectorOpen = !st.inspectorOpen; TimelineView::saveLayoutPreferences(comp); comp.repaint(); return true; }
    if (l.btnDockPicker.contains(pt))    { st.pickerOpen = !st.pickerOpen; TimelineView::saveLayoutPreferences(comp); comp.repaint(); return true; }
    if (l.btnDockEditor.contains(pt))
    {
        if (st.detailOpen && st.bottomTab == TimelineBottomTab::Detail) st.detailOpen = false;
        else
        {
            st.bottomTab = TimelineBottomTab::Detail;
            if (st.detailClipId.isEmpty())
            {
                if (st.selectedClipId.isNotEmpty()) st.detailClipId = st.selectedClipId;
                else
                {
                    for (const auto& t : comp.timeline.tracks)
                        if (!t.clips.empty()) { st.detailClipId = t.clips.front().id; break; }
                }
            }
            st.detailOpen = true;
        }
        TimelineView::saveLayoutPreferences(comp);
        comp.repaint();
        return true;
    }
    if (l.btnDockMixer.contains(pt))
    {
        if (st.detailOpen && st.bottomTab == TimelineBottomTab::Mixer) st.detailOpen = false;
        else { st.bottomTab = TimelineBottomTab::Mixer; st.detailOpen = true; }
        TimelineView::saveLayoutPreferences(comp);
        comp.repaint();
        return true;
    }

    if (l.btnToolSmart.contains(pt)) { st.toolMode = TimelineToolMode::Smart; comp.repaint(); return true; }
    if (l.btnToolPaint.contains(pt)) { st.toolMode = TimelineToolMode::Paint; comp.repaint(); return true; }
    if (l.btnToolCut.contains(pt))   { st.toolMode = TimelineToolMode::Cut;   comp.repaint(); return true; }
    if (l.btnToolMute.contains(pt))  { st.toolMode = TimelineToolMode::Mute;  comp.repaint(); return true; }
    if (l.btnToolRange.contains(pt)) { st.toolMode = TimelineToolMode::Range; comp.repaint(); return true; }
    if (l.btnToolSlip.contains(pt))  { st.toolMode = TimelineToolMode::Slip;  comp.repaint(); return true; }
    if (l.btnToolScrub.contains(pt)) { st.toolMode = TimelineToolMode::Scrub; comp.repaint(); return true; }

    if (l.btnSnapMagnet.contains(pt)) { comp.timeline.snapEnabled = !comp.timeline.snapEnabled; comp.markProjectDirty(); comp.repaint(); return true; }
    if (l.btnSnapDrop.contains(pt))   { showSnapMenu(comp, comp.localPointToGlobal(l.btnSnapDrop.getBottomLeft())); return true; }
    if (l.btnEditMenu.contains(pt))   { showEditMenu(comp, comp.localPointToGlobal(l.btnEditMenu.getBottomLeft())); return true; }
    if (l.btnRecMode.contains(pt))    { comp.timeline.recMode = (comp.timeline.recMode == 0) ? 1 : 0; comp.markProjectDirty(); comp.repaint(); return true; }
    if (l.btnPunch.contains(pt))      { comp.timeline.punchInOutEnabled = !comp.timeline.punchInOutEnabled; comp.repaint(); return true; }
    if (l.btnXfade.contains(pt))      { comp.timeline.autoCrossfade = !comp.timeline.autoCrossfade; comp.markProjectDirty(); comp.repaint(); return true; }

    if (l.btnCreateMenu.contains(pt))   { showCreateMenu(comp, comp.localPointToGlobal(l.btnCreateMenu.getBottomLeft())); return true; }
    if (l.btnAutoToggle.contains(pt))   { comp.timeline.showAllAutomation = !comp.timeline.showAllAutomation; comp.repaint(); return true; }
    if (l.btnGlobalTracks.contains(pt)) { showGlobalTracksMenu(comp, comp.localPointToGlobal(l.btnGlobalTracks.getBottomLeft())); return true; }

    if (l.btnUndo.contains(pt))    { TimelineView::undo(comp); return true; }
    if (l.btnRedo.contains(pt))    { TimelineView::redo(comp); return true; }
    if (l.btnFollow.contains(pt))  { st.followPlayhead = !st.followPlayhead; comp.repaint(); return true; }
    if (l.btnZoomOut.contains(pt)) { st.pixelsPerBeat = juce::jlimit(8.0, 180.0, st.pixelsPerBeat / 1.25); comp.repaint(); return true; }
    if (l.btnZoomFit.contains(pt)) { TimelineView::zoomToFitSong(comp); return true; }
    if (l.btnZoomIn.contains(pt))  { st.pixelsPerBeat = juce::jlimit(8.0, 180.0, st.pixelsPerBeat * 1.25); comp.repaint(); return true; }
    if (l.btnZoomVert.contains(pt))
    {
        for (auto& t : comp.timeline.tracks)
            t.laneHeightPx = (t.laneHeightPx < 62.0f) ? 74.0f : ((t.laneHeightPx < 96.0f) ? 106.0f : 56.0f);
        comp.repaint();
        return true;
    }
    if (l.btnZoomSel.contains(pt)) { TimelineView::zoomToSelection(comp); return true; }
    if (l.btnGhost.contains(pt))   { comp.timeline.ghostHandsEnabled = !comp.timeline.ghostHandsEnabled; TimelineView::saveLayoutPreferences(comp); comp.markProjectDirty(); comp.repaint(); return true; }
    if (l.btnBasePro.contains(pt)) { comp.timeline.proMode = !comp.timeline.proMode; TimelineView::saveLayoutPreferences(comp); comp.markProjectDirty(); comp.repaint(); return true; }
    if (l.btnOverflow.contains(pt)){ showOverflowMenu(comp, lay, screenPt); return true; }

    return true;
}

bool TimelineToolbar::handleMouseMove(MainComponent& comp, const TimelineLayout& lay, TimelineUiState& st, const juce::Point<float>& pt)
{
    const auto& l = lay.toolbar;
    if (!l.barRect.contains(pt))
        return false;

    auto setTip = [&](const juce::Rectangle<float>& r, const juce::String& tip) -> bool
    {
        if (!r.isEmpty() && r.contains(pt))
        {
            st.hoveredTip = tip;
            st.hoveredTipRect = r;
            return true;
        }
        return false;
    };

    if (setTip(l.btnExportMenu,    "Esporta dalla Timeline in WAV, Stems Multitraccia o MIDI (.mid)") ||
        setTip(l.btnDockInspector, "Apri/Chiudi Inspector, Strumenti & Effetti (I)") ||
        setTip(l.btnDockPicker,    "Apri/Chiudi Picker Destro: Moduli Drag&Drop, Pattern & Gesti (P)") ||
        setTip(l.btnDockEditor,    "Apri/Chiudi Detail Editor in basso (E)") ||
        setTip(l.btnDockMixer,     "Apri/Chiudi Mixer Orizzontale SongMixer (M / F9)") ||
        setTip(l.btnToolSmart,     "Smart Tool contestuale (V / 1)") ||
        setTip(l.btnToolPaint,     "Paint / Disegna Clip (B / 2)") ||
        setTip(l.btnToolCut,       "Slice / Taglia Clip (C / 3)") ||
        setTip(l.btnToolMute,      "Mute rapido sulle Clip (T / 4)") ||
        setTip(l.btnToolRange,     "Selezione fascia temporale Range (W / 5)") ||
        setTip(l.btnToolSlip,      "Slip contenuto interno Clip (U / 6)") ||
        setTip(l.btnToolScrub,     "Scrub / Audition al cursore (Y / 7)") ||
        setTip(l.btnSnapMagnet,    "Attiva / Disattiva Snap Griglia (G)") ||
        setTip(l.btnSnapDrop,      "Scegli risoluzione griglia Snap") ||
        setTip(l.btnEditMenu,      "Azioni di editing su selezione (Taglia, Duplica, Consolida, Quantizza)") ||
        setTip(l.btnRecMode,       "Modalita REC: Overdub o Multi-Take") ||
        setTip(l.btnPunch,         "Punch-In / Punch-Out automatico") ||
        setTip(l.btnXfade,         "Auto-Crossfade su clip audio sovrapposte") ||
        setTip(l.btnCreateMenu,    "Crea Sezione, Clip MIDI o Importa Audio") ||
        setTip(l.btnAutoToggle,    "Mostra/Nascondi tutte le corsie automazione (A)") ||
        setTip(l.btnGlobalTracks,  "Tracce Globali (Sezioni, Accordi, Tempo, Marker)") ||
        setTip(l.btnUndo,          "Annulla ultima azione Timeline (Ctrl+Z)") ||
        setTip(l.btnRedo,          "Ripeti azione (Ctrl+Y)") ||
        setTip(l.btnFollow,        "Segui automaticamente il Playhead") ||
        setTip(l.btnZoomOut,       "Riduci zoom orizzontale") ||
        setTip(l.btnZoomFit,       "Adatta intera canzone allo schermo (F)") ||
        setTip(l.btnZoomIn,        "Aumenta zoom orizzontale") ||
        setTip(l.btnZoomVert,      "Cicla altezza tracce (Compatta / Normale / Ampia)") ||
        setTip(l.btnZoomSel,       "Zoom sulla clip o range selezionato (Z)") ||
        setTip(l.btnGhost,         "Ghost Studio: ascolta e sincronizza la Timeline in STUDIO (Shift+G)") ||
        setTip(l.btnBasePro,       "Alterna vista essenziale BASE o completa PRO") ||
        setTip(l.btnOverflow,      "Altri strumenti & opzioni barra"))
    {
        comp.setMouseCursor(juce::MouseCursor::PointingHandCursor);
        comp.repaint();
        return true;
    }
    return false;
}

void TimelineToolbar::showExportMenu(MainComponent& comp, const juce::Point<float>& screenPt)
{
    juce::PopupMenu menu;
    menu.addItem("Esporta Master WAV (24-bit)...",        [&comp] { mimo::data::SongExporter::promptExportMasterWav(comp); });
    menu.addItem("Esporta Stems Multitraccia (WAV)...",   [&comp] { mimo::data::SongExporter::promptExportStemsWav(comp); });
    menu.addItem("Esporta Canzone MIDI (.mid)...",        [&comp] { mimo::data::SongExporter::promptExportMidi(comp); });
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(
        { juce::roundToInt(screenPt.x), juce::roundToInt(screenPt.y), 1, 1 }));
}

void TimelineToolbar::showSnapMenu(MainComponent& comp, const juce::Point<float>& screenPt)
{
    juce::PopupMenu menu;
    const struct { const char* lbl; double val; } items[] = {
        { "Auto (Adattivo allo zoom)", 0.0 },
        { "1 Bar (Battuta)", 4.0 },
        { "1/2 (Minima)", 2.0 },
        { "1/4 (Beat)", 1.0 },
        { "1/8", 0.5 },
        { "1/8 Terzina (1/8T)", 1.0 / 3.0 },
        { "1/16", 0.25 },
        { "1/16 Terzina (1/16T)", 1.0 / 6.0 },
        { "1/32", 0.125 }
    };
    for (const auto& it : items)
    {
        const bool cur = comp.timeline.snapEnabled && std::abs(comp.timeline.snapBeats - it.val) < 0.005;
        menu.addItem(it.lbl, true, cur, [&comp, v = it.val]
        {
            comp.timeline.snapEnabled = true;
            comp.timeline.snapBeats = v;
            comp.markProjectDirty();
            comp.repaint();
        });
    }
    menu.addSeparator();
    menu.addItem("Snap Attivo (G)", true, comp.timeline.snapEnabled, [&comp]
    {
        comp.timeline.snapEnabled = !comp.timeline.snapEnabled;
        comp.markProjectDirty();
        comp.repaint();
    });
    menu.addItem("Snap Magnetico (Morbido)", true, comp.timeline.snapMagnetic, [&comp]
    {
        comp.timeline.snapMagnetic = !comp.timeline.snapMagnetic;
        comp.markProjectDirty();
        comp.repaint();
    });
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(
        { juce::roundToInt(screenPt.x), juce::roundToInt(screenPt.y), 1, 1 }));
}

void TimelineToolbar::showEditMenu(MainComponent& comp, const juce::Point<float>& screenPt)
{
    auto& st = TimelineView::uiState();
    const bool hasSel = st.selectedClipId.isNotEmpty() || !st.selectedClipIds.empty() || st.rangeSelectActive;
    juce::PopupMenu menu;
    menu.addItem("Taglia al Playhead (Tutte le tracce)", true, false, [&comp]
    {
        TimelineView::splitAllTracksAtBeat(comp, comp.audioEngine.getGlobalTransport().getContinuousBeatPos());
    });
    menu.addItem("Duplica selezione (Ctrl+D)", hasSel, false, [&comp]
    {
        TimelineView::handleKeyPressed(comp, juce::KeyPress('d', juce::ModifierKeys::ctrlModifier, 'd'));
    });
    menu.addItem("Consolida / Unisci Clip MIDI (Ctrl+J)", st.selectedClipIds.size() >= 2, false, [&comp]
    {
        TimelineView::mergeSelectedMidiClips(comp);
    });
    menu.addItem("Quantizza 1/16 (Q)", st.selectedClipId.isNotEmpty(), false, [&comp, cid = st.selectedClipId]
    {
        TimelineView::quantizeClip(comp, cid, 0.25);
    });
    menu.addItem("Rendi Unica (Make Unique)", comp.timeline.isClipLinked(st.selectedClipId), false, [&comp, cid = st.selectedClipId]
    {
        TimelineView::pushUndoState(comp);
        comp.timeline.makeClipUnique(cid);
        comp.markProjectDirty();
        comp.repaint();
    });
    menu.addSeparator();
    int gestTrk = -1, gestLane = -1;
    for (int ti = 0; ti < static_cast<int>(comp.timeline.tracks.size()); ++ti)
    {
        const auto& t = comp.timeline.tracks[static_cast<size_t>(ti)];
        if ((t.id == st.selectedTrackId || gestTrk < 0) && !t.automationLanes.empty())
        {
            gestTrk = ti;
            gestLane = 0;
            if (t.id == st.selectedTrackId) break;
        }
    }
    menu.addItem("Modificatori Curva Gesti 3D...", gestTrk >= 0, false, [&comp, gestTrk, gestLane, screenPt]
    {
        TimelineGestureEditor::showLaneModifiersMenu(comp, gestTrk, gestLane, screenPt);
    });
    menu.addItem("Elimina selezione / Range (Canc)", hasSel, false, [&comp]
    {
        TimelineView::deleteSelectedClipsOrRange(comp);
    });
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(
        { juce::roundToInt(screenPt.x), juce::roundToInt(screenPt.y), 1, 1 }));
}

void TimelineToolbar::showCreateMenu(MainComponent& comp, const juce::Point<float>& screenPt)
{
    juce::PopupMenu menu;
    menu.addItem("+ Nuova Clip MIDI al Playhead", [&comp] { TimelineView::createEmptyMidiClipAtPlayhead(comp); });
    menu.addItem("+ Importa File Audio (WAV/MP3/FLAC)...", [&comp]
    {
        auto& st = TimelineView::uiState();
        int tIdx = -1;
        for (int i = 0; i < static_cast<int>(comp.timeline.tracks.size()); ++i)
            if (comp.timeline.tracks[static_cast<size_t>(i)].id == st.selectedTrackId) { tIdx = i; break; }
        TimelineView::promptImportAudio(comp, tIdx, comp.audioEngine.getGlobalTransport().getContinuousBeatPos());
    });
    menu.addItem("+ Nuova Sezione (16 Beat)", [&comp]
    {
        TimelineView::pushUndoState(comp);
        comp.timeline.addSection({}, 16.0);
        comp.markProjectDirty();
        comp.repaint();
    });
    menu.addItem("+ Aggiungi Corsia Automazione su traccia...", !comp.timeline.tracks.empty(), false, [&comp, screenPt]
    {
        auto& st = TimelineView::uiState();
        int tIdx = 0;
        for (int i = 0; i < static_cast<int>(comp.timeline.tracks.size()); ++i)
            if (comp.timeline.tracks[static_cast<size_t>(i)].id == st.selectedTrackId) { tIdx = i; break; }
        TimelineView::showAddAutomationMenu(comp, tIdx, screenPt);
    });
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(
        { juce::roundToInt(screenPt.x), juce::roundToInt(screenPt.y), 1, 1 }));
}

void TimelineToolbar::showGlobalTracksMenu(MainComponent& comp, const juce::Point<float>& screenPt)
{
    juce::PopupMenu menu;
    menu.addItem("Barra Sezioni", true, comp.timeline.showSectionsTrack, [&comp]
    {
        comp.timeline.showSectionsTrack = !comp.timeline.showSectionsTrack;
        comp.markProjectDirty(); comp.repaint();
    });
    menu.addItem("Traccia Accordi", true, comp.timeline.showChordsTrack, [&comp]
    {
        comp.timeline.showChordsTrack = !comp.timeline.showChordsTrack;
        comp.markProjectDirty(); comp.repaint();
    });
    menu.addItem("Traccia Tempo (BPM)", true, comp.timeline.showTempoTrack, [&comp]
    {
        comp.timeline.showTempoTrack = !comp.timeline.showTempoTrack;
        comp.markProjectDirty(); comp.repaint();
    });
    menu.addItem("Marker Temporali", true, comp.timeline.showMarkersTrack, [&comp]
    {
        comp.timeline.showMarkersTrack = !comp.timeline.showMarkersTrack;
        comp.markProjectDirty(); comp.repaint();
    });
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(
        { juce::roundToInt(screenPt.x), juce::roundToInt(screenPt.y), 1, 1 }));
}

void TimelineToolbar::showOverflowMenu(MainComponent& comp, const TimelineLayout&, const juce::Point<float>& screenPt)
{
    auto& st = TimelineView::uiState();
    juce::PopupMenu menu;
    menu.addItem("Inspector Sinistro (I)", true, st.inspectorOpen, [&comp, &st] { st.inspectorOpen = !st.inspectorOpen; comp.repaint(); });
    menu.addItem("Picker Destro & Monitor Mani (P)", true, st.pickerOpen, [&comp, &st] { st.pickerOpen = !st.pickerOpen; comp.repaint(); });
    menu.addItem("Detail Editor Basso (E)", true, st.detailOpen && st.bottomTab == TimelineBottomTab::Detail, [&comp, &st]
    {
        st.bottomTab = TimelineBottomTab::Detail;
        st.detailOpen = !(st.detailOpen && st.bottomTab == TimelineBottomTab::Detail);
        comp.repaint();
    });
    menu.addItem("Mixer Orizzontale (M)", true, st.detailOpen && st.bottomTab == TimelineBottomTab::Mixer, [&comp, &st]
    {
        st.bottomTab = TimelineBottomTab::Mixer;
        st.detailOpen = true;
        comp.repaint();
    });
    menu.addSeparator();
    menu.addItem("Mostra tutte le Automazioni (A)", true, comp.timeline.showAllAutomation, [&comp] { comp.timeline.showAllAutomation = !comp.timeline.showAllAutomation; comp.repaint(); });
    menu.addItem("Auto-Crossfade Audio", true, comp.timeline.autoCrossfade, [&comp] { comp.timeline.autoCrossfade = !comp.timeline.autoCrossfade; comp.repaint(); });
    menu.addItem("Punch-In / Punch-Out", true, comp.timeline.punchInOutEnabled, [&comp] { comp.timeline.punchInOutEnabled = !comp.timeline.punchInOutEnabled; comp.repaint(); });
    menu.addItem("Modalita Pro (Tutti i Tool)", true, comp.timeline.proMode, [&comp] { comp.timeline.proMode = !comp.timeline.proMode; comp.markProjectDirty(); comp.repaint(); });
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(
        { juce::roundToInt(screenPt.x), juce::roundToInt(screenPt.y), 1, 1 }));
}

bool TimelineView::handleKeyPressed(MainComponent& comp, const juce::KeyPress& key)
{
    auto& st = uiState();
    const auto ch = juce::CharacterFunctions::toLowerCase(key.getTextCharacter());
    const bool ctrl = key.getModifiers().isCtrlDown() || key.getModifiers().isCommandDown();

    if (ctrl && ch == 'z' && key.getModifiers().isShiftDown()) return redo(comp);
    if (ctrl && ch == 'z') return undo(comp);
    if (ctrl && ch == 'y') return redo(comp);
    if (TimelinePianoRoll::handleKeyPressed(comp, st, key)) return true;
    if (ctrl && ch == 'j') return mergeSelectedMidiClips(comp);
    if (ctrl && ch == 'g')
    {
        syncGroupFolders(comp);
        comp.showProjectToast("Cartelle gruppo sincronizzate con Studio");
        return true;
    }

    if (!ctrl)
    {
        if (ch == 'a') { comp.timeline.showAllAutomation = !comp.timeline.showAllAutomation; comp.repaint(); return true; }
        if (ch == 'i') { st.inspectorOpen = !st.inspectorOpen; saveLayoutPreferences(comp); comp.repaint(); return true; }
        if (ch == 'p') { st.pickerOpen = !st.pickerOpen; saveLayoutPreferences(comp); comp.repaint(); return true; }
        if (ch == 'e')
        {
            if (st.detailOpen && st.bottomTab == TimelineBottomTab::Detail) st.detailOpen = false;
            else { st.detailOpen = true; st.bottomTab = TimelineBottomTab::Detail; }
            saveLayoutPreferences(comp); comp.repaint(); return true;
        }
        if (ch == 'm' || key == juce::KeyPress::F9Key)
        {
            if (st.detailOpen && st.bottomTab == TimelineBottomTab::Mixer) st.detailOpen = false;
            else { st.detailOpen = true; st.bottomTab = TimelineBottomTab::Mixer; }
            saveLayoutPreferences(comp); comp.repaint(); return true;
        }
        if (ch == 'g') { comp.timeline.snapEnabled = !comp.timeline.snapEnabled; comp.repaint(); return true; }
        if (ch == 'z') { zoomToSelection(comp); return true; }
        if (key == juce::KeyPress::escapeKey)
        {
            if (st.rangeSelectActive) { st.rangeSelectActive = false; }
            else if (st.detailOpen)   { st.detailOpen = false; }
            else { st.toolMode = TimelineToolMode::Smart; st.marqueeActive = false; }
            comp.repaint();
            return true;
        }
        if (ch == 'v' || ch == '1') { st.toolMode = TimelineToolMode::Smart; comp.repaint(); return true; }
        if (ch == 'b' || ch == '2') { st.toolMode = TimelineToolMode::Paint; comp.repaint(); return true; }
        if (ch == 'c' || ch == '3') { st.toolMode = TimelineToolMode::Cut;   comp.repaint(); return true; }
        if (ch == 't' || ch == '4') { st.toolMode = TimelineToolMode::Mute;  comp.repaint(); return true; }
        if (ch == 'w' || ch == '5') { st.toolMode = TimelineToolMode::Range; comp.repaint(); return true; }
        if (ch == 'u' || ch == '6') { st.toolMode = TimelineToolMode::Slip;  comp.repaint(); return true; }
        if (ch == 'y' || ch == '7') { st.toolMode = TimelineToolMode::Scrub; comp.repaint(); return true; }
        if (ch == 'f') { zoomToFitSong(comp); return true; }
        if (ch == 'q' && st.detailOpen && st.detailClipId.isNotEmpty()) return quantizeClip(comp, st.detailClipId, 0.25);

        if (ch == 'l' && st.rangeSelectActive && st.rangeEndBeat > st.rangeStartBeat + 0.5)
        {
            auto& tr = comp.audioEngine.getGlobalTransport();
            const int bpb = std::max(1, tr.getTimeSigNum());
            const int sBar = std::max(1, static_cast<int>(std::floor(st.rangeStartBeat / bpb)) + 1);
            const int eBar = std::max(sBar + 1, static_cast<int>(std::ceil(st.rangeEndBeat / bpb)) + 1);
            tr.setLoopRangeBars(sBar, eBar);
            if (!tr.getSnapshot().loopEnabled) tr.toggleLoop();
            comp.repaint();
            return true;
        }
        if (ch == 'l' && st.selectedClipId.isNotEmpty())
        {
            const auto [tIdx, cIdx] = findClipByIdToolbar(comp.timeline, st.selectedClipId);
            if (tIdx >= 0)
            {
                pushUndoState(comp);
                auto& c = comp.timeline.tracks[static_cast<size_t>(tIdx)].clips[static_cast<size_t>(cIdx)];
                c.looped = !c.looped;
                if (c.loopCycleBeats < 0.25) c.loopCycleBeats = c.lengthBeats;
                comp.markProjectDirty(); comp.repaint(); return true;
            }
        }
        if (ch == '0' && st.selectedClipId.isNotEmpty())
        {
            pushUndoState(comp);
            for (auto& trk : comp.timeline.tracks)
                for (auto& c : trk.clips)
                    if (st.isClipSelected(c.id)) c.muted = !c.muted;
            comp.markProjectDirty(); comp.repaint(); return true;
        }
    }

    if (((ctrl && ch == 'e') || (!ctrl && ch == 's')) && st.selectedClipId.isNotEmpty())
    {
        const auto [tIdx, cIdx] = findClipByIdToolbar(comp.timeline, st.selectedClipId);
        if (tIdx >= 0)
            return splitClipAtBeat(comp, tIdx, cIdx, comp.audioEngine.getGlobalTransport().getContinuousBeatPos());
    }

    if (ctrl && ch == 'b' && (!st.selectedClipIds.empty() || st.selectedClipId.isNotEmpty()))
    {
        double minStart = 1e9;
        double maxEnd = -1.0;
        for (const auto& trk : comp.timeline.tracks)
        {
            for (const auto& c : trk.clips)
            {
                if (st.isClipSelected(c.id))
                {
                    minStart = std::min(minStart, c.startBeat);
                    maxEnd = std::max(maxEnd, c.startBeat + c.lengthBeats);
                }
            }
        }
        if (maxEnd > minStart)
        {
            pushUndoState(comp);
            const double span = std::max(0.25, maxEnd - minStart);
            const bool makeLinked = key.getModifiers().isShiftDown();
            std::vector<juce::String> newIds;
            for (auto& trk : comp.timeline.tracks)
            {
                std::vector<mimo::data::TimelineClip> copies;
                for (auto& c : trk.clips)
                {
                    if (!st.isClipSelected(c.id)) continue;
                    if (makeLinked && c.type == mimo::data::TimelineClip::Type::Midi && c.sharedPatternId.isEmpty())
                        c.sharedPatternId = "pat-" + juce::String(static_cast<int>(comp.timeline.allocateUid()));
                    auto cp = c;
                    cp.id = "clip-" + juce::String(static_cast<int>(comp.timeline.allocateUid()));
                    cp.startBeat += span;
                    cp.takeGroupId = 0;
                    if (!makeLinked)
                        cp.sharedPatternId.clear();
                    for (auto& mn : cp.midiNotes) mn.id = comp.timeline.allocateUid();
                    newIds.push_back(cp.id);
                    copies.push_back(std::move(cp));
                }
                for (auto& cp : copies)
                    trk.clips.push_back(std::move(cp));
            }
            if (!newIds.empty())
            {
                st.selectedClipIds = newIds;
                st.selectedClipId = newIds.front();
            }
            comp.markProjectDirty();
            comp.repaint();
            return true;
        }
    }

    if (ctrl && ch == 'd' && st.selectedClipId.isNotEmpty())
    {
        const auto [tIdx, cIdx] = findClipByIdToolbar(comp.timeline, st.selectedClipId);
        if (tIdx >= 0 && cIdx >= 0)
        {
            pushUndoState(comp);
            auto& clips = comp.timeline.tracks[static_cast<size_t>(tIdx)].clips;
            auto copy = clips[static_cast<size_t>(cIdx)];
            copy.id = "clip-" + juce::String(static_cast<int>(comp.timeline.allocateUid()));
            copy.startBeat += copy.lengthBeats;
            copy.takeGroupId = 0;
            copy.sharedPatternId.clear();
            for (auto& mn : copy.midiNotes) mn.id = comp.timeline.allocateUid();
            st.selectSingleClip(copy.id);
            clips.push_back(std::move(copy));
            comp.markProjectDirty();
            comp.repaint();
            return true;
        }
    }

    if (key == juce::KeyPress::deleteKey || key == juce::KeyPress::backspaceKey)
    {
        if (st.selectedNoteId != 0 && st.detailClipId.isNotEmpty())
        {
            const auto [tIdx, cIdx] = findClipByIdToolbar(comp.timeline, st.detailClipId);
            if (tIdx >= 0 && cIdx >= 0)
            {
                pushUndoState(comp);
                auto& notes = comp.timeline.tracks[static_cast<size_t>(tIdx)].clips[static_cast<size_t>(cIdx)].midiNotes;
                notes.erase(std::remove_if(notes.begin(), notes.end(), [&](const auto& mn) { return mn.id == st.selectedNoteId; }), notes.end());
                st.selectedNoteId = 0;
                comp.markProjectDirty();
                comp.repaint();
                return true;
            }
        }
        if (st.rangeSelectActive || !st.selectedClipIds.empty() || st.selectedClipId.isNotEmpty())
        {
            deleteSelectedClipsOrRange(comp);
            return true;
        }
    }

    return false;
}

} // namespace mimo
