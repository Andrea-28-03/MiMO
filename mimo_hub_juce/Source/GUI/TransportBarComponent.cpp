#include "TransportBarComponent.h"
#include "MainComponent.h"
#include "MiMOLookAndFeel.h"
#include <algorithm>
#include <cmath>

namespace mimo
{

namespace
{
struct TransportZoneLayout
{
    juce::Rectangle<float> transportCluster;
    juce::Rectangle<float> btnRew;
    juce::Rectangle<float> btnPlay;
    juce::Rectangle<float> btnRec;
    juce::Rectangle<float> btnLoop;
    juce::Rectangle<float> btnLoopLen;

    juce::Rectangle<float> lcdPos;

    juce::Rectangle<float> bpmCluster;
    juce::Rectangle<float> btnBpmMinus;
    juce::Rectangle<float> lcdBpm;
    juce::Rectangle<float> btnBpmPlus;
    juce::Rectangle<float> btnTap;

    juce::Rectangle<float> harmonyCluster;
    juce::Rectangle<float> btnMeter;
    juce::Rectangle<float> btnKey;
    juce::Rectangle<float> btnScale;

    juce::Rectangle<float> metroCluster;
    juce::Rectangle<float> btnMetro;
    juce::Rectangle<float> btnCountIn;
    juce::Rectangle<float> btnSync;
    juce::Rectangle<float> btnRetro;

    float panicDividerX = 0.0f;
    juce::Rectangle<float> btnPanic;

