#include "TimelineMixerDrawer.h"
#include "TimelineView.h"
#include "MainComponent.h"
#include "MiMOLookAndFeel.h"
#include "StudioUiPrimitives.h"
#include <algorithm>
#include <cmath>

namespace mimo
{

namespace
{
struct StripRects
{
    int trackIdx = -1;
    juce::Rectangle<float> box, fader, pan, vu, btnR, btnM, btnS;
};

struct MixerLayout
{
    juce::Rectangle<float> stripsViewport;
    juce::Rectangle<float> masterBox, masterFader, masterVu, btnMono, btnLim;
    juce::String masterMixerNodeId;
    std::vector<StripRects> strips;

    static MixerLayout build(const std::vector<CanvasNode>& nodes,
                             const std::vector<mimo::data::TimelineTrack>& tracks,
                             const juce::Rectangle<float>& r, float scrollX)
    {
        MixerLayout m;
        if (r.isEmpty()) return m;

        const float masterW = 96.0f;
        m.masterBox = { r.getRight() - masterW - 8.0f, r.getY() + 6.0f, masterW, r.getHeight() - 12.0f };
        m.masterFader = { m.masterBox.getX() + 18.0f, m.masterBox.getY() + 30.0f, 24.0f, std::max(28.0f, m.masterBox.getHeight() - 84.0f) };
        m.masterVu    = { m.masterFader.getRight() + 10.0f, m.masterFader.getY(), 10.0f, m.masterFader.getHeight() };
        const float mbY = m.masterBox.getBottom() - 22.0f;
        m.btnMono = { m.masterBox.getX() + 6.0f,  mbY, 41.0f, 16.0f };
        m.btnLim  = { m.masterBox.getX() + 50.0f, mbY, 40.0f, 16.0f };

        for (const auto& n : nodes)
            if (n.type == NodeType::SongMixer) { m.masterMixerNodeId = n.id; break; }

        m.stripsViewport = { r.getX() + 8.0f, r.getY() + 6.0f,
                             std::max(80.0f, m.masterBox.getX() - (r.getX() + 16.0f)), r.getHeight() - 12.0f };

        const float stripW = 86.0f;
        float x = m.stripsViewport.getX() - scrollX;
        for (int i = 0; i < static_cast<int>(tracks.size()); ++i)
        {
            const auto& trk = tracks[static_cast<size_t>(i)];
            if (trk.disconnectedFromMixer) continue;

            StripRects sr;
            sr.trackIdx = i;
            sr.box = { x, m.stripsViewport.getY(), stripW, m.stripsViewport.getHeight() };
            const float fTop = sr.box.getY() + 38.0f;
            const float fH = std::max(30.0f, sr.box.getHeight() - 106.0f);
            sr.fader = { sr.box.getX() + 14.0f, fTop, 22.0f, fH };
            sr.vu    = { sr.fader.getRight() + 8.0f, fTop, 9.0f, fH };
            sr.pan   = { sr.box.getX() + 8.0f, sr.fader.getBottom() + 19.0f, stripW - 16.0f, 13.0f };
            const float by = sr.box.getBottom() - 24.0f;
            sr.btnR  = { sr.box.getX() + 6.0f,  by, 23.0f, 18.0f };
            sr.btnM  = { sr.box.getX() + 31.0f, by, 23.0f, 18.0f };
            sr.btnS  = { sr.box.getX() + 56.0f, by, 23.0f, 18.0f };
            m.strips.push_back(sr);
            x += stripW + 6.0f;
        }
        return m;
    }
};

juce::String fmtDb(float gain)
{
    if (gain <= 0.002f) return "-inf";
    const float db = 20.0f * std::log10(gain);
    return (db >= 0.0f ? "+" : "") + juce::String(db, 1);
}
} // namespace

void TimelineMixerDrawer::paint(juce::Graphics& g, const MainComponent& comp, const TimelineLayout& lay, const TimelineUiState& st)
{
    const auto& r = lay.detailRect;
    if (r.isEmpty()) return;

    ui::drawStudioPanel(g, r, 10.0f, MiMOLookAndFeel::familyMix, 0.04f);
    const auto ml = MixerLayout::build(comp.nodes, comp.timeline.tracks, r, scrollX);

    auto drawMiniBtn = [&](const juce::Rectangle<float>& br, const char* txt, bool on, juce::Colour col)
    {
        g.setColour(on ? col : MiMOLookAndFeel::paperBg.withAlpha(0.84f));
        g.fillRoundedRectangle(br, 4.0f);
        g.setColour(on ? col.darker(0.2f) : MiMOLookAndFeel::borderSubtle);
        g.drawRoundedRectangle(br, 4.0f, 0.9f);
        g.setColour(on ? ui::contrastTextOn(col) : MiMOLookAndFeel::fountainInk.withAlpha(0.84f));
        g.setFont(juce::Font(9.4f, juce::Font::bold));
        g.drawText(txt, br.toNearestInt(), juce::Justification::centred);
    };

    {
        juce::Graphics::ScopedSaveState gs(g);
        g.reduceClipRegion(ml.stripsViewport.toNearestInt());

        if (ml.strips.empty())
        {
            g.setColour(MiMOLookAndFeel::inkMuted);
            g.setFont(juce::Font(11.0f, juce::Font::plain));
            g.drawText("Collega i moduli al SongMixer in STUDIO per gestire i canali qui.",
                       ml.stripsViewport.toNearestInt(), juce::Justification::centred, true);
        }

        for (const auto& sr : ml.strips)
        {
            const auto& trk = comp.timeline.tracks[static_cast<size_t>(sr.trackIdx)];
            const bool isSel = (st.selectedTrackId == trk.id);

            g.setColour(isSel ? trk.colour.withAlpha(0.14f) : MiMOLookAndFeel::paperCard.withAlpha(0.86f));
            g.fillRoundedRectangle(sr.box, 8.0f);
            g.setColour(isSel ? trk.colour : MiMOLookAndFeel::borderSubtle.withAlpha(0.75f));
            g.drawRoundedRectangle(sr.box, 8.0f, isSel ? 1.4f : 0.9f);

            g.setColour(trk.colour);
            g.fillRoundedRectangle(sr.box.getX() + 6.0f, sr.box.getY() + 4.0f, sr.box.getWidth() - 12.0f, 3.5f, 1.5f);

            const juce::String chTxt = (trk.mixerChannelIndex >= 0) ? ("CH " + juce::String(trk.mixerChannelIndex + 1)) : "TRK";
            g.setColour(MiMOLookAndFeel::inkMuted);
            g.setFont(juce::Font(9.4f, juce::Font::bold));
            g.drawText(chTxt, static_cast<int>(sr.box.getX() + 5.0f), static_cast<int>(sr.box.getY() + 8.0f),
                       static_cast<int>(sr.box.getWidth() - 10.0f), 12, juce::Justification::centred);

            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(10.0f, juce::Font::bold));
            g.drawText(trk.name, static_cast<int>(sr.box.getX() + 5.0f), static_cast<int>(sr.box.getY() + 20.0f),
                       static_cast<int>(sr.box.getWidth() - 10.0f), 14, juce::Justification::centred, true);

            // Vertical Fader + dedicated dB readout beneath
            g.setColour(MiMOLookAndFeel::paperBg);
            g.fillRoundedRectangle(sr.fader, 4.0f);
            const float normVol = juce::jlimit(0.0f, 1.0f, trk.volume / 1.5f);
            const float fillH = sr.fader.getHeight() * normVol;
            g.setColour(trk.colour.withAlpha(0.75f));
            g.fillRoundedRectangle(sr.fader.getX(), sr.fader.getBottom() - fillH, sr.fader.getWidth(), fillH, 4.0f);
            g.setColour(MiMOLookAndFeel::borderSubtle);
            g.drawRoundedRectangle(sr.fader, 4.0f, 0.8f);
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(9.4f, juce::Font::bold));
            g.drawText(fmtDb(trk.volume),
                       static_cast<int>(sr.box.getX() + 4.0f), static_cast<int>(sr.fader.getBottom() + 2.0f),
                       static_cast<int>(sr.box.getWidth() - 8.0f), 15, juce::Justification::centred);

            // VU Meter
            float pk = 0.0f;
            for (const auto& sn : comp.nodes)
                if (sn.id == trk.nodeId) { pk = (sn.isBypassed || trk.mute) ? 0.0f : juce::jlimit(0.0f, 1.0f, sn.peakLevel); break; }
            g.setColour(MiMOLookAndFeel::paperBg);
            g.fillRoundedRectangle(sr.vu, 3.0f);
            if (pk > 0.01f)
            {
                const float vh = sr.vu.getHeight() * pk;
                g.setColour(pk > 0.88f ? MiMOLookAndFeel::alarmRed : MiMOLookAndFeel::crayonSage);
                g.fillRoundedRectangle(sr.vu.getX(), sr.vu.getBottom() - vh, sr.vu.getWidth(), vh, 2.5f);
            }

            // Pan Bar
            g.setColour(MiMOLookAndFeel::paperBg);
            g.fillRoundedRectangle(sr.pan, 3.5f);
            const float cx = sr.pan.getCentreX();
            const float px = sr.pan.getX() + (trk.pan * 0.5f + 0.5f) * sr.pan.getWidth();
            g.setColour(MiMOLookAndFeel::crayonCyan.withAlpha(0.75f));
            g.fillRect(std::min(cx, px), sr.pan.getY() + 2.0f, std::max(2.0f, std::abs(px - cx)), sr.pan.getHeight() - 4.0f);
            g.setColour(MiMOLookAndFeel::borderSubtle);
            g.drawRoundedRectangle(sr.pan, 3.5f, 0.7f);

            drawMiniBtn(sr.btnR, "R", trk.recordArmed, MiMOLookAndFeel::crayonCherry);
            drawMiniBtn(sr.btnM, "M", trk.mute, MiMOLookAndFeel::crayonOchre);
            drawMiniBtn(sr.btnS, "S", trk.solo, MiMOLookAndFeel::crayonSage);
        }
    }

    // Master Strip del SongMixer
    g.setColour(MiMOLookAndFeel::familyMix.withAlpha(0.10f));
    g.fillRoundedRectangle(ml.masterBox, 8.0f);
    g.setColour(MiMOLookAndFeel::familyMix.withAlpha(0.75f));
    g.drawRoundedRectangle(ml.masterBox, 8.0f, 1.2f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(10.2f, juce::Font::bold));
    g.drawText("MASTER", static_cast<int>(ml.masterBox.getX() + 4.0f), static_cast<int>(ml.masterBox.getY() + 8.0f),
               static_cast<int>(ml.masterBox.getWidth() - 8.0f), 16, juce::Justification::centred);

    float mVol = comp.appMasterVolume.load();
    float mPk = comp.audioEngine.getMasterPeak();
    for (const auto& n : comp.nodes)
    {
        if (n.id == ml.masterMixerNodeId && !n.directParams.empty())
        {
            mVol = n.directParams[0].value;
            mPk = std::max(mPk, n.peakLevel);
            break;
        }
    }

    g.setColour(MiMOLookAndFeel::paperBg);
    g.fillRoundedRectangle(ml.masterFader, 4.0f);
    const float mh = ml.masterFader.getHeight() * juce::jlimit(0.0f, 1.0f, mVol / 1.5f);
    g.setColour(MiMOLookAndFeel::familyMix.withAlpha(0.75f));
    g.fillRoundedRectangle(ml.masterFader.getX(), ml.masterFader.getBottom() - mh, ml.masterFader.getWidth(), mh, 4.0f);
    g.setColour(MiMOLookAndFeel::borderSubtle);
    g.drawRoundedRectangle(ml.masterFader, 4.0f, 0.9f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(9.5f, juce::Font::bold));
    g.drawText(fmtDb(mVol), ml.masterBox.withTop(ml.masterFader.getBottom() + 3.0f).toNearestInt(), juce::Justification::centredTop);

    g.setColour(MiMOLookAndFeel::paperBg);
    g.fillRoundedRectangle(ml.masterVu, 3.0f);
    if (mPk > 0.01f)
    {
        const float vh = ml.masterVu.getHeight() * juce::jlimit(0.0f, 1.0f, mPk);
        g.setColour(mPk > 0.88f ? MiMOLookAndFeel::alarmRed : MiMOLookAndFeel::crayonSage);
        g.fillRoundedRectangle(ml.masterVu.getX(), ml.masterVu.getBottom() - vh, ml.masterVu.getWidth(), vh, 2.5f);
    }

    const bool monoOn = comp.audioEngine.isMasterMonoCheck();
    const bool limOn  = comp.audioEngine.isMasterLimiterEnabled();
    const bool limGr  = (comp.audioEngine.getMasterLimiterGrDb() > 0.3f);
    drawMiniBtn(ml.btnMono, "MONO", monoOn, MiMOLookAndFeel::crayonOchre);
    drawMiniBtn(ml.btnLim,  "LIM",  limOn,  limGr ? MiMOLookAndFeel::crayonCherry : MiMOLookAndFeel::crayonSage);
}

