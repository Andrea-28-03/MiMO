#include "TimelineGestureEditor.h"
#include "TimelineView.h"
#include "MainComponent.h"
#include <algorithm>
#include <cmath>

namespace mimo
{

void TimelineGestureEditor::applySmooth(mimo::data::AutomationSubLane& lane)
{
    if (lane.points.size() < 3)
        return;

    std::vector<float> smoothed(lane.points.size(), 0.5f);
    for (size_t i = 0; i < lane.points.size(); ++i)
    {
        if (i == 0 || i + 1 == lane.points.size())
            smoothed[i] = lane.points[i].value;
        else
            smoothed[i] = 0.25f * lane.points[i - 1].value + 0.50f * lane.points[i].value + 0.25f * lane.points[i + 1].value;
    }
    for (size_t i = 0; i < lane.points.size(); ++i)
        lane.points[i].value = juce::jlimit(0.0f, 1.0f, smoothed[i]);

    lane.smartSimplify(0.025f);
}

void TimelineGestureEditor::applyFadeEdges(mimo::data::AutomationSubLane& lane,
                                           double fadeInBeats, double fadeOutBeats, float restVal)
{
    if (lane.points.size() < 2)
        return;

    const double bStart = lane.points.front().beatPos;
    const double bEnd = lane.points.back().beatPos;
    const double span = bEnd - bStart;
    if (span <= 0.1)
        return;

    const double inDur = std::min(fadeInBeats, span * 0.45);
    const double outDur = std::min(fadeOutBeats, span * 0.45);
    for (auto& pt : lane.points)
    {
        float w = 1.0f;
        if (inDur > 0.01 && pt.beatPos < bStart + inDur)
            w = std::min(w, static_cast<float>((pt.beatPos - bStart) / inDur));
        if (outDur > 0.01 && pt.beatPos > bEnd - outDur)
            w = std::min(w, static_cast<float>((bEnd - pt.beatPos) / outDur));
        w = juce::jlimit(0.0f, 1.0f, w);
        pt.value = juce::jlimit(0.0f, 1.0f, restVal + (pt.value - restVal) * w);
    }
}

void TimelineGestureEditor::applyScaleRange(mimo::data::AutomationSubLane& lane, float minOut, float maxOut)
{
    if (lane.points.empty())
        return;
    const float lo = juce::jlimit(0.0f, 1.0f, std::min(minOut, maxOut));
    const float hi = juce::jlimit(0.0f, 1.0f, std::max(minOut, maxOut));
    for (auto& pt : lane.points)
        pt.value = lo + juce::jlimit(0.0f, 1.0f, pt.value) * (hi - lo);
}

void TimelineGestureEditor::applyQuantizeSteps(mimo::data::AutomationSubLane& lane, double stepBeats)
{
    if (lane.points.size() < 2 || stepBeats <= 0.01)
        return;

    const double bStart = std::floor(lane.points.front().beatPos / stepBeats) * stepBeats;
    const double bEnd = std::ceil(lane.points.back().beatPos / stepBeats) * stepBeats;
    if (bEnd <= bStart)
        return;

    std::vector<mimo::data::TimelineAutomationPoint> stepped;
    const int maxSteps = 512;
    int count = 0;
    for (double b = bStart; b <= bEnd + 1e-4 && count < maxSteps; b += stepBeats, ++count)
    {
        mimo::data::TimelineAutomationPoint pt;
        pt.beatPos = std::max(0.0, b);
        pt.value = lane.evaluate(b);
        pt.tension = 0.0f;
        pt.stepHold = true;
        stepped.push_back(pt);
    }
    if (!stepped.empty())
        lane.points = std::move(stepped);
}

void TimelineGestureEditor::applyInvert(mimo::data::AutomationSubLane& lane)
{
    for (auto& pt : lane.points)
        pt.value = juce::jlimit(0.0f, 1.0f, 1.0f - pt.value);
}

void TimelineGestureEditor::applyOverlayLfo(mimo::data::AutomationSubLane& lane, double cyclesPerBeat, float depth)
{
    if (lane.points.size() < 2)
        return;

    const double bStart = lane.points.front().beatPos;
    const double bEnd = lane.points.back().beatPos;
    const double step = std::min(0.25, std::max(0.0625, 0.25 / std::max(0.25, cyclesPerBeat)));
    std::vector<mimo::data::TimelineAutomationPoint> out;
    int safety = 0;
    for (double b = bStart; b <= bEnd + 1e-4 && safety < 512; b += step, ++safety)
    {
        const float baseV = lane.evaluate(b);
        const float lfo = static_cast<float>(std::sin((b - bStart) * cyclesPerBeat * 6.283185307)) * depth;
        mimo::data::TimelineAutomationPoint pt;
        pt.beatPos = std::max(0.0, b);
        pt.value = juce::jlimit(0.0f, 1.0f, baseV + lfo);
        out.push_back(pt);
    }
    if (!out.empty())
        lane.points = std::move(out);
    lane.smartSimplify(0.015f);
}

void TimelineGestureEditor::saveLaneToGesturePicker(MainComponent& comp, int trackIdx, int laneIdx)
{
    if (trackIdx < 0 || trackIdx >= static_cast<int>(comp.timeline.tracks.size()))
        return;
    const auto& trk = comp.timeline.tracks[static_cast<size_t>(trackIdx)];
    if (laneIdx < 0 || laneIdx >= static_cast<int>(trk.automationLanes.size()))
        return;
    const auto& lane = trk.automationLanes[static_cast<size_t>(laneIdx)];
    if (lane.points.empty())
        return;

    TimelineView::pushUndoState(comp);
    mimo::data::SavedGestureClip sg;
    sg.id = "gest-" + juce::String(static_cast<int>(comp.timeline.allocateUid()));
    const int nextNum = static_cast<int>(comp.timeline.savedGestures.size()) + 1;
    sg.name = (lane.label.isNotEmpty() ? lane.label.upToFirstOccurrenceOf("->", false, false).trim() : trk.name)
              + " #" + juce::String(nextNum);
    const double baseB = lane.points.front().beatPos;
    const double endB = lane.points.back().beatPos;
    sg.lengthBeats = std::max(1.0, std::ceil(std::max(1.0, endB - baseB)));
    sg.colour = lane.colour;
    for (const auto& pt : lane.points)
    {
        auto copy = pt;
        copy.beatPos = std::max(0.0, pt.beatPos - baseB);
        sg.points.push_back(copy);
    }
    comp.timeline.savedGestures.push_back(std::move(sg));
    comp.markProjectDirty();
    comp.showProjectToast("Gesto salvato nel Picker Destro (P)");
    comp.repaint();
}

void TimelineGestureEditor::applyGestureClipToTrack(MainComponent& comp, int trackIdx,
                                                    const mimo::data::SavedGestureClip& gesture, double atBeat)
{
    if (trackIdx < 0 || trackIdx >= static_cast<int>(comp.timeline.tracks.size()) || gesture.points.empty())
        return;

    TimelineView::pushUndoState(comp);
    auto& trk = comp.timeline.tracks[static_cast<size_t>(trackIdx)];
    if (trk.automationLanes.empty())
    {
        juce::String targetId = !trk.attachedInstrumentIds.empty() ? trk.attachedInstrumentIds.front() : trk.nodeId;
        juce::String paramKey = "cutoff";
        juce::String paramLbl = gesture.name;
        for (const auto& n : comp.nodes)
        {
            if (n.id == targetId && !n.directParams.empty())
            {
                paramKey = n.directParams.front().key;
                paramLbl = (n.directParams.front().label.isNotEmpty() ? n.directParams.front().label : paramKey);
                break;
            }
        }
        auto& nl = trk.getOrCreateAutomationLane(paramKey, paramLbl, gesture.colour, targetId, "Picker Gesti 3D");
        nl.visible = true;
    }

    auto& lane = trk.automationLanes.front();
    lane.visible = true;
    trk.expandedAutomation = true;
    const double startB = std::max(0.0, atBeat);
    const double endB = startB + std::max(0.5, gesture.lengthBeats);
    lane.points.erase(std::remove_if(lane.points.begin(), lane.points.end(),
        [startB, endB](const auto& p) { return p.beatPos >= startB - 1e-4 && p.beatPos <= endB + 1e-4; }),
        lane.points.end());
    for (const auto& pt : gesture.points)
        lane.insertPoint(startB + pt.beatPos, pt.value, pt.tension, false);

    comp.timeline.bumpRevision();
    comp.markProjectDirty();
    comp.showProjectToast("Gesto '" + gesture.name + "' applicato a b" + juce::String(startB + 1.0, 1));
    comp.repaint();
}

void TimelineGestureEditor::showLaneModifiersMenu(MainComponent& comp, int trackIdx, int laneIdx,
                                                  const juce::Point<float>& screenPt)
{
    if (trackIdx < 0 || trackIdx >= static_cast<int>(comp.timeline.tracks.size()))
        return;
    const auto& trk = comp.timeline.tracks[static_cast<size_t>(trackIdx)];
    if (laneIdx < 0 || laneIdx >= static_cast<int>(trk.automationLanes.size()))
        return;

    juce::PopupMenu menu;
    auto withLane = [&](const char* toast, std::function<void(mimo::data::AutomationSubLane&)> fn)
    {
        if (trackIdx < 0 || trackIdx >= static_cast<int>(comp.timeline.tracks.size())) return;
        auto& t = comp.timeline.tracks[static_cast<size_t>(trackIdx)];
        if (laneIdx < 0 || laneIdx >= static_cast<int>(t.automationLanes.size())) return;
        TimelineView::pushUndoState(comp);
        fn(t.automationLanes[static_cast<size_t>(laneIdx)]);
        comp.timeline.bumpRevision();
        comp.markProjectDirty();
        if (toast != nullptr) comp.showProjectToast(toast);
        comp.repaint();
    };

    menu.addItem("Fluidifica Curva (Smooth)", [&] { withLane("Curva fluidificata", applySmooth); });
    menu.addItem("Fade In/Out Morbido (1 Beat)", [&]
    {
        withLane("Fade bordi applicato", [](auto& l) { applyFadeEdges(l, 1.0, 1.0, 0.5f); });
    });

    juce::PopupMenu scaleMenu;
    scaleMenu.addItem("Compatto Centrale (25% - 75%)", [&] { withLane("Range 25%-75%", [](auto& l) { applyScaleRange(l, 0.25f, 0.75f); }); });
    scaleMenu.addItem("Dolce Basso (15% - 60%)",       [&] { withLane("Range 15%-60%", [](auto& l) { applyScaleRange(l, 0.15f, 0.60f); }); });
    scaleMenu.addItem("Brillante Alto (40% - 95%)",    [&] { withLane("Range 40%-95%", [](auto& l) { applyScaleRange(l, 0.40f, 0.95f); }); });
    scaleMenu.addItem("Espandi Pieno (0% - 100%)",     [&]
    {
        withLane("Range normalizzato 0-100%", [](auto& l)
        {
            if (l.points.empty()) return;
            float lo = 1.0f, hi = 0.0f;
            for (const auto& p : l.points) { lo = std::min(lo, p.value); hi = std::max(hi, p.value); }
            if (hi - lo > 0.05f)
                for (auto& p : l.points) p.value = juce::jlimit(0.0f, 1.0f, (p.value - lo) / (hi - lo));
        });
    });
    menu.addSubMenu("Scala Range (Min / Max)", scaleMenu);

    juce::PopupMenu stepMenu;
    stepMenu.addItem("Gradini Ritmici 1/4",  [&] { withLane("Step 1/4",  [](auto& l) { applyQuantizeSteps(l, 1.0); }); });
    stepMenu.addItem("Gradini Ritmici 1/8",  [&] { withLane("Step 1/8",  [](auto& l) { applyQuantizeSteps(l, 0.5); }); });
    stepMenu.addItem("Gradini Ritmici 1/16", [&] { withLane("Step 1/16", [](auto& l) { applyQuantizeSteps(l, 0.25); }); });
    menu.addSubMenu("Step / Quantizza Ritmo", stepMenu);

    menu.addItem("Inverti Curva (1 - v)", [&] { withLane("Curva invertita", applyInvert); });
    menu.addItem("Sovrapponi LFO (1/2 Beat)", [&]
    {
        withLane("LFO sovrapposto", [](auto& l) { applyOverlayLfo(l, 0.5, 0.14f); });
    });

    menu.addSeparator();
    juce::PopupMenu relinkMenu;
    auto addRelinkTarget = [&](const juce::String& tNodeId, const juce::String& pKey, const juce::String& pLbl)
    {
        relinkMenu.addItem(pLbl, [&comp, trackIdx, laneIdx, tNodeId, pKey, pLbl]
        {
            if (trackIdx < 0 || trackIdx >= static_cast<int>(comp.timeline.tracks.size())) return;
            auto& t = comp.timeline.tracks[static_cast<size_t>(trackIdx)];
            if (laneIdx < 0 || laneIdx >= static_cast<int>(t.automationLanes.size())) return;
            TimelineView::pushUndoState(comp);
            auto& l = t.automationLanes[static_cast<size_t>(laneIdx)];
            l.targetNodeId = tNodeId;
            l.paramKey = pKey;
            l.label = pLbl;
            comp.timeline.bumpRevision();
            comp.markProjectDirty();
            comp.showProjectToast("Curva ricollegata a: " + pLbl);
            comp.repaint();
        });
    };

    std::vector<juce::String> candidateIds;
    candidateIds.push_back(trk.nodeId);
    for (const auto& iid : trk.attachedInstrumentIds) candidateIds.push_back(iid);
    for (const auto& fid : trk.fxNodeIds) candidateIds.push_back(fid);
    for (const auto& cid : candidateIds)
    {
        for (const auto& sn : comp.nodes)
        {
            if (sn.id != cid) continue;
            const juce::String nLbl = sn.label.isNotEmpty() ? sn.label : sn.id;
            for (const auto& dp : sn.directParams)
                addRelinkTarget(sn.id, dp.key, nLbl + " : " + (dp.label.isNotEmpty() ? dp.label : dp.key));
            for (const auto& b : sn.innerBlocks)
                for (const auto& p : b.params)
                    addRelinkTarget(sn.id, p.key, nLbl + " · " + b.label + " : " + (p.label.isNotEmpty() ? p.label : p.key));
            break;
        }
    }
    if (relinkMenu.getNumItems() > 0)
        menu.addSubMenu("Ricollega a Parametro (1-Click)", relinkMenu);

    menu.addItem("Salva nel Picker Gesti 3D (P)", [&comp, trackIdx, laneIdx]
    {
        saveLaneToGesturePicker(comp, trackIdx, laneIdx);
    });

    menu.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(
        { juce::roundToInt(screenPt.x), juce::roundToInt(screenPt.y), 1, 1 }));
}

} // namespace mimo