    static TransportZoneLayout build(const juce::Rectangle<float>& zone) noexcept
    {
        TransportZoneLayout l;
        const float availW = std::max(320.0f, zone.getWidth());
        const float s = juce::jlimit(0.56f, 1.0f, availW / 728.0f);
        const float btnH = 30.0f;
        const float y = zone.getCentreY() - btnH * 0.5f;
        float x = zone.getX();

        auto nextR = [&](float w, float gap) -> juce::Rectangle<float>
        {
            const float sw = std::round(w * s);
            juce::Rectangle<float> r(x, y, sw, btnH);
            x += sw + std::round(gap * s);
            return r;
        };

        // Cluster 1: Trasporto Core (Rew, Play/Pause, Rec, Loop + Len)
        const float tcX = x;
        l.btnRew     = nextR(28.0f, 2.0f);
        l.btnPlay    = nextR(34.0f, 2.0f);
        l.btnRec     = nextR(28.0f, 2.0f);
        l.btnLoop    = nextR(28.0f, 2.0f);
        l.btnLoopLen = nextR(28.0f, 0.0f);
        l.transportCluster = { tcX - 2.0f, y - 2.0f, (l.btnLoopLen.getRight() - tcX) + 4.0f, btnH + 4.0f };
        x += std::round(7.0f * s);

        // Cluster 2: OLED Display (Posizione + LED beat + Mini-VU)
        l.lcdPos = nextR(106.0f, 7.0f);

        // Cluster 3: BPM Capsule & TAP
        const float bcX = x;
        l.btnBpmMinus = nextR(22.0f, 1.0f);
        l.lcdBpm      = nextR(54.0f, 1.0f);
        l.btnBpmPlus  = nextR(22.0f, 3.0f);
        l.btnTap      = nextR(36.0f, 0.0f);
        l.bpmCluster  = { bcX - 2.0f, y - 2.0f, (l.btnTap.getRight() - bcX) + 4.0f, btnH + 4.0f };
        x += std::round(7.0f * s);

        // Cluster 4: Metrica & Tonalità/Scala Globale
        const float hcX = x;
        l.btnMeter   = nextR(36.0f, 3.0f);
        l.btnKey     = nextR(30.0f, 1.0f);
        l.btnScale   = nextR(46.0f, 0.0f);
        l.harmonyCluster = { hcX - 2.0f, y - 2.0f, (l.btnScale.getRight() - hcX) + 4.0f, btnH + 4.0f };
        x += std::round(7.0f * s);

        // Cluster 5: Metronomo + Count-in + Aria Condivisa
        const float mcX = x;
        l.btnMetro   = nextR(30.0f, 1.0f);
        l.btnCountIn = nextR(24.0f, 3.0f);
        l.btnSync    = nextR(46.0f, 2.0f);
        l.btnRetro   = nextR(32.0f, 0.0f);
        l.metroCluster = { mcX - 2.0f, y - 2.0f, (l.btnRetro.getRight() - mcX) + 4.0f, btnH + 4.0f };

        x += std::round(6.0f * s);
        l.panicDividerX = x;
        x += std::round(7.0f * s);

        const float panicW = std::max(std::round(48.0f * s), zone.getRight() - x);
        l.btnPanic = { x, y, panicW, btnH };
        return l;
    }
};

void drawClusterWell(juce::Graphics& g, const juce::Rectangle<float>& r)
{
    const bool dark = MiMOLookAndFeel::isDarkMode;
    g.setColour(MiMOLookAndFeel::paperBg.withAlpha(dark ? 0.45f : 0.48f));
    g.fillRoundedRectangle(r, 9.0f);
    g.setColour(MiMOLookAndFeel::borderSubtle.withAlpha(0.55f));
    g.drawRoundedRectangle(r, 9.0f, 0.9f);
}

void drawControlPill(juce::Graphics& g, const juce::Rectangle<float>& r,
                     juce::Colour accent, bool active, bool hovered,
                     const juce::String& text = {}, float fontSize = 10.5f)
{
    const bool dark = MiMOLookAndFeel::isDarkMode;
    if (active)
    {
        g.setColour(accent.withAlpha(dark ? 0.28f : 0.38f));
        g.fillRoundedRectangle(r, 7.0f);
        g.setColour(accent.withAlpha(dark ? 0.80f : 0.88f));
        g.drawRoundedRectangle(r, 7.0f, 1.25f);
    }
    else if (hovered)
    {
        g.setColour(accent.withAlpha(dark ? 0.14f : 0.18f));
        g.fillRoundedRectangle(r, 7.0f);
        g.setColour(MiMOLookAndFeel::borderSubtle.brighter(0.20f));
        g.drawRoundedRectangle(r, 7.0f, 1.0f);
    }
    else
    {
        g.setColour(MiMOLookAndFeel::paperCard.withAlpha(dark ? 0.52f : 0.72f));
        g.fillRoundedRectangle(r, 7.0f);
    }

    if (text.isNotEmpty())
    {
        g.setColour(active ? MiMOLookAndFeel::fountainInk : MiMOLookAndFeel::inkMuted.interpolatedWith(MiMOLookAndFeel::fountainInk, hovered ? 0.85f : 0.45f));
        g.setFont(juce::Font(fontSize, active ? juce::Font::bold : juce::Font::plain));
        g.drawText(text, r.toNearestInt(), juce::Justification::centred, false);
    }
}

void drawRewindGlyph(juce::Graphics& g, juce::Rectangle<float> b, juce::Colour col)
{
    const float cx = b.getCentreX();
    const float cy = b.getCentreY();
    const float s = std::min(b.getWidth(), b.getHeight()) * 0.24f;
    g.setColour(col);
    g.fillRoundedRectangle(cx - s * 1.15f, cy - s * 0.95f, 2.2f, s * 1.9f, 1.0f);

    juce::Path tri;
    tri.startNewSubPath(cx - s * 0.7f, cy);
    tri.lineTo(cx + s * 1.05f, cy - s * 0.95f);
    tri.lineTo(cx + s * 1.05f, cy + s * 0.95f);
    tri.closeSubPath();
    g.fillPath(tri);
}

void drawPlayOrPauseGlyph(juce::Graphics& g, juce::Rectangle<float> b, bool playing, juce::Colour col)
{
    const float cx = b.getCentreX();
    const float cy = b.getCentreY();
    const float s = std::min(b.getWidth(), b.getHeight()) * 0.25f;
    g.setColour(col);
    if (playing)
    {
        g.fillRoundedRectangle(cx - s * 0.85f, cy - s, s * 0.56f, s * 2.0f, 1.2f);
        g.fillRoundedRectangle(cx + s * 0.28f, cy - s, s * 0.56f, s * 2.0f, 1.2f);
    }
    else
    {
        juce::Path tri;
        tri.startNewSubPath(cx - s * 0.7f, cy - s);
        tri.lineTo(cx + s * 1.1f, cy);
        tri.lineTo(cx - s * 0.7f, cy + s);
        tri.closeSubPath();
        g.fillPath(tri);
    }
}

void drawRecGlyph(juce::Graphics& g, juce::Rectangle<float> b, bool armed, juce::Colour col)
{
    const float cx = b.getCentreX();
    const float cy = b.getCentreY();
    const float r = std::min(b.getWidth(), b.getHeight()) * 0.22f;

    if (armed)
    {
        const double ms = static_cast<double>(juce::Time::getMillisecondCounter());
        const float pulse = 0.5f + 0.5f * static_cast<float>(std::sin(ms * 0.006));
        g.setColour(col.withAlpha(0.22f + 0.30f * pulse));
        g.drawEllipse(cx - r * 1.65f, cy - r * 1.65f, r * 3.3f, r * 3.3f, 1.5f);
    }

    g.setColour(armed ? col : col.withAlpha(0.75f));
    g.fillEllipse(cx - r, cy - r, r * 2.0f, r * 2.0f);
}

void drawLoopGlyph(juce::Graphics& g, juce::Rectangle<float> b, juce::Colour col)
{
    const float cx = b.getCentreX();
    const float cy = b.getCentreY();
    const float rx = std::min(b.getWidth(), b.getHeight()) * 0.27f;
    const float ry = rx * 0.68f;

    juce::Path p;
    p.addRoundedRectangle(cx - rx, cy - ry, rx * 2.0f, ry * 2.0f, ry * 0.7f);
    g.setColour(col);
    g.strokePath(p, juce::PathStrokeType(1.65f));

    // Punta freccia superiore destra
    juce::Path arr;
    arr.startNewSubPath(cx + rx * 0.35f, cy - ry - 2.5f);
    arr.lineTo(cx + rx * 0.82f, cy - ry);
    arr.lineTo(cx + rx * 0.35f, cy - ry + 2.5f);
    arr.closeSubPath();
    g.fillPath(arr);
}

void drawMetronomeGlyph(juce::Graphics& g, juce::Rectangle<float> b, bool active, int currentBeat, juce::Colour col)
{
    const float cx = b.getCentreX();
    const float cy = b.getCentreY();
    const float h = std::min(b.getWidth(), b.getHeight()) * 0.54f;
    const float wBot = h * 0.78f;
    const float wTop = h * 0.30f;

    juce::Path body;
    body.startNewSubPath(cx - wTop * 0.5f, cy - h * 0.5f);
    body.lineTo(cx + wTop * 0.5f, cy - h * 0.5f);
    body.lineTo(cx + wBot * 0.5f, cy + h * 0.5f);
    body.lineTo(cx - wBot * 0.5f, cy + h * 0.5f);
    body.closeSubPath();

    g.setColour(col);
    g.strokePath(body, juce::PathStrokeType(1.45f));

    // Pendolo che oscilla a tempo sul beat pari/dispari quando attivo
    const float swingX = active ? ((currentBeat % 2 == 1) ? -wBot * 0.42f : wBot * 0.42f) : (wBot * 0.22f);
    g.drawLine(cx, cy + h * 0.38f, cx + swingX, cy - h * 0.44f, 1.7f);
    g.fillEllipse(cx + swingX - 1.8f, cy - h * 0.44f - 1.8f, 3.6f, 3.6f);
}
} // namespace

void TransportBarComponent::paintInRect(juce::Graphics& g, MainComponent& comp, const juce::Rectangle<float>& zone)
{
    const auto lay = TransportZoneLayout::build(zone);
    const auto snap = comp.audioEngine.getGlobalTransport().getSnapshot();
    const bool dark = MiMOLookAndFeel::isDarkMode;
    const auto& hk = comp.dockHoveredKey;

    // 1. Cluster Trasporto Core
    drawClusterWell(g, lay.transportCluster);
    drawControlPill(g, lay.btnRew, MiMOLookAndFeel::crayonCyan, false, hk == "rew");
    drawRewindGlyph(g, lay.btnRew, hk == "rew" ? MiMOLookAndFeel::crayonCyan : MiMOLookAndFeel::fountainInk);

    // Play/Pause con alone sincronizzato al beat
    if (snap.playing && snap.beatGlow > 0.04f)
    {
        g.setColour(MiMOLookAndFeel::crayonSage.withAlpha(0.18f * snap.beatGlow));
        g.fillRoundedRectangle(lay.btnPlay.expanded(2.0f), 8.5f);
    }
    drawControlPill(g, lay.btnPlay, MiMOLookAndFeel::crayonSage, snap.playing, hk == "play");
    drawPlayOrPauseGlyph(g, lay.btnPlay, snap.playing,
                         snap.playing ? MiMOLookAndFeel::fountainInk : MiMOLookAndFeel::crayonSage);

    drawControlPill(g, lay.btnRec, MiMOLookAndFeel::crayonCherry, snap.recording, hk == "rec");
    drawRecGlyph(g, lay.btnRec, snap.recording, MiMOLookAndFeel::crayonCherry);

    drawControlPill(g, lay.btnLoop, MiMOLookAndFeel::crayonOchre, snap.loopEnabled, hk == "loop");
    drawLoopGlyph(g, lay.btnLoop, snap.loopEnabled ? MiMOLookAndFeel::fountainInk : MiMOLookAndFeel::inkMuted);

    const juce::String loopLenTxt = juce::String(std::max(1, snap.loopEndBar - snap.loopStartBar)) + "B";
    drawControlPill(g, lay.btnLoopLen, MiMOLookAndFeel::crayonOchre, snap.loopEnabled, hk == "looplen", loopLenTxt, 9.5f);

    // 2. Display OLED Posizione + LED Beat + Mini-VU Master Live
    {
        g.setColour(juce::Colour(0xFF11141B));
        g.fillRoundedRectangle(lay.lcdPos, 7.5f);
        g.setColour(MiMOLookAndFeel::borderSubtle.withAlpha(0.9f));
        g.drawRoundedRectangle(lay.lcdPos, 7.5f, 1.1f);

        const juce::String barStr = juce::String(snap.currentBar).paddedLeft('0', 2);
        const juce::String beatStr = juce::String(snap.currentBeat);
        const juce::String subStr = juce::String(snap.currentSixteenth);
        const juce::String posTxt = (snap.countInBeatsRemaining > 0)
            ? ("CNT -" + juce::String(snap.countInBeatsRemaining))
            : (barStr + ":" + beatStr + ":" + subStr);

        g.setColour(snap.countInBeatsRemaining > 0 ? MiMOLookAndFeel::crayonCherry.brighter(0.25f)
                                                   : MiMOLookAndFeel::crayonOchre.brighter(0.22f));
        g.setFont(juce::Font(juce::Font::getDefaultMonospacedFontName(), 11.8f, juce::Font::bold));
        g.drawText(posTxt, static_cast<int>(lay.lcdPos.getX() + 6), static_cast<int>(lay.lcdPos.getY() + 2),
                   static_cast<int>(lay.lcdPos.getWidth() - 12), 15, juce::Justification::centred, false);

        // LED Beat
        const int ledCount = std::min(7, std::max(2, snap.timeSigNum));
        const float dotSize = 4.6f;
        const float totalDotsW = static_cast<float>(ledCount) * dotSize + static_cast<float>(ledCount - 1) * 4.0f;
        float dx = lay.lcdPos.getCentreX() - totalDotsW * 0.5f;
        const float dy = lay.lcdPos.getBottom() - 10.5f;
        for (int b = 1; b <= ledCount; ++b)
        {
            const bool isCur = (b == snap.currentBeat);
            const juce::Colour dotCol = (b == 1) ? MiMOLookAndFeel::crayonOchre : MiMOLookAndFeel::crayonCyan;
            g.setColour(isCur ? dotCol.withAlpha(0.60f + 0.40f * snap.beatGlow) : dotCol.withAlpha(0.18f));
            g.fillEllipse(dx, dy, dotSize, dotSize);
            dx += dotSize + 4.0f;
        }

        // Micro-barra VU Master live sulla base dell'OLED
        const float peak = juce::jlimit(0.0f, 1.0f, comp.audioEngine.getMasterPeak());
        const juce::Rectangle<float> vuTrack(lay.lcdPos.getX() + 6.0f, lay.lcdPos.getBottom() - 4.2f,
                                             lay.lcdPos.getWidth() - 12.0f, 2.2f);
        g.setColour(juce::Colours::white.withAlpha(0.08f));
        g.fillRoundedRectangle(vuTrack, 1.0f);
        if (peak > 0.01f)
        {
            const juce::Colour vuCol = (peak > 0.90f) ? MiMOLookAndFeel::alarmRed
                                     : (peak > 0.68f ? MiMOLookAndFeel::crayonOchre : MiMOLookAndFeel::crayonSage);
            g.setColour(vuCol);
            g.fillRoundedRectangle(vuTrack.withWidth(vuTrack.getWidth() * peak), 1.0f);
        }
    }

    // 3. BPM Capsule + TAP
    drawClusterWell(g, lay.bpmCluster);
    drawControlPill(g, lay.btnBpmMinus, MiMOLookAndFeel::crayonOchre, false, hk == "bpm-", "-", 12.0f);
    {
        g.setColour(juce::Colour(0xFF17130D));
        g.fillRoundedRectangle(lay.lcdBpm, 6.0f);
        g.setColour(comp.transportBpmEditing ? MiMOLookAndFeel::focusRing
                                             : (hk == "bpm" ? MiMOLookAndFeel::crayonOchre : MiMOLookAndFeel::crayonOchre.withAlpha(0.45f)));
        g.drawRoundedRectangle(lay.lcdBpm, 6.0f, comp.transportBpmEditing ? 1.6f : 1.0f);

        const bool blink = comp.transportBpmEditing && ((juce::Time::getMillisecondCounter() / 420) % 2 == 0);
        const juce::String bpmTxt = comp.transportBpmEditing
            ? (comp.transportBpmEditText + (blink ? "|" : ""))
            : juce::String(snap.bpm, (std::abs(snap.bpm - std::round(snap.bpm)) > 0.05f) ? 1 : 0);

        g.setColour(MiMOLookAndFeel::crayonOchre.brighter(0.25f));
        g.setFont(juce::Font(11.5f, juce::Font::bold));
        g.drawText(bpmTxt, static_cast<int>(lay.lcdBpm.getX() + 2), static_cast<int>(lay.lcdBpm.getY() + 1),
                   static_cast<int>(lay.lcdBpm.getWidth() - 4), 19, juce::Justification::centred, false);

        g.setColour(MiMOLookAndFeel::inkMuted.withAlpha(0.75f));
        g.setFont(juce::Font(7.8f, juce::Font::bold));
        g.drawText("BPM", static_cast<int>(lay.lcdBpm.getX()), static_cast<int>(lay.lcdBpm.getBottom() - 11),
                   static_cast<int>(lay.lcdBpm.getWidth()), 10, juce::Justification::centred, false);
    }
    drawControlPill(g, lay.btnBpmPlus, MiMOLookAndFeel::crayonOchre, false, hk == "bpm+", "+", 12.0f);

    const bool tapFlashOn = comp.dockTapFlash > 0.05f;
    drawControlPill(g, lay.btnTap, MiMOLookAndFeel::crayonOchre, tapFlashOn, hk == "tap", "TAP", 9.5f);

    // 4. Armonia: Metrica, Tonalità & Scala Globale
    drawClusterWell(g, lay.harmonyCluster);
    const juce::String meterTxt = juce::String(snap.timeSigNum) + "/" + juce::String(snap.timeSigDen);
    drawControlPill(g, lay.btnMeter, MiMOLookAndFeel::crayonPeach, false, hk == "meter", meterTxt, 10.2f);

    const juce::String keyTxt = mimo::audio::GlobalTransport::getKeyName(snap.projectKeyRoot);
    const juce::String scaleTxt = mimo::audio::GlobalTransport::getScaleName(snap.projectScaleIdx);
    drawControlPill(g, lay.btnKey, MiMOLookAndFeel::crayonLilac, snap.ambientSyncEnabled, hk == "key", keyTxt, 10.5f);
    drawControlPill(g, lay.btnScale, MiMOLookAndFeel::crayonLilac, snap.ambientSyncEnabled, hk == "scale", scaleTxt, 10.0f);

    // 5. Metronomo (Pendolo Animato), Count-in & Aria Condivisa
    drawClusterWell(g, lay.metroCluster);
    drawControlPill(g, lay.btnMetro, MiMOLookAndFeel::crayonCyan, snap.metronomeEnabled, hk == "metro");
    drawMetronomeGlyph(g, lay.btnMetro, snap.metronomeEnabled, snap.currentBeat,
                       snap.metronomeEnabled ? MiMOLookAndFeel::fountainInk : MiMOLookAndFeel::inkMuted);

    const juce::String ciTxt = (snap.countInBars == 0) ? "0B" : (juce::String(snap.countInBars) + "B");
    drawControlPill(g, lay.btnCountIn, MiMOLookAndFeel::crayonCyan, snap.countInBars > 0, hk == "countin", ciTxt, 9.5f);

    drawControlPill(g, lay.btnSync, MiMOLookAndFeel::crayonOchre, snap.ambientSyncEnabled, hk == "sync",
                    snap.ambientSyncEnabled ? "SYNC" : "FREE", 9.8f);
    drawControlPill(g, lay.btnRetro, MiMOLookAndFeel::crayonLilac, false, hk == "retro", "30s", 9.5f);

    // Divisore & Pulsante PANIC rosso allarme ad alto contrasto
    g.setColour(MiMOLookAndFeel::borderSubtle.withAlpha(0.85f));
    g.drawLine(lay.panicDividerX, zone.getY() + 5.0f, lay.panicDividerX, zone.getBottom() - 5.0f, 1.1f);

    {
        const float hoverBoost = (hk == "panic") ? 0.14f : 0.0f;
        const juce::Colour panicBg = MiMOLookAndFeel::alarmRed
            .interpolatedWith(juce::Colours::white, std::min(0.60f, snap.panicFlash * 0.48f + hoverBoost));
        g.setColour(panicBg);
        g.fillRoundedRectangle(lay.btnPanic, 7.5f);
        g.setColour(dark ? juce::Colours::white.withAlpha(0.22f) : MiMOLookAndFeel::fountainInk.withAlpha(0.35f));
        g.drawRoundedRectangle(lay.btnPanic, 7.5f, 1.1f);
        g.setColour(juce::Colours::white);
        g.setFont(juce::Font(9.8f, juce::Font::bold));
        g.drawText("PANIC", lay.btnPanic.toNearestInt(), juce::Justification::centred, false);
    }
}

bool TransportBarComponent::handleMouseDownInRect(MainComponent& comp, const juce::Point<float>& pt, const juce::MouseEvent& e,
                                                  const juce::Rectangle<float>& zone)
{
    if (!zone.contains(pt))
        return false;

    const auto lay = TransportZoneLayout::build(zone);
    comp.sidebarSearchFocused = false;
    auto& tr = comp.audioEngine.getGlobalTransport();

    if (comp.transportBpmEditing && !lay.lcdBpm.contains(pt))
    {
        const float parsed = comp.transportBpmEditText.getFloatValue();
        if (parsed >= 30.0f && parsed <= 300.0f)
            tr.setBpm(parsed);
        comp.transportBpmEditing = false;
    }

    if (lay.btnRew.contains(pt))      { tr.rewindToBar1(); comp.repaint(); return true; }
    if (lay.btnPlay.contains(pt))     { tr.togglePlay(); comp.repaint(); return true; }
    if (lay.btnRec.contains(pt))      { tr.toggleRecord(); comp.repaint(); return true; }
    if (lay.btnLoop.contains(pt))
    {
        if (e.mods.isRightButtonDown()) tr.cycleLoopLength();
        else                            tr.toggleLoop();
        comp.repaint();
        return true;
    }
    if (lay.btnLoopLen.contains(pt))  { tr.cycleLoopLength(); comp.repaint(); return true; }
    if (lay.btnBpmMinus.contains(pt)) { tr.nudgeBpm(e.mods.isShiftDown() ? -0.5f : -1.0f); comp.repaint(); return true; }
    if (lay.btnBpmPlus.contains(pt))  { tr.nudgeBpm(e.mods.isShiftDown() ? 0.5f : 1.0f); comp.repaint(); return true; }
    if (lay.lcdBpm.contains(pt))
    {
        if (e.getNumberOfClicks() >= 2)
        {
            comp.transportBpmEditing = true;
            comp.transportBpmEditText = juce::String(juce::roundToInt(tr.getBpm()));
            comp.repaint();
            return true;
        }
        comp.transportBpmDragging = true;
        comp.transportBpmDragStartY = pt.y;
        comp.transportBpmDragStartVal = tr.getBpm();
        comp.repaint();
        return true;
    }
    if (lay.btnTap.contains(pt))     { tr.tapTempo(); comp.dockTapFlash = 1.0f; comp.repaint(); return true; }
    if (lay.btnMeter.contains(pt))   { tr.cycleTimeSignature(); comp.repaint(); return true; }
    if (lay.btnKey.contains(pt))     { tr.cycleKeyRoot(e.mods.isRightButtonDown() ? -1 : 1); comp.repaint(); return true; }
    if (lay.btnScale.contains(pt))   { tr.cycleScale(e.mods.isRightButtonDown() ? -1 : 1); comp.repaint(); return true; }
    if (lay.btnMetro.contains(pt))   { tr.toggleMetronome(); comp.repaint(); return true; }
    if (lay.btnCountIn.contains(pt)) { tr.cycleCountInBars(); comp.repaint(); return true; }
    if (lay.btnSync.contains(pt))    { tr.toggleAmbientSync(); comp.repaint(); return true; }
    if (lay.btnRetro.contains(pt))
    {
        juce::PopupMenu menu;
        menu.addItem(1, "Cattura MIDI (ultimi 30s) -> Piano Roll");
        menu.addItem(2, "Cattura Audio (ultimi 30s) -> Vocal & Audio Track");
        menu.showMenuAsync(juce::PopupMenu::Options(), [&comp](int res)
        {
            if (res == 1)
            {
                const auto evs = comp.audioEngine.extractRecentRetroMidi(30.0);
                juce::String targetId;
                for (const auto& n : comp.nodes)
                    if (n.id.startsWithIgnoreCase("util-piano-roll")) { targetId = n.id; break; }
                if (targetId.isEmpty())
                {
                    CatalogItem item;
                    item.id = "util-piano-roll";
                    item.name = "Piano Roll Studio";
                    item.category = "Sequencer & Ritmo";
                    item.colour = MiMOLookAndFeel::crayonOchre;
                    auto newNode = comp.createInstrumentNodeFromCatalog(item, { 120.0f, 120.0f }, comp.fxCounter++);
                    targetId = newNode.id;
                    comp.nodes.push_back(std::move(newNode));
                    comp.syncAudioRoutes();
                }
                for (const auto& gn : comp.audioEngine.getGraphNodesSnapshot())
                {
                    if (gn->id == targetId)
                    {
                        if (auto* pr = dynamic_cast<dsp::PianoRollNode*>(gn->processor.get()))
                        {
                            const int steps = juce::jlimit(1, 32, pr->getSteps());
                            const double sr = std::max(8000.0, comp.audioEngine.getAudioStudioStatus().sampleRate);
                            const double curBpm = std::max(30.0f, comp.audioEngine.getGlobalTransport().getBpm());
                            const double stepSamples = sr * (60.0 / curBpm) * 0.25;
                            uint64_t t0 = 0;
                            for (const auto& ev : evs)
                            {
                                if (!ev.isNoteOn) continue;
                                if (t0 == 0) t0 = ev.samplePos;
                                const int s = static_cast<int>((ev.samplePos - t0) / std::max(64.0, stepSamples)) % steps;
                                int p36 = ev.midiNote - (24 + pr->getOctaveOffset() * 12);
                                while (p36 < 0) p36 += 12;
                                while (p36 >= dsp::PianoRollNode::kNumPitches) p36 -= 12;
                                pr->setPolyNoteActive(p36, s, true);
                                pr->setPolyNoteVelocity(p36, s, ev.velocity);
                            }
                            comp.pianoRollDrawerNodeId = targetId;
                        }
                        break;
                    }
                }
                comp.repaint();
            }
            else if (res == 2)
            {
                std::vector<float> bufL, bufR;
                comp.audioEngine.extractRecentRetroAudio(bufL, bufR, 16.0);
                juce::String targetId;
                for (const auto& n : comp.nodes)
                    if (n.id.startsWithIgnoreCase("inst-vocal-track")) { targetId = n.id; break; }
                if (targetId.isEmpty())
                {
                    CatalogItem item;
                    item.id = "inst-vocal-track";
                    item.name = "Vocal & Audio Track";
                    item.category = "Sampler & Audio";
                    item.colour = MiMOLookAndFeel::familyInstrument;
                    auto newNode = comp.createInstrumentNodeFromCatalog(item, { 120.0f, 120.0f }, comp.fxCounter++);
                    targetId = newNode.id;
                    comp.nodes.push_back(std::move(newNode));
                    comp.syncAudioRoutes();
                }
                for (const auto& gn : comp.audioEngine.getGraphNodesSnapshot())
                {
                    if (gn->id == targetId)
                    {
                        if (auto* vt = dynamic_cast<dsp::VocalAudioTrackNode*>(gn->processor.get()))
                            vt->loadFromRetroBuffer(bufL.data(), bufR.data(), static_cast<int>(bufL.size()));
                        break;
                    }
                }
                comp.repaint();
            }
        });
        return true;
    }
    if (lay.btnPanic.contains(pt))   { comp.audioEngine.triggerPanic(); comp.repaint(); return true; }

    return true;
}

bool TransportBarComponent::handleMouseMoveInRect(MainComponent& comp, const juce::Point<float>& pt,
                                                  const juce::Rectangle<float>& zone)
{
    if (!zone.contains(pt))
        return false;

    const auto lay = TransportZoneLayout::build(zone);
    auto setHit = [&](const char* key, const char* tip, const juce::Rectangle<float>& r) -> bool
    {
        comp.dockHoveredKey = key;
        comp.dockHoveredTip = tip;
        comp.dockHoveredRect = r;
        return true;
    };

    if (lay.btnRew.contains(pt))      return setHit("rew",     "Riporta a Battuta 1 (Home)", lay.btnRew);
    if (lay.btnPlay.contains(pt))     return setHit("play",    "Play / Pausa (Spazio)", lay.btnPlay);
    if (lay.btnRec.contains(pt))      return setHit("rec",     "Arma Registrazione (R)", lay.btnRec);
    if (lay.btnLoop.contains(pt))     return setHit("loop",    "Loop A-B (click dx: lunghezza)", lay.btnLoop);
    if (lay.btnLoopLen.contains(pt))  return setHit("looplen", "Lunghezza Loop (4 / 8 / 16 battute)", lay.btnLoopLen);
    if (lay.lcdPos.contains(pt))      return setHit("pos",     "Posizione Battuta:Beat:16o + VU Master", lay.lcdPos);
    if (lay.btnBpmMinus.contains(pt)) return setHit("bpm-",    "Diminuisci BPM (Shift: -0.5)", lay.btnBpmMinus);
    if (lay.lcdBpm.contains(pt))      return setHit("bpm",     "BPM: trascina su/giu o doppio click", lay.lcdBpm);
    if (lay.btnBpmPlus.contains(pt))  return setHit("bpm+",    "Aumenta BPM (Shift: +0.5)", lay.btnBpmPlus);
    if (lay.btnTap.contains(pt))      return setHit("tap",     "Tap Tempo", lay.btnTap);
    if (lay.btnMeter.contains(pt))    return setHit("meter",   "Metrica del brano (4/4, 3/4, 6/8, 5/4, 7/8)", lay.btnMeter);
    if (lay.btnKey.contains(pt))      return setHit("key",     "Tonalita progetto (click dx: indietro)", lay.btnKey);
    if (lay.btnScale.contains(pt))    return setHit("scale",   "Scala progetto (click dx: indietro)", lay.btnScale);
    if (lay.btnMetro.contains(pt))    return setHit("metro",   "Metronomo udibile (C)", lay.btnMetro);
    if (lay.btnCountIn.contains(pt))  return setHit("countin", "Pre-conteggio Count-in (0 / 1 / 2 battute)", lay.btnCountIn);
    if (lay.btnSync.contains(pt))     return setHit("sync",    "Aria Condivisa: sincronizza BPM e Scala", lay.btnSync);
    if (lay.btnRetro.contains(pt))    return setHit("retro",   "Cattura Retrospettiva 30s (MIDI / Audio)", lay.btnRetro);
    if (lay.btnPanic.contains(pt))    return setHit("panic",   "PANIC: spegni note e svuota code audio", lay.btnPanic);

    return false;
}

bool TransportBarComponent::handleMouseDrag(MainComponent& comp, const juce::Point<float>& pt, const juce::MouseEvent& e)
{
    if (!comp.transportBpmDragging)
        return false;

    const float deltaY = comp.transportBpmDragStartY - pt.y;
    if (std::abs(deltaY) > 3.0f)
        comp.transportBpmEditing = false;

    const float scale = e.mods.isShiftDown() ? 0.10f : 0.45f;
    const float nextBpm = juce::jlimit(30.0f, 300.0f, comp.transportBpmDragStartVal + deltaY * scale);
    comp.audioEngine.getGlobalTransport().setBpm(e.mods.isShiftDown() ? (std::round(nextBpm * 10.0f) * 0.1f) : std::round(nextBpm));
    comp.repaint();
    return true;
}

bool TransportBarComponent::handleMouseUp(MainComponent& comp)
{
    if (!comp.transportBpmDragging)
        return false;

    const bool wasClick = (std::abs(comp.currentMousePos.y - comp.transportBpmDragStartY) < 2.5f);
    comp.transportBpmDragging = false;
    if (wasClick && !comp.transportBpmEditing)
    {
        comp.transportBpmEditing = true;
        comp.transportBpmEditText.clear();
        comp.repaint();
    }
    return true;
}

bool TransportBarComponent::handleKeyPressed(MainComponent& comp, const juce::KeyPress& key)
{
    auto& tr = comp.audioEngine.getGlobalTransport();

    if (comp.transportBpmEditing)
    {
        if (key == juce::KeyPress::returnKey)
        {
            const float parsed = comp.transportBpmEditText.getFloatValue();
            if (parsed >= 30.0f && parsed <= 300.0f)
                tr.setBpm(parsed);
            comp.transportBpmEditing = false;
            comp.repaint();
            return true;
        }
        if (key == juce::KeyPress::escapeKey)
        {
            comp.transportBpmEditing = false;
            comp.repaint();
            return true;
        }
        if (key == juce::KeyPress::backspaceKey)
        {
            if (comp.transportBpmEditText.isNotEmpty())
                comp.transportBpmEditText = comp.transportBpmEditText.dropLastCharacters(1);
            comp.repaint();
            return true;
        }
        const juce::juce_wchar ch = key.getTextCharacter();
        if ((ch >= '0' && ch <= '9') || (ch == '.' && !comp.transportBpmEditText.containsChar('.')))
        {
            if (comp.transportBpmEditText.length() < 5)
                comp.transportBpmEditText += juce::String::charToString(ch);
            comp.repaint();
            return true;
        }
        return true;
    }

    if (comp.activeTab != ActiveTab::Studio)
        return false;

    // Non rubare tasti mentre l'utente scrive in search, nodi o gruppi
    if (comp.sidebarSearchFocused || comp.isEditingAnyText())
        return false;

    if (key == juce::KeyPress::spaceKey)
    {
        tr.togglePlay();
        comp.repaint();
        return true;
    }
    if (key == juce::KeyPress::homeKey)
    {
        tr.rewindToBar1();
        comp.repaint();
        return true;
    }
    if (!key.getModifiers().isAnyModifierKeyDown())
    {
        const juce::juce_wchar c = juce::CharacterFunctions::toLowerCase(key.getTextCharacter());
        if (c == 'r')
        {
            tr.toggleRecord();
            comp.repaint();
            return true;
        }
        if (c == 'c')
        {
            tr.toggleMetronome();
            comp.repaint();
            return true;
        }
    }

    return false;
}

} // namespace mimo