bool TimelineMixerDrawer::handleMouseDown(MainComponent& comp, const TimelineLayout& lay, TimelineUiState& st,
                                          const juce::Point<float>& pt, const juce::MouseEvent&)
{
    if (!lay.detailRect.contains(pt))
        return false;

    const auto ml = MixerLayout::build(comp.nodes, comp.timeline.tracks, lay.detailRect, scrollX);
    if (ml.btnMono.contains(pt))
    {
        comp.audioEngine.setMasterMonoCheck(!comp.audioEngine.isMasterMonoCheck());
        comp.repaint();
        return true;
    }
    if (ml.btnLim.contains(pt))
    {
        comp.audioEngine.setMasterLimiterEnabled(!comp.audioEngine.isMasterLimiterEnabled());
        comp.repaint();
        return true;
    }
    if (ml.masterFader.expanded(4.0f, 2.0f).contains(pt))
    {
        const float rel = juce::jlimit(0.0f, 1.0f, (ml.masterFader.getBottom() - pt.y) / std::max(1.0f, ml.masterFader.getHeight()));
        const float val = rel * 1.5f;
        dragKind = 3;
        dragMixerNodeId = ml.masterMixerNodeId;
        if (dragMixerNodeId.isNotEmpty())
        {
            for (auto& n : comp.nodes)
            {
                if (n.id == dragMixerNodeId && !n.directParams.empty())
                {
                    n.directParams[0].value = val;
                    comp.audioEngine.setModulation(n.id, "master", n.directParams[0].getNormalized());
                    break;
                }
            }
        }
        else
        {
            comp.appMasterVolume.store(val);
        }
        comp.markProjectDirty(); comp.repaint();
        return true;
    }

    if (ml.stripsViewport.contains(pt))
    {
        for (const auto& sr : ml.strips)
        {
            if (!sr.box.contains(pt)) continue;
            auto& trk = comp.timeline.tracks[static_cast<size_t>(sr.trackIdx)];
            st.selectedTrackId = trk.id;
            comp.selectedNodeId = trk.nodeId;

            if (sr.btnR.contains(pt)) { TimelineView::pushUndoState(comp); trk.recordArmed = !trk.recordArmed; comp.markProjectDirty(); comp.repaint(); return true; }
            if (sr.btnM.contains(pt)) { TimelineView::pushUndoState(comp); trk.mute = !trk.mute; comp.pushTrackMixToSongMixer(trk); comp.markProjectDirty(); comp.repaint(); return true; }
            if (sr.btnS.contains(pt)) { TimelineView::pushUndoState(comp); trk.solo = !trk.solo; comp.pushTrackMixToSongMixer(trk); comp.markProjectDirty(); comp.repaint(); return true; }
            if (sr.fader.expanded(4.0f, 2.0f).contains(pt))
            {
                TimelineView::pushUndoState(comp);
                const float rel = juce::jlimit(0.0f, 1.0f, (sr.fader.getBottom() - pt.y) / std::max(1.0f, sr.fader.getHeight()));
                trk.volume = rel * 1.5f;
                comp.pushTrackMixToSongMixer(trk);
                dragTrackIdx = sr.trackIdx;
                dragKind = 1;
                comp.markProjectDirty(); comp.repaint(); return true;
            }
            if (sr.pan.expanded(2.0f, 3.0f).contains(pt))
            {
                TimelineView::pushUndoState(comp);
                const float rel = juce::jlimit(0.0f, 1.0f, (pt.x - sr.pan.getX()) / std::max(1.0f, sr.pan.getWidth()));
                trk.pan = rel * 2.0f - 1.0f;
                if (std::abs(trk.pan) < 0.05f) trk.pan = 0.0f;
                comp.pushTrackMixToSongMixer(trk);
                dragTrackIdx = sr.trackIdx;
                dragKind = 2;
                comp.markProjectDirty(); comp.repaint(); return true;
            }
            comp.repaint();
            return true;
        }
    }
    return true;
}

