#include "StudioGhostOverlay.h"
#include "MainComponent.h"
#include "ProjectBarHud.h"
#include "MiMOLookAndFeel.h"
#include "StudioUiPrimitives.h"
#include "TrackCardGroupUi.h"
#include <algorithm>
#include <cmath>

namespace mimo
{

namespace
{
struct GhostBarLayout
{
    juce::Rectangle<float> barRect;
    juce::Rectangle<float> badgeRect;
    juce::Rectangle<float> scrubRect;
    juce::Rectangle<float> restoreBtnRect;
    double maxBeats = 32.0;

    static GhostBarLayout build(const MainComponent& comp, const mimo::data::TimelineProject& tl)
    {
        GhostBarLayout l;
        l.barRect = StudioGhostOverlay::getBarBounds(comp);
        l.maxBeats = std::max(16.0, tl.getMaxBeatLength());

        float rx = l.barRect.getRight() - 8.0f;
        if (tl.hasAnyOverride())
        {
            l.restoreBtnRect = { rx - 112.0f, l.barRect.getY() + 6.0f, 112.0f, 26.0f };
            rx -= 118.0f;
        }

        l.badgeRect = { l.barRect.getX() + 8.0f, l.barRect.getY() + 7.0f, 76.0f, 24.0f };
        const float sx = l.badgeRect.getRight() + 8.0f;
        l.scrubRect = { sx, l.barRect.getY() + 6.0f, std::max(60.0f, rx - sx), 26.0f };
        return l;
    }
};
} // namespace

juce::Rectangle<float> StudioGhostOverlay::getBarBounds(const MainComponent& comp) noexcept
{
    const auto projPill = ProjectBarHud::getPillBounds(comp);
    const float w = static_cast<float>(comp.getWidth());
    const float rightLimit = comp.sidebarOpen ? (w - 322.0f) : (w - 58.0f);
    const float leftStart = projPill.getRight() + 14.0f;
    const float availInline = rightLimit - leftStart;

    if (availInline >= 320.0f)
        return { leftStart, 12.0f, std::min(580.0f, availInline), 38.0f };

    const float fullW = std::min(560.0f, rightLimit - 16.0f);
    return { 16.0f, projPill.getBottom() + 8.0f, std::max(240.0f, fullW), 38.0f };
}

void StudioGhostOverlay::paintHudBar(juce::Graphics& g, MainComponent& comp)
{
    if (comp.activeTab != ActiveTab::Studio)
        return;

    const auto trSnap = comp.audioEngine.getGlobalTransport().getSnapshot();
    const bool isRecOrCountIn = (trSnap.recording || trSnap.countInBeatsRemaining > 0);
    if (!comp.timeline.ghostHandsEnabled && !isRecOrCountIn)
        return;

    const auto lay = GhostBarLayout::build(comp, comp.timeline);
    const double curBeat = comp.audioEngine.getGlobalTransport().getContinuousBeatPos();

    if (!comp.timeline.ghostHandsEnabled && isRecOrCountIn)
    {
        const juce::Colour recCol = MiMOLookAndFeel::crayonCherry;
        ui::drawStudioPanel(g, lay.barRect, 11.0f, recCol, 0.12f, recCol.withAlpha(0.75f), 1.5f, 0.90f);

        const juce::Rectangle<float> recBadge(lay.barRect.getX() + 8.0f, lay.barRect.getY() + 7.0f, 94.0f, 24.0f);
        g.setColour(recCol);
        g.fillRoundedRectangle(recBadge, 6.0f);
        g.setColour(juce::Colours::white);
        g.setFont(juce::Font(10.5f, juce::Font::bold));
        const juce::String badgeTxt = (trSnap.countInBeatsRemaining > 0)
                                          ? ("COUNT-IN: " + juce::String(trSnap.countInBeatsRemaining))
                                          : ("● REC b" + juce::String(trSnap.currentBar) + "." + juce::String(trSnap.currentBeat));
        g.drawText(badgeTxt, recBadge.toNearestInt(), juce::Justification::centred, false);

        juce::String armedSummary;
        int armedCount = 0;
        for (const auto& t : comp.timeline.tracks)
        {
            if (t.recordArmed && !t.disconnectedFromMixer)
            {
                if (armedCount > 0) armedSummary += ", ";
                armedSummary += t.name;
                ++armedCount;
            }
        }
        const juce::String infoTxt = (armedCount > 0)
                                         ? ("Solo-REC: " + armedSummary)
                                         : "Registrazione su Timeline dal cursore";

        const juce::Rectangle<float> openTlBtn(lay.barRect.getRight() - 122.0f, lay.barRect.getY() + 6.0f, 114.0f, 26.0f);
        const juce::Rectangle<float> infoRect(recBadge.getRight() + 10.0f, lay.barRect.getY() + 6.0f,
                                              std::max(40.0f, openTlBtn.getX() - recBadge.getRight() - 16.0f), 26.0f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(10.8f, juce::Font::bold));
        g.drawText(infoTxt, infoRect.toNearestInt(), juce::Justification::centredLeft, true);

        g.setColour(MiMOLookAndFeel::crayonCyan.withAlpha(0.24f));
        g.fillRoundedRectangle(openTlBtn, 6.5f);
        g.setColour(MiMOLookAndFeel::crayonCyan);
        g.drawRoundedRectangle(openTlBtn, 6.5f, 1.2f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(10.2f, juce::Font::bold));
        g.drawText("Apri TIMELINE ->", openTlBtn.toNearestInt(), juce::Justification::centred, false);
        return;
    }

    const bool hasOv = comp.timeline.hasAnyOverride();
    const bool isRec = trSnap.recording && trSnap.playing;

    const juce::Colour stateCol = isRec ? MiMOLookAndFeel::crayonCherry
                                        : (hasOv ? MiMOLookAndFeel::crayonOchre : MiMOLookAndFeel::crayonCyan);
    const juce::String stateTxt = isRec ? "WRITE" : (hasOv ? "OVERRIDE" : "GHOST");

    ui::drawStudioPanel(g, lay.barRect, 11.0f, stateCol, 0.08f, stateCol.withAlpha(0.55f), 1.3f, 0.85f);

    // Status badge (GHOST / OVERRIDE / WRITE)
    g.setColour(stateCol.withAlpha(0.24f));
    g.fillRoundedRectangle(lay.badgeRect, 6.0f);
    g.setColour(stateCol);
    g.drawRoundedRectangle(lay.badgeRect, 6.0f, 1.1f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(10.5f, juce::Font::bold));
    g.drawText(stateTxt, lay.badgeRect.toNearestInt(), juce::Justification::centred, false);

    // Scrubber track + Sections + Loop A-B
    g.setColour(MiMOLookAndFeel::paperBg.withAlpha(0.75f));
    g.fillRoundedRectangle(lay.scrubRect, 6.0f);

    {
        juce::Graphics::ScopedSaveState gs(g);
        g.reduceClipRegion(lay.scrubRect.reduced(1.0f).toNearestInt());

        auto beatToX = [&](double b) -> float
        {
            return lay.scrubRect.getX() + static_cast<float>(juce::jlimit(0.0, 1.0, b / lay.maxBeats)) * lay.scrubRect.getWidth();
        };

        for (const auto& sec : comp.timeline.sections)
        {
            const float x1 = beatToX(sec.startBeat);
            const float x2 = beatToX(sec.startBeat + sec.lengthBeats);
            const juce::Rectangle<float> sr(x1 + 1.0f, lay.scrubRect.getY() + 2.0f, std::max(6.0f, x2 - x1 - 2.0f), lay.scrubRect.getHeight() - 4.0f);
            g.setColour(sec.colour.withAlpha(0.22f));
            g.fillRoundedRectangle(sr, 4.0f);
            g.setColour(MiMOLookAndFeel::inkMuted);
            g.setFont(juce::Font(9.5f, juce::Font::bold));
            g.drawText(sec.name, sr.reduced(3.0f, 0.0f).toNearestInt(), juce::Justification::centredLeft, true);
        }

        if (trSnap.loopEnabled)
        {
            const int bpb = std::max(1, trSnap.timeSigNum);
            const float lx1 = beatToX(static_cast<double>(trSnap.loopStartBar - 1) * bpb);
            const float lx2 = beatToX(static_cast<double>(trSnap.loopEndBar - 1) * bpb);
            g.setColour(MiMOLookAndFeel::crayonSage.withAlpha(0.28f));
            g.fillRect(lx1, lay.scrubRect.getY(), std::max(3.0f, lx2 - lx1), lay.scrubRect.getHeight());
            g.setColour(MiMOLookAndFeel::crayonSage);
            g.drawRect(lx1, lay.scrubRect.getY() + 1.0f, std::max(3.0f, lx2 - lx1), lay.scrubRect.getHeight() - 2.0f, 1.1f);
        }

        const float phX = beatToX(curBeat);
        g.setColour(MiMOLookAndFeel::crayonCherry);
        g.drawLine(phX, lay.scrubRect.getY(), phX, lay.scrubRect.getBottom(), 2.2f);
    }

    g.setColour(MiMOLookAndFeel::borderSubtle);
    g.drawRoundedRectangle(lay.scrubRect, 6.0f, 0.9f);

    if (hasOv && !lay.restoreBtnRect.isEmpty())
    {
        g.setColour(MiMOLookAndFeel::crayonCyan.withAlpha(0.24f));
        g.fillRoundedRectangle(lay.restoreBtnRect, 6.5f);
        g.setColour(MiMOLookAndFeel::crayonCyan);
        g.drawRoundedRectangle(lay.restoreBtnRect, 6.5f, 1.2f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(10.5f, juce::Font::bold));
        g.drawText("Ripristina Ghost", lay.restoreBtnRect.toNearestInt(), juce::Justification::centred, false);
    }
}

void StudioGhostOverlay::paintWorldGhostIndicators(juce::Graphics& g, MainComponent& comp)
{
    if (!comp.timeline.ghostHandsEnabled || comp.timeline.ghostVisualStates.empty())
        return;

    const float pulse = 0.65f + 0.35f * static_cast<float>(std::sin(juce::Time::getMillisecondCounterHiRes() * 0.004));

    for (const auto& node : comp.nodes)
    {
        if (TrackCardGroupUi::isNodeHiddenByCollapsedGroup(comp, node.id))
            continue;

        const juce::String prefix = node.id + "::";
        std::vector<const mimo::data::GhostParamVisualState*> nodeStates;
        for (const auto& kv : comp.timeline.ghostVisualStates)
        {
            if (kv.first.startsWith(prefix))
                nodeStates.push_back(&kv.second);
        }
        if (nodeStates.empty())
            continue;

        bool anyWrite = false;
        bool anyOverride = false;
        float sumGhost = 0.0f;
        for (const auto* st : nodeStates)
        {
            anyWrite |= st->writing;
            anyOverride |= st->overridden;
            sumGhost += st->ghostValue;
        }
        const float avgGhost = juce::jlimit(0.0f, 1.0f, sumGhost / static_cast<float>(nodeStates.size()));

        const juce::Colour badgeCol = anyWrite ? MiMOLookAndFeel::crayonCherry
                                               : (anyOverride ? MiMOLookAndFeel::crayonOchre : MiMOLookAndFeel::crayonCyan);
        const juce::String txt = anyWrite ? "WRITE" : (anyOverride ? "OVERRIDE" : "GHOST");

        // Halo perimetrale Ghost discreto + badge con anello di posizione reale
        const juce::Rectangle<float> nodeRect(node.pos.x, node.pos.y, node.size.x, node.size.y);
        g.setColour(badgeCol.withAlpha(0.24f * pulse));
        g.drawRoundedRectangle(nodeRect.expanded(3.5f), 14.0f, 2.2f);

        const juce::Rectangle<float> pill(nodeRect.getRight() - 86.0f, nodeRect.getY() - 22.0f, 84.0f, 19.0f);
        g.setColour(MiMOLookAndFeel::paperCard.withAlpha(0.95f));
        g.fillRoundedRectangle(pill, 6.0f);
        g.setColour(badgeCol);
        g.drawRoundedRectangle(pill, 6.0f, 1.3f);

        // Mini arco Ghost Value (mostra dove la "mano fantasma" sta portando la manopola)
        const float cx = pill.getX() + 11.0f;
        const float cy = pill.getCentreY();
        const float r = 5.5f;
        juce::Path arc;
        arc.addCentredArc(cx, cy, r, r, 0.0f, -2.2f, -2.2f + avgGhost * 4.4f, true);
        g.setColour(badgeCol);
        g.strokePath(arc, juce::PathStrokeType(2.0f));

        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(9.2f, juce::Font::bold));
        g.drawText(txt, static_cast<int>(pill.getX() + 20), static_cast<int>(pill.getY()),
                   static_cast<int>(pill.getWidth() - 22), static_cast<int>(pill.getHeight()),
                   juce::Justification::centred, false);
    }
}

bool StudioGhostOverlay::handleMouseDown(MainComponent& comp, const juce::Point<float>& pt)
{
    if (comp.activeTab != ActiveTab::Studio)
        return false;

    const auto trSnap = comp.audioEngine.getGlobalTransport().getSnapshot();
    const bool isRecOrCountIn = (trSnap.recording || trSnap.countInBeatsRemaining > 0);
    if (!comp.timeline.ghostHandsEnabled)
    {
        if (!isRecOrCountIn)
            return false;
        const auto lay = GhostBarLayout::build(comp, comp.timeline);
        const juce::Rectangle<float> openTlBtn(lay.barRect.getRight() - 122.0f, lay.barRect.getY() + 6.0f, 114.0f, 26.0f);
        if (openTlBtn.contains(pt))
        {
            comp.activeTab = ActiveTab::Timeline;
            comp.repaint();
            return true;
        }
        return lay.barRect.contains(pt);
    }

    const auto lay = GhostBarLayout::build(comp, comp.timeline);
    if (!lay.barRect.contains(pt))
        return false;

    if (!lay.restoreBtnRect.isEmpty() && lay.restoreBtnRect.contains(pt))
    {
        comp.timeline.clearAllOverrides();
        comp.repaint();
        return true;
    }

    if (lay.scrubRect.contains(pt))
    {
        const double norm = juce::jlimit(0.0, 1.0, static_cast<double>(pt.x - lay.scrubRect.getX()) / std::max(1.0f, lay.scrubRect.getWidth()));
        comp.audioEngine.getGlobalTransport().seekToBeat(norm * lay.maxBeats);
        scrubbingBar = true;
        comp.repaint();
        return true;
    }

    return true;
}

bool StudioGhostOverlay::handleMouseDrag(MainComponent& comp, const juce::Point<float>& pt)
{
    if (!scrubbingBar || comp.activeTab != ActiveTab::Studio || !comp.timeline.ghostHandsEnabled)
        return false;

    const auto lay = GhostBarLayout::build(comp, comp.timeline);
    const double norm = juce::jlimit(0.0, 1.0, static_cast<double>(pt.x - lay.scrubRect.getX()) / std::max(1.0f, lay.scrubRect.getWidth()));
    comp.audioEngine.getGlobalTransport().seekToBeat(norm * lay.maxBeats);
    comp.repaint();
    return true;
}

bool StudioGhostOverlay::handleMouseUp(MainComponent&)
{
    if (!scrubbingBar)
        return false;
    scrubbingBar = false;
    return true;
}

} // namespace mimo