bool TimelineMixerDrawer::handleMouseDrag(MainComponent& comp, const TimelineLayout& lay, TimelineUiState&, const juce::Point<float>& pt)
{
    if (dragKind == 0) return false;
    const auto ml = MixerLayout::build(comp.nodes, comp.timeline.tracks, lay.detailRect, scrollX);

    if (dragKind == 3)
    {
        const float rel = juce::jlimit(0.0f, 1.0f, (ml.masterFader.getBottom() - pt.y) / std::max(1.0f, ml.masterFader.getHeight()));
        const float val = rel * 1.5f;
        if (dragMixerNodeId.isNotEmpty())
        {
            for (auto& n : comp.nodes)
            {
                if (n.id == dragMixerNodeId && !n.directParams.empty())
                {
                    n.directParams[0].value = val;
                    comp.audioEngine.setModulation(n.id, "master", n.directParams[0].getNormalized());
                    break;
                }
            }
        }
        else
        {
            comp.appMasterVolume.store(val);
        }
        comp.markProjectDirty(); comp.repaint();
        return true;
    }

    if (dragTrackIdx >= 0 && dragTrackIdx < static_cast<int>(comp.timeline.tracks.size()))
    {
        for (const auto& sr : ml.strips)
        {
            if (sr.trackIdx != dragTrackIdx) continue;
            auto& trk = comp.timeline.tracks[static_cast<size_t>(dragTrackIdx)];
            if (dragKind == 1)
            {
                const float rel = juce::jlimit(0.0f, 1.0f, (sr.fader.getBottom() - pt.y) / std::max(1.0f, sr.fader.getHeight()));
                trk.volume = rel * 1.5f;
                comp.pushTrackMixToSongMixer(trk);
            }
            else if (dragKind == 2)
            {
                const float rel = juce::jlimit(0.0f, 1.0f, (pt.x - sr.pan.getX()) / std::max(1.0f, sr.pan.getWidth()));
                trk.pan = rel * 2.0f - 1.0f;
                if (std::abs(trk.pan) < 0.05f) trk.pan = 0.0f;
                comp.pushTrackMixToSongMixer(trk);
            }
            comp.markProjectDirty(); comp.repaint();
            break;
        }
    }
    return true;
}

bool TimelineMixerDrawer::handleMouseUp(MainComponent&)
{
    if (dragKind == 0) return false;
    dragKind = 0;
    dragTrackIdx = -1;
    return true;
}

bool TimelineMixerDrawer::handleMouseWheel(MainComponent& comp, const TimelineLayout& lay, TimelineUiState&,
                                           const juce::Point<float>& pt, const juce::MouseWheelDetails& wheel)
{
    if (!lay.detailRect.contains(pt)) return false;
    const float maxScroll = std::max(0.0f, static_cast<float>(comp.timeline.tracks.size()) * 92.0f - lay.detailRect.getWidth() + 130.0f);
    scrollX = juce::jlimit(0.0f, maxScroll, scrollX - (std::abs(wheel.deltaX) > 0.01f ? wheel.deltaX : wheel.deltaY) * 60.0f);
    comp.repaint();
    return true;
}

} // namespace mimo
